// Whole chases without a picture: runaways of different kinds against each level, on both maps. The bounds are wide enough for luck and narrow enough to notice when a level stops being itself.
// To compare the levels properly, with many more chases: tools/police.sh "highway canyon" "easy medium hard" "calm quick reckless tricky" 5 150
import assert from 'node:assert/strict';
import test from 'node:test';
import { CARS, fit, STOCK } from '../src/cars.js';
import { Chase } from '../src/police/chase.js';
import { Traffic } from '../src/traffic.js';
import { DEFAULT_TUNE, STEP, Vehicle } from '../src/vehicle.js';
import { chase, map, random } from './police/run.js';

for (const where of ['highway', 'canyon']) test(`${where}: Easy trails a quick driver, and Hard stays on them`, () => {
  const e = chase({ where, level: 'easy', kind: 'quick', seed: 1, seconds: 150 }), h = chase({ where, level: 'hard', kind: 'quick', seed: 1, seconds: 45 }); assert.ok(e.end !== 'caught' && e.gap > h.gap * 1.3, `Easy: ${e.end}, ${e.gap} m behind, Hard ${h.gap} m`); assert.ok(h.end !== 'lost', 'Hard lost them'); assert.ok(h.seen > h.time * .8, `Hard saw them ${h.seen} of ${h.time} s`); assert.ok(h.gap < 200, `${h.gap} m behind`);
  assert.ok(h.hits < 7, `${h.hits} crashes in ${h.miles} miles`); assert.ok(h.off < h.time * .25); assert.ok(h.ms < .8, `${h.ms} ms per step`);
});
test('on the highway Hard catches up with someone flat out and stays there', () => {
  let near = 0, all = 0, gap = 0; for (const [seed, id] of [[1, 'm4'], [2, 'gt2rs'], [3, 'svj']]) chase({ where: 'highway', level: 'hard', kind: 'quick', id, seed, seconds: 60, watch: (n, car, c) => { if (n % 24 || n < 240 * 15) return; const g = Math.min(999, ...c.units.filter(u => !u.out).map(u => u.near)); all++; gap += g; if (g < 40) near++; } });
  assert.ok(near > all * .5, `within 40 m only ${(100 * near / all).toFixed(0)}% of the time`); assert.ok(gap / all < 90, `${(gap / all).toFixed(0)} m behind`);
});
test('Hard brings an ordinary driver to a stop', () => { const ends = []; for (let seed = 1; seed <= 4 && !ends.includes('caught'); seed++) ends.push(chase({ where: 'canyon', level: 'hard', kind: 'tricky', seed, seconds: 170 }).end); assert.ok(ends.includes('caught'), ends.join()); }); // about six in ten are caught within that time, so one or two that get away say nothing
test('a player who stops is caught, at every level', () => {
  const w = map('highway'); for (const level of ['easy', 'medium', 'hard']) { const c = new Vehicle(fit(CARS[0], STOCK), w, { ...DEFAULT_TUNE }), t = new Traffic(w, random(4)), p = new Chase(w, t, { level, rnd: random(5) }); t.amount = .5; c.launch(w.spawn(3000, 10.4), 25); p.begin(c); let n = 0; for (; n < 240 * 40 && p.active; n++) { c.step({ steer: 0, throttle: 0, brake: c.speed > .3 ? .6 : 0, handbrake: c.speed < 1 }); t.step(STEP, c, p.cars); p.step(STEP, c); } assert.equal(p.state, 'caught', `${level}: ${p.state}`); }
});
test('a car nobody drives is stopped and not pushed along, at every level, even against the barrier', () => { // the police once shoved it down the road from behind and never arrested anyone; and whoever rolled along the barrier was let through
  const w = map('highway'); for (const [level, seed, id, most] of [['easy', 2, 'm4', 60], ['medium', 3, 'gt2rs', 60], ['hard', 1, 'nismo', 60], ['hard', 4, 'm4', 100]]) {
    const c = new Vehicle(fit(CARS.find(o => o.id === id), STOCK), w, { ...DEFAULT_TUNE }), t = new Traffic(w, random(seed)), p = new Chase(w, t, { level, rnd: random(seed + 50) }), i = [400, 2500, 5200, 8000, 10600][seed % 5]; t.amount = .5; c.launch(w.spawn(i, w.lanes(i)[1]), 38); for (let k = 0; k < 30; k++) t.step(.1, c); t.clear(c.pos.x, c.pos.z, 25); p.begin(c);
    let push = 0, n = 0; for (; n < 240 * most && p.active; n++) { c.step({ steer: 0, throttle: 0, brake: 0, handbrake: false }); t.step(STEP, c, p.cars); const v = c.vel.length(); p.step(STEP, c); push += Math.max(0, c.vel.length() - v); } assert.equal(p.state, 'caught', `${level} ${id}: ${p.state} after ${most} s, ${c.vel.length()} m/s`); assert.ok(push < 8, `${level} ${id}: pushed on by ${push} m/s in all`); }
});
test('no police car ever moves in any way but by driving, and none joins in plain sight close by', () => {
  const was = new Map(); let far = 0, fast = 0; chase({ where: 'canyon', level: 'hard', kind: 'quick', seed: 2, seconds: 50, watch: (n, car, c) => { for (const u of c.units) { const p = u.car.pos, o = was.get(u.id); if (o) { far = Math.max(far, Math.hypot(p.x - o.x, p.z - o.z)); } else { assert.ok(n < 9 || Math.hypot(p.x - car.pos.x, p.z - car.pos.z) > 100, 'joined too close'); was.set(u.id, { x: 0, z: 0 }); } Object.assign(was.get(u.id), { x: p.x, z: p.z }); fast = Math.max(fast, u.car.vel.length()); } } }); assert.ok(far < .9, `${far} m in one step`); assert.ok(fast < 105);
});
test('a patrol notices someone speeding, and nobody else', () => {
  const w = map('highway'); for (const [v, state] of [[28, 'patrol'], [62, 'seen']]) { const c = new Vehicle(fit(CARS[0], STOCK), w, { ...DEFAULT_TUNE }), t = new Traffic(w, random(8)), p = new Chase(w, t, { level: 'medium', rnd: random(9) }); t.amount = .3; c.launch(w.spawn(3000, 6.8), v); p.patrol(c); assert.equal(p.units.length, 1); const at = p.units[0].car.pos, q = { ...w.road(at.x, at.z) }, s = w.step(q.i, -40 * Math.sign(q.lat)); c.launch(w.spawn(s, 6.8 * Math.sign(q.lat)), v); for (let n = 0; n < 240 * 6 && p.state === 'patrol'; n++) { t.step(STEP, c, p.cars); p.step(STEP, c); const f = w.road(c.pos.x, c.pos.z), g = w.step(f.i, Math.sign(q.lat)), d = w.pts[g]; c.pos.addScaledVector(c.vel, STEP); } assert.equal(p.state, state, `at ${v} m/s`); }
});
