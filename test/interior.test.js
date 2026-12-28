// Interior colours: what may be saved, the ready-made sets, and the zone files that go with the cars' models.
import test from 'node:test';
import assert from 'node:assert/strict';
import { existsSync, readFileSync, statSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { CARS } from '../src/cars.js';
import { cleanInterior, MATERIALS, materialsOf, setFor, SETS, wornSet, ZONES, zonesOf } from '../src/interiors/sets.js';

const at = f => new URL(`../src/${f}`, import.meta.url), open = f => { const b = gunzipSync(readFileSync(at(f))), n = b.readUInt32LE(0); return [JSON.parse(b.subarray(4, 4 + n)), b.subarray(4 + n)]; };

test('nothing chosen stays nothing', () => {
  for (const v of [null, undefined, {}, [], 'red', 5, { main: null }, { main: 'red' }, { hood: { color: 1, material: 'leather' } }]) assert.equal(cleanInterior('m4', v), null);
});
test('only real colours, materials and parts get through', () => {
  assert.deepEqual(cleanInterior('m4', { main: { color: 0x112233, material: 'wood', evil: 1 }, trim: { color: -4, material: 'piano' }, dash: { color: 1e9, material: 'leather' }, junk: 1 }), { main: { color: 0x112233, material: 'leather' }, trim: { color: MATERIALS.find(m => m.id === 'piano').color, material: 'piano' } });
  assert.equal(cleanInterior('svj', { belts: { color: 1, material: 'webbing' } }), null); // that model has no belts
  const v = cleanInterior('rx7', SETS[3].zones); assert.deepEqual(cleanInterior('rx7', JSON.parse(JSON.stringify(v))), v);
});
test('sets: enough of them, all different, all valid, and known again when worn', () => {
  assert.ok(SETS.length >= 14); assert.equal(new Set(SETS.map(s => s.id)).size, SETS.length); assert.equal(new Set(SETS.map(s => s.name)).size, SETS.length);
  for (const { id } of CARS) for (const s of SETS) { const v = setFor(id, s.id); assert.deepEqual(Object.keys(v), zonesOf(id).map(z => z.id)); for (const [zone, w] of Object.entries(v)) { assert.ok(materialsOf(zone).some(m => m.id === w.material)); assert.deepEqual(w, s.zones[zone]); } }
  for (const s of SETS) assert.equal(wornSet('m4', setFor('m4', s.id)), s.id); assert.equal(wornSet('m4', null), null); assert.equal(wornSet('m4', { main: { color: 5, material: 'leather' } }), null);
});
test('every car has a small zone file that fits its model and holds every part it offers', () => {
  for (const { id } of CARS) {
    const f = `interiors/${id}.bin`; assert.ok(existsSync(at(f)), f); assert.ok(statSync(at(f)).size < 20000); const [head, data] = open(f), [model] = open(`models/${id}.bin`), used = new Set(); assert.deepEqual(head.zones, ['keep', ...ZONES.map(z => z.id)]);
    for (const p of head.parts) { const m = model.parts[p.part]; assert.equal(p.tris, m.tris, `${id} part ${p.part}: run tools/interiors/zones.py again`); assert.ok(!['screen', 'cluster', 'mirror', 'glass', 'paint'].includes(model.mats[m.mat].role) || data.subarray(p.at, p.at + p.tris).every(b => !(b & 15)), 'screens, dials and mirrors keep their own look'); for (const b of data.subarray(p.at, p.at + p.tris)) { used.add(b & 15); if (b & 16) used.add(9); } }
    assert.equal(data.length, head.parts.reduce((a, p) => a + p.tris * 3, 0)); for (const z of zonesOf(id)) assert.ok(used.has(ZONES.findIndex(q => q.id === z.id) + 1), `${id} has no ${z.id}`);
  }
});
test('no panel of a seat is left out on one side: twins are the same in every car', () => {
  for (const { id } of CARS) {
    const [head, data] = open(`interiors/${id}.bin`); for (const l of head.lift) { assert.equal(l.length, 5); assert.ok(l.every(Number.isFinite) && l[3] > 0 && l[3] < .2 && l[4] > 0 && l[4] <= 127, `${id}: ${l}`); }
    const off = head.parts.reduce((n, p) => { for (let t = 0; t < p.tris; t++) if (data[p.at + p.tris * 2 + t] & 8) { assert.equal(data[p.at + t] & 15, 1, 'lettering goes with the seat it lies on'); n++; } return n; }, 0); assert.equal(off > 0, head.lift.length > 0, id);
    // left and right have as much of each colour; the race car has but one seat, and the driver's door handle of the GT2 RS is there twice
    if (id === 'nascar') continue; const { sides } = areas(id, head, data); for (const z of [1, 2]) { const [a, b] = sides[z]; assert.ok(Math.abs(a - b) < (id === 'gt2rs' ? .04 : .015) * (a + b), `${id} ${ZONES[z - 1].id}: ${a.toFixed(2)} m2 on the left, ${b.toFixed(2)} on the right`); }
  }
});
// How much of each zone lies on either side of the middle of the car.
function areas(id, head, data) {
  const [model, d] = open(`models/${id}.bin`), sides = ZONES.map(() => [0, 0]); sides.unshift([0, 0]);
  for (const p of head.parts) {
    const m = model.parts[p.part], I = m.wide ? new Uint32Array(d.buffer.slice(d.byteOffset + m.idx, d.byteOffset + m.idx + m.tris * 12)) : new Uint16Array(d.buffer.slice(d.byteOffset + m.idx, d.byteOffset + m.idx + m.tris * 6)), P = new Uint16Array(d.buffer.slice(d.byteOffset + m.pos, d.byteOffset + m.pos + m.verts * 8)), at = (v, c) => P[v * 4 + c] / 65535 * m.size[c] + m.lo[c];
    if (m.group !== 'body') continue; for (let t = 0; t < m.tris; t++) { const z = data[p.at + t] & 15; if (!z || data[p.at + p.tris * 2 + t] & 8) continue; const [a, b, c] = [0, 1, 2].map(k => [0, 1, 2].map(j => at(I[t * 3 + k], j))), u = b.map((x, i) => x - a[i]), w = c.map((x, i) => x - a[i]), n = Math.hypot(u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]) / 2, x = (a[0] + b[0] + c[0]) / 3; if (Math.abs(x) > .05) sides[z][x < 0 ? 0 : 1] += n; }
  }
  return { sides };
}
