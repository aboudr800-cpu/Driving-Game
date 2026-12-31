// The car's music: tracks that come with it, the driver's own files, and YouTube where the page is allowed to show it.
// Everything here is about what plays; the touchscreen that shows it is in dash.js.
import { Speakers, Tone } from './speakers.js';

export const RADIO = [
  ['we-drove-all-night', 'We Drove All Night', 'Holizna'], ['midnight-drive', 'Midnight Drive', 'Pro Sensory'], ['space-city', 'Space City', 'MrAmogus'], ['synth-wave', 'Synth Wave', 'Hitctrl'],
  ['midnight-cruiser', 'Midnight Cruiser', 'Ragnar Random'], ['wednesday-night', 'Wednesday Night', 'Pro Sensory'], ['funked-up', 'Funked Up', 'Joth'], ['down-to-business', 'Down to Business', 'Zane Little Music'],
  ['rainy-forest', 'Rainy Forest', 'Snabisch'], ['cat-caffe', 'Cat Caffe', 'Snabisch'], ['since-2-am', 'Since 2 A.M.', 'TAD'], ['chill-lofi', 'Chill Lofi', 'isaiah658'],
].map(([file, title, artist]) => ({ file, title, artist }));
const KEY = 'for-a-ride-music', EXT = /\.(mp3|m4a|aac|ogg|oga|opus|wav|flac|webm)$/i;

// Accepts any usual YouTube address, or a bare video id.
export function parseTube(text) {
  const t = String(text).trim(), ok = v => /^[\w-]{11}$/.test(v ?? ''); if (ok(t)) return { id: t };
  let u; try { u = new URL(/^https?:/i.test(t) ? t : 'https://' + t); } catch { return null; }
  const host = u.hostname.replace(/^(www|m|music)\./, ''), part = u.pathname.split('/').filter(Boolean); if (!['youtube.com', 'youtu.be', 'youtube-nocookie.com'].includes(host)) return null;
  const id = host === 'youtu.be' ? part[0] : ['shorts', 'live', 'embed', 'v'].includes(part[0]) ? part[1] : u.searchParams.get('v'), list = u.searchParams.get('list'), out = {};
  if (ok(id)) out.id = id; if (/^[\w-]{12,64}$/.test(list ?? '')) out.list = list; return out.id || out.list ? out : null;
}

// Title, artist and cover from the tag at the start of an MP3; the file name when there is none.
export function readTags(buf, name = '') {
  const b = new Uint8Array(buf), bare = name.replace(EXT, '').replace(/_/g, ' ').trim(), cut = bare.indexOf(' - '), out = { title: cut > 0 ? bare.slice(cut + 3) : bare || 'Untitled', artist: cut > 0 ? bare.slice(0, cut) : '' };
  if (b.length < 20 || b[0] !== 73 || b[1] !== 68 || b[2] !== 51 || b[3] < 3) return out;
  const safe = i => b[i] << 21 | b[i + 1] << 14 | b[i + 2] << 7 | b[i + 3], big = i => (b[i] << 24 | b[i + 1] << 16 | b[i + 2] << 8 | b[i + 3]) >>> 0, end = Math.min(b.length, 10 + safe(6));
  const text = (from, to) => new TextDecoder(['latin1', 'utf-16', 'utf-16be', 'utf-8'][b[from]] ?? 'latin1').decode(b.subarray(from + 1, to)).replace(/\0[\s\S]*$/, '').trim();
  let i = 10; if (b[5] & 64) i += b[3] === 4 ? safe(10) : big(10) + 4;
  while (i + 10 < end) {
    const id = String.fromCharCode(...b.subarray(i, i + 4)), size = b[3] === 4 ? safe(i + 4) : big(i + 4), at = i + 10, to = at + size; if (!/^[A-Z0-9]{4}$/.test(id) || !size || to > end) break;
    if (id === 'TIT2') out.title = text(at, to) || out.title; else if (id === 'TPE1') out.artist = text(at, to);
    else if (id === 'APIC' && !out.cover) { const wide = b[at] === 1 || b[at] === 2; let j = at + 1; while (j < to && b[j]) j++; const type = new TextDecoder('latin1').decode(b.subarray(at + 1, j)); j += 2; if (wide) { while (j + 1 < to && (b[j] || b[j + 1])) j += 2; j += 2; } else { while (j < to && b[j]) j++; j++; } if (j < to && /^image\/(jpe?g|png|webp)$/i.test(type)) out.cover = new Blob([b.slice(j, to)], { type }); }
    i = to;
  }
  return out;
}

// The next place in a list. `order` is a shuffled list of places, or null to go straight through.
export function step(index, by, count, order) { if (!count) return -1; if (!order) return ((index + by) % count + count) % count; const at = Math.max(0, order.indexOf(index)); return order[((at + by) % count + count) % count]; }

// The driver's own files stay in this browser, so they are still there next time.
const Shelf = {
  open() { return this.db ??= new Promise((ok, no) => { const r = indexedDB.open('for-a-ride', 1); r.onupgradeneeded = () => r.result.createObjectStore('songs', { keyPath: 'key', autoIncrement: true }); r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error); }); },
  async run(mode, f) { const db = await this.open(); return new Promise((ok, no) => { const t = db.transaction('songs', mode), r = f(t.objectStore('songs')); t.oncomplete = () => ok(r.result); t.onerror = t.onabort = () => no(t.error); }); },
};

// Volume runs to 150% for files. YouTube's player stops at its own full volume, which it reaches at the top of the slider.
export const LOUDEST = 1.5;
export const tubeLoud = v => 1 - (1 - clamp(v / LOUDEST)) ** 4; // most of its loudness comes early on the slider
// No page can make YouTube's player louder than its own full volume. So the game's own sounds step back while a video plays, further the louder it is asked to be: this much of them is left.
export const besideTube = v => 1 - .65 * Math.sqrt(clamp(v / LOUDEST));

// Names and covers of YouTube songs. They come from the game's own website (worker/index.js); wherever that is missing, a song's name is learned when it first plays.
const NAMES = 'for-a-ride-names', MOST = 3000;
export class Names {
  constructor(get = (...a) => fetch(...a)) { Object.assign(this, { get, known: new Map(), asked: new Map(), line: [], art_: new Map(), onChange: null }); try { this.known = new Map(JSON.parse(localStorage.getItem(NAMES)) ?? []); } catch { /* storage may be blocked */ } }
  // { title, artist } if known. Otherwise it is asked for, and onChange tells when it is here.
  of(id) { const k = this.known.get(id); if (k) return { title: k[0], artist: k[1] }; const now = Date.now(); if (now - (this.asked.get(id) ?? -1e9) > 60000) { this.asked.set(id, now); this.line.push(id); this.timer ??= setTimeout(() => this.ask(), 60); } return null; }
  learn(id, title, artist = '') { const k = this.known.get(id); if (!title || k && k[0] === title && k[1] === artist) return; this.known.delete(id); this.known.set(id, [title, artist]); while (this.known.size > MOST) this.known.delete(this.known.keys().next().value); clearTimeout(this.saving); this.saving = setTimeout(() => { try { localStorage.setItem(NAMES, JSON.stringify([...this.known])); } catch { /* same */ } }, 500); this.saving?.unref?.(); this.onChange?.(); }
  async ask() {
    this.timer = null; const all = this.line.splice(0); for (let i = 0; i < all.length; i += 20) { const ids = all.slice(i, i + 20); try { const r = await this.get('youtube/names?ids=' + ids.join()); if (!r.ok) throw new Error(r.status); const got = await r.json(); for (const id of ids) { if (got[id]) this.learn(id, String(got[id].title), String(got[id].artist ?? '')); else if (got[id] === false) this.asked.set(id, Infinity); } } catch { /* asked again later */ } }
  }
  // The cover as a picture, or null while it is on its way or when there is none.
  art(id) { let a = this.art_.get(id); if (!a) { a = { pic: null }; this.art_.set(id, a); if (this.art_.size > 150) { const [old, b] = this.art_.entries().next().value; b.pic?.close?.(); this.art_.delete(old); } this.get('youtube/cover/' + id).then(r => r.ok ? r.blob() : Promise.reject()).then(b => createImageBitmap(b)).then(p => { a.pic = p; this.onChange?.(); }).catch(() => {}); } return a.pic; }
}

export class Music {
  constructor(tube, names = new Names()) {
    Object.assign(this, { tube, names, tab: 'radio', source: 'radio', index: 0, song: -1, open: -1, playing: false, held: false, shuffle: false, order: null, volume: .6, mine: [], links: [], note: '', version: 0, bad: new Set() });
    try { const s = JSON.parse(localStorage.getItem(KEY)); if (s) { this.volume = clamp(+s.volume || 0, 0, LOUDEST); this.shuffle = !!s.shuffle; this.links = (Array.isArray(s.links) ? s.links : []).filter(l => parseTube(l.id ?? 'https://youtube.com/playlist?list=' + l.list)).map(l => ({ id: l.id, list: l.list, title: String(l.title ?? ''), artist: String(l.artist ?? ''), ...(l.list && Array.isArray(l.songs) ? { songs: l.songs.filter(i => ID.test(i)) } : {}) })); } } catch { /* storage may be blocked */ }
    const el = this.el = new Audio(); el.preload = 'auto';
    el.onended = () => this.go(1); el.onerror = () => { if (this.url && el.src === this.url) this.fail(); };
    this.ready = Shelf.run('readonly', s => s.getAll()).then(l => { this.mine = [...l, ...this.mine]; this.touch(); }).catch(() => {});
    names.onChange = () => this.touch();
    if (tube) { tube.onInfo = i => {
      const l = this.links[this.index]; if (this.source !== 'youtube' || !l) return; if (i.songs) { if (l.list && !l.songs) this.listed(l, i.songs, i.at); return; } if (i.error) { this.refused(l, i.error); return; }
      if (i.title) { if (ID.test(i.id ?? '')) names.learn(i.id, i.title, i.author ?? ''); if (!l.list && l.title !== i.title) { l.title = i.title; l.artist = i.author ?? ''; this.save(); } } if (i.ended) this.go(1); this.touch();
    }; tube.onBlocked = why => { if (this.source === 'youtube') { const was = this.before ?? { source: 'radio', index: 0 }; Object.assign(this, was); if (this.playing && this.url && !this.held) this.el.play().catch(() => {}); if (why) this.note = why; } this.touch(); }; }
  }
  // A video YouTube will not play here: say why, and go on to the next that may.
  refused(l, error) {
    const title = this.now?.title ?? l.title, note = [101, 150, 153].includes(error) ? `The owner of “${title}” does not allow it to play outside YouTube.` : `YouTube cannot play “${title}”.`;
    if (l.list && !l.songs) { if ((this.missed = (this.missed ?? 0) + 1) < 6) { this.tube.send('nextVideo'); return; } this.missed = 0; } this.tube.pause(); let next = -1;
    if (l.songs?.length) { this.bad.add(l.songs[this.song]); for (let k = 1, at = this.song; k < l.songs.length && next < 0; k++) { at = step(at, 1, l.songs.length, this.order); if (!this.bad.has(l.songs[at])) next = at; } if (next >= 0) this.play('youtube', this.index, next); }
    if (next < 0) { this.bad.add(l); next = this.links.findIndex(o => !this.bad.has(o)); if (next >= 0) this.play('youtube', next); else { this.tube.stop(); this.playing = false; this.bad.clear(); } } this.note = l.list && !l.songs ? 'YouTube did not open this playlist. Make sure it is set to Public or Unlisted.' : note; this.touch();
  }
  touch() { this.version++; }
  save() { try { localStorage.setItem(KEY, JSON.stringify({ volume: this.volume, shuffle: this.shuffle, links: this.links })); } catch { /* same */ } this.touch(); }
  list(source = this.source) { return source === 'radio' ? RADIO : source === 'mine' ? this.mine : this.links; }
  // The YouTube playlist being played, and the songs in it once YouTube has listed them. `song` is the place in that list.
  get playlist() { const l = this.source === 'youtube' && this.links[this.index]; return l && l.list ? l : null; }
  get now() { const l = this.playlist; return l?.songs?.[this.song] ? this.track(l, this.song) : this.list()[this.index]; }
  get count() { return this.playlist?.songs?.length || this.list().length; }
  get place() { return this.playlist?.songs?.length ? Math.max(0, this.song) : this.index; }
  track(l, i) { const id = l.songs[i], n = this.names.of(id); return { id, title: n?.title ?? 'Song ' + (i + 1), artist: n?.artist ?? '', bad: this.bad.has(id) }; }
  // A saved link as it is shown: playlists by their own name, not that of the song that happened to play first.
  label(l) { const n = l.list && this.names.of(l.list); return { title: n ? n.title : l.list && l.songs ? 'YouTube playlist' : l.title, artist: l.list ? l.songs ? `Playlist, ${l.songs.length} ${l.songs.length === 1 ? 'song' : 'songs'}` : 'Playlist' : l.artist }; }
  get time() { return this.source === 'youtube' ? this.tube.time : this.el.currentTime || 0; }
  get length() { return this.source === 'youtube' ? this.tube.length : Number.isFinite(this.el.duration) ? this.el.duration : 0; }

  // Joins the car's sound system, once that exists.
  connect(sound) { if (this.out || !sound.ctx) return; const c = sound.ctx, src = this.raw = c.createMediaElementSource(this.el); this.out = c.createGain(); this.meter = c.createAnalyser(); this.meter.fftSize = 128; this.meter.smoothingTimeConstant = .78; src.connect(this.out).connect(this.meter); this.tone = new Tone(c, sound.tunes); this.speakers = new Speakers(c, this.meter, this.tone.in); this.level(); }
  // `car`: 0 when everything is muted. `boost`: the music slider in the settings, on top of the volume on the dash.
  level(car, boost) { this.car = car ?? this.car ?? 1; this.boost = boost ?? this.boost ?? 1; if (this.out) this.out.gain.setTargetAtTime(this.car > 0 ? this.volume ** 1.6 * .68 * this.boost * (this.duck ?? 1) : 0, this.out.context.currentTime, .03); this.tube?.volume(this.car > 0 ? tubeLoud(this.volume * this.boost) * Math.max(.75, this.duck ?? 1) : 0); }
  // How much of the game's own sounds is left beside what plays; only a video that really runs needs the room.
  get room() { return this.source === 'youtube' && this.playing && !this.held && this.tube?.state === 1 ? besideTube(this.volume * (this.boost ?? 1)) : 1; }
  // What friends need to play the same video.
  get video() { return this.source === 'youtube' ? this.tube?.now ?? this.now?.id ?? null : null; }
  setVolume(v) { this.volume = Math.round(clamp(v, 0, LOUDEST) * 200) / 200; this.level(); this.save(); }

  // `song` is a place in a YouTube playlist. Without it a playlist starts where its link points, or anywhere when shuffled.
  async play(source, index, song) {
    const item = this.list(source)[index], turn = this.turn = (this.turn ?? 0) + 1, was = this.playlist; if (!item) return;
    if (source === 'youtube' && this.source !== 'youtube') this.before = { source: this.source, index: this.index, playing: this.playing && !!this.url }; // to go back to if YouTube is blocked
    if (source !== this.source) this.order = null; Object.assign(this, { source, index, playing: true, note: '' }); const n = this.playlist?.songs?.length; this.song = n ? song ?? (this.shuffle ? Math.floor(Math.random() * n) : Math.max(0, item.songs.indexOf(item.id))) : -1; if (this.playlist !== was || this.order?.length !== this.count) this.order = null; this.mix(); this.touch();
    if (source === 'youtube') { this.el.pause(); this.tube?.play(n ? { id: item.songs[this.song] } : item); this.level(); return; }
    this.tube?.stop(); this.el.pause();
    try {
      // Fetched whole and played from memory: that way the sound may be mixed with the rest wherever the page is hosted.
      const blob = item.blob ?? await fetch(`music/${item.file}.mp3`).then(r => { if (!r.ok) throw new Error(r.status); return r.blob(); }); if (turn !== this.turn) return;
      if (this.url) URL.revokeObjectURL(this.url); this.url = URL.createObjectURL(item.blob ? blob : new Blob([blob], { type: 'audio/mpeg' })); this.el.src = this.url; this.tries = 0; if (this.playing && !this.held) await this.el.play();
    } catch (e) { if (turn === this.turn && e.name !== 'AbortError') this.fail(e); }
  }
  fail(e) { // skip what cannot be played, but do not go round forever
    if (e?.name === 'NotAllowedError') { this.playing = false; this.touch(); return; } this.bad.add(this.now); const all = this.list().every(i => this.bad.has(i));
    if (all) { this.playing = false; this.note = this.source === 'radio' ? 'The music files are missing next to this page' : 'This browser cannot play these files'; this.bad.clear(); this.touch(); } else this.go(1);
  }
  mix() { if (!this.shuffle) { this.order = null; return; } const n = this.count; if (this.order?.length === n) return; this.order = [...Array(n).keys()].filter(i => i !== this.place); for (let i = this.order.length - 1; i > 0; i--) { const j = Math.floor(Math.random() * (i + 1)); [this.order[i], this.order[j]] = [this.order[j], this.order[i]]; } this.order.unshift(this.place); }
  setShuffle(on) { this.shuffle = on; this.order = null; this.mix(); this.save(); }
  go(by) { if (by < 0 && this.time > 4) { this.seek(0); return; } const l = this.playlist; if (!l) this.play(this.source, step(this.index, by, this.count, this.order)); else if (l.songs?.length) this.play('youtube', this.index, step(this.song, by, this.count, this.order)); else this.tube.send(by < 0 ? 'previousVideo' : 'nextVideo'); }
  // Asks YouTube for a playlist's songs again, after it was changed there.
  refresh(i) { const l = this.links[i]; if (!l?.list) return; const at = this.playlist === l ? l.songs?.[this.song] : null; delete l.songs; this.back = at; this.tube.stop(); this.play('youtube', i); }
  listed(l, songs, at) { l.songs = songs.slice(0, 500); this.save(); const back = this.back ? l.songs.indexOf(this.back) : -1; this.back = null; this.play('youtube', this.index, back >= 0 ? back : this.shuffle ? undefined : Math.min(Math.max(0, at), l.songs.length - 1)); }
  toggle() {
    if (this.playing) { this.playing = false; this.source === 'youtube' ? this.tube.pause() : this.el.pause(); } else if (this.source === 'youtube' ? !this.tube.item : !this.url) { this.play(this.source, this.index, this.song >= 0 ? this.song : undefined); return; }
    else { this.playing = true; this.source === 'youtube' ? this.tube.resume() : this.el.play().catch(e => this.fail(e)); } this.touch();
  }
  seek(k) { const t = k * this.length; if (this.source === 'youtube') this.tube.seek(t); else if (this.url) this.el.currentTime = t; this.touch(); }
  // While the game is paused the music waits too.
  hold(on) { if (this.held === on) return; this.held = on; if (!this.playing) return; if (this.source === 'youtube') on ? this.tube.pause() : this.tube.resume(); else if (on) this.el.pause(); else if (this.url) this.el.play().catch(() => {}); }

  async addFiles(files) {
    let added = 0; this.note = ''; for (const f of files) {
      if (!f.type.startsWith('audio/') && !EXT.test(f.name)) continue; const song = { ...readTags(await f.slice(0, 3e6).arrayBuffer(), f.name), blob: f };
      try { song.key = await Shelf.run('readwrite', s => s.add(song)); } catch { this.note = 'Added for now, but this browser will not keep it'; } this.mine.push(song); added++; } this.touch(); return added;
  }
  addLink(text) { const l = parseTube(text); if (!l) return false; const at = this.links.findIndex(o => o.id === l.id && o.list === l.list); if (at < 0) this.links.push({ ...l, title: l.list ? 'YouTube playlist' : 'Video ' + l.id, artist: 'YouTube' }); this.save(); return true; }
  remove(source, i) {
    const list = this.list(source), gone = list[i], here = this.source === source; if (!gone || source === 'radio') return; list.splice(i, 1); if (source === 'youtube') this.open = -1; if (gone.key) Shelf.run('readwrite', s => s.delete(gone.key)).catch(() => {});
    if (here && this.index === i) { this.el.pause(); this.tube?.stop(); this.playing = false; if (this.url) { URL.revokeObjectURL(this.url); this.url = null; } this.source = 'radio'; this.index = 0; this.song = -1; } else if (here && this.index > i) this.index--; this.order = null; this.mix(); this.save();
  }
}
const clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));

// YouTube's own player in a frame, steered by messages. Many hosts forbid such frames; then it says so.
export const ID = /^[\w-]{11}$/;
export class Tube {
  constructor(name = 'tube') {
    Object.assign(this, { name, time: 0, length: 0, blocked: false, item: null, live: false }); const HOST = 'https://www.youtube.com';
    addEventListener('securitypolicyviolation', e => { if (this.frame && /^(frame|child|default)-src/.test(e.effectiveDirective || e.violatedDirective) && /youtube/.test(e.blockedURI)) this.block(); });
    addEventListener('message', e => {
      if (!this.frame || e.source !== this.frame.contentWindow || e.origin !== HOST) return; let m; try { m = JSON.parse(e.data); } catch { return; } this.live = true; clearTimeout(this.wait); const i = m.info; if (m.event === 'onError') { this.onInfo?.({ error: +i || 5 }); return; } if (!i || typeof i !== 'object') return;
      if (i.currentTime >= 0) this.time = i.currentTime; if (i.duration > 0) this.length = i.duration; const ended = i.playerState === 0 && this.state !== 0 && !(performance.now() - this.began < 1500); if (i.playerState !== undefined) this.state = i.playerState; if (i.muted !== undefined) this.muted = !!i.muted; if (i.volume >= 0) this.heard = i.volume; if (i.volume >= 0 && this.live && Math.round(i.volume) !== this.vSent) this.vSent = null; const v = i.videoData, list = this.item?.list, mine = ID.test(v?.video_id ?? '') && (list || v.video_id === this.item?.id); if (mine) this.now = v.video_id; if (mine && v.title || ended) this.onInfo?.({ id: mine ? v.video_id : null, title: mine ? v.title : '', author: v?.author, ended: ended && !list });
      if (list && Array.isArray(i.playlist)) { const songs = i.playlist.filter(id => ID.test(id)); if (songs.length) this.onInfo?.({ songs, at: i.playlistIndex | 0 }); } // last, as it moves the player on
    }); this.host = HOST;
  }
  block() { this.blocked = true; this.stop(); this.onBlocked?.(); }
  send(func, ...args) { this.frame?.contentWindow?.postMessage(JSON.stringify({ event: 'command', func, args, id: 1, channel: 'widget' }), this.host); }
  play(item) {
    if (this.blocked) { this.onBlocked?.(); return false; } this.began = performance.now();
    if (this.frame && this.live && item.id && !item.list && !(item.from > 1)) { // the player is already here: only the video changes, without a gap
      clearTimeout(this.wait); Object.assign(this, { item, now: item.id, time: 0, length: 0, state: -1 }); this.send('loadVideoById', item.id); const f = this.frame; this.wait = setTimeout(() => { if (this.frame === f && this.item === item && this.state === -1 && !this.time) { this.live = false; this.play(item); } }, 9000); return true; }
    this.stop(); this.item = item; this.now = item.id ?? null; this.time = this.length = 0; this.state = -1; this.live = false; this.muted = undefined; this.vSent = null; const q = new URLSearchParams({ autoplay: 1, enablejsapi: 1, playsinline: 1, rel: 0, controls: 0, disablekb: 1 }); if (/^https?:/.test(location.origin)) q.set('origin', location.origin); if (item.from > 1) q.set('start', Math.floor(item.from)); if (item.list) { q.set('list', item.list); q.set('listType', 'playlist'); }
    const f = this.frame = document.createElement('iframe'); if (this.name === 'tube') f.id = 'tube'; else f.className = 'tube'; f.tabIndex = -1; f.title = this.name === 'tube' ? 'YouTube video' : 'A friend’s YouTube video'; f.allow = 'autoplay; encrypted-media'; f.referrerPolicy = 'strict-origin-when-cross-origin'; f.src = `${this.host}/embed/${item.id ?? 'videoseries'}?${q}`;
    f.onload = () => { if (this.frame !== f) return; let n = 0; const hello = setInterval(() => { if (this.frame !== f || this.live && n > 1 || n++ > 20) { clearInterval(hello); return; } f.contentWindow.postMessage(JSON.stringify({ event: 'listening', id: 1, channel: 'widget' }), this.host); for (const e of ['onStateChange', 'onError']) this.send('addEventListener', e); this.volume(this.v); }, 300); };
    this.wait = setTimeout(() => { if (this.frame === f && !this.live) { this.stop(); this.onBlocked?.('YouTube did not answer. Check the internet connection or an ad blocker, then try again.'); } }, 15000); document.body.prepend(f); /* before the game's picture, so it lies behind it */ return true;
  }
  stop() { clearTimeout(this.wait); this.frame?.remove(); this.frame = null; this.item = null; }
  pause() { this.send('pauseVideo'); } resume() { this.send('playVideo'); } seek(t) { this.send('seekTo', t, true); this.time = t; }
  volume(v) { this.v = v ?? .6; const n = Math.round(this.v * 100); const now = performance.now(); if (n === this.vSent && this.frame === this.vFrame && this.live && now - this.vAt < 700 && !(n && this.muted)) return; if (this.live && now - this.vAt < 60) return; this.vAt = now; // said again now and then: the player drops what it hears before it is ready
    this.send('setVolume', n); if (n && this.muted !== false) this.send('unMute'); // it can start up muted, by the browser's choice or because it was once at nothing; setting its volume does not undo that
    if (this.live) { this.vSent = n; this.vFrame = this.frame; } }
}
