import test from 'node:test';
import assert from 'node:assert/strict';
import { leak, place } from '../src/stereo.js';

test('a friend’s stereo gets out through the windows, bass through the metal, and dulls on the way', () => {
  const shut = leak(5, 0, 1), open = leak(5, 1, 1), front = leak(5, 1, 0), far = leak(60, 1, 1); assert.ok(open.glass > shut.glass * 8 && open.top > shut.top * 3); assert.equal(shut.metal, open.metal); assert.ok(front.glass < open.glass * .6); assert.ok(far.air < open.air * .5 && far.around > open.around);
});
test('where it is: to the right and ahead of whoever listens, whichever way they look', () => {
  for (const yaw of [0, .7, 2.4, -3]) { const right = { x: Math.cos(yaw), z: -Math.sin(yaw) }, fwd = { x: -Math.sin(yaw), z: -Math.cos(yaw) }, p = place(right.x * 3 + fwd.x * 8, right.z * 3 + fwd.z * 8, right); assert.ok(Math.abs(p.right - 3) < 1e-9 && Math.abs(p.ahead - 8) < 1e-9); }
});
