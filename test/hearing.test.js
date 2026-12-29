// What friends sound like is worked out in every frame while they are here, so an error in it stops the game for everybody in the room.
import test from 'node:test';
import assert from 'node:assert/strict';
import { Voice } from '../src/voice.js';
import { RADIO } from '../src/music.js';

// Audio that only counts: every node takes every call, and every dial remembers where it was last set.
const dial = () => ({ value: 0, setTargetAtTime(v) { assert.ok(Number.isFinite(v), 'a dial was set to ' + v); this.value = v; }, setValueAtTime(v) { this.value = v; }, exponentialRampToValueAtTime() {} });
const node = () => new Proxy({ connect: o => o, disconnect() {}, start() {}, getFloatTimeDomainData() {} }, { get: (o, k) => k in o ? o[k] : typeof k === 'string' ? o[k] = dial() : undefined, set: (o, k, v) => { o[k] = v; return true; } });
const ctx = new Proxy({ currentTime: 0 }, { get: (o, k) => k in o ? o[k] : /^create/.test(k) ? node : undefined });
globalThis.Audio ??= class { paused = true; play() { return Promise.resolve(); } pause() {} }; globalThis.fetch = () => Promise.reject(new Error('offline'));

test('a friend is heard in every state they can be in, without an error', async () => {
  const right = { x: 1, z: 0 }, song = { on: true, index: 0, at: 3, volume: .6 }, songs = [null, { ...song, on: false, source: 'radio' }, { ...song, source: 'radio' }, { ...song, source: 'mine' }, { ...song, source: 'youtube', video: null }];
  for (const echo of [null, node()]) for (const s of songs) for (const talks of [false, true]) for (const inside of [false, true]) for (const d of [0, 6, 60, 400, 1e9]) {
    const v = new Voice({ ctx, outer: node(), echo, noise: {} }); v.add('a'); v.told('a', s); const l = v.lines.get('a'); if (talks) l.voice = { stream: {} }; if (s?.source === 'mine') l.live = { stream: {} };
    const o = { x: d * .6, z: -d * .8, d, near: talks, radio: talks, channel: 1, window: .5, fwd: d ? { x: 0, z: -1 } : undefined }; for (let i = 0; i < 3; i++) { v.update(new Map([['a', o]]), right, inside, .3); v.update(new Map(), right, inside); }
    if (s?.source === 'mine') assert.ok(d === 6 ? l.live.at.g.gain.value > 0 : d < 90 || l.live.at.g.gain.value === 0); if (s?.on && s.source === 'radio' && RADIO[0] && d === 6) assert.ok(l.play, 'their radio plays here'); v.remove('a');
  }
  await new Promise(r => setTimeout(r));
});
