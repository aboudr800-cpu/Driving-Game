// The roads as a police driver sees them: strips to drive on, where they meet, the best line through every bend, and the way from here to there.
// The same questions for both maps. Pure numbers.
//
// A strip is a piece of road without anything in the way across it: on the highway each side of the middle barrier, in the canyon each road.
// `way` is 1 along the road's points and -1 against them. Sideways places are given as `r`, metres to the right of the road's middle for someone driving that way.
import { LANES, MEDIAN, RAIL } from '../world.js';

const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), mix = (a, b, t) => a + (b - a) * t;
export const MOST = 150; // points in a route
const BEFORE = 14; // metres before and after a meeting of two strips where the turn starts and ends

// The road ahead of one car: points a few metres apart, each with its direction, how far one may go to either side, and the best line.
export class Route {
  constructor() { for (const k of ['x', 'z', 'dx', 'dz', 'lo', 'hi', 'line', 'lane', 's', 'k', 'bank', 'slope']) this[k] = new Float64Array(MOST); this.i = new Int32Array(MOST); this.way = new Int8Array(MOST); this.n = 0; this.end = false; }
  clear() { this.n = 0; this.end = false; return this; }
  get full() { return this.n >= MOST; }
  add(x, z, dx, dz, lo, hi, line, lane, i = -1, way = 1, bank = 0) {
    const n = this.n; if (n >= MOST) return false; if (n) { const d = Math.hypot(x - this.x[n - 1], z - this.z[n - 1]); if (d < .8) return true; this.s[n] = this.s[n - 1] + d; } else this.s[0] = 0;
    this.x[n] = x; this.z[n] = z; this.dx[n] = dx; this.dz[n] = dz; this.lo[n] = lo; this.hi[n] = hi; this.line[n] = line; this.lane[n] = lane; this.i[n] = i; this.way[n] = way; this.bank[n] = bank; this.n++; return true;
  }
  // How sharply the road bends at each point, right is positive. Taken over a few points, so that the small steps between them do not count as bends.
  bend() { const { n, dx, dz, s, k } = this; for (let i = 0; i < n; i++) { const a = Math.max(0, i - 2), b = Math.min(n - 1, i + 2); k[i] = b > a ? Math.atan2(dx[a] * dz[b] - dz[a] * dx[b], dx[a] * dx[b] + dz[a] * dz[b]) / (s[b] - s[a]) : 0; } return this; }
  get length() { return this.n ? this.s[this.n - 1] : 0; }
  // The place on the route nearest to a point: s along it, r to the right. `near` limits the search to around a known s.
  find(x, z, out = {}, from = 0, to = this.n - 1) {
    let best = 1e18, b = from; for (let i = from; i <= to; i++) { const d = (this.x[i] - x) ** 2 + (this.z[i] - z) ** 2; if (d < best) { best = d; b = i; } }
    const on = (x - this.x[b]) * this.dx[b] + (z - this.z[b]) * this.dz[b]; let i = on >= 0 || b === 0 ? b : b - 1; if (i > this.n - 2) i = Math.max(0, this.n - 2);
    const ex = this.x[i + 1] - this.x[i], ez = this.z[i + 1] - this.z[i], l = Math.hypot(ex, ez) || 1, t = ((x - this.x[i]) * ex + (z - this.z[i]) * ez) / (l * l), u = clamp(t, 0, 1); let dx = mix(this.dx[i], this.dx[i + 1], u), dz = mix(this.dz[i], this.dz[i + 1], u); const m = Math.hypot(dx, dz) || 1; dx /= m; dz /= m;
    out.i = i; out.t = u; out.s = this.s[i] + t * l; out.dx = dx; out.dz = dz; out.r = (x - this.x[i] - ex * u) * -dz + (z - this.z[i] - ez * u) * dx; out.off = Math.sqrt(best); return out;
  }
  at(list, s, hint = 0) { let i = hint; const { n } = this; while (i < n - 2 && this.s[i + 1] < s) i++; while (i > 0 && this.s[i] > s) i--; const l = this.s[i + 1] - this.s[i] || 1; return mix(list[i], list[i + 1], clamp((s - this.s[i]) / l, 0, 1)); }
}

export class Roads {
  constructor(world) {
    this.world = world; this.highway = !world.roads; const n = world.n;
    this.gap = this.highway ? world.length / n : 3; this._q = {};
    // Where two strips meet: a place on each. The openings in the highway's middle barrier are the same thing as a junction.
    this.meets = this.highway ? world.gaps.map(c => ({ a: { strip: 0, i: c }, b: { strip: 1, i: c }, both: true })) : world.joins.map(j => ({ a: { strip: j.on, i: j.point }, b: { strip: j.road, i: j.tip, out: j.way }, both: false }));
    this.strips = this.highway ? [{ from: 0, n, loop: true, side: 1 }, { from: 0, n, loop: true, side: -1 }] : world.roads.map(r => ({ from: r.from, n: r.n, loop: r.loop, side: 0 }));
    this.lines = this.strips.map(s => this.best(s));
  }

  // Where a car is: which strip, which point, how far to the side; `on` is false beside the road, such as in a car park.
  spot(x, z, out = {}) {
    const w = this.world, q = w.road(x, z, this._q); out.x = x; out.z = z; if (!(q.lat < Infinity)) { out.on = false; out.strip = -1; out.i = -1; out.lat = Infinity; return out; }
    out.i = q.i; out.t = q.t; out.lat = q.lat; out.dx = q.dx; out.dz = q.dz;
    if (this.highway) { out.strip = q.lat < 0 ? 1 : 0; out.on = Math.abs(q.lat) < RAIL + .6; } else { out.strip = w.of[q.i]; out.on = Math.abs(q.lat) < w.half[q.i] + 2.4 && !(q.past > 3); } return out;
  }
  // Which way along the road's points something moves or faces.
  heading(spot, x, z) { return x * spot.dx + z * spot.dz >= 0 ? 1 : -1; }

  // How far one may go to the left and the right at a point, out to whatever stands there. On soft ground beside the asphalt only a little.
  lo(strip, i, way) { return way > 0 ? this.left(strip, i) : -this.right(strip, i); }
  hi(strip, i, way) { return way > 0 ? this.right(strip, i) : -this.left(strip, i); }
  left(strip, i) { return this.highway ? strip === 0 ? MEDIAN : -RAIL : -Math.min(this.world.edge[0][i], this.world.half[i] + .5); }
  right(strip, i) { return this.highway ? strip === 0 ? RAIL : -MEDIAN : Math.min(this.world.edge[1][i], this.world.half[i] + .5); }
  // The middle of the lane someone driving that way belongs in, nearest to where they are. Against the traffic it is the hard shoulder.
  lane(strip, i, way, r) {
    if (!this.highway) return this.world.lane(i); const own = this.strips[strip].side === way; if (!own) return -13.4; let b = LANES[1]; if (r !== undefined) for (const l of LANES) if (Math.abs(l - r) < Math.abs(b - r)) b = l; return b;
  }

  // The best line along a strip: the one that bends least, using the width there is. Each point is moved until the line bends there as much as halfway
  // between its neighbours, first with points far apart and then closer and closer (after R. Coulom's way of finding racing lines). On the highway it keeps to the lanes and leaves the shoulders alone.
  best({ from, n, loop, side }) {
    const w = this.world, P = w.pts, D = w.dir, strip = this.highway ? side < 0 ? 1 : 0 : w.of[from], lat = new Float32Array(n), id = k => loop ? from + ((k % n) + n) % n : from + clamp(k, 0, n - 1);
    const keep = 1.6, hw = this.highway, a = i => hw ? strip ? -11.2 : 2.4 : this.left(strip, i) + keep, b = i => hw ? strip ? -2.4 : 11.2 : this.right(strip, i) - keep; for (let k = 0; k < n; k++) { const i = id(k); lat[k] = this.highway ? (strip ? -1 : 1) * LANES[1] : 0; }
    const x = k => { const i = id(k); return P[i].x - D[i].z * lat[i - from]; }, z = k => { const i = id(k); return P[i].z + D[i].x * lat[i - from]; };
    const bend = (ax, az, bx, bz, cx, cz) => { const ux = bx - ax, uz = bz - az, vx = cx - bx, vz = cz - bz, wx = cx - ax, wz = cz - az, m = Math.sqrt((ux * ux + uz * uz) * (vx * vx + vz * vz) * (wx * wx + wz * wz)); return m > 1e-9 ? 2 * (ux * vz - uz * vx) / m : 0; };
    for (const g of [32, 16, 8, 4, 2]) for (let pass = 0; pass < 14 + 30 / Math.sqrt(g) | 0; pass++) {
      const last = loop ? n : n - 1 - g; for (let k = loop ? 0 : g; k < last; k += g) {
        const i = id(k), j = i - from, ax = x(k - g), az = z(k - g), cx = x(k + g), cz = z(k + g), k0 = loop || k - 2 * g >= 0 ? bend(x(k - 2 * g), z(k - 2 * g), ax, az, x(k), z(k)) : 0, k1 = loop || k + 2 * g < n ? bend(x(k), z(k), cx, cz, x(k + 2 * g), z(k + 2 * g)) : 0, want = (k0 + k1) / 2;
        // The bend at this point grows evenly with how far it is moved to the side, so two tries tell where it has to be.
        const on = lat[j], here = bend(ax, az, x(k), z(k), cx, cz); lat[j] = on + .5; const there = bend(ax, az, x(k), z(k), cx, cz), rate = (there - here) / .5; let to = Math.abs(rate) > 1e-9 ? on + (want - here) / rate : on; lat[j] = clamp(to, a(i), b(i));
      }
      if (g > 1) for (let k = 0; k < last; k += g) for (let e = 1; e < g; e++) { const p = lat[id(k) - from], q = lat[id(k + g) - from], i = id(k + e); lat[i - from] = clamp(mix(p, q, e / g), a(i), b(i)); }
    }
    const out = new Float32Array(n); for (let k = 0; k < n; k++) { let s = 0; for (let e = -2; e <= 2; e++) s += lat[id(k + e) - from]; out[k] = s / 5; } return out;
  }

  // Puts the point `i` of a strip on a route.
  put(route, strip, i, way, taste, r) {
    const w = this.world, p = w.pts[i], d = w.dir[i], lane = this.lane(strip, i, way, r), line = this.lines[strip][i - this.strips[strip].from] * way;
    return route.add(p.x, p.z, d.x * way, d.z * way, this.lo(strip, i, way), this.hi(strip, i, way), mix(lane, line, taste), lane, i, way, w.bank[i] * way);
  }
  next(strip, i, way) { return this.world.step(i, way); }
  // Points from one place to another on the same strip, the way `way`; Infinity when it does not lead there.
  span(strip, i, j, way) { const s = this.strips[strip], d = (j - i) * way; return s.loop ? ((d % s.n) + s.n) % s.n : d >= 0 ? d : Infinity; }

  // The shortest way over the roads from one place to another: metres, which way to set off, and the meeting to turn at first (null when it is on this strip).
  // `way` is where the car faces: turning round costs as much as `turn` metres.
  trip(a, b, way, turn = 60) {
    const { meets, gap } = this, n = meets.length, best = { d: Infinity, way, meet: null }, stand = this._stand ??= new Float64Array(n * 2), first = this._first ??= new Int16Array(n * 2), head = this._head ??= new Int8Array(n * 2), done = this._done ??= new Uint8Array(n * 2);
    for (const w of [1, -1]) if (a.strip === b.strip) { const d = this.span(a.strip, a.i, b.i, w) * gap + (w === way ? 0 : turn); if (d < best.d) { best.d = d; best.way = w; best.meet = null; } }
    // Every meeting is two places, one on each strip, and going across costs a little. From place to place along the strips, nearest first.
    const place = k => k & 1 ? meets[k >> 1].b : meets[k >> 1].a; stand.fill(Infinity); done.fill(0);
    for (let k = 0; k < n * 2; k++) { const p = place(k); if (p.strip !== a.strip) continue; for (const w of [1, -1]) { const d = this.span(a.strip, a.i, p.i, w) * gap + (w === way ? 0 : turn); if (d < stand[k]) { stand[k] = d; first[k] = k >> 1; head[k] = w; } } }
    for (;;) { let k = -1; for (let q = 0; q < n * 2; q++) if (!done[q] && stand[q] < (k < 0 ? best.d : stand[k])) k = q; if (k < 0) break; done[k] = 1; const p = place(k), o = k ^ 1, over = stand[k] + 25; if (over < stand[o]) { stand[o] = over; first[o] = first[k]; head[o] = head[k]; }
      for (const w of [1, -1]) { for (let q = 0; q < n * 2; q++) { const t = place(q); if (q === k || done[q] || t.strip !== p.strip) continue; const d = stand[k] + this.span(p.strip, p.i, t.i, w) * gap; if (d < stand[q]) { stand[q] = d; first[q] = first[k]; head[q] = head[k]; } }
        if (p.strip === b.strip && b.strip !== a.strip) { const d = stand[k] + this.span(p.strip, p.i, b.i, w) * gap; if (d < best.d) { best.d = d; best.way = head[k]; best.meet = meets[first[k]]; } } } }
    return best;
  }

  // Lays the route: from `a` the way the shortest trip to `b` goes, past `b` and on the way `b` is going, at least `far` metres. Without `b` straight on.
  // `choose` picks what to do where roads meet when there is nowhere to go to. `taste` is how much of the best line it wants, see levels.js.
  lay(route, a, way, b, bWay, far, taste, choose) {
    route.clear(); let strip = a.strip, i = way > 0 ? a.i : this.next(a.strip, a.i, 1), r = a.lat * way, trip = b && this.trip(a, b, way), past = false, first = true; if (trip) { if (trip.way !== way) i = trip.way > 0 ? a.i : this.next(a.strip, a.i, 1); way = trip.way; r = a.lat * way; } route.d = trip ? trip.d : Infinity;
    i = this.next(strip, i, -way); // one point behind the car, so that it is always between two
    for (let guard = 0; guard < 400 && !route.full && route.length < far; guard++) {
      let meet = null; if (b && !past) { if (!first && strip === b.strip && trip === null) trip = this.trip({ strip, i }, b, way, 1e5); meet = trip?.meet ?? null; } first = false;
      const p = meet && (meet.a.strip === strip ? meet.a : meet.b), left = p ? this.span(strip, i, p.i, way) * this.gap : Infinity;
      if (!meet && choose) for (const m of this.meets) for (const e of [m.a, m.b]) if (e.strip === strip) { const d = this.span(strip, i, e.i, way) * this.gap; if (d < BEFORE + this.gap && d >= BEFORE) { const go = choose(m, e, strip, way); if (go) { const to = this.across(route, m, strip, way, go, taste, r); if (to) { ({ strip, i, way } = to); meet = 'done'; } } } }
      if (meet === 'done') continue;
      if (left <= BEFORE + this.gap) { const o = meet.a === p ? meet.b : meet.a, onward = o.out ?? (b.strip === o.strip ? this.trip({ strip: o.strip, i: o.i }, b, bWay ?? 1, 30).way : 1), then = o.out ?? (b.strip !== o.strip ? this.trip({ strip: o.strip, i: o.i }, b, 1, 0).way : onward); const to = this.across(route, meet, strip, way, then, taste, r); ({ strip, i, way } = to); trip = this.trip({ strip, i }, b, way, 1e5); continue; }
      if (!this.put(route, strip, i, way, taste, r)) break; if (b && strip === b.strip && this.span(strip, i, b.i, way) === 0) { past = true; }
      const next = this.next(strip, i, way); if (next === i) { const tip = this.meets.find(m => !m.both && m.b.strip === strip && m.b.i === i); if (!tip) { route.end = true; break; } const go = choose?.(tip, tip.b, strip, way) || (past && b ? 1 : 1), to = this.across(route, tip, strip, way, go, taste, r); ({ strip, i, way } = to); if (b && !past) trip = this.trip({ strip, i }, b, way, 1e5); continue; } i = next;
    }
    return route.bend();
  }
  // Round the corner from one strip into the other, as a smooth curve. Returns where it comes out.
  across(route, meet, strip, way, then, taste, r) {
    const p = meet.a.strip === strip ? meet.a : meet.b, o = p === meet.a ? meet.b : meet.a, w = this.world, steps = Math.round(BEFORE / this.gap), n = route.n; let j = o.i; for (let k = 0; k < steps; k++) j = this.next(o.strip, j, then);
    const place = (s, i, e) => { const q = w.pts[i], d = w.dir[i], lane = this.lane(s, i, e) * e; return { x: q.x - d.z * lane, z: q.z + d.x * lane, dx: d.x * e, dz: d.z * e }; }; let i = p.i; for (let k = 0; k < steps; k++) i = this.next(strip, i, -way);
    const a = place(strip, i, way), b = place(o.strip, j, then), l = Math.max(14, Math.hypot(b.x - a.x, b.z - a.z)) * 1.15; if (n) { while (route.n > 1 && (a.x - route.x[route.n - 1]) * a.dx + (a.z - route.z[route.n - 1]) * a.dz < 1) route.n--; }
    for (let k = 0; k <= 10; k++) { const u = k / 10, u2 = u * u, u3 = u2 * u, h0 = 2 * u3 - 3 * u2 + 1, h1 = u3 - 2 * u2 + u, h2 = 3 * u2 - 2 * u3, h3 = u3 - u2, g0 = 6 * u2 - 6 * u, g1 = 3 * u2 - 4 * u + 1, g3 = 3 * u2 - 2 * u, x = h0 * a.x + h1 * a.dx * l + h2 * b.x + h3 * b.dx * l, z = h0 * a.z + h1 * a.dz * l + h2 * b.z + h3 * b.dz * l, vx = g0 * (a.x - b.x) + g1 * a.dx * l + g3 * b.dx * l, vz = g0 * (a.z - b.z) + g1 * a.dz * l + g3 * b.dz * l, m = Math.hypot(vx, vz) || 1; if (!route.add(x, z, vx / m, vz / m, -2.4, 2.4, 0, 0)) break; }
    return { strip: o.strip, i: this.next(o.strip, j, then), way: then };
  }
  // A route along places a car has been, for where there is no road: `trail` is a list of { x, z }, from number `k` on.
  retrace(route, trail, k) { route.clear(); for (; k < trail.length - 1 && !route.full; k++) { const a = trail[k], b = trail[k + 1], l = Math.hypot(b.x - a.x, b.z - a.z); if (l > .5) route.add(a.x, a.z, (b.x - a.x) / l, (b.z - a.z) / l, -2, 2, 0, 0); } route.end = true; route.d = route.length; return route.bend(); }
}
