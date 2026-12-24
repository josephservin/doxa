// Earthquake HQ: a headquarters that watches the earthquake mission of
// earthquake.edoxa. The server compiles the Edoxa program with edoxac, runs it with
// EARTHQUAKE_TRACE set, reads the trace (trace.go) and serves it, with the
// program's own printed report, to the page in static/.
//
//	cd case_study/earthquake/hq && go run .        then open http://127.0.0.1:8090
//
// Each run is the compiled program itself: "Run again" in the page runs it once
// more, with the schedule chosen there (workers, quantum), and the page shows
// whether the trace is the same as before. "Watch live" runs it while the page
// watches: GET /api/live streams each line of the trace as the program writes
// it (live.go).
package main

import (
	"bytes"
	"context"
	"crypto/sha256"
	"embed"
	"encoding/hex"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"io/fs"
	"log"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"sync"
	"time"
)

//go:embed static
var staticFiles embed.FS

type Run struct {
	Started  time.Time `json:"started"`
	Millis   int64     `json:"millis"`
	Workers  int       `json:"workers"`
	Quantum  int       `json:"quantum"`
	Digest   string    `json:"digest"` // sha256 of the trace
	Same     *bool     `json:"same"`   // the same trace as the first run of this server
	Missions []Mission `json:"missions"`
	Report   string    `json:"report"` // what the program printed
}

type hq struct {
	dir    string // case_study/earthquake
	edoxac  string
	bin    string
	mu     sync.Mutex
	first  string
	last   *Run
	builds int
}

// build compiles earthquake.edoxa when the program is missing or older than it.
func (h *hq) build() error {
	src := filepath.Join(h.dir, "earthquake.edoxa")
	si, err := os.Stat(src)
	if err != nil {
		return err
	}
	if bi, err := os.Stat(h.bin); err == nil && !bi.ModTime().Before(si.ModTime()) {
		return nil
	}
	if err := os.MkdirAll(filepath.Dir(h.bin), 0o755); err != nil {
		return err
	}
	log.Printf("compiling %s", src)
	cmd := exec.Command(h.edoxac, src, "-o", h.bin)
	cmd.Dir = h.dir
	out, err := cmd.CombinedOutput()
	if err != nil {
		return fmt.Errorf("edoxac: %v\n%s", err, out)
	}
	h.builds++
	return nil
}

func (h *hq) run(ctx context.Context, workers, quantum int) (*Run, error) {
	h.mu.Lock()
	defer h.mu.Unlock()
	if err := h.build(); err != nil {
		return nil, err
	}
	tf, err := os.CreateTemp("", "earthquake-trace-*.jsonl")
	if err != nil {
		return nil, err
	}
	tf.Close()
	defer os.Remove(tf.Name())

	args := []string{}
	if workers > 0 {
		args = append(args, "--workers", strconv.Itoa(workers))
	}
	if quantum > 0 {
		args = append(args, "--quantum", strconv.Itoa(quantum))
	}
	ctx, cancel := context.WithTimeout(ctx, 2*time.Minute)
	defer cancel()
	cmd := exec.CommandContext(ctx, h.bin, args...)
	cmd.Dir = h.dir
	cmd.Env = append(os.Environ(), "EARTHQUAKE_TRACE="+tf.Name())
	var out bytes.Buffer
	cmd.Stdout, cmd.Stderr = &out, &out
	start := time.Now()
	if err := cmd.Run(); err != nil {
		return nil, fmt.Errorf("earthquake: %v\n%s", err, out.String())
	}
	elapsed := time.Since(start)

	raw, err := os.ReadFile(tf.Name())
	if err != nil {
		return nil, err
	}
	return h.recordLocked(raw, out.String(), start, elapsed, workers, quantum)
}

// recordLocked reads a whole trace into a Run, compares it with the first run of
// this server, and keeps it as the last run. h.mu must be held.
func (h *hq) recordLocked(raw []byte, report string, start time.Time, elapsed time.Duration, workers, quantum int) (*Run, error) {
	ms, err := ParseTrace(bytes.NewReader(raw))
	if err != nil {
		return nil, err
	}
	if len(ms) == 0 {
		return nil, errors.New("the trace has no mission: was the program built with the trace?")
	}
	sum := sha256.Sum256(raw)
	d := hex.EncodeToString(sum[:])
	r := &Run{Started: start, Millis: elapsed.Milliseconds(), Workers: workers, Quantum: quantum,
		Digest: d, Missions: ms, Report: report}
	if h.first == "" {
		h.first = d
	}
	same := d == h.first
	r.Same = &same
	h.last = r
	return r, nil
}

func writeJSON(w http.ResponseWriter, status int, v any) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(status)
	_ = json.NewEncoder(w).Encode(v)
}

func intParam(r *http.Request, name string) int {
	n, _ := strconv.Atoi(r.URL.Query().Get(name))
	if n < 0 {
		return 0
	}
	return n
}

func main() {
	addr := flag.String("addr", "127.0.0.1:8090", "address to listen on")
	dir := flag.String("dir", "..", "the case study directory, which holds earthquake.edoxa")
	edoxac := flag.String("edoxac", "", "the Edoxa compiler (default: edoxac/build/edoxac of the repository)")
	flag.Parse()

	d, err := filepath.Abs(*dir)
	if err != nil {
		log.Fatal(err)
	}
	if _, err := os.Stat(filepath.Join(d, "earthquake.edoxa")); err != nil {
		log.Fatalf("no earthquake.edoxa in %s (use -dir)", d)
	}
	c := *edoxac
	if c == "" {
		c = filepath.Join(d, "..", "..", "edoxac", "build", "edoxac")
	}
	if _, err := os.Stat(c); err != nil {
		log.Fatalf("no Edoxa compiler at %s: run make -C edoxac, or use -edoxac", c)
	}
	h := &hq{dir: d, edoxac: c, bin: filepath.Join(d, "build", "earthquake-hq")}

	if _, err := h.run(context.Background(), 0, 0); err != nil {
		log.Fatal(err)
	}

	mux := http.NewServeMux()
	sub, _ := fs.Sub(staticFiles, "static")
	mux.Handle("GET /", http.FileServer(http.FS(sub)))
	mux.HandleFunc("GET /api/run", func(w http.ResponseWriter, r *http.Request) {
		h.mu.Lock()
		last := h.last
		h.mu.Unlock()
		writeJSON(w, http.StatusOK, last)
	})
	mux.HandleFunc("GET /api/live", h.live)
	(&field{dir: d, edoxac: c, runs: map[string]*FieldRun{}}).routes(mux)
	mux.HandleFunc("POST /api/run", func(w http.ResponseWriter, r *http.Request) {
		run, err := h.run(r.Context(), intParam(r, "workers"), intParam(r, "quantum"))
		if err != nil {
			writeJSON(w, http.StatusInternalServerError, map[string]string{"error": err.Error()})
			return
		}
		writeJSON(w, http.StatusOK, run)
	})

	log.Printf("Earthquake HQ on http://%s", *addr)
	log.Fatal(http.ListenAndServe(*addr, mux))
}
