import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import * as T from 'three';
import { swapMarks } from '../src/paddles.js';
import SETS from '../src/paddles.json' with { type: 'json' };

function load(id) {
  const b = gunzipSync(readFileSync(new URL(`../src/models/${id}.bin`, import.meta.url))), n = b.readUInt32LE(0), head = JSON.parse(b.subarray(4, 4 + n).toString()), buf = b.buffer.slice(b.byteOffset + 4 + n, b.byteOffset + b.length);
  const parts = head.parts.filter(p => p.group === 'steering' || p.mat === SETS[id].marks?.[0] || SETS[id].loose && p.mat === SETS[id].parts[0][0]).map(p => { const g = new T.BufferGeometry(), raw = new Uint16Array(buf, p.pos, p.verts * 4), pos = new Float32Array(p.verts * 3); for (let i = 0; i < p.verts; i++) for (let k = 0; k < 3; k++) pos[i * 3 + k] = p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k];
    g.setAttribute('position', new T.BufferAttribute(pos, 3)); g.setAttribute('normal', new T.InterleavedBufferAttribute(new T.InterleavedBuffer(new Int8Array(buf, p.nor, p.verts * 4), 4), 3, 0, true)); g.setIndex(new T.BufferAttribute(new (p.wide ? Uint32Array : Uint16Array)(buf, p.idx, p.tris * 3), 1)); return { group: p.group, mat: p.mat, geo: g }; });
  return { steering: head.steering, parts };
}
// Of each side's mark: how many triangles, how tall and wide, its middle, and how many triangles face against their own normals.
function look({ steering, parts }, [mat, box], group = 'steering') {
  const ax = new T.Vector3().fromArray(steering.axis).normalize(), up = new T.Vector3(0, 1, 0).addScaledVector(ax, -ax.y).normalize(), side = new T.Vector3().crossVectors(up, ax), from = group === 'steering' ? new T.Vector3() : new T.Vector3().fromArray(steering.at), out = [0, 1].map(() => ({ n: 0, ids: new Set(), wrong: 0, b: new T.Box3() }));
  for (const { mat: m, geo, group: g } of parts) { if (m !== mat || g !== group) continue; const p = geo.attributes.position, nor = geo.attributes.normal, ix = geo.index.array;
    const inside = i => { const v = new T.Vector3().fromBufferAttribute(p, i).sub(from); return !box || [Math.abs(v.dot(side)), v.dot(up), v.dot(ax)].every((k, j) => k > box[j * 2] && k < box[j * 2 + 1]); }, away = new Set();
    for (let more = true; more;) { more = false; for (let i = 0; i < ix.length; i += 3) { const t = [...ix.slice(i, i + 3)]; if (t.some(k => away.has(k) || !inside(k)) && !t.every(k => away.has(k))) { t.forEach(k => away.add(k)); more = true; } } } // pieces that reach out of the box are not the mark
    for (let i = 0; i < ix.length; i += 3) { if (away.has(ix[i])) continue; const P = [0, 1, 2].map(k => new T.Vector3().fromBufferAttribute(p, ix[i + k]).sub(from)), q = P.map(v => new T.Vector3(v.dot(side), v.dot(up), v.dot(ax)));
      const o = out[q[0].x > 0 ? 1 : 0], f = P[1].clone().sub(P[0]).cross(P[2].clone().sub(P[0])), s = [0, 1, 2].reduce((s, k) => s.add(new T.Vector3().fromBufferAttribute(nor, ix[i + k])), new T.Vector3()); o.n++; for (const k of [0, 1, 2]) o.ids.add(ix[i + k]); if (f.dot(s) < 0) o.wrong++; q.forEach(v => o.b.expandByPoint(v)); } }
  return out.map(o => ({ ids: [...o.ids].sort((a, b) => a - b).join(), n: o.n, wrong: o.wrong, mid: o.b.getCenter(new T.Vector3()), size: o.b.getSize(new T.Vector3()) }));
}

test('the + sits on the paddle that shifts up, the left one', () => {
  for (const id of ['m4', 'svj', 'trackhawk', 'gtd', 'huracan']) {
    const m = load(id), was = look(m, SETS[id].marks, SETS[id].marks[2]), now = look(swapMarks(m, id), SETS[id].marks);
    for (const s of [0, 1]) { const a = was[1 - s], b = now[s]; assert.ok(a.n > 0, `${id}: no mark found`); assert.equal(b.n, a.n, id); assert.equal(b.ids, a.ids, `${id}: the marks did not trade places`); assert.equal(b.wrong, a.wrong, `${id}: triangles turned inside out`); assert.ok(b.size.distanceTo(a.size) < 1e-5, `${id}: changed shape`); assert.ok(b.mid.distanceTo(was[s].mid) < 1e-4, `${id}: not where the other mark was`); }
    if (['m4', 'trackhawk', 'huracan'].includes(id)) assert.ok(now[0].size.y > now[1].size.y * 1.5, `${id}: the taller mark, +, is on the right`);
  }
});
test('the other cars keep their marks', () => { const m = load('mclaren'), p = m.parts.map(p => p.geo.attributes.position.array.slice()); swapMarks(m, 'mclaren'); m.parts.forEach((q, i) => assert.deepEqual(q.geo.attributes.position.array, p[i])); });
test('the Huracan’s paddles come off the steering column and turn with the wheel', () => {
  const m = load('huracan'), [[mat, box]] = SETS.huracan.parts, tris = g => m.parts.filter(p => p.group === g && p.mat === mat).reduce((n, p) => n + p.geo.index.count / 3, 0), was = [tris('body'), tris('steering')]; swapMarks(m, 'huracan'); const now = [tris('body'), tris('steering')], moved = was[0] - now[0];
  assert.ok(moved > 200, `${moved} triangles`); assert.equal(now[1] - was[1], moved, 'none is lost'); const both = look(m, [mat, box]); assert.ok(Math.abs(both[0].n - both[1].n) < 30 && both[0].n > 100, 'one on each side'); assert.ok(both[0].mid.x < -.1 && both[1].mid.x > .1);
});
