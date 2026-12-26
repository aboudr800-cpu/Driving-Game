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
