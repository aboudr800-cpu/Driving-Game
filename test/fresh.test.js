import test from 'node:test';
import assert from 'node:assert/strict';
import { changes } from '../src/changes.js';
import { brought, Fresh, missed } from '../src/fresh.js';

test('a newer version is offered once, and ignoring it holds until the next one', async () => {
  let live = 'a', shown = 0, hidden = 0, reloads = 0; const f = new Fresh('a', '1', { ask: async () => { if (live === null) throw new Error('offline'); return { version: live }; }, show: () => shown++, hide: () => hidden++, again: () => reloads++ });
  await f.look(); assert.equal(shown, 0); live = null; await f.look(); live = undefined; await f.look(); assert.equal(shown, 0);
  live = 'b'; await f.look(); await f.look(); assert.equal(shown, 1);
  f.ignore(); assert.equal(hidden, 1); await f.look(); assert.equal(shown, 1); assert.equal(reloads, 0);
  live = 'c'; await f.look(); assert.equal(shown, 2); f.update(); assert.equal(reloads, 1);
});

test('the pop-up lists what is new since the version being played', () => {
  const all = [{ id: '3', items: [['c', '']] }, { id: '2', items: [['b', '']] }, { id: '1', items: [['a', '']] }], names = seen => missed(all, seen).map(i => i[0]).join('');
  assert.equal(names('1'), 'cb'); assert.equal(names('3'), ''); assert.equal(names('gone'), 'c'); assert.deepEqual(missed(undefined, '1'), []);
  assert.equal(new Set(changes.map(c => c.id)).size, changes.length); for (const c of changes) for (const i of c.items) assert.ok(i.length === 2 && i.every(Boolean));
});

test('opening a newer version tells what it brought: since the last list read, a few for an older player, nothing for a new one', () => {
  const all = ['4', '3', '2', '1'].map(id => ({ id, items: [[id, '']] })), names = (...a) => brought(all, ...a).map(i => i[0]).join('');
  assert.equal(names('2', true), '43'); assert.equal(names('4', true), ''); assert.equal(names(null, true), '432'); assert.equal(names(null, false), ''); assert.equal(names('gone', true), '4');
});
