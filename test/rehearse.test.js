// Making ready what is only seen later must leave the scene exactly as it was, whatever happens.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as T from 'three';
import { rehearse } from '../src/rehearse.js';

const M = () => new T.MeshStandardMaterial(), box = new T.BoxGeometry(), solid = () => new T.Mesh(box, M());
function stage(fail) {
  const scene = new T.Scene(), car = new T.Group(), lamp = new T.PointLight(), rain = solid(), hill = solid(), fine = new T.InstancedMesh(box, M(), 5), picture = new T.DataTexture(new Uint8Array(4), 1, 1); picture.needsUpdate = true; rain.visible = false; car.add(solid(), lamp); fine.count = 0; scene.add(car, rain, hill, fine, new T.DirectionalLight()); scene.background = new T.Color(1, 0, 0); hill.material.map = picture;
  const mats = { steel: M(), glow: M() }, highway = { lining: M(), concrete: M(), dry: M(), steel: mats.steel, panel: M(), trees: [{ near: box, matNear: M(), far: box, matFar: M() }], fine: [fine], kitMats: mats, tunnelMats: { steel: M(), glow: M() }, kitParts: { portal: [[box, 'steel']], lamp: [[box, 'steel'], [box, 'glow']], light: [[box, 'glow']] } };
  const log = { drawn: [], compiled: new Set(), sent: [] }, held = new Map(); let into = null;
  const renderer = { info: { programs: [{ isReady: () => true, usedTimes: 1 }] }, shadowMap: { autoUpdate: true }, properties: { get: o => held.get(o) ?? held.set(o, {}).get(o) }, getRenderTarget: () => into, setRenderTarget: t => { into = t; },
    compile(o) { log.compiled.add(o.material); }, initTexture: t => log.sent.push(t), render(o) { if (fail) throw new Error('lost'); const lights = [], seen = new Set(); o.traverseVisible(c => { if (c.isPointLight) lights.push(c); else if (c.material) seen.add(c.material); }); log.drawn.push({ lights: lights.length, seen, cube: !!into.isWebGLCubeRenderTarget }); } };
  return { scene, car, rain, hill, fine, highway, renderer, log, args: { renderer, scene, camera: new T.PerspectiveCamera(), target: () => ({ samples: 4 }), highway, model: { group: car }, more: [[box, highway.mask = M()]], alone: [highway.smear = M()] } };
}
const shape = s => [s.scene.children.map(o => [o.uuid, o.visible]), s.scene.background.getHex(), s.renderer.shadowMap.autoUpdate, s.renderer.getRenderTarget(), s.fine.count];

test('everything seen later is compiled, sent and drawn once, and the scene is left as it was', async () => {
  const s = stage(), was = shape(s); await rehearse(s.args); assert.deepEqual(shape(s), was); const { log, highway: h } = s;
  for (const m of [h.lining, h.panel, h.tunnelMats.glow, h.kitMats.glow, h.mask, h.trees[0].matFar, s.rain.material, s.fine.material]) { assert.ok(log.compiled.has(m)); assert.ok(log.drawn[0].seen.has(m)); }
  assert.deepEqual(log.sent, [s.hill.material.map]); assert.ok(log.drawn.some(d => d.seen.has(h.smear)));
  const cube = log.drawn.find(d => d.cube); assert.equal(log.drawn[0].lights, 1); assert.equal(cube.lights, 0, 'the car is not in its own reflection'); assert.ok(!cube.seen.has(h.mask) && !cube.seen.has(s.fine.material) && cube.seen.has(h.lining));
});

test('a graphics card that gives up leaves the scene as it was too', async () => {
  const s = stage(true), was = shape(s), say = console.error; console.error = () => {}; try { await rehearse(s.args); } finally { console.error = say; } assert.deepEqual(shape(s), was);
});
