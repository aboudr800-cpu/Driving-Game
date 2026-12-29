// The car's sound is worked out in every frame: one part that is used but never made stops the game for everybody. audio.js itself needs a browser, so this reads it.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';

test('every part of the sound that is used has been made', () => {
  const src = fs.readFileSync(new URL('../src/audio.js', import.meta.url), 'utf8').split('\n').map(l => l.replace(/(^|\s)\/\/ .*$/, '')).join('\n'), used = new Set([...src.matchAll(/this\.(\w+)\.(?:g|f|osc|soft)\b/g)].map(m => m[1])); assert.ok(used.size >= 8, `only ${used.size} found`);
  for (const name of used) assert.ok(new RegExp(`this\\.${name} = `).test(src), `this.${name} is used and never made`);
});
