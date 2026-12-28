// Sky, sun, moon, tunnel light and everything that is drawn around the car.
import * as T from 'three';
import { Sky } from 'three/addons/objects/Sky.js';
import { SunLight } from 'three/addons/lights/SunLight.js';
import { buildCity } from './city.js';
import { Clouds, READ, slots } from './clouds.js';
import { Highway } from './highway.js';
import { Gorge } from './gorge.js';
import { Falling, G, Glows } from './lights.js';
import { onCar, SPOTS } from './shapes.js';
import { SHADE, STAND } from './thrift.js';

// Air scatters light: far things grow pale and bluish even on a clear day, more so towards the sun.
T.ShaderChunk.fog_fragment = T.ShaderChunk.fog_fragment.replace('float fogFactor = 1.0 - exp( - fogDensity * fogDensity * vFogDepth * vFogDepth );', 'float fogFactor = 1.0 - exp( - fogDensity * fogDensity * vFogDepth * vFogDepth - min( fogDensity, .00012 ) * .85 * vFogDepth );');
const SUNNY = 2.5; // in clear weather the ground gets several times more light from the sun than from the whole sky: that is what makes shadows deep
const MOON = new T.Vector3(-.42, .56, -.71).normalize();
// Distant shadows are drawn on a much coarser grid than near ones, so they need more slack to avoid striping.
T.ShaderChunk.shadowmap_pars_fragment = T.ShaderChunk.shadowmap_pars_fragment.replace('sunLightShadow.shadowBias,', 'sunLightShadow.shadowBias * ( i == 0 ? 1.0 : 16.0 ),');

// Added to the sky: solid grey cloud, stars, a moon, the glow of the city and lightning.
const HEAVENS = `
{ vec3 D = normalize(vWorldPosition - cameraPosition); float up = max(D.y, 0.); vec2 q = D.xz / (up + .22);
  vec3 c = min(gl_FragColor.rgb * .46, vec3(9.)); // real skies are several times darker than sunlit ground; this keeps that ratio
  if (gloom < .97) { vec4 k = heap(D) * (1. - gloom); c = c * (1. - k.a) + k.rgb; }
  float lump = noise(q * 2.3 + time * .004, 0.) * .6 + noise(q * 5.1 - time * .003, 0.) * .4;
  vec3 dull = horizon * mix(1., .78, smoothstep(0., .45, up)) * (1. + .2 * lump * smoothstep(.0, .12, up)); c = mix(c, dull, gloom);
  c = mix(c, horizon, mist * exp(-up * 2.5));
  float open = night * (1. - gloom); c += open * vec3(.0045, .007, .014) * (1. - .4 * up) + night * vec3(.02, .0125, .0075) * exp(-up * 5.) * (.35 + .65 * max(D.z, 0.)) * (1. + gloom);
  if (open > .01 && D.y > 0.) {
    vec3 s = D * 210., id = floor(s); float h = hash(id.xy + id.z * 37.); vec3 at = fract(s) - .5; float veil = smoothstep(.0, .25, up);
    c += open * veil * step(.986, h) * smoothstep(.34, .0, length(at)) * (.05 + .5 * pow(fract(h * 571.), 6.)) * mix(vec3(1., .85, .7), vec3(.75, .87, 1.), fract(h * 91.));
    float m = dot(D, moonAt), disc = smoothstep(.999955, .999975, m) ; vec3 px = D - moonAt; c += open * showSunDisc * (disc * vec3(1., .97, .88) * (.75 + .5 * noise(px.xy * 260., 0.)) + vec3(.5, .6, .8) * (.012 * exp((m - 1.) * 900.) + .05 * exp((m - 1.) * 16000.)));
  }
  c += flash * vec3(.55, .6, .78) * (.35 + .65 * gloom) * (.5 + .7 * max(0., 1. + lump)); gl_FragColor.rgb = c; }
#include <tonemapping_fragment>`;

// The sky makes its own cloud noise just before it is first drawn; the clouds need it sooner.
const shootNoise = (renderer, sky) => { const s = new T.Scene(), t = new T.WebGLRenderTarget(4, 4), into = sky.parent; s.add(sky); renderer.setRenderTarget(t); renderer.render(s, new T.PerspectiveCamera()); renderer.setRenderTarget(null); s.remove(sky); into?.add(sky); t.dispose(); };

export function buildScene(renderer, world, kit, canyon) {
  const scene = new T.Scene(), sky = new Sky(), air = sky.material.uniforms, u = v => ({ value: v }); sky.scale.setScalar(36000); sky.frustumCulled = false;
  Object.entries({ rayleigh: 1.3, mieCoefficient: .0028, mieDirectionalG: .8 }).forEach(([k, v]) => { air[k].value = v; });
  Object.assign(air, { horizon: u(new T.Color()), gloom: u(0), mist: u(0), night: u(0), flash: u(0), moonAt: u(MOON), cover: u(0), sunlight: u(new T.Color()), ...slots() }); air.cloudCoverage.value = 0;
  sky.material.fragmentShader = sky.material.fragmentShader.replace('void main() {', 'uniform vec3 horizon, moonAt; uniform float gloom, mist, night, flash;\n' + READ + 'void main() {').replace('#include <tonemapping_fragment>', HEAVENS);
  // The sky as seen by everything that reflects it. Retaken into the same picture as the light changes, without the sun, which is a separate light.
  const pm = new T.PMREMGenerator(renderer), out = new T.Scene(), dome = new T.Mesh(sky.geometry, sky.material); dome.scale.setScalar(36000); dome.frustumCulled = false; out.add(dome);
  const ground = new T.Mesh(new T.CircleGeometry(4000, 32), new T.MeshBasicMaterial({ color: 0x1c2017 })), earth = ground.material.color.clone(); ground.rotation.x = -Math.PI / 2; ground.position.y = -30; out.add(ground);
  const skyCube = new T.WebGLCubeRenderTarget(256, { type: T.HalfFloatType }), skyEye = new T.CubeCamera(.1, 60000, skyCube);
  const shoot = into => { const auto = renderer.shadowMap.autoUpdate, was = air.flash.value; renderer.shadowMap.autoUpdate = false; air.showSunDisc.value = 0; air.flash.value = 0; skyEye.update(renderer, out); const t = pm.fromCubemap(skyCube.texture, into); air.showSunDisc.value = 1; air.flash.value = was; renderer.shadowMap.autoUpdate = auto; return t; };
  shootNoise(renderer, sky); const clouds = new Clouds(renderer, air); clouds.sun = MOON; clouds.update(0, 0, 0, 0, MOON);
  air.sunPosition.value.set(0, 1, 0); const dayRT = shoot(null), day = dayRT.texture;

  // What the car reflects: a small all-round picture of the real surroundings, retaken from the car as it moves.
  const cube = new T.WebGLCubeRenderTarget(256, { type: T.HalfFloatType }), eye = new T.CubeCamera(.4, 6000, cube), spare = new T.PointLight(0xffffff, 0, 1), live = [null, null]; let side = 0, ready = false; eye.layers.enable(STAND); spare.visible = false; scene.add(spare); // stands in for the lamp of the car, which is left out: another number of lamps would have every shader looked up again
  // Broken pixels stop here, whatever drew them. One that is not a number would spread through the blurring and turn every car black.
  const whole = new T.WebGLCubeRenderTarget(256, { type: T.HalfFloatType, depthBuffer: false }), flat = new T.OrthographicCamera(), wash = new T.Mesh(new T.PlaneGeometry(2, 2), new T.ShaderMaterial({ depthTest: false, depthWrite: false, toneMapped: false, uniforms: { from: u(cube.texture), face: u(0) },
    vertexShader: 'varying vec2 p; void main() { p = position.xy; gl_Position = vec4(position.xy, 0., 1.); }',
    fragmentShader: `varying vec2 p; uniform samplerCube from; uniform int face; void main() { vec3 d = face == 0 ? vec3(1., -p.y, -p.x) : face == 1 ? vec3(-1., -p.y, p.x) : face == 2 ? vec3(p.x, 1., p.y) : face == 3 ? vec3(p.x, -1., -p.y) : face == 4 ? vec3(p.x, -p.y, 1.) : vec3(-p.x, -p.y, -1.);
      vec3 c = textureLod(from, d, 0.).rgb; uvec3 b = floatBitsToUint(c) & uvec3(0x7f800000u); if (b.x == 0x7f800000u || b.y == 0x7f800000u || b.z == 0x7f800000u) c = vec3(0.); gl_FragColor = vec4(clamp(c, 0., 900.), 1.); }` })), basin = new T.Scene(); wash.frustumCulled = false; basin.add(wash); cube.texture.minFilter = cube.texture.magFilter = T.NearestFilter;
  // So many sides a second and no more, however fast the screen is: a quick one would retake the whole picture over a hundred times a second, which nobody can see.
  let owed = 0; const share = (faces, dt) => { owed = Math.min(faces, owed + dt * 75 * faces); const n = Math.floor(owed); owed -= n; return n; };
  const reflect = (pos, car, faces, dt = .02) => {
    if (!faces) { scene.environment = day; return; }
    const auto = renderer.shadowMap.autoUpdate, hide = [car, rain.mesh, ...(highway.fine ?? []), ...(highway.beyond ?? []), ...stage.coarse], seen = hide.map(o => o.visible); renderer.shadowMap.autoUpdate = false; air.showSunDisc.value = 0; hide.forEach(o => { o.visible = false; }); spare.visible = seen[0] && !!car.userData.lamp; const closeTo = highway.closeTo?.value; if (closeTo) highway.closeTo.value = 0;
    if (eye.position.distanceToSquared(pos) > 2500) ready = false; // the car was moved
    if (!ready) { eye.position.copy(pos); eye.position.y += .5; eye.update(renderer, scene); side = 6; ready = true; }
    else for (let k = 0, now = share(faces, dt); k < now && side < 6; k++, side++) { if (!side) { eye.position.copy(pos); eye.position.y += .5; eye.updateMatrixWorld(); } renderer.setRenderTarget(cube, side); renderer.render(scene, eye.children[side]); }
    if (side === 6) { live.reverse(); for (let k = 0; k < 6; k++) { wash.material.uniforms.face.value = k; renderer.setRenderTarget(whole, k); renderer.render(basin, flat); } live[0] = pm.fromCubemap(whole.texture, live[0]); scene.environment = live[0].texture; side = 0; }
    renderer.setRenderTarget(null); renderer.shadowMap.autoUpdate = auto; air.showSunDisc.value = 1; hide.forEach((o, i) => { o.visible = seen[i]; }); spare.visible = false; if (closeTo) highway.closeTo.value = closeTo;
  };

  scene.environment = day; scene.environmentIntensity = 1; scene.add(sky); scene.fog = new T.FogExp2(0x8fa6bd, .000105);
  // Sharp shadows for the first 45 m, softer ones out to 700 m, so streets between towers are properly in shade.
  const sun = new SunLight(0xffffff, 1); sun.castShadow = true; sun.shadow.camera.far = 700; sun.shadow.bias = -.00006; sun.shadow.normalBias = .05;
  Object.defineProperty(sun.shadow._cascadeSplits, 1, { get: () => 45, set() {} }); scene.add(sun); thrifty(renderer, sun.shadow);
  const lamps = Array.from({ length: 4 }, () => { const l = new T.PointLight(0xffffff, 0, 24, 1.7); scene.add(l); return l; });

  const highway = canyon ? new Gorge(scene, world, kit, day, canyon) : new Highway(scene, world, kit, day), city = buildCity(scene, world, highway, kit, day), glows = new Glows(scene, city.beacons), rain = new Falling(scene), q = {};
  let covered = 0, mark = null, since = 0, on = 0, lampsOn = 0, dark = 0, haze = .75;
  const stage = { coarse: [], scene, sun, clouds, highway, city, reflect, glows, get covered() { return covered; }, get dark() { return dark; }, get haze() { return haze; }, get shafts() { return (1 - covered) * (1 - air.gloom.value) * (1 - dark); }, sunlight: air.sunlight.value,
    // Sets sun, moon, sky, fog and lamps for this moment. `mode` is the headlight switch: auto, on or off.
    light(w, dt, mode, group, car, eye) {
      const l = w.look(), s = w.sun, now = w.now; dark = w.dark; lampsOn = w.lampsOn; since += dt; G.gTime.value = w.time % 3600; air.time.value = w.time;
      if (l.up > 0) { sun.position.set(s.x, Math.max(s.y, .02), s.z); sun.color.setRGB(...l.sun); sun.intensity = 1 + (SUNNY - 1) * (1 - l.gloom) ** 2; } else { sun.position.copy(MOON); sun.color.setRGB(.55, .7, 1); sun.intensity = .17 * l.moon; }
      air.sunPosition.value.set(s.x, s.y, s.z); air.cover.value = now.cloud; air.sunlight.value.setRGB(...l.sun).add(_c.setRGB(.55, .7, 1).multiplyScalar(.024 * l.moon)); air.gloom.value = l.gloom; air.night.value = dark; air.mist.value = Math.min(1, now.fog * 170); air.flash.value = w.flash; air.horizon.value.setRGB(...l.horizon);
      scene.fog.color.copy(air.horizon.value).multiplyScalar(1 - .75 * covered); scene.fog.density = now.fog * (1 - .85 * covered); if (w.flash > .02) scene.fog.color.addScalar(w.flash * .3 * (1 - covered)); glows.fog.value = scene.fog.density;
      clouds.update(dt, w.time, group.position.x, group.position.z, _s.copy(sun.position).normalize(), covered > .99);
      const sign = [s.x * 40, s.y * 40, s.z * 40, l.gloom * 25, now.cloud * 12, dark * 25, now.rain * 10, now.fog * 1500], off = mark ? Math.max(...sign.map((v, i) => Math.abs(v - mark[i]))) : 9;
      if (off > .4 && since > (off > 6 ? .08 : .5)) { mark = sign; since = 0; ground.material.color.copy(earth).multiplyScalar(Math.max(.03, l.day * (1 - .4 * l.gloom))); shoot(dayRT); }
      G.gSun.value.copy(_f.copy(sun.position).normalize()).setW(l.up > 0 ? 1 - l.gloom : 0); G.gAir.value.set(w.flash * (1 - covered), w.wet, w.white, lampsOn); G.gDay.value.set(.7, .8, 1).multiplyScalar(Math.max(.02, l.day * (1 - .45 * l.gloom))); highway.fall.value = now.rain;
      haze = .03 + .72 * l.day ** 1.6 * (1 - .3 * l.gloom); stage.rainLight = l.horizon.map(v => v * 1.5 + .004 + w.flash);
      highway.kitMats.glow.emissiveIntensity = .12 + .75 * lampsOn; city.board.emissiveIntensity = .22 + .2 * lampsOn;
      // Headlights: ours, and everyone else's.
      on = Math.max(w.beamsOn, Math.min(1, covered * 2)); stage.beams = on; const mine = mode === 'on' ? 1 : mode === 'off' ? 0 : on, f = _f.set(0, 0, -1).applyQuaternion(group.quaternion), up = _u.set(0, 1, 0).applyQuaternion(group.quaternion), r = _r.crossVectors(f, up); stage.mine = mine;
      G.gSide.value = world.road(group.position.x, group.position.z, q).lat < 0 ? -1 : 1; G.gBeamF.value.copy(f); G.gBeamU.value.copy(up); G.gBeamR.value.copy(r); G.gBeam.value.set(group.position.x, group.position.y, group.position.z, mine * 3.4); const spots = SPOTS[car.spec.id].front; onCar(car.spec, group, [0, spots[0][1], spots[0][2]], 1, _p); G.gBeam.value.x = _p.x; G.gBeam.value.y = _p.y; G.gBeam.value.z = _p.z;
      // Street lamps close enough to light something, and the glow of those further off.
      glows.start(); const list = lampsOn > .01 ? highway.lampsNear(world.road(group.position.x, group.position.z, q).i ?? 0) : []; G.gLamp.value.forEach((v, i) => { const p = list[i]; if (p) v.set(p.mid.x, p.mid.y, p.mid.z, lampsOn * (p.power ?? 1)); else v.w = 0; });
      for (const p of list) for (const h of p.heads) glows.add(h.x, h.y, h.z, 1.5 * lampsOn, 1.2 * lampsOn, .82 * lampsOn, 1.5);
      if (mine > .05) for (const spot of spots) for (const e of [-1, 1]) { onCar(car.spec, group, spot, e, _p); const see = Math.max(0, Math.min(1, _r.copy(eye).sub(_p).normalize().dot(f) * 3 + .15)), a = mine * see * (1.1 + 1.6 * see * see); if (a > .01) glows.add(_p.x, _p.y, _p.z, a, .96 * a, .88 * a, .3); }
    },
    // Called once the camera is in place.
    finish(camera, height, dt, w, glints) {
      glows.scale.value = height / 2 / Math.tan(camera.fov * Math.PI / 360); glows.finish(camera.position, dark, w.time); rain.update(dt, w.now, covered, camera, stage.rainLight, height);
      if (w.wet > .02) { // The nearest lamps ahead are mirrored in the road. The last few fade, so that none ever pops in.
        const e = camera.matrixWorld.elements, p = camera.position, n = G.gGlint.value.length, seen = glints.filter(g => (g[0] - p.x) * -e[8] + (g[2] - p.z) * -e[10] > -6).sort((a, b) => a[4] - b[4]), end = seen.length > n ? seen[n][4] : 1e9;
        G.gGlint.value.forEach((v, i) => { const g = seen[i]; if (g) v.set(g[0], g[1], g[2], g[3] * Math.min(1, (end - g[4]) / (end * .3)) + 100 * g[5]); /* the hundreds say which side of the barrier it is on */ else v.w = 0; }); }
    },
    follow(pos, budget) { city.near(pos);
      sky.position.set(pos.x, 0, pos.z);
      // Inside a tunnel the sky's glow is gone and the passing lamps take over.
      covered = world.covered(pos.x, pos.z); const t = covered > 0 ? highway.tunnelAt(world.road(pos.x, pos.z, q).i) : null;
      scene.environmentIntensity = scene.environment === day ? 1 - .85 * covered : 1;
      lamps.forEach((l, k) => {
        l.intensity = t ? covered * 14 : 0; if (!t) return; l.color.setHex(t.color === 2 ? 0xffa24a : 0xeef6ff);
        highway.boreLamp(q, k, l.position);
      });
      return highway.update(pos, budget);
    } };
  return stage;
}
// The sharp shadows close by are drawn afresh every frame. The wide map for 45 to 700 m costs as much again and hardly changes, so it is redone every
// second frame, or as often as 80 times a second on a fast screen; at once when the view jumps. Between times it stays exactly as it was, together with
// the matrix it was drawn with, so its shadows do not move.
export function thrifty(renderer, shadow) {
  const maps = renderer.shadowMap, draw = maps.render, count = shadow.getViewportCount.bind(shadow), update = shadow.updateMatrices.bind(shadow), kept = new T.Matrix4(), at = new T.Vector3(1e9, 0, 0), way = new T.Vector3(), sun = new T.Vector3(), p = new T.Vector3(), d = new T.Vector3(), l = new T.Vector3(); let near = false, busy = false, frames = 0, last = 0, fov = 0;
  shadow.getViewportCount = () => busy && near ? 1 : count();
  shadow.updateMatrices = (light, camera) => { if (near) kept.copy(shadow._matrices[1]); update(light, camera); if (near) shadow._matrices[1].copy(kept); };
  maps.render = (lights, scene, camera) => {
    const light = lights.find(o => o.shadow === shadow); if (!light || !maps.autoUpdate && !maps.needsUpdate) return draw.call(maps, lights, scene, camera);
    const now = performance.now(), size = shadow.mapSize, map = shadow.map; p.setFromMatrixPosition(camera.matrixWorld); d.set(0, 0, -1).transformDirection(camera.matrixWorld); l.setFromMatrixPosition(light.matrixWorld).normalize();
    near = !!map && map.width === size.x * 2 && map.height === size.y && frames < 3 && (frames < 1 || now - last < 12) && camera.fov === fov && p.distanceToSquared(at) < 36 && d.dot(way) > .9986 && l.dot(sun) > .9999995;
    if (near) { frames++; map.scissorTest = true; map.scissor.set(0, 0, size.x, size.y); } else { frames = 0; last = now; fov = camera.fov; at.copy(p); way.copy(d); sun.copy(l); if (map) { map.scissorTest = false; map.scissor.set(0, 0, map.width, map.height); } }
    busy = true; const seen = camera.layers.mask; camera.layers.enable(SHADE); camera.layers.enable(STAND); try { draw.call(maps, lights, scene, camera); } finally { busy = false; camera.layers.mask = seen; }
  };
}

const _s = new T.Vector3(), _c = new T.Color(), _p = new T.Vector3(), _f = new T.Vector3(), _u = new T.Vector3(), _r = new T.Vector3();
