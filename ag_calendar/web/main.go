package main

import (
	"bufio"
	_ "embed"
	"encoding/json"
	"flag"
	"fmt"
	"io"
	"log"
	"net/http"
	"os/exec"
	"path/filepath"
	"strings"
	"sync"
)

//go:embed index.html
var indexHTML string

type edoxaBridge struct {
	mu     sync.Mutex
	bin    string
	cmd    *exec.Cmd
	stdin  io.WriteCloser
	stdout *bufio.Scanner
}

func newEdoxaBridge(bin string) *edoxaBridge {
	return &edoxaBridge{bin: bin}
}

func (b *edoxaBridge) startLocked() error {
	if b.cmd != nil && b.cmd.Process != nil {
		_ = b.stdin.Close()
		_ = b.cmd.Process.Kill()
		_ = b.cmd.Wait()
	}
	cmd := exec.Command(b.bin, "--interactive")
	stdin, err := cmd.StdinPipe()
	if err != nil {
		return err
	}
	stdout, err := cmd.StdoutPipe()
	if err != nil {
		return err
	}
	cmd.Stderr = log.Writer()
	if err := cmd.Start(); err != nil {
		return err
	}
	b.cmd = cmd
	b.stdin = stdin
	b.stdout = bufio.NewScanner(stdout)
	return nil
}

func (b *edoxaBridge) reset() error {
	b.mu.Lock()
	defer b.mu.Unlock()
	return b.startLocked()
}

func (b *edoxaBridge) call(payload any) (map[string]any, error) {
	b.mu.Lock()
	defer b.mu.Unlock()

	if b.cmd == nil || b.cmd.Process == nil {
		if err := b.startLocked(); err != nil {
			return nil, fmt.Errorf("failed to start %s: %w", b.bin, err)
		}
	}

	raw, err := json.Marshal(payload)
	if err != nil {
		return nil, err
	}
	if _, err := fmt.Fprintf(b.stdin, "%s\n", raw); err != nil {
		// Retry once on broken pipe
		if err2 := b.startLocked(); err2 != nil {
			return nil, err
		}
		if _, err2 := fmt.Fprintf(b.stdin, "%s\n", raw); err2 != nil {
			return nil, err2
		}
	}

	var logs []string
	for b.stdout.Scan() {
		line := strings.TrimSpace(b.stdout.Text())
		if line == "" {
			continue
		}
		if strings.HasPrefix(line, "{") {
			var out map[string]any
			if err := json.Unmarshal([]byte(line), &out); err != nil {
				return nil, fmt.Errorf("invalid json from edoxa (%q): %w", line, err)
			}
			if len(logs) > 0 {
				out["logs"] = logs
			}
			return out, nil
		}
		logs = append(logs, line)
	}
	if err := b.stdout.Err(); err != nil {
		return nil, err
	}
	return nil, io.EOF
}

func writeJSON(w http.ResponseWriter, status int, v any) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(status)
	_ = json.NewEncoder(w).Encode(v)
}

func main() {
	addr := flag.String("addr", ":8080", "HTTP/HTTPS listen address")
	bin := flag.String("bin", filepath.Join("..", "calendar_society"), "Path to compiled calendar_society binary")
	tlsCert := flag.String("tls-cert", "", "Path to TLS certificate PEM file")
	tlsKey := flag.String("tls-key", "", "Path to TLS private key PEM file")
	redirectHTTP := flag.String("redirect-http", "", "Optional HTTP address (e.g. :80) to redirect to HTTPS")
	flag.Parse()

	absBin, err := filepath.Abs(*bin)
	if err != nil {
		log.Fatal(err)
	}
	bridge := newEdoxaBridge(absBin)

	mux := http.NewServeMux()
	mux.HandleFunc("GET /", func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "text/html; charset=utf-8")
		_, _ = io.WriteString(w, indexHTML)
	})

	mux.HandleFunc("POST /api/propose", func(w http.ResponseWriter, r *http.Request) {
		var req struct {
			ID        int    `json:"id"`
			Proponent string `json:"proponent"`
			Day       string `json:"day"`
			Hour      int    `json:"hour"`
		}
		if err := json.NewDecoder(r.Body).Decode(&req); err != nil {
			writeJSON(w, http.StatusBadRequest, map[string]any{"ok": false, "error": err.Error()})
			return
		}
		res, err := bridge.call(map[string]any{
			"cmd":       "propose",
			"id":        req.ID,
			"proponent": req.Proponent,
			"day":       req.Day,
			"hour":      req.Hour,
		})
		if err != nil {
			writeJSON(w, http.StatusInternalServerError, map[string]any{"ok": false, "error": err.Error()})
			return
		}
		writeJSON(w, http.StatusOK, res)
	})

	mux.HandleFunc("POST /api/schedule_year", func(w http.ResponseWriter, r *http.Request) {
		var req struct {
			Year int `json:"year"`
		}
		if err := json.NewDecoder(r.Body).Decode(&req); err != nil {
			writeJSON(w, http.StatusBadRequest, map[string]any{"ok": false, "error": err.Error()})
			return
		}
		res, err := bridge.call(map[string]any{"cmd": "schedule_year", "year": req.Year})
		if err != nil {
			writeJSON(w, http.StatusInternalServerError, map[string]any{"ok": false, "error": err.Error()})
			return
		}
		writeJSON(w, http.StatusOK, res)
	})

	mux.HandleFunc("POST /api/relax_year", func(w http.ResponseWriter, r *http.Request) {
		var req struct {
			Year int `json:"year"`
		}
		if err := json.NewDecoder(r.Body).Decode(&req); err != nil {
			writeJSON(w, http.StatusBadRequest, map[string]any{"ok": false, "error": err.Error()})
			return
		}
		res, err := bridge.call(map[string]any{"cmd": "relax_year", "year": req.Year})
		if err != nil {
			writeJSON(w, http.StatusInternalServerError, map[string]any{"ok": false, "error": err.Error()})
			return
		}
		writeJSON(w, http.StatusOK, res)
	})

	mux.HandleFunc("POST /api/step_bdi", func(w http.ResponseWriter, r *http.Request) {
		var req struct {
			Agent string `json:"agent"`
		}
		if err := json.NewDecoder(r.Body).Decode(&req); err != nil {
			writeJSON(w, http.StatusBadRequest, map[string]any{"ok": false, "error": err.Error()})
			return
		}
		res, err := bridge.call(map[string]any{"cmd": "step_bdi", "agent": req.Agent})
		if err != nil {
			writeJSON(w, http.StatusInternalServerError, map[string]any{"ok": false, "error": err.Error()})
			return
		}
		writeJSON(w, http.StatusOK, res)
	})

	mux.HandleFunc("GET /api/beliefs", func(w http.ResponseWriter, r *http.Request) {
		agent := r.URL.Query().Get("agent")
		if agent == "" {
			agent = "alice"
		}
		res, err := bridge.call(map[string]any{"cmd": "beliefs", "agent": agent})
		if err != nil {
			writeJSON(w, http.StatusInternalServerError, map[string]any{"ok": false, "error": err.Error()})
			return
		}
		writeJSON(w, http.StatusOK, res)
	})

	mux.HandleFunc("POST /api/reset", func(w http.ResponseWriter, r *http.Request) {
		if err := bridge.reset(); err != nil {
			writeJSON(w, http.StatusInternalServerError, map[string]any{"ok": false, "error": err.Error()})
			return
		}
		writeJSON(w, http.StatusOK, map[string]any{"ok": true})
	})

	if *tlsCert != "" && *tlsKey != "" {
		if *redirectHTTP != "" {
			go func() {
				redir := http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
					host := strings.Split(r.Host, ":")[0]
					if host == "" {
						host = "agc.orb.local"
					}
					target := "https://" + host + r.URL.RequestURI()
					http.Redirect(w, r, target, http.StatusMovedPermanently)
				})
				log.Printf("HTTP->HTTPS redirect listening on %s", *redirectHTTP)
				if err := http.ListenAndServe(*redirectHTTP, redir); err != nil {
					log.Printf("HTTP redirect server stopped: %v", err)
				}
			}()
		}
		log.Printf("Calendar Edoxa Web UI listening on https://localhost%s (binary: %s)", *addr, absBin)
		log.Fatal(http.ListenAndServeTLS(*addr, *tlsCert, *tlsKey, mux))
	}

	log.Printf("Calendar Edoxa Web UI listening on http://localhost%s (binary: %s)", *addr, absBin)
	log.Fatal(http.ListenAndServe(*addr, mux))
}
