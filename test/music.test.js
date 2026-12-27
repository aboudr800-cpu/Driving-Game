import assert from 'node:assert/strict';
import { existsSync } from 'node:fs';
import test from 'node:test';
import { parseTube, RADIO, readTags, step } from '../src/music.js';

test('YouTube links of every usual shape are understood, others refused', () => {
  const id = 'dQw4w9WgXcQ'; for (const l of [id, `https://www.youtube.com/watch?v=${id}&t=4s`, `youtu.be/${id}?si=x`, `https://music.youtube.com/watch?v=${id}`, `https://youtube.com/shorts/${id}`, ` https://m.youtube.com/live/${id} `]) assert.equal(parseTube(l)?.id, id, l);
  assert.deepEqual(parseTube('https://www.youtube.com/playlist?list=PLorwxKPZJphyI8AH5Cm6dS'), { list: 'PLorwxKPZJphyI8AH5Cm6dS' });
  for (const l of ['', 'hello', 'https://example.com/watch?v=' + id, 'https://youtube.com.evil.test/watch?v=' + id, 'https://youtube.com/watch?v="><script>', 'javascript:alert(1)']) assert.equal(parseTube(l), null, l);
});
const tag = (frames, v = 3) => { const body = Buffer.concat(frames.map(([id, data]) => { const h = Buffer.alloc(10); h.write(id); h.writeUInt32BE(data.length, 4); return Buffer.concat([h, data]); })), h = Buffer.from([73, 68, 51, v, 0, 0, 0, 0, body.length >> 7, body.length & 127]); return new Uint8Array(Buffer.concat([h, body, Buffer.alloc(40)])).buffer; };
test('song names come from the tag, or the file name without one', () => {
  const t = readTags(tag([['TIT2', Buffer.from('\0Plain')], ['TPE1', Buffer.concat([Buffer.from([1, 255, 254]), Buffer.from('夜のドライブ', 'utf16le')])], ['APIC', Buffer.concat([Buffer.from('\0image/png\0\x03\0', 'latin1'), Buffer.from([1, 2, 3])])]]), 'x.mp3');
  assert.equal(t.title, 'Plain'); assert.equal(t.artist, '夜のドライブ'); assert.equal(t.cover.size, 3); assert.deepEqual(readTags(new ArrayBuffer(4), 'Some_Band - My Song.flac'), { title: 'My Song', artist: 'Some Band' }); assert.equal(readTags(tag([['TIT2', Buffer.from('\0Cut')]]).slice(0, 22), 'a.mp3').title, 'a');
});
test('next and previous wrap round, and shuffle plays everything once', () => { assert.equal(step(11, 1, 12), 0); assert.equal(step(0, -1, 12), 11); assert.equal(step(0, 1, 0), -1); const o = [2, 0, 3, 1], seen = []; let i = 2; for (let k = 0; k < 4; k++) { seen.push(i); i = step(i, 1, 4, o); } assert.deepEqual(seen, o); });
test('every song that comes with the car is there', () => { assert.equal(RADIO.length, 12); for (const s of RADIO) assert.ok(existsSync(new URL(`../public/music/${s.file}.mp3`, import.meta.url)), s.file); });

// A stand-in for YouTube's player that remembers what it was asked to play.
const { Music } = await import('../src/music.js'), { answer } = await import('../worker/index.js');
globalThis.Audio ??= class { pause() {} play() { return Promise.resolve(); } };
const A = 'aaaaaaaaaaa', B = 'bbbbbbbbbbb', C = 'ccccccccccc', LIST = 'PLorwxKPZJphyI8AH5Cm6dS';
const set = () => { const played = [], tube = { item: null, time: 0, length: 0, play(i) { this.item = i; played.push(i); return true; }, stop() { this.item = null; }, pause() {}, resume() {}, seek() {}, volume() {}, send(f) { played.push(f); } }, names = { of: () => null, learn() {}, art: () => null }; return { m: new Music(tube, names), tube, played }; };
test('a playlist becomes a list of songs that can be picked, skipped and shuffled', () => {
  const { m, tube, played } = set(); assert.ok(m.addLink('https://www.youtube.com/playlist?list=' + LIST)); m.addLink(A); m.play('youtube', 0); assert.equal(played[0].list, LIST); m.go(1); assert.equal(played[1], 'nextVideo');
  tube.onInfo({ songs: [A, B, C], at: 0 }); assert.deepEqual(played.at(-1), { id: A }); assert.equal(m.now.id, A); assert.equal(m.label(m.links[0]).artist, 'Playlist, 3 songs');
  m.go(1); assert.equal(m.now.id, B); m.play('youtube', 0, 2); assert.equal(played.at(-1).id, C); tube.onInfo({ ended: true }); assert.equal(m.now.id, A, 'starts again after the last'); m.go(-1); assert.equal(m.now.id, C);
  m.setShuffle(true); const heard = new Set(); for (let i = 0; i < 3; i++) { heard.add(m.now.id); m.go(1); } assert.equal(heard.size, 3); assert.equal(m.index, 0, 'stays in the playlist');
  m.setShuffle(false); m.play('youtube', 0, 1); m.playing = true; m.toggle(); tube.item = null; m.toggle(); assert.equal(m.now.id, B, 'goes on with the same song'); m.refresh(0); assert.equal(played.at(-1).list, LIST); tube.onInfo({ songs: [C, A, B], at: 0 }); assert.equal(m.now.id, B, 'and after a refresh too'); m.play('youtube', 1); assert.equal(m.song, -1); assert.equal(played.at(-1).id, A);
});
test('songs YouTube will not play here are stepped over', () => {
  const { m, tube } = set(); m.addLink('https://www.youtube.com/playlist?list=' + LIST); m.play('youtube', 0); tube.onInfo({ songs: [A, B, C], at: 0 }); tube.onInfo({ error: 150 }); assert.equal(m.now.id, B); assert.match(m.note, /does not allow/); assert.ok(m.track(m.links[0], 0).bad);
  tube.onInfo({ error: 100 }); assert.equal(m.now.id, C); tube.onInfo({ error: 100 }); assert.equal(m.playing, false, 'nothing left: stops instead of going round');
});
test('the website looks up names and covers, and nothing else', async () => {
  const asked = [], get = async u => { asked.push(u); return u.includes('ytimg') ? new Response('jpg', { headers: { 'content-type': 'image/jpeg' } }) : u.includes(B) ? new Response('', { status: 401 }) : u.includes(C) ? new Response('', { status: 500 }) : Response.json({ title: 'Song', author_name: 'Band', html: '<iframe>' }); }, ask = p => answer(new Request('https://game.test' + p), get);
  assert.deepEqual(await (await ask(`/youtube/names?ids=${A},${B},${C},${LIST},no,https://evil.test`)).json(), { [A]: { title: 'Song', artist: 'Band' }, [B]: false, [C]: null, [LIST]: { title: 'Song', artist: 'Band' } }); assert.equal(asked.length, 4); assert.ok(asked.every(u => u.startsWith('https://www.youtube.com/oembed?')));
  assert.equal((await ask('/youtube/cover/' + A)).headers.get('content-type'), 'image/jpeg'); for (const p of ['/youtube/cover/../x', '/youtube/cover/short', '/other']) assert.equal((await ask(p)).status, 404, p); assert.equal((await ask('/youtube/names?ids=x')).status, 400); assert.equal(asked.length, 5);
});
