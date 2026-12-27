// The touchscreen in the middle of the dashboard. It is drawn on a canvas, worked with the mouse, and shaped to each car's own screen.
import * as T from 'three';
import { clock } from './weather.js';

const APPS = [['Music', '#e4502c'], ['Map', '#3c8f5a'], ['Phone', '#4a9c3f'], ['Car', '#3f6fae'], ['Climate', '#2f93a3'], ['Sound', '#767c84']], TABS = [['radio', 'Car radio'], ['mine', 'My music'], ['youtube', 'YouTube']];
const INK = '#f4f3ee', DIM = '#9aa3ab', HOT = '#ff6a3a', BG = '#0b0e12', CARD = '#191e24', ROW = 62, HEAD = 74;
const time = s => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, '0')}`;

export class Dash {
  constructor(music) { Object.assign(this, { music, page: 'home', scroll: 0, spots: [], hover: null, say: '', sayAt: 0, drawn: '', at: 0 }); this.ray = new T.Raycaster(); }

  // Takes over the screen of the car now being driven. Cars without one simply have none.
  fit(model) {
    this.model = model; this.canvas = model.screenCanvas; this.pad = model.screenPad; this.drawn = ''; this.quad = null; let mesh; model.group.traverse(o => { if (o.isMesh && o.material === model.display) mesh = o; }); this.mesh = mesh; if (!mesh) return;
    // The screen is flat: find the corner and edges that turn picture coordinates into a place in the car.
    const P = mesh.geometry.attributes.position, U = mesh.geometry.attributes.uv, n = P.count; let a = [0, 0, 0, 0, 0, 0], r = [[0, 0, 0], [0, 0, 0], [0, 0, 0]]; for (let i = 0; i < n; i++) { const f = [1, U.getX(i), U.getY(i)], p = [P.getX(i), P.getY(i), P.getZ(i)]; a[0] += 1; a[1] += f[1]; a[2] += f[2]; a[3] += f[1] * f[1]; a[4] += f[1] * f[2]; a[5] += f[2] * f[2]; for (let j = 0; j < 3; j++) for (let k = 0; k < 3; k++) r[j][k] += f[j] * p[k]; }
    const inv = new T.Matrix3().set(a[0], a[1], a[2], a[1], a[3], a[4], a[2], a[4], a[5]).invert(), row = j => new T.Vector3(...[0, 1, 2].map(k => [0, 1, 2].reduce((s, q) => s + inv.elements[q * 3 + j] * r[q][k], 0))); this.quad = [row(0), row(1), row(2)];
  }
  // Where a point of the picture (in canvas pixels, inside the frame) is in the world.
  place(x, y, out = new T.Vector3()) { const [o, u, v] = this.quad; return out.copy(o).addScaledVector(u, (x + this.pad[0]) / this.canvas.width).addScaledVector(v, 1 - (y + this.pad[1]) / this.canvas.height).applyMatrix4(this.mesh.matrixWorld); }

  // The screen's middle, width and which way it faces, for a camera that wants to look at it.
  panel(eye) { if (!this.quad) return null; this.mesh.updateWorldMatrix(true, false); const W = this.canvas.width - 2 * this.pad[0], H = this.canvas.height - 2 * this.pad[1], p = this.look ??= { at: new T.Vector3(), out: new T.Vector3(), up: new T.Vector3(), wide: 0, high: 0 }; this.place(W / 2, H / 2, p.at); const side = this.place(W, H / 2, _a).sub(p.at); p.wide = side.length() * 2; p.high = this.place(W / 2, 0, p.up).sub(p.at).length() * 2; p.up.normalize(); p.out.crossVectors(side.normalize(), p.up).normalize(); return p; }

  // The canvas pixel under the mouse, or null when it is not on the screen.
  under(e, camera) {
    if (!this.quad) return null; _m.set(e.clientX / innerWidth * 2 - 1, 1 - e.clientY / innerHeight * 2); this.ray.setFromCamera(_m, camera); const inv = _i.copy(this.mesh.matrixWorld).invert(), o = _a.copy(this.ray.ray.origin).applyMatrix4(inv), d = _b.copy(this.ray.ray.direction).transformDirection(inv), [c, u, v] = this.quad, n = _c.crossVectors(u, v), k = n.dot(_d.copy(c).sub(o)) / n.dot(d); if (!(k > 0)) return null;
    const p = _d.copy(o).addScaledVector(d, k).sub(c), uu = u.dot(u), vv = v.dot(v), uv = u.dot(v), pu = p.dot(u), pv = p.dot(v), q = uu * vv - uv * uv, x = (pu * vv - pv * uv) / q, y = (pv * uu - pu * uv) / q; return x >= 0 && x <= 1 && y >= 0 && y <= 1 ? { x: x * this.canvas.width - this.pad[0], y: (1 - y) * this.canvas.height - this.pad[1] } : null;
  }
  spot(p) { return p && this.spots.findLast(s => p.x >= s.x && p.x <= s.x + s.w && p.y >= s.y && p.y <= s.y + s.h); }
  point(p) { if (this.grip) { if (p) { this.grip.act(p); this.drawn = ''; } return true; } const s = this.spot(p), key = s?.key ?? null; if (key !== this.hover) { this.hover = key; this.drawn = ''; } return !!s; }
  press(p) { const s = this.spot(p); if (s) { this.grip = s.nudge ? s : null; s.act(p); this.drawn = ''; } }
  wheel(by) { const s = this.hover && this.spots.find(s => s.key === this.hover); if (s?.nudge) { s.nudge(-Math.sign(by)); this.drawn = ''; return; } this.scroll += Math.sign(by); this.drawn = ''; }
  tell(text) { this.say = text; this.sayAt = performance.now(); this.drawn = ''; }

  update(now, hour, dark) {
    if (!this.canvas) return; const m = this.music, music = this.page === 'music', live = music && m.playing; if (this.say && now - this.sayAt > 2600) { this.say = ''; this.drawn = ''; }
    const key = [this.page, m.version, m.tab, this.scroll, this.hover, clock(hour), this.say, this.page === 'car' ? Math.round((this.pane?.at ?? 0) * 40) : 0, live ? Math.floor(now / 66) : 0, this.page === 'sound' ? this.knobs.list.map(k => this.knobs.get(k[0])).join() : ''].join('|'); if (key === this.drawn || now - this.at < 60 && live) return; this.drawn = key; this.at = now;
    const x = this.x = this.canvas.getContext('2d'), [px, py] = this.pad, W = this.canvas.width - 2 * px, H = this.canvas.height - 2 * py; this.spots = []; this.video = null; x.setTransform(1, 0, 0, 1, 0, 0); x.fillStyle = BG; x.fillRect(0, 0, this.canvas.width, this.canvas.height); x.translate(px, py); x.textBaseline = 'middle';
    if (music) this.drawMusic(W, H); else if (this.page === 'car') this.drawCar(W, H); else if (this.page === 'sound') this.drawSound(W, H); else this.drawHome(W, H, hour);
    if (this.say) { this.font(30, 600); const w = x.measureText(this.say).width + 60; this.box((W - w) / 2, H - 84, w, 62, '#eceae4', 31); this.text(this.say, W / 2, H - 52, 30, '#111', 600, 'center'); }
    this.model.screenTex.needsUpdate = true;
  }

  font(px, w = 500) { this.x.font = `${w} ${px}px system-ui, sans-serif`; }
  box(x, y, w, h, col, r = 14) { const c = this.x; c.fillStyle = col; c.beginPath(); c.roundRect(x, y, w, h, r); c.fill(); }
  text(s, x, y, px, col = INK, w = 500, align = 'left', max = 0) { const c = this.x; this.font(px, w); c.fillStyle = col; c.textAlign = align; s = String(s); if (max && c.measureText(s).width > max) { while (s.length > 1 && c.measureText(s + '…').width > max) s = s.slice(0, -1); s = s.trimEnd() + '…'; } c.fillText(s, x, y); }
  tap(key, x, y, w, h, act) { this.spots.push({ key, x, y, w, h, act }); return this.hover === key; }

  icon(kind, x, y, r, col = INK) { // simple shapes, centred on x, y
    const c = this.x; c.save(); c.translate(x, y); c.scale(r, r); c.fillStyle = c.strokeStyle = col; c.lineWidth = .17; c.lineCap = c.lineJoin = 'round'; const line = (...p) => { c.beginPath(); p.forEach(([a, b], i) => i ? c.lineTo(a, b) : c.moveTo(a, b)); c.stroke(); }, fill = (...p) => { c.beginPath(); p.forEach(([a, b], i) => i ? c.lineTo(a, b) : c.moveTo(a, b)); c.closePath(); c.fill(); }, ring = (a, b, q, from = 0, to = 7) => { c.beginPath(); c.arc(a, b, q, from, Math.min(to, from + Math.PI * 2)); };
    if (kind === 'play') fill([-.5, -.75], [.8, 0], [-.5, .75]); else if (kind === 'pause') { c.fillRect(-.6, -.7, .4, 1.4); c.fillRect(.2, -.7, .4, 1.4); }
    else if (kind === 'next' || kind === 'prev') { if (kind === 'prev') c.scale(-1, 1); fill([-.7, -.65], [.35, 0], [-.7, .65]); c.fillRect(.4, -.65, .24, 1.3); }
    else if (kind === 'back') line([.35, -.7], [-.35, 0], [.35, .7]); else if (kind === 'into') line([-.3, -.6], [.3, 0], [-.3, .6]); else if (kind === 'reload') { ring(0, 0, .6, -.9, 4.2); c.stroke(); fill([.1, -.95], [.72, -.5], [.05, -.1]); }
    else if (kind === 'home') { line([-.75, 0], [0, -.7], [.75, 0]); line([-.5, -.1], [-.5, .65], [.5, .65], [.5, -.1]); }
    else if (kind === 'plus') { line([-.6, 0], [.6, 0]); line([0, -.6], [0, .6]); } else if (kind === 'minus') line([-.6, 0], [.6, 0]);
    else if (kind === 'shuffle') { line([-.8, -.45], [-.35, -.45], [.35, .45], [.75, .45]); line([-.8, .45], [-.35, .45], [.35, -.45], [.75, -.45]); fill([.6, -.75], [1, -.45], [.6, -.15]); fill([.6, .75], [1, .45], [.6, .15]); }
    else if (kind === 'Music') { ring(-.42, .5, .27); c.fill(); ring(.5, .36, .27); c.fill(); line([-.2, .5], [-.2, -.55], [.72, -.72], [.72, .36]); } else if (kind === 'Map') { ring(0, -.2, .5, Math.PI * .85, Math.PI * 2.15); c.stroke(); line([-.44, .03], [0, .8], [.44, .03]); ring(0, -.2, .15); c.fill(); }
    else if (kind === 'Phone') { c.lineWidth = .34; ring(.45, -.45, .95, Math.PI * .62, Math.PI * .88); c.beginPath(); c.arc(.5, -.5, 1.05, Math.PI * .58, Math.PI * .92); c.stroke(); } else if (kind === 'Car') { line([-.85, .3], [-.85, -.02], [-.55, -.1], [-.3, -.5], [.35, -.5], [.62, -.1], [.85, 0], [.85, .3], [-.85, .3]); for (const s of [-.48, .48]) { ring(s, .34, .2); c.fill(); } }
    else if (kind === 'Climate') { for (let i = 0; i < 3; i++) { const a = i * Math.PI / 3; line([-Math.cos(a) * .78, -Math.sin(a) * .78], [Math.cos(a) * .78, Math.sin(a) * .78]); } } else if (kind === 'Sound') { for (const [a, b] of [[-.55, .25], [0, -.35], [.55, .05]]) { line([a, -.75], [a, .75]); ring(a, b, .2); c.fill(); } } else if (kind === 'Settings') { ring(0, 0, .38); c.stroke(); c.lineWidth = .24; for (let i = 0; i < 8; i++) { const a = i * Math.PI / 4; line([Math.cos(a) * .6, Math.sin(a) * .6], [Math.cos(a) * .76, Math.sin(a) * .76]); } }
    c.restore();
  }

  drawHome(W, H, hour) {
    const m = this.music, on = m.now && (m.playing || m.time > 0); this.text(clock(hour), 40, 44, 34, INK, 600); if (on) this.text(`${m.now.title}${m.now.artist ? ', ' + m.now.artist : ''}`, W - 40, 44, 28, m.playing ? HOT : DIM, 500, 'right', W * .6);
    const cols = H > W ? 2 : H > 480 ? 3 : 6, rows = 6 / cols, cw = (W - 40) / cols, ch = (H - HEAD - 6) / rows, s = Math.min(124, cw * .78, ch * .62);
    APPS.forEach(([name, col], i) => { const cx = 20 + cw * (i % cols + .5), cy = HEAD + ch * (Math.floor(i / cols) + .5) - 14, hot = this.tap('app' + i, cx - cw / 2 + 4, cy - ch / 2 + 14, cw - 8, ch - 4, () => { if (name === 'Music') { this.page = 'music'; this.scroll = 0; } else if (name === 'Car') this.page = 'car'; else if (name === 'Sound') this.page = 'sound'; else this.tell(`${name} is not connected`); }); if (hot) this.box(cx - s / 2 - 7, cy - s / 2 - 7, s + 14, s + 14, '#ffffff', s * .27); this.box(cx - s / 2, cy - s / 2, s, s, col, s * .23); this.icon(name, cx, cy, s * .3, '#fff'); this.text(name, cx, cy + s / 2 + 28, 27, INK, 500, 'center'); });
  }

  // The driver's window, with a picture of how far down it is.
  drawCar(W, H) {
    const at = this.pane?.at ?? 0, hot = this.tap('home', 10, 6, 64, 64, () => { this.page = 'home'; }); if (hot) this.box(10, 6, 64, 64, '#2b323a', 32); this.icon('home', 42, 38, 16); this.text('Driver’s window', 92, 40, 32, INK, 650);
    const tall = H > W, h = Math.min(H - HEAD - 30, 330), w = Math.min(W * (tall ? .8 : .4), h * 1.35), x = tall ? (W - w) / 2 : 40, y = tall ? HEAD + 30 : HEAD + (H - HEAD - h) / 2 - 6, c = this.x; this.box(x, y, w, h, CARD, 22); this.box(x + 24, y + 24, w - 48, h * .55, '#05070a', 12); const top = y + 24 + h * .55 * at; if (at < .98) this.box(x + 24, top, w - 48, y + 24 + h * .55 - top, '#5d8bb0', 8); this.text(at < .02 ? 'Shut' : at > .98 ? 'Open' : `${Math.round(at * 100)}% open`, x + w / 2, y + h * .82, 30, INK, 600, 'center'); c.textAlign = 'left';
    const bx = tall ? x : x + w + 36, bw = tall ? w : W - bx - 40, bh = Math.min(84, (h - 28) / 3), down = tall ? h + 36 : 0; [['Open', 1], ['Half way', .5], ['Shut', 0]].forEach(([label, to], i) => { const by = y + down + i * (h - bh) / 2, on = Math.abs(at - to) < .02, over = this.tap('win' + i, bx, by, bw, bh, () => this.pane?.set(to)); this.box(bx, by, bw, bh, on ? HOT : over ? '#39424c' : '#232a32', 16); this.text(label, bx + bw / 2, by + bh / 2 + 1, 30, on ? '#111' : INK, 600, 'center'); });
  }

  // Bass, treble and the other music sliders: click, drag or turn the mouse wheel over one.
  drawSound(W, H) {
    const K = this.knobs, hot = this.tap('home', 10, 6, 64, 64, () => { this.page = 'home'; }); if (hot) this.box(10, 6, 64, 64, '#2b323a', 32); this.icon('home', 42, 38, 16); this.text('Sound', 92, 40, 32, INK, 650); const over = this.tap('flat', W - 170, 12, 150, 52, () => K.reset()); this.box(W - 170, 12, 150, 52, over ? '#39424c' : '#232a32', 26); this.text('Reset', W - 95, 39, 26, INK, 600, 'center');
    const cols = W > 900 ? 2 : 1, rows = Math.ceil(K.list.length / cols), note = this.music.source === 'youtube' ? 44 : 10, rh = Math.min(120, (H - HEAD - note) / rows), cw = (W - 40 - (cols - 1) * 44) / cols, NAMES = { musicVolume: 'Volume', speakers: 'Car speaker sound', balance: 'Balance' }, show = { musicVolume: v => Math.round(v * 100) + '%', speakers: v => Math.round(v * 100) + '%', speedLoud: v => v ? Math.round(v * 100) + '%' : 'Off', balance: v => v ? (v < 0 ? 'Left ' : 'Right ') + Math.round(Math.abs(v) * 100) : 'Middle' };
    K.list.forEach(([id, label, min, max, step], i) => { const x = 20 + Math.floor(i / rows) * (cw + 44), y = HEAD + i % rows * rh, v = K.get(id), to = n => K.set(id, Math.round(Math.max(min, Math.min(max, Math.round(n / step) * step)) * 100) / 100), over = this.tap('k-' + id, x - 14, y, cw + 28, rh - 4, p => to(min + (p.x - x) / cw * (max - min))), by = y + rh * .7, at = (v - min) / (max - min) * cw, from = min < 0 ? cw * -min / (max - min) : 0; this.spots.at(-1).nudge = d => to(v + d * step);
      this.text(NAMES[id] ?? label, x, y + rh * .32, 26, INK, 600); this.text((show[id] ?? (v => (v > 0 ? '+' : '') + v))(v), x + cw, y + rh * .32, 26, v === 0 || id === 'speakers' ? DIM : HOT, 600, 'right'); this.box(x, by - 5, cw, 10, '#38414a', 5); this.box(x + Math.min(from, at), by - 5, Math.abs(at - from), 10, HOT, 5); if (min < 0) this.box(x + from - 2, by - 10, 4, 20, '#6a757f', 2); this.box(x + at - 13, by - 13, 26, 26, over ? '#fff' : INK, 13); });
    if (note > 20) this.text('YouTube only follows Volume. The rest is for the radio and your songs.', W / 2, H - 22, 22, DIM, 500, 'center', W - 40);
  }

  drawMusic(W, H) {
    const m = this.music, box = m.tab === 'youtube' ? m.links[m.open] : null, songs = box?.list ? box.songs ?? [] : null, list = songs ?? m.list(m.tab), btn = (key, kind, x, y, r, act, col = INK, back) => { const hot = this.tap(key, x - r, y - r, r * 2, r * 2, act); if (back || hot) this.box(x - r, y - r, r * 2, r * 2, hot && !back ? '#2b323a' : hot ? '#ff875f' : back, r); this.icon(kind, x, y, r * .5, col); };
    // Top row: back to the apps, the three sources, volume.
    btn('home', 'home', 42, 38, 32, () => { this.page = 'home'; }); let tx = 88; for (const [id, label] of TABS) { this.font(27, 600); const w = this.x.measureText(label).width + 34, on = m.tab === id, hot = this.tap('tab' + id, tx, 8, w, 60, () => { m.tab = id; this.scroll = 0; }); if (on || hot) this.box(tx, 12, w, 52, on ? INK : '#2b323a', 26); this.text(label, tx + w / 2, 39, 27, on ? '#111' : INK, 600, 'center'); tx += w + 4; }
    const tall = H > W, vy = tall ? 108 : 38; if (tall) this.text('Volume', 24, vy + 1, 27, DIM);
    if (W > 900) btn('eq', 'Sound', W - 320, vy, 30, () => { this.page = 'sound'; }); btn('vol-', 'minus', W - 226, vy, 30, () => m.setVolume(m.volume - .1)); this.text(Math.round(m.volume * 100), W - 134, vy + 1, 27, INK, 600, 'center'); btn('vol+', 'plus', W - 42, vy, 30, () => m.setVolume(m.volume + .1));
    const top = HEAD + (tall ? 72 : 4), tube = m.source === 'youtube' && !!m.tube.item && m.tab === 'youtube', L = tall ? W - 32 : tube && songs && H < 480 ? 372 : tube ? Math.min(600, (H - top - 14) * 16 / 9) : 392, lx = 16; let y0 = top;
    if (tall) { let h = 300; if (tube) { h = L * 9 / 16; this.video = { x: lx, y: top, w: L, h }; this.box(lx, top, L, h, '#000', 6); this.playing(lx, top + h + 6, L, 176, btn, false); h += 182; } else { this.box(lx, top, L, h, CARD, 18); this.playing(lx, top, L, h, btn, false); } y0 = top + h + 14; }
    else if (tube) { this.video = { x: lx, y: top, w: L, h: L * 9 / 16 }; this.box(lx, top, L, L * 9 / 16, '#000', 6); if (H - top - L * 9 / 16 > 110) this.playing(lx, top + L * 9 / 16 + 6, L, H - top - L * 9 / 16 - 14, btn, false); } else { this.box(lx, top, L, H - top - 14, CARD, 18); this.playing(lx, top, L, H - top - 14, btn, H > 480); }
    // Right side: the list, or how to fill it.
    let y = y0; const x0 = tall ? lx : lx + L + 16, w = W - x0 - 16, short = !tall && tube && H - top - L * 9 / 16 <= 110; if (short) { this.playing(x0, top, w, 176, btn, false); y += 182; }
    if (songs) { // inside a playlist: its name, the way back, and a fresh look at what is in it
      const l = m.label(box); btn('back', 'back', x0 + 30, y + 27, 28, () => { this.scroll = Math.max(0, m.open - 1); m.open = -1; }); btn('reload', 'reload', x0 + w - 30, y + 27, 28, () => m.refresh(m.open), DIM); this.text(l.title, x0 + 70, y + 15, 27, INK, 650, 'left', w - 140); this.text(l.artist, x0 + 70, y + 42, 21, DIM, 500, 'left', w - 140); y += 62;
    } else if (m.tab !== 'radio') { const hot = this.tap('add', x0, y, w, 54, () => this.onAdd?.(m.tab)); this.box(x0, y, w, 54, hot ? '#39424c' : '#232a32', 14); this.icon('plus', x0 + 32, y + 27, 15, HOT); this.text(m.tab === 'mine' ? 'Add your own songs' : 'Add a YouTube link', x0 + 62, y + 28, 27, INK, 600, 'left', w - 76); y += 62; }
    const note = m.note || (songs && !list.length && !m.tube.blocked ? 'Getting the songs from YouTube…' : m.tab === 'youtube' && m.tube.blocked ? 'YouTube is blocked on this website. It works when the game runs on a site of its own.' : !list.length ? m.tab === 'mine' ? 'Songs you add stay in this browser.' : 'Paste a video or playlist link in the menu.' : '');
    if (note) { this.font(26); let row = ''; for (const word of note.split(' ')) { if (row && this.x.measureText(row + ' ' + word).width > w - 16) { this.text(row, x0 + 6, y + 20, 26, DIM); y += 34; row = word; } else row = row ? row + ' ' + word : word; } this.text(row, x0 + 6, y + 20, 26, DIM); y += 46; }
    const fit = Math.max(1, Math.floor((H - y - 4) / ROW)); if (songs && m.source === 'youtube' && m.index === m.open && this.followed !== m.song) { this.followed = m.song; if (m.song < this.scroll || m.song >= this.scroll + fit) this.scroll = Math.max(0, m.song - 1); } this.scroll = Math.max(0, Math.min(this.scroll, list.length - fit));
    for (let i = 0; i < Math.min(fit, list.length); i++) { const k = i + this.scroll, l = list[k], group = !songs && !!l.list, s = songs ? m.track(box, k) : m.tab === 'youtube' ? m.label(l) : l, on = m.source === m.tab && (songs ? m.index === m.open && m.song === k : m.index === k), hot = this.tap('row' + k, x0, y, w - 18, ROW - 4, () => group ? this.enter(k) : on ? m.toggle() : songs ? m.play('youtube', m.open, k) : m.play(m.tab, k)), art = m.tab === 'youtube' ? songs ? l : l.songs?.[0] ?? l.id : null, dx = m.tab === 'youtube' ? 100 : 0; if (on || hot) this.box(x0, y, w - 18, ROW - 4, on ? '#33211b' : '#20262d', 12); if (dx) { this.box(x0 + 6, y + 5, 86, 48, '#20262d', 8); const p = art && m.names.art(art); if (p) this.picture(p, x0 + 6, y + 5, 86, 48, 8); else this.icon('Music', x0 + 49, y + 29, 14, DIM); } this.text(s.title, x0 + 16 + dx * .9, y + 20, 27, on ? HOT : s.bad ? DIM : INK, 600, 'left', w - 50 - dx - (group ? 30 : 0)); this.text(s.bad ? 'Cannot play outside YouTube' : s.artist || (songs ? '' : 'Unknown artist'), x0 + 16 + dx * .9, y + 45, 21, DIM, 500, 'left', w - 50 - dx - (group ? 30 : 0)); if (group) this.icon('into', x0 + w - 44, y + 29, 14, DIM); y += ROW; }
    if (list.length > fit) { const h = fit * ROW - 4, y0 = y - fit * ROW, bar = Math.max(30, h * fit / list.length); this.tap('bar', x0 + w - 18, y0, 34, h, p => { this.scroll = Math.round((p.y - y0) / h * (list.length - fit)); }); this.box(x0 + w - 9, y0, 8, h, '#20262d', 4); this.box(x0 + w - 9, y0 + (h - bar) * this.scroll / (list.length - fit), 8, bar, '#6b757e', 4); }
  }

  // What is playing now, with its buttons. Tall screens also show the cover or a level meter.
  playing(x, y, w, h, btn, tall) {
    const m = this.music, s = m.now, mid = x + w / 2, bottom = y + h, c = this.x; let up = y + 10;
    const art = h - 184; if (art > 60) { const size = tall ? Math.min(art, w - 40) : art, pic = m.source === 'youtube' && s?.id && m.names.art(s.id); if (pic) { const wide = Math.min(w - 40, size * 16 / 9); this.picture(pic, mid - wide / 2, up + 6, wide, wide * 9 / 16, 12); } else if (s?.cover) this.cover(s, mid - size / 2, up + 6, size); else this.meter(x + 26, up + 4, w - 52, art); up += art + 4; }
    if (h > 140) { this.text(s?.title ?? 'Nothing playing', mid, up + 22, 32, INK, 650, 'center', w - 36); this.text(s?.artist ?? '', mid, up + 56, 24, DIM, 500, 'center', w - 36); } // too low for a name: the list beside it marks the song
    const by = bottom - 88, t = m.time, l = m.length, bw = w - 176, k = l ? Math.min(1, t / l) : 0; this.text(time(t), x + 18, by, 21, DIM); this.text(l ? time(l) : '', x + w - 18, by, 21, DIM, 500, 'right'); this.box(x + 88, by - 4, bw, 8, '#38414a', 4); this.box(x + 88, by - 4, bw * k, 8, HOT, 4); this.box(x + 88 + bw * k - 8, by - 8, 16, 16, INK, 8); this.tap('seek', x + 78, by - 18, bw + 20, 36, p => m.seek(Math.max(0, Math.min(1, (p.x - x - 88) / bw))));
    const cy = bottom - 38; btn('prev', 'prev', mid - 92, cy, 31, () => m.go(-1)); btn('play', m.playing ? 'pause' : 'play', mid, cy, 36, () => m.toggle(), '#111', HOT); btn('next', 'next', mid + 92, cy, 31, () => m.go(1)); btn('mix', 'shuffle', x + w - 40, cy, 28, () => m.setShuffle(!m.shuffle), m.shuffle ? HOT : DIM); c.textAlign = 'left';
  }
  meter(x, y, w, h) { const m = this.music, n = 24, d = this.data ??= new Uint8Array(64); if (m.meter && m.playing && m.source !== 'youtube') m.meter.getByteFrequencyData(d); else d.fill(0); const bw = w / n; for (let i = 0; i < n; i++) { const v = Math.max(.03, (d[Math.floor(1 + i ** 1.25 * .85)] / 255) ** 1.6); this.box(x + i * bw + 2, y + h - h * v, bw - 5, h * v, i % 2 ? '#ff6a3a' : '#e4502c', 3); } }
  cover(s, x, y, size) { if (s.pic === undefined) { s.pic = null; createImageBitmap(s.cover).then(b => { s.pic = b; this.drawn = ''; }).catch(() => { s.cover = null; this.drawn = ''; }); } if (s.pic) this.picture(s.pic, x, y, size, size, 12); }
  // A picture that fills its place, cut at the edges where the shape differs.
  picture(p, x, y, w, h, r) { const c = this.x, k = Math.min(p.width / w, p.height / h), a = w * k, b = h * k; c.save(); c.beginPath(); c.roundRect(x, y, w, h, r); c.clip(); c.drawImage(p, (p.width - a) / 2, (p.height - b) / 2, a, b, x, y, w, h); c.restore(); }
  // Opens a playlist, at the song that is on. One whose songs are not known yet starts playing, which is how YouTube tells them.
  enter(k) { const m = this.music, l = m.links[k]; m.open = k; m.touch(); this.scroll = m.playlist === l ? Math.max(0, m.song - 1) : 0; if (!l.songs) m.play('youtube', k); }

  // The browser draws the video on top of the game, so the part of it behind the steering wheel is cut away.
  behindWheel(camera, v, W, H) {
    const { steering, axis, grip } = this.model; if (!steering || !grip) return ''; const eye = _a.copy(camera.position), o = this.place(v.x, v.y, _b), ex = this.place(v.x + v.w, v.y, _c).sub(o), ey = this.place(v.x, v.y + v.h, _d).sub(o), n = _e.crossVectors(ex, ey), k = n.dot(_f.copy(o).sub(eye)), xx = ex.lengthSq(), yy = ey.lengthSq();
    steering.updateWorldMatrix(true, false); const side = _g.set(1, 0, 0).cross(axis).normalize(), over = _h.crossVectors(axis, side), rings = [[], []]; let near = false;
    for (let i = 0; i < 48; i++) { const a = i / 24 * Math.PI, c = _i2.set(0, 0, 0).addScaledVector(side, Math.cos(a) * grip).addScaledVector(over, Math.sin(a) * grip), mid = steering.localToWorld(c.clone()), out = mid.clone().sub(steering.getWorldPosition(_f)).normalize(), look = mid.clone().sub(eye).normalize(); out.addScaledVector(look, -out.dot(look)).normalize();
      for (const [j, r] of [[0, .018], [1, -.018]]) { const d = mid.clone().addScaledVector(out, r).sub(eye), t = k / n.dot(d); if (!(t > 0) || t > 50) return ''; const p = d.multiplyScalar(t).add(eye).sub(o), x = p.dot(ex) / xx * W, y = p.dot(ey) / yy * H; rings[j].push(`${x.toFixed(1)} ${y.toFixed(1)}`); if (x > -5 && x < W + 5 && y > -5 && y < H + 5) near = true; } }
    return near ? `path(evenodd, "M0 0H${W}V${H}H0Z${rings.map(r => 'M' + r.join('L') + 'Z').join('')}")` : '';
  }
  // Lays YouTube's frame exactly over its place on the screen. Out of view of the dash it is only heard.
  layVideo(camera, inside) {
    const f = this.music.tube.frame; if (!f) return; const v = this.video, W = 640, H = 360; let q = null;
    if (inside && this.quad && this.page === 'music' && v) { q = [[v.x, v.y], [v.x + v.w, v.y], [v.x + v.w, v.y + v.h], [v.x, v.y + v.h]].map(([x, y]) => { const p = this.place(x, y).project(camera); return p.z < 1 && Math.abs(p.x) < 3 ? [(p.x + 1) / 2 * innerWidth, (1 - p.y) / 2 * innerHeight] : null; }); if (q.includes(null)) q = null; }
    f.style.clipPath = q ? this.behindWheel(camera, v, W, H) : '';
    f.classList.toggle('away', !q); f.tabIndex = -1; if (!q) { f.style.transform = ''; return; }
    const [[x0, y0], [x1, y1], [x2, y2], [x3, y3]] = q, sx = x0 - x1 + x2 - x3, sy = y0 - y1 + y2 - y3, a1 = x1 - x2, a2 = x3 - x2, b1 = y1 - y2, b2 = y3 - y2, d = a1 * b2 - a2 * b1, g = (sx * b2 - a2 * sy) / d, h = (a1 * sy - sx * b1) / d;
    f.style.transform = `matrix3d(${[(x1 - x0 + g * x1) / W, (y1 - y0 + g * y1) / W, 0, g / W, (x3 - x0 + h * x3) / H, (y3 - y0 + h * y3) / H, 0, h / H, 0, 0, 1, 0, x0, y0, 0, 1].join()})`;
  }
}
const [_e, _f, _g, _h, _i2] = Array.from({ length: 5 }, () => new T.Vector3());
const _m = new T.Vector2(), _i = new T.Matrix4(), _a = new T.Vector3(), _b = new T.Vector3(), _c = new T.Vector3(), _d = new T.Vector3();
