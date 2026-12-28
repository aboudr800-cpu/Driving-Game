import test from 'node:test'; import assert from 'node:assert/strict'; import { Pace, STEPS } from '../src/pace.js';
const run = (p, seconds, cost, { clock = false, floor = 4, cpu = 3 } = {}) => { for (let t = 0; t < seconds * 1000;) { const card = cost * p.scale ** 2, ms = Math.max(card, cpu, floor); p.tick(ms, clock ? card : null); t += ms; } };

test('without a goal the picture is always whole', () => { const p = new Pace(0); run(p, 20, 60); assert.equal(p.scale, 1); });
test('a card with room to spare draws every point', () => { for (const clock of [true, false]) { const p = new Pace(120); run(p, 30, 5, { clock }); assert.equal(p.scale, 1); } });
test('a slow card gets a smaller picture until it keeps up', () => { for (const clock of [true, false]) { const p = new Pace(120); run(p, 40, 13, { clock }); assert.ok(p.scale < .85 && p.scale >= .7, `${clock} ${p.scale}`); } });
test('it never goes below the smallest size', () => { const p = new Pace(240); run(p, 60, 80, { clock: true }); assert.equal(p.scale, STEPS.at(-1)); });
test('when the processor is what is slow, the picture is left alone', () => { let small = 0, all = 0; for (const clock of [true, false]) { const p = new Pace(120); for (let k = 0; k < 120; k++) { run(p, 1, 4, { clock, cpu: 15 }); all++; if (p.scale < 1) small++; } } assert.ok(small / all < .06, small + ' of ' + all); });
test('it grows back when there is less to draw', () => { for (const clock of [true, false]) { const p = new Pace(120); run(p, 30, 14, { clock }); assert.ok(p.scale < 1); run(p, clock ? 30 : 300, 4, { clock }); assert.equal(p.scale, 1); } });
test('it settles instead of flickering between two sizes', () => { for (const clock of [true, false]) { const p = new Pace(120); run(p, 40, 11, { clock }); let changes = 0, was = p.scale; for (let k = 0; k < 120; k++) { run(p, 1, 11, { clock }); if (p.scale !== was) changes++; was = p.scale; } assert.ok(changes <= 14, clock + ' ' + changes); } });
