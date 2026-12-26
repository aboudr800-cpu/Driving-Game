// Sky, sun, tunnel light and everything that is drawn around the car.
import * as T from 'three';
import { Sky } from 'three/addons/objects/Sky.js';
import { buildCity } from './city.js';
import { BORE, Highway, LAMP_GAP } from './highway.js';
import { STEP_M } from './world.js';

const ZERO = new T.Vector3();

export function buildScene(renderer, world, kit) {
  const scene = new T.Scene(), sunDir = new T.Vector3().setFromSphericalCoords(1, T.MathUtils.degToRad(52), T.MathUtils.degToRad(-128));
  const sky = new Sky(); sky.scale.setScalar(36000); sky.frustumCulled = false;
  Object.entries({ rayleigh: 1.15, mieCoefficient: .0045, mieDirectionalG: .8 }).forEach(([k, v]) => { if (sky.material.uniforms[k]) sky.material.uniforms[k].value = v; }); sky.material.uniforms.sunPosition.value.copy(sunDir);
  const pm = new T.PMREMGenerator(renderer), out = new T.Scene(); out.add(sky);
  const ground = new T.Mesh(new T.CircleGeometry(4000, 32), new T.MeshBasicMaterial({ color: 0x3d4433 })); ground.rotation.x = -Math.PI / 2; ground.position.y = -30; out.add(ground);
  const day = pm.fromScene(out, 0, 1, 60000).texture;

  // What shiny paint reflects inside a tunnel: dark walls with two broken rows of lamps.
  const tube = lamp => { const s = new T.Scene(), dark = (c, w, h, d, x, y, z) => { const m = new T.Mesh(new T.BoxGeometry(w, h, d), new T.MeshBasicMaterial({ color: c, side: T.DoubleSide })); m.position.set(x, y, z); s.add(m); }; const L = new T.Color(lamp), k = v => L.clone().multiplyScalar(v); dark(k(.1), 15.5, 8, 200, 0, 2.5, 0); dark(k(.05), 15.4, .1, 199, 0, -1, 0); dark(k(.3), .1, 3, 199, -7.6, .6, 0); dark(k(.3), .1, 3, 199, 7.6, .6, 0); for (let z = -96; z < 100; z += LAMP_GAP) for (const x of [-6.2, 6.2]) dark(k(26), .5, .12, 1.6, x, 4.4, z); return pm.fromScene(s, .01, .1, 300).texture; };
  const tubes = [tube(0xeef6ff), tube(0xffa24a)];

  scene.environment = day; scene.environmentIntensity = .55; scene.add(sky); scene.fog = new T.FogExp2(0xb3c8dc, .000115);
  const sun = new T.DirectionalLight(0xfff0dc, 3.6); sun.castShadow = true;
  Object.assign(sun.shadow.camera, { left: -75, right: 75, top: 75, bottom: -75, near: 1, far: 900 }); sun.shadow.bias = -.0005; sun.shadow.normalBias = .06; scene.add(sun, sun.target);
  const lamps = Array.from({ length: 4 }, () => { const l = new T.PointLight(0xffffff, 0, 24, 1.7); scene.add(l); return l; });

  const highway = new Highway(scene, world, kit, day), city = buildCity(scene, world, highway, kit, day), q = {};
  let covered = 0;
  return { scene, sun, highway, city, get covered() { return covered; }, follow(pos, budget) { // keep shadows centred on the car, snapped to avoid shimmer
    const s = 3; sun.target.position.set(Math.round(pos.x / s) * s, Math.round(pos.y / s) * s, Math.round(pos.z / s) * s);
    sun.position.copy(sun.target.position).addScaledVector(sunDir, 600); sky.position.set(pos.x, 0, pos.z);
    // Inside a tunnel the sky's glow fades out and the passing lamps take over.
    covered = world.covered(pos.x, pos.z); const t = covered > 0 ? highway.tunnelAt(world.road(pos.x, pos.z, q).i) : null, deep = covered > .5;
    scene.environment = deep ? tubes[t.color - 1] : day; scene.environmentIntensity = deep ? (covered - .5) * 2 * 1.5 : .55 * (1 - covered * 2); if (deep) scene.environmentRotation.set(0, Math.atan2(-q.dx, -q.dz), 0); else scene.environmentRotation.set(0, 0, 0);
    lamps.forEach((l, k) => {
      l.intensity = t ? covered * 26 : 0; if (!t) return; l.color.setHex(t.color === 2 ? 0xffa24a : 0xeef6ff);
      const m = (q.i + q.t) * STEP_M, base = Math.round((m - 6) / LAMP_GAP) + (k >> 1) - ((m - 6) / LAMP_GAP > Math.round((m - 6) / LAMP_GAP) ? 0 : 1); highway.spot((base * LAMP_GAP + 6) / STEP_M, (q.lat < 0 ? -1 : 1) * BORE + (k & 1 ? 6.2 : -6.2), 5.3, ZERO, l.position);
    });
    return highway.update(pos, budget);
  } };
}
