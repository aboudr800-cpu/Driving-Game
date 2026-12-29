// Starts For a Ride, and brings it up to date first. Friends get this one program and two small files beside it: where.txt says where the game is to be had, key.txt lets them have it.
//
//	launcher                                       the window
//	launcher publish <game folder> <out folder> -before <last manifest.json> -start <program> -name "<what is new>" -commit <id>
//	launcher update                                without a window, for checks
package main

import (
	"crypto/rand"
	"embed"
	"encoding/hex"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"net"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"sync"
	"time"
)

//go:embed page.html
var page []byte

//go:embed fonts/*.woff2
var fonts embed.FS // the lettering of the game's own menu

func fail(err error) { fmt.Fprintln(os.Stderr, err); os.Exit(1) }
func line(p string) string {
	b, _ := os.ReadFile(p)
	return strings.TrimSpace(strings.TrimPrefix(string(b), "\uFEFF"))
}

func main() {
	if len(os.Args) > 3 && os.Args[1] == "publish" {
		f := flag.NewFlagSet("publish", flag.ExitOnError)
		before, start, name, commit, size := f.String("before", "", ""), f.String("start", "", ""), f.String("name", "", ""), f.String("commit", "", ""), f.Int64("pack", 1900<<20, "")
		f.Parse(os.Args[4:])
		if _, err := publish(os.Args[2], os.Args[3], *before, *start, *name, *commit, *size); errors.Is(err, errNothing) {
			fmt.Println(err)
			os.Exit(3)
		} else if err != nil {
			fail(err)
		}
		return
	}
	exe, err := os.Executable()
	if err != nil {
		fail(err)
	}
	here := filepath.Dir(exe)
	dir := filepath.Join(here, "For a Ride")
	if d := os.Getenv("RIDE_DIR"); d != "" {
		here, dir = d, filepath.Join(d, "For a Ride")
	}
	if len(os.Args) > 1 && os.Args[1] == "update" {
		src, err := open(line(filepath.Join(here, "where.txt")), line(filepath.Join(here, "key.txt")))
		if err != nil {
			fail(err)
		}
		m, err := latest(src)
		if err != nil {
			fail(err)
		}
		p := &Progress{}
		if err := bring(src, m, dir, p, false); err != nil {
			fail(err)
		}
		fmt.Printf("version %d, %d bytes fetched\n", m.Version, p.Done.Load())
		return
	}
	window(here, dir)
}

// The window is a page in the browser that every Windows has, without its bars.
type state struct {
	Phase   string  `json:"phase"` // looking, fetching, building, ready, running, trouble
	Part    float64 `json:"part"`
	Speed   float64 `json:"speed"`
	Left    float64 `json:"left"`
	Total   int64   `json:"total"` // Part: 0 to 1; Speed: bytes a second; Left: seconds
	Version int     `json:"version"`
	Name    string  `json:"name"`
	Trouble string  `json:"trouble"`
	Can     bool    `json:"can"` // Can: there is a version one could drive
}

func window(here, dir string) {
	var mu sync.Mutex
	s := state{Phase: "looking"}
	set := func(f func(*state)) { mu.Lock(); f(&s); mu.Unlock() }
	seen := time.Now()
	busy := false
	work := func(look bool) {
		mu.Lock()
		if busy {
			mu.Unlock()
			return
		}
		busy = true
		s = state{Phase: "looking"}
		mu.Unlock()
		defer set(func(*state) { busy = false })
		now := installed(dir)
		if now != nil {
			set(func(s *state) { s.Can, s.Version, s.Name = true, now.Version, now.Name })
		}
		bad := func(err error) {
			set(func(s *state) {
				s.Phase, s.Trouble = "trouble", err.Error()
				if now != nil && !errors.Is(err, errKey) {
					s.Trouble = "No new version could be fetched just now. You can drive the one you have. (" + err.Error() + ")"
				}
			})
		}
		src, err := open(line(filepath.Join(here, "where.txt")), line(filepath.Join(here, "key.txt")))
		if err != nil {
			bad(err)
			return
		}
		m, err := latest(src)
		if err != nil {
			bad(err)
			return
		}
		if now == nil || now.Version != m.Version || look {
			p := &Progress{}
			end := make(chan struct{})
			set(func(s *state) { s.Phase, s.Version, s.Name = "fetching", m.Version, m.Name })
			go func() {
				var was int64
				var fast float64
				for {
					select {
					case <-end:
						return
					case <-time.After(500 * time.Millisecond):
					}
					d, t := p.Done.Load(), p.Total.Load()
					fast += (float64(d-was)*2 - fast) * .25
					was = d
					set(func(s *state) {
						s.Total = t
						if t > 0 {
							s.Part = float64(d) / float64(t)
						}
						s.Speed = fast
						if fast > 1 {
							s.Left = float64(t-d) / fast
						}
						if t > 0 && d >= t {
							s.Phase = "building"
						}
					})
				}
			}()
			err := bring(src, m, dir, p, look)
			close(end)
			if err != nil {
				bad(err)
				return
			}
		}
		set(func(s *state) { s.Phase, s.Part, s.Can, s.Version, s.Name = "ready", 1, true, m.Version, m.Name })
	}
	secret := make([]byte, 16)
	rand.Read(secret)
	at := "/" + hex.EncodeToString(secret) + "/"
	quit := make(chan struct{}, 1)
	mux := http.NewServeMux()
	mux.HandleFunc(at, func(w http.ResponseWriter, q *http.Request) {
		mu.Lock()
		seen = time.Now()
		mu.Unlock()
		w.Header().Set("Cache-Control", "no-store")
		switch strings.TrimPrefix(q.URL.Path, at) {
		case "":
			w.Header().Set("Content-Type", "text/html; charset=utf-8")
			w.Write(page)
		case "state":
			mu.Lock()
			b, _ := json.Marshal(s)
			mu.Unlock()
			w.Header().Set("Content-Type", "application/json")
			w.Write(b)
		case "barlow-500.woff2", "barlow-700i.woff2":
			b, _ := fonts.ReadFile("fonts/" + strings.TrimPrefix(q.URL.Path, at))
			w.Header().Set("Content-Type", "font/woff2")
			w.Write(b)
		case "cover": // a picture out of the game itself
			b, err := os.ReadFile(filepath.Join(dir, "game", "ForARide", "Data", "cover.jpg"))
			if err != nil {
				http.NotFound(w, q)
				return
			}
			w.Header().Set("Content-Type", "image/jpeg")
			w.Write(b)
		case "again":
			if q.Method == "POST" {
				go work(false)
			}
		case "mend":
			if q.Method == "POST" {
				go work(true)
			}
		case "drive":
			if q.Method != "POST" {
				return
			}
			mu.Lock()
			if busy || s.Phase == "running" {
				mu.Unlock()
				return
			}
			s.Phase = "running"
			mu.Unlock()
			m := installed(dir)
			if m == nil {
				set(func(s *state) { s.Phase, s.Trouble = "trouble", "The game is not here yet." })
				return
			}
			p := filepath.Join(dir, "game", filepath.FromSlash(m.Start))
			c := exec.Command(p)
			c.Dir = filepath.Dir(p)
			if err := c.Start(); err != nil {
				set(func(s *state) { s.Phase, s.Trouble = "trouble", "The game would not start: "+err.Error() })
				return
			}
			go func() { time.Sleep(4 * time.Second); quit <- struct{}{} }()
		default:
			http.NotFound(w, q)
		}
	})
	l, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		fail(err)
	}
	go http.Serve(l, mux)
	go work(false)
	url := "http://" + l.Addr().String() + at
	show(url, dir)
	for {
		select {
		case <-quit:
			return
		case <-time.After(time.Second):
		}
		mu.Lock()
		gone := time.Since(seen) > 12*time.Second && !busy
		mu.Unlock()
		if gone {
			return
		}
	} // the window has been closed; a download is finished all the same
}
func show(url, dir string) {
	if os.Getenv("RIDE_QUIET") != "" {
		fmt.Println(url)
		return
	}
	for _, base := range []string{os.Getenv("ProgramFiles(x86)"), os.Getenv("ProgramFiles")} {
		e := filepath.Join(base, "Microsoft", "Edge", "Application", "msedge.exe")
		if _, err := os.Stat(e); base != "" && err == nil {
			if exec.Command(e, "--app="+url, "--window-size=1100,660", "--user-data-dir="+filepath.Join(dir, "window"), "--no-first-run", "--no-default-browser-check").Start() == nil {
				return
			}
		}
	}
	if err := exec.Command("rundll32", "url.dll,FileProtocolHandler", url).Start(); err != nil {
		fmt.Println("Open this in a browser:", url)
	}
}
