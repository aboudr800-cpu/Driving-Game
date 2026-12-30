// Other people on the highway: how they drive, change lanes, avoid each other and react to being hit.
// Pure maths, so the tests can run it. trafficModel.js draws it.
import { carHull, hull, SEMI } from './shapes.js';
import { LANES, MEDIAN, RAIL, STEP_M } from './world.js';

const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), G = 9.81;
const SPAN = 1300, MAX = 256, THINK = .1, FADE = 60; // metres of road kept busy each way, most vehicles, seconds between decisions
const WANT = [36, 32.5, 29]; // m/s each lane likes to go: about 80, 73 and 65 mph
// Share of traffic, size in metres, mass, how briskly it drives. own: it keeps its own colours; rig: a cab that pulls a trailer. Sizes match src/scenery/traffic.bin.
export const KINDS = {
  sedan: { share: .15, length: 4.91, width: 1.9, height: 1.51, mass: 1550, pull: 1.7 },
  hatch: { share: .1, length: 4.45, width: 1.82, height: 1.52, mass: 1300, pull: 1.6 },
  compact: { share: .07, length: 3.66, width: 1.49, height: 1.48, mass: 1000, pull: 1.5 },
  coupe: { share: .05, length: 4.77, width: 1.84, height: 1.44, mass: 1500, pull: 2 },
  wagon: { share: .08, length: 4.93, width: 1.9, height: 1.55, mass: 1650, pull: 1.6 },
  minivan: { share: .08, length: 5.19, width: 1.9, height: 1.98, mass: 2100, pull: 1.5 },
  sport: { share: .015, length: 4.4, width: 1.9, height: 1.17, mass: 1350, pull: 2.6 },
  suv: { share: .13, length: 5.19, width: 2.03, height: 1.95, mass: 2600, pull: 1.6 },
  offroad: { share: .05, length: 4.43, width: 1.99, height: 1.77, mass: 1900, pull: 1.5 },
  pickup: { share: .1, length: 5.83, width: 2.03, height: 1.91, mass: 2500, pull: 1.6 },
  taxi: { share: .035, length: 5.32, width: 1.95, height: 1.57, mass: 1900, pull: 1.7, own: true },
  van: { share: .06, length: 5.58, width: 1.99, height: 2.07, mass: 2700, pull: 1.2, slow: true },
  service: { share: .015, length: 5.51, width: 2.02, height: 2.29, mass: 3000, pull: 1.3, slow: true, own: true },
  ambulance: { share: .008, length: 7.21, width: 2.5, height: 2.69, mass: 4800, pull: 1.2, slow: true, own: true },
  tow: { share: .012, length: 7.26, width: 2.21, height: 2.5, mass: 6500, pull: .9, slow: true, own: true },
  garbage: { share: .01, length: 8, width: 2.74, height: 2.96, mass: 15000, pull: .7, slow: true, heavy: true, own: true },
  bus: { share: .016, length: 10.4, width: 2.23, height: 2.63, mass: 13000, pull: .8, slow: true, heavy: true, own: true },
  school: { share: .01, length: 8.27, width: 2.3, height: 2.79, mass: 10000, pull: .8, slow: true, heavy: true, own: true },
  semi: { share: .1, length: 20.6, width: 2.6, height: 3.9, mass: 26000, pull: .6, slow: true, heavy: true, rig: true },
};
const NAMES = Object.keys(KINDS), PAINTS = [[0xf2f2ee, 26], [0x0c0d0f, 20], [0x55595e, 16], [0xa9adb1, 14], [0x15305f, 8], [0x7d1012, 7], [0x3a4a3c, 3], [0x6d5a43, 3], [0x2a5d8f, 3]];
const LOADS = [[0xf2f2ee, 10], [0x1d4b8a, 2], [0x8d1a18, 2], [0x2b6b45, 1], [0xd0a21c, 1]];

const PAINT_LIST = PAINTS.map(p => p[0]), LOAD_LIST = LOADS.map(p => p[0]);
export const TABLES = { kinds: NAMES, paints: PAINT_LIST, loads: LOAD_LIST }; // so a friend's game can be told which with one small number

// The same place on a loop `L` long, counted from its start: ((s % L) + L) % L to the last bit, without the slow divisions when s is already on it, which is nearly always.
export const onLoop = (s, L) => { const t = s + L; return s >= 0 && s < L && t < 2 * L ? t - L : ((s % L) + L) % L; };
// Every vehicle has the same fields in the same order from the start, whether it uses them or not, on the computer that runs the traffic and on those that follow it.
// The browser runs the driving several times faster when it only ever meets one shape of object. `more` fills in what is known.
const makeVehicle = (kind, more) => Object.assign({
  kind, share: 0, length: 0, width: 0, height: 0, mass: 0, pull: 0, slow: false, heavy: false, rig: false, own: false, side: 1, lane: 0, lat: 0, from: 0, move: 1, s: 0, v: 0, want: 0, acc: 0, brake: 0, signal: 0, hazard: false, wait: 0, think: 0,
  paint: 0, load: 0, roll: 0, pd: 0, loose: null, stuck: 0, honk: 0, heard: false, drift: 0, slip: 0, shy: 0, room: 0, dive: 0, x: 0, y: 0, z: 0, yaw: 0, px: 0, pz: 0, pyaw: 0,
  bend: null, fork: null, passed: -1, fs: 0, fl: 0, fx: 0, fz: 0, fy: 0, mine: 0, old: 0, id: 0, // turning off (backroad.js), and following another computer
}, KINDS[kind], more);

export class Traffic {
  constructor(world, rnd = Math.random) {
    this.world = world; this.rnd = rnd; this.pace = 1; this.list = []; this.amount = 1; this.gap = world.length / world.n; this.length = world.length;
    this.at = 0; this.lat = LANES[1]; this.wait = 0; this.edges = {}; this.hit = 0; this.honks = [];
    this.last = 0; this.spans = [{ mid: 0, half: SPAN }]; this.seats = []; this.led = false; this.reports = new Map(); // led: another player's computer runs the traffic and this one follows
  }

  pick(table) { let r = this.rnd() * table.reduce((s, x) => s + x[1], 0); for (const [v, w] of table) if ((r -= w) <= 0) return v; return table[0][0]; }

  far(d) { const L = this.length; return d > L / 2 ? d - L : d < -L / 2 ? d + L : d; } // the short way round the loop

  // What differs between maps; backroad.js answers these for the canyon's two-lane roads.
  norm(s) { return onLoop(s, this.length); } // the same place, counted from the start of the loop
  along(q) { return (q.i + q.t) * this.gap; }
  away(s, mid) { return this.far(this.norm(s - mid)); } // metres from one place to another
  mid(c, lane = c.lane) { return LANES[lane]; }
  get lanes() { return 3; }
  share(kind, lane) { return KINDS[kind].slow && lane === 0 ? 0 : KINDS[kind].share * (KINDS[kind].slow ? lane === 2 ? 2.2 : .5 : 1); }
  wish(lane) { return WANT[lane]; }
  limit() { return 99; }
  crossing(p) { return Math.abs(p.at) < 4.2 && this.world.open?.[Math.floor(p.s / this.gap) % this.world.n]; }
  sane(lat) { return lat > LANES[0] - 2 && lat < LANES[2] + 3.5; }
  spacing() { return 88 / Math.max(this.amount, .01); }
  hidden() { return true; }
  jump(c, s) { c.s = s; c.fs = 0; }

  // A point on the road: s metres round the loop, lat metres right of the middle.
  spot(s, lat, out) {
    const w = this.world, f = ((s / this.gap) % w.n + w.n) % w.n, i = Math.floor(f), j = (i + 1) % w.n, t = f - i, a = w.pts[i], b = w.pts[j], p = w.dir[i], q = w.dir[j];
    let dx = p.x + (q.x - p.x) * t, dz = p.z + (q.z - p.z) * t; const l = Math.hypot(dx, dz); dx /= l; dz /= l; const bank = w.bank[i] + (w.bank[j] - w.bank[i]) * t;
    out.x = a.x + (b.x - a.x) * t - dz * lat; out.z = a.z + (b.z - a.z) * t + dx * lat; out.y = a.y + (b.y - a.y) * t + lat * bank; out.dx = dx; out.dz = dz; out.bank = bank; out.slope = (b.y - a.y) / this.gap; return out;
  }

  add(side, lane, s, v) {
    if (this.list.length >= MAX * this.spans.reduce((n, p) => n + p.half / SPAN, 0)) return null;
    let kind = this.pick(NAMES.map(n => [n, this.share(n, lane, s)])); const k = KINDS[kind];
    const want = Math.min(this.wish(lane, s) + (this.rnd() - .5) * 5, k.heavy ? 27 : k.slow ? 29.5 : 99), c = makeVehicle(kind, {
      side, lane, lat: this.mid({ s: this.norm(s) }, lane), from: this.mid({ s: this.norm(s) }, lane), move: 1, s: this.norm(s), v: v ?? want, want, acc: 0, brake: 0, signal: 0, wait: this.rnd() * 3, think: this.rnd(),
      paint: k.own ? PAINT_LIST[0] : this.pick(k.heavy ? [...PAINTS.slice(0, 1), [0x7d1012, 14], [0x15305f, 14], [0x0c0d0f, 8]] : kind === 'van' ? [[0xf2f2ee, 6], [0xa9adb1, 1], [0x15305f, 1]] : PAINTS), load: this.pick(LOADS), drift: this.rnd() * 6, id: this.last = this.last % 65535 + 1,
    });
    this.pose(c); c.px = c.x; c.pz = c.z; c.pyaw = c.yaw; this.list.push(c); return c;
  }

  pose(c) { const p = this.spot(c.s, c.lat * c.side, _p), d = c.side; c.x = p.x; c.z = p.z; c.y = p.y; c.yaw = Math.atan2(-p.dx * d, -p.dz * d) - (c.slip ?? 0); }

  clear(x, z, r) { this.list = this.list.filter(c => Math.hypot(c.x - x, c.z - z) > r + c.length / 2); }

  // Vehicles on the same side ahead of (dir 1) or behind (dir -1) a stretch of lane. Returns the closest one's gap and speed.
  next(c, lat, dir, width = c.width) {
    let best = 1e9, who = null; 
    for (const o of this.near[c.side > 0 ? 1 : 0]) {
      if (o === c) continue; const d = this.far(o.s - c.s) * c.side * dir; if (d <= -1 || d > 180) continue;
      if (Math.abs(o.lat - lat) > (o.width + width) / 2 + .25 && !(o.move < 1 && Math.abs(this.mid(o) - lat) < 1.6)) continue;
      const gap = d - (o.length + c.length) / 2; if (gap < best) { best = gap; who = o; }
    }
    return who ? { gap: best, v: who.v, who } : null;
  }

  // The usual car-following rule: aim for a wanted speed, but keep a time gap to whoever is ahead.
  follow(c, ahead, want = c.want) {
    want = Math.min(want, this.limit(c)) * this.pace;
    const free = 1 - (c.v / Math.max(want, 1)) ** 4; if (!ahead) return c.pull * free;
    const dv = c.v - ahead.v, keep = 2.5 + Math.max(0, c.v * (c.heavy ? 1.7 : 1.25) + c.v * dv / (2 * Math.sqrt(c.pull * 2.6)));
    return clamp(c.pull * (free - (keep / Math.max(ahead.gap, .3)) ** 2), c.heavy ? -6 : -8.5, c.pull);
  }

  // Room for a player squeezing past: how far to edge over inside the lane.
  yield(c) {
    for (const p of this.seats) {
      if (p.side !== c.side || Math.abs(this.far(p.s - c.s)) > (p.length + c.length) / 2 + 14) continue; const by = c.lat - (c.shy ?? 0) - p.lat, gap = Math.abs(by) - (p.width + c.width) / 2;
      if (gap > -.35 && gap < 1.2) return Math.sign(by) * Math.min(c.heavy ? .3 : .5, 1.2 - gap);
    }
    return 0;
  }

  think(c) {
    c.room = this.yield(c);
    const own = this.mid(c), ahead = this.next(c, c.move < 1 ? own : c.lat, 1); c.acc = this.follow(c, ahead);
    if (c.move < 1) { const a = this.next(c, c.lat, 1); if (a) c.acc = Math.min(c.acc, this.follow(c, a)); return; }
    c.wait -= THINK; c.signal = c.hazard ? 2 : 0;
    // Change lanes when held up, or drift back out of the fast lane when it is free.
    const held = ahead && ahead.gap < 70 && ahead.v < c.want - 2; let best = null, gain = .35;
    if (c.wait <= 0) {
      c.wait = .8 + this.rnd(); const speed = c.v;
      for (const l of [c.lane - 1, c.lane + 1]) {
        if (l < 0 || l >= this.lanes || l === 0 && c.slow) continue; const outer = l > c.lane; if (!held && !(outer && c.lane === 0 && this.rnd() < .12)) continue;
        const a = this.next(c, this.mid(c, l), 1), b = this.next(c, this.mid(c, l), -1);
        if (a && a.gap < 4 + speed * .35 + Math.max(0, speed - a.v) * 2) continue; if (b && b.gap < 5 + b.v * .35 + Math.max(0, b.v - speed) * 2.4) continue;
        const g = held ? this.follow(c, a) - c.acc : 1; if (g > gain) { gain = g; best = l; }
      }
    }
    if (best !== null) { c.signal = best < c.lane ? -1 : 1; c.lane = best; c.from = c.lat; c.move = -.25; c.wait = 5 + this.rnd() * 6; } // signal first, then move
    // Stuck behind a player who has stopped: a short honk.
    const mine = ahead?.who.player && ahead.gap < 14 && c.v < 3 && ahead.v < 3; c.stuck = mine ? c.stuck + THINK : 0;
    if (c.stuck > 2.5 && (c.honk -= THINK) <= 0) { c.honk = 4 + this.rnd() * 8; this.honks.push(c); }
  }

  // One physics step. `car` is the player's Vehicle; `others` are friends' cars, which drivers see and make room for as well.
  step(dt, car, others = []) {
    const q = this.world.road(car.pos.x, car.pos.z, _q);
    if (q.lat < Infinity) { this.at = this.along(q); this.lat = q.lat; }
    this.hit = 0; this.silence = (this.silence ?? 0) + dt;
    if (!this.led && (this.wait -= dt) <= 0) {
      this.wait += THINK; if (this.wait < -THINK) this.wait = 0;
      this.near = [[], []]; for (const c of this.list) this.near[c.side > 0 ? 1 : 0].push(c);
      this.seats = [this.seat(car, { s: this.at, lat: this.lat })]; for (const o of others) if (o.heard && o.spec) this.seats.push(this.seat(o)); this.seats = this.seats.filter(Boolean);
      for (const p of this.seats) if (Math.abs(p.at) < RAIL) this.near[p.side > 0 ? 1 : 0].push(p); // everyone can see the players
      for (const p of this.seats) if (p.at !== undefined && this.crossing(p)) this.near[p.side > 0 ? 0 : 1].push({ ...p, side: -p.side, lat: -p.lat, v: 0 }); // someone crossing over is seen from both sides
      for (const c of this.list) if (!c.loose) this.think(c);
      this.populate();
    }
    for (const c of this.list) {
      c.px = c.x; c.pz = c.z; c.pyaw = c.yaw; c.pd = c.roll;
      if (c.loose) this.slide(c, dt); else this.cruise(c, dt); if (this.led) this.settle(c, dt);
    }
    this.contacts(car); return this.hit;
  }

  // A player as other drivers see one.
  seat(car, known) {
    const q = this.world.road(car.pos.x, car.pos.z, _w); if (q.lat === Infinity) return known ? { player: true, s: known.s, at: known.lat, lat: 1e3, side: known.lat < 0 ? -1 : 1, v: 0, move: 1, length: 1, width: 1 } : null;
    const side = q.lat < 0 ? -1 : 1, v = (car.vel.x * q.dx + car.vel.z * q.dz) * side, f = car.fwd, turn = Math.abs(f.x * q.dz - f.z * q.dx), { length, width } = car.spec;
    return { player: true, s: this.along(q), at: q.lat, lat: Math.abs(q.lat), side, v: Math.max(0, v), move: 1, length: length * (1 - turn) + width * turn, width: width * (1 - turn) + length * turn };
  }

  // Following another computer's traffic: `news` is what it said, `age` seconds ago.
  hear(news, age) {
    this.byId ??= new Map(); this.silence = 0; const known = this.byId; if (known.list !== this.list) { known.clear(); for (const c of this.list) known.set(c.id, c); known.list = this.list; } age = clamp(age, 0, .4);
    for (const n of news.list) {
      if (n.loose && !(Math.abs(this.world.road(n.loose.x, n.loose.z, _w).lat) < Infinity)) continue; // nowhere near the road: a garbled message
      let c = known.get(n.id); const v = Math.max(0, n.v + n.acc * age), s = n.s + (n.v + v) / 2 * age * n.side; if (n.honk && c && !c.heard) this.honks.push(c);
      if (c && c.kind !== n.kind) { this.list.splice(this.list.indexOf(c), 1); c = null; }
      if (!c) { c = makeVehicle(n.kind, { ...n, loose: null, want: Math.max(n.v, 26), wait: 3, honk: 0, drift: n.id % 6, s: this.norm(s) }); this.pose(c); if (n.loose) this.let(c, n.loose, age); c.px = c.x; c.pz = c.z; c.pyaw = c.yaw; this.list.push(c); known.set(c.id, c); }
      c.heard = n.honk; c.old = 0; if (c.mine > 0) continue; // we just hit it: our own picture is the newer one
      Object.assign(c, { signal: n.signal, hazard: n.hazard, v, acc: n.acc, lane: n.lane, from: n.from, side: n.side });
      if (n.loose) { const { x, z, yaw } = c; this.let(c, n.loose, age); const ex = x - c.x, ez = z - c.z; if (ex * ex + ez * ez < 400) { c.fx = c.x - x; c.fz = c.z - z; c.fy = wrap(c.yaw - yaw); c.x = x; c.z = z; c.yaw = yaw; } continue; }
      if (c.loose) { const q = this.world.road(c.x, c.z, _w); if (Math.abs(q.lat) < Infinity) { c.s = this.along(q); c.lat = Math.abs(q.lat); } c.loose = null; c.fx = c.fz = c.fy = 0; }
      const e = this.far(s - c.s); if (Math.abs(e) > 25) this.jump(c, s); else c.fs = e; c.move = n.move < 1 ? Math.min(1, n.move + age / (c.heavy ? 5.5 : 3.6)) : 1; c.fl = n.move < 1 ? 0 : clamp(n.lat - c.lat, -9, 9);
    }
  }
  let(c, m, age) { c.x = m.x + m.vx * age; c.z = m.z + m.vz * age; c.yaw = m.yaw + m.w * age; c.loose = { vx: m.vx, vz: m.vz, w: m.w, t: c.loose?.t ?? .3 }; c.fs = c.fl = 0; }
  // Glide to where the other computer says it is, and forget vehicles it no longer mentions.
  settle(c, dt) {
    const k = Math.min(1, dt * 7); if (c.loose) { const a = c.fx * k, b = c.fz * k, y = c.fy * k; c.x += a; c.z += b; c.yaw += y; c.fx -= a; c.fz -= b; c.fy -= y; } else { const a = c.fs * k, b = c.fl * k; c.s = this.norm(c.s + a); c.lat += b; c.fs -= a; c.fl -= b; }
    c.mine = Math.max(0, c.mine - dt); if (this.silence < .6 && (c.old += dt) > 1.5) this.gone = true; // when the host goes silent everyone just drives on
  }
  tidy() { if (!this.gone) return; this.gone = false; this.list = this.list.filter(c => !(c.old > 1.5)); }
  // Take over from a host who left, or hand over to one.
  lead(on) { if (this.led === !on) return; this.led = !on; this.reports.clear(); this.edges = {}; if (on) { this.last = this.list.reduce((m, c) => Math.max(m, c.id), this.last); for (const c of this.list) c.fs = c.fl = c.fx = c.fz = c.fy = 0; } else this.list = []; }
  // The vehicles one friend can see.
  around(x, z, r = SPAN + FADE) { return this.list.filter(c => (c.x - x) ** 2 + (c.z - z) ** 2 < r * r); }
  // A friend's car hit one of ours.
  struck({ id, jx, jz, ox, oz }) { const c = this.list.find(o => o.id === id); if (!c || ![jx, jz, ox, oz].every(Number.isFinite)) return; const top = c.mass * 60, l = Math.hypot(jx, jz), k = l > top ? top / l : 1, h = c.length; this.shove(c, motion(c), jx * k, jz * k, clamp(ox, -h, h), clamp(oz, -h, h), inertia(c)); }

  cruise(c, dt) {
    c.brake += ((c.acc < -.9 || c.v < .3 ? 1 : 0) - c.brake) * Math.min(1, dt * 12);
    c.v = Math.max(0, c.v + c.acc * dt); c.s = this.norm(c.s + c.v * c.side * dt); c.roll += c.v * dt;
    const was = c.lat; let slip = 0;
    if (c.move < 1) {
      c.move = Math.min(1, c.move + dt / (c.heavy ? 5.5 : 3.6) * Math.min(1, c.v / 6)); const t = Math.max(0, c.move), e = t * t * t * (t * (t * 6 - 15) + 10);
      c.shy = 0; const to = c.from + (this.mid(c) - c.from) * e; c.lat = this.led ? c.lat + clamp((to - c.lat) * dt * 9, -3 * dt, 3 * dt) : to; if (c.move >= 1) c.signal = 0; // following another computer: ease in, in case we heard of it late
    } else if (!this.led) { // nobody holds a perfectly straight line, and nobody likes a car right beside them
      const shy = c.shy ?? 0; c.shy = shy + clamp((c.room ?? 0) - shy, -.8 * dt, .8 * dt) * Math.min(1, c.v / 6); c.lat += c.shy - shy + (this.mid(c) + c.shy + Math.sin(c.roll * .012 + c.drift) * .13 - c.lat) * dt * .5;
    }
    if (c.v > .5) slip = Math.atan2(c.lat - was, c.v * dt);
    c.slip = (c.slip ?? 0) + (clamp(slip, -.12, .12) - (c.slip ?? 0)) * Math.min(1, dt * 6); this.pose(c);
  }

  // Knocked off course: slides on its tyres, then the driver steers back into a lane.
  slide(c, dt) {
    const m = c.loose, w = this.world; m.t += dt; const sin = Math.sin(c.yaw), cos = Math.cos(c.yaw); let f = -(m.vx * sin + m.vz * cos), r = m.vx * cos - m.vz * sin; // forwards and to the right
    const q = w.road(c.x, c.z, _r), side = c.side, lat = q.lat * side, head = Math.atan2(-q.dx * side, -q.dz * side), off = wrap(c.yaw - head), grip = 7.5 * dt;
    if (Math.abs(q.lat) < Infinity) { c.s = this.along(q); c.lat = clamp(lat, MEDIAN, RAIL); }
    const awake = m.t > .7, calm = Math.abs(off) < .9; let lane = 0; for (let l = 1; l < this.lanes; l++) if (Math.abs(this.mid(c, l) - lat) < Math.abs(this.mid(c, lane) - lat)) lane = l; c.lane = lane;
    // Braking while startled or facing the wrong way; otherwise back up to a steady pace.
    const target = awake && calm ? Math.min(c.want, 22) : 0, push = target > f ? c.pull * 1.2 : -5; c.brake = push < 0 && Math.abs(f) > .2 ? 1 : 0; const df = clamp(target - f, -Math.abs(push) * dt, Math.abs(push) * dt); f += df; r -= clamp(r, -grip, grip);
    const aim = awake && calm ? clamp(-off * 1.4 + clamp((lat - this.mid(c, lane)) * .12, -.35, .35), -.6, .6) : 0, bend = clamp(aim, -Math.min(.6, 5 / Math.max(f, 1)), Math.min(.6, 5 / Math.max(f, 1))) * Math.min(1, Math.abs(f) / 4);
    m.w += clamp(bend - m.w, -5.5 * dt, 5.5 * dt); c.yaw += m.w * dt; m.vx = -f * sin + r * cos; m.vz = -f * cos - r * sin; c.x += m.vx * dt; c.z += m.vz * dt; c.roll += f * dt; c.v = Math.max(0, f); c.hazard = !calm && m.t > 1.5;
    c.signal = c.hazard ? 2 : 0;
    // Barriers.
    const fs = Math.sin(c.yaw), fc = Math.cos(c.yaw);
    for (let k = 0; k < 4; k++) {
      const a = (k & 1 ? .5 : -.5) * c.width, b = (k & 2 ? .5 : -.5) * c.length, ox = a * fc - b * fs, oz = -a * fs - b * fc, h = w.rail(c.x + ox, c.z + oz, _s, side, true); if (!h.depth) continue;
      c.x += h.nx * h.depth * .5; c.z += h.nz * h.depth * .5; const vx = m.vx + m.w * oz, vz = m.vz - m.w * ox, into = vx * h.nx + vz * h.nz; if (into >= 0) continue;
      const I = inertia(c), arm = oz * h.nx - ox * h.nz, J = -into * 1.1 / (1 / c.mass + arm * arm / I); m.vx += h.nx * J / c.mass; m.vz += h.nz * J / c.mass; m.w += arm * J / I;
    }
    if (Math.abs(q.lat) < RAIL + 1) c.y = q.y + q.lat * q.bank;
    if (awake && Math.abs(off) < .1 && Math.abs(r) < .8 && Math.abs(m.w) < .2 && this.sane(lat)) { c.loose = null; c.hazard = false; c.from = c.lat; c.move = 0; c.slip = -off; c.wait = 6; }
  }

  // The player's car against everyone close, and knocked vehicles against each other.
  contacts(car) {
    const f = car.fwd, me = { x: car.pos.x, z: car.pos.z, yaw: Math.atan2(-f.x, -f.z), hw: car.spec.width / 2, hl: car.spec.length / 2, hull: carHull(car.spec) };
    for (const c of this.list) {
      const reach = (c.length + car.spec.length) / 2 + 1; if ((c.x - me.x) ** 2 + (c.z - me.z) ** 2 < reach * reach && Math.abs(car.pos.y - c.y) < c.height + .6) {
        for (const b of this.bodies(c)) { const h = overlap(me, b); if (h) { this.bump(car, c, h); me.x = car.pos.x; me.z = car.pos.z; } }
      }
      if (c.loose) for (const o of this.list) { if (o === c || o.loose && o.x < c.x) continue; const d = (c.length + o.length) / 2; if ((c.x - o.x) ** 2 + (c.z - o.z) ** 2 > d * d) continue; for (const b of this.bodies(o)) { const h = overlap(box(c), b); if (h) this.knock(c, o, h); } }
    }
  }

  // What there is to run into: one body, or for a semi its cab and its trailer, each where it is drawn on a bend.
  bodies(c) {
    if (!c.rig) return [box(c)];
    return SEMI.map(([name, ahead]) => { const p = this.spot(c.s + ahead * c.side, c.lat * c.side, _p); return { x: p.x, z: p.z, yaw: Math.atan2(-p.dx * c.side, -p.dz * c.side) - (c.slip ?? 0), hw: c.width / 2, hl: name === 'semi' ? 3.6 : 6.6, hull: hull(name) }; });
  }

  // h points from the player to the other vehicle.
  bump(car, c, h) {
    const m = motion(c), I = inertia(c), M = car.spec.mass, IY = car.inertia.y, wy = car.ang.y; let ax = h.x - car.pos.x, az = h.z - car.pos.z, bx = h.x - c.x, bz = h.z - c.z;
    const vx = car.vel.x + wy * az - (m.vx + m.w * bz), vz = car.vel.z - wy * ax - (m.vz - m.w * bx), into = vx * h.nx + vz * h.nz, share = c.mass / (c.mass + M);
    car.pos.x -= h.nx * h.depth * share; car.pos.z -= h.nz * h.depth * share; if (c.loose) { c.x += h.nx * h.depth * (1 - share); c.z += h.nz * h.depth * (1 - share); }
    if (into <= 0) return; if (into < 2.5) { const k = .25 + .3 * into; ax *= k; az *= k; bx *= k; bz *= k; } // a light brush leans on the other car instead of spinning both
    const ra = az * h.nx - ax * h.nz, rb = bz * h.nx - bx * h.nz, inv = 1 / M + ra * ra / IY + 1 / c.mass + rb * rb / I, J = into * 1.15 / inv;
    let tx = vx - into * h.nx, tz = vz - into * h.nz; const l = Math.hypot(tx, tz), F = l > .01 ? Math.min(.22 * J, l * .3 / inv) / l : 0; tx = -tx * F - h.nx * J; tz = -tz * F - h.nz * J; // what the player's car feels
    car.vel.x += tx / M; car.vel.z += tz / M; car.ang.y += (az * tx - ax * tz) / IY; car.hit = Math.max(car.hit, into); this.hit = Math.max(this.hit, into);
    this.shove(c, m, -tx, -tz, bx, bz, I);
    if (this.led) { c.mine = .45; const r = this.reports.get(c.id); if (r) { r.jx -= tx; r.jz -= tz; } else this.reports.set(c.id, { id: c.id, jx: -tx, jz: -tz, ox: bx, oz: bz }); }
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

  // The stretches of road that need traffic: one around each player, joined where they meet.
  stretches() {
    const L = this.length, c = this.seats.map(p => p.s).sort((a, b) => a - b); if (!c.length) return [{ mid: this.at, half: SPAN }];
    const runs = [[c[0], c[0]]]; for (const s of c.slice(1)) { const r = runs.at(-1); if (s - r[1] < 2 * SPAN) r[1] = s; else runs.push([s, s]); }
    if (runs.length > 1 && runs[0][0] + L - runs.at(-1)[1] < 2 * SPAN) { const f = runs.shift(); runs.at(-1)[1] = f[1] + L; }
    return runs.map(([a, b]) => ({ mid: (a + b) / 2, half: (b - a) / 2 + SPAN }));
  }

  // Keeps every lane near the players filled to the chosen amount, adding and removing vehicles out of sight.
  populate() {
    const spans = this.spans = this.stretches(); if (this.amount <= 0) { this.list = this.list.filter(c => this.seats.some(p => Math.abs(this.far(c.s - p.s)) < 260)); return; }
    this.list = this.list.filter(c => spans.some(p => { const d = Math.abs(this.far(c.s - p.mid)); return d < p.half + FADE; }) && !(c.hazard && this.seats.every(p => Math.abs(this.far(c.s - p.s)) > 160)));
    spans.forEach((p, i) => this.fill(p, p.key ?? i, this.spacing(p)));
  }
  fill({ mid, half }, n, every) {
    const rel = s => this.away(s, mid), clear = (side, r) => this.hidden(mid + r) && !this.seats.some(p => p.side === side && Math.abs(this.far(p.s - mid) - r) < 55);
    for (const side of [1, -1]) for (let lane = 0; lane < this.lanes; lane++) {
      let lo = 1e9, hi = -1e9; for (const c of this.list) if (c.side === side && (c.lane === lane || Math.abs(c.lat - this.mid(c, lane)) < 2.4)) { const r = rel(c.s); if (Math.abs(r) > half + FADE) continue; lo = Math.min(lo, r - c.length / 2); hi = Math.max(hi, r + c.length / 2); }
      const e = this.edges[`${n}/${lane + side * 4}`] ??= [this.space(every), this.space(every)];
      if (hi < lo) { // an empty lane: fill it from one end to the other, leaving room around the players
        for (let r = -half + this.space(every) * this.rnd(); r < half; r += this.space(every) + 12) if (clear(side, r)) this.add(side, lane, mid + r); continue;
      }
      while (hi + e[1] < half) { const r = hi + e[1] + 11; if (clear(side, r)) { const c = this.add(side, lane, mid + r); if (!c) break; this.match(c); hi += e[1] + 11 + c.length / 2; } else hi += e[1] + 14; e[1] = this.space(every); }
      while (lo - e[0] > -half) { const r = lo - e[0] - 11; if (clear(side, r)) { const c = this.add(side, lane, mid + r); if (!c) break; this.match(c); lo -= e[0] + 11 + c.length / 2; } else lo -= e[0] + 14; e[0] = this.space(every); }
    }
  }
  match(c) { for (const o of this.list) if (o !== c && o.side === c.side && Math.abs(this.far(o.s - c.s)) < 90 && o.lane === c.lane) c.v = Math.min(c.v, o.v + 2); }
  space(mean) { return Math.max(14, -Math.log(1 - this.rnd() * .95) * (mean - 14)); } // bunches and gaps, like real traffic
}

const inertia = c => c.mass / 12 * (c.length ** 2 + c.width ** 2) * 1.05, wrap = a => Math.atan2(Math.sin(a), Math.cos(a));
const motion = c => c.loose ?? { vx: -Math.sin(c.yaw) * c.v, vz: -Math.cos(c.yaw) * c.v, w: 0, t: 0 };
const box = c => ({ x: c.x, z: c.z, yaw: c.yaw, hw: c.width / 2, hl: c.length / 2, hull: hull(c.kind) });
const corners = b => { const s = Math.sin(b.yaw), c = Math.cos(b.yaw); return [[-1, -1], [1, -1], [1, 1], [-1, 1]].map(([i, j]) => [b.x + i * b.hw * c + j * b.hl * s, b.z - i * b.hw * s + j * b.hl * c]); };

// Whether two vehicles on the ground overlap: how deep, which way (from a to b) and where they touch.
// Each is a plain box, or an outline (`hull`) that follows its rounded corners.
export function overlap(a, b) {
  const reach = Math.hypot(a.hw, a.hl) + Math.hypot(b.hw, b.hl) + 1; if ((a.x - b.x) ** 2 + (a.z - b.z) ** 2 > reach * reach) return null;
  const P = outline(a), Q = outline(b); let depth = 1e9, nx = 0, nz = 0;
  for (const O of [P, Q]) for (let i = 0; i < O.length; i++) {
    const p = O[i], q = O[(i + 1) % O.length]; let x = q[1] - p[1], z = p[0] - q[0]; const l = Math.hypot(x, z); if (l < 1e-4) continue; x /= l; z /= l;
    let a0 = 1e9, a1 = -1e9, b0 = 1e9, b1 = -1e9; for (const [u, v] of P) { const d = u * x + v * z; if (d < a0) a0 = d; if (d > a1) a1 = d; } for (const [u, v] of Q) { const d = u * x + v * z; if (d < b0) b0 = d; if (d > b1) b1 = d; }
    const on = a1 - b0, back = b1 - a0; if (on <= 0 || back <= 0) return null; if (on < depth) { depth = on; nx = x; nz = z; } if (back < depth) { depth = back; nx = -x; nz = -z; }
  }
  // They touch where a reaches furthest towards b and b towards a, averaged over whatever lies flat against the other.
  let x = 0, z = 0, n = 0; for (const [p, q] of [[P, Q], [Q, P]]) for (const [u, v] of p) if (within(q, u, v)) { x += u; z += v; n++; }
  if (!n) for (const [O, s] of [[P, 1], [Q, -1]]) { let best = -1e9, at; for (const p of O) { const d = (p[0] * nx + p[1] * nz) * s; if (d > best) { best = d; at = p; } } x += at[0]; z += at[1]; n++; }
  return { depth, nx, nz, x: x / n, z: z / n };
}
const outline = b => { if (!b.hull) return corners(b); const s = Math.sin(b.yaw), c = Math.cos(b.yaw); return b.hull.map(([u, v]) => [b.x + u * c + v * s, b.z - u * s + v * c]); };
const within = (O, x, z) => { let side = 0; for (let i = 0; i < O.length; i++) { const p = O[i], q = O[(i + 1) % O.length], d = (q[0] - p[0]) * (z - p[1]) - (q[1] - p[1]) * (x - p[0]); if (Math.abs(d) < .01) continue; if (side && d * side < 0) return false; side = d; } return true; };
const _p = {}, _q = {}, _r = {}, _s = {}, _w = {};
