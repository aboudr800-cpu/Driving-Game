import assert from 'node:assert/strict';
import test from 'node:test';
import * as T from 'three';
import { many, send, upright } from '../src/many.js';

test('a plant that only turns stands exactly where Matrix4.compose would put it', () => {
  const list = new T.InstancedBufferAttribute(new Float32Array(16 * 400).fill(7), 16), M = new T.Matrix4(), q = new T.Quaternion(), e = new T.Euler(), was = new Float32Array(16);
  for (let i = 0; i < 400; i++) { const a = i * .137 - 20, x = Math.sin(i) * 90, y = i * .71, z = Math.cos(i * 3) * 400, s = .2 + i % 9 * .31, tall = i % 2 ? s : s * .8; upright(list.array, i, x, y, z, a, s, tall);
    M.compose(new T.Vector3(x, y, z), q.setFromEuler(e.set(0, a, 0)), new T.Vector3(s, tall, s)).toArray(was); for (let k = 0; k < 16; k++) assert.ok(list.array[i * 16 + k] === was[k], `${i}: number ${k}`); }
});
test('only the used part of a list is sent, and none at all when nothing is used', () => {
  const list = new T.InstancedBufferAttribute(new Float32Array(1600), 16), was = list.version; send(list, 3); send(list, 5); assert.deepEqual(list.updateRanges, [{ start: 0, count: 80 }]); assert.equal(list.version, was + 2);
  send(list, 0); assert.deepEqual(list.updateRanges, []); assert.equal(list.version, was + 2);
});
test('solid things drawn in numbers share one shadow material; anything with holes keeps its own', () => {
  const g = new T.BufferGeometry(), a = many(g, new T.MeshStandardMaterial(), 2), b = many(g, new T.MeshPhysicalMaterial(), 9); assert.ok(a.customDepthMaterial?.isMeshDepthMaterial); assert.equal(a.customDepthMaterial, b.customDepthMaterial); assert.equal(b.instanceMatrix.count, 9);
  for (const o of [{ alphaTest: .4 }, { alphaToCoverage: true }, { alphaMap: new T.Texture() }, { displacementMap: new T.Texture() }]) assert.equal(many(g, new T.MeshStandardMaterial(o), 2).customDepthMaterial, undefined);
});
