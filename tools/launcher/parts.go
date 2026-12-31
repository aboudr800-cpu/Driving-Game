// The game in parts. Every file is cut where its own bytes say so, not at fixed distances, so that something new in the middle of a big file only changes the parts around it. A part is known by its SHA-256.
package main

import (
	"bufio"
	"bytes"
	"compress/flate"
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"io"
	"os"
	"path"
	"path/filepath"
	"sort"
	"strings"
)

type Part struct {
	Hash  string `json:"h"`
	Size  int64  `json:"s"`
	Pack  string `json:"p"` // which pack file it lies in, and where
	At    int64  `json:"o"`
	Small int64  `json:"z,omitempty"` // how long it is there, when it lies there pressed together
}

// sent is how many bytes of the pack belong to a part.
func (p Part) sent() int64 {
	if p.Small > 0 {
		return p.Small
	}
	return p.Size
}

// press makes a part smaller where that is worth it: maps and sounds, which lie in the game as they are. What Unreal has packed already stays.
func press(b []byte) []byte {
	var o bytes.Buffer
	w, _ := flate.NewWriter(&o, flate.BestCompression)
	w.Write(b)
	w.Close()
	if o.Len() > len(b)*97/100 {
		return nil
	}
	return o.Bytes()
}

// loosen gives back what press took: exactly that many bytes, or it is damaged.
func loosen(b []byte, size int64) ([]byte, error) {
	r, out := flate.NewReader(bytes.NewReader(b)), make([]byte, size)
	if _, err := io.ReadFull(r, out); err != nil {
		return nil, err
	}
	if n, _ := r.Read(make([]byte, 1)); n != 0 {
		return nil, errors.New("a part is longer than it should be")
	}
	return out, nil
}

type File struct {
	Path  string `json:"path"`
	Size  int64  `json:"size"`
	Parts []int  `json:"parts"`
}
type Manifest struct {
	Version int    `json:"version"`
	Name    string `json:"name"` // what is new, in a few words
	Commit  string `json:"commit"`
	Start   string `json:"start"` // the program to run
	Parts   []Part `json:"parts"`
	Files   []File `json:"files"`
}

const least, most, mask = 256 << 10, 4 << 20, 1<<20 - 1 // a megabyte on average

var gear = func() (g [256]uint64) {
	x := uint64(0x9E3779B97F4A7C15)
	for i := range g {
		x ^= x << 13
		x ^= x >> 7
		x ^= x << 17
		g[i] = x
	}
	return
}()

// cut calls each with one part after the other. The slice is only good until each returns.
func cut(r io.Reader, each func([]byte) error) error {
	in, buf, h := bufio.NewReaderSize(r, 1<<20), make([]byte, 0, most), uint64(0)
	for {
		b, err := in.ReadByte()
		if err == io.EOF {
			break
		}
		if err != nil {
			return err
		}
		buf = append(buf, b)
		h = h<<1 + gear[b]
		if len(buf) >= most || len(buf) >= least && h>>20&mask == 0 {
			if err := each(buf); err != nil {
				return err
			}
			buf, h = buf[:0], 0
		}
	}
	if len(buf) > 0 {
		return each(buf)
	}
	return nil
}
func hashOf(b []byte) string { s := sha256.Sum256(b); return hex.EncodeToString(s[:]) }

// safe refuses paths that would leave the game's own folder, whoever wrote the list.
func safe(p string) error {
	if p == "" || strings.ContainsAny(p, "\\:\x00") || path.IsAbs(p) || path.Clean(p) != p || p == ".." || strings.HasPrefix(p, "../") {
		return fmt.Errorf("%q is not a path inside the game", p)
	}
	for _, s := range strings.Split(p, "/") {
		if strings.HasSuffix(s, ".") || strings.HasSuffix(s, " ") {
			return fmt.Errorf("%q is not a path Windows can have", p)
		}
	}
	return nil
}
func (m *Manifest) check() error {
	if m.Version < 1 || len(m.Files) == 0 {
		return errors.New("the list of files is empty")
	}
	seen, start := map[string]bool{}, false
	for i, p := range m.Parts {
		if len(p.Hash) != 64 || p.Size < 1 || p.Size > most || p.At < 0 || p.Small < 0 || p.Small >= p.Size || p.Pack == "" || strings.ContainsAny(p.Pack, "/\\:") {
			return fmt.Errorf("part %d makes no sense", i)
		}
	}
	for _, f := range m.Files {
		if err := safe(f.Path); err != nil {
			return err
		}
		k := strings.ToLower(f.Path)
		if seen[k] {
			return fmt.Errorf("%s is there twice", f.Path)
		}
		seen[k] = true
		start = start || f.Path == m.Start
		var n int64
		for _, i := range f.Parts {
			if i < 0 || i >= len(m.Parts) {
				return fmt.Errorf("%s wants a part there is not", f.Path)
			}
			n += m.Parts[i].Size
		}
		if n != f.Size {
			return fmt.Errorf("%s does not add up", f.Path)
		}
	}
	if !start {
		return errors.New("the program to start is missing")
	}
	return nil
}

// list gives every file below dir, as paths with forward slashes.
func list(dir string) ([]string, error) {
	var out []string
	err := filepath.WalkDir(dir, func(p string, d os.DirEntry, err error) error {
		if err != nil || d.IsDir() {
			return err
		}
		r, err := filepath.Rel(dir, p)
		out = append(out, filepath.ToSlash(r))
		return err
	})
	sort.Strings(out)
	return out, err
}
