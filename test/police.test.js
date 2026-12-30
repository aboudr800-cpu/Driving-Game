// The police as drivers: the line they take, the way they find, how they turn round, what they see, and that they play fair.
import assert from 'node:assert/strict';
import test from 'node:test';
import { CARS, DEFAULT_MODS, fit, horsepower, STOCK } from '../src/cars.js';
import { dispatch } from '../src/police/chase.js';
import { POLICE, policeSpec } from '../src/police/cars.js';
import { Driver } from '../src/police/driver.js';
import { pattern } from '../src/police/lightbar.js';
import { LEVELS } from '../src/police/levels.js';
import { Roads, Route } from '../src/police/roads.js';
import { clearLine } from '../src/police/sight.js';
import { touch } from '../src/police/touch.js';
import { topSpeed, toSixty } from '../src/rating.js';
import { DEFAULT_TUNE, Vehicle } from '../src/vehicle.js';
import { map, random } from './police/run.js';

const roads = { highway: new Roads(map('highway')), canyon: new Roads(map('canyon')) }, base = fit(CARS.find(c => c.id === 'gtd'), STOCK), NONE = { steer: 0, throttle: 0, brake: 0, handbrake: false };
const start = (where, i, v, way = 1) => { const w = map(where), c = new Vehicle(base, w, { ...DEFAULT_TUNE }); c.launch(w.spawn(i, w.lanes(i).at(-1) * way), v); return c; };
function lap(where, i, level, seconds, way = 1) {
  const c = start(where, i, 18, way), d = new Driver(c, roads[where], LEVELS[level], random(3)); let far = 0, hit = 0, off = 0; d.goal.choose = () => 0;
  for (let n = 0; n < seconds * 240; n++) { if (n % 4 === 0) d.drive(1 / 60, []); c.hit = 0; c.step(d.state); hit = Math.max(hit, c.hit); far += c.vel.length() / 240; if (n % 24 === 0 && c.wheels.some(w => w.grounded && !w.paved)) off += .1; } return { v: far / seconds, hit, off };
}

test('every step up in level is a number that makes it harder', () => {
  const { easy, medium, hard } = LEVELS; for (const k of ['grip', 'line', 'look', 'gates', 'push', 'sight', 'side', 'guess', 'giveUp', 'cars', 'calls', 'power', 'wreck']) assert.ok(easy[k] <= medium[k] && medium[k] <= hard[k], k); for (const k of ['react', 'think', 'slip', 'margin', 'join', 'hold']) assert.ok(easy[k] >= medium[k] && medium[k] >= hard[k], k);
  assert.ok(hard.power > 1.1 && hard.power <= 1.35 && hard.tires <= 1.13, 'clearly more power than the player has, and a little more hold'); assert.ok(hard.ram > medium.ram && !easy.ram, 'Easy never leans on the player'); assert.ok(easy.top > 1 && easy.top < medium.top && medium.top < hard.top && hard.top < 1.2 && easy.slow < medium.slow && medium.slow < hard.slow);
  for (const l of [easy, medium, hard]) assert.ok(l.block && l.beside && l.wrongWay, 'every level boxes the player in');
});
test('the best line stays on the road and bends less than the road does', () => {
  const r = roads.canyon, w = r.world; for (const [k, s] of r.strips.entries()) { let line = 0, mid = 0; for (let j = 8; j < s.n - 8; j += 2) { const at = (i, by) => { const p = w.pts[i], d = w.dir[i]; return [p.x - d.z * by, p.z + d.x * by]; }, i = s.from + j, l = r.lines[k]; assert.ok(Math.abs(l[j]) < w.half[i] - .9, `point ${i}`); const bend = f => { const [a, b, c] = [-6, 0, 6].map(e => at(i + e, f(j + e))); const ux = b[0] - a[0], uz = b[1] - a[1], vx = c[0] - b[0], vz = c[1] - b[1]; return Math.atan2(ux * vz - uz * vx, ux * vx + uz * vz) ** 2; }; line += bend(e => l[e]); mid += bend(() => 0); } assert.ok(line < mid * .9, `strip ${k}: ${line} and ${mid}`); }
});
test('it finds the way from any road to any other, through junctions and through the openings in the middle barrier', () => {
  for (const r of Object.values(roads)) for (const a of r.strips.keys()) for (const b of r.strips.keys()) { const from = { strip: a, i: r.strips[a].from + 200, lat: 2 }, to = { strip: b, i: r.strips[b].from + 330 }, t = r.trip(from, to, 1); assert.ok(t.d > 0 && t.d < 40000, `${a} to ${b}: ${t.d}`); assert.equal(!!t.meet, a !== b && t.meet !== null); const l = r.lay(new Route(), from, 1, to, 1, 300, 1); assert.ok(l.n > 40); for (let i = 1; i < l.n; i++) assert.ok(Math.hypot(l.x[i] - l.x[i - 1], l.z[i] - l.z[i - 1]) < 9, `a jump at ${i} from ${a} to ${b}`); }
});
for (const where of ['highway', 'canyon']) test(`${where}: drives clean at every level, and none of them dawdles`, () => {
  for (const [i, way] of where === 'highway' ? [[400, 1], [5000, -1]] : [[3000, 1], [9700, 1], [12900, -1]]) { const [e, m, h] = ['easy', 'medium', 'hard'].map(l => lap(where, i, l, 25, way)); for (const q of [e, m, h]) assert.ok(q.hit < .8 && q.off < 1.5, `from ${i}: touched at ${q.hit}, off the road for ${q.off} s`); assert.ok(m.v > e.v - .3 && h.v > m.v - .3 && h.v > e.v - .3, `from ${i}: ${e.v} ${m.v} ${h.v}`); }
});
test('it turns round by itself, from standing and at speed, also on a narrow road', () => {
  for (const [where, i] of [['highway', 900], ['canyon', 9900], ['canyon', 3000]]) for (const v of [0, 28]) { const c = start(where, i, v), d = new Driver(c, roads[where], LEVELS.hard, random(1)); d.goal.way = -1; let n = 0; for (; n < 240 * 12 && !(n > 240 && Math.abs(d.turned) < .3 && c.speed > 8); n++) { if (n % 4 === 0) d.drive(1 / 60, []); c.step(d.state); } assert.ok(n < 240 * 11, `${where} ${i} at ${v} m/s took too long`); }
});
test('it goes round what stands in the way and stops behind what fills the road', () => {
  const c = start('highway', 900, 40), w = map('highway'), d = new Driver(c, roads.highway, LEVELS.medium, random(2)), block = lat => { const p = w.pts[945], e = w.dir[945]; return { x: p.x - e.z * lat, y: p.y, z: p.z + e.x * lat, vx: 0, vz: 0, fx: e.x, fz: e.z, length: 5, width: 2 }; };
  const one = [block(10.4)]; let near = 9; for (let n = 0; n < 240 * 7; n++) { if (n % 4 === 0) d.drive(1 / 60, one); c.step(d.state); near = Math.min(near, Math.hypot(c.pos.x - one[0].x, c.pos.z - one[0].z)); } assert.ok(near > 2 && w.road(c.pos.x, c.pos.z).i > 960, `${near} m`);
  const q = start('highway', 900, 30), e = new Driver(q, roads.highway, LEVELS.medium, random(2)), wall = [1.4, 4, 6.6, 9.2, 11.8, 14.4].map(block); for (let n = 0; n < 240 * 14; n++) { if (n % 4 === 0) e.drive(1 / 60, wall); q.step(e.state); } const s = (945 - w.road(q.pos.x, q.pos.z).i) * 4; assert.ok(q.vel.length() < 1 && s > 3 && s < 40, `stands ${s} m in front of it at ${q.vel.length()} m/s`);
});
test('nobody sees through a mountain, but along a tunnel they do', () => {
  const w = map('canyon'), t = w.tunnels.reduce((a, b) => b.to - b.from > a.to - a.from ? b : a), p = w.pts[t.from - 25], q = w.pts[t.to + 25], a = w.pts[t.from + 12], b = w.pts[t.from + 22]; assert.ok(!clearLine(w, p.x, p.y + 1, p.z, q.x, q.y + 1, q.z) || t.to - t.from < 40); assert.ok(clearLine(w, a.x, a.y + 1, a.z, b.x, b.y + 1, b.z));
  let hidden = 0; for (let i = 100; i < 9000; i += 300) { const p = w.pts[i], q = w.pts[i + 130]; if (!clearLine(w, p.x, p.y + 1, p.z, q.x, q.y + 1, q.z)) hidden++; } assert.ok(hidden > 8, `${hidden} of 30 places hide a car 400 m on`);
});
// Seconds from 60 to 120 mph on a flat road: what counts in a chase, more than getting away from a standstill.
const FLAT = { spawn: () => ({ x: 0, z: 0, yaw: 0 }), sample: (x, z, o = {}) => Object.assign(o, { h: 0, paved: true }), normal: (x, z, o) => o.set(0, 1, 0), rail: (x, z, o) => { o.depth = 0; return o; } };
const rolling = s => { const c = new Vehicle(s, FLAT, { ...DEFAULT_TUNE }); c.launch({ x: 0, z: 0, yaw: 0 }, 26.8); let n = 0; while (c.vel.length() < 53.6 && n < 9600) { c.step({ ...NONE, throttle: 1 }); n++; } return n / 240; };
test('each police car has its own character, and follows the player’s car as far as its level says', () => {
  for (const { id } of CARS) { const mine = fit(CARS.find(c => c.id === id), DEFAULT_MODS[id]), t = rolling(mine), v = topSpeed(mine), [suv, charger, viper] = [['explorer', 'easy'], ['charger', 'medium'], ['viper', 'hard']].map(([k, l]) => dispatch(policeSpec(k), mine, DEFAULT_TUNE, LEVELS[l])), q = rolling(viper), c = rolling(charger); assert.ok(q > t * .65 && q < t * 1.3, `${id}: ${q} s next to ${t}`); assert.ok(topSpeed(viper) < v * 1.24, `${id}: ${topSpeed(viper)} mph next to ${v}`);
    assert.ok(c < t * 1.35 && charger.grip < viper.grip && charger.mass > viper.mass, `${id}: the Charger is quick and heavy`); assert.ok(rolling(suv) > q, `${id}: the Explorer is the slowest`);
    for (const [s, l] of [[suv, 'easy'], [charger, 'medium'], [viper, 'hard']]) assert.ok(Math.abs(topSpeed(s) / v / LEVELS[l].top - 1) < .025, `${id}, ${l}: ${topSpeed(s)} mph next to ${v}`); }
});
test('faster cars meet faster police, and slower ones slower police', () => {
  const bmw = CARS.find(c => c.id === 'm4'); for (const [kind, l] of [['explorer', 'easy'], ['charger', 'medium'], ['viper', 'hard']]) { let hp = 0, mph = 0; for (const engine of [0, 1, 2, 3, 4]) { const s = dispatch(policeSpec(kind), fit(bmw, { ...STOCK, engine }), DEFAULT_TUNE, LEVELS[l]); assert.ok(horsepower(s) > hp * 1.1 && topSpeed(s) > mph + 5, `${kind}, engine ${engine}: ${horsepower(s)} hp, ${topSpeed(s)} mph`); hp = horsepower(s); mph = topSpeed(s); }
    const mine = fit(bmw, STOCK), weak = dispatch(policeSpec(kind), mine, { ...DEFAULT_TUNE, power: .6 }, LEVELS[l]), full = dispatch(policeSpec(kind), mine, DEFAULT_TUNE, LEVELS[l]); assert.ok(horsepower(weak) < horsepower(full) * .65 && topSpeed(weak) < topSpeed(full) * .9, `${kind}: slower for a slower car`); }
});
test('as they left the factory they do about what the real ones do', () => {
  const f = k => { const s = policeSpec(k); return { hp: horsepower(s), top: topSpeed(s), sixty: toSixty(s) }; }, near = (a, b, by, what) => assert.ok(Math.abs(a - b) <= by, `${what}: ${a}, should be about ${b}`); const [c, h, v] = ['explorer', 'charger', 'viper'].map(f); near(c.hp, 285, 15, 'Explorer hp'); near(h.hp, 712, 25, 'Charger hp'); near(v.hp, 640, 25, 'Viper hp'); near(c.top, 136, 9, 'Explorer mph'); near(h.top, 204, 15, 'Charger mph'); near(v.top, 206, 15, 'Viper mph'); near(c.sixty, 7.3, 1.2, 'Explorer s'); near(h.sixty, 3.8, .8, 'Charger s'); near(v.sixty, 3.5, .8, 'Viper s');
  for (const l of Object.values(LEVELS)) for (const k of l.fleet) assert.ok(POLICE[k], k);
});
test('two driven cars push each other apart and nothing is gained by it', () => {
  const a = start('highway', 900, 30), b = start('highway', 900, 24), f = b.fwd; a.step(NONE); b.step(NONE); a.pos.copy(b.pos).addScaledVector(f, -4.7); const M = a.spec.mass, before = a.vel.clone().add(b.vel), energy = a.vel.lengthSq() + b.vel.lengthSq(), hit = touch(a, b); assert.ok(hit > 3); assert.ok(a.vel.clone().add(b.vel).distanceTo(before) < 1e-6 * M); assert.ok(a.vel.lengthSq() + b.vel.lengthSq() <= energy + .1); assert.ok(b.vel.length() > 25);
});
test('the light bar flashes on both sides in turn, never stays dark for long, and never leaves a side out', () => {
  const o = {}, X = [-.9, -.5, -.1, .1, .5, .9]; let dark = 0, worst = 0; const sum = [0, 0]; for (let t = 0; t < 15; t += .01) { let any = 0; X.forEach((x, k) => { pattern(t, x, k, true, o); assert.ok(o.level >= 0 && o.level <= 1); any = Math.max(any, o.level); if (!o.white) sum[x < 0 ? 0 : 1] += o.level; }); dark = any < .1 ? dark + .01 : 0; worst = Math.max(worst, dark); } assert.ok(worst < .2, `dark for ${worst} s`); assert.ok(sum[0] / sum[1] > .85 && sum[0] / sum[1] < 1.18, sum.join());
});
