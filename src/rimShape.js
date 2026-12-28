// The shapes of the rim kit as plain numbers, without three.js, so that the tests can run them: unpacks a style, bends its face to any depth and size, and turns barrels, bolts, discs and hats on a lathe.
// Rim space: z points out of the car, z = 0 is the middle of the rim, metres. Every style is drawn once, for a 20 inch rim; the sliders only bend that drawing, exactly (see `reshape`).
export const BORE = .070, EDGE = .2625, SEAT = .254; // inside BORE nothing grows with the rim; EDGE is what the size is measured at; SEAT is where a 20 inch tire sits
const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), soft = (a, b, x) => { const t = clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }, TAU = Math.PI * 2;

// Where a radius of the 20 inch drawing goes on a rim whose tire seat lies `d` further out. The hub keeps its bolts, the spokes stretch, and the flange keeps its real thickness.
export const grow = d => (EDGE + d - BORE) / (EDGE - BORE);
export function sized(r, d) { const k = grow(d), a = BORE + (r - BORE) * k; if (r <= BORE) return r; if (r <= .245) return a; return a + (r + d - a) * Math.min(1, (r - .245) / .005); }

// Files: [u32 length][JSON][blobs], after unzipping.
export async function unzip(packed) { return new Response(new Blob([packed]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer(); }
export function header(buf) { const n = new DataView(buf).getUint32(0, true); return { head: JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 4, n))), base: 4 + n }; }
export function unoct(raw, n, out = new Float32Array(n * 3)) {
  for (let i = 0, j = 0; i < n; i++, j += 3) { let x = raw[i * 2] / 32767, y = raw[i * 2 + 1] / 32767; const z = 1 - Math.abs(x) - Math.abs(y); if (z < 0) { const a = x; x = (1 - Math.abs(y)) * (a < 0 ? -1 : 1); y = (1 - Math.abs(a)) * (y < 0 ? -1 : 1); } const l = 1 / Math.hypot(x, y, z); out[j] = x * l; out[j + 1] = y * l; out[j + 2] = z * l; } return out;
}
export function points(buf, base, p) { const raw = new Uint16Array(buf, base + p.pos, p.verts * 4), out = new Float32Array(p.verts * 3); for (let i = 0; i < p.verts; i++) for (let k = 0; k < 3; k++) out[i * 3 + k] = p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k]; return { pos: out, raw, nor: unoct(new Int16Array(buf, base + p.nor, p.verts * 2), p.verts) }; }

// A style, ready to be bent: what never changes about each point of the face is worked out here, once.
// `cut`: how far the point lies under the front of the face, and how much of the surroundings it sees down there.
export function openStyle(buf) {
  const { head, base } = header(buf), f = head.parts.face, { pos, nor } = points(buf, base, f), n = f.verts, idx = new (f.wide ? Uint32Array : Uint16Array)(buf, base + f.idx, f.tris * 3), { depth, p, r0, r1 } = head;
  const r = new Float32Array(n), c = new Float32Array(n), s = new Float32Array(n), w = new Float32Array(n), dw = new Float32Array(n), cut = new Float32Array(n * 2);
  for (let i = 0; i < n; i++) {
    const x = pos[i * 3], y = pos[i * 3 + 1], q = r[i] = Math.hypot(x, y), t = clamp((q - r0) / (r1 - r0), 0, 1); c[i] = q > 1e-9 ? x / q : 1; s[i] = q > 1e-9 ? y / q : 0; w[i] = (1 - t) ** p; dw[i] = t > 0 && t < 1 ? -p * Math.max(1 - t, 1e-4) ** (p - 1) / (r1 - r0) : 0;
    const under = -depth * w[i] - pos[i * 3 + 2]; cut[i * 2] = under; cut[i * 2 + 1] = 1 - .62 * soft(.001, .034, under) - .25 * soft(.2, -.6, nor[i * 3 + 2]);
  }
  return { head, n, pos, nor, idx, r, c, s, w, dw, cut };
}
// Bends the face: the hub ends up `depth` below the outer end of the spokes, the seat of the tire `d` further out than on a 20 inch rim, and the front of the face at z = `face`.
// Points move by (r, z) -> (sized(r), z + (drawn depth - depth) * w(r)); normals follow by the inverse transpose of that.
export function reshape(st, { depth = st.head.depth, d = 0, face = 0 }, outP, outN) {
  const k = grow(d), D = st.head.depth - depth, { n, pos, nor, r, c, s, w, dw } = st;
  for (let i = 0, j = 0; i < n; i++, j += 3) {
    const q = r[i], out = q > BORE, R = out ? BORE + (q - BORE) * k : q, a = out ? k : 1, b = out ? R / q : 1, C = c[i], S = s[i]; outP[j] = C * R; outP[j + 1] = S * R; outP[j + 2] = pos[j + 2] + D * w[i] + face;
    const x = nor[j], y = nor[j + 1], z = nor[j + 2], nr = (x * C + y * S - D * dw[i] * z) / a, nt = (y * C - x * S) / b, l = 1 / Math.sqrt(nr * nr + nt * nt + z * z); outN[j] = (nr * C - nt * S) * l; outN[j + 1] = (nr * S + nt * C) * l; outN[j + 2] = z * l;
  }
}
// The lowest metal of the bent spokes at a radius of the drawing, from the face's plane.
export function backAt(head, r, depth = head.depth) { const { r: R, z: Z } = head.back ?? {}; if (!Z?.length) return -.03 - depth; const x = clamp((r - R[0]) / (R[1] - R[0]), 0, Z.length - 1), i = Math.min(Z.length - 2, Math.floor(x)), z = Z[i] + (Z[i + 1] - Z[i]) * (x - i), t = clamp((r - head.r0) / (head.r1 - head.r0), 0, 1); return z + (head.depth - depth) * (1 - t) ** head.p; }
// The middle of the widest gap between the spokes near the outer edge, as an angle, for the valve; the one nearest `want`.
export function gap(st, want = -1.9) {
  if (st.head.valve) return Math.PI / 2 - st.head.valve[1] * Math.PI / 180; // a closed face has a hole of its own for it
  const N = 360, full = new Uint8Array(N), { pos, idx, cut } = st, R0 = st.head.multi ? .190 : .218, R1 = st.head.multi ? .204 : .234, a = [0, 0, 0]; for (let i = 0; i < idx.length; i += 3) { let hit = false; for (let k = 0; k < 3; k++) { const v = idx[i + k], r = st.r[v]; hit ||= r > R0 && r < R1 && cut[v * 2] < .012; a[k] = Math.atan2(pos[v * 3 + 1], pos[v * 3]); } if (!hit) continue; for (let k = 0; k < 3; k++) { const b = a[k], e = a[(k + 1) % 3]; let t = e - b; t -= TAU * Math.round(t / TAU); const m = Math.ceil(Math.abs(t) / TAU * N) + 1; for (let q = 0; q <= m; q++) full[Math.floor(((b + t * q / m) / TAU + 2) % 1 * N)] = 1; } }
  const gaps = []; for (let i = 0; i < N; i++) if (!full[i] && full[(i + N - 1) % N]) { let m = 0; while (m < N && !full[(i + m) % N]) m++; gaps.push([(i + m / 2) / N * TAU, m]); } if (!gaps.length) return want;
  const wide = Math.max(...gaps.map(g => g[1])), off = a => { const t = a - want; return Math.abs(t - TAU * Math.round(t / TAU)); }; return gaps.filter(g => g[1] > wide * .8).sort((a, b) => off(a[0]) - off(b[0]))[0][0];
}

// An outline to be turned: points [r, z, radius of the rounding]. Metal lies to the right of the way it is drawn: a front face is drawn towards the middle, an outer wall outwards along +z.
// Gives r, z and the light for each point, always as many for as many corners, so that a slider never changes how the points hang together.
export function round(pts, seg = 4) {
  const out = [], n = pts.length, way = []; for (let i = 0; i < n - 1; i++) { const x = pts[i + 1][0] - pts[i][0], z = pts[i + 1][1] - pts[i][1], l = Math.hypot(x, z) || 1e-9; way.push([x / l, z / l, l]); }
  const nor = i => [way[i][1], -way[i][0]]; out.push([pts[0][0], pts[0][1], ...nor(0)]);
  for (let i = 1; i < n - 1; i++) {
    const [r, z, q = 0] = pts[i], a = way[i - 1], b = way[i], A = nor(i - 1), B = nor(i); if (!q) { out.push([r, z, ...A], [r, z, ...B]); continue; }
    const turn = Math.atan2(a[0] * b[1] - a[1] * b[0], a[0] * b[0] + a[1] * b[1]), h = Math.tan(Math.min(1.5, Math.abs(turn) / 2)), c = Math.min(q * h, a[2] * .49, b[2] * .49), R = h > 1e-4 ? c / h : 0, side = turn > 0 ? 1 : -1; // the middle of the rounding lies to the side it turns to
    const ox = r - a[0] * c - A[0] * side * R, oz = z - a[1] * c - A[1] * side * R;
    for (let k = 0; k <= seg; k++) { const t = turn * k / seg, C = Math.cos(t), S = Math.sin(t), x = A[0] * C - A[1] * S, y = A[0] * S + A[1] * C; out.push([ox + x * side * R, oz + y * side * R, x, y]); }
  }
  out.push([pts[n - 1][0], pts[n - 1][1], ...nor(n - 2)]); return out;
}

// Triangles under construction. The arrays stay, and grow only when they must, so that following a slider makes no rubbish.
export class Heap {
  constructor(size = 2048, faces = size * 2) { this.n = this.t = 0; this.room(size); this.idx = new Uint32Array(faces * 3); }
  room(n) { const more = (a, k) => { const b = new Float32Array(n * k); if (a) b.set(a); return b; }; this.pos = more(this.pos, 3); this.nor = more(this.nor, 3); this.cut = more(this.cut, 2); this.tint = more(this.tint, 3); this.stuff = more(this.stuff, 3); this.size = n; this.grew = true; }
  need(n, t) { if (this.n + n > this.size) this.room(Math.ceil((this.n + n) * 1.4)); if ((this.t + t) * 3 > this.idx.length) { const b = new Uint32Array(Math.ceil((this.t + t) * 4.2)); b.set(this.idx); this.idx = b; this.grew = true; } }
  clear() { this.n = this.t = 0; return this; }
  // Turns an outline round the axle. `shade(r, z)`: how much of the surroundings each spot sees. `lobes(angle, k)`: swells it, for nuts and knobs.
  turn(prof, seg, { shade = 1, x = 0, y = 0, z = 0, k = 1, look = STEEL } = {}) {
    const m = prof.length, at = this.n; this.need(m * seg, (m - 1) * seg * 2); const { pos, nor, cut, tint, stuff, idx } = this, [C, S] = trig(seg); let v = at;
    for (let i = 0; i < seg; i++) for (let j = 0; j < m; j++, v++) { const p = prof[j], a = v * 3; pos[a] = x + p[0] * C[i] * k; pos[a + 1] = y + p[0] * S[i] * k; pos[a + 2] = z + p[1]; nor[a] = p[2] * C[i]; nor[a + 1] = p[2] * S[i]; nor[a + 2] = p[3]; cut[v * 2] = 0; cut[v * 2 + 1] = p.length > 4 ? p[4] : shade; tint[a] = look[0]; tint[a + 1] = look[1]; tint[a + 2] = look[2]; stuff[a] = look[3]; stuff[a + 1] = look[4]; stuff[a + 2] = look[5]; }
    let t = this.t * 3; for (let i = 0; i < seg; i++) { const a = at + i * m, b = at + (i + 1) % seg * m; for (let j = 0; j < m - 1; j++) { idx[t++] = a + j; idx[t++] = b + j; idx[t++] = a + j + 1; idx[t++] = b + j; idx[t++] = b + j + 1; idx[t++] = a + j + 1; } }
    this.n = v; this.t = t / 3; return this;
  }
  // Sets down a finished piece (another heap): turned by `a` about its own axis, then moved.
  put(o, { x = 0, y = 0, z = 0, a = 0, k = 1, shade = 1, look = STEEL } = {}) {
    this.need(o.n, o.t); const { pos, nor, cut, tint, stuff, idx } = this, C = Math.cos(a), S = Math.sin(a), at = this.n; for (let i = 0, v = at; i < o.n; i++, v++) { const j = i * 3, q = v * 3, X = o.pos[j], Y = o.pos[j + 1], u = o.nor[j], w = o.nor[j + 1]; pos[q] = x + (X * C - Y * S) * k; pos[q + 1] = y + (X * S + Y * C) * k; pos[q + 2] = z + o.pos[j + 2]; nor[q] = u * C - w * S; nor[q + 1] = u * S + w * C; nor[q + 2] = o.nor[j + 2]; cut[v * 2] = 0; cut[v * 2 + 1] = shade * o.cut[i * 2 + 1]; tint[q] = look[0]; tint[q + 1] = look[1]; tint[q + 2] = look[2]; stuff[q] = look[3]; stuff[q + 1] = look[4]; stuff[q + 2] = look[5]; }
    for (let i = 0, t = this.t * 3; i < o.t * 3; i++, t++) idx[t] = o.idx[i] + at; this.n += o.n; this.t += o.t; return this;
  }
  // A block with flat sides: eight corners [x, y] below and above, as an outline drawn left round, from z0 to z1.
  prism(xy, z0, z1, { shade = 1, look = STEEL, top = true } = {}) {
    const m = xy.length; this.need(m * 4 + m, m * 2 + m); const add = (x, y, z, a, b, c) => { const v = this.n++, j = v * 3; this.pos[j] = x; this.pos[j + 1] = y; this.pos[j + 2] = z; this.nor[j] = a; this.nor[j + 1] = b; this.nor[j + 2] = c; this.cut[v * 2] = 0; this.cut[v * 2 + 1] = shade; this.tint.set(look.slice(0, 3), j); this.stuff.set(look.slice(3, 6), j); return v; }, face = (a, b, c) => { this.idx.set([a, b, c], this.t++ * 3); };
    for (let i = 0; i < m; i++) { const p = xy[i], q = xy[(i + 1) % m], dx = q[0] - p[0], dy = q[1] - p[1], l = Math.hypot(dx, dy) || 1, a = add(p[0], p[1], z0, dy / l, -dx / l, 0), b = add(q[0], q[1], z0, dy / l, -dx / l, 0), c = add(q[0], q[1], z1, dy / l, -dx / l, 0), d = add(p[0], p[1], z1, dy / l, -dx / l, 0); face(a, b, c); face(a, c, d); }
    if (top) { const at = this.n; for (const p of xy) add(p[0], p[1], z1, 0, 0, 1); for (let i = 1; i < m - 1; i++) face(at, at + i, at + i + 1); } return this;
  }
}
const angles = new Map(); function trig(n) { let a = angles.get(n); if (!a) { a = [new Float64Array(n), new Float64Array(n)]; for (let i = 0; i < n; i++) { a[0][i] = Math.cos(i / n * TAU); a[1][i] = Math.sin(i / n * TAU); } angles.set(n, a); } return a; }

// What small parts are made of: colour (linear), how metallic, how rough, how much lacquer. A first number below 0 leaves it to the material: that is the colour the player picked.
export const STEEL = [.42, .43, .45, 1, .26, 0], DARK = [.018, .018, .02, .55, .5, 0], HAT = [.030, .031, .034, .85, .42, 0], RUBBER = [.012, .012, .012, 0, .8, 0], BLACK = [.004, .004, .004, 0, .95, 0], PICKED = [-1, 0, 0, 0, 0, 0];

// The outer part of the rim, from the tire's seat over the flange and down to the face; then the barrel behind it, with its well, to the inner flange. What the tire hides is left out.
// `zl`: the plane of the outer flange, `zo`: that of the face, `back`: the lowest the outer end of the spokes reaches, `seat`: where the tire leans on the flange, half the rim's width, `d`: see sized.
export function drum({ zl, zo, back, d = 0, seat = zl - .0066, multi = false, seg = 4 }) {
  seat = Math.min(seat, zl - .0045); const S = ([r, z, q]) => [sized(r, d), z, q], dish = zl - zo, zi = -zl, top = [[.2548, seat - .018, 0], [.2562, seat - .0062, .004], [.2620, seat - .0024, .002], [.2674, seat, .0016], [.2675, zl - .0016, .0016], [.2650, zl, .0014], [.2555, zl - .0004, .0024]];
  // A bolted rim: the lip rises from its own flange in front of the centre, steps out once on the way when it is deep enough for that, and ends in a rolled edge.
  const step = Math.min(.016, dish * .30), lip = multi ? [...top, [.2492, zl - .0060, .0060], [.2462, zl - .0105 - step * .25, .0040], [.2446, zl - .0120 - step, .0030], [.2408, zl - .0145 - step, .0030], [.2388, Math.max(zo + .0060, zl - .0160 - step - .15 * dish), .0060], [.2368, zo + .0032, .0036], [.2264, zo + .0026, .0012], [.2250, zo - .0010, .0008], [.2246, zo - .0185, 0]] : [...top, [.2492, zl - .0052, .0050], [.2466, zl - .0100, .0060], [.2452, zl - .0100 - Math.max(0, dish - .0100) * .5, .0060], [.2447, zo + .0004, .0002], [.2444, Math.min(zo - .004, back + .0050), 0]];
  const from = lip.at(-1)[1], room = from - (zi + .034), k = Math.min(1, Math.max(.35, room / .118)), r = lip.at(-1)[0], well = multi ? [[r, from, 0], [.2246, from - .008 * k, .004], [.2240, from - .062 * k, .010]] : [[r, from, 0], [.2436, from - .010 * k, .005], [.2246, from - .034 * k, .010], [.2240, from - .076 * k, .010]];
  const inner = [...well, [.2440, from - .108 * k, .012], [.2452, zi + .0230, .008], [.2490, zi + .0040, .004], [.2600, zi, .002], [.2672, zi + .0010, .002], [.2674, -seat, .0016], [.2620, .0024 - seat, .002], [.2562, .0062 - seat, .004], [.2548, .018 - seat, 0]];
  const deep = Math.max(.02, from - zi), lit = p => { p.push(p[1] > zo ? 1 - .45 * Math.min(1, (zl - p[1]) / .11) * (p[2] < -.2 ? 1 : .4) : Math.max(.16, .62 - .40 * (zo - p[1]) / deep)); return p; };
  return { lip: round(lip.map(S), seg).map(lit), barrel: round(inner.map(S), seg).map(lit) };
}
// The ring that clamps the tire's edge, on a rim for loose ground.
export const clampRing = (zl, d, seg = 4) => round([[.2672, zl - .0070, 0], [.2674, zl - .0002, .0014], [.2620, zl + .0052, .0020], [.2478, zl + .0052, .0016], [.2470, zl - .0060, 0]].map(([r, z, q]) => [sized(r, d), z, q]), seg);
export const discRing = (R, r, z0, z1, c = .0008) => [[R, z0 + c, 0], [R, z1 - c, 0], [R - c, z1, 0], [r + c, z1, 0], [r, z1 - c, 0], [r, z0 + c, 0], [r + c, z0, 0], [R - c, z0, 0], [R, z0 + c, 0]];

// Small parts, each made once.
const made = {}, once = (k, f) => made[k] ??= f(new Heap(256));
function lobed(h, prof, seg, f) { // turned, then swollen round by round; the light is worked out again
  h.turn(prof, seg); const m = prof.length; for (let i = 0; i < seg; i++) for (let j = 0; j < m; j++) { const v = (i * m + j) * 3, k = f(i / seg * TAU, prof[j]); h.pos[v] *= k; h.pos[v + 1] *= k; }
  const sum = new Float32Array(h.n * 3); for (let t = 0; t < h.t * 3; t += 3) { const [a, b, c] = [h.idx[t] * 3, h.idx[t + 1] * 3, h.idx[t + 2] * 3], P = h.pos, ux = P[b] - P[a], uy = P[b + 1] - P[a + 1], uz = P[b + 2] - P[a + 2], vx = P[c] - P[a], vy = P[c + 1] - P[a + 1], vz = P[c + 2] - P[a + 2], n = [uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx]; for (const q of [a, b, c]) for (let k = 0; k < 3; k++) sum[q + k] += n[k]; }
  for (let i = 0; i < h.n; i++) { const l = Math.hypot(sum[i * 3], sum[i * 3 + 1], sum[i * 3 + 2]); if (l > 1e-16) for (let k = 0; k < 3; k++) h.nor[i * 3 + k] = sum[i * 3 + k] / l; } return h;
}
const hexagon = (r, off = 0) => Array.from({ length: 6 }, (_, i) => [r * Math.cos(i / 6 * TAU + off), r * Math.sin(i / 6 * TAU + off)]);
// A small twelve-sided bolt on its washer, with a socket in its head: 1 is its own radius, 5 mm.
export const bolt = () => once('bolt', h => h.turn(round([[.0067, 0, 0], [.0067, .0010, .0004], [.0051, .0012, .0002], [.0050, .0042, .0007], [.0028, .0046, .0003], [.0025, .0022, .0001], [0, .0022, 0]], 1), 12));
// A wheel bolt: cone seat, six flats, rounded end with a socket.
export const lug = () => once('lug', h => { h.turn(round([[.0118, -.002, 0], [.0116, .0004, .0006], [.0092, .0030, .0004], [.0092, .0040, 0]], 2), 24).prism(hexagon(.0096), .003, .0136, { top: false }); return h.turn(round([[.0099, .0130, 0], [.0090, .0146, .0012], [.0060, .0154, .0004], [.0055, .0100, .0004], [0, .0100, 0]], 2), 24, { look: STEEL }); });
// The cap in the middle. `flip`: its mark the other way round, for the right side of a car, where everything is mirrored.
export const cap = flip => once(flip ? 'cap flipped' : 'cap', h => { h.turn(round([[.0301, -.006, 0], [.0296, .0026, .0012], [.0268, .0034, .0006], [.0254, .0020, .0005], [.0238, .0020, .0004], [0, .0031, 0]], 3), 64); for (const q of [-1, 0, 1]) { const w = .0021, l = .0076 - Math.abs(q) * .0022, x = q * .0066; const k = flip ? -.42 : .42; h.prism([[x - w - l * k, -l], [x + w - l * k, -l], [x + w + l * k, l], [x - w + l * k, l]], .002, .0040); } return h; });
// The single nut of a racing car: a collar, eight round lugs for the gun to grip, and a locking pin inside.
export const lock = () => once('lock', h => { const e = Math.tanh(2.4), lug = a => .5 + .5 * Math.tanh(2.4 * Math.cos(a * 8)) / e; return lobed(h, round([[.0405, -.010, 0], [.0405, .0052, .0022], [.0385, .0072, .0016], [.0352, .0078, .0016], [.0344, .0226, .0032], [.0298, .0246, .0022], [.0276, .0228, .0014], [.0268, .0150, .0016], [.0186, .0146, .0014], [.0176, .0190, .0018], [0, .0198, 0]], 4), 192, (a, p) => 1 - .105 * (1 - lug(a)) * soft(.0070, .0098, p[1]) * soft(.0268, .0300, p[0])); });
export const valve = () => once('valve', h => { h.turn(round([[.0058, -.002, 0], [.0056, .0030, .0010], [.0040, .0046, .0010], [.0036, .0180, .0004]], 2), 14, { look: DARK }); return lobedCap(h); });
function lobedCap(h) { return h.turn(round([[.0040, .0170, 0], [.0044, .0180, .0004], [.0042, .0270, .0010], [0, .0280, 0]], 2), 14, { look: STEEL }); }

// The spinning half of the brake but for the two friction rings: hat, floating pins, the vanes between the rings. `top`: where the hat ends, under the hub.
export function hat(h, { z, k = 1, t = .034, top, R = .196, r = .112, shade = .5, seg = 72, far = false }) {
  const up = Math.max(.012, top - z), rise = Math.min(.030, up); h.turn(round([[(r - .0012) * k, z - .006, 0], [(r - .0012) * k, z + .0085, .0010], [(r - .0125) * k, z + .0100, .0020], [(r - .0165) * k, z + rise * .75, .0050], [Math.min((r - .026) * k, .090), z + up, .0050], [.030, z + up, 0]], far ? 1 : 3), seg, { shade: shade * .9, look: HAT });
  h.turn([[R * .955 * k, z - t / 2 + .009, 1, 0], [R * .955 * k, z + t / 2 - .009, 1, 0]], seg, { shade: .15, look: BLACK }); if (far) return h;
  const n = 12; for (let i = 0; i < n; i++) { const a = (i + .5) / n * TAU; h.put(bolt(), { x: Math.cos(a) * r * k, y: Math.sin(a) * r * k, z: z + t / 2 - .0012, k: 1.25, shade, look: STEEL }); }
  for (let i = 0; i < 48; i++) { const a = i / 48 * TAU, C = Math.cos(a), S = Math.sin(a), o = (R - .0012) * k, q = R * .95 * k, w = .0021; h.prism([[q * C + w * S, q * S - w * C], [o * C + w * S, o * S - w * C], [o * C - w * S, o * S + w * C], [q * C - w * S, q * S + w * C]], z - t / 2 + .009, z + t / 2 - .009, { shade: .4, look: DARK, top: false }); }
  return h;
}
// A plain tire for a car far away.
export const plainTire = ({ R, rimR, width, zl }) => { const h = width / 2, b = Math.max(zl - .006, .04), o = Math.max(h + .004, b + .002), m = (R + rimR) / 2; return round([[rimR - .002, -b, 0], [rimR + .010, -b - .003, .003], [m, -o, .03], [R - .008, -h + .008, .012], [R, -h + .03, .02], [R, h - .03, .02], [R - .008, h - .008, .012], [m, o, .03], [rimR + .010, b + .003, .003], [rimR - .002, b, 0]], 1); };
