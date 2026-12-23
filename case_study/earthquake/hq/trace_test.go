package main

import (
	"encoding/json"
	"os"
	"strings"
	"testing"
)

const sample = `{"ev":"run","title":"T","talk":"talk","steps":2,"script":[{"t":2,"action":"detect_poison"}]}
{"ev":"setup","norms":[{"id":"n1","modality":"forbidden","target":"timed","cost":5}],"goals":[{"name":"g","when":"lit a 1.0","worth":7}]}
{"ev":"crews","crews":[{"name":"lab","actions":["detect_poison"]}]}
{"ev":"state","t":1,"done":[],"coordinator":{"b":1.0,"a":-1.0},"crews":{"lab":{"c":1.0}},"norms":[{"norm":"n1","modality":"forbidden","action":"x","from":1,"until":null,"status":"pending"}],"outstanding":[],"broken":[]}
{"ev":"event","t":2,"crew":"lab","action":"detect_poison","effects":[{"fact":"poison_detected","cert":1.0}],"told":[]}
{"ev":"weighed","plan":["detect_poison"],"utility":7,"reaches":["g"],"breaks":[{"norm":"n1","times":1}]}
{"ev":"judge","dues":[{"sanction":"fine","offender":"coordinator","norm":"n1"}],"applied":["fine"],"left":[]}
`

func TestParseTrace(t *testing.T) {
	ms, err := ParseTrace(strings.NewReader(sample))
	if err != nil {
		t.Fatal(err)
	}
	if len(ms) != 1 {
		t.Fatalf("missions: %d", len(ms))
	}
	m := ms[0]
	if m.Title != "T" || len(m.Norms) != 1 || len(m.Goals) != 1 || len(m.Crews) != 1 || len(m.Events) != 4 {
		t.Fatalf("mission: %+v", m)
	}
	if got := strings.Join(m.Facts, ","); got != "b,a,c,poison_detected" {
		t.Errorf("facts in order: %s", got)
	}
	if m.Events[0].Norms[0].Until != nil {
		t.Errorf("until null should be nil")
	}
	if m.Weighed == nil || m.Weighed.Utility != 7 || m.Judge == nil || m.Judge.Dues[0].Sanction != "fine" {
		t.Errorf("weighed/judge: %+v %+v", m.Weighed, m.Judge)
	}
}

// The page reads the beliefs as objects, in the order of the trace
func TestBeliefsJSON(t *testing.T) {
	ms, err := ParseTrace(strings.NewReader(sample))
	if err != nil {
		t.Fatal(err)
	}
	s := ms[0].Events[0]
	b, _ := json.Marshal(s.Coordinator)
	if string(b) != `{"b":1,"a":-1}` {
		t.Errorf("coordinator: %s", b)
	}
	b, _ = json.Marshal(s.Crews)
	if string(b) != `{"lab":{"c":1}}` {
		t.Errorf("crews: %s", b)
	}
}

func TestParseTraceErrors(t *testing.T) {
	if _, err := ParseTrace(strings.NewReader(`{"ev":"state","t":1}`)); err == nil {
		t.Error("a line before any run should be an error")
	}
	if _, err := ParseTrace(strings.NewReader(`{"ev":`)); err == nil {
		t.Error("bad JSON should be an error")
	}
}

// The trace of the real program, if EARTHQUAKE_TRACE_FILE names one
func TestRealTrace(t *testing.T) {
	f := os.Getenv("EARTHQUAKE_TRACE_FILE")
	if f == "" {
		t.Skip("EARTHQUAKE_TRACE_FILE not set")
	}
	r, err := os.Open(f)
	if err != nil {
		t.Fatal(err)
	}
	defer r.Close()
	ms, err := ParseTrace(r)
	if err != nil {
		t.Fatal(err)
	}
	if len(ms) != 3 {
		t.Fatalf("missions: %d", len(ms))
	}
	if ms[1].Judge == nil || len(ms[1].Judge.Dues) != 2 {
		t.Errorf("the poison mission should end with two sanctions due")
	}
}

// follower gives only complete lines, and keeps a partial one for later
func TestFollower(t *testing.T) {
	f, err := os.CreateTemp(t.TempDir(), "trace")
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	r, _ := os.Open(f.Name())
	defer r.Close()
	fl := &follower{f: r}
	w := func(s string) {
		if _, err := f.WriteString(s); err != nil {
			t.Fatal(err)
		}
	}
	got := func() string {
		ls, err := fl.lines()
		if err != nil {
			t.Fatal(err)
		}
		var ss []string
		for _, l := range ls {
			ss = append(ss, string(l))
		}
		return strings.Join(ss, "|")
	}
	w(`{"a":1}` + "\n" + `{"b"`)
	if g := got(); g != `{"a":1}` {
		t.Errorf("first: %q", g)
	}
	if g := got(); g != "" {
		t.Errorf("nothing new: %q", g)
	}
	w(`:2}` + "\n\n" + `{"c":3}` + "\n")
	if g := got(); g != `{"b":2}|{"c":3}` {
		t.Errorf("second: %q", g)
	}
}
