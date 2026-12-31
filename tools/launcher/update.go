// Brings a folder to the state of a list of files: what is there already is used again, only the rest is fetched, everything is checked, and nothing of the old version is touched before all of the new one is there.
package main

import (
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"sort"
	"sync"
	"sync/atomic"
	"time"
)

type Progress struct{ Total, Done, Files atomic.Int64 } // bytes to fetch, bytes fetched, files still to put together
type place struct {
	file string
	at   int64
}

const together, lines = 16 << 20, 6 // parts that lie side by side are fetched in one go; so many at once

func installed(dir string) *Manifest {
	r, err := os.Open(filepath.Join(dir, "installed.json"))
	if err != nil {
		return nil
	}
	defer r.Close()
	m, err := read(r)
	if err != nil {
		return nil
	}
	return m
}

// look: do not believe the old files, read every one of them.
func update(src Source, m *Manifest, dir string, p *Progress, look bool) error {
	if err := m.check(); err != nil {
		return err
	}
	if err := swap(dir); err != nil {
		return err
	} // one that was broken off
	game, fresh := filepath.Join(dir, "game"), filepath.Join(dir, "new")
	store := filepath.Join(fresh, "parts")
	if err := os.MkdirAll(store, 0o755); err != nil {
		return err
	}
	// What there is: parts of the installed files, where they still are what they should be, and parts left from a download that was broken off.
	have, good, old, same := map[string]place{}, map[string]bool{}, installed(dir), map[string]bool{}
	if old != nil {
		for _, f := range old.Files {
			on := filepath.Join(game, filepath.FromSlash(f.Path))
			st, err := os.Stat(on)
			if err != nil || st.Size() != f.Size {
				continue
			}
			var r *os.File
			if look {
				if r, err = os.Open(on); err != nil {
					continue
				}
			}
			var at int64
			all := true
			for _, i := range f.Parts {
				q := old.Parts[i]
				ok := true
				if look {
					b := make([]byte, q.Size)
					_, err := r.ReadAt(b, at)
					ok = err == nil && hashOf(b) == q.Hash
					all = all && ok
				}
				if _, there := have[q.Hash]; ok && !there {
					have[q.Hash] = place{on, at}
				}
				at += q.Size
			}
			if r != nil {
				r.Close()
			}
			good[f.Path] = all
		}
	}
	kept := map[string]*File{}
	if old != nil {
		for i := range old.Files {
			kept[old.Files[i].Path] = &old.Files[i]
		}
	}
	alike := func(f File) bool {
		o := kept[f.Path]
		if o == nil || o.Size != f.Size || len(o.Parts) != len(f.Parts) {
			return false
		}
		for i := range f.Parts {
			if old.Parts[o.Parts[i]].Hash != m.Parts[f.Parts[i]].Hash {
				return false
			}
		}
		return good[f.Path]
	}
	want := map[int]bool{}
	for _, f := range m.Files {
		if alike(f) {
			same[f.Path] = true
			continue
		}
		p.Files.Add(1)
		for _, i := range f.Parts {
			want[i] = true
		}
	}
	var miss []int
	seen := map[string]bool{}
	for i := range want {
		q := m.Parts[i]
		if seen[q.Hash] {
			continue
		}
		seen[q.Hash] = true
		if st, err := os.Stat(filepath.Join(store, q.Hash)); err == nil && st.Size() == q.Size {
			have[q.Hash] = place{filepath.Join(store, q.Hash), 0}
			continue
		}
		if _, ok := have[q.Hash]; !ok {
			miss = append(miss, i)
			p.Total.Add(q.sent())
		}
	}
	if err := fetch(src, m, miss, store, p); err != nil {
		return err
	}
	for _, i := range miss {
		have[m.Parts[i].Hash] = place{filepath.Join(store, m.Parts[i].Hash), 0}
	}
	// Put the changed files together beside the old ones.
	made := filepath.Join(fresh, "files")
	os.RemoveAll(made)
	for _, f := range m.Files {
		if same[f.Path] {
			continue
		}
		to := filepath.Join(made, filepath.FromSlash(f.Path))
		if err := os.MkdirAll(filepath.Dir(to), 0o755); err != nil {
			return err
		}
		if err := join(m, f, have, to); err != nil {
			return err
		}
		p.Files.Add(-1)
	}
	b, err := json.Marshal(m)
	if err != nil {
		return err
	}
	tmp := filepath.Join(fresh, "swap.tmp")
	if err := os.WriteFile(tmp, b, 0o644); err != nil {
		return err
	}
	if err := os.Rename(tmp, filepath.Join(fresh, "swap.json")); err != nil {
		return err
	}
	return swap(dir)
}

// swap puts the finished files in the place of the old ones. It is quick, and when the power goes in the middle of it the next start does the rest.
func swap(dir string) error {
	game, fresh := filepath.Join(dir, "game"), filepath.Join(dir, "new")
	r, err := os.Open(filepath.Join(fresh, "swap.json"))
	if err != nil {
		return nil
	}
	m, err := read(r)
	r.Close()
	if err != nil {
		return os.Remove(filepath.Join(fresh, "swap.json"))
	}
	stay := map[string]bool{}
	for _, f := range m.Files {
		stay[f.Path] = true
		from, to := filepath.Join(fresh, "files", filepath.FromSlash(f.Path)), filepath.Join(game, filepath.FromSlash(f.Path))
		if _, err := os.Stat(from); err != nil {
			continue
		}
		if err := os.MkdirAll(filepath.Dir(to), 0o755); err != nil {
			return err
		}
		for try := 0; ; try++ {
			if err = os.Rename(from, to); err == nil {
				break
			}
			if try > 12 {
				return fmt.Errorf("%s is in use. Is the game still running?", f.Path)
			}
			time.Sleep(250 * time.Millisecond)
		}
	}
	if old := installed(dir); old != nil {
		for _, f := range old.Files {
			if !stay[f.Path] {
				os.Remove(filepath.Join(game, filepath.FromSlash(f.Path)))
			}
		}
	} // only what came with an older version is taken away: saved games and pictures are nobody's business
	if err := os.Rename(filepath.Join(fresh, "swap.json"), filepath.Join(dir, "installed.json")); err != nil {
		return err
	}
	return os.RemoveAll(fresh)
}

func fetch(src Source, m *Manifest, miss []int, store string, p *Progress) error {
	sort.Slice(miss, func(a, b int) bool {
		x, y := m.Parts[miss[a]], m.Parts[miss[b]]
		if x.Pack != y.Pack {
			return x.Pack < y.Pack
		}
		return x.At < y.At
	})
	var runs [][]int
	for _, i := range miss {
		q := m.Parts[i]
		if n := len(runs); n > 0 {
			r := runs[n-1]
			a, z := m.Parts[r[0]], m.Parts[r[len(r)-1]]
			if z.Pack == q.Pack && z.At+z.sent() == q.At && q.At+q.sent()-a.At <= together {
				runs[n-1] = append(r, i)
				continue
			}
		}
		runs = append(runs, []int{i})
	}
	work, bad, once, stop := make(chan []int), error(nil), sync.Once{}, make(chan struct{})
	var wg sync.WaitGroup
	for n := 0; n < lines; n++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			for r := range work {
				var err error
				for try := 0; try < 6; try++ {
					if r, err = run(src, m, r, store, p); err == nil || errors.Is(err, errKey) {
						break
					}
					time.Sleep(time.Duration(1<<try) * 400 * time.Millisecond)
				}
				if err != nil {
					once.Do(func() { bad = err; close(stop) })
				}
			}
		}()
	}
feed:
	for _, r := range runs {
		select {
		case work <- r:
		case <-stop:
			break feed
		}
	}
	close(work)
	wg.Wait()
	return bad
}

// run fetches parts that lie side by side, and gives back those still missing when the line breaks.
func run(src Source, m *Manifest, r []int, store string, p *Progress) ([]int, error) {
	a, z := m.Parts[r[0]], m.Parts[r[len(r)-1]]
	in, err := src.Range(a.Pack, a.At, z.At+z.sent()-a.At)
	if err != nil {
		return r, err
	}
	defer in.Close()
	dog := time.AfterFunc(45*time.Second, func() { in.Close() })
	defer dog.Stop() // a line that has gone silent
	for len(r) > 0 {
		q := m.Parts[r[0]]
		b := make([]byte, q.sent())
		for n := 0; n < len(b); {
			k, err := in.Read(b[n:])
			n += k
			p.Done.Add(int64(k))
			if k > 0 {
				dog.Reset(45 * time.Second)
			}
			if err != nil && n < len(b) {
				p.Done.Add(-int64(n))
				if err == io.EOF {
					err = io.ErrUnexpectedEOF
				}
				return r, err
			}
		}
		if q.Small > 0 {
			if o, err := loosen(b, q.Size); err == nil {
				b = o
			}
		}
		if hashOf(b) != q.Hash {
			p.Done.Add(-q.sent())
			return r, errors.New("a part arrived damaged")
		}
		tmp := filepath.Join(store, q.Hash+".tmp")
		if err := os.WriteFile(tmp, b, 0o644); err != nil {
			return r, err
		}
		if err := os.Rename(tmp, filepath.Join(store, q.Hash)); err != nil {
			return r, err
		}
		r = r[1:]
	}
	return nil, nil
}
func join(m *Manifest, f File, have map[string]place, to string) error {
	w, err := os.Create(to)
	if err != nil {
		return err
	}
	defer w.Close()
	open := map[string]*os.File{}
	defer func() {
		for _, r := range open {
			r.Close()
		}
	}()
	for _, i := range f.Parts {
		q := m.Parts[i]
		h, ok := have[q.Hash]
		if !ok {
			return fmt.Errorf("a part of %s is missing", f.Path)
		}
		r := open[h.file]
		if r == nil {
			if r, err = os.Open(h.file); err != nil {
				return err
			}
			if len(open) > 40 {
				for k, o := range open {
					o.Close()
					delete(open, k)
				}
			}
			open[h.file] = r
		}
		b := make([]byte, q.Size)
		if _, err := r.ReadAt(b, h.at); err != nil {
			return err
		}
		if hashOf(b) != q.Hash {
			return errStale
		}
		if _, err := w.Write(b); err != nil {
			return err
		}
	}
	return w.Close()
}

var errStale = errors.New("a file of the old version has been changed")

// bring updates, and looks closer when the old version turns out to have been changed.
func bring(src Source, m *Manifest, dir string, p *Progress, look bool) error {
	err := update(src, m, dir, p, look)
	if errors.Is(err, errStale) {
		p.Total.Store(0)
		p.Done.Store(0)
		p.Files.Store(0)
		err = update(src, m, dir, p, true)
	}
	return err
}

// latest asks a few times: lines break.
func latest(src Source) (m *Manifest, err error) {
	for try := 0; try < 4; try++ {
		if m, err = src.Latest(); err == nil || errors.Is(err, errKey) {
			return
		}
		time.Sleep(time.Duration(try+1) * 500 * time.Millisecond)
	}
	return
}
