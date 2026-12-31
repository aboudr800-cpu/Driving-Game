// Where the game comes from: the releases of a GitHub repository (private with a key, public without), a plain web address, or a folder that friends share (OneDrive, a network drive, a USB stick).
package main

import (
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"net/url"
	"os"
	"path/filepath"
	"strings"
	"sync"
	"time"
)

type Source interface {
	Latest() (*Manifest, error)
	Range(pack string, at, size int64) (io.ReadCloser, error) // these bytes of a pack, exactly
}

var errKey = errors.New("The key is missing or no longer good. Ask whoever sent you the game for a new one.")

func open(where, key string) (Source, error) {
	switch {
	case strings.HasPrefix(where, "github:"):
		r := strings.TrimPrefix(where, "github:")
		if strings.Count(r, "/") != 1 {
			return nil, fmt.Errorf("%q is not a repository", r)
		}
		if key == "" {
			return plain{"https://github.com/" + r + "/releases/"}, nil
		}
		return &hub{repo: r, key: key, api: "https://api.github.com", ids: map[string]string{}}, nil
	case strings.HasPrefix(where, "https://"), strings.HasPrefix(where, "http://127.0.0.1:"):
		return web{strings.TrimSuffix(where, "/")}, nil
	case where != "":
		return folder{where}, nil
	}
	return nil, errors.New("It does not say where the game is to be had (where.txt).")
}
func read(r io.Reader) (*Manifest, error) {
	m := &Manifest{}
	if err := json.NewDecoder(io.LimitReader(r, 256<<20)).Decode(m); err != nil {
		return nil, fmt.Errorf("the list of files cannot be read: %w", err)
	}
	return m, m.check()
}

type folder struct{ dir string }

func (f folder) Latest() (*Manifest, error) {
	r, err := os.Open(filepath.Join(f.dir, "manifest.json"))
	if err != nil {
		return nil, err
	}
	defer r.Close()
	return read(r)
}
func (f folder) Range(pack string, at, size int64) (io.ReadCloser, error) {
	r, err := os.Open(filepath.Join(f.dir, pack))
	if err != nil {
		return nil, err
	}
	if _, err := r.Seek(at, io.SeekStart); err != nil {
		r.Close()
		return nil, err
	}
	return struct {
		io.Reader
		io.Closer
	}{io.LimitReader(r, size), r}, nil
}

var client = &http.Client{Transport: &http.Transport{Proxy: http.ProxyFromEnvironment, MaxIdleConnsPerHost: 8, ResponseHeaderTimeout: 30 * time.Second, TLSHandshakeTimeout: 15 * time.Second, IdleConnTimeout: 60 * time.Second}, CheckRedirect: func(q *http.Request, via []*http.Request) error {
	if len(via) > 5 {
		return errors.New("sent round in circles")
	}
	if q.URL.Host != via[0].URL.Host {
		q.Header.Del("Authorization") // the key is for one address only
	}
	return nil
}}

func get(u, key, accept string, at, size int64) (*http.Response, error) {
	q, err := http.NewRequest("GET", u, nil)
	if err != nil {
		return nil, err
	}
	q.Header.Set("User-Agent", "game-launcher")
	if accept != "" {
		q.Header.Set("Accept", accept)
	}
	if key != "" {
		q.Header.Set("Authorization", "Bearer "+key)
	}
	if size > 0 {
		q.Header.Set("Range", fmt.Sprintf("bytes=%d-%d", at, at+size-1))
	}
	r, err := client.Do(q)
	if err != nil {
		return nil, err
	}
	if r.StatusCode == 200 && size == 0 || r.StatusCode == 206 {
		return r, nil
	}
	r.Body.Close()
	if r.StatusCode == 401 || r.StatusCode == 403 || r.StatusCode == 404 && strings.HasPrefix(u, "https://api.github.com/") || r.StatusCode == 404 && (key != "" || strings.Contains(u, "/releases/")) {
		return nil, errKey // GitHub answers 404 to whoever may not see a private place
	}
	return nil, fmt.Errorf("%s answered %s", q.URL.Host, r.Status)
}

type web struct{ base string }

func (w web) Latest() (*Manifest, error) {
	r, err := get(w.base+"/manifest.json", "", "", 0, 0)
	if err != nil {
		return nil, err
	}
	defer r.Body.Close()
	return read(r.Body)
}
func (w web) Range(pack string, at, size int64) (io.ReadCloser, error) {
	r, err := get(w.base+"/"+url.PathEscape(pack), "", "", at, size)
	if err != nil {
		return nil, err
	}
	return r.Body, nil
}

// A public repository, as anybody downloads from it. Not through GitHub's API: that answers somebody without a key sixty times an hour, and a game is hundreds of requests.
type plain struct{ base string }

func (p plain) Latest() (*Manifest, error) {
	r, err := get(p.base+"latest/download/manifest.json", "", "", 0, 0)
	if err != nil {
		return nil, err
	}
	defer r.Body.Close()
	return read(r.Body)
}
func (p plain) Range(pack string, at, size int64) (io.ReadCloser, error) {
	i := strings.LastIndex(pack, "-")
	if i < 0 {
		return nil, fmt.Errorf("%s is not a pack", pack)
	}
	r, err := get(p.base+"download/"+url.PathEscape(pack[:i])+"/"+url.PathEscape(pack), "", "", at, size)
	if err != nil {
		return nil, err
	}
	return r.Body, nil
}

// Packs of older versions stay in the releases they came with; the name of a pack says which: game-12-0.pack is in game-12.
type hub struct {
	repo, key, api string
	mu             sync.Mutex
	ids            map[string]string
}
type release struct {
	Tag    string `json:"tag_name"`
	Assets []struct {
		Name string `json:"name"`
		URL  string `json:"url"`
	} `json:"assets"`
}

func (h *hub) release(which string) (*release, error) {
	r, err := get(h.api+"/repos/"+h.repo+"/releases/"+which, h.key, "application/vnd.github+json", 0, 0)
	if err != nil {
		return nil, err
	}
	defer r.Body.Close()
	v := &release{}
	if err := json.NewDecoder(r.Body).Decode(v); err != nil {
		return nil, err
	}
	h.mu.Lock()
	defer h.mu.Unlock()
	for _, a := range v.Assets {
		h.ids[v.Tag+"/"+a.Name] = a.URL
	}
	return v, nil
}
func (h *hub) asset(tag, name string) (string, error) {
	h.mu.Lock()
	u := h.ids[tag+"/"+name]
	h.mu.Unlock()
	if u != "" {
		return u, nil
	}
	if _, err := h.release("tags/" + url.PathEscape(tag)); err != nil {
		return "", err
	}
	h.mu.Lock()
	defer h.mu.Unlock()
	if u = h.ids[tag+"/"+name]; u == "" {
		return "", fmt.Errorf("%s is missing in %s", name, tag)
	}
	return u, nil
}
func (h *hub) Latest() (*Manifest, error) {
	v, err := h.release("latest")
	if err != nil {
		return nil, err
	}
	u, err := h.asset(v.Tag, "manifest.json")
	if err != nil {
		return nil, err
	}
	r, err := get(u, h.key, "application/octet-stream", 0, 0)
	if err != nil {
		return nil, err
	}
	defer r.Body.Close()
	return read(r.Body)
}
func (h *hub) Range(pack string, at, size int64) (io.ReadCloser, error) {
	i := strings.LastIndex(pack, "-")
	if i < 0 {
		return nil, fmt.Errorf("%s is not a pack", pack)
	}
	u, err := h.asset(pack[:i], pack)
	if err != nil {
		return nil, err
	}
	r, err := get(u, h.key, "application/octet-stream", at, size)
	if err != nil {
		return nil, err
	}
	return r.Body, nil
}
