// Races against friends: one button asks whoever is near, the same button says yes, and everybody rolls off side by side.
// Every computer only judges its own car and tells the others when it has finished or fallen out, by a clock they all share, so a race goes on whoever leaves the room.
// Pure rules, no picture, so the tests can run them. The Unreal game's Net/Race.h and Net/Race.cpp do exactly the same.
const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), MILE = 1609.344, FOOT = .3048;
export const TYPES = [['sprint', 2], ['sprint', 5], ['sprint', 10], ['away', 10]], FIRST = 1; // the second one is what a new player starts with
export const NEAR = 91, LEAD = 305, ROLL = 26.8; // 300 ft to be asked, 1,000 ft ahead to win by pulling away, 60 mph at the start
const ASK = 10, SET = 5.2, PLACE = 1.2, HOLD = SET - PLACE, ROW = 11, WAIT = 45, SHOW = 14, SURE = 3; // seconds, and metres between two rows of cars
const ORDINAL = ['', '1st', '2nd', '3rd', '4th', '5th'];

export const typeName = (kind, miles) => kind === 'away' ? 'Pull 1,000 ft ahead to win' : `Sprint, ${miles} miles`;
export const clockText = s => { const t = Math.max(0, Math.round(s * 10)); return `${Math.floor(t / 600)}:${String(Math.floor(t / 10) % 60).padStart(2, '0')}.${t % 10}`; };
export const farText = m => m / MILE < .1 ? Math.max(0, Math.round(m / FOOT / 10) * 10) + ' ft' : (m / MILE).toFixed(1) + ' mi';

// ---- the road a race is on
export class Course {
  constructor(world) { this.world = world; }
  line(i) { const w = this.world, r = w.roads?.[w.of[i]]; return r ? { from: r.from, n: r.n, loop: !!r.loop, gap: r.gap } : { from: 0, n: w.pts.length, loop: true, gap: w.length / w.pts.length }; }
  // The nearest road, and which way along it somebody is going: 1 or -1.
  find(x, z, fwd) { const w = this.world, q = w.road(x, z, {}); if (!Number.isFinite(q.lat)) return null; const way = fwd.x * q.dx + fwd.z * q.dz; return { i: q.i, side: w.lanes(q.i).length > 1 ? q.lat < 0 ? -1 : 1 : way < 0 ? -1 : 1 }; } // with a barrier in the middle, only the side one is on will do
  // How sharply the road turns over a stretch, at its worst: 1 / radius.
  bend(i, side, metres) { const w = this.world, { gap } = this.line(i), k = Math.max(1, Math.round(15 / gap)); let most = 0; for (let m = 0; m < metres; m += 15) { const a = w.step(i, side * Math.round(m / gap)), b = w.step(a, side * k), p = w.dir[a], q = w.dir[b]; most = Math.max(most, Math.abs(Math.atan2(p.x * q.z - p.z * q.x, p.x * q.x + p.z * q.z)) / (k * gap)); } return most; }
  left(i, side) { const l = this.line(i); return l.loop ? l.n * l.gap * .9 : (side > 0 ? l.from + l.n - 1 - i : i - l.from) * l.gap; } // metres of road there still are
  // Where to line up: the first place ahead that is straight enough to roll along at 60 mph, or the best one there is, more slowly.
  start(i, side) { const { gap } = this.line(i); let best = null; for (let m = 30; m < 900 && this.left(i, side) > m + 1000; m += 30) { const at = this.world.step(i, side * Math.round(m / gap)), v = Math.min(ROLL, Math.sqrt(3.2 / Math.max(1e-5, this.bend(at, side, HOLD * ROLL + 60)))); if (!best || v > best.v + .1) best = { i: at, v }; if (v >= ROLL) break; } return best; }
  // The place of number n: as many next to each other as there are lanes, the rest a row behind. A road with one lane each way is used whole.
  lat(i, side, n) { const l = this.world.lanes(i), all = l.length > 1 ? l : [l[0], -l[0]]; return { lat: side * all[n % all.length], back: Math.floor(n / all.length) * ROW }; }
  band(i) { const l = this.world.lanes(i); return l.length > 1 ? [.45, l.at(-1) + (l.at(-1) - l.at(-2)) / 2] : null; } // from the barrier in the middle to the line where the shoulder begins; a road with one lane each way has none
  spot(i, side, metres, lat) { const w = this.world, { gap } = this.line(i), f = metres / gap, a = Math.floor(f), t = f - a, p = w.pts[w.step(i, side * a)], q = w.pts[w.step(i, side * (a + 1))], d = w.dir[w.step(i, side * Math.round(f))]; return { x: p.x + (q.x - p.x) * t - d.z * lat, z: p.z + (q.z - p.z) * t + d.x * lat, yaw: Math.atan2(-d.x * side, -d.z * side) }; }
  // Metres along the road since the last time, by the road and not as the crow flies. `r` keeps where they were.
  along(r, x, z) { const w = this.world, q = w.road(x, z, _q), l = this.line(r.i0); if (!Number.isFinite(q.lat) || q.i < l.from || q.i >= l.from + l.n) return 0; const at = q.i + q.t; let d = at - r.at; if (l.loop) d -= Math.round(d / l.n) * l.n; r.at = at; return d * l.gap; }
}
const _q = {}, turnTo = a => Math.atan2(Math.sin(a), Math.cos(a));

// ---- one race after another
export class Race {
  // `on`: me() own id; now() seconds; say(message, to) to everybody or one; mine(id, t) their clock's t on ours, or null; card() { name, car, hp }; self() { x, z, fwd, v }; others() [{ id, name, x, z, quiet }]; free() may be raced now; put(place, v); clear(x, z, r) the road; tip(text); won(id, n)
  constructor(course, on) { Object.assign(this, { course, on, phase: 'idle', type: FIRST, wins: new Map(), n: 0, sweep: null, sure: -1e9, dark: 0 }); }
  get kind() { return TYPES[this.type]; }
  get busy() { return ['set', 'run'].includes(this.phase); }
  get held() { return this.phase === 'set' && this.placed; } // the car drives itself until the start
  get mine() { return this.list?.find(r => r.id === this.on.me()); }
  next() { this.type = (this.type + 1) % TYPES.length; this.on.tip(`Race: ${typeName(...this.kind)}`); }

  // The one button.
  key() {
    const t = this.on.now(), { phase } = this;
    if (phase === 'asked') { this.phase = 'joined'; this.until = Math.max(this.until, t) + 4; this.on.say({ do: 'in', n: this.ask.n, card: this.on.card() }, this.ask.from); }
    else if (phase === 'asking') { if (this.yes.length) this.go(); else { this.on.say({ do: 'off', n: this.n }); this.phase = 'idle'; this.on.tip('Race called off'); } }
    else if (phase === 'run' && !this.mine.state) { if (t < this.sure) this.quit('You left the race'); else { this.sure = t + SURE; } }
    else if (phase === 'over') this.challenge(this.list.filter(r => r.id !== this.on.me()).map(r => r.id), this.set);
    else if (phase === 'idle') this.challenge();
  }
  // `again`: the ones of the last race, wherever they are by now.
  challenge(again, as) {
    const { on } = this, me = on.self(), all = on.others(); if (!on.free()) return; if (!all.length) { on.tip(again ? 'The others have left' : 'Races are with friends: make a room or join one first'); return; }
    const near = again ? all.filter(o => again.includes(o.id)) : all.filter(o => o.quiet < 3 && Math.hypot(o.x - me.x, o.z - me.z) < NEAR); if (!near.length) { on.tip(again ? 'The others have left' : 'Nobody within 300 ft to race'); return; }
    if (!this.line(me)) { on.tip('Drive onto a longer road to race'); return; } const [kind, miles] = as ? [as.kind, as.miles] : this.kind;
    Object.assign(this, { phase: 'asking', until: on.now() + ASK, yes: [], near: near.map(o => o.id), plan: { kind, miles } }); this.n++; on.say({ do: 'ask', n: this.n, kind, miles, card: on.card(), to: again ?? null });
  }
  line(me) { const q = this.course.find(me.x, me.z, me.fwd); return q && (this.from(q.i, q.side) ?? (this.course.line(q.i).loop ? null : this.from(q.i, -q.side))); } // on a road that ends, the other way will do as well
  from(i, side) { const s = this.course.start(i, side); return s && { ...s, side }; }
  // Everybody who wants to is in: off we go.
  go() {
    const { on } = this, at = this.line(on.self()); if (!at) { on.say({ do: 'off', n: this.n }); this.phase = 'idle'; on.tip('Drive onto a longer road to race'); return; }
    const card = on.card(), list = [...this.yes, { id: on.me(), name: card.name }].slice(0, 5), m = { do: 'set', n: this.n, ...this.plan, i: at.i, side: at.side, v: at.v, at: on.now() + SET, in: SET, list }; on.say(m); this.begin(m, m.at);
  }
  begin(m, go) {
    const { course, on } = this, long = Math.min(m.miles * MILE, course.left(m.i, m.side) - m.v * HOLD - 120), roll = m.v * HOLD; this.sweep = { at: go - HOLD, i: m.i, side: m.side, v: m.v }; if (!m.list.some(r => r.id === on.me())) return false;
    this.set = m; Object.assign(this, { phase: 'set', placed: false, t0: go, long, first: 0, sure: -1e9, edged: -1e9 }); this.list = m.list.map((r, n) => { const { lat, back } = course.lat(m.i, m.side, n); return { id: r.id, name: r.name, lat, back, i0: m.i, at: m.i, s: -roll - back, was: 0, state: '', time: 0 }; });
    this.end = course.spot(m.i, m.side, roll + long, 0); return true;
  }

  // What the others say. Anything may come in, so everything is looked at first.
  hear(id, m) {
    const { on } = this, t = on.now(), who = on.others().find(o => o.id === id); if (!who || !Number.isInteger(m.n)) return; const name = who.name, racer = this.list?.find(r => r.id === id);
    if (m.do === 'ask') {
      if (!TYPES.some(([k, l]) => k === m.kind && l === m.miles) || !on.free()) return; const me = on.self(), mine = Array.isArray(m.to) ? m.to.includes(on.me()) : Math.hypot(who.x - me.x, who.z - me.z) < NEAR * 1.3; if (!mine) return;
      const both = this.phase === 'asking' && this.near.includes(id); if (both ? id > on.me() : !['idle', 'over'].includes(this.phase)) return; // two who ask each other at once both want to: the lower one's race it is
      if (both) on.say({ do: 'off', n: this.n }); this.ask = { from: id, n: m.n, kind: m.kind, miles: m.miles, name, card: tidy(m.card) }; this.phase = 'asked'; this.until = t + ASK; if (both) this.key();
    } else if (m.do === 'in') {
      if (this.phase !== 'asking' || m.n !== this.n) { on.say({ do: 'off', n: m.n }, id); return; } if (this.yes.some(y => y.id === id) || this.yes.length > 3) return; this.yes.push({ id, name, card: tidy(m.card) }); if (this.near.every(n => this.yes.some(y => y.id === n))) this.go();
    } else if (m.do === 'off') { if (['asked', 'joined'].includes(this.phase) && this.ask.from === id && this.ask.n === m.n) { this.phase = 'idle'; on.tip('The race was called off'); } }
    else if (m.do === 'set') {
      const w = this.course.world; if (!TYPES.some(([k, l]) => k === m.kind && l === m.miles) || !Number.isInteger(m.i) || !w.pts[m.i] || Math.abs(m.side) !== 1 || !(m.v > 3 && m.v <= ROLL) || !Number.isFinite(m.at) || !Array.isArray(m.list) || m.list.length < 2 || m.list.length > 5 || m.list.some(r => typeof r?.id !== 'string') || new Set(m.list.map(r => r.id)).size < m.list.length) return;
      const asked = ['asked', 'joined'].includes(this.phase) && this.ask.from === id && this.ask.n === m.n, go = on.mine(id, m.at) ?? t + clamp(+m.in || SET, 0, SET), names = new Map(on.others().map(o => [o.id, o.name])); names.set(on.me(), on.card().name);
      if (Math.abs(go - t - SET) > 3) return; const list = m.list.map(r => ({ id: r.id, name: names.get(r.id) ?? 'Driver' })); if (this.busy) { this.sweep ??= { at: go - HOLD, i: m.i, side: m.side, v: m.v }; return; }
      const joined = this.phase === 'joined' && asked; if (!this.begin({ ...m, list: joined ? list : list.filter(r => r.id !== on.me()) }, go) && asked) { this.phase = 'idle'; on.tip('They started without you'); }
    } else if (m.do === 'end') { if (racer && !racer.state && this.phase === 'run' && ['done', 'out', 'quit'].includes(m.how) && Number.isFinite(m.time)) this.mark(racer, m.how, clamp(m.time, 0, 36000)); else if (racer && this.phase === 'set' && m.how === 'quit') this.mark(racer, 'quit', 0); }
    else if (m.do === 'won') { if (Number.isInteger(m.wins) && m.wins > (this.wins.get(id) ?? 0) && m.wins < 1e5) this.wins.set(id, m.wins); }
  }
  gone(id) { if (['asked', 'joined'].includes(this.phase) && this.ask.from === id) { this.phase = 'idle'; } if (this.phase === 'asking') { this.yes = this.yes.filter(y => y.id !== id); this.near = this.near.filter(n => n !== id); } const r = this.busy && this.list.find(r => r.id === id); if (r && !r.state) this.mark(r, 'quit', this.on.now() - this.t0); this.wins.delete(id); }
  met(id) { const n = this.wins.get(this.on.me()); if (n) this.on.say({ do: 'won', n: 0, wins: n }, id); }
  stop() { this.phase = 'idle'; this.sweep = null; this.list = this.end = null; this.wins.clear(); this.dark = 0; } // out of the room

  mark(r, how, time) { r.state = how; r.time = time; if (how === 'done' && (!this.first || time < this.first)) this.first = time; }
  mineEnds(how, time) { this.mark(this.mine, how, time); this.on.say({ do: 'end', n: this.set.n, how, time }); }
  quit(text) { if (!this.busy) return; if (!this.mine.state) this.mineEnds('quit', this.on.now() - this.t0); this.phase = 'idle'; this.end = null; if (text) this.on.tip(text); }

  // Once for every picture, and more often if there are none.
  tick(dt) {
    const { on, course } = this, t = on.now(); if (this.sweep && t >= this.sweep.at) { const w = this.sweep, a = course.spot(w.i, w.side, 120, 0); this.sweep = null; on.clear(a.x, a.z, 330); } // the host's traffic counts, whether they race or not
    const dark = this.phase === 'set' ? t < this.t0 - HOLD ? clamp((t - this.t0 + SET) / .9, 0, 1) : clamp(1 - (t - this.t0 + HOLD - .25) / .6, 0, 1) : 0; this.dark = dark;
    if (this.phase === 'asking' && t > this.until) { if (this.yes.length) this.go(); else { this.phase = 'idle'; on.tip('Nobody joined the race'); } }
    else if (['asked', 'joined'].includes(this.phase) && t > this.until) { if (this.phase === 'joined') on.tip('The race was called off'); this.phase = 'idle'; }
    else if (this.phase === 'over' && t > this.until) { this.phase = 'idle'; this.end = null; }
    if (this.phase === 'set') { if (!this.placed && t >= this.t0 - HOLD) { this.placed = true; const r = this.mine, m = this.set, late = m.v * (t - this.t0 + HOLD); on.put(course.spot(m.i, m.side, late - r.back, r.lat), m.v); this.at = null; } if (t >= this.t0 && this.list.filter(r => !r.state).length < 2) { this.phase = 'idle'; this.end = null; on.tip('The others have left'); } else if (t >= this.t0) { this.level(t); this.phase = 'run'; this.at = null; for (const r of this.list) r.at = this.set.i; this.fresh = true; } }
    if (this.phase === 'run') this.run(t);
  }
  // A computer that stuttered during the count puts its car where it should be, so that nobody starts behind.
  level(t) { const { course, on, set } = this, r = this.mine, me = on.self(), p = { i0: set.i, at: set.i }, should = set.v * (t - this.t0 + HOLD) - r.back, is = course.along(p, me.x, me.z) * set.side; if (Math.abs(is - should) > 4 || Math.abs(me.v - set.v) > 4) on.put(course.spot(set.i, set.side, should, r.lat), set.v); }
  run(t) {
    const { on, course } = this, me = this.mine, self = on.self(), all = new Map(on.others().map(o => [o.id, o])), time = t - this.t0, roll = this.set.v * HOLD;
    if (this.fresh) { this.fresh = false; for (const r of this.list) r.s = -roll; } // from here on the road is measured from the start line
    if (this.at && Math.hypot(self.x - this.at.x, self.z - this.at.z) > 150 + self.v * 1.5) { this.quit('You left the race'); return; } this.at = { x: self.x, z: self.z };
    for (const r of this.list) { const o = r === me ? self : all.get(r.id); if (!o) { if (!r.state && r !== me) this.mark(r, 'quit', time); continue; } if (r !== me && o.quiet > 6 && !r.state) this.mark(r, 'quit', time); if (!r.state) { r.was = r.s; r.s += course.along(r, o.x, o.z) * this.set.side; } }
    if (!me.state) {
      if (me.s >= this.long) { const d = me.s - me.was, dt = time - (this.then ?? time); this.mineEnds('done', time - (d > .01 ? clamp((me.s - this.long) / d, 0, 1) * dt : 0)); }
      else if (this.set.kind === 'away' && time > 6 && Math.max(...this.list.filter(r => r.state !== 'quit' && r.state !== 'out').map(r => r.s)) - me.s > LEAD) this.mineEnds('out', time);
    } this.then = time;
    const open = this.list.filter(r => !r.state), done = this.list.some(r => r.state === 'done'); if (!open.length || open.length === 1 && !done || done && time > this.first + WAIT) this.over(t, time);
  }
  over(t, time) { this.phase = 'over'; this.until = t + SHOW; this.total = time; const [w] = this.order(), me = this.on.me(); if (w.id === me) { const n = (this.wins.get(me) ?? 0) + 1; this.wins.set(me, n); this.on.say({ do: 'won', n: 0, wins: n }); this.on.won?.(n); } }
  // First whoever has finished, by time; then those on the road, by how far they are; then whoever fell behind, the last one to do so first; then whoever left.
  order() { const rank = { done: 0, '': 1, out: 2, quit: 3 }; return [...this.list].sort((a, b) => rank[a.state] - rank[b.state] || (a.state === 'done' ? a.time - b.time : a.state ? b.time - a.time : b.s - a.s) || (a.id < b.id ? -1 : 1)); }

  // Keeps the car in its lane, level with the others, until the start. `car`: { x, z, fwd, right, v }.
  hands(car, out) {
    const { course, set } = this, r = this.mine, t = this.on.now() - this.t0 + HOLD, a = course.world.road(car.x, car.z, _q), should = set.v * t - r.back, p = { i0: set.i, at: set.i }, is = Number.isFinite(a.lat) ? course.along(p, car.x, car.z) * set.side : should, to = course.spot(set.i, set.side, Math.max(0, is) + 8 + car.v * .7, r.lat), x = to.x - car.x, z = to.z - car.z;
    const angle = Math.atan2(x * car.right.x + z * car.right.z, x * car.fwd.x + z * car.fwd.z), push = (set.v + clamp((should - is) * .8, -4, 4) - car.v) * .4; out.steer = clamp(angle * (5 - Math.min(3, car.v / 14)), -1, 1); out.throttle = clamp(push, 0, .9); out.brake = push < -.15 ? clamp(-push, 0, .8) : 0; out.handbrake = false; return out;
  }

  // On the highway racers stay within their three lanes: the shoulder and the openings in the middle are closed to them. After every step of the car.
  // The edge gives way to nobody, but takes speed as a barrier would, so that leaning on it through a bend is no way to win.
  keep(c, dt) {
    if (this.phase !== 'run' || this.mine.state) return 0; const { course, set } = this, q = course.world.road(c.pos.x, c.pos.z, _q), band = Number.isFinite(q.lat) && course.band(q.i), lat = q.lat * set.side; if (!band || lat < 0) return 0;
    const ax = q.dx * set.side, az = q.dz * set.side, on = Math.min(1, Math.abs(c.fwd.x * ax + c.fwd.z * az)), half = c.spec.width / 2 * on + c.spec.length / 2 * Math.sqrt(1 - on * on), over = lat + half - band[1], under = band[0] - lat + half, out = over > 0 ? 1 : under > 0 ? -1 : 0; if (!out) return 0;
    const nx = -az * out, nz = ax * out, by = Math.min(out > 0 ? over : under, 9 * dt), into = c.vel.x * nx + c.vel.z * nz; c.pos.x -= nx * by; c.pos.z -= nz * by; if (out > 0) this.edged = this.on.now() + 1.2;
    if (into > 0) { const v = c.vel.x * ax + c.vel.z * az, lose = Math.sign(v) * Math.min(Math.abs(v), into * .4); c.vel.x -= nx * into + ax * lose; c.vel.z -= nz * into + az * lose; const turn = turnTo(Math.atan2(-ax, -az) - Math.atan2(-c.fwd.x, -c.fwd.z)); if (Math.abs(turn) < 1) c.ang.y += turn * 6 * dt; } return out;
  }

  // What to show, in words. `key`: what the button is called.
  view(key) {
    const { on, phase } = this, t = on.now(), secs = Math.max(0, Math.ceil((this.until ?? 0) - t)), card = c => c ? `${c.car}, ${c.cls}, ${c.hp.toLocaleString('en-US')} hp` : ''; if (phase === 'idle') return null;
    if (phase === 'asking') return { head: 'Who wants to race?', line: typeName(this.plan.kind, this.plan.miles), rows: this.yes.map(y => ({ name: y.name, text: card(y.card) })), hint: this.yes.length ? `${key} to start now, or in ${secs} s` : `${key} to call it off (${secs})` };
    if (phase === 'asked' || phase === 'joined') return { head: `${this.ask.name} wants to race`, line: typeName(this.ask.kind, this.ask.miles), rows: [{ name: this.ask.name, text: card(this.ask.card) }, { name: 'You', me: true, text: card(on.card()) }], hint: phase === 'joined' ? 'You are in. Waiting for the others' : `${key} to join (${secs})` };
    if (phase === 'set') { const left = this.t0 - t; return { head: this.placed && left <= 3 ? String(Math.max(1, Math.ceil(left))) : 'Get ready', big: this.placed && left <= 3, line: typeName(this.set.kind, this.set.miles), rows: [] }; }
    const order = this.order(), me = this.mine, place = order.indexOf(me) + 1, wins = r => { const n = this.wins.get(r.id) ?? 0; return n ? `${n} ${n === 1 ? 'win' : 'wins'}` : ''; }, best = order[0].time, result = r => r.state === 'done' ? r === order[0] ? clockText(r.time) : `+${(r.time - best).toFixed(1)} s` : r.state === 'out' ? 'Left behind' : r.state === 'quit' ? 'Left' : phase === 'over' ? order[0] === r ? 'Won' : 'Did not finish' : farText(Math.max(0, this.long - r.s)) + ' to go';
    if (phase === 'over') return { over: true, head: place === 1 ? 'You won' : `${order[0].name} won`, line: `You were ${ORDINAL[place]} of ${order.length}`, rows: order.map((r, i) => ({ place: i + 1, name: r.name, me: r === me, text: result(r), more: wins(r) })), hint: `${key} for a rematch (${secs})` };
    if (me.state) return { over: true, head: me.state === 'out' ? 'Left behind' : `You finished ${ORDINAL[place]}`, line: 'Waiting for the others', rows: order.map((r, i) => ({ place: i + 1, name: r.name, me: r === me, text: result(r) })) };
    const go = t - this.t0 < 1.2, first = this.set.kind === 'away' ? order[0] === me ? order[1] : order[0] : null, gap = r => { const d = r.s - me.s; return r === me ? '' : r.state ? result(r) : `${farText(Math.abs(d))} ${d > 0 ? 'ahead' : 'behind'}`; };
    return { head: go ? 'Go' : `${ORDINAL[place]} of ${order.length}`, big: go, line: first ? `${farText(Math.abs(first.s - me.s))} ${first.s > me.s ? 'behind' : 'ahead'}, 1,000 ft wins` : `${farText(this.long - me.s)} to go`, bar: first ? clamp(Math.abs(first.s - me.s) / LEAD, 0, 1) : clamp(me.s / this.long, 0, 1), rows: order.map((r, i) => ({ place: i + 1, name: r.name, me: r === me, text: gap(r) })), hint: t < this.sure ? `${key} again to leave the race` : t < this.edged ? 'Stay in the three lanes' : '' };
  }
}
const tidy = c => ({ car: String(c?.car ?? '').slice(0, 40), cls: String(c?.cls ?? '').slice(0, 2), hp: clamp(Math.round(Number.isFinite(c?.hp) ? c.hp : 0), 0, 9999) });
