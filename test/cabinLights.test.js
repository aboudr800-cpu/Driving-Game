import test from 'node:test'; import assert from 'node:assert/strict'; import { readFileSync } from 'node:fs'; import { gunzipSync } from 'node:zlib';
import { FITTED, START } from '../src/cabinState.js';
const PLACES = JSON.parse(readFileSync(new URL('../src/cabinLights.json', import.meta.url)));

test("every car has its lights ", () => { for (const id in PLACES) assert.equal("doorL" in PLACES[id].strips, id !== "nascar"); assert.deepEqual(Object.keys(FITTED).sort(), Object.keys(PLACES).sort()); assert.deepEqual(Object.keys(START).sort(), Object.keys(PLACES).sort()); assert.deepEqual(Object.keys(PLACES).sort(), ["gt2rs", "gtd", "huracan", "m4", "mclaren", "nascar", "nismo", "rx7", "svj", "trackhawk"]); });
test('every strip is one smooth line without jumps', () => {
  for (const [id, { strips }] of Object.entries(PLACES)) for (const [k, line] of Object.entries(strips)) { assert.ok(line.length > 12); for (let i = 1; i < line.length; i++) { const d = Math.hypot(...line[i].map((v, j) => v - line[i - 1][j])); assert.ok(d < .02, `${id} ${k} jumps ${d} at ${i}`);
    if (i > 2 && i < line.length - 2) { const to = (a, b) => line[b].map((v, j) => v - line[a][j]), p = to(i - 3 < 0 ? 0 : i - 3, i), q = to(i, i + 2), c = p.reduce((s, v, j) => s + v * q[j], 0) / Math.hypot(...p) / Math.hypot(...q); assert.ok(c > .8, `${id} ${k} bends sharply at ${i}: ${line[i]}`); } } }
});
test('no star reaches into the roof', () => {
  for (const [id, { stars }] of Object.entries(PLACES)) { assert.equal(stars.length > 0, !!FITTED[id].stars, id); if (!stars.length) continue;
    const b = gunzipSync(readFileSync(new URL(`../src/models/${id}.bin`, import.meta.url))), n = b.readUInt32LE(0), head = JSON.parse(b.subarray(4, 4 + n).toString()), buf = b.buffer.slice(b.byteOffset + 4 + n, b.byteOffset + b.length), tris = [];
    for (const p of head.parts) { if (p.group !== 'body' || head.mats[p.mat].role === 'glass') continue; const raw = new Uint16Array(buf, p.pos, p.verts * 4), at = new (p.wide ? Uint32Array : Uint16Array)(buf, p.idx, p.tris * 3), v = i => [0, 1, 2].map(k => p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k]); for (let i = 0; i < at.length; i += 3) { const t = [v(at[i]), v(at[i + 1]), v(at[i + 2])]; if (Math.max(t[0][1], t[1][1], t[2][1]) > .9) tris.push(t); } }
    assert.ok(stars.length / 4 >= (id === 'mclaren' ? 60 : 300));
    for (let i = 0; i < stars.length; i += 4) { const [x, y, z] = stars.slice(i, i + 3); let above = 9;
      for (const [a, c, d] of tris) { const D = (c[0] - a[0]) * (d[2] - a[2]) - (d[0] - a[0]) * (c[2] - a[2]); if (Math.abs(D) < 1e-10) continue; const u = ((x - a[0]) * (d[2] - a[2]) - (d[0] - a[0]) * (z - a[2])) / D, w = ((c[0] - a[0]) * (z - a[2]) - (x - a[0]) * (c[2] - a[2])) / D; if (u < 0 || w < 0 || u + w > 1) continue; const h = a[1] + u * (c[1] - a[1]) + w * (d[1] - a[1]) - y; if (h > -.05) above = Math.min(above, h); }
      assert.ok(above > .002 && above < .005, `${id} star ${i / 4}: ${above}`); }
  }
});

test('the strips for the feet cannot be seen from the driver\'s seat, only their light', async () => {
  const { CARS } = await import('../src/cars.js'), sub = (a, b) => a.map((v, i) => v - b[i]), cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]], dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  for (const [id, { strips, unseen = [] }] of Object.entries(PLACES)) {
    const s = CARS.find(c => c.id === id), b = gunzipSync(readFileSync(new URL(`../src/models/${id}.bin`, import.meta.url))), n = b.readUInt32LE(0), head = JSON.parse(b.subarray(4, 4 + n).toString()), buf = b.buffer.slice(b.byteOffset + 4 + n, b.byteOffset + b.length), tris = [];
    for (const p of head.parts) { if (p.group !== 'body' || ['glass', 'lens'].includes(head.mats[p.mat].role)) continue; const raw = new Uint16Array(buf, p.pos, p.verts * 4), at = new (p.wide ? Uint32Array : Uint16Array)(buf, p.idx, p.tris * 3), v = i => [0, 1, 2].map(k => p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k]); for (let i = 0; i < at.length; i += 3) { const t = [v(at[i]), v(at[i + 1]), v(at[i + 2])]; if (Math.max(t[0][2], t[1][2], t[2][2]) > -.9 && Math.min(t[0][2], t[1][2], t[2][2]) < .4) tris.push([t[0], sub(t[1], t[0]), sub(t[2], t[0])]); } }
    for (const [dy, dz] of [[0, 0], [-.1, .1], [.1, -.1]]) { const eye = [s.eye[0], s.eye[1] + dy, s.eye[2] - s.wheelbase * (s.frontWeight - .5) + dz];
      for (const p of ['feetL', 'feetR'].filter(k => !unseen.includes(k)).flatMap(k => strips[k]).filter((_, i) => i % 5 === 0)) { const d = sub(p, eye); assert.ok(tris.some(([a, e, f]) => { const q = cross(d, f), k = dot(e, q); if (Math.abs(k) < 1e-12) return false; const o = sub(eye, a), u = dot(o, q) / k; if (u < 0 || u > 1) return false; const r = cross(o, e), w = dot(d, r) / k, t = dot(f, r) / k; return w >= 0 && u + w <= 1 && t > .001 && t < .995; }), `${id}: seen at ${p}`); } }
  }
});
