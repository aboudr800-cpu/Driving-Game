// Fetching what a car needs when it is first wanted, and working out the engine loops beside the game.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { ahead, once, trouble, until } from '../src/stock.js';
import { buildLoop } from '../src/engineLoops.js';

const quiet = async run => { const say = console.error; console.error = () => {}; try { return await run(); } finally { console.error = say; } };

test('everyone who asks for the same car shares one download', async () => {
  let n = 0; const load = once('model', async () => { n++; await null; }), [a, b] = await Promise.all([load('m4'), load('m4')]);
  assert.ok(a && b); assert.equal(await load('m4'), true); assert.equal(n, 1); await load('svj'); assert.equal(n, 2);
});

test('a download that fails is told, and tried again when asked again', () => quiet(async () => {
  let n = 0, told = 0; trouble.tell = () => told++; const load = once('model', async () => { if (++n < 3) throw new Error('offline'); });
  assert.equal(await load('m4'), false); assert.equal(await load('m4'), false); assert.equal(await load('m4'), true); assert.equal(await load('m4'), true); assert.equal(n, 3); assert.equal(told, 2); trouble.tell = null;
}));

test('waiting for a car ends when it is there, or when nobody wants it any more', async () => {
  let n = 0; assert.equal(await until(async () => ++n === 3, undefined, 1), true); assert.equal(n, 3);
  let wanted = 3; n = 0; assert.equal(await until(async () => { n++; return false; }, () => wanted-- > 0, 1), false); assert.equal(n, 3);
});

test('files for later come one at a time, quietly, and failures are tried again', async () => {
  let open = 0, most = 0; const got = [], bad = new Set(['b']), get = async (from, { priority }) => { assert.equal(priority, 'low'); most = Math.max(most, ++open); await new Promise(r => setTimeout(r, 1)); open--; got.push(from); if (bad.delete(from)) return { ok: false, status: 404 }; return { ok: true, arrayBuffer: async () => null }; };
  assert.equal(await ahead(['a', 'b', 'data:audio/wav;base64,', 'c'], { get, pause: async () => {}, wait: 1 }), 3); assert.deepEqual(got, ['a', 'b', 'b', 'c']); assert.equal(most, 1);
});

test('loops made beside the game are the same to the last bit', async () => {
  const sent = []; globalThis.self = { postMessage: m => sent.push(m) }; await import('../src/forge.js');
  for (const id of ['trackhawk', 'mclaren']) { const { inside } = JSON.parse(readFileSync(new URL(`../src/engines/${id}.json`, import.meta.url))), i = 4, recipe = { l: inside.loops[i], phase: inside.phase, seed: i + 1 };
    self.onmessage({ data: { n: i, ...recipe } }); const here = buildLoop(recipe.l, recipe.phase, recipe.seed), there = sent.pop(); assert.equal(there.n, i); assert.equal(there.rpm, here.rpm); assert.deepEqual(new Uint32Array(there.data.buffer), new Uint32Array(here.data.buffer)); }
});
