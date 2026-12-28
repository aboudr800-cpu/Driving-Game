// The shadow maps: how often each is drawn, and whether their grid stays where it is while the camera widens with speed.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as T from 'three';
import { SunLight } from 'three/addons/lights/SunLight.js';
import { SHADE, STAND } from '../src/thrift.js';
import { roomy, thrifty } from '../src/thrifty.js';

// The part of three.js that draws the maps, without a graphics card: it asks how many there are, and has their places worked out.
function rig(hz) {
  const sun = new SunLight(0xffffff, 1), shadow = sun.shadow, size = 4096, camera = new T.PerspectiveCamera(58, 16 / 9, .3, 40000), drawn = [], layers = []; sun.position.set(.4, .7, .5); sun.updateMatrixWorld(true); shadow.mapSize.set(size, size); shadow.camera.far = 700;
  Object.defineProperty(shadow._cascadeSplits, 1, { get: () => 45, set() {} }); shadow.map = { width: size * 2, height: size, scissor: new T.Vector4() };
  const maps = { autoUpdate: true, needsUpdate: false, render(lights, scene, camera) { const n = shadow.getViewportCount(); shadow.updateMatrices(sun, camera); drawn.push(n); layers.push(camera.layers.mask); } }; thrifty({ shadowMap: maps }, shadow);
  let now = 1000; const real = performance.now; const frame = move => { now += 1000 / hz; move(camera, 1 / hz); camera.updateProjectionMatrix(); camera.updateMatrixWorld(true); performance.now = () => now; try { maps.render([sun], null, camera); } finally { performance.now = real; } };
  return { sun, shadow, camera, drawn, layers, frame, size };
}
const chase = v => 58 + Math.min(1, v / 80) ** 1.3 * 14; // as src/camera.js does it

test('the wide shadow map is drawn every second frame while the car speeds up', () => {
  for (const [hz, share] of [[30, .5], [60, .5], [144, .5], [240, 1 / 3]]) {
    const { frame, drawn } = rig(hz); let v = 10; for (let i = 0; i < hz * 8; i++) frame((c, dt) => { v += 5 * dt; c.fov = chase(v); c.position.z -= v * dt; });
    const full = drawn.filter(n => n === 2).length / drawn.length; assert.ok(Math.abs(full - share) < .06, `${hz} Hz: ${full}`);
  }
});

test('while the car speeds up, the shadow grid stays where it is in the world', () => {
  const { frame, shadow, size } = rig(60), spot = new T.Vector3(), at = i => { const p = spot.set(3, .2, -20).applyMatrix4(shadow._matrices[i]); return [p.x * size * 2, p.y * size]; }; let was = [0, 1].map(at), jumps = 0, most = 0, v = 0, frames = 0;
  // A spot that stands still must keep its place between two points of the grid, however the map around it moves.
  for (let i = 0; i < 60 * 16; i++) { frame((c, dt) => { v += 5 * dt; c.fov = chase(v); c.position.z -= v * dt; }); for (const k of [0, 1]) { const q = at(k), d = Math.max(...q.map((x, j) => { const e = Math.abs(x - was[k][j]); return Math.abs(e - Math.round(e)); })); if (d > .02) jumps++; else most = Math.max(most, d); was[k] = q; } frames++; }
  assert.ok(jumps <= 2 * 8, `the grid moved in ${jumps} of ${frames} frames`); assert.ok(most < .02);
});

test('the maps always hold at least what the camera sees, and little more', () => {
  let wide = 0; for (let f = 40; f < 101; f += .01) { wide = roomy(f, wide); assert.ok(wide >= f - 1e-5 && wide - f <= 2.5 + 1e-6, `${f} -> ${wide}`); } for (let f = 101; f > 40; f -= .01) { wide = roomy(f, wide); assert.ok(wide >= f - 1e-5 && wide - f <= 2.5 + 1e-6, `${f} -> ${wide}`); }
  wide = roomy(60.0001); const first = wide; for (const f of [59.9, 60.1, 59.7, 60.05, 59.6]) { wide = roomy(f, wide); assert.equal(wide, first); } // a speed at the edge between two does not flick from one to the other
  const { frame, shadow, camera } = rig(60), p = new T.Vector3(); for (const fov of [58, 61.3, 66, 71.9]) { for (let i = 0; i < 3; i++) frame(c => { c.fov = fov; c.position.z -= 9; });
    for (const x of [-1, 1]) for (const y of [-1, 1]) for (const [far, k] of [[1, 0], [44, 0], [46, 1], [699, 1]]) { p.set(x, y, .5).unproject(camera).sub(camera.position); p.multiplyScalar(far / -p.clone().transformDirection(camera.matrixWorldInverse).z / p.length()).add(camera.position); const q = p.clone().project(shadow._cameras[k]); assert.ok(Math.abs(q.x) <= 1 && Math.abs(q.y) <= 1 && Math.abs(q.z) <= 1, `${fov} at ${far} m: ${q.toArray()}`); } }
});

test('the simple stand-ins throw their shadows, and the camera itself never sees them', () => {
  const { frame, layers, camera } = rig(60), was = camera.layers.mask; frame(() => {}); frame(() => {}); assert.equal(layers.length, 2); for (const m of layers) assert.ok(m & 1 << SHADE && m & 1 << STAND && m & was); assert.equal(camera.layers.mask, was);
});
