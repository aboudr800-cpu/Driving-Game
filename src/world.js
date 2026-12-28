// The highway as pure maths: the physics, the tests and the graphics all read from here.
import { CatmullRomCurve3, Vector3 } from 'three';

export const HALF_ROAD = 15.4;  // each side has three lanes and shoulders
export const RAIL = 15.6;       // outer barrier, measured from the centre line
export const MEDIAN = .36;      // half the width of the barrier in the middle
export const LANES = [3.2, 6.8, 10.4]; // lane centres; the slow lane is the outer one
export const STEP_M = 4, CHUNK = 48;   // metres between road points, and points in one piece of scenery
export const EDGE = 72;         // the ground is fully natural this far from the centre line
export const GAP = 9;           // half the length of an opening in the middle barrier, in road points
const REACH = 100, CELL = 50;

export const smooth = (a, b, x) => { const t = Math.min(1, Math.max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t); };
const mix = (a, b, t) => a + (b - a) * t;

// Smooth random hills, 0 to 1. The same everywhere, for everyone.
const grad = (i, j, u, v) => { let h = Math.imul(i, 374761393) ^ Math.imul(j, 668265263); h = Math.imul(h ^ h >>> 13, 1274126177); h = (h ^ h >>> 16) & 7; const d = h & 1 ? .7071 : 1; return h < 4 ? (h & 1 ? (h & 2 ? -u : u) * d + (h & 2 ? v : -v) * d : h & 2 ? -u : u) : h & 1 ? (h & 2 ? u + v : -u - v) * d : h & 2 ? v : -v; };
export function noise(x, z) {
  const X = x * .8 + z * .6, Z = z * .8 - x * .6, i = Math.floor(X), j = Math.floor(Z), u = X - i, v = Z - j, a = u * u * u * (u * (u * 6 - 15) + 10), b = v * v * v * (v * (v * 6 - 15) + 10);
  return .5 + .72 * mix(mix(grad(i, j, u, v), grad(i + 1, j, u - 1, v), a), mix(grad(i, j + 1, u, v - 1), grad(i + 1, j + 1, u - 1, v - 1), a), b);
}
const ridge = (x, z) => { const n = Math.max(0, 1 - Math.abs(noise(x, z) * 2 - 1) * 1.15); return n * n; };

// How high the land is on average: sea in the south, city, foothills, then mountains in the north.
const trend = z => 8 + 350 * Math.max(0, Math.min(1.6, (4700 - z) / 10300)) ** 1.25;

const ROUTE = [ // clockwise, as x and z; the height comes from the land
  [0, 6000], [4500, 5900], [8400, 4900], [9700, 1800], [9000, -700], [9100, -3200], [6900, -5000], [4000, -4900],
  [1200, -5900], [-1900, -5000], [-5000, -5500], [-7900, -3700], [-8800, -900], [-9700, 2000], [-7600, 4800], [-4000, 5700],
];

export class World {
  constructor() {
    const curve = new CatmullRomCurve3(ROUTE.map(([x, z]) => new Vector3(x, trend(z) + 8, z)), true, 'centripetal');
    curve.arcLengthDivisions = 6000;
    this.length = curve.getLength();
    const n = this.n = Math.round(this.length / STEP_M / CHUNK) * CHUNK, at = i => ((i % n) + n) % n; this.at = at;
    this.pts = curve.getSpacedPoints(n).slice(0, n);
    this.dir = this.pts.map((p, i) => {
      const a = this.pts[at(i - 1)], b = this.pts[at(i + 1)], l = Math.hypot(b.x - a.x, b.z - a.z);
      return { x: (b.x - a.x) / l, z: (b.z - a.z) / l };
    });

    // Follow the land, smoothed out so no hill is steeper than a real highway allows.
    let y = this.pts.map(q => mix(trend(q.z) + 9, this.terrain(q.x, q.z), smooth(4300, 2600, q.z)));
    for (let pass = 0; pass < 3; pass++) { const w = 55, out = new Array(n); let sum = 0; for (let k = -w; k <= w; k++) sum += y[at(k)]; for (let i = 0; i < n; i++) { out[i] = sum / (2 * w + 1); sum += y[at(i + w + 1)] - y[at(i - w)]; } y = out; }
    for (let pass = 0; pass < 4; pass++) for (const step of [1, -1]) for (let k = 0; k < n * 1.2; k++) { const i = at(k * step), j = at(i - step); y[i] = Math.max(y[j] - .19, Math.min(y[j] + .19, y[i])); }
    this.pts.forEach((q, i) => { q.y = (y[at(i - 6)] + y[at(i - 3)] + y[i] + y[at(i + 3)] + y[at(i + 6)]) / 5; });
    // The rest area: a flat paved circle beside the right-hand lanes, where everyone starts.
    const s = this.start = 60, d = this.dir[s], p = this.pts[s], r = 80, off = RAIL + r - 9, home = p.y;
    this.pad = { x: p.x - d.z * off, z: p.z + d.x * off, y: home, r, lat: off };
    for (let i = -260; i <= 260; i++) { const q = this.pts[at(s + i)]; q.y = mix(home, q.y, smooth(45, 260, Math.abs(i))); }

    // Ease the land near the road towards it, so only real ridges need tunnels and only real gorges need bridges.
    const W = 260, C = 100, ny = new Float32Array(W * W), nd = new Float32Array(W * W).fill(1e9), O = -W * C / 2;
    for (let i = 0; i < n; i += 12) {
      const q = this.pts[i], cx = Math.round((q.x - O) / C), cz = Math.round((q.z - O) / C);
      for (let a = -9; a <= 9; a++) for (let b = -9; b <= 9; b++) { const k = (cz + b) * W + cx + a, d = Math.hypot(O + (cx + a) * C - q.x, O + (cz + b) * C - q.z); if (d < nd[k]) { nd[k] = d; ny[k] = q.y; } }
    }
    for (let k = 0; k < W * W; k++) nd[k] = smooth(820, 260, nd[k]) * smooth(4600, 3300, O + Math.floor(k / W) * C);
    this.ease = (x, z, h) => {
      const u = (x - O) / C, v = (z - O) / C, i = Math.floor(u), j = Math.floor(v); if (i < 0 || j < 0 || i > W - 2 || j > W - 2) return h;
      const k = j * W + i, a = u - i, b = v - j, w00 = nd[k] * (1 - a) * (1 - b), w10 = nd[k + 1] * a * (1 - b), w01 = nd[k + W] * (1 - a) * b, w11 = nd[k + W + 1] * a * b, w = w00 + w10 + w01 + w11;
      if (w < .001) return h;
      const y = (ny[k] * w00 + ny[k + 1] * w10 + ny[k + W] * w01 + ny[k + W + 1] * w11) / w, d = h - y, m = Math.abs(d), lim = d > 0 ? 62 : 46;
      return mix(h, y + Math.sign(d) * (m < lim ? m * .12 + m * m / lim * .1 : m - lim * .78), w);
    };

    // Curves lean inwards, like a real highway, except beside the rest area.
    const turn = this.dir.map((a, i) => { const b = this.dir[at(i + 1)]; return a.z * b.x - a.x * b.z; });
    this.bank = turn.map((_, i) => {
      let sum = 0; for (let k = -25; k <= 25; k++) sum += turn[at(i + k)];
      const near = Math.abs(i - s); return Math.max(-.05, Math.min(.05, sum / 51 * 7)) * smooth(30, 80, Math.min(near, n - near));
    });

    this.grid = new Map(); this._key = NaN; this._list = undefined; // the last square road() looked in, and the road points close to it
    this.pts.forEach((q, i) => {
      const w = Math.ceil((REACH + STEP_M) / CELL), cx = Math.floor(q.x / CELL), cz = Math.floor(q.z / CELL);
      for (let a = -w; a <= w; a++) for (let b = -w; b <= w; b++) { const k = (cx + a) * 4096 + cz + b, list = this.grid.get(k); if (list) list.push(i); else this.grid.set(k, [i]); }
    });

    // 0 is on the ground, 1 a tunnel, 2 a bridge: whatever the land asks for, without tiny pieces.
    const gap = this.pts.map(q => this.terrain(q.x, q.z) - q.y), kind = this.kind = new Uint8Array(n);
    const runs = (test, join, least, peak, value) => {
      let first = gap.findIndex(g => !test(g)), from = -1, end = -1; if (first < 0) first = 0;
      const close = () => { if (from < 0) return; let m = 0; for (let k = from; k <= end; k++) m = Math.max(m, Math.abs(gap[at(k)])); if (end - from >= least && m > peak) for (let k = from; k < end; k++) kind[at(k)] = value; from = -1; };
      for (let k = first; k < first + n; k++) if (test(gap[at(k)])) { if (from >= 0 && k - end > join) close(); if (from < 0) from = k; end = k; }
      close();
    };
    runs(g => g < -6, 12, 14, 8, 2); runs(g => g > 13, 30, 40, 26, 1);
    for (let i = -40; i <= 40; i++) kind[at(s + i)] = 0;
    this.tunnels = []; for (let i = 0; i < n; i++) if (kind[i] === 1 && kind[at(i - 1)] !== 1) { let e = i; while (kind[at(e)] === 1) e++; this.tunnels.push({ from: i, to: e }); }

    // Every three miles the middle barrier opens, so cars can cross over: out of the tunnels, on a straight, and clear of the big signs.
    const count = Math.round(n * STEP_M / 4828), flat = c => { for (let k = -GAP - 6; k <= GAP + 6; k++) if (kind[at(c + k)] === 1) return false; const g = at(c) % (13 * CHUNK) - 4 * CHUNK - 24; return Math.abs(g) > GAP + 6 && Math.min(at(c - s), at(s - c)) > 90; };
    const bend = c => { let m = 0; for (let k = -GAP; k <= GAP; k++) m += Math.abs(turn[at(c + k)]); return m; };
    this.gaps = Array.from({ length: count }, (_, k) => { const want = at(s + Math.round(n * (k + .5) / count)); let best = -1, cost = 1e9; for (let d = -260; d <= 260; d++) { const c = at(want + d); if (!flat(c)) continue; const v = Math.abs(d) / 260 + bend(c) * 6; if (v < cost) { cost = v; best = c; } } return best; }).filter(c => c >= 0);
    this.open = new Uint8Array(n); for (const c of this.gaps) for (let k = -GAP; k < GAP; k++) this.open[at(c + k)] = 1; // one mark for each stretch between two road points
  }

  // Closest road point: lat is metres to the right of the centre line (Infinity when far away).
  road(x, z, out = {}) {
    out.lat = Infinity;
    const key = Math.floor(x / CELL) * 4096 + Math.floor(z / CELL), list = key === this._key ? this._list : (this._key = key, this._list = this.grid.get(key)); // one look-up is nearly always in the same square as the one before
    if (!list) return out;
    let best = Infinity, bi = 0;
    for (let c = 0; c < list.length; c++) { const i = list[c], p = this.pts[i], d = (p.x - x) ** 2 + (p.z - z) ** 2; if (d < best) { best = d; bi = i; } }
    if (best > REACH * REACH) return out;
    const n = this.n, p0 = this.pts[bi], d0 = this.dir[bi];
    const i = (x - p0.x) * d0.x + (z - p0.z) * d0.z >= 0 ? bi : (bi + n - 1) % n, j = (i + 1) % n;
    const a = this.pts[i], b = this.pts[j], ex = b.x - a.x, ez = b.z - a.z;
    const t = Math.min(1, Math.max(0, ((x - a.x) * ex + (z - a.z) * ez) / (ex * ex + ez * ez)));
    let dx = this.dir[i].x * (1 - t) + this.dir[j].x * t, dz = this.dir[i].z * (1 - t) + this.dir[j].z * t;
    const l = Math.hypot(dx, dz); dx /= l; dz /= l;
    out.i = i; out.t = t; out.dx = dx; out.dz = dz;
    out.lat = (x - a.x - ex * t) * -dz + (z - a.z - ez * t) * dx;
    out.bank = this.bank[i] * (1 - t) + this.bank[j] * t;
    out.y = a.y * (1 - t) + b.y * t;
    return out;
  }

  // The natural ground, before the road was built.
  terrain(x, z) {
    const m = smooth(3900, 200, z), t = trend(z);
    let h = t - 1 + (noise(x / 260, z / 260) - .5) * mix(3, 26, m) + (noise(x / 70 + 9, z / 70) - .5) * mix(.8, 7, m);
    if (m > 0) {
      const wx = x + (noise(x / 900 + 5, z / 900) - .5) * 520, wz = z + (noise(x / 900, z / 900 - 8) - .5) * 520, big = ridge(wx / 1900 + 3.1, wz / 1900 + 7.7);
      h += m * (big * 330 + ridge(wx / 760 + 11, wz / 760 - 5) * (45 + 130 * big) + ridge(wx / 300, wz / 300 + 21) * (8 + 40 * big) - 150);
    }
    if (m > 0) h += m * smooth(-6500, -9000, z) * 420 * noise(x / 1300 - 20, z / 1300); // a high wall to the north
    if (this.ease) h = this.ease(x, z, h);
    h = mix(h, -8, smooth(6900, 7300, z + 200 * noise(x / 900, 3))); // the bay
    const p = this.pad; if (p) { const d = Math.hypot(x - p.x, z - p.z); if (d < 520) h = mix(p.y - .4, h, smooth(110, 520, d)); }
    return h;
  }

  // Ground beside the road, given the road point, how far to the side it is, and what the road is standing on.
  beside(x, z, lat, y, bank, kind) {
    const natural = this.terrain(x, z), a = Math.abs(lat);
    if (kind === 1) return Math.max(natural, y + 14 - Math.max(0, a - 26) * .9); // always enough hill to cover the tunnel
    if (kind === 2) return Math.min(natural, y - 4 + Math.max(0, a - 22) * .9);  // and never through a bridge
    if (a >= EDGE) return natural;
    return mix(y + Math.sign(lat) * HALF_ROAD * bank - .25, natural, smooth(RAIL + 2, EDGE, a));
  }

  inPad(x, z, r = this.pad.r) { return (x - this.pad.x) ** 2 + (z - this.pad.z) ** 2 < r * r; }

  // Ground height and grip at a point.
  sample(x, z, out = {}) {
    const q = this.road(x, z, out), a = Math.abs(q.lat), pad = this.inPad(x, z);
    out.paved = a < RAIL + .5 || pad;
    if (a < RAIL + .5) out.h = q.y + q.lat * q.bank;
    else if (pad) out.h = this.pad.y;
    else out.h = a === Infinity ? this.terrain(x, z) : this.beside(x, z, q.lat, q.y, q.bank, this.kind[q.i]);
    return out;
  }

  normal(x, z, out) {
    const e = .35, s = this._s ??= {};
    const hx = this.sample(x + e, z, s).h - this.sample(x - e, z, s).h;
    const hz = this.sample(x, z + e, s).h - this.sample(x, z - e, s).h;
    return out.set(-hx / (2 * e), 1, -hz / (2 * e)).normalize();
  }

  // Which side of the middle barrier a car is on; 0 where it is open.
  side(x, z) { const q = this.road(x, z, this._r ??= {}); return q.lat < Infinity && this.open[q.i] ? 0 : q.lat < 0 ? -1 : 1; }
  // The nearest end of the barrier, where it stops for an opening, or null when there is none close by.
  stub(x, z) {
    const q = this.road(x, z, this._r ??= {}); if (!(Math.abs(q.lat) < 8)) return null; const g = q.i + q.t;
    for (const c of this.gaps) { let d = g - c; d -= Math.round(d / this.n) * this.n; const e = Math.abs(d) - GAP; if (Math.abs(e) > 3) continue; const p = this.pts[this.at(c + Math.sign(d) * GAP)]; return { x: p.x, z: p.z, r: .5 }; } return null;
  }

  // Depth past a barrier and the direction that pushes back. `side` is the side the car's middle is on. For traffic the middle is `shut` everywhere.
  rail(x, z, out, side = 0, shut = false) {
    const q = this.road(x, z, out), p = this.pad; side ||= q.lat < 0 ? -1 : 1; out.depth = 0;
    const lat = q.lat * side; if (lat < RAIL && lat > MEDIAN) return out;
    if (lat <= MEDIAN && !shut && this.open[q.i]) { if (lat > -RAIL) return out; out.depth = -RAIL - lat; out.nx = -q.dz * side; out.nz = q.dx * side; return out; }
    if (lat <= MEDIAN) { out.depth = MEDIAN - lat; out.nx = -q.dz * side; out.nz = q.dx * side; return out; }
    const dx = x - p.x, dz = z - p.z, r = Math.hypot(dx, dz), past = r - p.r;
    if (past < 0) return out;
    if (past < lat - RAIL) { out.depth = past; out.nx = -dx / r; out.nz = -dz / r; return out; }
    if (lat < Infinity) { out.depth = lat - RAIL; out.nx = q.dz * side; out.nz = -q.dx * side; }
    return out;
  }

  // How deep inside a tunnel a point is: 0 outside, 1 from 30 m in.
  covered(x, z) {
    const q = this.road(x, z, this._r ??= {}); if (!(Math.abs(q.lat) < RAIL + 1) || this.kind[q.i] !== 1) return 0;
    const at = q.i + q.t; for (const t of this.tunnels) { const i = at < t.from ? at + this.n : at; if (i <= t.to) return Math.min(1, Math.min(i - t.from, t.to - i) * STEP_M / 30); } return 0;
  }

  // Lane 0 is the rest area; a negative lane is on the other side, facing the other way.
  step(i, k) { return this.at(i + k); } // the point k further along
  lanes() { return LANES; } // the middle of each lane
  spawn(i = this.start, lane = 0) {
    const p = this.pts[i], d = this.dir[i], yaw = Math.atan2(-d.x, -d.z) + (lane < 0 ? Math.PI : 0);
    return lane ? { x: p.x - d.z * lane, z: p.z + d.x * lane, yaw } : { x: this.pad.x, z: this.pad.z, yaw };
  }
}
