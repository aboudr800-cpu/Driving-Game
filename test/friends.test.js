import assert from 'node:assert/strict';
import test from 'node:test';
import { Autopilot } from '../src/autopilot.js';
import { CARS, fit, STOCK } from '../src/cars.js';
import { collide, Remote } from '../src/players.js';
import { TABLES, Traffic } from '../src/traffic.js';
import { STEP, Vehicle } from '../src/vehicle.js';
import { carry, spill } from '../src/voice.js';
import { Weather } from '../src/weather.js';
import { cleanCode, cleanName, newCode, packCar, packTraffic, readCar, readTraffic } from '../src/wire.js';
import { LANES, World } from '../src/world.js';

const world = new World(), IDLE = { steer: 0, throttle: 0, brake: 0, handbrake: false }, random = (u = 7) => () => (u = u * 16807 % 2147483647) / 2147483647, spec = i => fit(CARS[i], STOCK);
function make(which, i, lane, v) { const c = new Vehicle(spec(which), world), p = world.spawn(i, lane); c.place(p); c.vel.set(-Math.sin(p.yaw) * v, 0, -Math.cos(p.yaw) * v); for (const w of c.wheels) w.omega = v / c.spec.wheelRadius; c.step(IDLE); return c; }
const shadow = car => { const r = new Remote('x'); r.setSpec(car.spec); return r; }, extra = { brake: false, beams: true, near: true, radio: false, channel: 3, jump: 1 };

test('a car survives being packed small and unpacked', () => {
  const c = make(1, 3000, LANES[1], 40), o = readCar(packCar(c, 1234.5, extra)); assert.equal(o.t, 1234.5); assert.ok(Math.abs(o.pos.x - c.pos.x) < .01 && Math.abs(o.vel.z - c.vel.z) < .01 && Math.abs(o.quat.y - c.quat.y) < .001); assert.equal(o.channel, 3); assert.ok(o.near && !o.radio && o.beams && o.gear === c.gear);
  assert.equal(readCar(new ArrayBuffer(12)), null); const bad = packCar(c, 1, extra); new DataView(bad).setFloat32(9, NaN); assert.equal(readCar(bad), null);
});
test('a friend is shown where they really are, even with a slow, uneven and leaky connection', () => {
  const rnd = random(), auto = new Autopilot(world), c = make(0, 3000, LANES[1], 28), r = shadow(c), post = []; auto.begin(c); let worst = 0, jerk = 0, was = null; const before = r.pos.clone();
  for (let i = 0; i < 12 / STEP; i++) {
    const t = i * STEP; c.step(auto.drive(c, { list: [] }, [], STEP)); if (i % 8 === 0 && rnd() > .06) post.push({ at: t + .05 + rnd() * .05, buf: packCar(c, t * 1000, extra) });
    for (const m of post.filter(m => m.at <= t)) { post.splice(post.indexOf(m), 1); const o = readCar(m.buf); r.take(o, t - o.t / 1000); } before.copy(r.pos); r.step(STEP); if (t < 1) continue;
    worst = Math.max(worst, r.pos.distanceTo(c.pos)); const d = r.pos.distanceTo(before); if (was !== null) jerk = Math.max(jerk, Math.abs(d - was)); was = d;
  }
  assert.ok(worst < .35, `off by ${worst} m`); assert.ok(jerk < .03, `jumped ${jerk} m in one step`);
});
test('being put somewhere else shows at once instead of flying across the map', () => { const c = make(0, 3000, LANES[1], 20), r = shadow(c); r.take(readCar(packCar(c, 1, extra)), 0); c.place(world.spawn(6000, LANES[0])); r.take(readCar(packCar(c, 2, { ...extra, jump: 2 })), 0); r.step(STEP); assert.ok(r.pos.distanceTo(c.pos) < .1); });
test('a friend who goes silent coasts to a stop instead of driving on', () => { const c = make(0, 3000, LANES[1], 30), r = shadow(c); r.take(readCar(packCar(c, 1, extra)), 0); const from = r.pos.clone(); for (let i = 0; i < 6 / STEP; i++) r.step(STEP); assert.ok(r.vel.length() < .1); assert.ok(r.pos.distanceTo(from) < 30); });

// Two computers, each with its own car and a delayed picture of the other.
function crash(gap, va, vb, lag = .05) {
  const a = make(0, 3000, LANES[1], va), b = make(2, 3000 + Math.round(gap / 5), LANES[1], vb), A = shadow(b), B = shadow(a), post = []; let hit = 0, deep = 0;
  for (let i = 0; i < 5 / STEP; i++) { const t = i * STEP; a.step(IDLE); b.step(IDLE); if (i % 8 === 0) post.push({ at: t + lag, to: A, buf: packCar(b, t * 1000, extra) }, { at: t + lag, to: B, buf: packCar(a, t * 1000, extra) }); for (const m of post.filter(m => m.at <= t)) { post.splice(post.indexOf(m), 1); const o = readCar(m.buf); m.to.take(o, lag); } A.step(STEP); B.step(STEP); hit = Math.max(hit, collide(a, A), collide(b, B)); deep = Math.max(deep, (a.spec.length + b.spec.length) / 2 - a.pos.distanceTo(b.pos)); assert.ok(a.vel.length() < 60 && b.vel.length() < 60 && a.up.y > .8 && b.up.y > .8); }
  return { a, b, hit, deep };
}
test('players can bump each other: the push is passed on and nobody is thrown away', () => { const { a, b, hit, deep } = crash(20, 26, 16); assert.ok(hit > 5, `felt ${hit}`); assert.ok(b.vel.length() > 15 && b.vel.length() < 24, `front car ${b.vel.length()}`); assert.ok(a.vel.length() < 22, `rear car ${a.vel.length()}`); assert.ok(deep < .8, `sank in ${deep} m`); });
test('arriving on top of someone is not a crash', () => { const a = make(0, 3000, LANES[1], 0), b = make(1, 3000, LANES[1], 0), r = shadow(b); r.take(readCar(packCar(b, 1, extra)), 0); for (let i = 0; i < 100; i++) { r.step(STEP); assert.equal(collide(a, r), 0); } });

const settle = (t, car, others, secs) => { for (let i = 0; i < secs / STEP; i++) t.step(STEP, car, others); };
test('every player gets traffic around them, wherever they are, and one shared crowd when together', () => {
  const a = make(0, 3000, LANES[1], 25), b = make(1, 9000, -LANES[1], 25), t = new Traffic(world, random()), r = shadow(b); r.take(readCar(packCar(b, 1, extra)), 0); settle(t, a, [r], .5); const near = c => t.list.filter(v => Math.hypot(v.x - c.pos.x, v.z - c.pos.z) < 700).length;
  assert.ok(near(a) > 60, `${near(a)}`); assert.ok(near(b) > 60, `${near(b)}`); assert.equal(t.spans.length, 2); const d = c => Math.min(...t.list.map(v => Math.hypot(v.x - c.pos.x, v.z - c.pos.z))); assert.ok(d(a) > 6 && d(b) > 6);
  const near2 = new Traffic(world, random()), c = make(1, 3010, LANES[1], 25), q = shadow(c); q.take(readCar(packCar(c, 1, extra)), 0); settle(near2, a, [q], .5); assert.equal(near2.spans.length, 1); assert.ok(near2.list.length < 280);
});
test('stretches of road join up across the start of the loop', () => { const t = new Traffic(world, random()); t.seats = [{ s: 100 }, { s: t.length - 300 }, { s: t.length / 2 }]; const s = t.stretches(); assert.equal(s.length, 2); assert.ok(s.some(p => p.half > 900 && Math.abs(t.far(p.mid - (t.length - 100))) < 1)); });
test('a guest sees the same traffic as the host', () => {
  const rnd = random(), a = make(0, 9000, LANES[2] + 2.9, 0), b = make(1, 9004, LANES[2] + 2.9, 0), host = new Traffic(world, random(3)), guest = new Traffic(world, random(5)), post = [], r = shadow(b); r.take(readCar(packCar(b, 1, extra)), 0); guest.lead(false); host.amount = 1.6; let far = 0, n = 0, yaw = 0;
  for (let i = 0; i < 20 / STEP; i++) {
    const t = i * STEP; host.step(STEP, a, [r]); guest.step(STEP, b, []); guest.tidy(); if (i % 20 === 0) for (const buf of packTraffic(host.around(b.pos.x, b.pos.z), t * 1000, TABLES)) { assert.ok(buf.byteLength <= 1150); if (rnd() > .04) post.push({ at: t + .04 + rnd() * .04, buf }); }
    for (const m of post.filter(m => m.at <= t)) { post.splice(post.indexOf(m), 1); const o = readTraffic(m.buf, TABLES); guest.hear(o, t - o.t / 1000); }
    if (t > 3 && i % 240 === 0) for (const c of host.list) { const g = guest.list.find(x => x.id === c.id); if (!g) continue; n++; assert.equal(g.kind, c.kind); assert.equal(g.paint, c.paint); far = Math.max(far, Math.hypot(g.x - c.x, g.z - c.z)); yaw = Math.max(yaw, Math.abs(Math.atan2(Math.sin(g.yaw - c.yaw), Math.cos(g.yaw - c.yaw)))); }
  }
  assert.ok(n > 1000); assert.ok(far < 1.5, `off by ${far} m`); assert.ok(yaw < .1, `turned ${yaw}`); assert.ok(Math.abs(guest.list.length - host.list.length) < 25);
});
test('when a guest hits a car, the host hears of it and both see the same thing', () => {
  const a = make(0, 9000, LANES[2] + 2.9, 0), b = make(0, 9100, LANES[1], 42), host = new Traffic(world, random()), guest = new Traffic(world, random()), post = []; host.amount = .001; let c; for (let k = 0; k < 900 && c?.kind !== 'sedan'; k++) { host.list = []; c = host.add(1, 1, 9100 * host.gap + 14, 25); } guest.lead(false); let hit = 0;
  for (let i = 0; i < 6 / STEP; i++) {
    const t = i * STEP; b.step(IDLE); host.step(STEP, a, []); hit = Math.max(hit, guest.step(STEP, b, [])); if (i % 20 === 0) for (const buf of packTraffic(host.list, t * 1000, TABLES)) post.push({ at: t + .05, buf }); if (i % 8 === 0 && guest.reports.size) { const list = [...guest.reports.values()]; guest.reports.clear(); post.push({ at: t + .05, list }); }
    for (const m of post.filter(m => m.at <= t)) { post.splice(post.indexOf(m), 1); if (m.list) m.list.forEach(h => host.struck(h)); else { const o = readTraffic(m.buf, TABLES); guest.hear(o, .05); } }
  }
  const g = guest.list.find(x => x.id === c.id); assert.ok(hit > 8, `hit ${hit}`); assert.ok(g, 'still there'); assert.ok(Math.hypot(g.x - c.x, g.z - c.z) < 1.5, `apart ${Math.hypot(g.x - c.x, g.z - c.z)}`);
});
test('a guest who becomes the host carries on with the same vehicles', () => {
  const a = make(0, 3000, LANES[1], 25), host = new Traffic(world, random()), guest = new Traffic(world, random(9)); settle(host, a, [], .5); guest.lead(false); for (const b of packTraffic(host.list, 0, TABLES)) guest.hear(readTraffic(b, TABLES), 0); const ids = new Set(guest.list.map(c => c.id)), n = guest.list.length; assert.equal(n, host.list.length); guest.lead(true); settle(guest, a, [], 8);
  assert.ok(guest.list.filter(c => ids.has(c.id)).length > n * .6); assert.equal(new Set(guest.list.map(c => c.id)).size, guest.list.length, 'numbers stay unique'); for (const c of guest.list) assert.ok(Number.isFinite(c.x + c.z + c.v));
});
test('nonsense from the network is ignored', () => {
  const t = new Traffic(world, random()), a = make(0, 3000, LANES[1], 25); settle(t, a, [], .2); t.struck({}); t.struck({ id: t.list[0].id, jx: Infinity, jz: 0, ox: 0, oz: 0 }); t.struck({ id: t.list[0].id, jx: 1e12, jz: 0, ox: 1e9, oz: 0 }); settle(t, a, [], 1); for (const c of t.list) assert.ok(Number.isFinite(c.x) && c.v < 90);
  const junk = new Uint8Array(700).map((_, i) => i * 37 % 256); t.lead(false); t.hear(readTraffic(junk.buffer, TABLES), 0); settle(t, a, [], .5); for (const c of t.list) assert.ok(Number.isFinite(c.x + c.z));
});
test('with the menu open the car keeps its lane and does not run into anyone', () => {
  const c = make(1, 9000, LANES[1] + .8, 45), t = new Traffic(world, random()), auto = new Autopilot(world); t.amount = 1.5; auto.begin(c); let hit = 0, wide = 0; for (let i = 0; i < 45 / STEP; i++) { c.hit = 0; c.step(auto.drive(c, t, [], STEP)); t.step(STEP, c); hit = Math.max(hit, c.hit); if (i * STEP > 5) wide = Math.max(wide, Math.abs(Math.abs(world.road(c.pos.x, c.pos.z, {}).lat) - auto.lat)); }
  assert.equal(hit, 0); assert.ok(wide < .7, `${wide} m off the lane`); assert.ok(c.speed > 12, `at ${c.speed}`);
  const p = make(0, 3000, 14, 0); auto.begin(p); const from = p.pos.clone(); for (let i = 0; i < 3 / STEP; i++) p.step(auto.drive(p, t, [], STEP)); assert.ok(p.pos.distanceTo(from) < .3, 'a parked car stays parked');
});
test('a guest’s weather waits for the host', () => { const w = new Weather(random()); w.led = true; w.choose('auto'); w.kind = 'storm'; w.now.rain = 1; for (let i = 0; i < 40000; i++) w.step(.05); assert.equal(w.kind, 'storm'); assert.equal(w.strikes.length, 0); w.strike(680); assert.deepEqual([w.flash, w.strikes.length], [1, 1]); });
test('voices and music fade and grow dull with distance, and stop', () => { for (const [f, end] of [[carry, 50], [spill, 90]]) { assert.ok(f(2).loud > f(15).loud && f(15).loud > f(35).loud && f(2).top > f(30).top); assert.equal(f(end).loud, 0); assert.equal(f(400).loud, 0); } });
test('room codes and names', () => {
  for (let i = 0; i < 50; i++) { const c = newCode(); assert.match(c, /^[A-HJ-NP-Z2-9]{6}$/); assert.equal(cleanCode(c), c); assert.equal(cleanCode(' ' + c.toLowerCase() + ' '), c); assert.equal(cleanCode(`https://x.example/ride/?room=${c}`), c); assert.equal(cleanCode(c.slice(0, 3) + '-' + c.slice(3)), c); }
  assert.equal(cleanName('  Sam\u0000\n  the   driver of a very long name '), 'Sam the driver of ');
});
test('3D trees: every picture square belongs to a tree, stands on the ground and stays light enough to draw by the hundred', async () => {
  const { readdirSync, readFileSync } = await import('node:fs'), dir = new URL('../src/scenery/trees/', import.meta.url), files = readdirSync(dir).filter(f => f.endsWith('.json')); assert.equal(files.length, 5);
  for (const f of files) {
    const j = JSON.parse(readFileSync(new URL(f, dir))), low = Math.min(...j.pos.map(p => p[1])); assert.ok(j.ix.length / 3 < (j.lite ? 1300 : 500), f); if (j.lite) { assert.ok(j.lite.length / 3 < 800 && j.lite.length < j.ix.length, f); assert.ok(Math.max(...j.lite) < j.pos.length); assert.equal(j.deep.length, j.pos.length); } assert.ok(Math.max(...j.ix) < j.pos.length); assert.equal(j.pos.length, j.uv.length); assert.ok(j.uv.flat().every(v => v >= 0 && v <= 1), f); assert.ok(low > -.15 * j.tall && low < .2 * j.tall, `${f} ${low}`);
    for (const e of ['.webp', '_n.webp']) assert.ok(readFileSync(new URL(f.replace('.json', e), dir)).length > 10000);
  }
});
