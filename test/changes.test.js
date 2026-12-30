// Things players asked for: closer passes, handbrake revs, windows, pops, the clock on the wall.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { overrun } from '../src/overrun.js';
import { CARS, enginesOf, fit as mod, STOCK } from '../src/cars.js';
import { burn, scale } from '../src/gauge.js';
import { boom, inTube } from '../src/camera.js';
import { besideTube, LOUDEST, Music, tubeLoud } from '../src/music.js';
import { Pane } from '../src/pane.js';
import { carHull, hull } from '../src/shapes.js';
import { overlap, Traffic } from '../src/traffic.js';
import { DEFAULT_TUNE, STEP, Vehicle } from '../src/vehicle.js';
import { beside, carry, facing, spill } from '../src/voice.js';
import { packCar, readCar } from '../src/wire.js';
import { LANES, RAIL, World } from '../src/world.js';

const world = new World(), fit = (id, mods) => mod(CARS.find(c => c.id === id), mods), go = { steer: 0, throttle: 0, brake: 0, handbrake: false };
const at = (x, z, name, hw, hl, yaw = 0) => ({ x, z, yaw, hw, hl, hull: hull(name) });

test('outlines let cars pass closer than plain boxes, but still touch when they really meet', () => {
  const a = at(0, 0, 'm4', .95, 2.4), gap = 1.0 + .88; assert.equal(overlap(a, at(gap + .03, 0, 'sedan', .9, 2.31)), null); assert.ok(overlap(a, at(gap - .06, 0, 'sedan', .9, 2.31)));
  // Nose corner to tail corner: boxes overlap, the rounded corners do not.
  const c = at(1.55, -4.45, 'sedan', .9, 2.31); assert.equal(overlap(a, c), null); assert.ok(overlap({ ...a, hull: null }, { ...c, hull: null }));
  const h = overlap(a, at(1.7, .4, 'sedan', .9, 2.31)); assert.ok(h.nx > .9 && h.depth > .1 && h.depth < .3 && h.x > .7 && h.x < 1.1, JSON.stringify(h));
});
test('every outline is convex and as wide as its model', () => {
  for (const n of ['m4', 'svj', 'trackhawk', 'mclaren', 'gt2rs', 'nismo', 'rx7', 'nascar', 'gtd', 'sedan', 'hatch', 'suv', 'pickup', 'van', 'semi', 'trailer']) { const H = hull(n); let side = 0; H.forEach((p, i) => { const q = H[(i + 1) % H.length], r = H[(i + 2) % H.length], d = (q[0] - p[0]) * (r[1] - q[1]) - (q[1] - p[1]) * (r[0] - q[0]); if (Math.abs(d) < 1e-4) return; assert.ok(!side || d * side > 0, `${n} ${i}`); side = d; }); }
  for (const id of ['m4', 'svj', 'trackhawk', 'mclaren', 'gt2rs', 'nismo', 'rx7', 'nascar', 'gtd']) assert.ok(carHull(fit(id, STOCK)).length > 8);
});
test('a semi is solid along its cab and trailer, on bends too', () => {
  const t = new Traffic(world, () => .5); t.step(STEP, { pos: world.spawn(3000, 5), vel: { x: 0, y: 0, z: 0 }, spec: fit('m4', STOCK), fwd: { x: 0, z: -1 }, ang: {} }, []); const c = { ...t.list[0], kind: 'semi', heavy: true, rig: true, length: 20.6, width: 2.6 }, [a, b] = t.bodies(c); const d = Math.hypot(a.x - b.x, a.z - b.z); assert.ok(d > 9.5 && d < 10.1, `${d}`);
});
test('the handbrake lowers the revs a little and never drops to idle', () => {
  for (const id of ['m4', 'svj', 'trackhawk', 'mclaren', 'gt2rs', 'nismo', 'rx7', 'nascar', 'gtd']) { const c = new Vehicle(fit(id, STOCK), world), p = world.spawn(3000, 5); c.place(p); while (c.speed < 32) c.step({ ...go, throttle: 1 }); for (let i = 0; i < 60; i++) c.step({ ...go, throttle: .3 }); const was = c.rpm, gear = c.gear; let low = 1e9; for (let i = 0; i < .7 / STEP; i++) { c.step({ ...go, handbrake: true }); low = Math.min(low, c.rpm); } assert.ok(low > was * .6 && low > c.spec.idle * 1.5, `${id} fell from ${was} to ${low}`); assert.ok(c.rpm < was, `${id} did not drop`); assert.equal(c.gear, gear); }
});
test('the window runs all the way on a tap and stops where a held button is let go', () => {
  const p = new Pane(); p.press(); for (let i = 0; i < 200; i++) p.update(1 / 60, i < 5); assert.equal(p.at, 1); p.press(); for (let i = 0; i < 60; i++) p.update(1 / 60, true); p.update(1 / 60, false); const at = p.at; assert.ok(at > .5 && at < .7, `${at}`); for (let i = 0; i < 60; i++) p.update(1 / 60, false); assert.equal(p.at, at); p.set(0); for (let i = 0; i < 200; i++) p.update(1 / 60, false); assert.equal(p.at, 0);
});
test('open windows carry voices and music further and clearer', () => { for (const f of [carry, spill]) for (const d of [3, 15, 35]) { assert.ok(f(d, 1).loud > f(d, .5).loud && f(d, .5).loud > f(d, 0).loud); assert.ok(f(d, 1).top > f(d, 0).top * 1.5); assert.equal(f(95, 1).loud, 0); } });
test('a friend’s video fades with every metre and is never at full just because he is close', () => { let was = 2; for (let d = 1; d < 90; d += 4) { const v = beside(d, 0); assert.ok(v < was || d < 4); assert.ok(v < .9); was = v; } assert.ok(beside(3) > beside(12) * 1.4 && beside(12) > beside(30) * 1.8 && beside(30) > beside(60) * 1.8); assert.equal(beside(90), 0); });
test('friends see how far down the window is', () => { const c = new Vehicle(fit('svj', STOCK), world); c.place(world.spawn(3000, 5)); c.window = .4; const o = readCar(packCar(c, 1, { brake: false, beams: true, near: false, radio: false, channel: 1, jump: 1 })); assert.ok(Math.abs(o.window - .4) < .01); });

// The popping logic on its own, without a sound card: it runs on its own 120 a second clock.
function drive(mods, script, long, hard) { const spec = fit('m4', mods), e = {}, car = { throttle: 0, pedal: 0, blip: 0, bangs: [] }, pops = []; let seed = 7; Object.assign(e, { spec, car, long, hard, heat: 0, slow: 0, wait: 0, burst: 0, press: 0, random: () => (seed = (seed * 16807) % 2147483647) / 2147483647, pop: (t, l) => pops.push([t, l]) }); for (let i = 0; i < 6 * 120; i++) { const t = i / 120, s = script(t); car.pedal = s.pedal; car.blip = s.blip ?? 0; overrun(e, car, s.r, s.v, t); } return pops; }
const lift = t => t < 2 ? { pedal: 1, r: .5 + t * .2, v: 30 + t * 4 } : { pedal: 0, r: Math.max(.2, .9 - (t - 2) * .12), v: 38 - (t - 2) * 2, blip: t > 3.5 && t < 3.55 ? 1 : 0 };
test('pops come when the gas is let go and on the way down the gears, never on the gas', () => {
  const race = drive({ ...STOCK, exhaust: true }, lift), road = drive(STOCK, lift); for (const p of [race, road]) { assert.ok(p.length > 0); assert.ok(p.every(x => x[0] >= 2)); }
  assert.ok(race.some(x => x[0] < 2.4)); assert.ok(race.some(x => x[0] > 3.49 && x[0] < 3.75), 'nothing on the downshift'); assert.ok(race.length > road.length); assert.ok(Math.max(...race.map(x => x[1])) > Math.max(...road.map(x => x[1])));
  assert.equal(drive(STOCK, () => ({ pedal: 0, r: .5, v: 20 })).length, 0);
});
test('the player sets how long the exhaust goes on popping', () => { const coast = t => ({ ...lift(t), blip: 0 }), last = s => { const p = drive({ ...STOCK, exhaust: true }, coast, s); return [p.length, p.at(-1)[0] - 2]; }, [a, b, c] = [.5, 2, 12].map(last); assert.ok(a[1] <= .52 && b[1] > .8 && b[1] <= 2.02 && c[1] > 2.5, `${[a, b, c]}`); assert.ok(a[0] < b[0] && b[0] < c[0]); });
test('the player sets how aggressive the exhaust is', () => { const of = h => { const p = drive({ ...STOCK, exhaust: true }, lift, 6, h); return [p.length, p.reduce((s, x) => s + x[1], 0) / (p.length || 1)]; }, [none, mild, normal, wild] = [0, .3, 1, 2].map(of); assert.equal(none[0], 0); assert.ok(mild[0] < normal[0] && normal[0] < wild[0], `${[mild, normal, wild]}`); assert.ok(mild[1] < normal[1] && normal[1] < wild[1], `${[mild, normal, wild]}`); });
test('the driver sits the same way in every car', () => { for (const s of CARS) assert.equal(s.gaze, undefined); });

test('every car does donuts on full gas and full lock, stays in the car park, and stops when you brake', () => {
  for (const id of ['m4', 'svj', 'trackhawk', 'mclaren', 'gt2rs', 'nismo', 'rx7', 'nascar', 'gtd']) for (const lock of [1, -1]) { const c = new Vehicle(fit(id, STOCK), world), p = world.spawn(); c.place(p); let turned = 0, rpm = 0, n = 0, slide = 0, far = 0; const mid = { x: 0, z: 0 };
    for (let i = 0; i < 9 / STEP; i++) { c.step({ ...go, throttle: 1, steer: lock }); if (i * STEP > 2) { turned += c.ang.y * STEP; rpm += c.rpm; slide += c.slideSound; n++; } far = Math.max(far, Math.hypot(c.pos.x - p.x, c.pos.z - p.z)); assert.ok(c.up.y > .95, `${id} tipped`); }
    assert.ok(-turned * lock > 2 * Math.PI, `${id} only turned ${turned}`); assert.ok(rpm / n > c.spec.redline * .6, `${id} revs ${rpm / n}`); assert.ok(slide / n > .4, `${id} slide ${slide / n}`); assert.ok(far < 30, `${id} wandered ${far} m`); assert.ok(c.gear <= 2);
    for (let i = 0; i < 2.5 / STEP; i++) c.step({ ...go, brake: .3 }); assert.ok(Math.abs(c.ang.y) < .3, `${id} still spinning ${c.ang.y}`); }
});
test('in a donut the pedal sets the revs and the spin, and the revs settle below the limiter', () => {
  for (const id of ['m4', 'svj', 'trackhawk', 'mclaren', 'gt2rs', 'nismo', 'rx7', 'nascar', 'gtd']) { const seen = [.3, .6, 1].map(gas => { const c = new Vehicle(fit(id, STOCK), world); c.place(world.spawn()); let rpm = 0, spin = 0, low = 1e9, high = 0, n = 0; for (let i = 0; i < 7 / STEP; i++) { c.step({ ...go, steer: 1, throttle: i * STEP < .8 ? Math.max(gas, .7) : gas }); if (i * STEP > 3) { rpm += c.rpm; spin -= c.ang.y; n++; low = Math.min(low, c.rpm); high = Math.max(high, c.rpm); } } assert.ok(high - low < 300 && high < c.spec.redline * .95, `${id} revs ${low} to ${high}`); return [rpm / n, spin / n]; });
    for (const i of [0, 1]) { assert.ok(seen[i + 1][0] > seen[i][0] + 700, `${id} revs ${seen}`); assert.ok(seen[i + 1][1] > seen[i][1] + .05, `${id} spin ${seen}`); } assert.ok(seen[2][1] > 1.8 && seen[0][1] > .7, `${id} spin ${seen}`); }
});
test('pulling away with a little steering, or turning hard at speed, is not a donut', () => { for (const id of ['m4', 'svj', 'trackhawk', 'mclaren', 'gt2rs', 'nismo', 'rx7', 'nascar', 'gtd']) { const c = new Vehicle(fit(id, STOCK), world); c.place(world.spawn(3000, 2.4)); for (let i = 0; i < 480; i++) { c.step({ ...go, throttle: 1, steer: .25 }); assert.equal(c.donut, 0); } const f = new Vehicle(fit(id, STOCK), park); f.launch({ x: 0, z: 0, yaw: 0 }, 17); for (let i = 0; i < 60; i++) { f.step({ ...go, throttle: 1, steer: 1 }); assert.equal(f.donut, 0); } } });
test('the whole volume slider works on YouTube, up to its own full volume', () => { assert.equal(tubeLoud(LOUDEST), 1); assert.ok(tubeLoud(.4) > .5 && tubeLoud(1.2) > tubeLoud(.8) && tubeLoud(0) === 0); });
test('the game steps back while a YouTube video plays, and only then', () => {
  assert.ok(tubeLoud(.6) > .85, 'loud at the volume everyone starts with'); assert.equal(besideTube(0), 1); assert.ok(besideTube(.6) < .62 && besideTube(LOUDEST) >= .3 && besideTube(1.2) < besideTube(.6));
  const room = o => Object.getOwnPropertyDescriptor(Music.prototype, 'room').get.call({ source: 'youtube', playing: true, held: false, volume: .6, boost: 1, tube: { state: 1 }, ...o });
  assert.equal(room({}), besideTube(.6)); for (const o of [{ source: 'radio' }, { playing: false }, { held: true }, { tube: { state: 3 } }, { volume: 0 }]) assert.equal(room(o), 1);
});

test('arriving beside a friend at speed keeps all four wheels on the road, uphill, downhill and in bends', () => {
  const hop = go2 => { let worst = 0; for (const id of ['m4', 'svj', 'trackhawk', 'mclaren', 'gt2rs', 'nismo', 'rx7', 'nascar', 'gtd']) for (let i = 200; i < world.n; i += 397) for (const v of [15, 45]) { const c = new Vehicle(fit(id, STOCK), world); go2(c, world.spawn(i, 6.8), v); for (let k = 0; k < .6 / STEP; k++) { c.step({ ...go, throttle: .2 }); const h = c.pos.y - world.sample(c.pos.x, c.pos.z).h - c.spec.cgHeight; worst = Math.max(worst, Math.abs(h)); } } return worst; };
  const now = hop((c, p, v) => c.launch(p, v)), before = hop((c, p, v) => { c.place(p); c.vel.set(-Math.sin(p.yaw) * v, 0, -Math.cos(p.yaw) * v); for (const w of c.wheels) w.omega = v / c.spec.wheelRadius; });
  assert.ok(now < .06, `hops ${now} m, was ${before}`); assert.ok(before > now * 1.5, `${before} against ${now}`);
});

test('the chase camera stays inside the tunnel from every angle', () => {
  assert.ok(world.tunnels.length); const q = {}; let moved = 0; for (const t of world.tunnels) for (let i = t.from + 6; i < t.to - 6; i += 9) for (const lane of [3.2, 6.8, 10.4, 13.8, -3.2, -13.8]) for (let a = 0; a < 6.28; a += .4) for (const up of [.5, 2, 5, 9]) {
    const c = world.spawn(world.at(i), lane), car = { x: c.x, z: c.z }, y = world.sample(c.x, c.z).h, p = { x: c.x + Math.sin(a) * 8, y: y + up, z: c.z + Math.cos(a) * 8 }, was = { ...p }; inTube(p, car, world); if (Math.hypot(p.x - was.x, p.y - was.y, p.z - was.z) > .01) moved++;
    world.road(p.x, p.z, q); const h = p.y - q.y - q.lat * q.bank, x = q.lat * Math.sign(lane) - 8.15; assert.ok(h > .3 && h < 5.9 && Math.abs(x) < 7.75 - .1, `${i} ${lane} ${a}: ${x} ${h}`); }
  assert.ok(moved > 100); const o = world.spawn(world.at(300), 6.8), p = { x: o.x + 5, y: 60, z: o.z }; if (world.kind[300] !== 1) { inTube(p, o, world); assert.equal(p.x, o.x + 5); }
});

// On a big empty car park, so nothing but the car itself decides how it ends.
const park = { slick: 1, sample: (x, z, o = {}) => Object.assign(o, { h: 0, paved: true }), normal: (x, z, o) => o.set(0, 1, 0), rail: (x, z, o = {}) => Object.assign(o, { depth: 0 }), spawn: () => ({ x: 0, z: 0, yaw: 0 }), road: () => ({ lat: 0, i: 0 }) };
const run = (id, mods, secs, f, each = () => {}) => { const c = new Vehicle(fit(id, mods), park); for (let i = 0; i < secs / STEP; i++) { const [steer, throttle, brake = 0] = f(i * STEP); c.step({ steer, throttle, brake, handbrake: false }); each(c, i * STEP); } return c; };
const FULL = { ...STOCK, engine: 2, exhaust: true, wing: true, wide: true, lowered: true, wheels: true };
test('a full-gas start with the wheel turned slides out and keeps moving, instead of spinning on the spot', () => { for (const { id } of CARS) for (const mods of [STOCK, FULL]) for (const lock of [.6, 1]) { let most = 0, slow = 99; run(id, mods, 6, () => [lock, 1], (c, t) => { const b = Math.abs(Math.atan2(c.vel.dot(c.right), c.vel.dot(c.fwd))); if (t > 1) most = Math.max(most, b); if (t > 2) slow = Math.min(slow, c.vel.length()); }); assert.ok(most < 1.6, `${id} came round to ${most}`); assert.ok(slow > 3, `${id} slowed to ${slow}`); } });
test('easing the wheel in a drift lets the car come back gently, and the player sets how hard it is pulled back', () => {
  for (const { id } of CARS) { const [none, soft, hard] = [0, .4, 1].map(snap => { const c = new Vehicle(fit(id, STOCK), park, { ...DEFAULT_TUNE, snap }); c.launch({ x: 0, z: 0, yaw: 0 }, 22); let most = 0, at = 0; for (let i = 0; i < 2.2 / STEP; i++) { const t = i * STEP; c.step({ steer: t < 1.5 ? 1 : .2, throttle: t < .3 ? .3 : .85, brake: 0, handbrake: t > .3 && t < .8 }); most = Math.max(most, Math.abs(c.beta)); at = Math.abs(c.beta); } return [most, at]; });
    assert.ok(none[1] > soft[1] && soft[1] > hard[1] + .08, `${id} ${[none, soft, hard]}`); assert.ok(soft[0] < 1.15, `${id} came round to ${soft[0]}`); }
});
test('after a donut the car still has its power: straight ahead, the other way round, or caught on opposite lock', () => { for (const { id } of CARS) for (const mods of [STOCK, FULL]) { for (const after of [0, -.4]) { const c = run(id, mods, 6, t => [t < 3 ? 1 : after, 1]); assert.ok(c.vel.length() > 10, `${id} ${after} only ${c.vel.length()}`); } const c = run(id, mods, 7, t => [t < 3 ? 1 : -1, 1]); assert.ok(c.ang.y > 1.2 && c.vel.length() > 3, `${id} other way ${c.ang.y} ${c.vel.length()}`); } });
test('both pedals down is a burnout: the car stays put, the rear tyres spin and smoke, and it pulls away when the brake is let go', () => { for (const { id } of CARS) for (const mods of [STOCK, FULL]) { const c = run(id, mods, 4, t => [0, 1, t < .3 ? 0 : 1]); assert.ok(c.vel.length() < .5 && Math.abs(c.pos.z) < 4, `${id} moved ${c.pos.z} at ${c.vel.length()}`); assert.ok(c.wheels[2].slide > .8 && c.wheels[3].slide > .8 && c.wheels[0].omega < 1); assert.ok(c.rpm > c.spec.redline * .7 && c.rpm < c.spec.redline * .97, `${id} revs ${c.rpm}`); for (let i = 0; i < 2 / STEP; i++) c.step({ ...go, throttle: 1 }); assert.ok(c.speed > 10); } });

test('every car has its model, sound, outline and lamps', async () => { const { existsSync, readFileSync } = await import('node:fs'), { SPOTS } = await import('../src/shapes.js'); for (const { id } of CARS) { assert.ok(existsSync(new URL(`../src/models/${id}.bin`, import.meta.url)), id); assert.ok(hull(id).length > 6 && SPOTS[id].tips.length); }
  for (const id of ['mclaren']) { const j = JSON.parse(readFileSync(new URL(`../src/engines/${id}.json`, import.meta.url))); for (const v of ['inside', 'outside']) for (const off of [false, true]) { const l = j[v].loops.filter(l => l.off === off); assert.ok(l.length > 5 && l.every((x, i) => !i || x.rpm > l[i - 1].rpm), `${id} ${v}`); } } });

test('settings saved before a car or part was added still work for it', async () => { const { DEFAULT_MODS, withDefaults } = await import('../src/cars.js'), old = { m4: { ...DEFAULT_MODS.m4, engine: 2 }, svj: { exhaust: true } }, now = withDefaults(old);
  for (const c of CARS) assert.ok(mod(c, now[c.id]).mass > 0, c.id); assert.equal(now.m4.engine, 2); assert.equal(withDefaults(undefined).mclaren.engine, 0); });

test('turning the camera all the way round in a tunnel never swings the picture or leaves the tube', () => {
  const world = new World(), wrap = a => Math.atan2(Math.sin(a), Math.cos(a)), tubes = Array.from({ length: world.n }, (_, i) => i).filter(i => world.kind[i] === 1), out = { x: 0, y: 0, z: 0 }; let near = 99, checked = 0;
  for (const i of tubes.filter((_, n) => n % 23 === 0)) for (const lane of [...LANES, -LANES[0], -LANES.at(-1)]) {
    const c = world.spawn(i, lane), y = world.sample(c.x, c.z).h, at = { x: c.x, y: y + 1.25, z: c.z }; let last;
    for (let a = 0; a < 6.4; a += .05) { boom(at, a, .22, 6.2, at, world, out); const p = { ...out }; inTube(p, at, world); assert.ok(Math.hypot(p.x - out.x, p.y - out.y, p.z - out.z) < .05, `outside at ${i} ${lane} ${a}`);
      const yaw = Math.atan2(out.x - at.x, out.z - at.z); if (last !== undefined) assert.ok(Math.abs(wrap(yaw - last)) < .06, `swings at ${i} ${lane} ${a}`); last = yaw; near = Math.min(near, Math.hypot(out.x - at.x, out.y - at.y, out.z - at.z)); checked++; }
  }
  assert.ok(checked > 1000 && near > 1.9, `as near as ${near}`);
});

test('the dash numbers cover every limiter, and fuel lasts, runs down and never strands anyone', () => {
  for (const [red, top] of [[7200, 8], [8700, 9], [6200, 7], [8250, 9], [8000, 8]]) assert.equal(scale(red), top);
  const car = { throttle: 0, rpm: 900, spec: { redline: 8000 } }; let f = 1; for (let i = 0; i < 600; i++) f = burn(f, car, 1); assert.ok(f > .97, `idling used ${1 - f}`);
  Object.assign(car, { throttle: 1, rpm: 8000 }); let least = 1, t = 0; for (; t < 3000 && f <= least; t++) { least = f; f = burn(f, car, 1); } assert.ok(t > 900 && least < .01 && f === 1);
});

test('the SVJ and M4 loops are whole engine cycles that join without a click, from idle to near the limiter', async () => {
  const { readdirSync, readFileSync } = await import('node:fs');
  for (const id of ['svj', 'm4']) { const dir = new URL(`../src/engines/${id}/`, import.meta.url), seen = { on: [], off: [], idle: [] };
    for (const f of readdirSync(dir)) { const [, kind, rpm] = f.match(/(\w+)-(\d+)\.wav/), b = readFileSync(new URL(f, dir)), n = (b.length - 44) / 2, at = i => b.readInt16LE(44 + ((i + n) % n) * 2) / 32768, cycles = n * rpm / 120 / b.readUInt32LE(24); seen[kind].push(+rpm);
      assert.ok(Math.abs(cycles - Math.round(cycles)) < .01, `${id} ${f} ${cycles}`); assert.ok(n / 32000 > 1.2, `${id} ${f} is short`);
      let step = 0; for (let i = 0; i < n - 1; i++) step = Math.max(step, Math.abs(at(i + 1) - at(i))); assert.ok(Math.abs(at(n) - at(n - 1)) <= step, `${id} ${f} clicks`); }
    const { redline, idle } = CARS.find(c => c.id === id); assert.ok(seen.idle.length === 1 && Math.abs(seen.idle[0] - idle) < 20); assert.ok(seen.on.length > 8 && seen.off.length > 8 && Math.max(...seen.on) > redline * .85); }
});
test('every change down on the move pops, cold or hot, on the gas or off, unless turned off', () => {
  const down = (pedal, v) => t => ({ pedal, r: .5, v, blip: t > 1 && t < 1.1 ? 1 : 0 }), at = p => p.filter(([t]) => t > 1 && t < 1.5);
  for (const pedal of [0, .3, 1]) { const p = at(drive({}, down(pedal, 25), 4, 1)); assert.ok(p.length >= 1 && p.length <= 6, `${pedal} ${p.length}`); assert.ok(p[0][1] > .34 && p[0][1] < .95); }
  assert.equal(at(drive({}, down(.3, 25), 4, 0)).length, 0); assert.equal(at(drive({}, down(.3, 2), 4, 1)).length, 0);
});

test('the 400R spools up with the revs, blows off once per lift or shift on boost, and never at a gentle cruise', async () => {
  const src = readFileSync(new URL('../src/turbo.js', import.meta.url), 'utf8').replace(/^import (\w+) .*$/mg, "const $1 = '';"), { Spool } = await import('data:text/javascript,' + encodeURIComponent(src));
  const s = new Spool(); let vents = 0; const run = (sec, rpm, gas) => { for (let i = 0; i < sec * 120; i++) if (s.update(1 / 120, rpm, gas, 8200)) vents++; return s.pitch; };
  run(2, 1500, 0); let was = run(1.5, 1500, 1); for (const rpm of [2500, 3500, 4500, 5500, 6500, 7500, 8200]) { const now = run(1.5, rpm, 1); assert.ok(now > was + 300, `${rpm}: ${now}`); was = now; }
  assert.equal(vents, 0); run(.2, 7000, 0); assert.equal(vents, 1); run(1.5, 6000, 1); run(3, 5000, 0); assert.equal(vents, 2); run(3, 3000, .25); run(1, 3000, 0); assert.equal(vents, 2);
});

test('every engine tune is clearly quicker and faster than the one before, and the M4 has one past 2,000 horsepower', async () => {
  const { enginesOf, horsepower } = await import('../src/cars.js'); assert.ok(horsepower(mod(CARS.find(c => c.id === 'm4'), { ...STOCK, engine: 4 })) > 2000); assert.ok(!CARS.some(c => !['m4', 'rx7'].includes(c.id) && c.swap));
  for (const base of CARS) { let t = 99, top = 0; for (const engine of enginesOf(base).keys()) { if (engine > 3 && base.swap.drift) continue; // built to slide, not for top speed
    const c = new Vehicle(mod(base, { ...STOCK, engine }), park); c.launch({ x: 0, z: 0, yaw: 0 }, 27); let s = 0, at = 0; for (; s < 40; s += STEP) { c.step({ ...go, throttle: 1 }); if (!at && c.speed > 62) at = s; } assert.ok(at && at < t * .93, `${base.id} ${engine}: 60 to 140 mph in ${at}, was ${t}`); assert.ok(c.speed > top * 1.03, `${base.id} ${engine} tops at ${c.speed * 2.237}`); t = at; top = c.speed; } }
});

test('the middle barrier opens about every three miles, wide enough to cross, with ends that stop a car', () => {
  const gap = i => { const g = world.gaps; return ((g[(i + 1) % g.length] - g[i] + world.n) % world.n) * 4 / 1609; }; assert.ok(world.gaps.length >= 10); for (const i of world.gaps.keys()) assert.ok(gap(i) > 2 && gap(i) < 4.2, `${gap(i)} miles`);
  for (const g of world.gaps) { assert.notEqual(world.kind[g], 1);
    const a = world.spawn(g, 1.6), c = new Vehicle(mod(CARS[0], STOCK), world); c.place({ ...a, yaw: a.yaw + Math.PI / 2 }); for (let i = 0; i < 1.6 / STEP; i++) { c.step({ ...go, throttle: .5 }); assert.equal(c.hit, 0, 'nothing in the way'); } assert.ok(world.road(c.pos.x, c.pos.z).lat < -2, 'came out on the other side'); }
  const g = world.gaps[0], a = world.spawn(world.at(g + 2), 0.01), c = new Vehicle(mod(CARS[0], STOCK), world); c.launch(a, 20); let hit = 0; for (let i = 0; i < 2 / STEP; i++) { c.step(go); hit = Math.max(hit, c.hit); c.hit = 0; } assert.ok(hit > 8, 'the end of the barrier is solid'); assert.ok(Math.hypot(c.pos.x, c.pos.z) < 1e5 && c.pos.y - world.sample(c.pos.x, c.pos.z).h < 2);
});

test('a look from old settings or from a friend only ever holds what the garage offers', async () => {
  const { cleanLook, FACTORY, FINISHES, LOOK } = await import('../src/cars.js'); assert.deepEqual(cleanLook(), LOOK); assert.deepEqual(cleanLook(cleanLook({ rim: 0xff00ff, rimFin: 7, tint: .8 })), { ...LOOK, rim: 0xff00ff, rimFin: 7, tint: .8 });
  const bad = cleanLook({ rim: '<b>', paint: -4, second: 1e9, rimFin: 99, stripes: 1.5, tint: NaN, under: 'yes', extra: 1 }); assert.deepEqual(bad, LOOK); assert.ok(FINISHES.length >= 12); for (const { id } of CARS) assert.ok(FACTORY[id].part);
  assert.equal(cleanLook({ accent: 0x0a6cff }).accent, 0x0a6cff); assert.equal(cleanLook({ accent: 'red' }).accent, null); assert.equal(cleanLook({ voice: 1 }).voice, 1); assert.equal(cleanLook({ voice: 7 }).voice, 0);
  const off = cleanLook({ stars: false, leds: false, led: 0x00ff00, starBright: 9, ledBright: NaN }); assert.deepEqual([off.stars, off.leds, off.led, off.starBright, off.ledBright], [false, false, 0x00ff00, 1, LOOK.ledBright]);
  const { lightThrough } = await import('../src/cars.js'); assert.ok(Math.abs(lightThrough(1) - .05) < 1e-9); for (let t = .05; t <= 1; t += .05) assert.ok(lightThrough(t) < lightThrough(t - .05), 'each step is darker');
});

test('a car touches the guardrail with the bodywork you see, not with a box around it', () => {
  const i = 2500, d = world.dir[i], p = world.pts[i]; for (const { id } of CARS) for (const turn of [0, .15, .3]) {
    const c = new Vehicle(fit(id, STOCK), world), shape = carHull(c.spec), cos = Math.cos(turn), sin = Math.sin(turn), far = Math.max(...shape.map(([x, z]) => x * cos - z * sin)), at = lat => { c.place({ x: p.x - d.z * lat, z: p.z + d.x * lat, yaw: Math.atan2(-d.x, -d.z) - turn }); c.right.set(1, 0, 0).applyQuaternion(c.quat); c.fwd.set(0, 0, -1).applyQuaternion(c.quat); c.vel.set(-d.z * 3, 0, d.x * 3); c.hit = 0; c.railContact(); return c.hit; };
    assert.equal(at(RAIL - far - .04), 0, `${id} at ${turn} hits early`); assert.ok(at(RAIL - far + .06) > 1, `${id} at ${turn} goes through`); }
});

test('the menu rates a car higher with every tune', async () => {
  const { rate } = await import('../src/rating.js');
  for (const c of CARS) { let was = 0; for (let e = 0; e < enginesOf(c).length; e++) { const r = rate(fit(c.id, { ...STOCK, engine: e })); assert.ok(r.score > was, `${c.id} ${e}`); was = r.score; for (const v of Object.values(r.bars)) assert.ok(v >= 0 && v <= 1); } }
});

test('every car comes down from a jump and stays down, all about equally well', () => {
  for (const h of [.4, 1.2, 2.5]) for (const { id } of CARS) { const c = new Vehicle(fit(id, STOCK), park); c.launch({ x: 0, z: 0, yaw: 0 }, 30); const rest = c.pos.y; c.pos.y += h; let down = 0, up = 0, last = 0;
    for (let i = 0; i < 3 / STEP; i++) { c.step({ steer: 0, throttle: .3, brake: 0, handbrake: false }); if (c.grounded > 1) down ||= i; if (down) { up = Math.max(up, c.vel.y > 0 ? c.pos.y - rest : 0); if (Math.abs(c.pos.y - rest) > .02) last = i - down; } }
    assert.ok(up < .04, `${id} from ${h} m bounced ${up}`); assert.ok(last * STEP < 1, `${id} from ${h} m took ${last * STEP} s`); }
});
test('every part shows on the performance card', async () => { const { rate, toSixty } = await import('../src/rating.js'), { NO_ROOF, MODS } = await import('../src/cars.js'), card = s => JSON.stringify([rate(s), toSixty(s).toFixed(2)]);
  for (const { id } of CARS) { const stock = fit(id, STOCK); for (const [k] of MODS) if (k !== 'roof' || !NO_ROOF.includes(id)) assert.notEqual(card(fit(id, { ...STOCK, [k]: true })), card(stock), `${id} ${k}`);
    let was = 99; for (const engine of [0, 1, 2, 3]) { const t = toSixty(fit(id, { ...STOCK, engine })); assert.ok(t < was, `${id} ${engine}`); was = t; } } });

test('every car keeps its own tuning and paint, and every player name its own garage', async () => {
  const { settle, wear, keep, changeOwner } = await import('../src/garage.js'), set = settle({ name: 'Ann', grip: 1.2 }), again = o => settle(JSON.parse(JSON.stringify(o)));
  assert.equal(set.tunes.m4.grip, 1.2); assert.ok(Number.isInteger(set.looks.m4.paint)); assert.equal(set.looks.nascar.paint, null);
  wear(set, 'm4'); set.grip = 1.5; keep(set, 'm4'); wear(set, 'svj'); assert.equal(set.grip, 1.2); wear(set, 'm4'); assert.equal(set.grip, 1.5);
  set.looks.m4.paint = 0x123456; set.mods.m4.engine = 1; assert.equal(changeOwner(set, 'ann '), false); assert.equal(changeOwner(set, 'Bob'), false); assert.equal(set.tunes.m4.grip, 1.5);
  set.looks.m4.paint = 0xabcdef; set.mods.m4.engine = 3; wear(set, 'm4'); set.grip = .8; keep(set, 'm4'); const later = again(set);
  assert.equal(changeOwner(later, 'Ann'), true); assert.deepEqual([later.looks.m4.paint, later.mods.m4.engine, later.tunes.m4.grip], [0x123456, 1, 1.5]);
  assert.equal(changeOwner(later, 'BOB'), true); assert.deepEqual([later.looks.m4.paint, later.mods.m4.engine, later.tunes.m4.grip], [0xabcdef, 3, .8]);
  assert.equal(changeOwner(later, '__proto__'), false);
});

test('the wheel sets how wide a donut is, on every car, and it holds from a rolling start', () => { for (const { id } of CARS) {
  const ring = (steer, from) => { let way = 0, turn = 0, held = 1; run(id, STOCK, 9, t => [t < 1.2 ? 1 : steer, 1], (c, t) => { if (!t && from) c.launch({ x: 0, z: 0, yaw: 0 }, from); if (t > 6) { way += c.vel.length(); turn += Math.abs(c.ang.y); held = Math.min(held, c.donut); } }); assert.ok(held > .9, `${id} ${steer} from ${from} let go`); return way / turn; };
  const [tight, mid, wide] = [1, .6, .35].map(k => ring(k, 0)); assert.ok(tight < 3.5 && mid > tight * 1.6 && wide > mid * 1.6 && wide < 20, `${id} ${tight} ${mid} ${wide}`); assert.ok(ring(.6, 9) < 10);
} });
test('a friend’s video is louder in front of you than behind, and the same on both sides', () => { const right = { x: 1, z: 0 }; assert.equal(facing(0, -30, right), 1); assert.ok(facing(0, 30, right) < .5); assert.ok(Math.abs(facing(30, 0, right) - facing(-30, 0, right)) < 1e-9); assert.ok(facing(0, 2, right) > .99); });
test('no car pushes its nose through the road, however hard it brakes', () => { for (const base of CARS) for (const mods of [STOCK, { ...STOCK, lowered: true, splitter: true }]) { const s = fit(base.id, mods); let low = 9; run(base.id, mods, 4, t => [0, t < 1 ? 1 : 0, t < 1 ? 0 : 1], (c, t) => { if (!t) c.launch({ x: 0, z: 0, yaw: 0 }, 50); if (t > .5) low = Math.min(low, c.pos.y + (s.nose - s.cgHeight - s.drop) * c.up.y + c.fwd.y * (s.wheelbase * (1 - s.frontWeight) + .75)); }); assert.ok(low > 0, `${base.id} ${low}`); } });

test('standing on the handbrake the engine revs with the pedal and the car stays put, then it pulls away', () => { for (const { id } of CARS) for (const manual of [false, true]) {
  const c = new Vehicle(fit(id, STOCK), world), p = world.spawn(3000, 2.4), hold = (sec, throttle, handbrake = true) => { for (let i = 0; i < sec / STEP; i++) c.step({ ...go, throttle, handbrake }); }; c.place(p); c.manual = manual; hold(.5, 0); const x = c.pos.x, z = c.pos.z;
  hold(1.5, .4); const some = c.rpm; hold(1.5, 1); const all = c.rpm; assert.ok(some > c.spec.idle * 1.5 && all > some + 800 && all < c.spec.redline * 1.03, `${id} ${some} ${all}`); hold(2, 0); assert.ok(c.rpm < some, `${id} fell to ${c.rpm}`);
  assert.ok(Math.hypot(c.pos.x - x, c.pos.z - z) < .1, `${id} crept ${Math.hypot(c.pos.x - x, c.pos.z - z)}`); hold(1, 1); hold(2, 1, false); assert.ok(c.vel.length() > 6, `${id} only ${c.vel.length()}`);
} });

test('a car on its side, its roof or its nose gets back on its wheels by itself, gently, on any ground', () => {
  for (const { id } of CARS) for (const [x, z, a] of [[0, 1, 1.5], [0, 1, -1.5], [0, 1, 3.14], [0, 1, 2.2], [1, 0, 1.3], [1, 0, -1.3]]) for (const [ground, spot] of [[park, { x: 0, z: 0, yaw: 0 }], [world, world.spawn(900, 6.8)], [world, world.spawn(2100, 15)]]) for (const gas of [0, 1]) {
    const c = new Vehicle(fit(id, STOCK), ground); c.launch(spot, 0); c.quat.multiply(c.quat.clone().setFromAxisAngle(c.vel.clone().set(x, 0, z), a)); c.pos.y += x ? 2.4 : 1; const y = c.pos.y; let high = 0, late = 0;
    for (let i = 0; i < 5 / STEP; i++) { c.step({ steer: 0, throttle: i * STEP > 4 ? 0 : gas && i * STEP < 1 ? 1 : 0, brake: 0, handbrake: false }); high = Math.max(high, c.pos.y - y); if (c.up.y < .85) late = i * STEP; }
    const at = `${id} ${x} ${a} gas ${gas} ${ground === park ? 'flat' : 'road'}`; assert.ok(c.up.y > .95 && c.grounded === 4, `${at}: up ${c.up.y}, ${c.grounded} wheels down`); assert.ok(late < 3.5, `${at} took ${late}`); assert.ok(high < .8, `${at} was thrown ${high} m up`); }
});
test('hard cornering, drifts and jumps never set off the roll back', () => {
  for (const { id } of CARS) { const c = new Vehicle(fit(id, FULL), park); c.launch({ x: 0, z: 0, yaw: 0 }, 35); for (let i = 0; i < 6 / STEP; i++) { const t = i * STEP; if (i === Math.round(3 / STEP)) c.pos.y += 1.5; c.step({ steer: Math.sin(t * 3) > 0 ? 1 : -1, throttle: 1, brake: 0, handbrake: t > 1 && t < 1.6 }); assert.ok(!c.righting, `${id} at ${t}`); } }
});

test('the RX-7 has a drift tune past 1,800 horsepower that holds a longer, wider slide than its race tune, and never spins', async () => {
  const { horsepower } = await import('../src/cars.js'), base = CARS.find(c => c.id === 'rx7'), hp = horsepower(mod(base, { ...STOCK, engine: 4 })); assert.ok(hp > 1800 && hp < 1950, `${hp}`); assert.match(enginesOf(base)[4], /Drift/);
  const slide = (engine, v, steer, gas) => { const c = new Vehicle(mod(base, { ...STOCK, engine }), park); c.launch({ x: 0, z: 0, yaw: 0 }, v); let sum = 0, n = 0, top = 0, low = 999; for (let t = 0; t < 8; t += STEP) { const start = t < .6; c.step({ ...go, steer: start ? 1 : steer, throttle: start ? .3 : gas, handbrake: start && t > .1 }); const a = Math.abs(c.beta) * 57.3; if (t > 2) { sum += a; n++; low = Math.min(low, a); } top = Math.max(top, a); } return { mean: sum / n, top, low }; };
  let drift = 0, race = 0; for (const v of [18, 30, 42]) for (const [steer, gas] of [[.25, 1], [.6, .5], [.6, 1], [1, 1]]) { const d = slide(4, v, steer, gas); assert.ok(d.top < 85 && d.low > 12, `${v} ${steer} ${gas}: ${JSON.stringify(d)}`); drift += d.mean; race += slide(3, v, steer, gas).mean; } assert.ok(drift > race * 1.1, `${drift} against ${race}`);
  const c = new Vehicle(mod(base, { ...STOCK, engine: 4 }), park); c.launch({ x: 0, z: 0, yaw: 0 }, 5); for (let i = 0; i < 6 / STEP; i++) c.step({ ...go, throttle: 1 }); assert.ok(Math.abs(c.beta) < .03 && c.speed > 40, 'and it still goes straight when asked');
});

test('trees beyond the cabin are drawn from the seat, whatever distance the camera was last set to', async () => {
  const T = await import('three'), { inView } = await import('../src/inView.js'), cam = new T.PerspectiveCamera(70, 1.6, .04, 20); cam.updateMatrixWorld(); const see = new T.Frustum().setFromProjectionMatrix(new T.Matrix4().multiplyMatrices(cam.projectionMatrix, cam.matrixWorldInverse)), ball = (x, z) => new T.Sphere(new T.Vector3(x, 0, z), 5);
  assert.equal(see.intersectsSphere(ball(0, -30)), false); for (const z of [-10, -26, -36, -46]) assert.ok(inView(see, ball(0, z))); assert.ok(!inView(see, ball(0, 20)) && !inView(see, ball(80, -30)));
});

test('trees on the hills stand on the hillside as it is drawn, not above it', () => {
  const src = readFileSync(new URL('../src/highway.js', import.meta.url), 'utf8'), body = src.slice(src.indexOf('  drawnGround('), src.indexOf('\n  }\n', src.indexOf('  drawnGround(')) + 5);
  const S = [15, 20, 60], Hill = new Function('OVER', 'SIDES', 'WIDE', `return class {${body}}`)([0, ...S], S, 380), h = new Hill(); h.ground = (i, l) => Math.abs(l) === 60 ? 0 : 40 - Math.abs(Math.abs(l) - 40) + i; // a ridge at 40 m that the corners at 20 and 60 miss
  const at = (i, l) => h.drawnGround(i, l, 0, [0, 8], new Map()); assert.equal(at(2, 20), 22); assert.ok(at(2, 40) < h.ground(2, 40) - 15); assert.equal(at(3, -20), 23); assert.ok(at(4.5, 40) <= h.ground(4.5, 40));
});
test('every car has room behind the wheel for its dials: a raised column stays within what a real one can do', () => {
  for (const c of Object.values(CARS)) assert.ok((c.column ?? 0) >= 0 && (c.column ?? 0) <= .04, c.id);
});
test('the taxi and the service truck face the way they drive', async () => {
  const { gunzipSync } = await import('node:zlib'); const raw = gunzipSync(readFileSync(new URL('../src/scenery/traffic.bin', import.meta.url))), n = raw.readUInt32LE(0), head = JSON.parse(raw.subarray(4, 4 + n).toString()), base = 4 + n;
  // The bonnet is longer than what lies behind the roof, so the roof's middle is towards the back.
  for (const name of ['taxi', 'sedan', 'service']) { const m = head.models.find(m => m.name === name); let sum = 0, k = 0; for (let i = 0; i < m.verts; i++) { const y = m.lo[1] + raw.readUInt16LE(base + m.pos + i * 8 + 2) / 65535 * m.size[1], z = m.lo[2] + raw.readUInt16LE(base + m.pos + i * 8 + 4) / 65535 * m.size[2]; if (y > m.size[1] * .8) { sum += z; k++; } } assert.ok(sum / k > .02, `${name} ${sum / k}`); }
});
