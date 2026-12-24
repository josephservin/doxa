package main

// The missions on the data of 2017: field2017.edoxa (roads and hospitals that close, and
// the radio) and rumour2017.edoxa (news that may be false).
//
//	GET /api/places   the towns, hospitals and roads of ../data, for the map
//	GET /api/field?program=field|rumour&minute=M&what=W&late=L&back=B&percent=P
//	                  runs the compiled program and gives its missions, as it
//	                  traced them (FIELD_TRACE), and what it printed
//
// The programs are deterministic, so a run asked for twice is given again from memory.

import (
	"bufio"
	"bytes"
	"context"
	"encoding/csv"
	"encoding/json"
	"errors"
	"fmt"
	"log"
	"net/http"
	"net/url"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"sync"
	"time"
)

type FieldRun struct {
	Program  string            `json:"program"`
	Args     []string          `json:"args"`
	Millis   int64             `json:"millis"`
	Places   json.RawMessage   `json:"places"`
	Missions []json.RawMessage `json:"missions"`
	Report   string            `json:"report"`
}

type field struct {
	dir, edoxac string
	mu         sync.Mutex // one run at a time: each uses several processors
	runs       map[string]*FieldRun
}

// fieldArgs turns a question of the page into the arguments of a program. what is one road
// or hospital, or for field2017 several; the program refuses those it does not know.
func fieldArgs(q url.Values) (program string, args []string, err error) {
	num := func(name string, def, min, max int) int {
		s := q.Get(name)
		if s == "" {
			return def
		}
		n, e := strconv.Atoi(s)
		if e != nil || n < min || n > max {
			err = fmt.Errorf("%s must be a number from %d to %d", name, min, max)
		}
		return n
	}
	what := strings.TrimSpace(q.Get("what"))
	if len(what) > 400 || strings.HasPrefix(what, "-") {
		return "", nil, errors.New("what: not a road or a hospital")
	}
	minute := num("minute", 325, 0, 1435)
	switch q.Get("program") {
	case "", "field":
		if what == "" {
			what = "jojutla-cholula"
		}
		program = "field2017"
		args = []string{"data", strconv.Itoa(minute), what, strconv.Itoa(num("late", 60, 0, 1440)), strconv.Itoa(num("back", 480, 0, 1440))}
	case "rumour":
		if what == "" {
			what = "ZACATEPEC"
		}
		if strings.Contains(what, ",") {
			return "", nil, errors.New("a rumour is about one road or one hospital")
		}
		program = "rumour2017"
		args = []string{"data", strconv.Itoa(minute), what, strconv.Itoa(num("percent", 70, 1, 99))}
	default:
		return "", nil, errors.New("program: field or rumour")
	}
	return program, args, err
}

// newest gives the time of the last change to a .edoxa file in the directories.
func newest(dirs ...string) (t time.Time) {
	for _, d := range dirs {
		fs, _ := filepath.Glob(filepath.Join(d, "*.edoxa"))
		for _, f := range fs {
			if fi, err := os.Stat(f); err == nil && fi.ModTime().After(t) {
				t = fi.ModTime()
			}
		}
	}
	return t
}

// build compiles the program if it is missing, or older than a module or the compiler.
func (f *field) build(program string) (string, error) {
	bin := filepath.Join(f.dir, "build", program+"-hq")
	src := newest(f.dir, filepath.Join(f.dir, "..", "..", "edoxac", "lib"))
	if ci, err := os.Stat(f.edoxac); err == nil && ci.ModTime().After(src) {
		src = ci.ModTime()
	}
	if bi, err := os.Stat(bin); err == nil && bi.ModTime().After(src) {
		return bin, nil
	}
	if err := os.MkdirAll(filepath.Dir(bin), 0o755); err != nil {
		return "", err
	}
	log.Printf("compiling %s.edoxa", program)
	cmd := exec.Command(f.edoxac, program+".edoxa", "-o", bin)
	cmd.Dir = f.dir
	if out, err := cmd.CombinedOutput(); err != nil {
		return "", fmt.Errorf("edoxac: %v\n%s", err, out)
	}
	clear(f.runs)
	return bin, nil
}

func (f *field) run(ctx context.Context, program string, args []string) (*FieldRun, error) {
	f.mu.Lock()
	defer f.mu.Unlock()
	bin, err := f.build(program)
	if err != nil {
		return nil, err
	}
	key := program + "\x00" + strings.Join(args, "\x00")
	if r := f.runs[key]; r != nil {
		return r, nil
	}
	tf, err := os.CreateTemp("", "field-trace-*.jsonl")
	if err != nil {
		return nil, err
	}
	tf.Close()
	defer os.Remove(tf.Name())
	ctx, cancel := context.WithTimeout(ctx, 3*time.Minute)
	defer cancel()
	cmd := exec.CommandContext(ctx, bin, args...)
	cmd.Dir = f.dir
	cmd.Env = append(os.Environ(), "FIELD_TRACE="+tf.Name())
	start := time.Now()
	out, err := cmd.CombinedOutput()
	if err != nil {
		return nil, fmt.Errorf("%s: %v\n%s", program, err, out)
	}
	raw, err := os.ReadFile(tf.Name())
	if err != nil {
		return nil, err
	}
	r := &FieldRun{Program: program, Args: args, Millis: time.Since(start).Milliseconds(), Report: string(out)}
	if err := r.read(raw); err != nil {
		return nil, err
	}
	if len(f.runs) >= 200 {
		clear(f.runs)
	}
	f.runs[key] = r
	return r, nil
}

// read takes the trace apart: a line "places", then a line for each mission.
func (r *FieldRun) read(raw []byte) error {
	sc := bufio.NewScanner(bytes.NewReader(raw))
	sc.Buffer(make([]byte, 1<<20), 1<<24)
	for n := 1; sc.Scan(); n++ {
		line := bytes.Clone(bytes.TrimSpace(sc.Bytes()))
		if len(line) == 0 {
			continue
		}
		var head struct {
			Ev string `json:"ev"`
		}
		if err := json.Unmarshal(line, &head); err != nil {
			return fmt.Errorf("trace line %d: %w", n, err)
		}
		switch head.Ev {
		case "places":
			r.Places = line
		case "mission":
			r.Missions = append(r.Missions, line)
		default:
			return fmt.Errorf("trace line %d: unknown %q", n, head.Ev)
		}
	}
	if err := sc.Err(); err != nil {
		return err
	}
	if r.Places == nil || len(r.Missions) == 0 {
		return errors.New("the trace has no mission")
	}
	return nil
}

type Place struct {
	ID   string  `json:"id"`
	Name string  `json:"name"`
	Lon  float64 `json:"lon"`
	Lat  float64 `json:"lat"`
}

type Road struct {
	From    string `json:"from"`
	To      string `json:"to"`
	Seconds int    `json:"seconds"`
}

type Map struct {
	Towns     []Place `json:"towns"`
	Hospitals []Place `json:"hospitals"`
	Roads     []Road  `json:"roads"` // to a hospital: to its CLUES, the id of the place
	Quake     []Place `json:"quake"`
}

func readCSV(file string) ([]map[string]string, error) {
	raw, err := os.ReadFile(file)
	if err != nil {
		return nil, err
	}
	rows, err := csv.NewReader(bytes.NewReader(raw)).ReadAll()
	if err != nil {
		return nil, fmt.Errorf("%s: %w", filepath.Base(file), err)
	}
	var recs []map[string]string
	for i, row := range rows {
		if i == 0 {
			continue
		}
		m := map[string]string{}
		for j, v := range row {
			m[rows[0][j]] = v
		}
		recs = append(recs, m)
	}
	return recs, nil
}

func (f *field) places() (*Map, error) {
	m := &Map{}
	for _, x := range []struct {
		file, id, name string
		to             *[]Place
	}{{"towns.csv", "town", "name", &m.Towns}, {"hospitals.csv", "clues", "name", &m.Hospitals}, {"quake.csv", "id", "magnitude", &m.Quake}} {
		recs, err := readCSV(filepath.Join(f.dir, "data", x.file))
		if err != nil {
			return nil, err
		}
		for _, r := range recs {
			lon, e1 := strconv.ParseFloat(r["lon"], 64)
			lat, e2 := strconv.ParseFloat(r["lat"], 64)
			if err := errors.Join(e1, e2); err != nil {
				return nil, fmt.Errorf("%s: %w", x.file, err)
			}
			*x.to = append(*x.to, Place{r[x.id], r[x.name], lon, lat})
		}
	}
	recs, err := readCSV(filepath.Join(f.dir, "data", "roads.csv"))
	if err != nil {
		return nil, err
	}
	for _, r := range recs {
		s, err := strconv.Atoi(r["seconds"])
		if err != nil {
			return nil, fmt.Errorf("roads.csv: %w", err)
		}
		m.Roads = append(m.Roads, Road{r["from"], r["to"], s})
	}
	return m, nil
}

func (f *field) routes(mux *http.ServeMux) {
	fail := func(w http.ResponseWriter, status int, err error) {
		writeJSON(w, status, map[string]string{"error": err.Error()})
	}
	mux.HandleFunc("GET /api/places", func(w http.ResponseWriter, r *http.Request) {
		m, err := f.places()
		if err != nil {
			fail(w, http.StatusInternalServerError, err)
			return
		}
		writeJSON(w, http.StatusOK, m)
	})
	mux.HandleFunc("GET /api/field", func(w http.ResponseWriter, r *http.Request) {
		program, args, err := fieldArgs(r.URL.Query())
		if err != nil {
			fail(w, http.StatusBadRequest, err)
			return
		}
		run, err := f.run(r.Context(), program, args)
		if err != nil {
			fail(w, http.StatusInternalServerError, err)
			return
		}
		writeJSON(w, http.StatusOK, run)
	})
}
