// The canyon map as pure maths: one long loop between the sea and a city, with mountain roads across the middle.
// The physics, the tests and the graphics all read from here. It answers the same questions as World in world.js.
// The land and the roads come from src/scenery/canyon.bin, made by tools/canyon_land.py, canyon_roads.py and canyon_export.py.
import { noise, smooth } from './world.js';

export const BARE = 0, STEEL = 1, STONE = 2, ROCK = 3, BORE_WALL = 4, PARAPET = 5; // what stands beside the road
export const SHOULDER = 1.5, WALL = 7.75; // metres of dirt beside the asphalt; half the width inside a tunnel
export const YARD = { along: 50, deep: 56 }; // a station's paved ground: metres each way along the road, and back from it
// What stands on a station's ground, seen from its middle: metres along the road, metres away from it, half sizes of each.
export const CANOPY = { v: -11 }, SHOP = { v: 21 }, ISLANDS = [[-5.4, -4.1], [5.4, -4.1], [-5.4, 4.1], [5.4, 4.1]], TOTEM = { u: 42, v: -24 };
const SOLID = [[0, SHOP.v, 11.2, 5.9], [TOTEM.u, TOTEM.v, .7, 1.8], ...ISLANDS.map(([v, u]) => [u, CANOPY.v + v, 3.1, .7]), ...[-5.4, 5.4].flatMap(v => [-8.2, 0, 8.2].map(u => [u, CANOPY.v + v, .3, .3]))];
export const APART = 100000;
const CELL = 32, REACH = 64, CUT = 2.7, FILL = 1.05; // APART keeps places on different roads far from each other when traffic measures distances
const mix = (a, b, t) => a + (b - a) * t, clamp = (x, a, b) => Math.max(a, Math.min(b, x));
const below = (a, b, k) => { const h = Math.max(k - Math.abs(a - b), 0) / k; return Math.min(a, b) - h * h * k * .25; }, above = (a, b, k) => -below(-a, -b, k); // the lower or higher of two, with the corner rounded off

// Opens the packed file: a header, the roads, then the heights as differences from their neighbours.
export function unpack(buffer) {
  const size = new DataView(buffer).getUint32(0, true), head = JSON.parse(new TextDecoder().decode(new Uint8Array(buffer, 4, size))); let at = 4 + size;
  const roads = head.roads.map(r => { const a = new Float32Array(buffer.slice(at, at + r.n * 12)); at += r.n * 12; return { ...r, a }; }), n = head.n, hi = new Uint8Array(buffer, at, n * n), lo = new Uint8Array(buffer, at + n * n, n * n), h = new Float32Array(n * n), up = new Int32Array(n);
  for (let j = 0, k = 0; j < n; j++) { let left = 0; for (let i = 0; i < n; i++, k++) { const z = hi[k] << 8 | lo[k]; left += z >>> 1 ^ -(z & 1); const v = left + up[i]; up[i] = v; h[k] = v * head.fine + head.low; } }
  const a = new Uint8Array(buffer.slice(at + 2 * n * n)); return { ...head, roads, h, flow: { n: Math.round(Math.sqrt(a.length)), a } };
}

export class Canyon {
  constructor(data, home = 0) {
    Object.assign(this, { name: 'canyon', h: data.h, m: data.n, size: data.size, cell: data.size / data.n, flow: data.flow, joins: data.joins, home });
    // Every road's points in one list. next and prev say where each point leads, so a loop closes and the other roads end.
    const n = this.n = data.roads.reduce((s, r) => s + r.n, 0); this.pts = new Array(n); this.dir = new Array(n); this.of = new Uint8Array(n); this.half = new Float32Array(n); this.bank = new Float32Array(n); this.kind = new Uint8Array(n); this.open = new Uint8Array(n).fill(1);
    let from = 0; this.roads = data.roads.map((r, k) => {
      let s = 0; for (let i = 0; i < r.n; i++) { this.pts[from + i] = { x: r.a[i * 3], y: r.a[i * 3 + 1], z: r.a[i * 3 + 2] }; this.of[from + i] = k; this.half[from + i] = r.half; }
      const last = r.loop ? r.n : r.n - 1; for (let i = 0; i < last; i++) { const a = this.pts[from + i], b = this.pts[from + (i + 1) % r.n]; s += Math.hypot(b.x - a.x, b.z - a.z); }
      const o = { from, n: r.n, loop: r.loop, half: r.half, length: s, gap: s / last, base: k * APART, k }; from += r.n; return o;
    });
    this.length = this.roads[0].length; this.total = this.roads.reduce((s, r) => s + r.length, 0);
    for (let i = 0; i < n; i++) { const a = this.pts[this.step(i, -1)], b = this.pts[this.step(i, 1)], l = Math.hypot(b.x - a.x, b.z - a.z); this.dir[i] = { x: (b.x - a.x) / l, z: (b.z - a.z) / l }; }

    // The stations: level ground beside the loop. The road levels out as it passes.
    this.pads = data.pads.map(p => {
      const q = this.pts[p.at], d = this.dir[p.at], y = q.y, off = this.half[p.at] + YARD.deep / 2;
      for (let k = -150; k <= 150; k++) { const o = this.pts[this.step(p.at, k)]; o.y = mix(y, o.y, smooth(22, 150, Math.abs(k))); }
      return { ...p, side: p.side, x: q.x - d.z * off * p.side, z: q.z + d.x * off * p.side, y, r: 26, lat: off * p.side, dx: d.x, dz: d.z, ox: q.x, oz: q.z };
    });

    // Curves lean inwards, except where roads meet and beside the stations. There, a side road takes on the slope of the road it joins.
    const turn = this.dir.map((a, i) => { const b = this.dir[this.step(i, 1)]; return a.z * b.x - a.x * b.z; }), flat = new Float32Array(n).fill(1);
    const calm = (i, a, b) => { for (let k = -b; k <= b; k++) { const j = this.step(i, k); flat[j] = Math.min(flat[j], smooth(a, b, Math.abs(k))); } };
    for (const p of this.pads) calm(p.at, 24, 50); for (const j of this.joins) calm(j.at + this.roads[j.on].from, 8, 26);
    for (const r of this.roads) for (let i = r.from; i < r.from + r.n; i++) { let s = 0; const w = r.loop ? 14 : 6; for (let k = -w; k <= w; k++) s += turn[this.step(i, k)]; this.bank[i] = clamp(s / (2 * w + 1) * (r.loop ? 7 : 2), -.065, .065) * flat[i]; }
    for (const j of this.joins) {
      const r = this.roads[j.road], end = j.end ? r.from + r.n - 1 : r.from, way = j.end ? -1 : 1, o = this.roads[j.on].from + j.at, a = this.pts[this.step(o, -2)], b = this.pts[this.step(o, 2)], d = this.dir[end], along = this.dir[o], rise = (b.y - a.y) / Math.hypot(b.x - a.x, b.z - a.z), lean = rise * (-d.z * along.x + d.x * along.z);
      Object.assign(j, { x: this.pts[end].x, z: this.pts[end].z, y: this.pts[end].y, point: o, tip: end, way }); for (let k = 0; k < 16; k++) { const i = end + k * way; this.bank[i] = mix(lean, this.bank[i], smooth(3, 15, k)); }
    }

    this.grid = new Map(); const w = Math.ceil(REACH / CELL);
    this.pts.forEach((q, i) => { const cx = Math.floor(q.x / CELL), cz = Math.floor(q.z / CELL); for (let a = -w; a <= w; a++) for (let b = -w; b <= w; b++) { const k = (cx + a) * 4096 + cz + b, l = this.grid.get(k); if (l) l.push(i); else this.grid.set(k, [i]); } });
    for (const [k, l] of this.grid) this.grid.set(k, Int32Array.from(l));

    // 0 is on the ground, 1 a tunnel, 2 a bridge: whatever the land asks for, without tiny pieces.
    const gap = this.pts.map(q => this.natural(q.x, q.z) - q.y), near = i => this.pads.some(p => this.of[i] === 0 && Math.abs(this.apart(i, p.at)) < 40) || this.joins.some(j => Math.hypot(j.x - this.pts[i].x, j.z - this.pts[i].z) < 45);
    const runs = (test, join, least, value) => { for (const r of this.roads) { const hit = Array.from({ length: r.n }, (_, i) => test(gap[r.from + i]) && !near(r.from + i)); let a = -1, end = -9; const close = () => { if (a >= 0 && end - a >= least) this.kind.fill(value, r.from + a, r.from + end + 1); a = -1; }; for (let i = 2; i < r.n - 2; i++) if (hit[i]) { if (a >= 0 && i - end > join) close(); if (a < 0) a = i; end = i; } close(); } };
    runs(g => g < -8.5, 8, 8, 2); runs(g => g > 15, 12, 24, 1);
    this.tunnels = []; this.bridges = []; for (let i = 0; i < n; i++) if (this.kind[i] && (this.kind[i - 1] !== this.kind[i] || this.of[i - 1] !== this.of[i])) { let e = i; while (this.kind[e + 1] === this.kind[i] && this.of[e + 1] === this.of[i]) e++; (this.kind[i] === 1 ? this.tunnels : this.bridges).push({ from: i, to: e }); }
    // Near a tunnel's mouth the cutting stops at the mouth: the hill over the tunnel is left standing.
    this.mouth = new Int16Array(n).fill(-1); this.mouths = []; for (const t of this.tunnels) for (const [i, s] of [[t.from, 1], [t.to, -1]]) { const d = this.dir[i], p = this.pts[i], k = this.mouths.push({ i, x: p.x, z: p.z, y: p.y, dx: d.x * s, dz: d.z * s, s, t }) - 1; for (let a = 0; a < 24; a++) this.mouth[this.step(i, -s * a)] = k; for (let a = 1; a < Math.min(24, (t.to - t.from) / 2); a++) this.mouth[this.step(i, s * a)] = k; }

    // What stands on each side of the road at every point, and how far from the middle.
    this.guard = [new Uint8Array(n), new Uint8Array(n)]; this.edge = [new Float32Array(n), new Float32Array(n)];
    for (const [k, s] of [[0, -1], [1, 1]]) {
      const g = this.guard[k]; for (let i = 0; i < n; i++) {
        const p = this.pts[i], d = this.dir[i], hw = this.half[i]; if (this.kind[i]) { g[i] = this.kind[i] === 1 ? BORE_WALL : PARAPET; continue; } const at = l => this.terrain(p.x - d.z * l * s, p.z + d.x * l * s) - p.y;
        const drop = Math.min(at(hw + 6), at(hw + 11) * .7, at(hw + 18) * .45), rise = at(hw + SHOULDER + 2.2); g[i] = drop < -2.6 ? 1 : rise > 1.7 ? ROCK : BARE;
      }
      for (const r of this.roads) { // no short pieces and no short gaps
        const id = i => r.loop ? r.from + (i % r.n + r.n) % r.n : clamp(r.from + i, r.from, r.from + r.n - 1); const tidy = (kind, join, least) => { let a = -1, e = -99; const end = () => { if (a >= 0 && e - a < least) for (let i = a; i <= e; i++) if (g[id(i)] === kind) g[id(i)] = BARE; a = -1; }; for (let i = 0; i < r.n; i++) if (g[id(i)] === kind) { if (a >= 0 && i - e > join) end(); else if (a >= 0) for (let j = e + 1; j < i; j++) if (g[id(j)] < 4) g[id(j)] = kind; if (a < 0) a = i; e = i; } end(); };
        tidy(1, 9, 9); tidy(ROCK, 3, 5);
        for (let i = r.from; i < r.from + r.n; i++) if (g[i] === 1) { const p = this.pts[i]; g[i] = !r.loop || this.raw(p.x - this.dir[i].z * 90 * s, p.z + this.dir[i].x * 90 * s) < 4 && noise(p.x / 1400 + 3, p.z / 1400) > .42 ? STONE : STEEL; }
      }
    }
    const clear = (i, k, w) => { for (let a = -w; a <= w; a++) { const j = this.step(i, a); if (this.guard[k][j] < 4) this.guard[k][j] = BARE; } };
    for (const j of this.joins) { clear(j.point, j.side > 0 ? 1 : 0, 6); for (const k of [0, 1]) clear(j.tip, k, 4); } for (const p of this.pads) clear(p.at, p.side > 0 ? 1 : 0, Math.ceil(YARD.along / 3) + 2);
    for (const k of [0, 1]) for (let i = 0; i < n; i++) { const g = this.guard[k][i], h = this.half[i]; this.edge[k][i] = [1e9, h + .95, h + .8, h + SHOULDER + .9, WALL, h + .55][g]; }
  }

  // The point `k` further along the same road. At the end of a road that does not close, it stays there.
  step(i, k) { const r = this.roads ? this.roads[this.of[i]] : this.roads; return r.loop ? r.from + ((i - r.from + k) % r.n + r.n) % r.n : clamp(i + k, r.from, r.from + r.n - 1); }
  at(i) { return clamp(i, 0, this.n - 1); }
  apart(i, j) { const n = this.roads[0].n, d = ((i - j) % n + n) % n; return d > n / 2 ? d - n : d; } // points between two places on the loop
  lane(i) { return this.half[i] > 5.5 ? 2.15 : 1.85; } // the middle of a lane, from the centre line
  lanes(i) { return [this.lane(i)]; }
  get pad() { return this.pads[this.home]; }
  get start() { return this.pad.at; }

  // Metres along the roads, for traffic: every road has its own stretch of numbers.
  along(i, t) { const r = this.roads[this.of[i]]; return r.base + (i - r.from + t) * r.gap; }
  way(s) { return this.roads[clamp(Math.floor((s + 5000) / APART), 0, this.roads.length - 1)]; }

  // The land before any road, straight from the file.
  raw(x, z) { const m = this.m, u = clamp((x + this.size / 2) / this.cell - .5, 0, m - 1.001), v = clamp((z + this.size / 2) / this.cell - .5, 0, m - 1.001), i = u | 0, j = v | 0, a = u - i, b = v - j, k = j * m + i, h = this.h; return (h[k] * (1 - a) + h[k + 1] * a) * (1 - b) + (h[k + m] * (1 - a) + h[k + m + 1] * a) * b; }
  // The same without corners between the stored points, and with the small shapes too fine to store: rocks and gullies on steep ground, bumps on flat.
  natural(x, z) {
    const m = this.m, h = this.h, u = clamp((x + this.size / 2) / this.cell - .5, 1, m - 3), v = clamp((z + this.size / 2) / this.cell - .5, 1, m - 3), i = u | 0, j = v | 0, a = u - i, b = v - j, a2 = a * a, a3 = a2 * a, b2 = b * b, b3 = b2 * b;
    const w0 = (1 - 3 * a + 3 * a2 - a3) / 6, w1 = (4 - 6 * a2 + 3 * a3) / 6, w2 = (1 + 3 * a + 3 * a2 - 3 * a3) / 6, w3 = a3 / 6, k = (j - 1) * m + i - 1;
    const r0 = h[k] * w0 + h[k + 1] * w1 + h[k + 2] * w2 + h[k + 3] * w3, r1 = h[k + m] * w0 + h[k + m + 1] * w1 + h[k + m + 2] * w2 + h[k + m + 3] * w3, r2 = h[k + 2 * m] * w0 + h[k + 2 * m + 1] * w1 + h[k + 2 * m + 2] * w2 + h[k + 2 * m + 3] * w3, r3 = h[k + 3 * m] * w0 + h[k + 3 * m + 1] * w1 + h[k + 3 * m + 2] * w2 + h[k + 3 * m + 3] * w3;
    const y = r0 * (1 - 3 * b + 3 * b2 - b3) / 6 + r1 * (4 - 6 * b2 + 3 * b3) / 6 + r2 * (1 + 3 * b + 3 * b2 - 3 * b3) / 6 + r3 * b3 / 6; if (y < 1) return y;
    const steep = smooth(.3, 1, (Math.abs(r2 - r1) + Math.abs((h[k + m + 2] - h[k + m + 1]))) / this.cell), dry = smooth(1, 5, y);
    return y + dry * ((noise(x / 11, z / 11) - .5) * mix(.35, 3.2, steep) + (steep > .02 ? (Math.abs(noise(x / 5.3 + 40, z / 5.3) - .5) * 2.4 - .5) * steep : 0));
  }

  // The land with the roads cut into it. Rock is cut back steeply above a road and earth is banked up below it.
  terrain(x, z) {
    const y = this.natural(x, z), list = this.grid.get(Math.floor(x / CELL) * 4096 + Math.floor(z / CELL)); if (!list) return this.level(x, z, y);
    let brow = 1e9, top = 1e9, low = -1e9, near = 1e9, base = 0, roof = -1e9;
    for (let c = 0; c < list.length; c++) {
      const i = list[c], p = this.pts[i], dx = x - p.x, dz = z - p.z, r2 = dx * dx + dz * dz; if (r2 > REACH * REACH) continue;
      const kind = this.kind[i], k = this.mouth[i]; if (k >= 0) { const m = this.mouths[k], inside = (x - m.x) * m.dx + (z - m.z) * m.dz > 0; if (inside !== (kind === 1) && Math.abs((x - m.x) * m.dz - (z - m.z) * m.dx) < 40) continue; }
      const r = Math.sqrt(r2), d = this.dir[i], lat = dz * d.x - dx * d.z, lie = p.y + clamp(lat, -7, 7) * this.bank[i]; if (kind === 1) { if (k >= 0) { const m = this.mouths[k], ex = x - m.x, ez = z - m.z; brow = m.y + 11.4 + Math.max(0, ex * m.dx + ez * m.dz) * 1.25 + Math.max(0, Math.abs(ex * m.dz - ez * m.dx) - 9) * 1.9; } roof = Math.max(roof, p.y + 11.5 - Math.max(0, r - 12) * 1.1); continue; }
      const off = Math.sqrt(Math.max(0, r2 - 2)) - this.half[i] - SHOULDER; if (r < near) { near = r; base = lie; }
      if (kind === 2) { top = Math.min(top, p.y - 3.2 + Math.max(0, off) * 1.2); continue; }
      const u = lie - (off > 0 ? 0 : .06) + foot(off - .7) * CUT, l = lie - .1 - Math.max(0, off) * FILL; if (u < top) top = u; if (l > low) low = l;
    }
    let h = y; if (top < 1e8 || low > -1e8 || roof > -1e8) {
      if (top < 1e8) { const rough = (noise(x / 3.1, z / 3.1) - .5) * 1.7 + (noise(x / 9 + 7, z / 9) - .5) * 2.6, up = top - base; h = below(y, top + rough * smooth(.6, 4, up), 1.4); }
      if (low > -1e8) h = above(h, low, 1.2); if (h > top && top < 1e8 && low < top) h = Math.min(h, Math.max(low, top + 2.4)); h = Math.max(h, roof); if (brow < 1e8 && h > brow) h = below(h, brow + (noise(x / 3.1, z / 3.1) - .5) * 2, 2);
      const fade = smooth(REACH - 2, REACH - 22, near < 1e8 ? near : 0); if (near < 1e8 && fade < 1) h = Math.max(mix(y, h, fade), roof);
    }
    return this.level(x, z, h);
  }
  // Level ground for the stations, eased into the land around it.
  level(x, z, h) { for (const p of this.pads) { const e = this.yard(p, x, z); if (e < 42) h = mix(p.y - .06, h, smooth(1, 42, e)); } return h; }
  // Metres outside a station's paved ground; negative inside.
  yard(p, x, z) { const dx = x - p.x, dz = z - p.z, a = Math.abs(dx * p.dx + dz * p.dz) - YARD.along, b = Math.abs(dz * p.dx - dx * p.dz) - YARD.deep / 2; return a > 0 && b > 0 ? Math.hypot(a, b) : Math.max(a, b); }

  // Closest road point: lat is metres to the right of the centre line (Infinity when far away).
  road(x, z, out = {}) {
    out.lat = Infinity; const list = this.grid.get(Math.floor(x / CELL) * 4096 + Math.floor(z / CELL)); if (!list) return out;
    let best = 1e9, bi = -1, other = 1e9, oi = -1; // the closest point, and the closest on any other road
    for (let c = 0; c < list.length; c++) { const i = list[c], p = this.pts[i], d = (p.x - x) ** 2 + (p.z - z) ** 2; if (bi >= 0 && this.of[i] !== this.of[bi]) { if (d < best) { other = best; oi = bi; best = d; bi = i; } else if (d < other) { other = d; oi = i; } } else if (d < best) { best = d; bi = i; } }
    if (best > REACH * REACH) return out; this.fit(x, z, bi, out);
    if (oi >= 0 && other < 400) { this.fit(x, z, oi, _o); const a = Math.abs(out.lat) + out.past - this.half[out.i], b = Math.abs(_o.lat) + _o.past - this.half[_o.i]; if (this.roads[this.of[_o.i]].loop ? b < Math.max(.2, a) : b < a && a > .2) Object.assign(out, _o); } return out; // where roads meet, the loop runs through
  }
  fit(x, z, bi, out) {
    const p0 = this.pts[bi], d0 = this.dir[bi], on = (x - p0.x) * d0.x + (z - p0.z) * d0.z, r = this.roads[this.of[bi]]; let i = on >= 0 ? bi : this.step(bi, -1); if (!r.loop && i === r.from + r.n - 1) i--; const j = this.step(i, 1);
    const a = this.pts[i], b = this.pts[j], ex = b.x - a.x, ez = b.z - a.z, f = ((x - a.x) * ex + (z - a.z) * ez) / (ex * ex + ez * ez), t = clamp(f, 0, 1); let dx = this.dir[i].x * (1 - t) + this.dir[j].x * t, dz = this.dir[i].z * (1 - t) + this.dir[j].z * t; const l = Math.hypot(dx, dz); dx /= l; dz /= l;
    out.i = i; out.t = t; out.dx = dx; out.dz = dz; out.lat = (x - a.x - ex * t) * -dz + (z - a.z - ez * t) * dx; out.bank = this.bank[i] * (1 - t) + this.bank[j] * t; out.y = a.y * (1 - t) + b.y * t; out.past = !r.loop && (f < 0 || f > 1) ? Math.abs(f < 0 ? f : f - 1) * Math.hypot(ex, ez) : 0; return out;
  }

  inPad(x, z) { return this.pads.some(p => this.yard(p, x, z) < 0); }

  // Ground height and grip at a point.
  sample(x, z, out = {}) {
    const q = this.road(x, z, out), a = Math.abs(q.lat), kind = a < Infinity ? this.kind[q.i] : 0, on = a < Infinity && !(q.past > 1) ? a - (kind === 1 ? WALL : this.half[q.i] + (kind ? .6 : 0)) : 99, yard = this.yard(this.pads[0], x, z) < 0 || this.yard(this.pads[1], x, z) < 0;
    out.paved = on < 0 || yard; if (on < 0) out.h = q.y + q.lat * q.bank; else if (yard) out.h = this.pads[this.yard(this.pads[0], x, z) < 0 ? 0 : 1].y;
    else { out.h = kind === 1 && on < 3 ? q.y + q.lat * q.bank : this.terrain(x, z); if (on < 1.2 && !kind) out.h = mix(q.y + q.lat * q.bank, out.h, smooth(0, 1.2, on)); }
    return out;
  }
  normal(x, z, out) { const e = .35, s = this._s ??= {}, hx = this.sample(x + e, z, s).h - this.sample(x - e, z, s).h, hz = this.sample(x, z + e, s).h - this.sample(x, z - e, s).h; return out.set(-hx / (2 * e), 1, -hz / (2 * e)).normalize(); }

  side(x, z) { this.mx = x; this.mz = z; this.my = null; return this.road(x, z, this._r ??= {}).lat < 0 ? -1 : 1; }
  stub() { return null; }
  // Whether a car this far from the middle can not reach anything solid.
  free(q, out, reach) { return !lonely(q, this.pads, this.pts[q.i].x, this.pts[q.i].z) && out < this.half[q.i] - reach + .5; }
  // Depth past whatever stands beside the road, and the direction that pushes back. Off the road, ground too steep to climb pushes back as well.
  rail(x, z, out, side = 0) {
    const q = this.road(x, z, out); out.depth = 0; const pad = lonely(q, this.pads, x, z); if (pad) for (const [u, v, a, b] of SOLID) { // pumps, posts and the shop
      const s = pad.side, dx = x - pad.x, dz = z - pad.z, pu = dx * pad.dx + dz * pad.dz - u, pv = (dz * pad.dx - dx * pad.dz) * s - v, ou = a - Math.abs(pu), ov = b - Math.abs(pv); if (ou <= 0 || ov <= 0) continue;
      const along = ou < ov, e = Math.sign(along ? pu : pv) || 1; out.depth = Math.min(ou, ov); out.nx = e * (along ? pad.dx : -pad.dz * s); out.nz = e * (along ? pad.dz : pad.dx * s); return out; } const lat = Math.abs(q.lat), s = q.lat < 0 ? -1 : 1; if (lat < Infinity) { const e = this.edge[s > 0 ? 1 : 0][q.i]; if (lat > e && lat < e + 2.2) { out.depth = lat - e; out.nx = q.dz * s; out.nz = -q.dx * s; return out; } if (lat < this.half[q.i] + 1.2) return out; }
    if (this.mx === undefined) return out; const dx = x - this.mx, dz = z - this.mz, l = Math.hypot(dx, dz); if (l < .5 || l > 9) return out; this.my ??= this.sample(this.mx, this.mz, _m).h;
    const over = this.sample(x, z, _h).h - this.my - l * 1.15; if (over > 0) { const e = .8, gx = this.sample(x + e, z, _h).h - this.sample(x - e, z, _h).h, gz = this.sample(x, z + e, _h).h - this.sample(x, z - e, _h).h, g = Math.hypot(gx, gz); if (g > .8) { out.depth = Math.min(.5, over * .6); out.nx = -gx / g; out.nz = -gz / g; } }
    return out;
  }

  // How deep inside a tunnel a point is: 0 outside, 1 from 30 m in.
  covered(x, z) { const q = this.road(x, z, this._r ??= {}); if (!(Math.abs(q.lat) < WALL + 1) || this.kind[q.i] !== 1) return 0; const t = this.tunnel(q.i); return t ? clamp(Math.min(q.i + q.t - t.from, t.to - q.i - q.t) * 3 / 30, 0, 1) : 0; }
  tunnel(i) { return this.tunnels.find(t => i >= t.from && i <= t.to); }

  // No lane: a place at the station in use. A negative lane is on the left, facing the other way.
  spawn(i = this.start, lane = 0) {
    const p = this.pts[i], d = this.dir[i], yaw = Math.atan2(-d.x, -d.z) + (lane < 0 ? Math.PI : 0), at = lane, h = this.pad;
    return lane ? { x: p.x - d.z * at, z: p.z + d.x * at, yaw } : { x: h.x - h.dz * h.side * 3, z: h.z + h.dx * h.side * 3, yaw: Math.atan2(-h.dx, -h.dz) + (h.side < 0 ? Math.PI : 0) };
  }
  // Where the city stands: the valley floor beyond the northern half of the loop. 0 is open country, 1 the middle of town.
  urban(x, z) { const v = x * .447 + z * .894, u = x * .894 - z * .447, w = 260 * (noise(x / 900, z / 900) - .5); return smooth(-2395, -2470, v + w * .3) * smooth(-4700, -4200, v + w) * smooth(-4300, -3300, u + w) * smooth(4300, 3300, u + w) * smooth(130, 112, this.raw(x, z)); }
  // What grows and what the rock is made of, each 0 to 1: tall trees, bushes, layered red rock.
  cover(x, z, out = {}) {
    const y = this.raw(x, z), gx = this.raw(x + 12, z) - this.raw(x - 12, z), gz = this.raw(x, z + 12) - this.raw(x, z - 12), steep = Math.hypot(gx, gz) / 24, f = this.flow, i = clamp((x + this.size / 2) / this.size * f.n | 0, 0, f.n - 1), j = clamp((z + this.size / 2) / this.size * f.n | 0, 0, f.n - 1), wet = clamp((f.a[j * f.n + i] - 2) / 4, 0, 1), shade = clamp(gz / 24 / (steep + .15), -1, 1); // the sun stands in the south, so slopes that face north stay moist
    const a = noise(x / 420 + 50, z / 420) * .6 + noise(x / 110, z / 110 + 30) * .4, b = noise(x / 230 + 9, z / 230) * .55 + noise(x / 47, z / 47 + 90) * .45, dry = y < 1.5 ? 0 : 1;
    const v = x * .447 + z * .894, plain = smooth(130, 100, y) * smooth(-2300, -2420, v);
    out.wood = dry * smooth(1.25, .8, steep) * smooth(.5, .82, a * .62 + shade * .22 + wet * .5 + smooth(80, 520, y) * .2 + .06) * (1 - plain * .9); out.bush = dry * smooth(1.5, .7, steep) * smooth(.22, .62, b * .8 + wet * .3 + shade * .12 + .08) * (1 - plain * .55) * smooth(2, 6, y);
    out.red = smooth(.46, .62, noise(x / 1700 + 4, z / 1700 + 2) * .7 + noise(x / 500, z / 500 + 60) * .3 + .1 * smooth(4200, 1500, Math.hypot(x - 300, z - 200))); return out;
  }
  sea(x, z) { return this.raw(x, z) < -.4 && this.terrain(x, z) < -.4; }
}
const foot = x => x > 0 ? x * x / (x + 1.6) : 0; // a cutting starts gently, where stones have gathered, and steepens
const lonely = (q, pads, x, z) => { for (const p of pads) if (Math.abs(x - p.x) < 70 && Math.abs(z - p.z) < 70) return p; return null; };
const _o = {}, _h = {}, _m = {};
