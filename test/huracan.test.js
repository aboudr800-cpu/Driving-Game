import test from 'node:test'; import assert from 'node:assert/strict';
import { CARS, DEFAULT_MODS, fit, modsOf, STOCK } from '../src/cars.js'; import { SPOTS } from '../src/shapes.js'; import { burnt, extra, film, torched } from '../src/torch.js'; import { Vehicle } from '../src/vehicle.js'; import { World } from '../src/world.js';
const world = new World(), base = CARS.find(c => c.id === 'huracan');
test('only the Huracan is offered the twin-turbo kit, and only the kit gives it the power and the long flames', () => {
  for (const { id } of CARS) { assert.equal(modsOf(id).some(([k]) => k === 'twin'), id === 'huracan', id); assert.equal('twin' in (SPOTS[id] ?? {}), id === 'huracan', id); }
  const plain = fit(base, STOCK), kit = fit(base, DEFAULT_MODS.huracan); assert.ok(kit.torque > plain.torque * 1.5 && kit.mass > plain.mass); assert.ok(!plain.mods.twin && kit.mods.twin); assert.ok(Math.abs(SPOTS.huracan.twin[0] - .1) < .01, 'a long flame out of each pipe, not one between them'); assert.ok(SPOTS.huracan.tips.length > 0, 'the ordinary flames come out of the ordinary pipes');
});
test('the long flames take letting go of the gas at 6000 rpm or more', () => {
  const car = { spec: fit(base, DEFAULT_MODS.huracan) }, at = (throttle, rpm, who = car) => torched(Object.assign(who, { throttle, rpm }));
  assert.ok(!at(0, 900)); assert.ok(!at(1, 5900)); assert.ok(!at(0, 5850), 'let go too early'); assert.ok(!at(1, 7500), 'the gas is still down'); assert.ok(at(0, 7400)); assert.equal(at(0, 4800), 7500, 'it remembers the revs until the first bang'); burnt(car); assert.ok(!at(0, 4700), 'one long flame each time');
  assert.ok(!at(1, 4800)); assert.ok(!at(0, 4700), 'it has to get up there again'); at(1, 8000); assert.ok(!at(1, 5400), 'a gear change'); assert.ok(!at(0, 5400)); const plain = { spec: fit(base, STOCK) }; at(1, 8000, plain); assert.ok(!at(0, 7900, plain), 'only the kit');
});
test('a gear change or the limiter is not letting go of the gas', () => {
  const car = { spec: fit(base, DEFAULT_MODS.huracan), throttle: 1, pedal: 1, rpm: 8300 }; torched(car); car.throttle = 0; assert.ok(!torched(car)); car.rpm = 5600; assert.ok(!torched(car)); car.pedal = 0; assert.ok(!torched(car), 'let go just after it, at low revs');
  Object.assign(car, { throttle: 1, pedal: 1, rpm: 8000 }); torched(car); car.throttle = car.pedal = 0; assert.equal(torched(car), 8000);
});
test('every 1000 rpm above 6000 keep the long flame half a second longer, without a jump in the film', () => {
  assert.equal(extra(6000), 0); assert.equal(extra(7000), .5); assert.equal(extra(8000), 1);
  for (const rpm of [6000, 6100, 7000, 7600, 8500]) for (const seed of [0, 2]) {
    const more = extra(rpm) * 60; let last = 0, was = 0;
    for (let t = 0; t < 53 + more; t += .5) { const [n, old, left] = film(t, more, seed); assert.ok(n >= 0 && n <= 53 && (!left || (old >= 0 && old <= 53)), `${rpm} at ${t}`); if (left <= was) assert.ok(Math.abs(n - last) < .51, `${rpm} jumps at ${t}`); last = n; was = left; } // a new pass starts with the old picture whole
    assert.ok(film(52.9 + more, more, seed)[0] > 52, 'it ends where the film ends');
  }
});
test('a car that is only looked at stands on the ground', () => {
  for (const c of CARS) { const car = new Vehicle(fit(c, DEFAULT_MODS[c.id]), world), p = world.spawn(); car.place(p, true); const y = car.pos.y; for (let i = 0; i < 240; i++) car.step({ steer: 0, throttle: 0, brake: 0, handbrake: true }); assert.ok(Math.abs(car.pos.y - y) < .012, `${c.id} moves ${((car.pos.y - y) * 1000).toFixed(1)} mm once it is let go`); }
});
