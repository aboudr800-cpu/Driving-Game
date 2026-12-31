import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { Wipers } from '../src/wipers.js';
import { CARS } from '../src/cars.js';
const run = (w, s, rain, snow = false, speed = 20) => { for (let i = 0; i < s * 60; i++) w.update(1 / 60, rain, snow, speed); return w; };

test('automatic wipers stay parked when dry, start in rain and park again after it', () => {
  const w = run(new Wipers(), 20, 0); assert.equal(w.strokes, 0); run(w, 20, .8); assert.ok(w.strokes > 15); assert.ok(w.water > .9); run(w, 60, 0); assert.equal(w.reach, 0); assert.equal(w.water, 0); const n = w.strokes; run(w, 20, 0); assert.equal(w.strokes, n);
});
test('harder rain wipes more often, and off means off', () => {
  assert.ok(run(new Wipers(), 60, .9).strokes > 1.3 * run(new Wipers(), 60, .2).strokes); const w = new Wipers(); w.mode = 'off'; assert.equal(run(w, 30, 1).strokes, 0);
});
test('a stop in the middle of a sweep still finishes it', () => {
  const w = new Wipers(); w.mode = 'fast'; run(w, .3, 0); assert.ok(w.reach > .1); w.mode = 'off'; run(w, 2, 0); assert.equal(w.reach, 0);
});
test('glass is dated by the blade: just wiped where it is, older elsewhere, never in the future', () => {
  const w = new Wipers(); w.mode = 'slow'; run(w, 20, .8);
  for (let i = 0; i < 400; i++) { w.update(1 / 60, .8, false, 20); for (const a of [.05, .5, .95]) { const t = w.wiped(a); assert.ok(t <= w.drops + 1e-6 && t > w.drops - 6, `${a} ${t} ${w.drops}`); } const near = [-.03, .03].map(d => w.wiped(Math.max(0, Math.min(1, w.reach + d)))); if (w.moving && w.at > .1) assert.ok(w.drops - Math.max(...near) < .15); }
});

test('in every car the blades clear the glass between the driver and the road', () => {
  let cars = 0; for (const { id, eye, wheelbase, frontWeight } of CARS) {
    const file = new URL(`../src/models/${id}.bin`, import.meta.url); if (!existsSync(file)) continue; const b = gunzipSync(readFileSync(file)), { screen, wipers } = JSON.parse(b.subarray(4, 4 + b.readUInt32LE(0)).toString()); if (!wipers) continue; cars++;
    const E = [eye[0], eye[1], eye[2] - wheelbase * (frontWeight - .5)], [u, v] = screen.up, c = screen.curve;
    for (const side of [-.1, 0, .1, .2]) for (const down of [-.02, .04, .08]) { // straight on, and a little to each side: more towards the middle of the car
      const dx = eye[0] > 0 ? -side : side, at = t => { const x = E[0] + dx * t, y = E[1] - down * t, z = E[2] - t, q = y * u + z * v; return [x, q, y * v - z * u - (c[0] + c[1] * x * x + c[2] * q + c[3] * q * q + c[4] * x * x * q + c[5] * x ** 4)]; };
      const from = Math.sign(at(0)[2]); let t = 0; while (t < 2.5 && Math.sign(at(t)[2]) === from) t += .002; assert.ok(t < 2.5, `${id}: no glass ahead`); const [x, q] = at(t); if (wipers.some(w => Math.hypot(x - w.pivot[0], q - w.pivot[1]) < .13) || wipers.every(w => q < w.pivot[1])) continue; // no blade reaches the foot of its own arm, nor the glass below where it is parked
      const clear = wipers.some(w => { const X = x - w.pivot[0], Y = q - w.pivot[1], r = Math.hypot(X, Y), a = (Math.atan2(Y, X) - w.angle - Math.asin(Math.max(-1, Math.min(1, w.miss / r)))) / w.sweep; return r > w.reach[0] && r < w.reach[1] && a > 0 && a < 1; });
      assert.ok(clear, `${id}: rain stays at ${x.toFixed(2)}, ${q.toFixed(2)}, looking ${side} aside and ${down} down`);
    }
  }
  assert.ok(cars > 9);
});
