import test from 'node:test'; import assert from 'node:assert/strict'; import * as T from 'three'; import { clump, depthFor, patches, repeatedDepth, SHADE, shadeOnly } from '../src/thrift.js';

test('a stand-in keeps the shape and loses the fine detail', () => {
  const ball = new T.SphereGeometry(1, 256, 128), box = new T.BoxGeometry(1, 1, 1).translate(3, 0, 0), s = clump([ball, box], .05), p = s.attributes.position;
  assert.ok(s.index.count < ball.index.count * .5 && s.index.count > 3000); assert.ok(s.boundingSphere.radius > 2 && s.boundingSphere.radius < 2.6);
  for (let i = 0; i < p.count; i++) { const v = new T.Vector3().fromBufferAttribute(p, i), off = v.x > 1.5 ? Math.max(Math.abs(v.x - 3), Math.abs(v.y), Math.abs(v.z)) - .5 : v.length() - 1; assert.ok(Math.abs(off) < .03, 'a corner moved by ' + off); }
  for (const i of s.index.array) assert.ok(i < p.count);
});
test('two sheets on top of each other become one', () => { const a = new T.PlaneGeometry(1, 1), s = clump([a, a.clone()]); assert.equal(s.index.count, 6); });
test('a shadow piece is never seen itself', () => { const m = shadeOnly(new T.BoxGeometry()); assert.ok(m.castShadow && m.layers.mask === 1 << SHADE); assert.ok(!m.layers.test(new T.PerspectiveCamera().layers)); });
test('leaves with holes keep their own shadow material', () => { const g = new T.BoxGeometry(); assert.equal(depthFor(new T.InstancedMesh(g, new T.MeshBasicMaterial(), 1)).customDepthMaterial, repeatedDepth); assert.equal(depthFor(new T.InstancedMesh(g, new T.MeshBasicMaterial({ alphaTest: .5 }), 1)).customDepthMaterial, undefined); });
test('the far land in squares is the same land', () => {
  const n = 40, g = new T.PlaneGeometry(400, 400, n, n), { list, far } = patches(g, n, 10, 4); assert.equal(list.length, 100);
  assert.equal(list.reduce((a, x) => a + x.index.count, 0), g.index.count); assert.equal(far.index.count, g.index.count / 16); const all = x => { let a = 0; const [p, q, r] = [0, 1, 2].map(() => new T.Vector3()), P = x.attributes.position; for (let i = 0; i < x.index.count; i += 3) { [p, q, r].forEach((v, k) => v.fromBufferAttribute(P, x.index.getX(i + k))); a += q.sub(p).cross(r.sub(p)).length() / 2; } return a; };
  assert.ok(Math.abs(list.reduce((a, x) => a + all(x), 0) - 160000) < 1 && Math.abs(all(far) - 160000) < 1); for (const x of list) assert.ok(x.boundingSphere.radius < 40);
});
