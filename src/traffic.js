// Other people on the highway: how they drive, change lanes, avoid each other and react to being hit.
// Pure maths, so the tests can run it. trafficModel.js draws it.
import { LANES, MEDIAN, RAIL, STEP_M } from './world.js';

const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), G = 9.81;
const SPAN = 760, MAX = 150, THINK = .1, FADE = 60; // metres of road kept busy each way, most vehicles, seconds between decisions
const WANT = [36, 32.5, 29]; // m/s each lane likes to go: about 80, 73 and 65 mph
// Share of traffic, size in metres, mass, how briskly it drives. Sizes match src/scenery/traffic.bin.
export const KINDS = {
  sedan: { share: .3, length: 4.62, width: 1.8, height: 1.5, mass: 1450, pull: 1.7 },
  hatch: { share: .18, length: 4.06, width: 1.75, height: 1.55, mass: 1200, pull: 1.6 },
  suv: { share: .17, length: 4.85, width: 2.05, height: 2, mass: 2700, pull: 1.6 },
  pickup: { share: .13, length: 5.66, width: 2.1, height: 1.85, mass: 2400, pull: 1.6 },
  van: { share: .11, length: 6.88, width: 2.3, height: 2.6, mass: 3600, pull: 1.1, slow: true },
  semi: { share: .11, length: 20.6, width: 2.6, height: 3.9, mass: 26000, pull: .6, slow: true, heavy: true },
};
const NAMES = Object.keys(KINDS), PAINTS = [[0xf2f2ee, 26], [0x0c0d0f, 20], [0x55595e, 16], [0xa9adb1, 14], [0x15305f, 8], [0x7d1012, 7], [0x3a4a3c, 3], [0x6d5a43, 3], [0x2a5d8f, 3]];
const LOADS = [[0xf2f2ee, 10], [0x1d4b8a, 2], [0x8d1a18, 2], [0x2b6b45, 1], [0xd0a21c, 1]];

export class Traffic {
  constructor(world, rnd = Math.random) {
    this.world = world; this.rnd = rnd; this.pace = 1; this.list = []; this.amount = 1; this.gap = world.length / world.n; this.length = world.length;
    this.at = 0; this.lat = LANES[1]; this.wait = 0; this.edges = {}; this.hit = 0; this.honks = [];
  }

  pick(table) { let r = this.rnd() * table.reduce((s, x) => s + x[1], 0); for (const [v, w] of table) if ((r -= w) <= 0) return v; return table[0][0]; }
  rel(s) { const L = this.length; return ((s - this.at + L * 1.5) % L + L) % L - L / 2; } // metres along the road from the player

  // A point on the road: s metres round the loop, lat metres right of the middle.
  spot(s, lat, out) {
    const w = this.world, f = ((s / this.gap) % w.n + w.n) % w.n, i = Math.floor(f), j = (i + 1) % w.n, t = f - i, a = w.pts[i], b = w.pts[j], p = w.dir[i], q = w.dir[j];
    let dx = p.x + (q.x - p.x) * t, dz = p.z + (q.z - p.z) * t; const l = Math.hypot(dx, dz); dx /= l; dz /= l; const bank = w.bank[i] + (w.bank[j] - w.bank[i]) * t;
    out.x = a.x + (b.x - a.x) * t - dz * lat; out.z = a.z + (b.z - a.z) * t + dx * lat; out.y = a.y + (b.y - a.y) * t + lat * bank; out.dx = dx; out.dz = dz; out.bank = bank; out.slope = (b.y - a.y) / this.gap; return out;
  }

  add(side, lane, s, v) {
    if (this.list.length >= MAX) return null;
    let kind = this.pick(NAMES.map(n => [n, KINDS[n].slow && lane === 0 ? 0 : KINDS[n].share * (KINDS[n].slow ? lane === 2 ? 2.2 : .5 : 1)])); const k = KINDS[kind];
    const want = Math.min(WANT[lane] + (this.rnd() - .5) * 5, k.heavy ? 27 : k.slow ? 29.5 : 99), c = {
      kind, ...k, side, lane, lat: LANES[lane], from: LANES[lane], move: 1, s: ((s % this.length) + this.length) % this.length, v: v ?? want, want, acc: 0, brake: 0, signal: 0, wait: this.rnd() * 3, think: this.rnd(),
      paint: this.pick(k.heavy ? [...PAINTS.slice(0, 1), [0x7d1012, 14], [0x15305f, 14], [0x0c0d0f, 8]] : kind === 'van' ? [[0xf2f2ee, 6], [0xa9adb1, 1], [0x15305f, 1]] : PAINTS), load: this.pick(LOADS), roll: 0, loose: null, stuck: 0, honk: 0, drift: this.rnd() * 6,
      x: 0, y: 0, z: 0, yaw: 0, px: 0, pz: 0, pyaw: 0,
    };
    this.pose(c); c.px = c.x; c.pz = c.z; c.pyaw = c.yaw; this.list.push(c); return c;
  }

  pose(c) { const p = this.spot(c.s, c.lat * c.side, _p), d = c.side; c.x = p.x; c.z = p.z; c.y = p.y; c.yaw = Math.atan2(-p.dx * d, -p.dz * d) - (c.slip ?? 0); }

  clear(x, z, r) { this.list = this.list.filter(c => Math.hypot(c.x - x, c.z - z) > r + c.length / 2); }

  // Vehicles on the same side ahead of (dir 1) or behind (dir -1) a stretch of lane. Returns the closest one's gap and speed.
  next(c, lat, dir, width = c.width) {
    let best = 1e9, who = null; const at = this.rel(c.s) * c.side;
    for (const o of this.near[c.side > 0 ? 1 : 0]) {
      if (o === c) continue; const d = (o.f - at) * dir; if (d <= -1 || d > 180) continue;
      if (Math.abs(o.lat - lat) > (o.width + width) / 2 + .25 && !(o.move < 1 && Math.abs(LANES[o.lane] - lat) < 1.6)) continue;
      const gap = d - (o.length + c.length) / 2; if (gap < best) { best = gap; who = o; }
    }
    return who ? { gap: best, v: who.v, who } : null;
  }

  // The usual car-following rule: aim for a wanted speed, but keep a time gap to whoever is ahead.
  follow(c, ahead, want = c.want) {
    want *= this.pace;
    const free = 1 - (c.v / Math.max(want, 1)) ** 4; if (!ahead) return c.pull * free;
    const dv = c.v - ahead.v, keep = 2.5 + Math.max(0, c.v * (c.heavy ? 1.7 : 1.25) + c.v * dv / (2 * Math.sqrt(c.pull * 2.6)));
    return clamp(c.pull * (free - (keep / Math.max(ahead.gap, .3)) ** 2), c.heavy ? -6 : -8.5, c.pull);
  }

  think(c) {
    const own = LANES[c.lane], ahead = this.next(c, c.move < 1 ? own : c.lat, 1); c.acc = this.follow(c, ahead);
    if (c.move < 1) { const a = this.next(c, c.lat, 1); if (a) c.acc = Math.min(c.acc, this.follow(c, a)); return; }
    c.wait -= THINK; c.signal = c.hazard ? 2 : 0;
    // Change lanes when held up, or drift back out of the fast lane when it is free.
    const held = ahead && ahead.gap < 70 && ahead.v < c.want - 2; let best = null, gain = .35;
    if (c.wait <= 0) {
      c.wait = .8 + this.rnd(); const speed = c.v;
      for (const l of [c.lane - 1, c.lane + 1]) {
        if (l < 0 || l > 2 || l === 0 && c.slow) continue; const outer = l > c.lane; if (!held && !(outer && c.lane === 0 && this.rnd() < .12)) continue;
        const a = this.next(c, LANES[l], 1), b = this.next(c, LANES[l], -1);
        if (a && a.gap < 4 + speed * .35 + Math.max(0, speed - a.v) * 2) continue; if (b && b.gap < 5 + b.v * .35 + Math.max(0, b.v - speed) * 2.4) continue;
        const g = held ? this.follow(c, a) - c.acc : 1; if (g > gain) { gain = g; best = l; }
      }
    }
    if (best !== null) { c.signal = best < c.lane ? -1 : 1; c.lane = best; c.from = c.lat; c.move = -.25; c.wait = 5 + this.rnd() * 6; } // signal first, then move
    // Stuck behind a player who has stopped: a short honk.
    const mine = ahead?.who.player && ahead.gap < 14 && c.v < 3 && ahead.v < 3; c.stuck = mine ? c.stuck + THINK : 0;
    if (c.stuck > 2.5 && (c.honk -= THINK) <= 0) { c.honk = 4 + this.rnd() * 8; this.honks.push(c); }
  }

  // One physics step. `car` is the player's Vehicle.
  step(dt, car) {
    const q = this.world.road(car.pos.x, car.pos.z, _q);
    if (q.lat < Infinity) { this.at = (q.i + q.t) * this.gap; this.lat = q.lat; }
    this.hit = 0; const side = this.lat < 0 ? -1 : 1;
    if ((this.wait -= dt) <= 0) {
      this.wait += THINK; if (this.wait < -THINK) this.wait = 0;
      this.near = [[], []]; for (const c of this.list) { c.f = this.rel(c.s) * c.side; this.near[c.side > 0 ? 1 : 0].push(c); }
      if (Math.abs(this.lat) < RAIL) { // everyone can see the player
        const v = (car.vel.x * q.dx + car.vel.z * q.dz) * side, f = car.fwd, turn = Math.abs(f.x * q.dz - f.z * q.dx); this.near[side > 0 ? 1 : 0].push({ player: true, f: 0, lat: Math.abs(this.lat), v: Math.max(0, v), move: 1, length: car.spec.length * (1 - turn) + car.spec.width * turn, width: car.spec.width * (1 - turn) + car.spec.length * turn });
      }
      for (const c of this.list) if (!c.loose) this.think(c);
      this.populate();
    }
    for (const c of this.list) {
      c.px = c.x; c.pz = c.z; c.pyaw = c.yaw; c.pd = c.roll;
      if (c.loose) this.slide(c, dt); else this.cruise(c, dt);
    }
    this.contacts(car); return this.hit;
  }

  cruise(c, dt) {
    c.brake += ((c.acc < -.9 || c.v < .3 ? 1 : 0) - c.brake) * Math.min(1, dt * 12);
    c.v = Math.max(0, c.v + c.acc * dt); c.s += c.v * c.side * dt; if (c.s < 0) c.s += this.length; else if (c.s >= this.length) c.s -= this.length; c.roll += c.v * dt;
    const was = c.lat; let slip = 0;
    if (c.move < 1) {
      c.move = Math.min(1, c.move + dt / (c.heavy ? 5.5 : 3.6) * Math.min(1, c.v / 6)); const t = Math.max(0, c.move), e = t * t * t * (t * (t * 6 - 15) + 10);
      c.lat = c.from + (LANES[c.lane] - c.from) * e; if (c.move >= 1) c.signal = 0;
    } else c.lat += (LANES[c.lane] + Math.sin(c.roll * .012 + c.drift) * .13 - c.lat) * dt * .5; // nobody holds a perfectly straight line
    if (c.v > .5) slip = Math.atan2(c.lat - was, c.v * dt);
    c.slip = (c.slip ?? 0) + (clamp(slip, -.12, .12) - (c.slip ?? 0)) * Math.min(1, dt * 6); this.pose(c);
  }

  // Knocked off course: slides on its tyres, then the driver steers back into a lane.
  slide(c, dt) {
    const m = c.loose, w = this.world; m.t += dt; const sin = Math.sin(c.yaw), cos = Math.cos(c.yaw); let f = -(m.vx * sin + m.vz * cos), r = m.vx * cos - m.vz * sin; // forwards and to the right
    const q = w.road(c.x, c.z, _r), side = c.side, lat = q.lat * side, head = Math.atan2(-q.dx * side, -q.dz * side), off = wrap(c.yaw - head), grip = 7.5 * dt;
    if (Math.abs(q.lat) < Infinity) { c.s = (q.i + q.t) * this.gap; c.lat = clamp(lat, MEDIAN, RAIL); }
    const awake = m.t > .7, calm = Math.abs(off) < .9; let lane = 0; for (let l = 1; l < 3; l++) if (Math.abs(LANES[l] - lat) < Math.abs(LANES[lane] - lat)) lane = l; c.lane = lane;
    // Braking while startled or facing the wrong way; otherwise back up to a steady pace.
    const target = awake && calm ? Math.min(c.want, 22) : 0, push = target > f ? c.pull * 1.2 : -5; c.brake = push < 0 && Math.abs(f) > .2 ? 1 : 0; const df = clamp(target - f, -Math.abs(push) * dt, Math.abs(push) * dt); f += df; r -= clamp(r, -grip, grip);
    const aim = awake && calm ? clamp(-off * 1.4 + clamp((lat - LANES[lane]) * .12, -.35, .35), -.6, .6) : 0, bend = clamp(aim, -Math.min(.6, 5 / Math.max(f, 1)), Math.min(.6, 5 / Math.max(f, 1))) * Math.min(1, Math.abs(f) / 4);
    m.w += clamp(bend - m.w, -5.5 * dt, 5.5 * dt); c.yaw += m.w * dt; m.vx = -f * sin + r * cos; m.vz = -f * cos - r * sin; c.x += m.vx * dt; c.z += m.vz * dt; c.roll += f * dt; c.v = Math.max(0, f); c.hazard = !calm && m.t > 1.5;
    c.signal = c.hazard ? 2 : 0;
    // Barriers.
    const fs = Math.sin(c.yaw), fc = Math.cos(c.yaw);
    for (let k = 0; k < 4; k++) {
      const a = (k & 1 ? .5 : -.5) * c.width, b = (k & 2 ? .5 : -.5) * c.length, ox = a * fc - b * fs, oz = -a * fs - b * fc, h = w.rail(c.x + ox, c.z + oz, _s, side); if (!h.depth) continue;
      c.x += h.nx * h.depth * .5; c.z += h.nz * h.depth * .5; const vx = m.vx + m.w * oz, vz = m.vz - m.w * ox, into = vx * h.nx + vz * h.nz; if (into >= 0) continue;
      const I = inertia(c), arm = oz * h.nx - ox * h.nz, J = -into * 1.1 / (1 / c.mass + arm * arm / I); m.vx += h.nx * J / c.mass; m.vz += h.nz * J / c.mass; m.w += arm * J / I;
    }
    if (Math.abs(q.lat) < RAIL + 1) c.y = q.y + q.lat * q.bank;
    if (awake && Math.abs(off) < .1 && Math.abs(r) < .8 && Math.abs(m.w) < .2 && lat > LANES[0] - 2 && lat < LANES[2] + 3.5) { c.loose = null; c.hazard = false; c.from = c.lat; c.move = 0; c.slip = -off; c.wait = 6; }
  }

  // The player's car against everyone close, and knocked vehicles against each other.
  contacts(car) {
    const f = car.fwd, me = { x: car.pos.x, z: car.pos.z, yaw: Math.atan2(-f.x, -f.z), hw: car.spec.width / 2, hl: car.spec.length / 2 };
    for (const c of this.list) {
      const reach = (c.length + car.spec.length) / 2 + 1; if ((c.x - me.x) ** 2 + (c.z - me.z) ** 2 < reach * reach && Math.abs(car.pos.y - c.y) < c.height + .6) {
        const h = overlap(me, box(c)); if (h) this.bump(car, c, h);
      }
      if (c.loose) for (const o of this.list) { if (o === c || o.loose && o.x < c.x) continue; const d = (c.length + o.length) / 2; if ((c.x - o.x) ** 2 + (c.z - o.z) ** 2 > d * d) continue; const h = overlap(box(c), box(o)); if (h) this.knock(c, o, h); }
    }
  }

  // h points from the player to the other vehicle.
  bump(car, c, h) {
    const m = motion(c), I = inertia(c), M = car.spec.mass, IY = car.inertia.y, ax = h.x - car.pos.x, az = h.z - car.pos.z, bx = h.x - c.x, bz = h.z - c.z, wy = car.ang.y;
    const vx = car.vel.x + wy * az - (m.vx + m.w * bz), vz = car.vel.z - wy * ax - (m.vz - m.w * bx), into = vx * h.nx + vz * h.nz, share = c.mass / (c.mass + M);
    car.pos.x -= h.nx * h.depth * share; car.pos.z -= h.nz * h.depth * share; if (c.loose) { c.x += h.nx * h.depth * (1 - share); c.z += h.nz * h.depth * (1 - share); }
    if (into <= 0) return;
    const ra = az * h.nx - ax * h.nz, rb = bz * h.nx - bx * h.nz, inv = 1 / M + ra * ra / IY + 1 / c.mass + rb * rb / I, J = into * 1.15 / inv;
    let tx = vx - into * h.nx, tz = vz - into * h.nz; const l = Math.hypot(tx, tz), F = l > .01 ? Math.min(.22 * J, l * .3 / inv) / l : 0; tx = -tx * F - h.nx * J; tz = -tz * F - h.nz * J; // what the player's car feels
    car.vel.x += tx / M; car.vel.z += tz / M; car.ang.y += (az * tx - ax * tz) / IY; car.hit = Math.max(car.hit, into); this.hit = Math.max(this.hit, into);
    this.shove(c, m, -tx, -tz, bx, bz, I);
  }

  knock(a, b, h) {
    const m = a.loose, n = motion(b), I = inertia(a), K = inertia(b), ax = h.x - a.x, az = h.z - a.z, bx = h.x - b.x, bz = h.z - b.z, vx = m.vx + m.w * az - n.vx - n.w * bz, vz = m.vz - m.w * ax - n.vz + n.w * bx, into = vx * h.nx + vz * h.nz, share = b.mass / (a.mass + b.mass);
    a.x -= h.nx * h.depth * share; a.z -= h.nz * h.depth * share; if (into <= 0) return;
    const ra = az * h.nx - ax * h.nz, rb = bz * h.nx - bx * h.nz, J = into * 1.1 / (1 / a.mass + ra * ra / I + 1 / b.mass + rb * rb / K); this.shove(a, m, -h.nx * J, -h.nz * J, ax, az, I); this.shove(b, n, h.nx * J, h.nz * J, bx, bz, K);
  }

  shove(c, m, jx, jz, ox, oz, I) {
    if (c.heavy) { const p = this.spot(c.s, 0, _p); c.v = Math.max(0, c.v + (jx * p.dx + jz * p.dz) * c.side / c.mass); return; } // a loaded semi barely notices
    m.vx += jx / c.mass; m.vz += jz / c.mass; m.w += (oz * jx - ox * jz) / I;
    if (!c.loose) { c.move = 1; c.signal = 0; } c.loose = m; if (Math.hypot(jx, jz) / c.mass > .4) m.t = 0;
  }

  // Keeps every lane near the player filled to the chosen amount, adding and removing vehicles out of sight.
  populate() {
    this.list = this.list.filter(c => { const d = Math.abs(this.rel(c.s)); return d < SPAN + FADE && !(c.hazard && d > 160); });
    const every = 88 / Math.max(this.amount, .01); if (this.amount <= 0) { this.list = this.list.filter(c => Math.abs(this.rel(c.s)) < 260); return; }
    for (const side of [1, -1]) for (let lane = 0; lane < 3; lane++) {
      let lo = 1e9, hi = -1e9; for (const c of this.list) if (c.side === side && (c.lane === lane || Math.abs(c.lat - LANES[lane]) < 2.4)) { const r = this.rel(c.s); lo = Math.min(lo, r - c.length / 2); hi = Math.max(hi, r + c.length / 2); }
      const key = lane + side, e = this.edges[key] ??= [this.space(every), this.space(every)];
      if (hi < lo) { // an empty lane: fill it from one end to the other, leaving room around the player
        for (let r = -SPAN + this.space(every) * this.rnd(); r < SPAN; r += this.space(every) + 12) if (Math.abs(r) > 55 || side !== (this.lat < 0 ? -1 : 1)) this.add(side, lane, this.at + r); continue;
      }
      while (hi + e[1] < SPAN) { const c = this.add(side, lane, this.at + hi + e[1] + 11); if (!c) break; this.match(c); hi += e[1] + 11 + c.length / 2; e[1] = this.space(every); }
      while (lo - e[0] > -SPAN) { const c = this.add(side, lane, this.at + lo - e[0] - 11); if (!c) break; this.match(c); lo -= e[0] + 11 + c.length / 2; e[0] = this.space(every); }
    }
  }
  match(c) { for (const o of this.list) if (o !== c && o.side === c.side && Math.abs(this.rel(o.s) - this.rel(c.s)) < 90 && o.lane === c.lane) c.v = Math.min(c.v, o.v + 2); }
  space(mean) { return Math.max(14, -Math.log(1 - this.rnd() * .95) * (mean - 14)); } // bunches and gaps, like real traffic
}

const inertia = c => c.mass / 12 * (c.length ** 2 + c.width ** 2) * 1.05, wrap = a => Math.atan2(Math.sin(a), Math.cos(a));
const motion = c => c.loose ?? { vx: -Math.sin(c.yaw) * c.v, vz: -Math.cos(c.yaw) * c.v, w: 0, t: 0 };
const box = c => ({ x: c.x, z: c.z, yaw: c.yaw, hw: c.width / 2, hl: c.length / 2 });
const corners = b => { const s = Math.sin(b.yaw), c = Math.cos(b.yaw); return [[-1, -1], [1, -1], [1, 1], [-1, 1]].map(([i, j]) => [b.x + i * b.hw * c + j * b.hl * s, b.z - i * b.hw * s + j * b.hl * c]); };
const inside = (b, x, z) => { const s = Math.sin(b.yaw), c = Math.cos(b.yaw), dx = x - b.x, dz = z - b.z; return Math.abs(dx * c - dz * s) <= b.hw + .02 && Math.abs(dx * s + dz * c) <= b.hl + .02; };

// Whether two boxes on the ground overlap: how deep, which way (from a to b) and where they touch.
export function overlap(a, b) {
  let depth = 1e9, nx = 0, nz = 0; const dx = b.x - a.x, dz = b.z - a.z;
  for (const o of [a, b]) { const s = Math.sin(o.yaw), c = Math.cos(o.yaw); for (const [x, z] of [[c, -s], [s, c]]) {
    let r = 0; for (const q of [a, b]) { const u = Math.sin(q.yaw), v = Math.cos(q.yaw); r += Math.abs(v * x - u * z) * q.hw + Math.abs(u * x + v * z) * q.hl; }
    const d = dx * x + dz * z, over = r - Math.abs(d); if (over <= 0) return null; if (over < depth) { depth = over; const g = d < 0 ? -1 : 1; nx = x * g; nz = z * g; }
  } }
  let x = 0, z = 0, n = 0; for (const [p, q] of [[a, b], [b, a]]) for (const [u, v] of corners(p)) if (inside(q, u, v)) { x += u; z += v; n++; }
  if (!n) { x = (a.x + b.x) / 2; z = (a.z + b.z) / 2; n = 1; }
  return { depth, nx, nz, x: x / n, z: z / n };
}
const _p = {}, _q = {}, _r = {}, _s = {};
