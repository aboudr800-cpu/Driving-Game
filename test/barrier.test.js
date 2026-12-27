import test from 'node:test';
import assert from 'node:assert/strict';
import { CARS, fit, STOCK } from '../src/cars.js';
import { STEP, Vehicle } from '../src/vehicle.js';
import { RAIL, World } from '../src/world.js';

const w = new World(), none = { steer: 0, throttle: 0, brake: 0, handbrake: false }, lat = (x, z) => w.road(x, z).lat;
// Against the outer barrier, turned towards it by `lean`, then steering away: how long until the car is 3 m clear.
const clear = (id, lean, input) => {
  const spec = fit(CARS.find(c => c.id === id), STOCK), c = new Vehicle(spec, w), at = RAIL - spec.width / 2 * Math.cos(lean) - spec.length / 2 * Math.sin(lean) - .02, s = w.spawn(400, at); c.place({ ...s, yaw: s.yaw - lean }); c.step(none);
  if (lat(c.pos.x + c.fwd.x * 2, c.pos.z + c.fwd.z * 2) < at - .01) { c.place({ ...s, yaw: s.yaw + lean }); c.step(none); }
  const away = lat(c.pos.x + c.right.x * 2, c.pos.z + c.right.z * 2) > at ? -1 : 1; for (let t = 0; t < 6; t += STEP) { c.step({ ...none, ...input, steer: away * input.steer }); if (lat(c.pos.x, c.pos.z) < at - 3) return t; } return Infinity;
};
test('a car comes away from the barrier it leans on, forwards and in reverse', () => {
  for (const { id } of CARS) for (const steer of [.4, 1]) { for (const lean of [0, .5, 1.2]) { const t = clear(id, lean, { steer, throttle: .6 }); assert.ok(t < (steer < 1 ? 4.2 : 2.4), `${id} at ${lean}, wheel ${steer}: ${t}`); } const t = clear(id, 0, { steer, brake: 1 }); assert.ok(t < 3.2, `${id} in reverse, wheel ${steer}: ${t}`); }
});
