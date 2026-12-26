// The shift lights on the SVJ's wheel.
import test from 'node:test';
import assert from 'node:assert/strict';
import { shiftLights } from '../src/shift.js';

test('shift lights are off at low revs, fill up one by one, and flash when it is time to change up', () => {
  const top = 8700; let last = 0; for (let r = 800; r <= top; r += 20) { const { lit } = shiftLights(r, top); assert.ok(lit >= last && lit - last <= 1); last = lit; }
  assert.equal(shiftLights(4000, top).lit, 0); assert.ok(shiftLights(6500, top).lit > 2 && !shiftLights(6500, top).flash); assert.deepEqual(shiftLights(8280, top), { lit: 10, flash: false }); assert.ok(shiftLights(8500, top).flash);
});
