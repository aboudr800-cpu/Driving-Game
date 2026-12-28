// Parts of a car that are cut in pieces: every triangle ends up in one of them, and each piece knows which it has of the whole.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as T from 'three';
import { piece } from '../src/pieces.js';

test('pieces hold the triangles they say, also after a second cut', () => {
  const geo = new T.PlaneGeometry(1, 1, 5, 4), all = geo.index.count / 3, odd = [], even = []; for (let t = 0; t < all; t++) (t % 2 ? odd : even).push(t);
  const a = piece(geo, odd), b = piece(geo, even), c = piece(a, [3, 0]); assert.equal(a.index.count + b.index.count, geo.index.count); assert.equal(a.attributes.position, geo.attributes.position);
  const at = (g, t) => [0, 1, 2].map(k => g.index.getX(t * 3 + k)); for (const g of [a, b, c]) { assert.equal(g.userData.cut.of, geo); g.userData.cut.tris.forEach((t, i) => assert.deepEqual(at(g, i), at(geo, t))); } assert.deepEqual([...c.userData.cut.tris], [7, 1]);
});
