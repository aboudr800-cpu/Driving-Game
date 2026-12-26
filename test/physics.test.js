import test from 'node:test';
import assert from 'node:assert/strict';
import { CARS as BASE, DEFAULT_MODS, fit, horsepower, STOCK } from '../src/cars.js';
import { Vehicle, STEP } from '../src/vehicle.js';
import { World } from '../src/world.js';

const full = { engine: 2, exhaust: true, wing: true, wide: true, lowered: true, wheels: true };
const CARS = BASE.flatMap(c => [{ ...fit(c, STOCK), name: c.name + ' standard' }, { ...fit(c, full), name: c.name + ' modified' }]);
const MPH = 2.23694, idle = { steer: 0, throttle: 0, brake: 0, handbrake: false };
// Endless flat tarmac, so figures do not depend on the track.
const flat = () => ({
  sample: (x, z, o = {}) => Object.assign(o, { h: 0, paved: true }), normal: (x, z, o) => o.set(0, 1, 0),
  rail: (x, z, o) => Object.assign(o, { depth: 0 }), spawn: () => ({ x: 0, z: 0, yaw: 0 }), road: () => ({ lat: Infinity }),
});
const run = (car, sec, input, each) => { for (let t = 0; t < sec; t += STEP) { car.step({ ...idle, ...(typeof input === 'function' ? input(t) : input) }); if (each?.(t)) return t; } return Infinity; };
const deg = r => r * 180 / Math.PI;

for (const spec of CARS) test(spec.name, async t => {
  await t.test('sits still when parked', () => {
    const c = new Vehicle(spec, flat()); run(c, 5, {});
    assert.ok(c.vel.length() < .02, `drifting at ${c.vel.length()}`);
    assert.ok(Math.abs(c.pos.x) + Math.abs(c.pos.z) < .1 && c.up.y > .999);
  });
  await t.test('accelerates, tops out and stops like a fast car', () => {
    const c = new Vehicle(spec, flat());
    const t60 = run(c, 15, { throttle: 1 }, () => c.speed * MPH > 60);
    run(c, 70, { throttle: 1 }); const top = c.speed * MPH, gear = c.gear;
    const b = new Vehicle(spec, flat()); run(b, 30, { throttle: 1 }, () => b.speed * MPH > 70);
    const z = b.pos.z; run(b, 10, { brake: 1 }, () => b.speed < .7);
    const stop = Math.abs(b.pos.z - z) * 3.281;
    t.diagnostic(`0-60 ${t60.toFixed(2)}s, top ${top.toFixed(0)} mph in gear ${gear}, 70-0 ${stop.toFixed(0)} ft, sideways ${c.pos.x.toFixed(2)} m`);
    assert.ok(t60 > 2 && t60 < 4.7); assert.ok(top > 165 && top < 250); assert.ok(stop < 180 && stop > 90);
    assert.ok(Math.abs(c.pos.x) < 1);
  });
  await t.test('full steering at speed corners without spinning', () => {
    for (const mph of [40, 80, 130]) {
      const c = new Vehicle(spec, flat()); run(c, 40, { throttle: 1 }, () => c.speed * MPH > mph);
      let max = 0, minUp = 1, yaw = 0;
      run(c, 3, () => ({ steer: 1, throttle: c.speed * MPH < mph ? .6 : 0 }), t => { max = Math.max(max, Math.abs(c.beta)); minUp = Math.min(minUp, c.up.y); yaw = c.ang.y; });
      t.diagnostic(`${mph} mph: ${(Math.abs(yaw) * c.vel.length() / 9.81).toFixed(2)} g, body slip ${deg(max).toFixed(0)} deg, roll ${deg(Math.acos(minUp)).toFixed(1)} deg`);
      assert.ok(yaw < -.1, 'turns right'); assert.ok(deg(max) < 22, `slip ${deg(max)}`); assert.ok(minUp > .97);
    }
  });
  await t.test('handbrake starts a drift that holds and then recovers', () => {
    const c = new Vehicle(spec, flat()); run(c, 40, { throttle: 1 }, () => c.speed * MPH > 55);
    run(c, .7, { steer: 1, handbrake: true, throttle: .3 });
    const angles = []; run(c, 3, { steer: .6, throttle: 1 }, () => { angles.push(deg(Math.abs(c.beta))); });
    const speed = c.speed * MPH;
    const held = angles.filter(a => a > 10).length / angles.length, max = Math.max(...angles);
    run(c, 2.5, { throttle: .3 });
    t.diagnostic(`max ${max.toFixed(0)} deg, sliding ${(held * 100).toFixed(0)}% of 3 s, ${speed.toFixed(0)} mph, after release ${deg(Math.abs(c.beta)).toFixed(1)} deg`);
    assert.ok(max > 15 && max < 75); assert.ok(held > .5); assert.ok(deg(Math.abs(c.beta)) < 6); assert.ok(c.speed > 5);
  });
  await t.test('brake becomes reverse, and manual gears work', () => {
    const c = new Vehicle(spec, flat()); run(c, 3, { brake: 1 });
    assert.ok(c.speed < -3 && c.gear === -1);
    const m = new Vehicle(spec, flat()); m.manual = true; run(m, 6, { throttle: 1 });
    assert.equal(m.gear, 1); assert.ok(m.wheelRpm() < spec.redline * 1.05);
    m.shiftBy(1); assert.equal(m.gear, 2);
  });
  await t.test('stays on the right side of the guardrail', () => {
    const w = new World(), c = new Vehicle(spec, w);
    run(c, 12, { throttle: 1, steer: .5 * w.outer }, () => {
      assert.ok(Number.isFinite(c.pos.x)); const q = w.road(c.pos.x, c.pos.z);
      assert.ok(!(q.lat * w.outer < Infinity && q.lat * w.outer > 11), `through the rail: ${q.lat}`);
    });
    assert.ok(c.up.y > .8);
  });
});

// A simple driver follows the road, proving the whole loop is drivable.
test('laps the whole track', t => {
  const w = new World(), c = new Vehicle(CARS[0], w); let far = 0, last = 0, laps = 0, worst = 0;
  const time = run(c, 240, () => {
    const q = w.road(c.pos.x, c.pos.z), a = w.pts[(q.i + 8) % w.n], d = w.dir[(q.i + 8) % w.n];
    const dx = a.x - d.z * 3.7 - c.pos.x, dz = a.z + d.x * 3.7 - c.pos.z;
    const err = Math.atan2(dx * c.right.x + dz * c.right.z, dx * c.fwd.x + dz * c.fwd.z);
    return { steer: Math.max(-1, Math.min(1, err * 4)), throttle: c.speed < 31 ? .7 : 0 };
  }, t => { const q = w.road(c.pos.x, c.pos.z); worst = Math.max(worst, Math.abs(q.lat)); if (t > 20 && last > w.n - 20 && q.i < 20) laps++; last = q.i; return laps > 0; });
  t.diagnostic(`${(w.length / 1609).toFixed(2)} miles in ${time.toFixed(0)} s, widest ${worst.toFixed(1)} m from centre`);
  assert.equal(laps, 1); assert.ok(worst < 9.6);
});

test('parts change how each car drives', t => {
  const corner = (c, realism = .5) => { const v = new Vehicle(c, flat()); v.tune.realism = realism; run(v, 40, { throttle: 1 }, () => v.speed * MPH > 80); let g = 0, roll = 0, n = 0; run(v, 5, () => ({ steer: 1, throttle: v.speed * MPH < 80 ? .6 : 0 }), t => { if (t > 3) { n++; g += (Math.abs(v.ang.y) * v.vel.length() / 9.81 - g) / n; } // steady grip, not the turn-in spike
    roll = Math.max(roll, Math.acos(v.up.y)); }); return { g, roll }; };
  const quick = c => { const v = new Vehicle(c, flat()); return run(v, 30, { throttle: 1 }, () => v.speed * MPH > 120); };
  for (const base of BASE) {
    const stock = fit(base, STOCK), built = fit(base, full), a = corner(stock), b = corner(built);
    t.diagnostic(`${base.id}: ${horsepower(stock)} to ${horsepower(built)} hp, 0-120 ${quick(stock).toFixed(1)} to ${quick(built).toFixed(1)} s, ${a.g.toFixed(2)} to ${b.g.toFixed(2)} g, roll ${deg(a.roll).toFixed(1)} to ${deg(b.roll).toFixed(1)} deg`);
    assert.ok(quick(built) < quick(stock)); assert.ok(b.g > a.g); assert.ok(b.roll < a.roll);
    assert.ok(corner(stock, 0).g > corner(stock, 1).g, 'realism lowers grip');
    for (const id of ['exhaust', 'wing', 'wide', 'lowered', 'wheels']) assert.notDeepEqual({ ...fit(base, { ...STOCK, [id]: true }), mods: 0 }, { ...stock, mods: 0 });
  }
  assert.ok(DEFAULT_MODS.m4.wing);
});

test('automatic goes straight to the right gear', t => {
  for (const spec of CARS) for (const mph of [30, 45, 60, 75, 90, 110]) {
    const c = new Vehicle(spec, flat()), hold = () => { const v = c.speed * MPH; return { throttle: v < mph ? (c.speed < 1 || v < mph - 5 ? .6 : .22) : 0, brake: v > mph + 4 ? .3 : 0 }; };
    run(c, 25, hold);
    const cruise = c.gear, log = [c.gear]; let shifted = 0, best;
    run(c, 1.2, s => ({ throttle: Math.min(1, s / .15) }), s => { if (c.gear !== log.at(-1)) { log.push(c.gear); shifted ||= s; best ??= c.wheelRpm() / spec.redline; } });
    const downs = log.filter((g, i) => i && g < log[i - 1]).length;
    assert.ok(downs <= 1, `${spec.name} at ${mph}: ${log.join('>')}`);
    if (downs) { assert.ok(shifted < .35, `slow kickdown ${shifted}`); }
    assert.ok(c.gear === 1 || c.wheelRpm(c.gear - 1) > spec.redline * .7, `${spec.name} at ${mph} left too high a gear: ${log.join('>')}`);
    // Lifting off briefly must not cause gear hunting.
    const g = c.gear; run(c, .3, { throttle: 0 }); assert.ok(Math.abs(c.gear - g) <= 1);
    if (mph === 60) t.diagnostic(`${spec.name}: cruising at 60 in gear ${cruise}, floored ${log.join(' to ')} after ${shifted.toFixed(2)} s`);
  }
});

test('automatic works down through the gears when slowing', t => {
  for (const spec of CARS) for (const [name, brake] of [['coasting', 0], ['light braking', .25], ['hard braking', 1]]) {
    const c = new Vehicle(spec, flat()); run(c, 40, { throttle: 1 }, () => c.speed * MPH > 100);
    while (c.speed * MPH < 95) c.step({ steer: 0, throttle: 1, brake: 0, handbrake: false });
    const log = [`${c.gear}`]; let last = c.gear;
    run(c, 120, { throttle: 0, brake }, () => {
      if (c.speed * MPH < 6) return;
      if (c.gear !== last) { assert.equal(c.gear, last - 1, `${spec.name} ${name}: ${last} to ${c.gear}`); last = c.gear; log.push(`${last} at ${(c.speed * MPH).toFixed(0)}`); }
      if (c.speed * MPH > 25 && c.sinceShift > .6) assert.ok(c.wheelRpm() > spec.redline * .24, `${spec.name} ${name} lugging in ${c.gear}`);
      assert.ok(c.wheelRpm() < spec.redline * 1.03);
    });
    if (!spec.mods || spec.name.includes('standard')) t.diagnostic(`${spec.name}, ${name}: ${log.join(', ')} mph`);
  }
});
