package main

import (
	"bytes"
	"encoding/json"
	"errors"
	"fmt"
	"math/rand"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"sync/atomic"
	"testing"
)

func fill(t *testing.T, dir string, files map[string][]byte) {
	t.Helper()
	for p, b := range files {
		to := filepath.Join(dir, filepath.FromSlash(p))
		os.MkdirAll(filepath.Dir(to), 0o755)
		if err := os.WriteFile(to, b, 0o644); err != nil {
			t.Fatal(err)
		}
	}
}
func alikeDirs(t *testing.T, game string, files map[string][]byte) {
	t.Helper()
	for p, b := range files {
		x, err := os.ReadFile(filepath.Join(game, filepath.FromSlash(p)))
		if err != nil || !bytes.Equal(x, b) {
			t.Fatalf("%s is not as it was made: %v", p, err)
		}
	}
}

// A pretended GitHub: private, sends one on to another address for the files, and its line breaks now and then.
func hubFor(t *testing.T, out string, releases *[]int, breaks *atomic.Int64) (*httptest.Server, *atomic.Int64) {
	sent := &atomic.Int64{}
	files := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, q *http.Request) {
		if q.Header.Get("Authorization") != "" {
			t.Error("the key went to another address")
		}
		b, err := os.ReadFile(filepath.Join(out, filepath.Base(q.URL.Path)))
		if err != nil {
			w.WriteHeader(404)
			return
		}
		from, to := 0, len(b)-1
		if r := q.Header.Get("Range"); r != "" {
			p := strings.Split(strings.TrimPrefix(r, "bytes="), "-")
			from, _ = strconv.Atoi(p[0])
			to, _ = strconv.Atoi(p[1])
			w.Header().Set("Content-Length", strconv.Itoa(to-from+1))
			w.WriteHeader(206)
		}
		b = b[from : to+1]
		if breaks.Add(-1)%2 == 1 && breaks.Load() >= 0 && len(b) > 10 {
			b = b[:len(b)/3]
			sent.Add(int64(len(b)))
			w.Write(b)
			panic(http.ErrAbortHandler)
		}
		sent.Add(int64(len(b)))
		w.Write(b)
	}))
	t.Cleanup(files.Close)
	api := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, q *http.Request) {
		if q.Header.Get("Authorization") != "Bearer good" {
			w.WriteHeader(404)
			return
		}
		p := strings.Split(strings.Trim(q.URL.Path, "/"), "/")
		if p[0] == "asset" {
			http.Redirect(w, q, files.URL+"/"+p[1]+"/"+p[2], 302)
			return
		}
		n := (*releases)[len(*releases)-1]
		if p[len(p)-1] != "latest" {
			n, _ = strconv.Atoi(strings.TrimPrefix(p[len(p)-1], "game-"))
		}
		v := release{Tag: fmt.Sprintf("game-%d", n)}
		add := func(name, at string) {
			v.Assets = append(v.Assets, struct {
				Name string `json:"name"`
				URL  string `json:"url"`
			}{name, "http://" + q.Host + "/asset/" + at})
		}
		add("manifest.json", fmt.Sprintf("%d/manifest-%d.json", n, n))
		for i := 0; i < 9; i++ {
			f := fmt.Sprintf("game-%d-%d.pack", n, i)
			if _, err := os.Stat(filepath.Join(out, f)); err == nil {
				add(f, fmt.Sprintf("%d/%s", n, f))
			}
		}
		json.NewEncoder(w).Encode(v)
	}))
	t.Cleanup(api.Close)
	return api, sent
}

func TestWhole(t *testing.T) {
	luck := rand.New(rand.NewSource(3))
	noise := func(n int) []byte { b := make([]byte, n); luck.Read(b); return b }
	game, out, home := t.TempDir(), t.TempDir(), t.TempDir()
	var releases []int
	breaks := &atomic.Int64{}
	files := map[string][]byte{"ForARide.exe": noise(300_000), "ForARide/Content/Paks/big.ucas": noise(60 << 20), "ForARide/Data/forest.ride": noise(3 << 20), "ForARide/Data/empty.txt": {}, "ForARide/old.dat": noise(700_000)}
	fill(t, game, files)
	fill(t, game, map[string][]byte{"ForARide.pdb": noise(9 << 20)})
	step := func(name string) *Manifest {
		t.Helper()
		before := ""
		if n := len(releases); n > 0 {
			before = filepath.Join(out, fmt.Sprintf("manifest-%d.json", releases[n-1]))
		}
		m, err := publish(game, out, before, "ForARide.exe", name, "abc", 20<<20)
		if err != nil {
			t.Fatal(err)
		}
		os.Rename(filepath.Join(out, "manifest.json"), filepath.Join(out, fmt.Sprintf("manifest-%d.json", m.Version)))
		releases = append(releases, m.Version)
		return m
	}
	step("the first")
	api, sent := hubFor(t, out, &releases, breaks)
	src := &hub{repo: "a/b", key: "good", api: api.URL, ids: map[string]string{}}
	get := func(look bool) *Manifest {
		t.Helper()
		m, err := latest(src)
		if err != nil {
			t.Fatal(err)
		}
		p := &Progress{}
		if err := bring(src, m, home, p, look); err != nil {
			t.Fatal(err)
		}
		if p.Done.Load() != p.Total.Load() || p.Files.Load() != 0 {
			t.Fatalf("progress says %d of %d, %d files left", p.Done.Load(), p.Total.Load(), p.Files.Load())
		}
		return m
	}
	breaks.Store(16)
	get(false)
	at := filepath.Join(home, "game")
	alikeDirs(t, at, files)
	if _, err := os.Stat(filepath.Join(at, "ForARide.pdb")); err == nil {
		t.Error("the .pdb came along")
	}
	fill(t, at, map[string][]byte{"ForARide/Saved/Ride.txt": []byte("mine")})
	// A few bytes slipped into the big file, one file gone, one new: only a little may be fetched.
	b := files["ForARide/Content/Paks/big.ucas"]
	b = append(append(append([]byte{}, b[:30<<20]...), noise(1000)...), b[30<<20:]...)
	files["ForARide/Content/Paks/big.ucas"] = b
	delete(files, "ForARide/old.dat")
	os.Remove(filepath.Join(game, "ForARide", "old.dat"))
	files["ForARide/Data/new.txt"] = []byte("hello")
	fill(t, game, files)
	m := step("the second")
	sent.Store(0)
	get(false)
	alikeDirs(t, at, files)
	if n := sent.Load(); n > 9<<20 {
		t.Errorf("%d bytes for a small change", n)
	} else {
		t.Logf("a small change in a 60 MB file: %.1f MB", float64(n)/1e6)
	}
	if _, err := os.Stat(filepath.Join(at, "ForARide", "old.dat")); err == nil {
		t.Error("the old file is still there")
	}
	if string(must(os.ReadFile(filepath.Join(at, "ForARide", "Saved", "Ride.txt")))) != "mine" {
		t.Error("a saved game was touched")
	}
	if _, err := publish(game, out, filepath.Join(out, "manifest-2.json"), "ForARide.exe", "", "", 20<<20); !errors.Is(err, errNothing) {
		t.Errorf("nothing was new: %v", err)
	}
	delete(files, "ForARide/Data/new.txt")
	os.Remove(filepath.Join(game, "ForARide", "Data", "new.txt"))
	step("one file less")
	get(false)
	if _, err := os.Stat(filepath.Join(at, "ForARide", "Data", "new.txt")); err == nil {
		t.Error("a file that is no longer part of the game is still there")
	}
	// Somebody spoiled an installed file without changing its size: looking closer finds it, and so does an update that wants to use it.
	spoil := func() {
		p := filepath.Join(at, "ForARide", "Content", "Paks", "big.ucas")
		x := must(os.ReadFile(p))
		for i := 0; i < 50; i++ {
			x[10<<20+i] ^= 255
		}
		os.WriteFile(p, x, 0o644)
	}
	spoil()
	sent.Store(0)
	get(true)
	alikeDirs(t, at, files)
	if sent.Load() > 9<<20 {
		t.Error("mending fetched too much")
	}
	spoil()
	files["ForARide/Content/Paks/big.ucas"] = append(b, noise(100)...)
	fill(t, game, files)
	step("the third")
	get(false)
	alikeDirs(t, at, files)
	// The power goes in the middle of the swap.
	files["ForARide/Data/forest.ride"] = noise(3 << 20)
	files["ForARide.exe"] = noise(300_000)
	fill(t, game, files)
	m = step("the fourth")
	os.MkdirAll(filepath.Join(home, "new", "files", "ForARide", "Data"), 0o755)
	os.WriteFile(filepath.Join(home, "new", "files", "ForARide", "Data", "forest.ride"), files["ForARide/Data/forest.ride"], 0o644)
	os.WriteFile(filepath.Join(at, "ForARide.exe"), files["ForARide.exe"], 0o644)
	j, _ := json.Marshal(m)
	os.WriteFile(filepath.Join(home, "new", "swap.json"), j, 0o644)
	if err := swap(home); err != nil {
		t.Fatal(err)
	}
	alikeDirs(t, at, files)
	if v := installed(home); v == nil || v.Version != 5 {
		t.Error("not the fourth version")
	}
	// Wrong key, and lists that want to reach outside.
	src.key = "bad"
	if _, err := src.Latest(); !errors.Is(err, errKey) {
		t.Errorf("a wrong key: %v", err)
	}
	for _, p := range []string{"../x", "/x", "a/../../x", "c:/x", "a\\b", "", "a/./b", "a. /b"} {
		if safe(p) == nil {
			t.Errorf("%q was let through", p)
		}
	}
	for _, p := range []string{"a/b.txt", "For a Ride/x y.pak", "..a/b"} {
		if safe(p) != nil {
			t.Errorf("%q was refused", p)
		}
	}
	// A public place, without a key: plain links that lead on to another address.
	files2 := http.FileServer(http.Dir(out))
	far := httptest.NewServer(files2)
	defer far.Close()
	near := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if _, err := os.Stat(filepath.Join(out, filepath.Base(r.URL.Path))); err != nil || r.Header.Get("Authorization") != "" {
			http.NotFound(w, r)
			return
		}
		http.Redirect(w, r, far.URL+"/"+filepath.Base(r.URL.Path), http.StatusFound)
	}))
	defer near.Close()
	open_, third := plain{near.URL + "/a/b/releases/"}, t.TempDir()
	os.WriteFile(filepath.Join(out, "manifest.json"), j, 0o644)
	if m, err := open_.Latest(); err != nil {
		t.Error(err)
	} else if err := bring(open_, m, third, &Progress{}, false); err != nil {
		t.Error(err)
	}
	alikeDirs(t, filepath.Join(third, "game"), files)
	if s, _ := open("github:a/b", ""); s != (Source)(plain{"https://github.com/a/b/releases/"}) {
		t.Error("without a key it should take the plain links")
	}
	folder := folder{out}
	os.WriteFile(filepath.Join(out, "manifest.json"), j, 0o644)
	other := t.TempDir()
	if m, err := folder.Latest(); err != nil {
		t.Error(err)
	} else if err := bring(folder, m, other, &Progress{}, false); err != nil {
		t.Error(err)
	}
	alikeDirs(t, filepath.Join(other, "game"), files)
}
func must(b []byte, err error) []byte {
	if err != nil {
		panic(err)
	}
	return b
}

// Maps and sounds go up pressed together, also on top of a version from before that was known.
func TestPressed(t *testing.T) {
	game, out, home := t.TempDir(), t.TempDir(), t.TempDir()
	luck := rand.New(rand.NewSource(5))
	soft := func(n int) []byte {
		b := make([]byte, n)
		for i := range b {
			b[i] = byte(luck.Intn(6))
		}
		return b
	}
	hard := make([]byte, 3<<20)
	luck.Read(hard)
	files := map[string][]byte{"ForARide.exe": hard, "ForARide/Data/world.ride": soft(9 << 20)}
	size := func(v int) (n int64) {
		all, _ := filepath.Glob(filepath.Join(out, fmt.Sprintf("game-%d-*.pack", v)))
		for _, f := range all {
			s, _ := os.Stat(f)
			n += s.Size()
		}
		return
	}
	step := func(before string, old bool) {
		t.Helper()
		loose = old
		defer func() { loose = false }()
		fill(t, game, files)
		if _, err := publish(game, out, before, "ForARide.exe", "x", "abc", 20<<20); err != nil {
			t.Fatal(err)
		}
		src := folder{out}
		m, err := src.Latest()
		if err != nil {
			t.Fatal(err)
		}
		p := &Progress{}
		if err := bring(src, m, home, p, false); err != nil {
			t.Fatal(err)
		}
		if p.Done.Load() != p.Total.Load() {
			t.Fatal("not counted right", p.Done.Load(), p.Total.Load())
		}
		alikeDirs(t, filepath.Join(home, "game"), files)
	}
	step("", true)
	if size(1) != 12<<20 {
		t.Fatal("version 1 is to be as it was", size(1))
	}
	files["ForARide/Data/more.ride"] = soft(8 << 20)
	step(filepath.Join(out, "manifest.json"), false)
	if n := size(2); n < 1<<20 || n > 4<<20 {
		t.Fatal("eight megabytes of a map came to", n)
	}
	home = t.TempDir() // somebody new, who gets old and new parts
	files["ForARide/Data/third.ride"] = soft(2 << 20)
	step(filepath.Join(out, "manifest.json"), false)
	b := soft(5000)
	if _, err := loosen(press(b), 4999); err == nil {
		t.Fatal("too long is not seen")
	}
	if _, err := loosen(press(b), 5001); err == nil {
		t.Fatal("too short is not seen")
	}
	if press(hard[:1<<20]) != nil {
		t.Fatal("what cannot be pressed should stay")
	}
}
