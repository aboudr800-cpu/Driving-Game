// The other side: cuts a packaged game into parts, puts those that are new into packs, and writes the list. Uploading is done by tools/unreal/release.mjs with the GitHub program.
package main

import (
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strings"
)

var loose bool // for the test: packs as version 1 had them

func publish(game, out, before, start, name, commit string, packMost int64) (*Manifest, error) {
	m := &Manifest{Version: 1, Name: name, Commit: commit, Start: start}
	was, known := "", map[string]int{}
	old := map[string]Part{}
	if before != "" {
		r, err := os.Open(before)
		if err != nil {
			return nil, err
		}
		b, err := read(r)
		r.Close()
		if err != nil {
			return nil, err
		}
		was = shape(b)
		m.Version = b.Version + 1
		for _, p := range b.Parts {
			old[p.Hash] = p
		}
	}
	files, err := list(game)
	if err != nil {
		return nil, err
	}
	if err := os.MkdirAll(out, 0o755); err != nil {
		return nil, err
	}
	var pack *os.File
	var packed, fresh int64
	nr := 0
	defer func() {
		if pack != nil {
			pack.Close()
		}
	}()
	for _, f := range files {
		if err := safe(f); err != nil {
			return nil, err
		}
		if l := strings.ToLower(f); strings.HasSuffix(l, ".pdb") || strings.Contains(l, "/saved/") {
			continue
		} // what nobody needs for playing
		r, err := os.Open(filepath.Join(game, filepath.FromSlash(f)))
		if err != nil {
			return nil, err
		}
		F := File{Path: f}
		err = cut(r, func(b []byte) error {
			h := hashOf(b)
			F.Size += int64(len(b))
			i, ok := known[h]
			if ok {
				F.Parts = append(F.Parts, i)
				return nil
			}
			q, ok := old[h]
			if !ok {
				z, small := b, int64(0)
				if s := press(b); s != nil && !loose {
					z, small = s, int64(len(s))
				}
				if pack == nil || packed+int64(len(z)) > packMost {
					if pack != nil {
						if err := pack.Close(); err != nil {
							return err
						}
					}
					var err error
					if pack, err = os.Create(filepath.Join(out, fmt.Sprintf("game-%d-%d.pack", m.Version, nr))); err != nil {
						return err
					}
					nr++
					packed = 0
				}
				q = Part{h, int64(len(b)), filepath.Base(pack.Name()), packed, small}
				if _, err := pack.Write(z); err != nil {
					return err
				}
				packed += q.sent()
				fresh += q.sent()
			}
			known[h] = len(m.Parts)
			F.Parts = append(F.Parts, len(m.Parts))
			m.Parts = append(m.Parts, q)
			return nil
		})
		r.Close()
		if err != nil {
			return nil, err
		}
		m.Files = append(m.Files, F)
	}
	if err := m.check(); err != nil {
		return nil, err
	}
	if fresh == 0 && was != "" && was == shape(m) {
		return m, errNothing
	}
	b, err := json.Marshal(m)
	if err != nil {
		return nil, err
	}
	fmt.Printf("version %d: %d files, %d parts, %.1f MB new in %d packs\n", m.Version, len(m.Files), len(m.Parts), float64(fresh)/1e6, nr)
	return m, os.WriteFile(filepath.Join(out, "manifest.json"), b, 0o644)
}

var errNothing = errors.New("nothing is new")

// shape is a list's files and what is in them, whatever they are packed in.
func shape(m *Manifest) string {
	var b strings.Builder
	for _, f := range m.Files {
		b.WriteString(f.Path + "\n")
		for _, i := range f.Parts {
			b.WriteString(m.Parts[i].Hash)
		}
	}
	return b.String()
}
