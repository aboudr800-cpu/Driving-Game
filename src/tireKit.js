// Tyres: five kinds of our own brand (src/tires/kinds.js), in any size, worked out fast enough to follow a slider.
// The big grooves and the cuts through the shoulder are real shape; sipes, letters and scallops are relief worked out from a height picture (tools/rims/tires.py).
// Space: that of one corner of the car: the wheel turns about z, +z points out of the car, z = 0 is the middle of the rim. Metres.
import * as T from 'three';
import { once, until } from './stock.js';
import { KINDS, GLYPHS, lean, pitches, sizeText } from './tires/kinds.js';
export { KINDS, sizeText };

const smooth = (a, b, x) => { const t = Math.min(1, Math.max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t); }, mix = (a, b, t) => a + (b - a) * t;
const FINE = 220; // points along half of the outline

// Half of the tyre's outline, from where the rubber leaves the rim to the middle of the tread: z and r of FINE + 1 points, how far along each lies, and which way is out.
// `d` is { R, rimR, width, rimWidth, stretch }. A tyre narrower than its rim (or with stretch) leans in from the rim to the tread; a tall one bulges.
export function tireOutline(k, d, out = {}) {
  const { R, rimR, width, rimWidth } = d, st = d.stretch ?? 0, S = k.shape, w = width / 2, wall = R - rimR - .0118, small = Math.min(1, wall / .06), round = S.round / 1000 * (1 + .9 * st) * small, zf = rimWidth / 2 - .0006, rf = rimR + .0118;
  const spread = w - zf, full = smooth(-.012, .007, spread) * (1 - .55 * st); // 1 = the wall stands out past the rim, 0 = it runs straight from the rim to the shoulder
  const lean = (S.lean / 1000) * (1 + 1.1 * st) * mix(1, 1.15, 1 - small), zc = Math.max(.05, w - lean), rc = R - S.crown / 1000, ry = rc - rf;
  const zm = mix(zf + (zc - zf) * S.belly + .0035, w, full), rm = rf + ry * (S.belly + .03 * full), slope = (zc - zf) / ry; // the belly
  // The wall comes to the shoulder on a line towards the corner point (zc, rc); the shoulder rounds that corner off.
  let ax = zm - zc, ay = rm - rc, q = Math.hypot(ax, ay); ax /= q; ay /= q; const rr = Math.min(round, q * .72), sx = zc + ax * rr, sy = rc + ay * rr, ez = zc - rr * 1.1, crown = z => R - S.crown / 1000 * Math.abs(z / zc) ** 2.6, er = crown(ez), es = 2.6 * S.crown / 1000 / zc * (ez / zc) ** 1.6;
  const Z = out.z ??= new Float64Array(FINE + 1), Q = out.r ??= new Float64Array(FINE + 1), L = out.s ??= new Float64Array(FINE + 1); let n = 0;
  const curve = (x0, y0, tx0, ty0, x1, y1, tx1, ty1, m, last) => { for (let i = 0; i < m + (last ? 1 : 0); i++) { const t = i / m, t2 = t * t, t3 = t2 * t, a = 2 * t3 - 3 * t2 + 1, b = t3 - 2 * t2 + t, c = 3 * t2 - 2 * t3, e = t3 - t2; Z[n] = x0 * a + tx0 * b + x1 * c + tx1 * e; Q[n++] = y0 * a + ty0 * b + y1 * c + ty1 * e; } };
  const h1 = rm - rf, h2 = Math.hypot(sx - zm, sy - rm), t0 = mix(slope * h1, Math.max(.9 * h1, 2.2 * (zm - zf)), full), tm = slope * (1 - full), c2 = rr * 1.72;
  curve(zf, rf, t0, h1 * mix(1, .9, full), zm, rm, tm * h1, h1, 60); curve(zm, rm, tm * h2, h2, sx, sy, -ax * h2, -ay * h2, 40); curve(sx, sy, -ax * c2, -ay * c2, ez, er, -c2, es * c2, 50);
  for (let i = 0; i <= FINE - 150; i++) { const z = ez * (1 - i / (FINE - 150)); Z[n] = z; Q[n++] = crown(z); }
  L[0] = 0; for (let i = 1; i <= FINE; i++) L[i] = L[i - 1] + Math.hypot(Z[i] - Z[i - 1], Q[i] - Q[i - 1]);
  let i = 100; const rb = R - S.drop / 1000 * Math.min(1, small * 1.05); while (Q[i] < rb && i < 150) i++; const t = (rb - Q[i - 1]) / (Q[i] - Q[i - 1] || 1); out.border = L[i - 1] + (L[i] - L[i - 1]) * Math.min(1, Math.max(0, t)); out.total = L[FINE]; return out;
}
// Reads the outline at s metres along it (s grows from row to row, so the search goes on where it stopped). at: [z, r, normal z, normal r]
let _i = 1; function read(o, s, at) { const L = o.s, Z = o.z, Q = o.r; if (_i > FINE || L[_i - 1] > s) _i = 1; while (_i < FINE && L[_i] < s) _i++; const a = _i - 1, h = L[_i] - L[a] || 1e-9, t = Math.max(0, (s - L[a]) / h), p = Math.max(0, a - 1), q = Math.min(FINE, _i + 1), dz1 = Z[_i] - Z[p], dr1 = Q[_i] - Q[p], dz2 = Z[q] - Z[a], dr2 = Q[q] - Q[a], dz = mix(dz1, dz2, t), dr = mix(dr1, dr2, t), l = Math.hypot(dz, dr) || 1; at[0] = mix(Z[a], Z[_i], t); at[1] = mix(Q[a], Q[_i], t); at[2] = dr / l; at[3] = -dz / l; }

// What does not change with the size is worked out once for each kind and fineness: rows, columns, how the triangles hang together, where on the pictures each corner lies.
const plans = new Map();
function plan(id, near) {
  const key = id + near; if (plans.has(key)) return plans.get(key); const k = KINDS[id], t = k.tread, W = k.wall, D = t.D;
  // Columns: a block, its cut, and so on round the tyre. For each: which part of a turn, and whether it lies at the bottom of a cut.
  const half = pitches(k), cuts = near && t.slots.length > 0, per = cuts ? 4 : near ? (t.P > 60 ? 2 : 3) : 1, [c0, cw] = t.cut, e = .012, marks = cuts ? [[c0, 0], [c0 + e, 1], [c0 + cw - e, 1], [c0 + cw, 0]] : Array.from({ length: per }, (_, i) => [i / per, 0]);
  if (cuts) for (let j = marks.length; j--;) { const a = marks[j][0], b = marks[j + 1]?.[0] ?? marks[0][0] + 1, more = Math.ceil((b - a) * t.P < .02 ? 1 : (b - a) * 210 / t.P); marks.splice(j + 1, 0, ...Array.from({ length: more - 1 }, (_, i) => [a + (b - a) * (i + 1) / more, marks[j][1] && marks[(j + 1) % marks.length][1] ? 1 : 0])); } // long blocks get more corners, or the tyre would look like a polygon
  const col = []; for (let p = 0; p <= t.P; p++) for (const [q, deep] of marks) { col.push({ p: p + q, deep }); if (p === t.P) break; } const nc = col.length, n = t.P / 2; // the last column stands on the first
  const turn = p => { const h = Math.floor(p / n), q = p - h * n, i = Math.min(n - 1, Math.floor(q)); return (h + half[i] + (half[i + 1] - half[i]) * (q - i)) / 2; };
  // Rows over the tread: [across, depth of the groove, depth of the cut, more depth?]
  const at = new Set(near ? [0, 3, 7, 11, 15, 19, 23, 28, 34, D / 2] : [0, 8, 17, 28, D / 2]); for (const x of [...at]) at.add(D - x); let rows = [...at].map(x => [x, 0]); const g3 = [];
  if (near) for (const [c, w, d] of t.grooves) { const a = c - w / 2, b = c + w / 2, i = Math.min(1.1, w * .22); g3.push([a, b]); rows = rows.filter(r => r[0] < a - 2 || r[0] > b + 2); rows.push([a, 0], [a + i, d], [b - i, d], [b, 0]); }
  const cutAt = x => { let m = 0; for (const [a, b, d, fa, fb] of t.slots) if (x >= a - 1e-6 && x <= b + 1e-6) m = Math.max(m, d * (fa ? Math.min(1, (x - a) / fa) : 1) * (fb ? Math.min(1, (b - x) / fb) : 1)); return m; };
  if (cuts) for (const [a, b, , fa, fb] of t.slots) for (const x of [a, a + fa, b - fb, b]) if (!rows.some(r => Math.abs(r[0] - x) < .8)) rows.push([x, 0]); if (near) for (const [a, b] of [...g3, [D - 30, D]]) { const p = Math.max(30, ...g3.filter(g => g[1] < a - 1).map(g => g[1])); if (a - p > 18) rows.push([(a + p) / 2, 0]); }
  rows.sort((a, b) => a[0] - b[0]); rows = rows.map(([x, d]) => ({ x, d, cut: cutAt(x) ? Math.max(d, cutAt(x)) : d, lean: lean(k, x) })); const nr = rows.length;
  const grid = (nr, nc, flip, skip = 1, list = Array.from({ length: nr }, (_, i) => i)) => { const I = new (nr * nc > 65535 ? Uint32Array : Uint16Array)((list.length - 1) * (nc - 1) / skip * 6); let j = 0; for (let r = 0; r < list.length - 1; r++) for (let c = 0; c < nc - 1; c += skip) { const a = list[r] * nc + c, b = a + skip, q = list[r + 1] * nc + c, s = q + skip; if (flip) { I[j++] = a; I[j++] = b; I[j++] = q; I[j++] = b; I[j++] = s; I[j++] = q; } else { I[j++] = a; I[j++] = q; I[j++] = b; I[j++] = b; I[j++] = q; I[j++] = s; } } return new T.BufferAttribute(I, 1); };
  const uv = new Float32Array(nr * nc * 2), sin = new Float32Array(nr * nc), cos = new Float32Array(nr * nc); rows.forEach((r, i) => { for (let c = 0; c < nc; c++) { const q = i * nc + c, p = col[c].p + r.lean, a = turn(p + t.P) * 2 * Math.PI; sin[q] = Math.sin(a); cos[q] = Math.cos(a); uv[q * 2] = p / t.N; uv[q * 2 + 1] = r.x / D; } });
  // The wall: columns a little coarser, its rows closer where the rubber has edges. The first rows lie hidden inside the rim, the last reaches under the tread.
  const L = W.L, wr = new Set([0, 1.5, 3, L - 4, L - 1.5, L]), step = near ? 3.6 : 9; for (let x = 5; x < L - 4; x += step) wr.add(x); if (near) for (const [a, b, , s] of W.bulge) for (const x of [a, a + s / 2, a + s, b - s, b - s / 2, b]) if (x > 0 && x < L) wr.add(x); for (const [a, b] of W.stretchy) wr.add(a), wr.add(b);
  const wall = [...wr].sort((a, b) => a - b).filter((x, i, l) => !i || x - l[i - 1] > .3).map(x => ({ x, up: W.bulge.reduce((m, [a, b, h, s]) => Math.max(m, h * smooth(a, a + s, x) * smooth(b, b - s, x)), 0) })); wall.unshift({ x: -2 }, { x: -1 }); wall.push({ x: L + 1 });
  const wc = near ? 192 : 72, wu = new Float32Array(wall.length * (wc + 1) * 2), ws = new Float32Array(wc + 1), wo = new Float32Array(wc + 1); for (let c = 0; c <= wc; c++) { const a = c / wc * 2 * Math.PI; ws[c] = Math.sin(a); wo[c] = Math.cos(a); } wall.forEach((r, i) => { for (let c = 0; c <= wc; c++) { const q = i * (wc + 1) + c; wu[q * 2] = c / wc * 2; wu[q * 2 + 1] = r.x / L; } });
  // The inner wall, which hardly anyone sees, uses the same points and leaves out most of them.
  const p = { k, rows, nr, nc, deep: col.map(c => c.deep), sin, cos, wall, wc: wc + 1, ws, wo, tread: { uv: new T.BufferAttribute(uv, 2), index: grid(nr, nc, true) }, side: { uv: new T.BufferAttribute(wu, 2), index: grid(wall.length, wc + 1, true) }, back: { uv: new T.BufferAttribute(wu, 2), index: grid(wall.length, wc + 1, false, near ? 2 : 1, wall.map((_, i) => i).filter(i => !near || i < 3 || i > wall.length - 4 || i % 2)) } }; plans.set(key, p); return p;
}
// On a taller or lower wall than the picture was drawn for: letters and rings grow a little, plain strips take up the rest.
function stretchWall(k, L) { const W = k.wall, total = L * 1000, blank = W.stretchy.reduce((m, [a, b]) => m + b - a, 0), g = total < W.L ? total / W.L : Math.min(1.3, 1 + (total / W.L - 1) * .75), more = (total - W.L * g) / blank; return x => { let y = x * g; for (const [a, b] of W.stretchy) y += Math.min(b - a, Math.max(0, x - a)) * more; return y / 1000; }; }

const _o = {}, _a = [0, 0, 0, 0];
const blankGeometry = p => { const g = new T.BufferGeometry(); g.setIndex(p.index); g.setAttribute('uv', p.uv); const n = p.uv.count; g.setAttribute('position', new T.BufferAttribute(new Float32Array(n * 3), 3)); g.setAttribute('normal', new T.BufferAttribute(new Float32Array(n * 3), 3)); return g; };
// Three shapes for one tyre: `side` (outer wall), `tread` and `back` (inner wall). `into`: what an earlier call gave, to be changed in place instead of made anew (same kind and fineness), which is what a slider should do.
// far: true gives a light version for cars in the distance. Give back what is no longer needed with disposeTire().
export function tireGeometry(kind, dims, { into, far = false } = {}) {
  const p = plan(KINDS[kind] ? kind : 'street', !far), { k, rows, nr, nc, wall } = p, t = k.tread, o = tireOutline(k, dims, _o), same = into && into.plan === p, out = same ? into : { side: blankGeometry(p.side), tread: blankGeometry(p.tread), back: blankGeometry(p.back) };
  if (!same) { Object.defineProperty(out, 'plan', { value: p }); out.fit = { size: new T.InstancedBufferAttribute(new Float32Array(4), 4), load: new T.InstancedBufferAttribute(new Float32Array([0, -1, 0, 0]), 4) }; Object.defineProperty(out, 'fit', { enumerable: false }); for (const g of [out.side, out.tread, out.back]) { g.setAttribute('tireSize', out.fit.size); g.setAttribute('tireLoad', out.fit.load); } }
  // Tread: the curved shoulders keep their size, what lies between them widens with the tyre.
  const S = t.S, D = t.D, curved = Math.min((o.total - o.border) * .45, S / 1000 * Math.min(1.15, (o.total - o.border) / .145)), flat = 2 * (o.total - o.border - curved), T2 = o.total * 2, along = x => x < S ? x / S * curved : x > D - S ? curved + flat + (x - D + S) / S * curved : curved + (x - S) / (D - 2 * S) * flat;
  let P = out.tread.attributes.position.array, N = out.tread.attributes.normal.array, q = 0; const { sin, cos, deep } = p; _i = 1;
  for (let i = 0; i < nr; i++) { const r = rows[i], s = o.border + along(r.x), over = s > o.total; read(o, over ? T2 - s : s, _a); const f = over ? -1 : 1, nz = _a[2] * f, nr_ = _a[3], z1 = _a[0] * f - nz * r.d / 1000, r1 = _a[1] - nr_ * r.d / 1000, z2 = _a[0] * f - nz * r.cut / 1000, r2 = _a[1] - nr_ * r.cut / 1000; for (let c = 0, v = i * nc; c < nc; c++, v++, q += 3) { const dp = deep[c], ra = dp ? r2 : r1, x = sin[v], y = cos[v]; P[q] = x * ra; P[q + 1] = y * ra; P[q + 2] = dp ? z2 : z1; N[q] = x * nr_; N[q + 1] = y * nr_; N[q + 2] = nz; } }
  // Walls: the outer one, and the same turned round for the inner one.
  const place = stretchWall(k, o.border), m = wall.length, wc = p.wc, z = new Float64Array(m), rr = new Float64Array(m); _i = 1;
  for (let i = 0; i < m; i++) { const { x, up } = wall[i]; if (x === -2) { z[i] = dims.rimWidth / 2 - .007; rr[i] = dims.rimR + .001; continue; } if (x === -1) { z[i] = dims.rimWidth / 2 - .0012; rr[i] = dims.rimR + .0065; continue; } if (x > k.wall.L) { read(o, o.border + .0022, _a); z[i] = _a[0] - _a[2] * .0008; rr[i] = _a[1] - _a[3] * .0008; continue; } read(o, place(x), _a); z[i] = _a[0] + _a[2] * up / 1000; rr[i] = _a[1] + _a[3] * up / 1000; if (z[i] > dims.rimWidth / 2) rr[i] = Math.max(rr[i], dims.rimR + .0130); } // over the flange, never into it
  P = out.side.attributes.position.array; N = out.side.attributes.normal.array; const P2 = out.back.attributes.position.array, N2 = out.back.attributes.normal.array; q = 0;
  for (let i = 0; i < m; i++) { const a = Math.max(0, i - 1), b = Math.min(m - 1, i + 1); let nz = rr[b] - rr[a], nq = z[a] - z[b]; if (i >= m - 2) { read(o, o.border, _a); nz = _a[2]; nq = _a[3]; } const l = Math.hypot(nz, nq) || 1; nz /= l; nq /= l; for (let c = 0; c < wc; c++, q += 3) { const x = p.ws[c], y = p.wo[c]; P2[q] = P[q] = x * rr[i]; P2[q + 1] = P[q + 1] = y * rr[i]; P[q + 2] = z[i]; P2[q + 2] = -z[i]; N2[q] = N[q] = x * nq; N2[q + 1] = N[q + 1] = y * nq; N[q + 2] = nz; N2[q + 2] = -nz; } }
  const reach = Math.hypot(dims.R, Math.max(dims.width, dims.rimWidth) / 2 + .01); for (const g of [out.side, out.tread, out.back]) { g.attributes.position.needsUpdate = g.attributes.normal.needsUpdate = same; (g.boundingSphere ??= new T.Sphere()).set(ORIGIN, reach); }
  const text = sizeText(k.id, dims); if (out.text !== text) { writeSize(out, text); Object.defineProperty(out, 'text', { value: text, configurable: true, enumerable: false }); } const u = out.fit.size; u.setXYZW(0, dims.R, dims.rimR, out.row, 0); u.needsUpdate = true; return out;
}
const ORIGIN = new T.Vector3();
// How the car's weight flattens the tyre where it stands: squash = metres the hub sinks. The road's direction is taken from the world (straight down unless told otherwise), so the flat place stays below while the wheel turns, with nothing to do for each picture.
export function loadTire(tire, squash, down) { const a = tire.fit.load, d = down ?? DOWN; if (a.getW(0) === squash && a.getX(0) === d.x && a.getY(0) === d.y && a.getZ(0) === d.z) return; a.setXYZW(0, d.x, d.y, d.z, squash); a.needsUpdate = true; }
const DOWN = new T.Vector3(0, -1, 0);
export function disposeTire(tire) { for (const g of [tire.side, tire.tread, tire.back]) g.dispose(); if (tire.row !== undefined) { const e = shelf[tire.row]; if (e && --e.users === 0) e.free = ++clock; tire.row = undefined; } }

// ---- The size on the wall: every size in use has a strip of its own in one stack of pictures, put together from the letters in glyphs.webp.
const ROWS = 32, WIDE = 1024, HIGH = 64, shelf = Array.from({ length: ROWS }, () => ({ text: null, users: 0, free: 0 })); let clock = 0, strips = null, letters = null; // letters: { data, width, at: [[from, wide], ...] }
const stack = () => { if (!strips) { strips = new T.DataArrayTexture(new Uint8Array(ROWS * WIDE * HIGH), WIDE, HIGH, ROWS); Object.assign(strips, { format: T.RedFormat, minFilter: T.LinearMipmapLinearFilter, magFilter: T.LinearFilter, generateMipmaps: true, unpackAlignment: 1, anisotropy: 8 }); strips.needsUpdate = true; } return strips; };
export function layText(text, glyphs, to, start = 0) { // the letters in the middle of a strip, bottom row first; returns how wide the text is
  let w = 0; const list = [...text].map(c => glyphs.at[GLYPHS.text.indexOf(c)] ?? [0, c === ' ' ? 16 : 0]); for (const g of list) w += g[1]; let x = Math.max(0, (WIDE - w) >> 1); to.fill(0, start, start + WIDE * HIGH);
  for (const [from, wide] of list) { if (from || wide !== 16) for (let y = 0; y < HIGH; y++) for (let i = 0; i < wide && x + i < WIDE; i++) { const v = glyphs.data[(HIGH - 1 - y) * glyphs.width + from + i], j = start + y * WIDE + x + i; if (v > to[j]) to[j] = v; } x += wide; } return w;
}
const draw = row => { if (letters && shelf[row].text !== null) { layText(shelf[row].text, letters, stack().image.data, row * WIDE * HIGH); strips.addLayerUpdate(row); strips.needsUpdate = true; } };
function writeSize(tire, text) {
  const old = tire.row !== undefined ? shelf[tire.row] : null; if (old && old.users === 1 && !shelf.some(e => e.text === text)) { old.text = text; draw(tire.row); return; } if (old && --old.users === 0) old.free = ++clock;
  let row = shelf.findIndex(e => e.text === text); if (row < 0) { row = shelf.findIndex(e => e.text === null); if (row < 0) for (let i = 0; i < ROWS; i++) if (row < 0 || shelf[i].users < shelf[row].users || (shelf[i].users === shelf[row].users && shelf[i].free < shelf[row].free)) row = i; if (shelf[row].users) shelf[row].users = 0; shelf[row].text = text; draw(row); }
  shelf[row].users++; Object.defineProperty(tire, 'row', { value: row, configurable: true, writable: true, enumerable: false });
}

// ---- Rubber.
const url = { street_wall: new URL('./tires/street_wall.webp', import.meta.url), street_tread: new URL('./tires/street_tread.webp', import.meta.url), semi_wall: new URL('./tires/semi_wall.webp', import.meta.url), semi_tread: new URL('./tires/semi_tread.webp', import.meta.url), track_wall: new URL('./tires/track_wall.webp', import.meta.url), track_tread: new URL('./tires/track_tread.webp', import.meta.url), drift_wall: new URL('./tires/drift_wall.webp', import.meta.url), drift_tread: new URL('./tires/drift_tread.webp', import.meta.url), drag_wall: new URL('./tires/drag_wall.webp', import.meta.url), drag_tread: new URL('./tires/drag_tread.webp', import.meta.url), grain: new URL('./tires/grain.webp', import.meta.url), glyphs: new URL('./tires/glyphs.webp', import.meta.url) };
const plain = (r, g, b) => { const t = new T.DataTexture(new Uint8Array([r, g, b, 255]), 1, 1); t.needsUpdate = true; return t; }, slots = {}; // slots: one uniform for each picture, handed to every material that shows it; a plain colour until the picture is there
const PLAIN = { wall: [96, 0, 0], tread: [255, 60, 0], grain: [128, 128, 128] };
const fetchPicture = once('tire picture', async name => { const t = await new T.TextureLoader().loadAsync(url[name].href); if (name === 'glyphs') { const c = document.createElement('canvas'), w = c.width = t.image.width, h = c.height = t.image.height, x = c.getContext('2d', { willReadFrequently: true }); x.drawImage(t.image, 0, 0); const d = x.getImageData(0, 0, w, h).data, one = new Uint8Array(w * h); for (let i = 0; i < one.length; i++) one[i] = d[i * 4]; t.dispose(); letters = { data: one, width: w, at: GLYPHS.at }; shelf.forEach((e, i) => draw(i)); return; } t.wrapS = T.RepeatWrapping; t.wrapT = name === 'grain' ? T.RepeatWrapping : T.ClampToEdgeWrapping; t.anisotropy = 12; const old = slots[name].value; slots[name].value = t; old.dispose(); });
const picture = name => { if (!slots[name]) { slots[name] = { value: plain(...PLAIN[name.split('_').pop()]) }; if (typeof document !== 'undefined') until(() => fetchPicture(name)); } return slots[name]; };
// Waits until everything a kind shows has arrived. True if it did.
export async function tireReady(kind) { tireMaterials(kind); return (await Promise.all([`${kind}_wall`, `${kind}_tread`, 'grain', 'glyphs'].map(fetchPicture))).every(Boolean); }

const VERTEX = [['#include <common>', `#include <common>
attribute vec4 tireSize, tireLoad; varying vec2 vTire; varying vec3 vRound; varying float vRow;`], ['#include <beginnormal_vertex>', `#include <beginnormal_vertex>
vTire = uv; vRow = tireSize.z; vRound = normalMatrix * vec3(position.y, -position.x, 0.);`], ['#include <begin_vertex>', `#include <begin_vertex>
if (tireLoad.w > 0.) { // the road pushes the tread flat, and the wall gives way sideways
  vec3 down = normalize(tireLoad.xyz * mat3(modelMatrix)); float r = length(position.xy), c = dot(position.xy / r, down.xy);
  if (c > .3) { float high = smoothstep(.045, .10, tireSize.x - tireSize.y - .012), f = clamp((r - tireSize.y - .012) / (tireSize.x - tireSize.y - .012), 0., 1.02), in_ = 1. - min(f, 1.); // high: how tall the wall is. A tall one gives way mostly near the tread, over a longer stretch and more to the side; its rings then dip in one soft curve
    float over = tireSize.x - (tireSize.x - tireLoad.w - position.z * down.z) / c, soft = tireLoad.w * (.5 + high * in_ * 9.); over = max(0., .5 * (over + sqrt(over * over + soft * soft)) - soft * .125 - soft * .25 * smoothstep(0., .25, in_) * high) * smoothstep(.3, .6, c);
    transformed.xy -= position.xy / r * over * mix(f * (2. - f), smoothstep(.12, 1., f), high) * step(.0001, f); transformed.z += sign(position.z) * over * mix(.62, .95, high) * sin(3.14159 * min(f, 1.)); } }`]];
const FRAGMENT = `
varying vec2 vTire; varying vec3 vRound; varying float vRow; uniform sampler2D tPic, tGrain; uniform vec2 tMm; uniform vec3 tTint;
float tAo = 1., tSheen = 0.; vec3 tSlope = vec3(0.); // slope of the relief round the tyre and across it; how far the picture counts
// The slope of a picture of heights. Its steps are as long as a pixel of the screen is wide there, so that far away nothing flickers.
#define SLOPE(pic, uv, e, ch) vec2(texture2D(pic, uv + vec2(e.x, 0.)).ch - texture2D(pic, uv - vec2(e.x, 0.)).ch, texture2D(pic, uv + vec2(0., e.y)).ch - texture2D(pic, uv - vec2(0., e.y)).ch) / (2. * e)
`;
const GRAIN = `vec2 gAt = vTire * tMm / 90.; gAt.x = vTire.x * tGrainN; vec3 g = texture2D(tGrain, gAt).rgb; float gFar = max(length(dFdx(gAt)), length(dFdy(gAt))) * 512.; vec2 gE = vec2(1. / 512.); vec2 gSlope = SLOPE(tGrain, gAt, gE, g) * smoothstep(2.6, .7, gFar) / 90.;`;
const LOOKS = {
  side: `{ vec2 e = max(1. / vec2(textureSize(tPic, 0)), .6 * vec2(length(vec2(dFdx(vTire.x), dFdy(vTire.x))), length(vec2(dFdx(vTire.y), dFdy(vTire.y))))); vec3 pic = texture2D(tPic, vTire).rgb; float h = pic.r * 1.6 - .6, wide = texture2D(tPic, vTire, 4.).r * 1.6 - .6;
  vec2 s = SLOPE(tPic, vTire, e, r) * 1.6 / tMm; ${GRAIN}
  // The size, from its own strip.
  vec2 q = vec2((fract(vTire.x) - tSizeAt.x) * tMm.x, vTire.y * tMm.y - tSizeAt.y) / tSizeAt.zw + .5, qx = dFdx(vTire) * tMm / tSizeAt.zw, qy = dFdy(vTire) * tMm / tSizeAt.zw, qe = max(1. / vec2(${WIDE}., ${HIGH}.), .6 * vec2(length(vec2(qx.x, qy.x)), length(vec2(qx.y, qy.y))));
  #define STRIP(o) textureGrad(tSize, vec3(q + o, vRow), qx, qy).r
  float size = 0.; if (abs(q.x - .5) < .5 && abs(q.y - .5) < .5) { size = STRIP(vec2(0.)); s += .6 * vec2(STRIP(vec2(qe.x, 0.)) - STRIP(vec2(-qe.x, 0.)), STRIP(vec2(0., qe.y)) - STRIP(vec2(0., -qe.y))) / (2. * qe) / tSizeAt.zw; h = max(h, size * .6); }
  float low = clamp((wide - h) * 1.1, 0., 1.), high = clamp((h - wide) * 1.6, 0., 1.), rub = clamp(.5 + (g.r - .5) * 1.3 + (g.b - .5) * .5, 0., 1.);
  vec3 rubber = mix(vec3(.0185, .0187, .0190), vec3(.0225, .0226, .0227), rub); rubber = mix(rubber, vec3(.036, .0352, .034), low * .5); rubber *= 1. - .12 * high; rubber *= 1. - .58 * pic.b;
  float old = smoothstep(.18, .5, g.r + (g.b - .5) * .5), paint = pic.g * tPaint.a; paint *= smoothstep(.15, .75, pic.g) * mix(.90, 1., old); vec3 coat = tPaint.rgb * (.86 + .14 * g.g) * mix(vec3(.90, .885, .86), vec3(1.), smoothstep(.2, .6, g.r));
  diffuseColor.rgb = mix(rubber * tTint, coat, paint); tRough = mix(mix(.62, .50, high) + (g.g - .5) * .13 + (rub - .5) * .07 + low * .2, .60, paint * .7); tRough = mix(tRough, .97, pic.b); tAo = 1. - .62 * low; tAo *= mix(1., .62, pic.b) * mix(.45, 1., smoothstep(-.01, .055, vTire.y)); tSheen = .5 * (1. - paint); s *= 1. - .35 * pic.b; tSlope = vec3(s + gSlope * mix(.085, .04, paint), 1.); }`,
  tread: `{ vec2 e = max(1. / vec2(textureSize(tPic, 0)), .6 * vec2(length(vec2(dFdx(vTire.x), dFdy(vTire.x))), length(vec2(dFdx(vTire.y), dFdy(vTire.y))))); vec3 pic = texture2D(tPic, vTire).rgb; float h = pic.r, wide = texture2D(tPic, vTire, 3.).r; vec2 s = clamp(SLOPE(tPic, vTire, e, r) * tDeep.x / tMm, -1.5, 1.5); ${GRAIN}
  vec2 scuff = SLOPE(tGrain, gAt * vec2(1., 1.7), gE, b) * smoothstep(3.4, 1., gFar) / 90. * tScuff * pic.g; // fine lines where the road has rubbed
  float deep = clamp((tDeep.y - h) / tDeep.y, 0., 1.), slit = clamp((wide - h) * 2.2 * tDeep.y, 0., 1.), worn = pic.g, dirt = smoothstep(.45, .85, g.r + (g.b - .5) * .4);
  vec3 rubber = mix(vec3(.0180, .0181, .0183), vec3(.0225, .0225, .0225), g.r); rubber = mix(rubber, mix(vec3(.0255, .0254, .0252), vec3(.0385, .0380, .0370), g.r * .6 + g.b * tScuff * 4.), worn); rubber = mix(rubber, vec3(.043, .040, .036), smoothstep(.25, .8, deep) * (.35 + .5 * dirt)); rubber = mix(rubber, vec3(.022), pic.b * .5);
  diffuseColor.rgb = rubber * tTint; tRough = mix(.68, tWorn, worn) + (g.g - .5) * .12 + (g.b - .5) * tScuff * worn; tRough = mix(tRough, .92, clamp(deep * 1.5, 0., 1.)); tAo = (1. - .60 * smoothstep(.0, .85, deep)) * (1. - .55 * slit); tSheen = .35; tSlope = vec3(s + gSlope * .085 + scuff, 1.); }`,
  back: `{ ${GRAIN} diffuseColor.rgb = mix(vec3(.021), vec3(.028, .0275, .027), g.r) * tTint; tRough = .74 + (g.g - .5) * .2; tAo = .8; tSheen = .3; tSlope = vec3(gSlope * .12, 0.); }`,
};
// The two tyres in half a turn have pictures 974 mm long, drawn at a radius of 310 mm.
const HALF = Math.PI * 310, sets = new Map();
function rubber(k, part, look) {
  const t = k.tread, W = k.wall, z = W.size, px = z.h / GLYPHS.cap, m = new T.MeshStandardMaterial({ color: 0xffffff, roughness: .7, metalness: 0, envMapIntensity: 1 }), c = new T.Color(look.letters ?? 0), names = { side: `${k.id}_wall`, tread: `${k.id}_tread` };
  m.name = `tire ${k.id} ${part}`; m.defines = { ...m.defines, TIRE: 1, [`TIRE_${part.toUpperCase()}`]: 1 }; const u = { tGrain: picture('grain'), tMm: { value: part === 'tread' ? new T.Vector2(2 * Math.PI * 345 / t.P * t.N, t.D) : new T.Vector2(HALF, W.L) }, tGrainN: { value: Math.max(1, Math.round((part === 'tread' ? 2 * Math.PI * 345 / t.P * t.N : HALF) / 90)) }, tTint: { value: new T.Color(1, 1, 1) }, tWorn: { value: k.id === 'track' ? .60 : k.id === 'drag' ? .66 : .78 }, tDeep: { value: t.N > 2 ? new T.Vector2(2.5, .6) : new T.Vector2(8, 1) }, tScuff: { value: { track: .012, drag: .03, drift: .10 }[k.id] ?? .05 }, tPaint: { value: new T.Vector4(c.r, c.g, c.b, look.letters == null ? 0 : 1) }, tSizeAt: { value: new T.Vector4(z.u, z.v, WIDE * px * 1.12, HIGH * px) }, tSize: { value: part === 'side' ? stack() : null } };
  if (names[part]) u.tPic = picture(names[part]);
  m.onBeforeCompile = function (s) {
    Object.assign(s.uniforms, u); for (const [a, b] of VERTEX) s.vertexShader = s.vertexShader.replace(a, b);
    // Tread: the walls of the grooves are not in the table of normals, they show themselves by facing another way.
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>${FRAGMENT}float tRough = .7; uniform float tGrainN, tWorn, tScuff; uniform vec2 tDeep; uniform vec4 tPaint, tSizeAt;${part === 'side' ? ' uniform highp sampler2DArray tSize;' : ''}`).replace('#include <map_fragment>', LOOKS[part]).replace('#include <roughnessmap_fragment>', 'float roughnessFactor = clamp(tRough, .3, 1.);')
      .replace('#include <normal_fragment_maps>', `{ vec3 n = normal; ${part === 'tread' ? 'vec3 face = normalize(cross(dFdx(vViewPosition), dFdy(vViewPosition))); if (dot(face, n) < .84) { normal = face; tSlope *= .15; }' : ''}
        vec3 a = normalize(vRound - n * dot(vRound, n)), b = cross(n, a); normal = normalize(normal - tSlope.x * a - tSlope.y * b); }`)
      // Light dies in the cuts, and a little of it grazes along the skin of the rubber, which is never quite clean.
      .replace('#include <aomap_fragment>', `reflectedLight.indirectDiffuse *= tAo; reflectedLight.indirectSpecular *= tAo * tAo; reflectedLight.directDiffuse *= mix(1., tAo, .6); reflectedLight.directSpecular *= tAo; { float edge = pow(1. - clamp(dot(normalize(vViewPosition), normal), 0., 1.), 3.) * tSheen * tAo; reflectedLight.indirectDiffuse *= 1. + 1.6 * edge; reflectedLight.directDiffuse *= 1. + 1.2 * edge; }`);
    T.MeshStandardMaterial.prototype.onBeforeCompile.call(this, s); // the game's own lamps, rain and snow, where they are in use
  };
  m.customProgramCacheKey = () => 'tire-' + part; m.paintLetters = v => { c.set(v ?? 0); u.tPaint.value.set(c.r, c.g, c.b, v == null ? 0 : 1); }; return m; // its copies follow too: they share what it is drawn with
}
// Outer walls for one tyre alone, with letters that can change colour while a player picks one: .paintLetters(colour, or null for black).
export const ownWall = kind => rubber(KINDS[kind] ?? KINDS.street, 'side', {});
// The kinds with painted letters, and the colour they come in. The others have theirs moulded in black.
export const LETTERS = Object.fromEntries(Object.values(KINDS).filter(k => k.wall.paint != null).map(k => [k.id, k.wall.paint]));
// The materials of a kind, shared by every tyre of that kind: { side, tread, back }. letters: colour of the painted letters; null leaves them black; without it each kind has its own.
export function tireMaterials(kind, { letters } = {}) { const k = KINDS[kind] ?? KINDS.street, c = letters === undefined ? k.wall.paint : letters, key = k.id + c; if (!sets.has(key)) { if (typeof document !== 'undefined') until(() => fetchPicture('glyphs')); sets.set(key, { side: rubber(k, 'side', { letters: c }), tread: rubber(k, 'tread', {}), back: rubber(k, 'back', {}) }); } return sets.get(key); }
