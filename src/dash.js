// The touchscreen in the middle of the dashboard, shaped to each car's own screen. What stands on it is worked out in screenPages.js and painted by screenDraw.js; here it is laid on the glass,
// worked with the mouse, a controller or the buttons of a steering wheel, and kept up to date with as few new pictures as possible.
import * as T from 'three';
import { clock } from './weather.js';
import { LOUDEST } from './music.js';
import { COLORS, MODES } from './cabinState.js';
import { fromRgb, HOLD, layout, NEAR, nextSpot, PRESETS, RAIL, SCREENS, TONES, toRgb } from './screenPages.js';
import { ground, paint, paintCover, palette, patches } from './screenDraw.js';

const TURN = 190, clamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v)), NONE = { version: 0, has: () => false, get: () => false, set() {}, next() {} };
let HOT = ['#ff6a3a', '#ff875f', '#1a0b06'], tint = 0; export const dashColor = (hot, bright, on = '#111111') => { HOT = [hot, bright, on]; tint++; }; // the accent colour the player picked
// While the page changes, the new picture slides in under the old one, which fades. The graphics card mixes the two, so that nothing has to be painted for it. `part`: where the pages stand; the row of symbols beside them stays.
const TURNING = `uniform sampler2D old; uniform float gone, slip; uniform vec4 part;
vec3 onScreen(vec2 at) {
  if (gone <= 0.) return texture2D(emissiveMap, at).rgb;
  float here = step(part.x, at.x) * step(at.x, part.z) * step(part.y, at.y) * step(at.y, part.w);
  return mix(texture2D(emissiveMap, vec2(mix(at.x, clamp(at.x - slip, part.x, part.z), here), at.y)).rgb, texture2D(old, at).rgb, gone * here);
}`;
export class Dash {
  constructor(music) {
    Object.assign(this, { at: 0, music, lights: NONE, host: {}, page: 'home', near: false, scroll: 0, goal: 0, sheet: { spots: [], items: [] }, hover: null, ring: null, say: '', sayAt: 0, drawn: '', touched: -1e9, listing: false, half2: 0, picker: null, trip: { miles: 0, top: 0 }, covers: new Map() }); this.ray = new T.Raycaster();
    globalThis.document?.fonts && Promise.all([500, 600].map(w => document.fonts.load(`${w} 20px Barlow`))).then(() => { this.type = 1; this.drawn = ''; }, () => {}); // drawn before that, the letters would be the computer's own
  }

  // Takes over the screen of the car now being driven. Cars without one simply have none.
  fit(model) {
    if (this.model !== model) this.trip = { miles: 0, top: 0 }; this.model = model; this.canvas = model.screenCanvas; this.pad = model.screenPad; this.drawn = this.shape = ''; this.still = this.turn = null; this.quad = this.look = null; let mesh; model.group.traverse(o => { if (o.isMesh && o.material === model.display) mesh = o; }); this.mesh = mesh; if (!mesh) return; const id = model.spec?.id; if (['rx7', 'm4', 'mclaren'].includes(id)) this.straighten(mesh.geometry, id === 'rx7' ? 1.045 : 1);
    this.units = [this.canvas.width / model.screenScale, this.canvas.height / model.screenScale]; this.seatUnits = SCREENS[id]?.[4] ?? 4; this.glass(model, mesh);
    // The screen is flat: find the corner and edges that turn picture coordinates into a place in the car.
    this.quad = this.plane(mesh.geometry);
  }
  // A pane of glass with the picture shining through from behind it, instead of a picture stuck on: it mirrors what is in front of it, more so at a flat angle.
  glass(model, mesh) {
    if (model.display.userData.glass) return; const was = model.display, m = new T.MeshStandardMaterial({ color: 0, emissive: 0xffffff, emissiveMap: model.screenTex, roughness: .1, metalness: 0, side: T.DoubleSide, polygonOffset: true, polygonOffsetFactor: was.polygonOffsetFactor, polygonOffsetUnits: was.polygonOffsetUnits }), own = was.onBeforeCompile, turn = m.userData.turn = { old: { value: model.screenTex }, gone: { value: 0 }, slip: { value: 0 }, part: { value: new T.Vector4(0, 0, 1, 1) } };
    m.onBeforeCompile = s => { own(s); Object.assign(s.uniforms, turn); s.fragmentShader = s.fragmentShader.replace('#include <emissivemap_pars_fragment>', `#include <emissivemap_pars_fragment>\n${TURNING}`).replace('#include <emissivemap_fragment>', 'totalEmissiveRadiance *= onScreen(vEmissiveMapUv);').replace('#include <lights_fragment_end>', '#include <lights_fragment_end>\nreflectedLight.indirectSpecular = min(reflectedLight.indirectSpecular * .14, vec3(.03)); reflectedLight.directSpecular *= 0.; reflectedLight.indirectDiffuse *= 0.;'); }; m.customProgramCacheKey = () => 'dash glass'; // under a roof it sees only a piece of the sky; the glint of a lamp would stand on the writing like a white dot
    m.userData.glass = true; model.extra?.(m); was.dispose(); mesh.material = model.display = m; mesh.receiveShadow = true; this.shine();
  }
  // By day the screen has to stand up to the light around it; after dark it goes down with the lamps.
  shine() { const m = this.model, d = m.dim ?? 1, day = clamp((d - .4) / .5); if (!m.display?.userData.glass) return; m.display.color.setScalar(0); m.display.emissiveIntensity = d * (.62 + .23 * day); m.dials?.color.setScalar(d * (.55 + .2 * day)); }
  plane(g) {
    const P = g.attributes.position, U = g.attributes.uv, n = P.count; let a = [0, 0, 0, 0, 0, 0], r = [[0, 0, 0], [0, 0, 0], [0, 0, 0]]; for (let i = 0; i < n; i++) { const f = [1, U.getX(i), U.getY(i)], p = [P.getX(i), P.getY(i), P.getZ(i)]; a[0] += 1; a[1] += f[1]; a[2] += f[2]; a[3] += f[1] * f[1]; a[4] += f[1] * f[2]; a[5] += f[2] * f[2]; for (let j = 0; j < 3; j++) for (let k = 0; k < 3; k++) r[j][k] += f[j] * p[k]; }
    const inv = new T.Matrix3().set(a[0], a[1], a[2], a[1], a[3], a[4], a[2], a[4], a[5]).invert(), row = j => new T.Vector3(...[0, 1, 2].map(k => [0, 1, 2].reduce((s, q) => s + inv.elements[q * 3 + j] * r[q][k], 0))); return [row(0), row(1), row(2)];
  }
  // These screens are turned towards the driver, and their picture was laid on them at a slant. This turns it until it fits the glass the closest, which is along its real edges. `grow` fills more of the frame.
  straighten(g, grow) {
    if (g.userData.straight) return; g.userData.straight = true; const P = g.attributes.position, U = g.attributes.uv, n = P.count, [o, u, v] = this.plane(g), a = u.clone().normalize(), b = v.clone().addScaledVector(a, -v.dot(a)).normalize(), at = []; let best = null;
    for (let i = 0; i < n; i++) { const p = new T.Vector3().fromBufferAttribute(P, i).sub(o); at.push([p.dot(a), p.dot(b)]); }
    for (let t = -.2; t <= .2; t += .001) { const c = Math.cos(t), d = Math.sin(t), X = at.map(([x, y]) => x * c + y * d), Y = at.map(([x, y]) => y * c - x * d), x0 = Math.min(...X), y0 = Math.min(...Y), w = Math.max(...X) - x0, h = Math.max(...Y) - y0; if (!best || w * h < best.w * best.h) best = { X, Y, x0, y0, w, h }; }
    const q = new T.Vector3(), mid = new T.Vector3(); g.computeBoundingBox(); g.boundingBox.getCenter(mid); for (let i = 0; i < n; i++) { U.setXY(i, (best.X[i] - best.x0) / best.w, (best.Y[i] - best.y0) / best.h); q.fromBufferAttribute(P, i).sub(mid).multiplyScalar(grow).add(mid); P.setXYZ(i, q.x, q.y, q.z); } U.needsUpdate = P.needsUpdate = true;
  }
  // The size of the picture inside the frame, in the units everything is placed in; the canvas itself is finer.
  get size() { const [px, py] = this.pad; return [this.units[0] - 2 * px, this.units[1] - 2 * py]; }
  // Where a point of the picture (in drawing pixels, inside the frame) is in the world.
  place(x, y, out = new T.Vector3()) { const [o, u, v] = this.quad; return out.copy(o).addScaledVector(u, (x + this.pad[0]) / this.units[0]).addScaledVector(v, 1 - (y + this.pad[1]) / this.units[1]).applyMatrix4(this.mesh.matrixWorld); }

  // The screen's middle, width and which way it faces, for a camera that wants to look at it.
  panel(eye) { if (!this.quad) return null; this.mesh.updateWorldMatrix(true, false); const [W, H] = this.size, p = this.look ??= { at: new T.Vector3(), out: new T.Vector3(), up: new T.Vector3(), wide: 0, high: 0 }; this.place(W / 2, H / 2, p.at); const side = this.place(W, H / 2, _a).sub(p.at); p.wide = side.length() * 2; p.high = this.place(W / 2, 0, p.up).sub(p.at).length() * 2; p.up.normalize(); p.out.crossVectors(side.normalize(), p.up).normalize(); return p; }

  // The canvas pixel under the mouse, or null when it is not on the screen.
  under(e, camera) {
    if (!this.quad) return null; _m.set(e.clientX / innerWidth * 2 - 1, 1 - e.clientY / innerHeight * 2); this.ray.setFromCamera(_m, camera); const inv = _i.copy(this.mesh.matrixWorld).invert(), o = _a.copy(this.ray.ray.origin).applyMatrix4(inv), d = _b.copy(this.ray.ray.direction).transformDirection(inv), [c, u, v] = this.quad, n = _c.crossVectors(u, v), k = n.dot(_d.copy(c).sub(o)) / n.dot(d); if (!(k > 0)) return null;
    const p = _d.copy(o).addScaledVector(d, k).sub(c), uu = u.dot(u), vv = v.dot(v), uv = u.dot(v), pu = p.dot(u), pv = p.dot(v), q = uu * vv - uv * uv, x = (pu * vv - pv * uv) / q, y = (pv * uu - pu * uv) / q; return x >= 0 && x <= 1 && y >= 0 && y <= 1 ? { x: x * this.units[0] - this.pad[0], y: (1 - y) * this.units[1] - this.pad[1] } : null;
  }

  // Points to units: how large everything is just now.
  get k() { return this.near ? NEAR : this.seatUnits; }
  get page() { return this.page_; } set page(p) { if (p === this.page_) return; this.from = this.page_; this.page_ = p; this.scroll = this.goal = 0; this.ring = this.picker = null; this.listing = false; this.touched = this.at; this.drawn = ''; }

  // The mouse. A press on a row of a list only counts when it is let go without having pulled the list along.
  spot(p) { if (!p) return null; const k = this.k, x = p.x / k, y = p.y / k; return this.sheet.spots.findLast(s => x >= s.x && x <= s.x + s.w && y >= s.y && y <= s.y + s.h) ?? null; }
  point(p) {
    if (p) { if (!this.mouse || Math.hypot(p.x - this.mouse.x, p.y - this.mouse.y) > 1) { this.touched = this.at; this.ring = null; } this.mouse = p; }
    if (this.grip) { if (p) { this.slide(this.grip, p.x / this.k); this.drawn = ''; } return true; } if (this.pull) { if (p) { const by = this.pull.y - p.y / this.k; if (Math.abs(by) > 6) this.pull.moved = true; if (this.pull.moved) this.goal = this.scroll = clamp(this.pull.at + by, 0, this.sheet.list?.max ?? 0); } return true; }
    const s = this.spot(p), key = s?.key ?? null; if (key !== this.hover) { this.hover = key; this.drawn = ''; } return !!s;
  }
  press(p) { const s = this.spot(p); this.touched = this.at; if (!s) return; this.pressed = s.key; this.pressedAt = this.touched; this.drawn = ''; if (s.slide) { this.grip = s; this.slide(s, p.x / this.k); } else if (s.row) this.pull = { s, y: p.y / this.k, at: this.scroll, moved: false }; else this.act(...s.act); }
  release() { const q = this.pull; this.grip = this.pull = null; if (q && !q.moved) this.act(...q.s.act); this.pressed = null; this.drawn = ''; }
  slide(s, x) { const { min, max, step } = s.slide, v = clamp(min + (x - s.slide.x) / s.slide.w * (max - min), min, max); this.act(...s.act, step ? clamp(Math.round(Math.round(v / step) * step * 1e4) / 1e4, min, max) : v); }
  nudge(s, d) { const { min, max, step, v, by } = s.slide; this.act(...s.act, clamp(Math.round((v + d * (by ?? step)) * 1e4) / 1e4, min, max)); }
  wheel(by) { this.touched = this.at; const s = this.hover && this.sheet.spots.find(s => s.key === this.hover); if (s?.slide) { this.nudge(s, -Math.sign(by)); this.drawn = ''; return; } this.goal = clamp(this.goal + Math.sign(by) * (this.sheet.list?.row ?? 0) * 2, 0, this.sheet.list?.max ?? 0); }
  tell(text) { this.say = text; this.sayAt = this.at; this.drawn = ''; }

  // The same without a mouse, while leaning in: the cross of a controller or steering wheel moves a ring from button to button, one button presses, one goes back. Returns 'out' when there is nothing left to go back from.
  move(dx, dy) {
    this.touched = this.at; this.hover = null; const S = this.sheet, at = this.ring && S.spots.find(s => s.key === this.ring), L = S.list; this.drawn = '';
    if (at?.slide && dx) { this.nudge(at, dx); return; }
    if (at?.row && dy && L) { const i = at.key === 'add' ? -1 : +at.key.slice(3), to = i + dy, top = (to + L.skip) * L.row; if (to >= -L.skip && to < L.n) { this.ring = to < 0 ? 'add' : 'row' + to; this.goal = clamp(this.goal, clamp(top + L.row - L.h, 0, L.max), clamp(top, 0, L.max)); return; } }
    const s = nextSpot(S.spots, at, dx, dy); if (s) this.ring = s.key;
  }
  choose() { this.touched = this.at; const s = this.ring && this.sheet.spots.find(s => s.key === this.ring); this.drawn = ''; if (!s) { this.ring = nextSpot(this.sheet.spots, null, 0, 0)?.key ?? null; return; } this.pressed = s.key; this.pressedAt = this.touched; if (!s.slide) { const page = this.page; this.act(...s.act); if (page !== this.page) this.ring = 'to-' + this.page; } }
  back() { this.touched = this.at; this.drawn = ''; if (this.picker) this.picker = null; else if (this.page === 'music' && this.music.open >= 0 && this.music.tab === 'youtube' && (this.listing || !this.tube)) this.act('close'); else if (this.page !== 'home') { this.page = 'home'; this.ring = 'to-home'; } else return 'out'; return 'on'; }
  // `pad`: a controller, or a steering wheel standing in for one (input.js menuPad). Holding a direction repeats it.
  steer(pad, dt) {
    const on = i => (pad?.buttons[i]?.value ?? 0) > .5, was = this.down ??= {}; let out = null; for (const [i, f] of [[12, () => this.move(0, -1)], [13, () => this.move(0, 1)], [14, () => this.move(-1, 0)], [15, () => this.move(1, 0)], [0, () => this.choose()], [1, () => { if (this.back() === 'out') out = 'out'; }]]) {
      if (!on(i)) { was[i] = undefined; continue; } if (was[i] === undefined) { was[i] = this.held === false ? 1e9 : .42; if (was[i] < 1e9) f(); } else if (i > 1 && (was[i] -= dt) < 0) { was[i] = .11; f(); } } this.held = true; return out;
  }
  // Leaning in with a button still down from driving must not press anything.
  lean(near) { if (near === this.near) return; this.near = near; this.held = false; this.down = {}; this.ring = this.hover = null; this.scroll = this.goal = 0; this.drawn = ''; }

  sleep() { this.page = this.page === 'off' ? 'home' : 'off'; } // the car's own button for a dark screen
  // What a press does.
  act(what, a, b) {
    const m = this.music, L = this.lights; this.drawn = '';
    ({ page: () => { if (a === 'music' && this.page !== 'music') m.tab = m.source; this.page = a; }, wake: () => { this.page = 'home'; }, view: () => { m.tab = 'youtube'; this.listing = a === 'list'; this.goal = this.scroll = 0; }, tab: () => { m.tab = a; this.scroll = this.goal = 0; this.listing = true; m.touch(); }, toggle: () => m.toggle(), go: () => m.go(a), shuffle: () => m.setShuffle(!m.shuffle), seek: () => m.seek(a),
      volume: () => this.act('volumeTo', clamp(this.volume + a, 0, 100)), volumeTo: () => m.setVolume(a / 100 * LOUDEST), knob: () => this.knobs?.set(a, b), preset: () => TONES.forEach((k, j) => this.knobs?.set(k, PRESETS[a][j + 1])),
      row: () => this.row(a), add: () => this.onAdd?.(a), close: () => { this.goal = this.scroll = 0; m.open = -1; m.touch(); }, reload: () => m.refresh(m.open),
      light: () => L.next(a), set: () => L.set(a, b), picker: () => { this.picker = this.picker ? null : { ...fromRgb(L.get('led') || 0xff0000) }; }, hue: () => { this.picker.hue = a % 1; this.picker.sat ||= 1; L.set('led', toRgb(this.picker)); }, sat: () => { this.picker.sat = a; L.set('led', toRgb(this.picker)); }, half: () => { this.half2 = a; },
      window: () => this.pane?.set(this.pane.at > .02 ? 0 : 1), windowTo: () => this.pane?.set(a), do: () => this.host.act?.(a) })[what]?.();
  }
  row(i) { const m = this.music, box = this.inside, l = this.list[i]; if (!l) return; const on = this.isOn(i); if (!box && l.list) { this.enter(i); return; } if (on) { if (this.tube) this.listing = false; else m.toggle(); return; } if (box) m.play('youtube', m.open, i); else m.play(m.tab, i); if (m.tab === 'youtube') this.listing = false; }
  // Opens a playlist, at the song that is on. One whose songs are not known yet starts playing, which is how YouTube tells them.
  enter(k) { const m = this.music, l = m.links[k]; m.open = k; m.touch(); this.listing = true; this.scroll = this.goal = 0; this.follow = m.playlist === l; if (!l.songs) m.play('youtube', k); }
  get volume() { return Math.round(this.music.volume / LOUDEST * 100); }
  get inside() { const m = this.music, l = m.tab === 'youtube' ? m.links[m.open] : null; return l?.list ? l : null; } // the playlist that is open
  get list() { const m = this.music, l = this.inside; return l ? l.songs ?? [] : m.list(m.tab); }
  get tube() { const m = this.music; return m.source === 'youtube' && !!m.tube.item && !m.tube.blocked; } // a video is on
  isOn(i) { const m = this.music; return m.source === m.tab && (this.inside ? m.index === m.open && m.song === i : m.index === i); }

  // Everything the pages show, as plain values.
  env(now, hour) {
    const m = this.music, s = m.now, [W, H] = this.size, k = this.k, [time, half] = clock(hour).split(' '), tube = m.source === 'youtube', K = this.knobs, box = this.inside, pic = id => id ? m.names.art(id) : null;
    const one = (l, i) => { const t = box ? m.track(box, i) : m.tab === 'youtube' ? m.label(l) : l; return { title: t.title, artist: t.bad ? 'Cannot play outside YouTube' : t.artist || (m.tab === 'mine' ? 'Unknown artist' : ''), on: this.isOn(i), bad: t.bad, group: !box && !!l.list, get art() { return m.tab === 'youtube' ? pic(box ? l : l.songs?.[0] ?? l.id) : null; } }; };
    const note = m.note || (box && !this.list.length && !m.tube.blocked ? 'Getting the songs from YouTube…' : m.tab === 'youtube' && m.tube.blocked ? 'YouTube is blocked on this website. It works when the game runs on a site of its own.' : !this.list.length && !box ? m.tab === 'mine' ? 'Songs you add stay in this browser.' : 'Paste a video or playlist link in the menu.' : '');
    return { W: W / k, H: H / k, lean: this.near, right: !((this.model.spec?.eye?.[0] ?? -1) > 0), page: this.page, hover: this.hover, clock: time, half, say: this.say, video: this.tube && m.tab === 'youtube', listing: this.listing, idle: this.idle, scroll: this.scroll, lights: this.lights, colors: COLORS, modes: MODES, picker: this.picker, half2: this.half2,
      m: { title: s?.title ?? 'Nothing playing', artist: s?.artist ?? '', playing: m.playing, time: m.time, length: m.length, shuffle: m.shuffle, volume: this.volume, source: m.source, tab: m.tab, tube: this.tube, live: this.live, note, inside: box && m.label(box), list: this.page === 'music' ? this.list.map(one) : [] },
      knobs: { volume: { v: this.volume, min: 0, max: 100, step: 1, base: 40 }, ...Object.fromEntries((K?.list ?? []).map(([id, , min, max, step]) => [id, { v: K.get(id), min, max, step, base: K.base(id) }])) }, window: { at: this.pane?.at ?? 0, fixed: !!this.model.spec?.netted },
      car: { wipers: 'Auto', headlights: 'Auto', gearbox: 'Automatic', fuel: 1, ...this.host.car?.(), ...this.trip } };
  }
  went(speed, dt) { const t = this.trip; t.miles += speed * dt / 1609.34; t.top = Math.max(t.top, speed * 2.23694); }

  // `now` in ms. A new picture is painted and sent to the graphics card only when it would differ from the last one.
  update(now, hour) {
    if (!this.canvas || !this.mesh) return; const m = this.music, dt = Math.min(.05, (now - this.at) / 1000), page = this.page, night = this.night = (this.model.dim ?? 1) < (this.night ? .62 : .5); this.at = now; this.shine(); if (this.say && now - this.sayAt > 2600) this.say = ''; if (this.pressed && now - this.pressedAt > 90 && !this.grip && !this.pull) this.pressed = null;
    if (this.pull && !this.pull.moved && now - this.pressedAt > 90) this.pressed = null; if (page === 'music' && m.version !== this.known) { this.known = m.version; const L = this.sheet.list; if (L && this.inside && (this.follow || this.followed !== m.song) && m.source === 'youtube' && m.index === m.open) { this.follow = false; this.followed = m.song; this.goal = clamp((m.song - 1) * L.row, 0, Math.max(0, this.list.length * L.row - L.h)); } }
    const tube = m.tube; this.live = !!tube.live || now - (tube.began ?? 0) > 2600; this.idle = now - this.touched > HOLD && !this.ring; const max = this.sheet.list?.max ?? 0; if (!this.pull) this.goal = clamp(this.goal, 0, max); this.scroll += (this.goal - this.scroll) * (1 - Math.exp(-14 * dt)); if (Math.abs(this.goal - this.scroll) < .3) this.scroll = this.goal;
    const music = page === 'music', lit = page === 'lights' || page === 'home' || page === 'car', running = page === 'home' || music, watching = music && this.tube && m.tab === 'youtube' && !this.listing, beat = this.near && music && m.playing && !watching ? Math.floor(now / 83) : 0, half = watching && this.idle;
    const key = [page, this.near, m.version, m.tab, this.listing, half, music ? this.scroll.toFixed(1) : 0, this.hover, this.ring, this.pressed, clock(hour), this.say, this.live, this.tube, tint, night, this.type, lit ? this.lights.version : 0, this.picker && page === 'lights' ? 1 : 0, this.half2, page === 'car' ? Math.round((this.pane?.at ?? 0) * 40) : (this.pane?.at ?? 0) > .02, running && !half ? Math.floor(m.time * (this.near ? 4 : 1)) + '/' + m.length : 0, beat, page === 'sound' ? this.volume + ',' + (this.knobs?.list ?? []).map(k => this.knobs.get(k[0])).join() : 0, page === 'car' || page === 'home' ? JSON.stringify(this.host.car?.() ?? 0) : 0, page === 'car' ? this.trip.miles.toFixed(1) + Math.round(this.trip.top) : 0].join('|');
    this.fade(now); if (key === this.drawn || now - this.sentAt < 8 && now >= this.sentAt && this.shape === this.shaped()) return; this.drawn = key; this.sentAt = now; this.count = (this.count ?? 0) + 1; this.draw(now, hour, night); // no screen needs more than about 120 pictures a second
  }
  shaped() { return [this.page === 'music' && this.tube && this.music.tab === 'youtube' && !this.listing ? 'video' : this.page, this.near].join(); }
  fade(now) {
    const u = this.model.display.userData.turn, t = this.turn; if (!u || !t) return; const e = clamp((now - t.at) / TURN), ease = 1 - (1 - e) ** 3; if (e >= 1) { this.turn = null; u.gone.value = 0; return; }
    u.old.value = t.old; u.gone.value = 1 - ease; u.slip.value = (1 - ease) * 16 * t.way * this.k / this.units[0]; u.part.value.copy(t.part);
  }
  // The screen has two pictures: the one that shows, and the one the next page is painted on while the first still fades. The one for the view from the seat keeps its size that way when leaning in and out.
  flip() {
    const m = this.model, other = m.screenSpare ??= (() => { const canvas = document.createElement('canvas'), tex = m.screenTex.clone?.() ?? { dispose() {} }; canvas.width = canvas.height = 1; tex.source = new T.Source(canvas); return { canvas, tex, scale: 0 }; })(), was = { canvas: this.canvas, tex: m.screenTex, scale: m.screenScale };
    m.screenSpare = was; this.canvas = m.screenCanvas = other.canvas; m.screenTex = other.tex; m.screenScale = other.scale; m.display.emissiveMap = other.tex; return was.tex;
  }
  draw(now, hour, night) {
    const shape = this.shaped(), scale = this.near ? this.host.fine?.() ? 2 : 1.5 : 1.2; let turn = null;
    if (this.shape && shape !== this.shape) { const order = RAIL.map(r => r[0]), near = this.shape.split(',')[1] !== String(this.near); turn = { at: now, way: near ? 0 : Math.sign(order.indexOf(this.page) - order.indexOf(this.shape.split(',')[0])) || 1, old: this.flip() }; this.still = null; } this.shape = shape;
    const c = this.canvas, w = Math.round(this.units[0] * scale), h = Math.round(this.units[1] * scale); if (c.width !== w || c.height !== h) { c.width = w; c.height = h; this.model.screenScale = scale; this.model.screenTex.dispose(); this.still = null; } // a texture keeps the size it was made with, so it is made anew
    const k = this.k, env = this.env(now, hour), S = this.sheet = layout(env), colors = palette(...HOT, night), m = this.music, s = m.now; if (this.goal > (S.list?.max ?? 0)) this.goal = S.list?.max ?? 0;
    const zoom = scale * k, left = this.pad[0] * scale, top = this.pad[1] * scale, ring = this.ring && S.spots.find(q => q.key === this.ring), state = { colors, pressed: this.pressed, ring, k: zoom, title: env.m.title, cover: this.cover(s), art: t => this.painted(t), beat: m.playing ? now / 1000 : 0, hue: this.picker?.hue };
    if (turn) { const R = turn.way && S.rail, [W, H] = this.units, x = v => (this.pad[0] + v * k) / W, y = v => 1 - (this.pad[1] + v * k) / H; turn.part = R ? new T.Vector4(x(R.x), y(R.y + R.h), x(R.x + R.w), y(R.y)) : new T.Vector4(0, 0, 1, 1); this.turn = turn; this.fade(now); }
    const put = (x, a, b, only) => { x.setTransform(1, 0, 0, 1, -a, -b); ground(x, colors, w, h); x.setTransform(zoom, 0, 0, zoom, left - a, top - b); paint(x, S, state, 0, S.items.length, only); };
    // A clock, a bar or the dancing beat is a small piece of the picture: only the pieces that differ are painted and sent. A large screen repainted and sent whole many times a second held up the game.
    const look = [scale, k, night, tint, this.type, this.pressed, ring && [ring.key, ring.x, ring.y, ring.w, ring.h].join(), state.title, state.hue], same = this.still && this.renderer && look.every((v, i) => v === this.still.look[i]) && state.cover === this.still.cover, bits = same ? patches(this.still.items, S.items) : null; this.still = { look, cover: state.cover, items: S.items };
    const cut = bits?.map(b => { const x0 = clamp(Math.floor((left + b.x * zoom) / 16) * 16, 0, w), y0 = clamp(Math.floor((top + b.y * zoom) / 16) * 16, 0, h), x1 = clamp(x0 + Math.ceil((left + (b.x + b.w) * zoom - x0) / 64) * 64, 0, w), y1 = clamp(y0 + Math.ceil((top + (b.y + b.h) * zoom - y0) / 16) * 16, 0, h); return [x0, y0, x1 - x0, y1 - y0]; }).filter(q => q[2] > 0 && q[3] > 0);
    if (cut && cut.reduce((n, q) => n + q[2] * q[3], 0) < w * h * .4) {
      const tex = this.model.screenTex; cut.forEach(([a, b, wide, high], i) => { const p = this.piece(wide, high); put(p.x, a, b, { x: (a - left) / zoom, y: (b - top) / zoom, w: wide / zoom, h: high / zoom }); tex.mipmapsAutoUpdate = i === cut.length - 1; this.renderer.copyTextureToTexture(p.tex, tex, null, _m.set(a, h - b - high)); }); return;
    }
    put(this.x = c.getContext('2d'), 0, 0); this.sent = (this.sent ?? 0) + 1; this.model.screenTex.needsUpdate = true;
  }
  piece(w, h) { const all = this.pieces ??= new Map(), key = w + 'x' + h; let p = all.get(key); if (!p) { const canvas = document.createElement('canvas'); canvas.width = w; canvas.height = h; p = { x: canvas.getContext('2d'), tex: new T.CanvasTexture(canvas) }; if (all.size > 15) all.delete(all.keys().next().value); all.set(key, p); } return p; } // never made into a texture of its own: only copied from
  // The cover of what is playing: YouTube's, the one in the song's own file, or one painted from its name.
  cover(s) { if (!s) return null; if (this.music.source === 'youtube') return s.id ? this.music.names.art(s.id) : null; if (!s.cover) return null; if (s.pic === undefined) { s.pic = null; createImageBitmap(s.cover).then(b => { s.pic = b; this.drawn = ''; }).catch(() => { s.cover = null; this.drawn = ''; }); } return s.pic; }
  painted(name) { let c = this.covers.get(name); if (!c) { c = document.createElement('canvas'); c.width = c.height = 256; paintCover(c.getContext('2d'), name); this.covers.set(name, c); if (this.covers.size > 40) this.covers.delete(this.covers.keys().next().value); } return c; }

  // The browser draws the video on top of the game, so what stands before it is cut away. This is the rim of the steering wheel, wider where the driver's hands hold it: its two edges as a path in the video's own pixels, or nothing.
  behindWheel(camera, v, W, H) {
    const { steering, axis, grip, driver } = this.model; if (!steering || !grip || !steering.visible) return ''; const eye = _a.copy(camera.position), o = this.place(v.x, v.y, _b), ex = this.place(v.x + v.w, v.y, _c).sub(o), ey = this.place(v.x, v.y + v.h, _d).sub(o), n = _e.crossVectors(ex, ey), k = n.dot(_f.copy(o).sub(eye)), xx = ex.lengthSq(), yy = ey.lengthSq();
    steering.updateWorldMatrix(true, false); const side = _g.set(1, 0, 0).cross(axis).normalize(), over = _h.crossVectors(axis, side), rings = [[], []], hands = driver && driver.mode !== 'off' && driver.group.visible ? ['handL', 'handR'].map(b => driver.pos[driver.bone(b)].clone().applyMatrix4(driver.group.matrixWorld)) : []; let near = false;
    for (let i = 0; i < 96; i++) { const a = i / 48 * Math.PI, c = _i2.set(0, 0, 0).addScaledVector(side, Math.cos(a) * grip).addScaledVector(over, Math.sin(a) * grip), mid = steering.localToWorld(c.clone()), out = mid.clone().sub(steering.getWorldPosition(_f)).normalize(), look = mid.clone().sub(eye).normalize(), held = hands.reduce((q, h) => Math.max(q, clamp((.13 - h.distanceTo(mid)) / .05)), 0), wide = .018 + .018 * held * held * (3 - 2 * held); out.addScaledVector(look, -out.dot(look)).normalize();
      for (const [j, r] of [[0, wide], [1, -wide]]) { const d = mid.clone().addScaledVector(out, r).sub(eye), t = k / n.dot(d); if (!(t > 0) || t > 50) return ''; const p = d.multiplyScalar(t).add(eye).sub(o), x = p.dot(ex) / xx * W, y = p.dot(ey) / yy * H; rings[j].push(`${x.toFixed(1)} ${y.toFixed(1)}`); if (x > -5 && x < W + 5 && y > -5 && y < H + 5) near = true; } }
    return near ? rings.map(r => 'M' + r.join('L') + 'Z').join('') : '';
  }
  // The driver's arms, where they are between the eye and the video: each of the four halves as an outline in the video's own pixels.
  arms(camera, v, W, H) {
    const D = this.model.driver; if (!D || D.mode === 'off' || !D.group.visible) return []; const eye = camera.position, o = this.place(v.x, v.y), ex = this.place(v.x + v.w, v.y).sub(o), ey = this.place(v.x, v.y + v.h).sub(o), n = new T.Vector3().crossVectors(ex, ey), far = n.dot(o.clone().sub(eye)), xx = ex.lengthSq(), yy = ey.lengthSq(), at = b => D.pos[D.bone(b)].clone().applyMatrix4(D.group.matrixWorld), out = [];
    for (const s of ['L', 'R']) { const [hand, elbow, shoulder] = ['hand', 'farm', 'uarm'].map(b => at(b + s)); for (const [a, b, ra, rb] of [[hand, elbow, .042, .056], [elbow, shoulder, .054, .056]]) {
      const deep = p => n.dot(p.clone().sub(eye)) / far, dots = [], p = [a.clone(), b.clone()], d = p.map(deep); if (d[0] < .34 && d[1] < .34 || d[0] > .98 && d[1] > .98) continue; for (const [i, j] of [[0, 1], [1, 0]]) if (d[i] < .34) p[i].lerp(p[j], (.34 - d[i]) / (d[j] - d[i])); // what is beside or behind the eye covers nothing
      p.forEach((c, i) => { const look = c.clone().sub(eye).normalize(), u = new T.Vector3().crossVectors(look, _i2.set(0, 1, 0)).normalize(), w = new T.Vector3().crossVectors(u, look); for (let k = 0; k < 14; k++) { const q = c.clone().addScaledVector(u, Math.cos(k * .4488) * (i ? rb : ra)).addScaledVector(w, Math.sin(k * .4488) * (i ? rb : ra)).sub(eye), t = far / n.dot(q); if (t > 0) { q.multiplyScalar(t).add(eye).sub(o); dots.push([q.dot(ex) / xx * W, q.dot(ey) / yy * H]); } } });
      const h = hull(dots); if (h.length > 2 && Math.max(...h.map(q => q[0])) > 0 && Math.min(...h.map(q => q[0])) < W && Math.max(...h.map(q => q[1])) > 0 && Math.min(...h.map(q => q[1])) < H) out.push(h); } } return out;
  }
  // Cuts out the wheel and the arms together. Shapes that overlap cannot be left out by one path, so every one has a path of its own, and each of them is cut by the next.
  cut(camera, v, W, H) {
    const rim = this.behindWheel(camera, v, W, H), shapes = [...rim ? [rim] : [], ...this.arms(camera, v, W, H).map(h => 'M' + h.map(q => q.map(c => c.toFixed(1)).join(' ')).join('L') + 'Z')], r = (W * .012).toFixed(1); if (!shapes.length) return `inset(1px round ${r}px)`; const NS = 'http://www.w3.org/2000/svg', all = this.cuts ??= (() => { const svg = document.createElementNS(NS, 'svg'), list = [0, 1, 2, 3, 4, 5].map(i => { const c = document.createElementNS(NS, 'clipPath'), p = document.createElementNS(NS, 'path'); c.id = 'tube-cut' + i; p.setAttribute('clip-rule', 'evenodd'); c.append(p); svg.append(c); return [c, p]; }); svg.style.cssText = 'position:fixed;width:0;height:0'; document.body.append(svg); return list; })();
    const frame = `M${r} 1H${W - r}Q${W - 1} 1 ${W - 1} ${r}V${H - r}Q${W - 1} ${H - 1} ${W - r} ${H - 1}H${r}Q1 ${H - 1} 1 ${H - r}V${r}Q1 1 ${r} 1Z`, paths = [frame, ...shapes.map(d => 'M-9e4 -9e4H9e4V9e4H-9e4Z' + d)]; if (this.cutAs !== (this.cutAs = paths.join('|'))) all.forEach(([c, p], i) => { if (!paths[i]) return; p.setAttribute('d', paths[i]); if (paths[i + 1]) c.setAttribute('clip-path', `url(#tube-cut${i + 1})`); else c.removeAttribute('clip-path'); }); return 'url("#tube-cut0")';
  }
  // Lays YouTube's frame exactly over its place on the screen. It comes in once it has a picture, moves along when its place changes, and fades when its page is left. Out of view of the dash it is only heard.
  layVideo(camera, inside) {
    const f = this.music.tube.frame; if (!f) { this.laid = null; return; } const now = performance.now(), v = this.sheet.video, big = this.near, W = big ? 1280 : 640, H = big ? 720 : 360, k = this.k, on = inside && this.quad && this.page === 'music' && v && this.live; let q = null, r = this.laid;
    if (f !== this.framed) { this.framed = f; f.addEventListener('pointerenter', () => { this.touched = this.at; }); } // the mouse over the video itself is the video's: the game only sees it come and go
    if (on) { const to = { x: v.x * k, y: v.y * k, w: v.w * k, h: v.h * k }, e = r?.on ? 1 - Math.exp(-Math.min(.1, (now - r.at) / 1000) * 15) : 1; if (!r?.on) r = { ...to }; for (const i of 'xywh') { r[i] += (to[i] - r[i]) * e; if (Math.abs(to[i] - r[i]) < .5) r[i] = to[i]; } this.laid = Object.assign(r, { at: now, on: true }); } else if (r) r.on = false;
    if (inside && this.quad && r) { q = [[r.x, r.y], [r.x + r.w, r.y], [r.x + r.w, r.y + r.h], [r.x, r.y + r.h]].map(([x, y]) => { const p = this.place(x, y).project(camera); return p.z < 1 && Math.abs(p.x) < 3 ? [(p.x + 1) / 2 * innerWidth, (1 - p.y) / 2 * innerHeight] : null; }); if (q.includes(null)) q = null; }
    const s = f.style, set = (k, v) => { if (s[k] !== v) s[k] = v; }; if (f.tabIndex !== -1) f.tabIndex = -1; if (f.classList.contains('away') !== (!on || !q)) f.classList.toggle('away'); set('transition', inside && q ? 'opacity .22s' : 'none'); if (!q) { set('transform', ''); set('clipPath', ''); return; }
    set('width', W + 'px'); set('height', H + 'px'); set('filter', `brightness(${(.44 + .4 * (Math.round((this.model.dim ?? 1) * 25) / 25)).toFixed(2)})`); set('clipPath', this.cut(camera, r, W, H));
    const [[x0, y0], [x1, y1], [x2, y2], [x3, y3]] = q, sx = x0 - x1 + x2 - x3, sy = y0 - y1 + y2 - y3, a1 = x1 - x2, a2 = x3 - x2, b1 = y1 - y2, b2 = y3 - y2, d = a1 * b2 - a2 * b1, g = (sx * b2 - a2 * sy) / d, h = (a1 * sy - sx * b1) / d;
    const flat = q.flat(); if (s.transform && this.laidAt?.f === f && this.laidAt.W === W && flat.every((n, i) => Math.abs(n - this.laidAt.flat[i]) < .05)) return; this.laidAt = { f, W, flat }; // still in its place: the browser need not lay it out again
    s.transform = `matrix3d(${[(x1 - x0 + g * x1) / W, (y1 - y0 + g * y1) / W, 0, g / W, (x3 - x0 + h * x3) / H, (y3 - y0 + h * y3) / H, 0, h / H, 0, 0, 1, 0, x0, y0, 0, 1].join()})`;
  }
}
// The outline round a handful of points.
export function hull(p) { p = [...p].sort((a, b) => a[0] - b[0] || a[1] - b[1]); const half = l => { const o = []; for (const q of l) { while (o.length > 1 && (o.at(-1)[0] - o.at(-2)[0]) * (q[1] - o.at(-2)[1]) <= (o.at(-1)[1] - o.at(-2)[1]) * (q[0] - o.at(-2)[0])) o.pop(); o.push(q); } o.pop(); return o; }; return [...half(p), ...half(p.reverse())]; }
const [_e, _f, _g, _h, _i2] = Array.from({ length: 5 }, () => new T.Vector3());
const _m = new T.Vector2(), _i = new T.Matrix4(), _a = new T.Vector3(), _b = new T.Vector3(), _c = new T.Vector3(), _d = new T.Vector3();
