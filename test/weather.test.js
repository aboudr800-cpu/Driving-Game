import assert from 'node:assert/strict';
import test from 'node:test';
import { clock, KINDS, sunAt, Weather } from '../src/weather.js';
const random = (u = 7) => () => (u = u * 16807 % 2147483647) / 2147483647, run = (w, sec, dt = 1 / 30) => { for (let t = 0; t < sec; t += dt) w.step(dt); };

test('the sun rises in the east, stands highest over the sea at noon and sets in the west', () => {
  assert.ok(sunAt(8).x > 0 && sunAt(17).x < 0); assert.ok(sunAt(12).z > 0 && sunAt(12).y > .8); assert.ok(sunAt(12).y > sunAt(10).y && sunAt(0).y < -.5); const s = sunAt(9.3); assert.ok(Math.abs(Math.hypot(s.x, s.y, s.z) - 1) < 1e-9);
});
test('the clock runs at the chosen speed and wraps at midnight', () => {
  const w = new Weather(random()); w.hour = 23.5; w.minutes = 48; run(w, 120); assert.ok(Math.abs(w.hour - .5) < .02, `${w.hour}`); w.minutes = 0; const h = w.hour; run(w, 5); assert.equal(w.hour, h); assert.equal(clock(0), '12:00 AM'); assert.equal(clock(13.5), '1:30 PM'); assert.equal(clock(15), '3:00 PM');
});
test('rain wets the road, wet and snowy roads grip less, and it all recovers', () => {
  const w = new Weather(random()); assert.equal(w.slick, 1); w.choose('storm'); run(w, 40); assert.ok(w.wet > .95 && w.slick < .85 && w.pace < .95); w.choose('snow'); run(w, 60); assert.ok(w.white > .95 && w.slick < .65); w.choose('clear'); run(w, 60); assert.equal(w.slick, 1); assert.ok(w.pace > .99);
});
test('storms bring lightning, with thunder later', () => { const w = new Weather(random()); w.choose('storm', true); let flashes = 0, booms = 0; for (let i = 0; i < 90 * 30; i++) { const was = w.flash; w.step(1 / 30); if (w.flash > .95 && was < .9) flashes++; booms += w.thunder(1 / 30).length; } assert.ok(flashes >= 4 && booms >= 3 && booms <= flashes, `${flashes} ${booms}`); });
test('changing weather visits several kinds and stays sane at every hour', () => {
  const w = new Weather(random(99)), seen = new Set(); w.choose('auto'); w.minutes = 24; for (let i = 0; i < 7200; i++) { w.step(1); seen.add(w.kind); const l = w.look(); for (const v of [...l.sun, ...l.horizon, l.moon, w.slick, w.pace, w.dark, w.lampsOn]) assert.ok(Number.isFinite(v) && v >= 0 && v < 6, `${v}`); }
  assert.ok(seen.size >= 4, [...seen].join()); assert.ok(Object.keys(KINDS).length === 6);
});
test('noon is bright, midnight is dark and has lamps on', () => { const w = new Weather(random()); w.hour = 12; assert.ok(w.look().sun[0] > 3 && w.lampsOn === 0 && w.dark === 0); w.hour = 0; assert.ok(w.look().sun[0] === 0 && w.lampsOn === 1 && w.dark === 1 && w.look().moon > .9); });
