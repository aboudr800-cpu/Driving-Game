import test from 'node:test';
import assert from 'node:assert/strict';
import { Feet, Hands, hasSeat } from '../src/driver.js';
import { Vector3 } from 'three';
import { click, hasPaddles, Paddles } from '../src/paddles.js';
import { CARS } from '../src/cars.js';
import SEATS from '../src/seats.json' with { type: 'json' };

const D = Math.PI / 180, HOME = 61 * D, run = (h, from, to, time, dt = 1 / 60) => { const n = Math.max(1, Math.round(time / dt)); for (let i = 1; i <= n; i++) { h.update(from + (to - from) * i / n, dt); check(h); } };
// A hand is never beyond where its arm reaches, and never do both let go at once.
function check(h) { for (const x of h.pair) { const own = x.at * x.s; assert.ok(own > -36 * D && own < 203 * D, `hand at ${(own / D).toFixed()}`); assert.ok(Number.isFinite(x.at + x.on + x.lift)); } assert.ok(h.pair[0].to === null || h.pair[1].to === null); const gap = Math.abs(Math.atan2(Math.sin(h.pair[0].at - h.pair[1].at), Math.cos(h.pair[0].at - h.pair[1].at))); assert.ok(gap > 30 * D, `hands ${(gap / D).toFixed()} apart`); }

test('every car has a seat, with hands on the rim and pedals', () => {
  for (const { id } of CARS) { assert.ok(hasSeat(id), id); const s = SEATS[id]; assert.equal(s.still.length, 7); assert.equal(s.rim.length, 72); assert.ok(s.pedals.gas && s.pedals.brake); assert.ok(s.hands[0][0] < 0 && s.hands[1][0] > 0, 'left hand left, right hand right'); }
});
test('hands sit at ten and two and go with the wheel', () => {
  const h = new Hands([90, 270, 180]); h.update(0, .016); assert.deepEqual(h.pair.map(x => Math.round(x.at / D)), [61, -61]);
  run(h, 0, 1.25, .4); for (const x of h.pair) { assert.ok(Math.abs(x.at - x.s * HOME - 1.25) < 1e-6); assert.ok(Math.abs(x.on - x.s * HOME) < 1e-6, 'the same place on the rim'); }
});
test('long turns take a new grip, and straight ahead ends at ten and two', () => {
  for (const way of [1, -1]) for (const time of [.2, 1, 4]) { const h = new Hands([90, 270, 180]); run(h, 0, 3 * way, time); let moved = h.pair.some(x => Math.abs(x.on - x.s * HOME) > .5); assert.ok(moved); run(h, 3 * way, 0, time); run(h, 0, 0, 2); for (const x of h.pair) { assert.ok(Math.abs(x.at - x.s * HOME) < .13, `${way} ${time} ${x.at / D}`); assert.ok(x.lift < .01); } }
});
test('several turns of a real wheel, and a jump, keep the hands in reach', () => { const h = new Hands([90, 270]); run(h, 0, 9, 3); run(h, 9, -9, 3); h.update(4, .016); check(h); run(h, 4, 4.1, .1); });
test('feet end up right: gas, brake, both for a burnout, and the clutch', () => {
  const go = (f, s) => { for (let i = 0; i < 60; i++) f.update(s, 1 / 60); }, f = new Feet(true); go(f, { gas: 1 }); assert.ok(f.press.gas > .95 && f.right < .05);
  go(f, { brake: 1 }); assert.ok(f.press.brake > .95 && f.press.gas < .02 && f.right > .95 && f.left.brake < .05); go(f, { gas: 1, brake: 1 }); assert.ok(f.press.brake > .9 && f.press.gas > .9 && f.right < .05 && f.left.brake > .95);
  go(f, { gas: .2, shifting: true }); assert.ok(f.press.clutch > .9); const auto = new Feet(false); go(auto, { shifting: true }); assert.equal(auto.press.clutch, 0); const left = new Feet(false, true); go(left, { brake: 1 }); assert.ok(left.left.brake > .95 && left.right < .05 && left.press.brake > .9);
});
test('hands slide along the rim without a jump, at any speed of turning and wherever they start', () => {
  for (const home of [61, 84]) for (const time of [.15, .4, 1.5, 5]) for (const way of [1, -1]) { const h = new Hands([90, 270, 180], home), dt = 1 / 120; let was = h.pair.map(x => x.at), wheel = 0;
    for (let i = 0; i < (2 * time + 3) / dt; i++) { const t = i * dt, next = way * 2.9 * Math.sin(Math.min(Math.PI, t / time * Math.PI / 2)), turned = Math.abs(next - wheel); wheel = next; h.update(wheel, dt); check(h); h.pair.forEach((x, k) => { assert.ok(Math.abs(x.at - was[k]) < Math.max(turned, 11 * dt) + 1e-6, `${home} ${time}: ${Math.abs(x.at - was[k]) / dt}`); was[k] = x.at; }); }
    for (const x of h.pair) assert.ok(Math.abs(x.at - x.s * home * D) < .1 && x.lift < .01); }
});
test('a foot takes its time from one pedal to the other, and is never on both', () => {
  const f = new Feet(false); let t = 0, on = null, off = null; for (; t < .5; t += .01) f.update({ gas: 1 }, .01);
  for (t = 0; t < 1; t += .01) { const p = f.right; f.update({ brake: 1 }, .01); assert.ok(Math.abs(f.right - p) < .07); assert.ok(!(f.press.gas > .2 && f.press.brake > .05)); if (f.right > .1) off ??= t; if (f.press.brake > .5) on ??= t; } assert.ok(off > .05, `leaves at ${off}`); assert.ok(on > .3 && on < .6, `on the brake at ${on}`);
});
test('hands sit lower where there are paddles, with two fingers that reach them', () => {
  for (const { id } of CARS) { const s = SEATS[id]; assert.equal(s.home > 75, hasPaddles(id), id); assert.equal(!!s.reach, hasPaddles(id)); if (s.reach) for (const h of s.reach) assert.deepEqual(h.map(x => x.length), [6, 6]); }
  assert.equal(click(0), 0); assert.ok(click(.2) === 1); assert.equal(click(.45), 0);
});
test('left paddle for a higher gear, right for a lower one, and only that one moves', () => {
  const make = () => { const p = new Paddles({ axis: new Vector3(0, .3, .954), rim: { children: [], add() {} }, mats: {} }, 'gtd'); return p; }, car = { gear: 3, taps: 0, tapWay: 1 };
  const go = (p, set) => { Object.assign(car, set); let most = [0, 0]; for (let i = 0; i < 40; i++) { p.watch(car); p.update(1 / 60); most = most.map((m, k) => Math.max(m, p.pull[k])); } return most.map(m => +m.toFixed(1)); };
  const p = make(); assert.deepEqual(go(p, {}), [0, 0], 'nothing on getting in'); assert.deepEqual(go(p, { gear: 4 }), [1, 0], 'automatic up'); assert.deepEqual(go(p, { gear: 2 }), [0, 1], 'automatic down');
  assert.deepEqual(go(p, { gear: 3, taps: 1, tapWay: 1 }), [1, 0]); assert.deepEqual(go(p, { gear: 2, taps: 2, tapWay: -1 }), [0, 1]); assert.deepEqual(go(p, { taps: 3, tapWay: -1 }), [0, 1], 'refused'); assert.deepEqual(go(p, { gear: -1 }), [0, 0], 'reverse is not on a paddle');
});
