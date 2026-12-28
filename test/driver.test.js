import test from 'node:test';
import assert from 'node:assert/strict';
import { Feet, Hands, hasSeat } from '../src/driver.js';
import { CARS } from '../src/cars.js';
import SEATS from '../src/seats.json' with { type: 'json' };

const D = Math.PI / 180, HOME = 61 * D, run = (h, from, to, time, dt = 1 / 60) => { const n = Math.max(1, Math.round(time / dt)); for (let i = 1; i <= n; i++) { h.update(from + (to - from) * i / n, dt); check(h); } };
// A hand is never beyond where its arm reaches, and never do both let go at once.
function check(h) { for (const x of h.pair) { const own = x.at * x.s; assert.ok(own > -25 * D && own < 122 * D, `hand at ${(own / D).toFixed()}`); assert.ok(Number.isFinite(x.at + x.on + x.lift)); } assert.ok(!(h.pair[0].move && h.pair[1].move)); }

test('every car has a seat, with hands on the rim and pedals', () => {
  for (const { id } of CARS) { assert.ok(hasSeat(id), id); const s = SEATS[id]; assert.equal(s.still.length, 7); assert.equal(s.rim.length, 72); assert.ok(s.pedals.gas && s.pedals.brake); assert.ok(s.hands[0][0] < 0 && s.hands[1][0] > 0, 'left hand left, right hand right'); }
});
test('hands sit at ten and two and go with the wheel', () => {
  const h = new Hands([90, 270, 180]); h.update(0, .016); assert.deepEqual(h.pair.map(x => Math.round(x.at / D)), [61, -61]);
  run(h, 0, .5, .4); for (const x of h.pair) { assert.ok(Math.abs(x.at - x.s * HOME - .5) < 1e-6); assert.ok(Math.abs(x.on - x.s * HOME) < 1e-6, 'the same place on the rim'); }
});
test('long turns take a new grip, and straight ahead ends at ten and two', () => {
  for (const way of [1, -1]) for (const time of [.2, 1, 4]) { const h = new Hands([90, 270, 180]); run(h, 0, 3 * way, time); let moved = h.pair.some(x => Math.abs(x.on - x.s * HOME) > .5); assert.ok(moved); run(h, 3 * way, 0, time); run(h, 0, 0, 2); for (const x of h.pair) { assert.ok(Math.abs(x.at - x.s * HOME) < .13, `${way} ${time} ${x.at / D}`); assert.ok(x.lift < .01); } }
});
test('several turns of a real wheel, and a jump, keep the hands in reach', () => { const h = new Hands([90, 270]); run(h, 0, 9, 3); run(h, 9, -9, 3); h.update(4, .016); check(h); run(h, 4, 4.1, .1); });
test('feet: gas, brake, both for a burnout, and the clutch', () => {
  const go = (f, s) => { for (let i = 0; i < 60; i++) f.update(s, 1 / 60); }, f = new Feet(true); go(f, { gas: 1 }); assert.ok(f.press.gas > .95 && f.right < .05);
  go(f, { brake: 1 }); assert.ok(f.press.brake > .95 && f.press.gas < .02 && f.right > .95 && f.left.brake < .05); go(f, { gas: 1, brake: 1 }); assert.ok(f.press.brake > .9 && f.press.gas > .9 && f.right < .05 && f.left.brake > .95);
  go(f, { gas: .2, shifting: true }); assert.ok(f.press.clutch > .9); const auto = new Feet(false); go(auto, { shifting: true }); assert.equal(auto.press.clutch, 0); const left = new Feet(false, true); go(left, { brake: 1 }); assert.ok(left.left.brake > .95 && left.right < .05 && left.press.brake > .9);
});
