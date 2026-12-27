import test from 'node:test';
import assert from 'node:assert/strict';
import { settings, SYSTEMS } from '../src/speakers.js';
import { CARS } from '../src/cars.js';

const list = Array.isArray(CARS) ? CARS : Object.values(CARS);
test('every car has a sound system of its own', () => { for (const c of list) assert.ok(SYSTEMS[c.id], c.id); assert.equal(Object.keys(SYSTEMS).length, list.length); });
test('at 0 the music is left as it was, inside and out', () => {
  for (const s of Object.values(SYSTEMS)) for (const inside of [true, false]) for (const open of [0, 1]) { const v = settings(s, inside, open, 0); assert.ok(v.floor <= 10 && v.door >= 19999 && v.level === 1); for (const k of ['sub', 'body', 'top', 'room', 'drive', 'across', 'near', 'late']) assert.equal(Math.abs(v[k]), 0, k); }
});
test('from outside it is muffled and quieter, and opens up with the window', () => {
  for (const [id, s] of Object.entries(SYSTEMS)) { const seat = settings(s, true, 0, 1), shut = settings(s, false, 0, 1), open = settings(s, false, 1, 1); assert.ok(shut.door < open.door && open.door < seat.door, id); assert.ok(shut.level < open.level && open.level < seat.level, id); }
});
