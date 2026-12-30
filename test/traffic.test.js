import assert from 'node:assert/strict';
import test from 'node:test';
import { CARS, fit, STOCK } from '../src/cars.js';
import { KINDS, onLoop, overlap, TABLES, Traffic } from '../src/traffic.js';
import { hull, SPOTS } from '../src/shapes.js';
import { readFileSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { STEP, Vehicle } from '../src/vehicle.js';
import { packTraffic, readTraffic } from '../src/wire.js';
import { LANES, World } from '../src/world.js';

const world = new World(), IDLE = { steer: 0, throttle: 0, brake: 0, handbrake: false }, random = (u = 7) => () => (u = u * 16807 % 2147483647) / 2147483647;
const box = c => ({ x: c.x, z: c.z, yaw: c.yaw, hw: c.width / 2, hl: c.length / 2 });
function setup(i = 2500, lane = LANES[1]) { const car = new Vehicle(fit(CARS[0], STOCK), world), traffic = new Traffic(world, random()); car.place(world.spawn(i, lane)); car.step(IDLE); return { car, traffic }; }
function only(traffic, kind, lane, s, v) { let c; for (let k = 0; k < 4000 && c?.kind !== kind; k++) { traffic.list = []; c = traffic.add(1, lane, s, v); } assert.equal(c.kind, kind); return c; }
const launch = (car, i, v) => { const d = world.dir[i]; car.vel.set(d.x * v, 0, d.z * v); for (const w of car.wheels) w.omega = v / car.spec.wheelRadius; };

test('traffic flows without vehicles driving through each other', () => {
  const { traffic, car } = setup(9000, 14.2); let speed = 0, n = 0; traffic.amount = 1.5;
  for (let i = 0; i < 40 / STEP; i++) { traffic.step(STEP, car); if (i % 60) continue; const L = traffic.list;
    for (const c of L) { speed += c.v; n++; } for (let a = 0; a < L.length; a++) for (let b = a + 1; b < L.length; b++) if (Math.hypot(L[a].x - L[b].x, L[a].z - L[b].z) < 21) assert.ok(!overlap(box(L[a]), box(L[b])), `${L[a].kind} and ${L[b].kind} overlap`); }
  assert.ok(speed / n > 20, `average ${speed / n} m/s`); assert.ok(traffic.list.length > 80);
});
test('traffic keeps right: each side drives its own way, inside the lanes', () => {
  const { traffic, car } = setup(9000, 14.2); for (let i = 0; i < 10 / STEP; i++) traffic.step(STEP, car);
  for (const c of traffic.list) { const q = world.road(c.x, c.z, {}); assert.ok(q.lat * c.side > 2 && q.lat * c.side < 11.8); assert.ok((-Math.sin(c.yaw) * q.dx - Math.cos(c.yaw) * q.dz) * c.side > .97); }
});
test('the amount setting works, down to an empty road', () => {
  const count = amount => { const { traffic, car } = setup(9000, 14.2); traffic.amount = amount; for (let i = 0; i < 5 / STEP; i++) traffic.step(STEP, car); return traffic.list.length; };
  const [none, some, many] = [0, .5, 1.5].map(count); assert.equal(none, 0); assert.ok(some > 20 && many > some * 1.5, `${some} ${many}`);
});
test('drivers brake for a stopped player instead of driving into them', () => {
  const { car, traffic } = setup(); const c = only(traffic, 'sedan', 1, (2500 - 30) * traffic.gap, 30); traffic.amount = .001; let worst = 0;
  for (let i = 0; i < 12 / STEP; i++) { car.step(IDLE); worst = Math.max(worst, traffic.step(STEP, car)); } assert.equal(worst, 0); assert.ok(c.v < 40);
});
for (const id of ['m4', 'svj']) test(`${id}: hitting a car shoves both and then it carries on in a lane`, () => {
  const { car, traffic } = setup(); car.setSpec(fit(CARS.find(c => c.id === id), STOCK)); car.place(world.spawn(2500, LANES[1])); car.step(IDLE); traffic.amount = .001; const c = only(traffic, 'sedan', 1, 2500 * traffic.gap + 9, 25); launch(car, 2500, 42); let hit = 0;
  for (let i = 0; i < 10 / STEP; i++) { car.step({ ...IDLE, throttle: .1 }); hit = Math.max(hit, traffic.step(STEP, car)); assert.ok(car.vel.length() < 60 && Number.isFinite(car.pos.x)); }
  assert.ok(hit > 8, `impact ${hit}`); assert.ok(!c.loose, 'recovered'); assert.ok(car.up.y > .9);
});
test('a loaded semi hardly moves when hit', () => {
  const { car, traffic } = setup(); traffic.amount = .001; const c = only(traffic, 'semi', 1, 2500 * traffic.gap + 18, 22); launch(car, 2500, 45); for (let i = 0; i < .6 / STEP; i++) { car.step(IDLE); traffic.step(STEP, car); }
  assert.ok(c.v < 26 && c.v > 21, `semi at ${c.v}`); assert.ok(car.speed < 30, `player at ${car.speed}`);
});
test('a player sitting inside traffic after a reset can be given room', () => {
  const { car, traffic } = setup(); traffic.amount = 2; for (let i = 0; i < 2 / STEP; i++) traffic.step(STEP, car); traffic.clear(car.pos.x, car.pos.z, 22); for (const c of traffic.list) assert.ok(Math.hypot(c.x - car.pos.x, c.z - car.pos.z) > 22);
});
test('every kind of vehicle has a model at each level of detail, lamps and an outline', () => {
  const raw = gunzipSync(readFileSync(new URL('../src/scenery/traffic.bin', import.meta.url))), head = JSON.parse(raw.subarray(4, 4 + raw.readUInt32LE(0))), by = Object.fromEntries(head.models.map(m => [m.name, m]));
  for (const [n, k] of Object.entries(KINDS)) { assert.ok(by[n] && SPOTS[n]?.front.length && hull(n), n); if (k.rig) continue; assert.ok(SPOTS[n].rear.length && by[n + '~1'].tris < by[n].tris && by[n + '~2'].tris < by[n + '~1'].tris, n); for (const q of ['length', 'width', 'height']) assert.ok(Math.abs(by[n][q] - k[q]) < .02, `${n} ${q}: ${by[n][q]} is not ${k[q]}`); }
});
test('every vehicle has the same fields in the same order, our own and those another computer runs', () => {
  const host = setup(9000, 14.2), guest = new Traffic(world, random(5)); for (let i = 0; i < 4 / STEP; i++) host.traffic.step(STEP, host.car); const own = host.traffic.list; assert.ok(new Set(own.map(c => c.kind)).size > 6);
  guest.lead(false); for (const m of packTraffic(own, 1, TABLES)) guest.hear(readTraffic(m, TABLES), 0); for (let i = 0; i < 1 / STEP; i++) guest.step(STEP, host.car); assert.equal(guest.list.length, own.length);
  const shape = Object.keys(own[0]).join(); for (const c of [...own, ...guest.list]) assert.equal(Object.keys(c).join(), shape, c.kind);
});
test('the quick way round the loop gives the same number as the long one, to the last bit', () => {
  const long = (s, L) => ((s % L) + L) % L, L = world.length; for (const s of [0, -0, L, -L, 2 * L, L - 1e-12, 1e-12, -1e-12, L * (1 - 2 ** -53), 1.234567, -37.1, L + 37.1, -5 * L - .1]) assert.ok(Object.is(onLoop(s, L), long(s, L)), s);
  for (let i = 0; i < 20000; i++) { const s = (i * .7318 % 1 * 3 - 1) * L; assert.ok(Object.is(onLoop(s, L), long(s, L)), s); } assert.ok(Number.isNaN(onLoop(NaN, L)));
});
test('looking up the road in the square it last looked in changes nothing', () => {
  const x = world.pts[700].x, z = world.pts[700].z; for (let i = 0; i < 3000; i++) { const u = x + Math.sin(i * .37) * i * .09, v = z + Math.cos(i * .53) * i * .09, a = world.road(u, v, {}); world._key = NaN; assert.deepEqual(world.road(u, v, {}), a); }
  assert.equal(world.road(1e5, 1e5, {}).lat, Infinity); assert.equal(world.road(1e5, 1e5, {}).lat, Infinity);
});
test('every vehicle in the traffic stands straight on its axles, and every wheel turns about its own middle', () => {
  const raw = gunzipSync(readFileSync(new URL('../src/scenery/traffic.bin', import.meta.url))), n = raw.readUInt32LE(0), head = JSON.parse(raw.subarray(4, 4 + n)), base = 4 + n;
  for (const m of head.models) {
    const wheels = new Map(); for (let i = 0; i < m.verts; i++) {
      const at = [0, 1, 2].map(k => m.lo[k] + raw.readUInt16LE(base + m.pos + i * 8 + k * 2) / 65535 * m.size[k]), hub = [0, 1, 2].map(k => raw.readFloatLE(base + m.hub + i * 12 + k * 4)); if (!hub[2]) continue;
      const key = `${at[0] > 0} ${hub[1].toFixed(2)}`, w = wheels.get(key) ?? wheels.set(key, { side: at[0] > 0, hub, lo: [9, 9], hi: [-9, -9], far: 0 }).get(key); for (const k of [0, 1]) { w.lo[k] = Math.min(w.lo[k], at[k + 1]); w.hi[k] = Math.max(w.hi[k], at[k + 1]); } w.far = Math.max(w.far, Math.hypot(at[1] - hub[0], at[2] - hub[1]) * hub[2]);
    }
    const all = [...wheels.values()]; for (const w of all) { for (const k of [0, 1]) assert.ok(Math.abs((w.lo[k] + w.hi[k]) / 2 - w.hub[k]) < .012, `${m.name}: a wheel off its axle`); if (!m.name.includes('~')) assert.ok(w.far < 1.012, `${m.name}: a wheel askew ${w.far}`); assert.ok(all.some(o => o.side !== w.side && Math.abs(o.hub[1] - w.hub[1]) < .02), `${m.name}: an axle askew`); }
  }
});
