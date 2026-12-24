package main

// The trace that earthquake.edoxa writes when EARTHQUAKE_TRACE names a file:
// one JSON object a line, each with "ev". A line "run" begins a mission; the
// lines up to the next "run" belong to it.

import (
	"bufio"
	"bytes"
	"encoding/json"
	"fmt"
	"io"
)

type Effect struct {
	Fact string  `json:"fact"`
	Cert float64 `json:"cert"`
}

// Instance is an instance of a norm with a deadline (kelsen's instances).
type Instance struct {
	Norm     string `json:"norm"`
	Modality string `json:"modality"`
	Action   string `json:"action"`
	From     int    `json:"from"`
	Until    *int   `json:"until"` // nil: to the end of the period
	Status   string `json:"status"`
}

type Break struct {
	Norm  string `json:"norm"`
	Times int    `json:"times"`
}

type Due struct {
	Sanction string `json:"sanction"`
	Offender string `json:"offender"`
	Norm     string `json:"norm"`
}

// Beliefs keeps the facts in the order the trace gives them.
type Beliefs []Effect

func (b *Beliefs) UnmarshalJSON(data []byte) error {
	dec := json.NewDecoder(bytes.NewReader(data))
	if t, err := dec.Token(); err != nil || t != json.Delim('{') {
		return fmt.Errorf("beliefs: want an object")
	}
	*b = Beliefs{}
	for dec.More() {
		k, err := dec.Token()
		if err != nil {
			return err
		}
		var c float64
		if err := dec.Decode(&c); err != nil {
			return err
		}
		*b = append(*b, Effect{Fact: k.(string), Cert: c})
	}
	return nil
}

func (b Beliefs) MarshalJSON() ([]byte, error) {
	var buf bytes.Buffer
	buf.WriteByte('{')
	for i, e := range b {
		if i > 0 {
			buf.WriteByte(',')
		}
		k, _ := json.Marshal(e.Fact)
		v, _ := json.Marshal(e.Cert)
		buf.Write(k)
		buf.WriteByte(':')
		buf.Write(v)
	}
	buf.WriteByte('}')
	return buf.Bytes(), nil
}

// CrewBeliefs keeps the crews in the order the trace gives them.
type CrewBeliefs []struct {
	Crew    string  `json:"crew"`
	Beliefs Beliefs `json:"beliefs"`
}

func (cb *CrewBeliefs) UnmarshalJSON(data []byte) error {
	dec := json.NewDecoder(bytes.NewReader(data))
	if t, err := dec.Token(); err != nil || t != json.Delim('{') {
		return fmt.Errorf("crews: want an object")
	}
	*cb = CrewBeliefs{}
	for dec.More() {
		k, err := dec.Token()
		if err != nil {
			return err
		}
		var b Beliefs
		if err := dec.Decode(&b); err != nil {
			return err
		}
		*cb = append(*cb, struct {
			Crew    string  `json:"crew"`
			Beliefs Beliefs `json:"beliefs"`
		}{k.(string), b})
	}
	return nil
}

func (cb CrewBeliefs) MarshalJSON() ([]byte, error) {
	var buf bytes.Buffer
	buf.WriteByte('{')
	for i, c := range cb {
		if i > 0 {
			buf.WriteByte(',')
		}
		k, _ := json.Marshal(c.Crew)
		v, err := c.Beliefs.MarshalJSON()
		if err != nil {
			return nil, err
		}
		buf.Write(k)
		buf.WriteByte(':')
		buf.Write(v)
	}
	buf.WriteByte('}')
	return buf.Bytes(), nil
}

// Event is one line of the trace. Which fields are set depends on Ev:
//
//	state, final  T, Done, Coordinator, Crews, Norms, Outstanding, Broken
//	plan          T, New, Plan, Utility, Reaches, Breaks
//	order         T, Crew, Action, Others
//	done          T, Crew, Action, Effects, Told
//	refused       T, Crew, Action
//	event         T, Crew (the sensor), Action, Effects, Told
//	end           T, Why: time | nothing | noplan
//	weighed       Plan, Utility, Reaches, Breaks
//	judge         Dues, Applied, Left
type Event struct {
	Ev          string      `json:"ev"`
	T           int         `json:"t"`
	Crew        string      `json:"crew,omitempty"`
	Action      string      `json:"action,omitempty"`
	Others      []string    `json:"others,omitempty"`
	Effects     []Effect    `json:"effects,omitempty"`
	Told        []string    `json:"told,omitempty"`
	New         bool        `json:"new,omitempty"`
	Plan        []string    `json:"plan,omitempty"`
	Utility     int         `json:"utility,omitempty"`
	Reaches     []string    `json:"reaches,omitempty"`
	Breaks      []Break     `json:"breaks,omitempty"`
	Why         string      `json:"why,omitempty"`
	Done        []string    `json:"done,omitempty"`
	Coordinator Beliefs     `json:"coordinator,omitempty"`
	Crews       CrewBeliefs `json:"crews,omitempty"`
	Norms       []Instance  `json:"norms,omitempty"`
	Outstanding []string    `json:"outstanding,omitempty"`
	Broken      []string    `json:"broken,omitempty"`
	Dues        []Due       `json:"dues,omitempty"`
	Applied     []string    `json:"applied,omitempty"`
	Left        []string    `json:"left,omitempty"`
}

type Norm struct {
	ID       string `json:"id"`
	Modality string `json:"modality"`
	Target   string `json:"target"`
	Cost     int    `json:"cost"`
}

type Goal struct {
	Name  string `json:"name"`
	When  string `json:"when"`
	Worth int    `json:"worth"`
}

type Crew struct {
	Name    string   `json:"name"`
	Actions []string `json:"actions"`
}

type ScriptStep struct {
	T      int    `json:"t"`
	Action string `json:"action"`
}

type Mission struct {
	Title   string       `json:"title"`
	Talk    string       `json:"talk"`
	Steps   int          `json:"steps"`
	Script  []ScriptStep `json:"script"`
	Norms   []Norm       `json:"norms"`
	Goals   []Goal       `json:"goals"`
	Crews   []Crew       `json:"crews"`
	Facts   []string     `json:"facts"` // every fact named in the mission, in order of appearance
	Events  []Event      `json:"events"`
	Weighed *Event       `json:"weighed,omitempty"`
	Judge   *Event       `json:"judge,omitempty"`
}

// ParseTrace reads a whole trace into its missions.
func ParseTrace(r io.Reader) ([]Mission, error) {
	var ms []Mission
	sc := bufio.NewScanner(r)
	sc.Buffer(make([]byte, 1<<20), 1<<24)
	line := 0
	for sc.Scan() {
		line++
		raw := bytes.TrimSpace(sc.Bytes())
		if len(raw) == 0 {
			continue
		}
		var head struct {
			Ev string `json:"ev"`
		}
		if err := json.Unmarshal(raw, &head); err != nil {
			return nil, fmt.Errorf("trace line %d: %w", line, err)
		}
		if head.Ev == "run" {
			var m Mission
			if err := json.Unmarshal(raw, &m); err != nil {
				return nil, fmt.Errorf("trace line %d: %w", line, err)
			}
			ms = append(ms, m)
			continue
		}
		if len(ms) == 0 {
			return nil, fmt.Errorf("trace line %d: %q before any run", line, head.Ev)
		}
		m := &ms[len(ms)-1]
		switch head.Ev {
		case "setup":
			var s struct {
				Norms []Norm `json:"norms"`
				Goals []Goal `json:"goals"`
			}
			if err := json.Unmarshal(raw, &s); err != nil {
				return nil, fmt.Errorf("trace line %d: %w", line, err)
			}
			m.Norms, m.Goals = s.Norms, s.Goals
		case "crews":
			var s struct {
				Crews []Crew `json:"crews"`
			}
			if err := json.Unmarshal(raw, &s); err != nil {
				return nil, fmt.Errorf("trace line %d: %w", line, err)
			}
			m.Crews = s.Crews
		default:
			var e Event
			if err := json.Unmarshal(raw, &e); err != nil {
				return nil, fmt.Errorf("trace line %d: %w", line, err)
			}
			m.Events = append(m.Events, e)
			switch e.Ev {
			case "weighed":
				m.Weighed = &m.Events[len(m.Events)-1]
			case "judge":
				m.Judge = &m.Events[len(m.Events)-1]
			}
		}
	}
	if err := sc.Err(); err != nil {
		return nil, err
	}
	for i := range ms {
		ms[i].Facts = factsOf(&ms[i])
		// the pointers into Events may be stale after appends: set them again
		ms[i].Weighed, ms[i].Judge = nil, nil
		for j := range ms[i].Events {
			switch ms[i].Events[j].Ev {
			case "weighed":
				ms[i].Weighed = &ms[i].Events[j]
			case "judge":
				ms[i].Judge = &ms[i].Events[j]
			}
		}
	}
	return ms, nil
}

func factsOf(m *Mission) []string {
	seen := map[string]bool{}
	var fs []string
	add := func(f string) {
		if !seen[f] {
			seen[f] = true
			fs = append(fs, f)
		}
	}
	for _, e := range m.Events {
		for _, b := range e.Coordinator {
			add(b.Fact)
		}
		for _, c := range e.Crews {
			for _, b := range c.Beliefs {
				add(b.Fact)
			}
		}
		for _, x := range e.Effects {
			add(x.Fact)
		}
	}
	return fs
}
