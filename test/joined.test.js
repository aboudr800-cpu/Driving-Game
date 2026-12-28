// Where force feedback and tires on one side and the driver with working paddles on the other meet in the same car.
import test from 'node:test';
import assert from 'node:assert/strict';
import { CARS, fit, STOCK } from '../src/cars.js';
import { STEP, Vehicle } from '../src/vehicle.js';

const road = { sample: (x, z, o = {}) => Object.assign(o, { h: 0, paved: true }), normal: (x, z, n) => n.set(0, 1, 0), rail: (x, z, o = {}) => Object.assign(o, { depth: 0 }), road: () => ({ lat: 0, i: 0 }), spawn: () => ({ x: 0, z: 0, yaw: 0 }) }, hands = { catch: .5, help: 0, tc: 1, abs: 1, donuts: true };
const drive = (c, i, sec, each = () => {}) => { for (let t = 0; t < sec; t += STEP) { c.step({ steer: 0, throttle: 0, brake: 0, handbrake: false, wheel: hands, ...i }); each(c); } };

test('with a steering wheel no car lifts its front wheels at launch either', () => {
  for (const base of CARS) for (const engine of base.swap ? [0, 3, 4] : [0, 3]) { const c = new Vehicle(fit(base, { ...STOCK, engine }), road); drive(c, {}, .5); let up = 0; drive(c, { throttle: 1 }, 3, c => { up += !c.wheels[0].grounded && !c.wheels[1].grounded; }); assert.equal(up, 0, `${base.id} ${engine}`); assert.ok(c.speed > 10); }
});
test('with a steering wheel a paddle picks the gear in an automatic for a while, and starting afresh forgets it', () => {
  const c = new Vehicle(fit(CARS[0], STOCK), road); drive(c, { throttle: .5 }, 8); drive(c, { throttle: .12 }, 4); const gear = c.gear, way = gear > 2 ? -1 : 1; c.shiftBy(way); assert.equal(c.gear, gear + way); drive(c, { throttle: .12 }, 2); assert.equal(c.gear, gear + way); assert.ok(c.chosen > 0); c.place({ x: 0, z: 0, yaw: 0 }); assert.equal(c.chosen, 0); assert.equal(c.column, 0); assert.ok(c.wheels.every(w => w.sy === 0));
});
test('a car on other tires keeps its paddles and its launch', () => {
  const c = new Vehicle(fit(CARS.find(c => c.id === 'gt2rs'), { ...STOCK, engine: 3 }, { front: { tire: 'drag' }, rear: { tire: 'drag' } }), road); drive(c, {}, .5); let up = 0; drive(c, { throttle: 1 }, 3, c => { up += !c.wheels[0].grounded && !c.wheels[1].grounded; }); assert.equal(up, 0); const { taps } = c; c.shiftBy(-1); assert.equal(c.taps, taps + 1);
});
