// The chase as a whole: which police cars there are, what they know between them, who does what, and how it ends. Pure numbers: patrol.js puts it on the screen.
//
//   patrol   one police car drives along with the traffic and looks for someone driving far too fast
//   seen     someone has the player in sight; what one sees, all know (they have radios)
//   search   nobody does; they look where the player may have gone
//   lost, caught   it is over
//
// Every police car is a Vehicle driven by a Driver. Nothing here moves one in any other way once it is on the road. A car joins out of the player's sight,
// at the speed of the road, and one that has fallen hopelessly far behind drops out; how many may join in all is part of the level.
import { horsepower } from '../cars.js';
import { MPH, topSpeed } from '../rating.js';
import { STEP, Vehicle } from '../vehicle.js';
import { overlap } from '../traffic.js';
import { carHull } from '../shapes.js';
import { policeSpec } from './cars.js';
import { Driver } from './driver.js';
import { LEVELS } from './levels.js';
import { Roads } from './roads.js';
import { clearLine, sees } from './sight.js';
import { touch } from './touch.js';

const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), HAND = 1 / 60, THINK = .1, NEAR = 90; // seconds between moves of the wheel, and between decisions; metres from which a police car takes up its place around the player

// The police car for this chase. It keeps its own weight, size, drive and manners; how much power it has for its weight, how well its tyres hold and how fast it can go follow the player's car,
// as the level and the car itself say: whoever tunes their car meets faster police, and whoever drives a slow one meets slower ones.
export function dispatch(base, player, tune, level) {
  const best = s => (s.tires ? Math.min(s.tires[0].lat * s.tires[0].outer, s.tires[1].lat * s.tires[1].outer) : 1) * s.grip, s = { ...base }, edge = base.edge ?? { power: 1, tires: 1 }, power = tune?.power ?? 1, ton = horsepower(player) * power / player.mass;
  s.torque *= clamp(ton * level.power * edge.power * s.mass / horsepower(s), .15, 14); s.grip = clamp(best(player) * (tune?.grip ?? 1) * level.tires * edge.tires, .9, 2.4); s.tires = undefined; s.bite = Math.max(base.bite ?? 0, player.bite ?? 0);
  s.brake = Math.max(s.brake, player.brake * level.tires * edge.tires); s.downforce = Math.max(s.downforce, player.downforce * level.tires * edge.tires); s.rearDownforce = player.rearDownforce ?? 0;
  // As fast as the player's car and a little more: the air holds it back just that much. Its gears are long enough for that, and for the extra power it gets when it has fallen behind.
  const top = topSpeed(player) / MPH * Math.cbrt(power) * level.top; s.dragArea = clamp(horsepower(s) * 745.7 * .94 / (.6 * top ** 3), .15, 6);
  const long = s.redline * .97 * Math.PI / 30 * s.wheelRadius / (top * 1.12 * s.gears.at(-1) * s.final), n = s.gears.length - 1; if (long < 1) s.gears = s.gears.map((g, i) => g * long ** (i / n));
  for (let k = 0; k < 2; k++) s.dragArea = clamp(s.dragArea * (topSpeed(s) / MPH / top) ** 3, .15, 6); return s; // the tyres' rolling takes its share too
}

export class Chase {
  // `tell` hears of what happens: tell('seen'), tell('call'), tell('lost') and so on.
  constructor(world, traffic, { level = 'medium', rnd = Math.random, tell = () => {}, reach = () => 1 } = {}) {
    Object.assign(this, { world, traffic, rnd, tell, reach, units: [], state: 'off', time: 0, wait: 0, hand: 0, bank: 0, trail: [], ideas: [], calls: 0, next: 0, hold: 0, unseen: 0, past: [], made: 0, first: 0, log: { hits: 0, touches: 0, worst: 0 } }); this.setLevel(level); this.roads = new Roads(world); this.at = {}; this.know = null; this._i = {};
  }
  setLevel(name) { this.level = name; this.skill = LEVELS[name] ?? LEVELS.medium; for (const u of this.units) u.driver.skill = this.skill; }
  get active() { return this.state === 'seen' || this.state === 'search'; }
  get cars() { return this._cars ??= this.units.map(u => u.car); }

  // One car more. `place` is { strip, i, way, lat, v }.
  join(player, place) {
    const { fleet } = this.skill, kind = fleet[(this.active ? this.made - this.first : 0) % fleet.length], spec = dispatch(policeSpec(kind), player.spec, player.tune, this.skill), car = new Vehicle(spec, this.world, { ...player.tune, grip: 1, power: 1, steering: 1, drift: 1, stiffness: 1, realism: .5, snap: .4 }), p = this.world.pts[place.i], d = this.world.dir[place.i], lat = place.lat;
    car.launch({ x: p.x - d.z * lat, z: p.z + d.x * lat, yaw: Math.atan2(-d.x * place.way, -d.z * place.way) }, place.v); car.step({ steer: 0, throttle: 0, brake: 0, handbrake: false }); car.heard = true; car.hit = 0;
    const u = { id: ++this.made, kind, car, driver: new Driver(car, this.roads, this.skill, this.rnd), job: 'chase', mood: 0, sees: false, seen: this.time, far: 0, side: 1, plan: null, siren: this.active, near: 1e9 }; u.driver.goal.choose = (m, e, strip, way) => this.rnd() < .3 ? e === m.a ? m.b.out ?? 0 : this.rnd() < .5 ? 1 : -1 : 0; this.units.push(u); this._cars = null;
    // No faster than the road allows right there.
    u.driver.goal.cap = place.v; u.driver.goal.way = place.way; u.driver.plan([]); const most = u.driver.v[u.driver.on.i ?? 0] * .92; if (most > 4 && most < place.v) { car.launch({ x: p.x - d.z * lat, z: p.z + d.x * lat, yaw: Math.atan2(-d.x * place.way, -d.z * place.way) }, most); car.step({ steer: 0, throttle: 0, brake: 0, handbrake: false }); }
    this.traffic.clear?.(car.pos.x, car.pos.z, 9); return u;
  }
  leave(u) { this.units.splice(this.units.indexOf(u), 1); this._cars = null; }
  clear() { this.units.length = 0; this._cars = null; this.ideas.length = 0; this.trail.length = 0; this.know = null; this.state = 'off'; }

  // A free place on the road some way from the player: `metres` along the road ahead (or behind, below 0), out of sight if there is one.
  spotFor(player, from, to, hidden = true) {
    const { roads, world, traffic } = this, a = this.roads.spot(player.pos.x, player.pos.z, {}); if (a.i < 0) return null; const way = roads.heading(a, player.vel.x + player.fwd.x, player.vel.z + player.fwd.z); let any = null;
    for (let k = 0; k < 24; k++) {
      const m = from + (to - from) * k / 23, i = world.step(a.i, Math.round(m / roads.gap) * way), p = world.pts[i], d = world.dir[i], strip = a.strip, legal = roads.highway ? roads.strips[strip].side : way, lat = roads.lane(strip, i, legal, 3.2 + 3.6 * Math.floor(this.rnd() * 3)) * legal, x = p.x - d.z * lat, z = p.z + d.x * lat; if (Math.hypot(x - player.pos.x, z - player.pos.z) < Math.min(120, Math.abs(m) * .5) || roads.strips[strip].loop === false && (i <= roads.strips[strip].from + 8 || i >= roads.strips[strip].from + roads.strips[strip].n - 9)) continue;
      if (traffic.list.some(c => Math.hypot(c.x - x, c.z - z) < 5 + c.length) || this.units.some(u => Math.hypot(u.car.pos.x - x, u.car.pos.z - z) < 25)) continue; const spot = { strip, i, way: legal, lat, v: 24 }; any ??= spot; if (!hidden || !clearLine(world, player.pos.x, player.pos.y + 1.2, player.pos.z, x, p.y + 1, z)) return spot;
    } return any;
  }

  // The chase begins now, with one police car coming up behind.
  begin(player) {
    if (this.active) return; if (this.state !== 'patrol' || !this.units.some(u => u.near < 260)) { this.units.length = 0; this._cars = null; const v = player.vel.length(), p = this.spotFor(player, ...(this.skill.ram ? [-60, -160] : [-110, -260]), false) ?? this.spotFor(player, 160, 420); if (!p) return; const way = this.roads.heading(this.roads.spot(player.pos.x, player.pos.z, {}), player.vel.x + player.fwd.x, player.vel.z + player.fwd.z); if (p.way === way) p.v = clamp(v, 15, this.skill.arrive); this.join(player, p); }
    this.first = this.made - 1; this.enter('seen'); this.calls = this.skill.calls - 1; this.next = this.skill.first; this.unseen = 0; this.hold = 0; this.trail.length = 0; this.look(player, true);
  }
  patrol(player) { this.units.length = 0; this._cars = null; const p = this.spotFor(player, 380, 1000) ?? this.spotFor(player, -300, -900); if (p) this.join(player, p); this.enter('patrol'); }
  enter(state) { if (this.state === state) return; this.state = state; this.since = this.time; for (const u of this.units) u.siren = this.active && !u.out; this.tell(state, this); }
  end(state) { this.enter(state); this.ideas.length = 0; }

  // One physics step of everything that is police. Returns how hard the player was hit.
  step(dt, player) {
    if (this.state === 'off') return 0; this.time += dt; let hit = 0;
    if ((this.hand -= dt) <= 0) { this.hand += HAND; if (this.hand < 0) this.hand = 0; if ((this.wait -= HAND) <= 0) { this.wait += THINK; this.think(player); } this.crowd(player); for (const u of this.units) u.driver.drive(HAND, this.people); }
    for (const u of this.units) { const c = u.car; if (dt > 0) c.step(u.driver.state, dt); u.touched = Math.max(0, (u.touched ?? 0) - dt); this.crash(u, 'wall'); this.cars_(u); }
    for (let i = 0; i < this.units.length; i++) { const u = this.units[i], h = touch(player, u.car); if (h) { hit = Math.max(hit, h); u.knock = Math.max(u.knock ?? 0, h); u.car.hit = 0; if (!u.touched) this.log.touches++; u.touched = 1; if (this.state === 'patrol' && h > 1) this.provoked = true; } for (let j = i + 1; j < this.units.length; j++) { touch(u.car, this.units[j].car); u.car.hit = this.units[j].car.hit = 0; } } return hit;
  }
  // A police car against the other cars on the road.
  cars_(u) {
    const car = u.car, f = car.fwd, t = this.traffic; let me = null; for (const c of t.list) { const reach = (c.length + car.spec.length) / 2 + 1; if ((c.x - car.pos.x) ** 2 + (c.z - car.pos.z) ** 2 > reach * reach || Math.abs(car.pos.y - c.y) > c.height + .6) continue;
      me ??= { x: car.pos.x, z: car.pos.z, yaw: Math.atan2(-f.x, -f.z), hw: car.spec.width / 2, hl: car.spec.length / 2, hull: carHull(car.spec) }; for (const b of t.bodies(c)) { const h = overlap(me, b), was = t.hit; if (h) { t.bump(car, c, h); t.hit = was; me.x = car.pos.x; me.z = car.pos.z; } } }
    this.crash(u, 'car');
  }
  crash(u, what) { const h = u.car.hit; u.car.hit = 0; if (!h) return; u.knock = Math.max(u.knock ?? 0, h); this.log.worst = Math.max(this.log.worst, h); if (h > 2 && !(u.hurt > this.time)) { this.log.hits++; u.hurt = this.time + 1; this.onCrash?.(u, what, h); } if (h > this.skill.wreck && this.active && !u.out) { u.out = true; u.job = 'out'; u.siren = false; this.log.wrecks = (this.log.wrecks ?? 0) + 1; this.next = Math.min(this.next, 4); this.tell('wreck', this); } }

  // Everyone on the road, as the drivers see them.
  crowd(player) {
    const out = this.people ??= [], pool = this._pool ??= []; let n = 0; const put = (x, y, z, vx, vz, fx, fz, length, width, who) => { const o = pool[n] ??= {}; o.x = x; o.y = y; o.z = z; o.vx = vx; o.vz = vz; o.fx = fx; o.fz = fz; o.length = length; o.width = width; o.who = who; o.soft = false; o.blink = 0; out[n++] = o; return o; };
    for (const c of this.traffic.list) { const fx = -Math.sin(c.yaw), fz = -Math.cos(c.yaw), m = c.loose; put(c.x, c.y, c.z, m ? m.vx : fx * c.v, m ? m.vz : fz * c.v, fx, fz, c.length, c.width, null).blink = c.move < .1 && !m ? Math.sign(c.signal) : 0; }
    for (const u of this.units) { const c = u.car; put(c.pos.x, c.pos.y, c.pos.z, c.vel.x, c.vel.z, c.fwd.x, c.fwd.z, c.spec.length, c.spec.width, c); } const p = this.mark = put(player.pos.x, player.pos.y, player.pos.z, player.vel.x, player.vel.z, player.fwd.x, player.fwd.z, player.spec.length, player.spec.width, player); p.soft = this.active; out.length = n; this.solid = p; return out;
  }

  // What the police know: where the player was a moment ago, carried on to now. What changed since is missed until it is seen.
  look(player, sure) {
    const { world, skill, past } = this, reach = this.reach(player); past.push({ t: this.time, x: player.pos.x, y: player.pos.y, z: player.pos.z, vx: player.vel.x, vz: player.vel.z, fx: player.fwd.x, fz: player.fwd.z, turn: player.ang.y }); while (past.length > 1 && past[1].t <= this.time - skill.react) past.shift();
    let any = !!sure; for (const u of this.units) { u.near = Math.hypot(player.pos.x - u.car.pos.x, player.pos.z - u.car.pos.z); u.sees = !u.out && sees(world, u.car, skill, player.pos.x, player.pos.y, player.pos.z, reach); if (u.sees) { u.seen = this.time; any = true; } }
    if (any && (this.active || sure)) { const p = past[0], late = Math.min(this.time - p.t, skill.react + .05), k = this.know ??= { spot: {} }; k.t = this.time; k.vx = p.vx; k.vz = p.vz; k.v = Math.hypot(p.vx, p.vz); k.fx = p.fx; k.fz = p.fz; k.x = p.x + p.vx * late; k.y = p.y; k.z = p.z + p.vz * late; this.roads.spot(k.x, k.z, k.spot); if (k.spot.i >= 0) k.way = this.roads.heading(k.spot, k.v > 2 ? k.vx : k.fx, k.v > 2 ? k.vz : k.fz);
      const T = this.trail, l = T.at(-1); if (!l || Math.hypot(l.x - k.x, l.z - k.z) > 3.5) { if (l && Math.hypot(l.x - k.x, l.z - k.z) > 120) T.length = 0; T.push({ x: k.x, z: k.z }); if (T.length > 500) T.splice(0, 100); } } return any;
  }

  think(player) {
    const { skill, units } = this, any = this.look(player);
    if (this.state === 'patrol') {
      const limit = this.roads.highway ? 40 : 29; for (const u of units) { this.cruise(u, this.roads.highway ? 30 : 19); if (u.sees && u.near < 170 && player.vel.length() > limit) u.mood += THINK; else u.mood = Math.max(0, u.mood - THINK * .5); }
      if (this.provoked || units.some(u => u.mood > .6 + skill.react)) { this.provoked = false; this.begin(player); return; } const u = units[0]; if (!u || u.near > 1500 || u.near > 260 && !u.sees && this.time - u.seen > 45) this.patrol(player); return;
    }
    if (this.state === 'lost' || this.state === 'caught') {
      // It is over: they drive on, or stay with the car they caught until it leaves. Once they are out of the way, a new patrol comes along if there is to be one.
      const over = this.time - this.since; for (const u of [...units]) { u.siren = this.state === 'caught' && over < 6 && !u.out; if (u.out) u.driver.goal.cap = 0; else if (this.state === 'lost' || over > 12) this.cruise(u, this.roads.highway ? 28 : 18); else this.halt(u); if (over > 5 && u.near > 260 && !clearLine(this.world, player.pos.x, player.pos.y + 1.2, player.pos.z, u.car.pos.x, u.car.pos.y + .5, u.car.pos.z) || u.near > 600) this.leave(u); }
      if (this.roam && over > 25 && (!units.length || over > 70)) this.patrol(player); return;
    }
    this.unseen = any ? 0 : this.unseen + THINK; if (any && this.state === 'search') this.enter('seen'); else if (!any && this.state === 'seen' && this.unseen > .8 + skill.guess * .5) { this.enter('search'); this.imagine(); }
    // Held: hardly moving, with a police car right there.
    const v = player.vel.length(), close = units.some(u => !u.out && (u.near < 13 && u.car.vel.length() < 9 || v < .6 && u.near < 25 && u.car.vel.length() < .6)); /* the second: other cars wait between them on a narrow road, and the officer walks over */ this.hold = v < 2.6 && close ? this.hold + THINK : Math.max(0, this.hold - THINK * (v > 6 ? 4 : .7)); if (this.hold >= skill.hold) { this.end('caught'); return; }
    if (this.unseen > skill.giveUp) { this.end('lost'); return; }
    // Calling for more, and letting go of those who are out of it.
    this.next -= THINK; for (const u of [...units]) { u.far = u.near > (u.out ? 160 : skill.sight * 1.15) && !u.sees ? u.far + THINK : 0; if (u.far > (u.out ? 2 : 8) && (u.out || units.length > 1 || this.calls > 0)) { this.leave(u); if (!u.out) this.next = Math.min(this.next, 6); } } const fit = units.filter(u => !u.out); if (!fit.length && !this.calls) { this.end('lost'); return; }
    if (this.calls > 0 && fit.length < skill.cars && units.length < 6 && this.next <= 0 && (this.state === 'seen' || !fit.length && this.unseen < 12)) { const front = skill.ahead && !fit.some(u => u.job === 'front'), p = front && this.spotFor(player, 330, 800) || this.spotFor(player, ...(skill.ram ? [-130, -400] : [-240, -520])); this.next = 2; if (p) { const w = this.know?.way ?? 1; if (p.way === w) p.v = front ? this.roads.highway ? skill.ram ? clamp(v * .7, 30, 70) : 30 : 17 : clamp(v * (skill.ram ? 1.05 : 1), 15, skill.arrive - 5); const u = this.join(player, p); u.ahead = front; u.siren = !front; this.calls--; this.next = skill.join; this.tell('call', this); } }
    if (this.roads.highway) this.makeWay(); if (this.state === 'search') this.seek(); else { this.jobs(); for (const u of fit) { u.car.tune.power = 1 + skill.lift * clamp((u.near - skill.lag * .375) / (skill.lag * .625), 0, 1); this.pursue(u, player); } } for (const u of units) if (u.out) { const g = u.driver.goal; g.to = null; g.trail = null; g.cap = 0; g.r = null; g.skip = null; g.back = 0; } // a wreck rolls to a stop
  }

  // Traffic in front of a siren moves over, by the drivers' own rule for changing lanes: only into a gap that is there.
  makeWay() {
    const t = this.traffic; if (t.led || !t.near) return; for (const u of this.units) { const h = u.driver.here; if (u.out || !u.siren || u.car.vel.length() < 15 || !(h.i >= 0)) continue; const side = h.lat < 0 ? -1 : 1, s = t.along(h), lat = Math.abs(h.lat);
      for (const c of t.near[side > 0 ? 1 : 0]) { if (c.player || c.loose || c.move < 1 || c.moved > this.time) continue; const d = t.far(c.s - s) * side; if (d < 14 || d > 95 || Math.abs(c.lat - lat) > 1.9) continue;
        for (const l of [c.lane + 1, c.lane - 1]) { if (l < 0 || l >= t.lanes || l === 0 && c.slow) continue; const a = t.next(c, t.mid(c, l), 1), b = t.next(c, t.mid(c, l), -1); if (a && a.gap < 5 + c.v * .3 || b && b.gap < 6 + b.v * .3 + Math.max(0, b.v - c.v) * 2.4) continue; c.signal = l < c.lane ? -1 : 1; c.lane = l; c.from = c.lat; c.move = -.18; c.wait = 6; c.moved = this.time + 4; break; } } }
  }

  cruise(u, v) { const g = u.driver.goal; g.back = 0; g.to = null; g.trail = null; g.cap = v; g.r = null; g.skip = null; const h = u.driver.here; g.way = this.roads.highway && h.strip >= 0 ? this.roads.strips[h.strip].side : undefined; u.driver.calm = true; }
  halt(u) { const g = u.driver.goal; if (u.near > 14) { this.pursue(u, null); g.cap = Math.min(g.cap, Math.sqrt(Math.max(0, u.near - 10) * 6)); } else g.cap = 0; }

  // Who does what. One gets in front and slows down; one goes to each side; whoever is left stays behind, without touching: a push from there only helps the player along.
  jobs() {
    const { skill, know } = this, units = this.units.filter(u => !u.out); const k = know.spot; for (const u of units) { const h = u.driver.here; u.along = k.i >= 0 && h.strip === k.strip ? this.short(k.strip, h.i + (h.t ?? 0), k.i + (k.t ?? 0)) * know.way : u.near; } // metres behind the player, below 0 in front
    const list = [...units].sort((a, b) => a.along - b.along), back = [...list].reverse(); let front = null;
    if (skill.block) front = back.find(u => u.along < -4 && u.along > -70) // the closest of those in front: one that waits far down the road stops nobody yet
      ?? list.find(u => u.job === 'front' && u.along < 45 && u.near < 55) // still on its way past
      ?? list.find(u => u.along < 40 && u.near < 50) // nobody is: the first one goes past them, even when it is alone
      ?? back.find(u => u.along < -4) ?? null;
    const off = u => Math.abs(u.along - 9) + (u.job === 'tail' ? -6 : 0), rest = list.filter(u => u !== front && u.along > -30), tail = rest.length >= (know.v < 4 ? 2 : 3) ? rest.reduce((a, b) => off(b) < off(a) ? b : a) : null; // one on each side before anyone stays behind, unless they stand and could back out
    const far = u => u.near - (u.job === 'beside' ? 5 : 0), sides = units.filter(u => u !== front && u !== tail).sort((a, b) => far(a) - far(b)).slice(0, 2);
    for (const u of units) { const job = u === front ? 'front' : skill.beside && sides.includes(u) ? 'beside' : 'tail'; if (job !== u.job) { u.job = job; u.plan = null; } }
  }
  short(strip, i, j) { const s = this.roads.strips[strip]; let d = j - i; if (s.loop) { d = ((d % s.n) + s.n) % s.n; if (d > s.n / 2) d -= s.n; } return d * this.roads.gap; }

  // After the player, and into place around them.
  pursue(u, player) {
    const { skill, know, roads } = this, d = u.driver, g = d.goal, h = d.here, k = know.spot; d.calm = false; u.siren = u.siren || u.near < 220; g.cap = 1e3; g.r = null; g.pull = 0; g.skip = null; g.back = 0; g.way = undefined; g.trail = null; g.to = k.on ? k : null; g.toWay = know.way;
    if (!k.on) { this.track(u); if (!g.trail) { g.to = k.i >= 0 ? k : null; } g.cap = clamp(know.v + 4 + (u.near - 14) * .35, 2.5, 60); return; }
    if (!skill.wrongWay && roads.highway && roads.strips[k.strip].side !== know.way) { g.to = null; g.way = roads.strips[h.strip]?.side ?? 1; g.cap = 24; return; } // not against the traffic
    if (h.strip !== k.strip || !(h.i >= 0)) { if (u.near < 26) g.cap = Math.max(8, know.v + 3); return; }
    // In front of someone who is coming: there is no need to turn round, only to be in the right place when they arrive.
    if (know.v > 5 && (u.along < -4 || u.along < 25 && u.near < 40)) { g.to = null; g.way = know.way; }
    if (know.v < 3 && u.along < -9 && u.near < 60 && u.car.speed < 2 && Math.abs(d.turned ?? 9) < .7) { const way = d.route.way[d.on.i] || 1; g.to = null; g.way = way; g.r = k.lat * way; g.pull = .05; g.cap = 0; g.back = -u.along - 6; return; } // they have stopped behind: back up to them
    if (know.v < 8 && u.near < 26 && Math.abs(d.turned ?? 0) < 1.2) { g.to = null; g.way = d.route.way[d.on.i] || undefined; }
    const mine = d.on, way = d.route.way[mine.i] || 1, vt = know.vx * mine.dx + know.vz * mine.dz, ahead = this.short(k.strip, h.i + (h.t ?? 0), k.i + (k.t ?? 0)) * way, drift = -know.vx * mine.dz + know.vz * mine.dx, keep = u.car.spec.width / 2 + .35 + skill.margin * .5, aim = k.lat * way + (u.job === 'front' ? clamp(drift * .45, -2.5, 2.5) - (this.units.find(o => o.job === 'beside' && !o.out && o.near < 12)?.side ?? 0) * .7 : u.job === 'beside' ? clamp(drift * .25, -1.5, 1.5) : 0), tr = u.job === 'front' ? clamp(aim, roads.lo(k.strip, k.i, way) + keep, roads.hi(k.strip, k.i, way) - keep) : aim, v = u.car.vel.length(); // where they will be in a moment; and the one in front leans towards the side nobody guards, as far as there is road: whoever hugs the barrier is not to be let through because of that
    if (know.v > 5 && vt > -3 && ahead < -14 && u.job !== 'front') { g.cap = clamp(know.v * (ahead < -40 ? .5 : .8), 3, 60); g.r = tr + (u.side < 0 ? -3 : 3); g.pull = .03; return; } // further down the road than it is needed: it lets them come
    if (Math.abs(ahead) > NEAR && vt > -3 && u.job !== 'front') return; // from further away it only has to get here
    if (vt < -5 && ahead > 0) { g.cap = clamp(ahead * .28 - 2, 7, 60); if (skill.block && ahead < 70) { g.r = tr; g.pull = .05; } return; } // it comes the other way: slow down in its path, ready to turn round
    const wide = (u.car.spec.width + player?.spec.width || 3.8) / 2, long = (u.car.spec.length + player?.spec.length || 9.6) / 2;
    if (know.v < (skill.block ? 8 : 5) && vt > -3) { const pin = skill.block && u.near < 14, off = u.job === 'front' ? pin ? -long - .3 : -7 : u.job === 'beside' ? 0 : pin ? long + .7 : 7.5; if (pin && u.job === 'front' && ahead < -3.8 && ahead > -9 && Math.abs(d.on.r - tr) < 1.9) { u.press = Math.max(0, Math.min(know.v, u.press ?? know.v) - THINK * 3); g.r = tr; g.pull = .3; g.cap = u.press; return; } if (u.job === 'front' && ahead > -2 || u.job === 'beside') { g.r = tr + this.room(u, k, way, tr, wide) * (u.job === 'front' ? .3 : pin ? wide + .1 : wide + .7); g.pull = .12; } else if (u.job === 'front') { g.r = tr; g.pull = .2; } g.cap = Math.abs(ahead) < 60 ? clamp(Math.max(0, vt) * (ahead - off > -1 ? 1 : .3) + Math.sqrt(Math.max(0, ahead - off) * 5), ahead - off > .6 ? 1.6 : 0, 60) : 1e3; return; } // it stands: stop around it, the one behind a little short of it
    if (u.job === 'tail') { const want = long + 1.6 + vt * (skill.ram ? .06 : .1); g.cap = Math.max(3, vt + (ahead - want) * (ahead > want ? .55 : 1.6)); if (ahead < 40) { const o = this.units.find(o => o.job === 'beside' && !o.out && o.near < 30); g.r = tr - (o ? o.side * .9 : 0); g.pull = .012; } return; }
    if (u.job === 'front') this.wait_(u, ahead, tr); else this.flank(u, ahead, tr, vt, wide, k, way, v);
    if (ahead > long - .6 && Math.abs(mine.r - tr) < wide + .15) g.cap = Math.min(g.cap, Math.max(0, vt + (ahead - long - 1.4 - vt * .05) * 1.3)); // right behind them on its way past: first aside, then faster, never into their back
  }
  // The side of the player with more room, kept as long as there is any.
  room(u, k, way, tr, wide) { const lo = this.roads.lo(k.strip, k.i, way), hi = this.roads.hi(k.strip, k.i, way), l = tr - lo, r = hi - tr, need = wide + 1.6;
    if (u.job === 'beside' && (u.side < 0 ? r : l) > need && this.units.some(o => o !== u && !o.out && o.job === 'beside' && o.side === u.side && o.near < u.near)) return u.side = -u.side; // one on each side
    if (u.side < 0 ? l > need : r > need) return u.side; return u.side = l > r ? -1 : 1; }
  // Alongside; and from there, if it knows how, a push at the rear quarter that turns the car round.
  flank(u, ahead, tr, vt, wide, k, way, v) {
    const { skill } = this, g = u.driver.goal, side = this.room(u, k, way, tr, wide), at = skill.nudge ? 3 : 1; let gap = wide + .75; const calm = Math.abs(u.driver.sharp(u.driver.on.s, u.driver.on.s + 60)) < 1 / 160, off = u.driver.on.r - tr;
    if (u.plan === 'push') { u.left -= THINK; gap = .5; g.skip = this.mark; if (u.left <= 0 || ahead > 7 || ahead < -1) { u.plan = 'rest'; u.left = skill.ram ? skill.rest : 5 + this.rnd() * 4; } } else if (u.plan === 'rest') { if ((u.left -= THINK) <= 0) u.plan = null; }
    else if (skill.nudge && calm && v > 14 && v < 95 && ahead > 1.4 && ahead < 4.6 && Math.abs(Math.abs(off) - wide - .7) < .8 && Math.abs(v - vt) < 5) { u.ready = (u.ready ?? 0) + THINK; if (u.ready > (skill.ram ? .15 : .5)) { u.plan = 'push'; u.left = 1.3; u.ready = 0; } } else u.ready = 0;
    g.r = tr + side * gap; g.pull = u.plan === 'push' ? .5 : ahead < 45 ? .05 : .01; g.cap = Math.max(4, vt + (ahead - at) * (ahead > at ? .5 : 1.1) + (u.plan === 'push' ? 1.5 + skill.ram * .3 : 0));
  }
  // In front: lets the player come, then sits in their way and slows down bit by bit.
  wait_(u, ahead, tr) { const { know, skill } = this, g = u.driver.goal, back = -ahead; g.r = tr; g.pull = back < 32 ? .2 : back < 60 ? .05 : .01; const by = u.driver.on.r - tr; if (ahead > (Math.abs(by) < 1.7 ? -4 : -5.5)) { g.r = Math.abs(by) < 2.4 && ahead < -4 ? tr : tr + (by < 0 ? -2.8 : 2.8); g.cap = know.v + 7 + skill.ram; return; }
    if (back < 11.5 && Math.abs(by) < 1.7) { u.press = Math.max(0, Math.min(know.v + 1, u.press ?? know.v) - THINK * skill.slow); g.skip = this.mark; g.pull = .3; g.cap = u.press; return; } u.press = undefined; // right in front of them: slower and slower, whether they like it or not
    u.slow = back < 28 ? (u.slow ?? 0) + THINK * 1.6 : Math.max(0, (u.slow ?? 0) - THINK * 3); g.cap = back > 70 ? clamp(know.v * (know.v > 30 ? .65 : .45), 2, 75) : clamp(know.v - (back - 11) * (back > 11 ? Math.min(.3, know.v * .008) : 1.4) - Math.min(u.slow, know.v * .5), 1.5, 80); }

  // Where there is no road: along the way the player went.
  track(u) { const T = this.trail; let best = 16 * 16, b = -1; for (let i = 0; i < T.length - 1; i++) { const d = (T[i].x - u.car.pos.x) ** 2 + (T[i].z - u.car.pos.z) ** 2; if (d <= best) { best = d; b = i; } } if (b >= 0) { u.driver.goal.trail = T; u.driver.goal.from = Math.max(0, b - 1); } }

  // Searching. An idea is a place where the player may be by now, and how likely that is.
  imagine() {
    const { ideas, know, skill, roads } = this; ideas.length = 0; if (!know || know.spot.i < 0) return; const { strip, i } = know.spot, v = Math.max(know.v, 12), idea = (way, v, w, rest) => ideas.push({ strip, i, way, v, w, f: 0, rest });
    if (skill.guess < 1) { idea(know.way, 0, 1); return; } idea(know.way, v * .97, 1); if (skill.guess > 1) { idea(know.way, v * .55, .45); idea(-know.way, v * .7, .35); idea(know.way, 0, .3); if (roads.highway) for (const m of roads.meets) { const at = m.a.strip === strip ? m.a : m.b, d = roads.span(strip, i, at.i, know.way) * roads.gap; if (d < 300) ideas.push({ strip: 1 - strip, i: at.i, way: -know.way, v: v * .8, w: .5, f: 0, rest: d / v }); } }
  }
  seek() {
    const { ideas, units, roads, world, skill } = this, reach = Math.min(230, skill.sight * .7);
    for (let n = ideas.length - 1; n >= 0; n--) {
      const o = ideas[n]; o.w *= 1 - .012 * THINK; if (o.rest > 0) { o.rest -= THINK; continue; } o.f += o.v * THINK / roads.gap; while (o.f >= 1) { o.f--; const next = roads.next(o.strip, o.i, o.way); if (skill.guess > 1 && !roads.highway && ideas.length < 14) for (const m of roads.meets) for (const e of [m.a, m.b]) if (e.strip === o.strip && e.i === o.i) { const t = e === m.a ? m.b : m.a; for (const way of t.out ? [t.out] : [1, -1]) ideas.push({ strip: t.strip, i: t.i, way, v: o.v * .85, w: o.w * .6, f: 0 }); } if (next === o.i) { o.v = 0; break; } o.i = next; }
      const p = world.pts[o.i]; for (const u of units) if (Math.hypot(p.x - u.car.pos.x, p.z - u.car.pos.z) < reach && sees(world, u.car, skill, p.x, p.y, p.z)) { o.empty = (o.empty ?? 0) + THINK; if (o.empty > .5 && skill.guess) { ideas.splice(n, 1); break; } }
    }
    if (!ideas.length && this.unseen > 3 && skill.guess > 1 && !(this.again > this.time)) { this.again = this.time + 6; const k = this.know, far = k.v * Math.min(this.unseen, 20); for (const way of [1, -1]) for (const e of [.35, .8]) if (k.spot.i >= 0) ideas.push({ strip: k.spot.strip, i: world.step(k.spot.i, Math.round(far * e / roads.gap) * way * k.way), way: way * k.way, v: k.v * .5, w: .4, f: 0 }); }
    const taken = new Set(); for (const u of units) { if (u.out) continue;
      const g = u.driver.goal, h = u.driver.here; let best = null, most = -1; if (h.i >= 0 && h.strip >= 0) for (const o of ideas) { const d = roads.trip(h, o, roads.heading(h, u.car.fwd.x, u.car.fwd.z)).d, q = o.w * (taken.has(o) ? .25 : 1) * (u.idea === o ? 1.3 : 1) / (1 + d / 600); if (q > most) { most = q; best = o; } }
      g.trail = null; g.skip = null; g.back = 0; g.r = null; g.pull = 0; g.way = undefined; u.driver.calm = false; u.idea = best; if (best) { taken.add(best); g.to = best; g.toWay = best.way; const d = Math.hypot(world.pts[best.i].x - u.car.pos.x, world.pts[best.i].z - u.car.pos.z); g.cap = best.v ? 1e3 : Math.max(9, d * .35); if (!skill.wrongWay && roads.highway) g.way = roads.strips[h.strip]?.side; } else { this.cruise(u, roads.highway ? 34 : 20); }
    }
  }
}
export { STEP };
