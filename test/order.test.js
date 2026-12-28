// The order things are drawn in: what stands in front first, and otherwise exactly as three.js would do it.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as T from 'three';
import { CAR, FAR, GROUND, order, PLANT, rank, rankAll, ROAD, SEA, SKY } from '../src/order.js';

const thing = (material, more = {}) => ({ groupOrder: 0, renderOrder: 0, materialVariant: 0, z: 1, id: 1, material, ...more }), made = r => { const m = new T.MeshBasicMaterial(); return r === undefined ? m : rank(m, r); };

test('the car comes first and the sky last, whenever they were made', () => {
  const list = [[SKY, 'sky'], [SEA, 'sea'], [FAR, 'far'], [GROUND, 'ground'], [PLANT, 'tree'], [undefined, 'wall'], [ROAD, 'road'], [CAR, 'car']].map(([r, name]) => thing(made(r), { name }));
  assert.deepEqual([...list].sort(order).map(o => o.name), ['car', 'road', 'wall', 'tree', 'ground', 'far', 'sea', 'sky']);
  const mask = thing(made(), { renderOrder: -10, name: 'mask' }); assert.equal([...list, mask].sort(order)[0].name, 'mask'); // the cabin's black mask still goes before everything
});

test('within a rank it is the order of three.js, to the last tie', () => {
  const by = (a, b) => a.groupOrder - b.groupOrder || a.renderOrder - b.renderOrder || a.material.id - b.material.id || a.materialVariant - b.materialVariant || a.z - b.z || a.id - b.id, mats = Array.from({ length: 5 }, () => made()); let seed = 7; const dice = n => (seed = seed * 16807 % 2147483647) % n;
  const list = Array.from({ length: 400 }, (_, id) => thing(mats[dice(5)], { id, groupOrder: dice(2), renderOrder: dice(3), materialVariant: dice(4), z: dice(9) })); assert.deepEqual([...list].sort(order).map(o => o.id), [...list].sort(by).map(o => o.id));
});

test('copies of a material keep its rank, and a whole car gets one at once', () => {
  assert.equal(rank(new T.MeshStandardMaterial(), GROUND).clone().userData.rank, GROUND); const car = new T.Group(), own = made(PLANT); car.add(new T.Mesh(new T.BufferGeometry(), made()), new T.Mesh(new T.BufferGeometry(), [made(), own])); rankAll(car, CAR);
  assert.deepEqual(car.children.flatMap(o => [o.material].flat()).map(m => m.userData.rank), [CAR, CAR, PLANT]);
});
