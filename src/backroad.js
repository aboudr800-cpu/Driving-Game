// Traffic on the canyon's two-lane roads: one lane each way, slower through bends, and drivers who turn off where roads meet.
import { APART } from './canyon.js';
import { KINDS, Traffic } from './traffic.js';

const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), SPAN = 1300, HOLD = 11, OUT = 15; // metres before a turn where drivers wait; metres past it where they are straight again
export class Backroad extends Traffic {
  constructor(world, rnd) {
    super(world, rnd); this.gap = 3; this.length = world.length; this.fast = this.speeds(); this.fresh = 2; this.seen = [];
    this.meets = world.joins.map((j, id) => { const main = world.roads[world.of[j.point]], side = world.roads[j.road]; return { ...j, id, main, side, sMain: world.along(j.point, 0), sSide: side.base + (j.end ? side.length : 0), hand: j.side }; });
  }
  get lanes() { return 1; }

  // How fast a sensible driver takes each point of the road, slowing down in time for the bend.
  speeds() {
    const w = this.world, v = new Float32Array(w.n); for (const r of w.roads) for (let i = r.from; i < r.from + r.n; i++) { const a = w.dir[w.step(i, -4)], b = w.dir[w.step(i, 4)], bend = Math.abs(Math.atan2(a.x * b.z - a.z * b.x, a.x * b.x + a.z * b.z)) / (8 * r.gap); v[i] = Math.min(r.loop ? 24.5 : 17.5, Math.sqrt(3.1 / Math.max(bend, 1e-4))); }
    for (const r of w.roads) for (const d of [1, -1]) for (let k = 0; k < r.n * (r.loop ? 2 : 1); k++) { const i = d > 0 ? r.from + k % r.n : r.from + r.n - 1 - k % r.n, p = w.step(i, -d); if (p !== i) v[i] = Math.min(v[i], Math.sqrt(v[p] ** 2 + 2 * 1.7 * r.gap)); } return v;
  }
  point(s) { const r = this.world.way(s), f = (s - r.base) / r.gap; return { r, f, i: r.loop ? r.from + ((Math.floor(f) % r.n) + r.n) % r.n : r.from + clamp(Math.floor(f), 0, r.n - 2) }; }
  limit(c) { if (c.s === undefined) return 99; const v = this.fast[this.point(c.s).i]; return c.bend ? Math.min(v, 6.5) : v * (c.heavy ? .85 : 1); }

  far(d) { if (Math.abs(d) > APART / 2) return Math.sign(d) * 1e6; const L = this.length; return d > L / 2 ? d - L : d < -L / 2 ? d + L : d; } // other roads are out of sight
  away(s, mid) { return this.far(this.world.way(s).loop && this.world.way(mid % APART).loop && mid < APART / 2 ? ((s - mid) % this.length + this.length) % this.length : s - mid); }
  norm(s) { const r = this.world.way(s); return r.loop ? ((s % r.length) + r.length) % r.length : clamp(s, r.base, r.base + r.length); }
  along(q) { return this.world.along(q.i, q.t); }
  mid(c) { return this.world.way(c.s).loop ? 2.15 : 1.85; }
  share(kind, lane, s) { const k = KINDS[kind]; return k.rig || k.heavy && !this.world.way(s).loop ? 0 : k.share * (k.slow ? .6 : ['sport', 'coupe', 'offroad', 'pickup'].includes(kind) ? 1.8 : 1); }
  wish(lane, s) { return this.world.way(s).loop ? 23.5 : 17; }
  crossing(p) { return Math.abs(p.at) < 1.4; }
  sane(lat) { return lat > .3 && lat < 5.5; }
  spacing(p) { return (p.loop ? 230 : 380) / Math.max(this.amount, .01); }
  hidden(s) { if (this.fresh > 0) return true; const p = this.spot(s, 0, _p); return this.seats.every(o => { const q = this.spot(o.s, 0, _q); return Math.hypot(p.x - q.x, p.z - q.z) > 480; }); }

  spot(s, lat, out) {
    const w = this.world, { r, f, i } = this.point(s), j = w.step(i, 1), t = r.loop ? f - Math.floor(f) : f - (i - r.from), a = w.pts[i], b = w.pts[j], p = w.dir[i], q = w.dir[j], u = clamp(t, 0, 1);
    let dx = p.x + (q.x - p.x) * u, dz = p.z + (q.z - p.z) * u; const l = Math.hypot(dx, dz); dx /= l; dz /= l; const bank = w.bank[i] + (w.bank[j] - w.bank[i]) * u;
    out.x = a.x + (b.x - a.x) * t - dz * lat; out.z = a.z + (b.z - a.z) * t + dx * lat; out.y = a.y + (b.y - a.y) * u + lat * bank; out.dx = dx; out.dz = dz; out.bank = bank; out.slope = (b.y - a.y) / r.gap; return out;
  }
  // While turning into another road a car follows a curve between the two; to everyone else it is already on the new one.
  pose(c) {
    super.pose(c); const b = c.bend; if (!b) return; const u = clamp(b.gone / b.long, 0, 1); if (u >= 1) { c.bend = null; c.signal = 0; return; }
    const u2 = u * u, u3 = u2 * u, h0 = 2 * u3 - 3 * u2 + 1, h1 = u3 - 2 * u2 + u, h2 = 3 * u2 - 2 * u3, h3 = u3 - u2, d0 = 6 * u2 - 6 * u, d1 = 3 * u2 - 4 * u + 1, d3 = 3 * u2 - 2 * u, k = b.long;
    c.x = h0 * b.x + h1 * b.fx * k + h2 * b.x1 + h3 * b.gx * k; c.z = h0 * b.z + h1 * b.fz * k + h2 * b.z1 + h3 * b.gz * k; const vx = d0 * (b.x - b.x1) + d1 * b.fx * k + d3 * b.gx * k, vz = d0 * (b.z - b.z1) + d1 * b.fz * k + d3 * b.gz * k; c.yaw = Math.atan2(-vx, -vz);
  }
  near_(s, d) { const r = this.world.way(s); return r.loop ? s + d : clamp(s + d, r.base, r.base + r.length); }
  cruise(c, dt) { const b = c.bend; if (b) { b.gone += c.v * dt; super.cruise(c, dt); if (c.bend) c.s = this.norm(this.near_(b.s, -c.side * (b.long - b.gone))); } else super.cruise(c, dt); }
  // Starts such a curve, ending at `s` on the other road, on side `side`.
  swing(c, s, side) {
    const p = this.spot(s, this.mid({ s }) * side, {}), long = Math.hypot(p.x - c.x, p.z - c.z) * 1.12; c.bend = { x: c.x, z: c.z, fx: -Math.sin(c.yaw), fz: -Math.cos(c.yaw), x1: p.x, z1: p.z, gx: p.dx * side, gz: p.dz * side, long, s, gone: 0 }; c.side = side; c.s = this.norm(this.near_(s, -side * long)); c.lat = c.from = this.mid({ s }); c.move = 1; c.shy = 0; c.fork = null; c.slip = 0;
    c.want = this.wish(0, s) + (this.rnd() - .5) * 5;
  }
  jump(c, s) { if (Math.abs(s - c.s) > APART / 2 && !c.bend) { const p = this.spot(s, 0, _p); if (Math.hypot(p.x - c.x, p.z - c.z) < 40) { this.swing(c, s + c.side * 14, c.side); c.fs = 0; return; } } c.s = s; c.fs = 0; c.bend = null; }
  let(c, m, age) { c.bend = null; super.let(c, m, age); }
  shove(c, ...a) { c.bend = null; super.shove(c, ...a); }

  // Is there time to pull out? Looks along the main road, towards whoever comes on side `side`.
  open(m, side, room = 4.6) { for (const o of this.near[side > 0 ? 1 : 0]) { const d = this.far(o.s - m.sMain) * side; if (d > 9 || d < -160) continue; if (d > -10 || -d / Math.max(o.v, 1) < room) return false; } return true; }
  think(c) {
    super.think(c); if (c.bend || c.loose) return; const road = this.world.way(c.s); let f = c.fork;
    if (!f) for (const m of this.meets) { // a choice at every place where roads meet, made once
      if (m.side === road) { const d = (m.sSide - c.s) * c.side; if (d > 0 && d < 110) f = c.fork = { m, out: true, turn: this.rnd() < .5 ? 1 : -1 }; } // turn: 1 is right
      else if (m.main === road && c.passed !== m.id) { const d = this.far(m.sMain - c.s) * c.side; if (d > 20 && d < 95) { c.passed = m.id; if (!c.heavy && this.rnd() < .24) f = c.fork = { m, out: false }; } }
    }
    if (!f) return; const { m } = f, d = (f.out ? (m.sSide - c.s) * c.side : this.far(m.sMain - c.s) * c.side) - HOLD - c.length / 2 - (f.out ? 0 : -3);
    if (d < -14) { c.fork = null; return; }
    // Which side of the new road it will drive on, and whether that means crossing oncoming traffic.
    const side = f.out ? f.turn * m.hand : m.way, left = f.out ? f.turn < 0 : m.hand * c.side < 0, go = f.out ? this.open(m, side) && (!left || this.open(m, -side)) : !left || this.open(m, -c.side, 5); c.signal = left ? -1 : 1;
    if (d < 3.2 && go) { this.swing(c, f.out ? m.sMain + side * OUT : m.sSide + m.way * (OUT + 2), side); return; }
    if (d < 3.2 || !go) c.acc = Math.min(c.acc, this.follow(c, { gap: Math.max(.3, d + 2.2), v: 0 })); else { const v = Math.sqrt(36 + 2 * 1.8 * Math.max(0, d)); if (c.v > v) c.acc = Math.min(c.acc, -2.4); }
    if (f.out && c.v < .2) c.stuck = 0;
  }

  // Every stretch of any road within reach of a player, as the crow flies.
  stretches() {
    const w = this.world, at = this.seats.map(p => this.spot(p.s, 0, {})), out = []; if (this.fresh > 0) this.fresh--; at.forEach((p, i) => { const o = this.seen[i]; if (o && Math.hypot(o.x - p.x, o.z - p.z) > 150) this.fresh = 2; this.seen[i] = p; });
    for (const r of w.roads) { let a = -1, b = -1; const n = Math.ceil(r.n / 16), hit = Array.from({ length: n }, (_, k) => { const p = w.pts[Math.min(r.from + k * 16, r.from + r.n - 1)]; return at.some(q => (p.x - q.x) ** 2 + (p.z - q.z) ** 2 < SPAN * SPAN); });
      if (!hit.includes(true)) continue; const from = r.loop && hit[0] ? hit.lastIndexOf(false) + 1 : 0; if (r.loop && !hit.includes(false)) { out.push({ mid: 0, half: r.length / 2, loop: true, key: '0/0' }); continue; }
      const end = () => { if (a < 0) return; let lo = a * 16 * r.gap, hi = b * 16 * r.gap; if (!r.loop) { lo = Math.max(lo, 30); hi = Math.min(hi, r.length - 30); } if (hi - lo > 40) out.push({ mid: r.base + (lo + hi) / 2, half: (hi - lo) / 2, loop: r.loop, key: r.k + '/' + Math.round((lo + hi) / 2 / 4000) }); a = -1; };
      for (let k = from; k < from + n; k++) { if (hit[k % n] && (r.loop || k < n)) { if (a < 0) a = k; b = k; } else end(); } end(); }
    return out.length ? out : [{ mid: this.at, half: 10, loop: true, key: '-' }];
  }
}
const _p = {}, _q = {};
