import test from 'node:test';
import assert from 'node:assert/strict';
import { Wipers } from '../src/wipers.js';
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
