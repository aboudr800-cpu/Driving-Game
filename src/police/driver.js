// Someone at the wheel: lays a line along the road, sees what is in the way, tries many ways through, picks the quickest safe one and works the pedals and the wheel.
// It drives a Vehicle through the same four inputs a player has, and it knows no more about the car than its data sheet. Pure numbers.
import { horsepower } from '../cars.js';
import { MOST, Route } from './roads.js';

const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), mix = (a, b, t) => a + (b - a) * t, G = 9.81, HIT = 8, WIDE = 16; // what running into something costs, in seconds; most places across the road that are tried
const slot = () => ({ s: 0, r: 0, vs: 0, vr: 0, hl: 0, hw: 0, near: 0, soft: 0, who: null });

export class Driver {
  // `skill` is one row of the table in levels.js.
  constructor(car, roads, skill, rnd = Math.random) {
    Object.assign(this, { car, roads, skill, rnd, route: new Route(), here: {}, on: {}, state: { steer: 0, throttle: 0, brake: 0, handbrake: false }, wait: 0, seen: Array.from({ length: 40 }, slot), count: 0, mode: 'drive', stuck: 0, back: 0, clock: 0, judge: 1, lap: 0 });
    this.goal = { to: null, toWay: 1, cap: 1e3, r: null, pull: 0, trail: null, from: 0, choose: null, skip: null, back: 0 }; // where to, how fast at most, which place across the road and how much that matters, whom not to dodge
    this.r = new Float64Array(MOST); this.v = new Float64Array(MOST); this.cap = new Float64Array(MOST); this.bent = new Float64Array(MOST); this.old = { n: 0, s: new Float64Array(16), r: new Float64Array(16), x: 0, z: 0 };
    const W = WIDE, D = 10; this.g = { r: new Float64Array(W * D), cost: new Float64Array(W * D), t: new Float64Array(W * D), v: new Float64Array(W * D), slope: new Float64Array(W * D), from: new Int8Array(W * D), n: new Int8Array(D), s: new Float64Array(D) };
    this.learn();
  }
  // What the car can do, from its data sheet.
  learn() {
    const s = this.car.spec, t = this.car.tune, tires = s.tires ? (Math.min(s.tires[0].lat * s.tires[0].outer, s.tires[1].lat * s.tires[1].outer)) : 1;
    this.mu = s.grip * t.grip * (1 - .18 * t.realism) * tires; this.watts = horsepower(s) * 745.7 * t.power * .82; this.own = { hl: s.length / 2, hw: s.width / 2 };
  }
  get slick() { return this.roads.world.slick ?? 1; }
  // Metres per second each second: what the tyres hold sideways, what the brakes and the engine do.
  hold(v) { const s = this.car.spec; return .94 * this.mu * this.slick * (G + .8 * (s.downforce + (s.rearDownforce ?? 0) * .5) * v * v / s.mass); }
  stop(v) { return Math.min(this.car.spec.brake * G * 1.1, this.hold(v) * 1.03); }
  pull(v) { const s = this.car.spec; return Math.min(this.hold(v) * (s.frontDrive ? .85 : .62), this.watts / (s.mass * Math.max(v, 6))) - .6 * s.dragArea * v * v / s.mass - .12; }
  // The fastest a bend of this sharpness can be taken with this share of the hold.
  fast(bend, share, lean = 0) { const s = this.car.spec, k = Math.abs(bend), h = .94 * this.mu * this.slick * share, a = h * G + lean * Math.sign(-bend) * G, b = h * .8 * (s.downforce + (s.rearDownforce ?? 0) * .5) / s.mass, left = k - b; return left > 1e-5 ? Math.min(120, Math.sqrt(Math.max(a, 1) / left)) : 120; }

  // Puts everyone who matters on the route, as places and speeds along and across it. `list` holds { x, z, vx, vz, length, width }, `soft` ones may be touched.
  watch(list) {
    const { route, seen, car, goal } = this, R = this.reach + 30, o = this._o ??= {}; this.count = 0; if (route.n < 3) return;
    for (const c of list) {
      if (c === goal.skip || c.who === car) continue; const dx = c.x - car.pos.x, dz = c.z - car.pos.z; if (dx * dx + dz * dz > R * R || this.count >= seen.length || Math.abs((c.y ?? car.pos.y) - car.pos.y) > 12 + Math.hypot(dx, dz) * .15) continue;
      route.find(c.x, c.z, o); if (Math.abs(o.r) > 30 || o.off > 30 || o.i === route.n - 2 && o.t >= 1 && o.off > 12) continue; const e = seen[this.count++], turn = Math.abs(c.fx * o.dz - c.fz * o.dx) || 0, hl = c.length / 2, hw = c.width / 2;
      e.s = o.s; e.r = o.r; e.vs = c.vx * o.dx + c.vz * o.dz; e.vr = c.vx * -o.dz + c.vz * o.dx + (c.blink ? c.blink * (c.fx * o.dx + c.fz * o.dz) : 0); if (Math.abs(e.vr) < .25) e.vr = 0; e.hl = hl + (hw - hl) * turn; e.hw = hw + (hl - hw) * turn; e.soft = c.soft ? 1 : 0; if (c.who && !c.soft) e.hw += .3; e.who = c.who ?? c;
    }
  }

  // One look at the road: a new route, a new way through, and how fast to be where.
  plan(list) {
    const { car, roads, skill, route, here, on, goal } = this, v = Math.max(0, car.vel.length()), f = car.fwd; this.reach = clamp(v * skill.look * 1.1 + (roads.highway ? 55 : 130), 100, 440);
    // Where the last plan wanted it to be right now. The new one goes on from there, not from where the car is: otherwise every small drift off the line would be taken for the line.
    let off = null, lean = 0; if (route.n > 3 && !this.turning && !this.back && on.i !== undefined) { route.find(car.pos.x, car.pos.z, on, Math.max(0, on.i - 3), Math.min(route.n - 1, on.i + 14)); const i = Math.min(on.i, route.n - 2); off = on.r - mix(this.r[i], this.r[i + 1], on.t); lean = (this.r[i + 1] - this.r[i]) / Math.max(.5, route.s[i + 1] - route.s[i]); } const before = route.way[Math.min(on.i ?? 0, MOST - 1)];
    roads.spot(car.pos.x, car.pos.z, here); const moving = car.speed > 3 ? car.vel : f, way = here.on ? roads.heading(here, moving.x, moving.z) : 1;
    if (goal.trail) roads.retrace(route, goal.trail, goal.from); else if (here.i >= 0) this.set(way, v);  else route.clear();
    if (route.n < 3) { this.lost = true; return; } this.lost = false; route.find(car.pos.x, car.pos.z, on); this.s0 = on.s; const turn = Math.atan2(on.dx * f.z - on.dz * f.x, on.dx * f.x + on.dz * f.z); this.turned = turn; // how far the nose points to the right of the road
    this.watch(list); const slope = clamp(Math.tan(clamp(v > 3 ? Math.atan2(on.dx * car.vel.z - on.dz * car.vel.x, on.dx * car.vel.x + on.dz * car.vel.z) : turn, -1, 1)), -.6, .6);
    const keep = off !== null && Math.abs(off) < .7 && Math.abs(lean - slope) < .08 && route.way[on.i] === before; this.search(on.s, keep ? on.r - off : on.r, keep ? lean : slope, v); this.profile(v);
  }

  // Lays the route. When the way there leads back, it first goes on the way it is going, slower and slower, until there is a gap in the traffic to turn round in.
  set(way, v) {
    const { roads, skill, route, here, goal } = this; let to = goal.to, go = goal.way ?? (to ? roads.trip(here, to, way, 60).way : way); this.slow = 1e3;
    if (go !== way && !this.turning && v > 3 && (v > (skill.gates > 5 ? 17 : 9) || !this.gap(v))) { this.slow = skill.gates > 5 ? 13 : 7; this.wish = (this.wish ?? 0) + skill.think; if (this.wish < 9) { go = way; to = null; } } else this.wish = 0;
    if (go === way || to === null) roads.lay(route, here, go, to && go === (goal.way ?? go) ? to : null, goal.toWay, this.reach, skill.line, goal.choose); else roads.lay(route, here, go, goal.way ? null : to, goal.toWay, this.reach, skill.line, goal.choose);
  }
  // Whether nobody is about to arrive where it wants to turn, from either side.
  gap(v) { const { seen, count, on, own } = this, s0 = on.s ?? 0; for (let q = 0; q < count; q++) { const o = seen[q], d = o.s - s0, near = o.hl + own.hl + 5; if (o.soft) continue; if (Math.abs(d) < near + 4 || d < 0 && o.vs > 2 && -d - near < o.vs * 2.6 || d > 0 && o.vs < -2 && d - near < -o.vs * 2.6) return false; } return true; }

  // How fast each point of the route can be passed when it is driven along `r`: slow enough for its bend, and early enough on the brakes.
  speeds(r, v0) {
    const { route: R, skill, cap, bent, goal } = this, { n } = R, share = skill.grip * this.judge, px = this._px ??= new Float64Array(MOST), pz = this._pz ??= new Float64Array(MOST);
    for (let i = 0; i < n; i++) { px[i] = R.x[i] - R.dz[i] * r[i]; pz[i] = R.z[i] + R.dx[i] * r[i]; }
    for (let i = 0; i < n; i++) { const a = Math.max(0, i - 3), b = Math.min(n - 1, i + 3), m = i; let k = 0; if (m > a && b > m) { const ux = px[m] - px[a], uz = pz[m] - pz[a], wx = px[b] - px[m], wz = pz[b] - pz[m], q = Math.hypot(ux, uz) + Math.hypot(wx, wz); k = 2 * Math.atan2(ux * wz - uz * wx, ux * wx + uz * wz) / Math.max(q, 1); } bent[i] = k; }
    for (let i = 0; i < n; i++) cap[i] = Math.min(goal.cap, this.slow, this.fast(Math.max(Math.abs(bent[i]), .8 * Math.abs(bent[Math.max(0, i - 1)])) * Math.sign(bent[i] || 1), share, R.bank[i])); if (R.end) { const stop = goal.trail ? goal.cap : 0; for (let i = n - 1; i >= 0 && R.s[n - 1] - R.s[i] < 6; i--) cap[i] = Math.min(cap[i], stop); }
    this.brakes(cap);
  }
  brakes(cap) { const { route: R, skill, bent } = this, share = Math.min(.97, skill.grip * this.judge + .04); for (let i = R.n - 2; i >= 0; i--) { const v = cap[i + 1], side = Math.min(1, v * v * Math.abs(bent[i]) / Math.max(1, this.hold(v) * share)), a = this.stop(v) * share * Math.sqrt(Math.max(.08, 1 - side * side)); cap[i] = Math.min(cap[i], Math.sqrt(v * v + 2 * a * (R.s[i + 1] - R.s[i]))); } }

  // Tries ways through: a few gates across the road ahead, close together at first and then further apart, each with places from edge to edge. From gate to gate every place remembers its cheapest way there,
  // counted in seconds: time lost, the danger of coming close, and a little for swerving about. So it finds the gap behind the gap.
  search(s0, r0, slope0, v0) {
    const { route: R, skill, g, goal, own, seen, count, old } = this, gates = skill.gates, end = R.length, far = clamp(v0 * skill.look, 7 * gates, 60 * gates), keep = own.hw + .3 + skill.margin * .5, share = skill.grip;
    { const l = this._line ??= new Float64Array(MOST); for (let i = 0; i < R.n; i++) l[i] = clamp(R.line[i], R.lo[i] + keep, R.hi[i] - keep); this.speeds(l, v0); }
    let N = 0, hint = 0; for (let k = 0; k < gates; k++) { const s = s0 + far * ((k + 1) / gates) ** 1.4, L = s - (k ? g.s[k - 1] : s0); if (s > end) break; g.s[k] = s; while (hint < R.n - 2 && R.s[hint + 1] < s) hint++; let lo = R.at(R.lo, s, hint) + keep, hi = R.at(R.hi, s, hint) - keep; const line = R.at(R.line, s, hint); if (lo > hi) lo = hi = (lo + hi) / 2;
      // Only places it can get to by then. Without this the nearest gates would offer nothing but going straight on, and every move would be put off for ever.
      const mid = clamp(r0 + slope0 * (s - s0), lo, hi), wide = .5 * this.hold(v0) * share * ((s - s0) / Math.max(v0, 6)) ** 2 + .25; lo = Math.max(lo, mid - wide); hi = Math.min(hi, mid + wide); const n = hi - lo < .1 ? 1 : clamp(2 + Math.ceil((hi - lo) / 1.5), 5, 10); let c = 0;
      for (let j = 0; j < n; j++) g.r[k * WIDE + c++] = n === 1 ? (lo + hi) / 2 : mix(lo, hi, j / (n - 1)); g.r[k * WIDE + c++] = clamp(line, Math.min(lo, hi), Math.max(lo, hi)); if (goal.r !== null) g.r[k * WIDE + c++] = clamp(goal.r, Math.min(lo, hi), Math.max(lo, hi)); 
      // And right beside whoever will be about there by then: a gap is seldom exactly where the even places are.
      const t = (s - s0) / Math.max(8, v0); for (let q = 0; q < count && c < WIDE; q++) { const o = seen[q]; if (Math.abs(o.s + o.vs * t - s) > 22 + L * .4) continue; for (const e of [-1, 1]) { const r = o.r + e * (o.hw + own.hw + .45 + skill.margin * .3); if (r < lo || r > hi || c >= WIDE) continue; let fresh = true; for (let j = 0; j < c; j++) if (Math.abs(g.r[k * WIDE + j] - r) < .3) fresh = false; if (fresh) g.r[k * WIDE + c++] = r; } }
      g.n[k] = c; N++; }
    this.gates = N; const near = this._near ??= [], leg = this._leg ??= {}; let win = -1, least = 1e18; // `near`: those that can be met between two gates
    // The path before, moved to where it now lies on the new route: changing one's mind has to be worth it.
    const gone = old.n ? Math.hypot(this.car.pos.x - old.x, this.car.pos.z - old.z) - s0 : 0, kept = old.n ? s => { s += gone; let k = 0; while (k < old.n - 1 && old.s[k] < s) k++; return k && old.s[k] > s ? mix(old.r[k - 1], old.r[k], (s - old.s[k - 1]) / (old.s[k] - old.s[k - 1])) : old.r[k]; } : null;
    for (let k = 0; k < N; k++) {
      const s1 = g.s[k], sa = k ? g.s[k - 1] : s0, L = s1 - sa, top = this.cap[this.index(s1, k)], bend = this.sharp(sa, s1), line = R.at(R.line, s1), lane = R.at(R.lane, s1), was = kept ? kept(s1) : null; near.length = 0;
      for (let q = 0; q < count; q++) { const o = seen[q], t0 = (sa - s0) / Math.max(v0 * 1.25, 8), t1 = (s1 - s0) / Math.max(4, v0 * .45), a = o.s + Math.min(o.vs * t0, o.vs * t1) - o.hl - own.hl - 6, b = o.s + Math.max(o.vs * t0, o.vs * t1) + o.hl + own.hl + 4; if (b > sa && a < s1) near.push(o); }
      for (let j = 0; j < g.n[k]; j++) { const b = k * WIDE + j, rb = g.r[b]; g.cost[b] = 1e18;
        for (let i = 0; i < (k ? g.n[k - 1] : 1); i++) {
          const a = k ? (k - 1) * WIDE + i : -1, c0 = k ? g.cost[a] : 0; if (c0 >= g.cost[b]) continue; const ra = k ? g.r[a] : r0, ta = k ? g.t[a] : 0, va = k ? g.v[a] : v0, sl = k ? g.slope[a] : slope0, d = rb - ra;
          const swerve = (d / L - sl) * va, miss = goal.r !== null ? (rb - goal.r) ** 2 : 0; let cost = c0 + swerve * swerve * .012 + (rb - line) ** 2 * (.0012 + Math.abs(bend) * 1.6 * skill.line) * L / 20 + (miss ? goal.pull * 3 / gates * miss / (1 + miss / 20) : 0) + (was !== null ? .006 * Math.min(16, (rb - was) ** 2) : 0);
          if (skill.line < .3) cost += .004 * (rb - lane) ** 2; if (lane > 0 && rb < 0 && !this.roads.highway) cost += (.05 + .25 * (1 - skill.line)) * Math.min(1, -rb); // the other side of a two-way road
          if (this.roads.highway && lane > 0 && !(goal.r !== null && (goal.r > 11.2 || goal.r < 2.4))) { const out = Math.max(2.3 - Math.abs(rb), Math.abs(rb) - 11.3); if (out > 0) cost += Math.min(1, out) * (.55 + .5 * (1 - skill.line)) * L / Math.max(v0, 14); } // the hard shoulder is for getting past when there is no other way, not for driving on; unless whoever they are after is on it
          leg.sa = sa; leg.L = L; leg.ra = ra; leg.d = d; leg.ta = ta; leg.va = va; leg.top = top; leg.bend = bend; leg.steer = (d / L - sl) * (k ? 1.25 : 1.6) / L; leg.crash = false; this.leg(leg, near, false); let { vb, tb } = leg; const one = leg.cost; let extra = one;
          if (leg.crash) { this.leg(leg, near, true); if (leg.cost < one) { extra = leg.cost; ({ vb, tb } = leg); } } cost += extra; // no way through at full speed: perhaps on the brakes
          cost += tb - ta; if (k === N - 1) { cost += Math.max(0, top - vb) * .035; for (let q = 0; q < count; q++) { const o = seen[q]; if (o.vs > -3 || Math.abs(rb - o.r) > o.hw + own.hw + .4) continue; const left = o.s + o.vs * tb - s1; if (left > 0 && left < 100) cost += 3 * (1 - left / 130); } } if (cost < g.cost[b]) { g.cost[b] = cost; g.t[b] = tb; g.v[b] = vb; g.slope[b] = d / L; g.from[b] = i; }
        }
        if (k === N - 1 && g.cost[b] < least) { least = g.cost[b]; win = j; } }
    }
    // Back from the best place at the last gate to the first, and a smooth line through them.
    const pr = this._pr ??= new Float64Array(12), ps = this._ps ??= new Float64Array(12), pm = this._pm ??= new Float64Array(12); ps[0] = s0; pr[0] = r0; if (win < 0) { this.failed = true; for (let i = 0; i < R.n; i++) this.r[i] = clamp(r0, R.lo[i] + keep, R.hi[i] - keep); old.n = 0; return; } this.failed = false; this.cost = least;
    for (let k = N - 1, j = win; k >= 0; k--) { ps[k + 1] = g.s[k]; pr[k + 1] = g.r[k * WIDE + j]; j = g.from[k * WIDE + j]; }
    pm[0] = slope0; for (let k = 1; k < N; k++) { const a = (pr[k] - pr[k - 1]) / (ps[k] - ps[k - 1]), b = (pr[k + 1] - pr[k]) / (ps[k + 1] - ps[k]); pm[k] = a * b > 0 ? (a + b) / 2 : 0; } pm[N] = 0;
    for (let i = 0, k = 0; i < R.n; i++) { const s = R.s[i]; if (s <= s0) { this.r[i] = r0 + slope0 * (s - s0); continue; } if (s >= ps[N]) { const u = Math.min(1, (s - ps[N]) / (far * .3)); this.r[i] = mix(pr[N], clamp(R.line[i], R.lo[i] + keep, R.hi[i] - keep), u * u * (3 - 2 * u)); continue; }
      while (k < N - 1 && ps[k + 1] < s) k++; const L = ps[k + 1] - ps[k], u = (s - ps[k]) / L, u2 = u * u, u3 = u2 * u; this.r[i] = (2 * u3 - 3 * u2 + 1) * pr[k] + (u3 - 2 * u2 + u) * pm[k] * L + (3 * u2 - 2 * u3) * pr[k + 1] + (u3 - u2) * pm[k + 1] * L; }
    old.n = N; for (let k = 0; k < N; k++) { old.s[k] = ps[k + 1] - s0; old.r[k] = pr[k + 1]; } old.x = this.car.pos.x; old.z = this.car.pos.z;
  }
  // From one gate to the next: how fast one arrives, when, and what it costs besides time. `slow` tries it on the brakes.
  leg(l, near, slow) {
    const { skill, own } = this, { sa, L, ra, d, ta, va, top } = l, s1 = sa + L, stop = this.stop(va); let cost = 0, vb = slow ? Math.sqrt(Math.max(4, va * va - 1.3 * stop * L)) : Math.min(top, Math.sqrt(va * va + 2 * Math.max(0, this.pull(va)) * skill.push * L)); if (vb < va) vb = Math.max(vb, Math.sqrt(Math.max(0, va * va - 2 * stop * L)));
    const vm = Math.min(va, top + 4), need = vm * vm * Math.abs(l.bend * .9 + l.steer), room = Math.max(this.hold(va) * skill.grip, vm * vm * Math.abs(l.bend) * .9); if (need > room) { const over = need / room - 1; cost += over * 1.6 + (over > 1.5 ? 4 : 0); vb = Math.min(vb, va * Math.max(.6, Math.sqrt(room / need))); }
    let tb = ta + L / Math.max(1, (va + vb) / 2); l.crash = false;
    for (const o of near) { let hit = 0, close = 9;
      for (let e = 1; e <= 5; e++) { const u = e / 5, t = mix(ta, tb, u), r = ra + d * u * u * (3 - 2 * u), ds = Math.abs(sa + L * u - o.s - o.vs * t) - o.hl - own.hl, dr = Math.abs(r - o.r - o.vr * Math.min(t, 1.2)) - o.hw - own.hw; if (ds < .8 + Math.abs(va - o.vs) * .06) { if (dr < .22) hit = hit || u; else if (dr < close) close = dr; } }
      if (hit) { // behind it, at its speed, if there is room to slow down; otherwise that is a crash
        const gap = o.s + o.vs * ta - sa - o.hl - own.hl, vo = Math.max(0, o.vs), bad = (HIT + Math.abs(va - o.vs) * .05) * (o.soft ? .3 : 1); if (o.vs > -1 && gap > -1) { const a = (va * va - vo * vo) / (2 * Math.max(.5, gap - 1.5 + vo * .2)); if (a > stop * .85) { cost += bad; l.crash = true; } else cost += .25; vb = Math.min(vb, Math.max(vo, 1.5)); tb = Math.max(tb, vo > 1 ? (s1 + own.hl + o.hl + 2 + .15 * vo - o.s) / vo : tb + 3); } else { cost += bad; l.crash = true; } }
      else { if (close < skill.margin + .4) cost += (1 - close / (skill.margin + .4)) * (.12 + .012 * Math.abs(va - o.vs)); const most = o.vs + this.nerve(close); if (o.vs > -1 && !o.soft && vb > most) vb = Math.max(most, Math.min(vb, va - 1.2 * stop * L / Math.max(va, 5))); } } // the closer it is to another car, the less faster than that one it dares to be
    l.vb = vb; l.tb = tb; l.cost = cost;
  }
  nerve(close) { return (6 + (7 + 13 * this.skill.grip) * Math.min(close, 6)) * (this.skill.dare ?? 1); }
  index(s) { const { s: S, n } = this.route; let a = 0, b = n - 1; while (b - a > 1) { const m = a + b >> 1; if (S[m] > s) b = m; else a = m; } return a; }
  sharp(a, b) { const R = this.route; let i = this.index(a), k = 0; for (; i < R.n && R.s[i] <= b; i++) if (Math.abs(R.k[i]) > Math.abs(k)) k = R.k[i]; return k; }

  // The speed all along the chosen way, also behind whoever is in it.
  profile(v0) {
    const { route: R, own, seen, count, cap, r } = this; this.speeds(r, v0); const i0 = Math.max(0, this.index(this.s0)); this.ahead = null; let t = 0, v = v0, squeezed = false;
    for (let i = i0 + 1; i < R.n; i++) { const ds = R.s[i] - Math.max(this.s0, R.s[i - 1]); v = Math.min(cap[i], Math.sqrt(v * v + 2 * Math.max(0, this.pull(v)) * ds)); t += ds / Math.max(1.5, v); if (t > 5) break; let done = false;
      for (let q = 0; q < count; q++) { const o = seen[q]; if (o.soft || o.s < this.s0 || o.s - this.s0 < (o.hl + own.hl) * .75 && Math.abs(o.r - this.on.r) > (o.hw + own.hw) * .8) continue; const at = o.s + o.vs * t, gap = at - R.s[i] - o.hl - own.hl; { const by = Math.abs(o.r + o.vr * Math.min(t, 1.2) - r[i]) - o.hw - own.hw; if (o.vs > -1 && gap < 1 && gap > -2 * (o.hl + own.hl) && by > .15) { const most = o.vs + this.nerve(by); if (most < cap[i]) { cap[i] = most; squeezed = true; } } } if (gap > .6 + v * .1 || gap < -o.hl - own.hl - 2 || Math.abs(o.r + o.vr * Math.min(t, 1.2) - r[i]) > o.hw + own.hw + (o.vs < -3 ? -.05 : .15)) continue;
        const vo = Math.max(0, o.vs), from = R.s[i] - (vo > 4 ? 1 : 2.4) - vo * .15; for (let j = i0; j < R.n; j++) if (R.s[j] >= from) cap[j] = Math.min(cap[j], vo + Math.max(0, gap) * .5); this.ahead = o; done = true; break; }
      if (done) { squeezed = true; break; } }
    if (squeezed) this.brakes(cap); this.v.set(cap);
  }

  // Wheel and pedals. `list` is everyone in the way, see watch(). Call it as often as the car is moved, or every few steps.
  drive(dt, list) {
    const { car, skill, route: R, on, goal, state: st } = this; this.clock += dt;
    // Judgement wanders: a good driver is nearly always right, a poor one brakes too late now and then.
    if ((this.lap -= dt) <= 0) { this.lap = 1.5 + this.rnd() * 3; this.aim = 1 + (this.rnd() * 2 - .8) * skill.slip; } this.judge += ((this.aim ?? 1) - this.judge) * Math.min(1, dt * 1.5);
    if ((this.wait -= dt) <= 0) { this.wait += skill.think * (this.route.n ? 1 : .3 + this.rnd()); if (this.wait < 0) this.wait = 0; this.plan(typeof list === 'function' ? list() : list); }
    if (this.lost) { st.steer = 0; st.throttle = 0; st.brake = car.speed > .5 ? .5 : 0; st.handbrake = car.vel.length() < 1; return st; }
    const v = car.vel.length(), f = car.fwd, ry = car.right; R.find(car.pos.x, car.pos.z, on, Math.max(0, (on.i ?? 0) - 3), Math.min(R.n - 1, (on.i ?? 0) + 14)); this.turned = Math.atan2(on.dx * f.z - on.dz * f.x, on.dx * f.x + on.dz * f.z); st.handbrake = false;
    if (goal.back && Math.abs(this.turned) < .7 && car.speed < 2) { // backwards along the road to someone standing behind, as far as there is room
      const want = clamp((on.r - goal.r) * .1, -.25, .25), room = goal.back - Math.max(0, -car.speed) * .8; st.steer = clamp((this.turned - want) * 2, -1, 1); st.throttle = 0; st.brake = room > .5 && !this.blocked(-car.spec.length / 2 - 1.5) ? car.speed < -clamp(room * .8, 1, 6) ? 0 : .7 : 0; if (!st.brake && car.speed < -.5) st.throttle = .5; if (room <= .5 && v < 1) st.handbrake = true; this.away = 0; return st; }
    if (this.free(dt, v)) return st;
    const L = clamp(3.2 + v * .3, 4.5, 26), s = on.s + L, i = this.index(s), u = clamp((s - R.s[i]) / Math.max(.5, R.s[i + 1] - R.s[i]), 0, 1.5), r = mix(this.r[i], this.r[i + 1], Math.min(1, u)), x = mix(R.x[i], R.x[i + 1], u) - mix(R.dz[i], R.dz[i + 1], Math.min(1, u)) * r - car.pos.x, z = mix(R.z[i], R.z[i + 1], u) + mix(R.dx[i], R.dx[i + 1], Math.min(1, u)) * r - car.pos.z;
    // From where it is on to where it wants to be along a circle; going sideways a little, it goes by the way it moves, not by where the nose points.
    const side = x * ry.x + z * ry.z, front = x * f.x + z * f.z, slide = v > 5 ? clamp(car.beta, -.3, .3) : 0, angle = Math.atan2(side, front) - slide * .5, bend = 2 * Math.sin(clamp(angle, -1.4, 1.4)) / Math.max(3, Math.hypot(x, z)); this.steer(bend, v);
    const near = Math.max(3, v * .22), j = this.index(on.s + near), want = mix(this.v[j], this.v[Math.min(R.n - 1, j + 1)], .5), ease = (want * want - v * v) / (2 * near), a = want < 4 && v > want + .4 ? Math.min(ease, -2 - (v - want) * 2.2) : ease, used = clamp(v * v * Math.abs(bend) / this.hold(v), 0, 1); this.want = want;
    if (a >= -.6) { const p = this.pull(v); st.throttle = clamp(a / Math.max(1, p) + .12, 0, 1) * skill.push * (a < 0 ? .3 : 1) * Math.min(1, 1.25 - used * used * .75); if (a > p) st.throttle = skill.push * Math.min(1, 1.3 - used * used * .7); st.brake = 0; if (Math.abs(car.beta) > .16 && v > 8) st.throttle *= .35; } else { st.throttle = 0; st.brake = clamp(-a / this.stop(v), .05, 1); if (car.gear < 0) { st.brake = 0; st.throttle = .4; } }
    if (want < .4 && v < .8) { st.throttle = 0; st.brake = 0; st.handbrake = true; }
    return st;
  }
  // The wheel, as a share of the lock the car allows at this speed, so that it goes round a bend of this sharpness. What is missing is made up by how fast the car really turns.
  steer(bend, v) {
    const { car } = this, s = car.spec, lock = clamp(Math.atan(s.wheelbase * this.mu * this.slick * G * 1.05 / Math.max(v * v, 1)) + .199, 0, s.steerLock), x = clamp(v * v * bend / this.hold(v), -1.1, 1.1), wheels = Math.atan(bend * s.wheelbase) + .06 * Math.sign(x) * Math.abs(x) ** 1.6 * Math.min(1, v / 14), turns = -car.ang.y, wants = clamp(bend * v, -this.hold(v) / Math.max(v, 3), this.hold(v) / Math.max(v, 3));
    this.state.steer = clamp(wheels / lock + (v > 3 ? (wants - turns) * .28 : 0), -1, 1); if (v > 14) this.state.steer = clamp(this.state.steer, -.75, .75);
  }

  // Getting out of trouble: turning round, backing off a wall, coming back after a spin. True while it is busy with that.
  free(dt, v) {
    const { car, on, route: R, state: st, skill } = this, e = this.turned, far = Math.abs(e), lo = R.at(R.lo, on.s), hi = R.at(R.hi, on.s), half = car.spec.length / 2; this.away = v > 1.2 || this.want < 1 && !this.turning ? 0 : (this.away ?? 0) + dt;
    if (this.back > 0) { // backwards, with the wheel over so that the nose comes round, until there is room in front, no more room behind, or it points the right way
      this.back -= dt; this.backed += dt; const rolls = car.speed < -.4, out = half + .9 + v * v / 16, tail = on.r - Math.sin(e) * out; st.throttle = 0; st.handbrake = false; st.brake = car.speed < -4.5 ? 0 : car.speed > .6 ? 1 : .75; st.steer = clamp(this.backTo * 2.5, -1, 1);
      if (far < .45 && this.turning || this.backed > .6 && (rolls && (tail < lo + .3 || tail > hi - .3) || this.blocked(-out) || !rolls && v < .3 && this.backed > 1.3)) this.back = 0; if (this.back <= 0) { this.back = 0; this.away = 0; this.rest = .8; } return true; }
    this.rest = Math.max(0, (this.rest ?? 0) - dt);
    if (this.away > 1.1) { this.away = 0; this.back = 1.8; this.backed = 0; this.backTo = far > .3 ? Math.sign(e) : clamp(on.r - (lo + hi) / 2, -1, 1) * -.3; return true; } // pushing against something and not moving
    if (far > (this.turning ? .35 : 1.25)) {
      if (!this.turning) { this.turning = 1; this.turnTo = far > 2.3 ? on.r > (lo + hi) / 2 ? 1 : -1 : -Math.sign(e); } if (far < 2) this.turnTo = -Math.sign(e); const way = this.turnTo; // round the side with more room; the way back is to the left for someone who comes the other way on the right
      st.steer = way; st.throttle = 0; st.brake = 0; if (v > (skill.gates > 5 ? 13 : 6.5)) { st.brake = 1; st.steer = way * .15; return true; } if (v > 6.5 && far > 1.5) { st.handbrake = true; return true; } // too fast to turn: brake first, then swing the tail round if it knows how
      const nose = half + 1 + v * v / 16, r = on.r + Math.sin(e) * nose; if (!this.rest && (r < lo + .4 && Math.sin(e) < 0 || r > hi - .4 && Math.sin(e) > 0 || this.blocked(nose))) { this.back = 3; this.backed = 0; this.backTo = -way; st.brake = 1; return true; }
      st.throttle = v < 4.5 ? .6 : v < 6 ? .2 : 0; if (car.gear < 0) st.throttle = .6; return true;
    }
    this.turning = 0; return false;
  }
  blocked(nose) { const { on, seen, count } = this, s = on.s + Math.cos(this.turned) * nose, r = on.r + Math.sin(this.turned) * nose; for (let q = 0; q < count; q++) { const o = seen[q]; if (Math.abs(o.s - s) < o.hl + .8 && Math.abs(o.r - r) < o.hw + .8 && Math.abs(o.vs) < 3) return true; } return false; }
}
