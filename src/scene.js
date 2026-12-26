// Sky, sun, tunnel light and everything that is drawn around the car.
import * as T from 'three';
import { Sky } from 'three/addons/objects/Sky.js';
import { SunLight } from 'three/addons/lights/SunLight.js';
import { buildCity } from './city.js';
import { BORE, Highway, LAMP_GAP } from './highway.js';
import { STEP_M } from './world.js';

const ZERO = new T.Vector3();
// Distant shadows are drawn on a much coarser grid than near ones, so they need more slack to avoid striping.
T.ShaderChunk.shadowmap_pars_fragment = T.ShaderChunk.shadowmap_pars_fragment.replace('sunLightShadow.shadowBias,', 'sunLightShadow.shadowBias * ( i == 0 ? 1.0 : 16.0 ),');

export function buildScene(renderer, world, kit) {
  const scene = new T.Scene(), sunDir = new T.Vector3().setFromSphericalCoords(1, T.MathUtils.degToRad(58), T.MathUtils.degToRad(-128));
  const sky = new Sky(); sky.scale.setScalar(36000); sky.frustumCulled = false;
  Object.entries({ rayleigh: 1.3, mieCoefficient: .0028, mieDirectionalG: .8, cloudCoverage: .34, showSunDisc: 0 }).forEach(([k, v]) => { if (sky.material.uniforms[k]) sky.material.uniforms[k].value = v; }); sky.material.uniforms.sunPosition.value.copy(sunDir);
  // Real skies are several times darker than sunlit ground; this keeps that ratio.
  sky.material.fragmentShader = sky.material.fragmentShader.replace('#include <tonemapping_fragment>', 'gl_FragColor.rgb = min(gl_FragColor.rgb * .42, vec3(9.));\n#include <tonemapping_fragment>');
  const pm = new T.PMREMGenerator(renderer), out = new T.Scene(); out.add(sky);
  const ground = new T.Mesh(new T.CircleGeometry(4000, 32), new T.MeshBasicMaterial({ color: 0x1c2017 })); ground.rotation.x = -Math.PI / 2; ground.position.y = -30; out.add(ground);
  const day = pm.fromScene(out, 0, 1, 60000).texture; sky.material.uniforms.showSunDisc.value = 1; // the sun itself is a separate light, so it must not count twice

  // What the car reflects: a small all-round picture of the real surroundings, retaken from the car as it moves.
  const cube = new T.WebGLCubeRenderTarget(256, { type: T.HalfFloatType }), eye = new T.CubeCamera(.4, 6000, cube), live = [null, null]; let side = 0, ready = false;
  const reflect = (pos, car, faces) => {
    if (!faces) { scene.environment = day; return; }
    const auto = renderer.shadowMap.autoUpdate, disc = sky.material.uniforms.showSunDisc; renderer.shadowMap.autoUpdate = false; disc.value = 0; car.visible = false;
    if (eye.position.distanceToSquared(pos) > 2500) ready = false; // the car was moved
    if (!ready) { eye.position.copy(pos); eye.position.y += .5; eye.update(renderer, scene); side = 6; ready = true; }
    else for (let k = 0; k < faces && side < 6; k++, side++) { if (!side) { eye.position.copy(pos); eye.position.y += .5; eye.updateMatrixWorld(); } renderer.setRenderTarget(cube, side); renderer.render(scene, eye.children[side]); }
    if (side === 6) { live.reverse(); live[0] = pm.fromCubemap(cube.texture, live[0]); scene.environment = live[0].texture; side = 0; }
    renderer.setRenderTarget(null); renderer.shadowMap.autoUpdate = auto; disc.value = 1; car.visible = true;
  };

  scene.environment = day; scene.environmentIntensity = 1; scene.add(sky); scene.fog = new T.FogExp2(0x8fa6bd, .000105);
  // Sharp shadows for the first 45 m, softer ones out to 700 m, so streets between towers are properly in shade.
  const sun = new SunLight(0xffead0, 3.7); sun.position.copy(sunDir); sun.castShadow = true; sun.shadow.camera.far = 700; sun.shadow.bias = -.00006; sun.shadow.normalBias = .05;
  Object.defineProperty(sun.shadow._cascadeSplits, 1, { get: () => 45, set() {} }); scene.add(sun);
  const lamps = Array.from({ length: 4 }, () => { const l = new T.PointLight(0xffffff, 0, 24, 1.7); scene.add(l); return l; });

  const highway = new Highway(scene, world, kit, day), city = buildCity(scene, world, highway, kit, day), q = {};
  let covered = 0;
  return { scene, sun, highway, city, reflect, get covered() { return covered; }, follow(pos, budget) {
    sky.position.set(pos.x, 0, pos.z);
    // Inside a tunnel the sky's glow is gone and the passing lamps take over.
    covered = world.covered(pos.x, pos.z); const t = covered > 0 ? highway.tunnelAt(world.road(pos.x, pos.z, q).i) : null;
    scene.environmentIntensity = scene.environment === day ? 1 - .85 * covered : 1;
    lamps.forEach((l, k) => {
      l.intensity = t ? covered * 14 : 0; if (!t) return; l.color.setHex(t.color === 2 ? 0xffa24a : 0xeef6ff);
      const m = (q.i + q.t) * STEP_M, base = Math.round((m - 6) / LAMP_GAP) + (k >> 1) - ((m - 6) / LAMP_GAP > Math.round((m - 6) / LAMP_GAP) ? 0 : 1); highway.spot((base * LAMP_GAP + 6) / STEP_M, (q.lat < 0 ? -1 : 1) * BORE + (k & 1 ? 6.2 : -6.2), 5.3, ZERO, l.position);
    });
    return highway.update(pos, budget);
  } };
}
