package main

import (
	"net/url"
	"strings"
	"testing"
)

func TestFieldArgs(t *testing.T) {
	for _, c := range []struct{ query, want, err string }{
		{"", "field2017 data 325 jojutla-cholula 60 480", ""},
		{"minute=60&what=jojutla-atzala,ZACATEPEC&late=0&back=300", "field2017 data 60 jojutla-atzala,ZACATEPEC 0 300", ""},
		{"program=rumour&percent=80", "rumour2017 data 325 ZACATEPEC 80", ""},
		{"program=rumour&percent=100", "", "percent"},
		{"program=rumour&what=a,b", "", "one road"},
		{"minute=x", "", "minute"},
		{"minute=2000", "", "minute"},
		{"what=--workers", "", "what"},
		{"program=sh", "", "program"},
	} {
		q, _ := url.ParseQuery(c.query)
		p, args, err := fieldArgs(q)
		if c.err != "" {
			if err == nil || !strings.Contains(err.Error(), c.err) {
				t.Errorf("%s: error %v, want %q", c.query, err, c.err)
			}
			continue
		}
		if got := p + " " + strings.Join(args, " "); err != nil || got != c.want {
			t.Errorf("%s: %s, %v", c.query, got, err)
		}
	}
}

func TestReadFieldTrace(t *testing.T) {
	var r FieldRun
	if err := r.read([]byte("{\"ev\":\"places\"}\n{\"ev\":\"mission\",\"title\":\"a\"}\n{\"ev\":\"mission\",\"title\":\"b\"}\n")); err != nil || len(r.Missions) != 2 {
		t.Fatalf("%v %+v", err, r)
	}
	for _, bad := range []string{"", "{\"ev\":\"places\"}\n", "nonsense\n", "{\"ev\":\"other\"}\n"} {
		if err := new(FieldRun).read([]byte(bad)); err == nil {
			t.Errorf("%q: no error", bad)
		}
	}
}

func TestPlaces(t *testing.T) {
	m, err := (&field{dir: ".."}).places()
	if err != nil || len(m.Towns) != 3 || len(m.Hospitals) == 0 || len(m.Roads) == 0 {
		t.Fatalf("%v %+v", err, m)
	}
	known := map[string]bool{}
	for _, p := range append(m.Towns, m.Hospitals...) {
		known[p.ID] = true
	}
	for _, r := range m.Roads {
		if !known[r.From] || !known[r.To] {
			t.Errorf("road to nowhere: %+v", r)
		}
	}
}
