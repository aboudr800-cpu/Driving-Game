import test from 'node:test';
import assert from 'node:assert/strict';
import { contrast, shades, UI_COLOR } from '../src/uiColor.js';

test('the menus keep their orange until another colour is picked', () => { assert.equal(shades(UI_COLOR).go, UI_COLOR); assert.equal(shades(undefined).go, UI_COLOR); assert.equal(shades('nonsense').go, UI_COLOR); assert.equal(shades('#00C8FF').go, '#00c8ff'); });
test('any accent colour stays readable', () => {
  for (const r of [0, 60, 128, 200, 255]) for (const g of [0, 60, 128, 200, 255]) for (const b of [0, 60, 128, 200, 255]) {
    const pick = '#' + [r, g, b].map(v => v.toString(16).padStart(2, '0')).join(''), c = shades(pick);
    assert.ok(contrast(c.go, '#101215') >= 3.2, `${pick} cannot be seen on the panels`); assert.ok(contrast(c.on, c.go) >= 4, `${pick}: words on the big button, ${contrast(c.on, c.go)}`); assert.ok(contrast(c.soft, '#101215') >= 7, `${pick}: small words`);
  }
});
