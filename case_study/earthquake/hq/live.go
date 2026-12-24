package main

// GET /api/live?workers=W&quantum=Q&pace=P runs earthquake.edoxa and streams it
// as Server-Sent Events while it runs:
//
//	event: start   {"workers":W,"quantum":Q,"pace":P}
//	event: trace   one line of the trace, as the program wrote it
//	event: report  one line of what the program printed (a JSON string)
//	event: done    the whole run, parsed, as GET /api/run gives it
//	event: fail    {"error": "..."}
//
// The program writes the trace to a file (EARTHQUAKE_TRACE); the server reads
// what has been added to it every few milliseconds, and sends each complete
// line. With pace P the program waits P milliseconds after each line
// (EARTHQUAKE_PACE), so that one can follow it; the trace is the same.

import (
	"bufio"
	"bytes"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"os/exec"
	"strconv"
	"sync"
	"time"
)

const maxPace = 3000

// sse writes events to a client; it is safe for several goroutines.
type sse struct {
	mu sync.Mutex
	w  http.ResponseWriter
	f  http.Flusher
}

func (s *sse) send(event string, data []byte) error {
	s.mu.Lock()
	defer s.mu.Unlock()
	if _, err := fmt.Fprintf(s.w, "event: %s\ndata: %s\n\n", event, data); err != nil {
		return err
	}
	s.f.Flush()
	return nil
}

func (s *sse) sendJSON(event string, v any) error {
	b, err := json.Marshal(v)
	if err != nil {
		return err
	}
	return s.send(event, b)
}

// follower returns the complete lines added to a file since the last call.
type follower struct {
	f       *os.File
	partial []byte
}

func (fl *follower) lines() ([][]byte, error) {
	buf := make([]byte, 64*1024)
	var out [][]byte
	for {
		n, err := fl.f.Read(buf)
		if n > 0 {
			fl.partial = append(fl.partial, buf[:n]...)
			for {
				i := bytes.IndexByte(fl.partial, '\n')
				if i < 0 {
					break
				}
				line := bytes.TrimSpace(fl.partial[:i])
				if len(line) > 0 {
					out = append(out, append([]byte(nil), line...))
				}
				fl.partial = fl.partial[i+1:]
			}
		}
		if errors.Is(err, io.EOF) || (err == nil && n == 0) {
			return out, nil
		}
		if err != nil {
			return out, err
		}
	}
}

func (h *hq) live(w http.ResponseWriter, r *http.Request) {
	fl, ok := w.(http.Flusher)
	if !ok {
		http.Error(w, "streaming is not supported", http.StatusInternalServerError)
		return
	}
	workers, quantum := intParam(r, "workers"), intParam(r, "quantum")
	pace := min(intParam(r, "pace"), maxPace)

	w.Header().Set("Content-Type", "text/event-stream")
	w.Header().Set("Cache-Control", "no-cache")
	w.Header().Set("X-Accel-Buffering", "no")
	ev := &sse{w: w, f: fl}
	fail := func(err error) { _ = ev.sendJSON("fail", map[string]string{"error": err.Error()}) }

	h.mu.Lock()
	err := h.build()
	h.mu.Unlock()
	if err != nil {
		fail(err)
		return
	}

	tf, err := os.CreateTemp("", "earthquake-live-*.jsonl")
	if err != nil {
		fail(err)
		return
	}
	defer os.Remove(tf.Name())
	defer tf.Close()

	args := []string{}
	if workers > 0 {
		args = append(args, "--workers", strconv.Itoa(workers))
	}
	if quantum > 0 {
		args = append(args, "--quantum", strconv.Itoa(quantum))
	}
	// the run ends with the client: closing the page stops the program
	ctx, cancel := context.WithTimeout(r.Context(), 15*time.Minute)
	defer cancel()
	cmd := exec.CommandContext(ctx, h.bin, args...)
	cmd.Dir = h.dir
	cmd.Env = append(os.Environ(), "EARTHQUAKE_TRACE="+tf.Name(), "EARTHQUAKE_PACE="+strconv.Itoa(pace))
	stdout, err := cmd.StdoutPipe()
	if err != nil {
		fail(err)
		return
	}
	cmd.Stderr = cmd.Stdout

	_ = ev.sendJSON("start", map[string]int{"workers": workers, "quantum": quantum, "pace": pace})
	start := time.Now()
	if err := cmd.Start(); err != nil {
		fail(err)
		return
	}

	// what the program prints, line by line
	var report bytes.Buffer
	var reportMu sync.Mutex
	printed := make(chan struct{})
	go func() {
		defer close(printed)
		sc := bufio.NewScanner(stdout)
		for sc.Scan() {
			line := sc.Text()
			reportMu.Lock()
			report.WriteString(line + "\n")
			reportMu.Unlock()
			_ = ev.sendJSON("report", line)
		}
	}()
	exited := make(chan error, 1)
	go func() {
		<-printed // Wait closes the pipe: read all of it first
		exited <- cmd.Wait()
	}()

	follow := &follower{f: tf}
	var raw bytes.Buffer
	flush := func() error {
		ls, err := follow.lines()
		for _, l := range ls {
			raw.Write(l)
			raw.WriteByte('\n')
			if err := ev.send("trace", l); err != nil {
				return err
			}
		}
		return err
	}
	tick := time.NewTicker(25 * time.Millisecond)
	defer tick.Stop()
	for {
		select {
		case <-ctx.Done():
			return
		case <-tick.C:
			if err := flush(); err != nil {
				return
			}
		case err := <-exited:
			elapsed := time.Since(start)
			if ferr := flush(); ferr != nil {
				return
			}
			reportMu.Lock()
			rep := report.String()
			reportMu.Unlock()
			if err != nil {
				fail(fmt.Errorf("earthquake: %v\n%s", err, rep))
				return
			}
			h.mu.Lock()
			run, err := h.recordLocked(raw.Bytes(), rep, start, elapsed, workers, quantum)
			h.mu.Unlock()
			if err != nil {
				fail(err)
				return
			}
			_ = ev.sendJSON("done", run)
			return
		}
	}
}
