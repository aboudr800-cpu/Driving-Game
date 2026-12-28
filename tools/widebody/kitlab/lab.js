// The lab: any of the game's cars as the game draws it (src/realCar.js, its own paint, finishes and shading), with any kit on, in a studio.
// shoot.mjs drives it; opened by hand it shows the car from one side, and window.lab holds the rest.
import * as T from 'three';
import { loadModel, RealCar } from '/src/realCar.js';
import { CARS, fit, STOCK, LOOK, FINISHES } from '/src/cars.js';
import { read, wear } from './kit.js';
import { plate, quiet, wheels } from './dress.js';
import { G } from '/src/lights.js';

const q = new URLSearchParams(location.search);
G.gAir.value.set(0, 0, 0, 0); for (const l of [...G.gLamp.value, ...G.gGlint.value]) l.set(0, 1e4, 0, 0);
const r = new T.WebGLRenderer({ antialias: true, preserveDrawingBuffer: true }), pm = new T.PMREMGenerator(r); document.body.append(r.domElement); r.setSize(1280, 720); r.shadowMap.enabled = true; r.shadowMap.type = T.PCFShadowMap; r.toneMapping = T.ACESFilmicToneMapping;

const SKY = `varying vec3 d; float bx(vec3 n, vec3 c, vec3 u, vec2 s, vec2 soft) { c = normalize(c); float f = dot(n, c); if (f <= 0.) return 0.; vec3 a = normalize(cross(u, c)), b = cross(c, a); vec2 p = vec2(dot(n, a), dot(n, b)) / f; vec2 e = smoothstep(s, s * (1. - soft), abs(p)); return e.x * e.y; }`;
const VERT = 'varying vec3 d; void main() { d = normalize(position); gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.); }';
const room = body => { const s = new T.Scene(); s.add(new T.Mesh(new T.SphereGeometry(10, 64, 48), new T.ShaderMaterial({ side: T.BackSide, vertexShader: VERT, fragmentShader: `${SKY} void main() { vec3 n = normalize(d); ${body} }` }))); return pm.fromScene(s, .004, .1, 100, { size: 512 }).texture; };
// Soft boxes as in a car studio: a long silk overhead that fades out towards its sides, a strip along each flank at shoulder height, and a soft one at each corner. Silk has no hard edge,
// so what one sees in the paint is the shape of the panels and not the outline of a lamp.
const studio = room(`vec3 c = mix(vec3(.045, .047, .052), vec3(.12, .125, .135), smoothstep(-.1, .8, n.y)); c = mix(c, vec3(.085), smoothstep(.0, -.12, n.y)); c += vec3(4.4) * bx(n, vec3(-.42, 1., 0.), vec3(0., 0., 1.), vec2(.62, 1.7), vec2(.8, .55)); c += vec3(3.0, 3.1, 3.3) * bx(n, vec3(-1., .40, .0), vec3(0., 1., 0.), vec2(1.5, .15), vec2(.5, .75)); c += vec3(2.4) * bx(n, vec3(-.5, .3, -1.), vec3(0., 1., 0.), vec2(.55, .2), vec2(.6, .7)); c += vec3(2.4) * bx(n, vec3(-.5, .3, 1.), vec3(0., 1., 0.), vec2(.55, .2), vec2(.6, .7)); c += vec3(1.9) * bx(n, vec3(.35, .46, 1.), vec3(0., 1., 0.), vec2(.8, .16), vec2(.6, .7)); c += vec3(2.0, 2.1, 2.3) * bx(n, vec3(1., .5, 0.), vec3(0., 1., 0.), vec2(1.2, .22), vec2(.5, .7)); gl_FragColor = vec4(c, 1.);`);
const day = room(`vec3 c = mix(vec3(.9, .95, 1.), vec3(.22, .42, .85), smoothstep(0., .7, n.y)); c = mix(c, vec3(.2, .19, .18), smoothstep(.02, -.03, n.y)); c += vec3(9., 8.4, 7.4) * smoothstep(.985, .995, dot(n, normalize(vec3(-.55, .75, -.42)))); gl_FragColor = vec4(c, 1.);`);

const spec = o => ({ ...fit(CARS.find(c => c.id === o.car), { ...STOCK, ...o.mods }), paint: o.paint ?? 0x1746a2, look: { ...LOOK, paint: o.paint ?? null, paintFin: o.fin ?? 1 } });
export async function make(o = {}) {
  await loadModel(o.car); const s = spec(o), car = new RealCar(s); car.spec = s; car.group.traverse(x => { if (x.isMesh) for (const k in car.mats) if (x.material === car.mats[k]) x.userData.mat = k; });
  car.wheels.forEach((g, i) => { const f = i < 2; g.position.set((i % 2 ? 1 : -1) * g.userData.x, g.userData.radius - s.cgHeight, f ? -s.wheelbase * (1 - s.frontWeight) : s.wheelbase * s.frontWeight); }); car.group.updateMatrixWorld(true); return car;
}

// The whole thing: the car on its springs (lowered unless mods say otherwise), the kit and its wheels on. aero: 'wing' or 'tail'.
export async function kitted(o = {}) { const kit = await read('/@fs' + o.file), car = quiet(await make({ ...o, car: kit.car, mods: { lowered: true, ...o.mods } })); wear(car, kit, { aero: o.aero ?? kit.choices?.[0], plain: o.plain ?? true }); if (o.plain ?? true) plate(car, kit); await wheels(car, kit, o.wheels); return car; }

// The floor, and the shade under the car: the light of the soft boxes comes from everywhere, so what a car keeps from the floor is a soft pool that is darkest between its wheels.
const ground = (color, half) => { const m = new T.MeshStandardMaterial({ color, roughness: .62 }); m.onBeforeCompile = s => { s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec2 vOn;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvOn = position.xz;');
  s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec2 vOn;').replace('#include <opaque_fragment>', `vec2 q = abs(vOn) - vec2(.82, 2.05); float out_ = length(max(q, 0.)) + min(max(q.x, q.y), 0.), w = length(vec2(max(abs(abs(vOn.x) - .92) - .12, 0.), max(abs(abs(vOn.y) - ${half.toFixed(4)}) - .03, 0.)) / vec2(1., 1.6)); outgoingLight *= mix(.13, 1., smoothstep(-.35, .62, out_)) * mix(.35, 1., smoothstep(0., .16, w));\n#include <opaque_fragment>`); }; return m; };

const scene = (car, o) => { const s = new T.Scene(), back = o.back ?? 0x2b2e32; s.background = new T.Color(back); s.fog = new T.Fog(back, 7, 18); s.environment = o.day ? day : studio; s.environmentIntensity = o.env ?? 1; r.toneMappingExposure = o.exposure ?? 1; s.add(car.group); const fl = new T.Mesh(new T.CircleGeometry(30, 64).rotateX(-Math.PI / 2), ground(o.floor ?? 0x4a4c50, car.spec.wheelbase / 2)); fl.position.y = -car.spec.cgHeight; fl.receiveShadow = true; s.add(fl);
  const l = new T.DirectionalLight(0xffffff, o.sun ?? 2.2); l.position.set(...(o.from ?? [-3.2, 5, -2.2])); l.castShadow = true; l.shadow.mapSize.set(4096, 4096); Object.assign(l.shadow.camera, { left: -3.4, right: 3.4, top: 3.4, bottom: -3.4, near: .1, far: 14 }); l.shadow.bias = -.0003; l.shadow.normalBias = .004; l.shadow.radius = 5; s.add(l); return s; };
// Reflection lines: what car makers look at to see lumps. Black and white bands around the car's length, in a mirror surface.
const zebra = new T.ShaderMaterial({ side: T.DoubleSide, vertexShader: 'varying vec3 n, v; void main() { vec4 w = modelMatrix * vec4(position, 1.); n = mat3(modelMatrix) * normal; v = w.xyz - cameraPosition; gl_Position = projectionMatrix * viewMatrix * w; }',
  fragmentShader: 'varying vec3 n, v; void main() { vec3 m = normalize(n), e = normalize(v); if (dot(m, e) > 0.) m = -m; vec3 k = reflect(e, m); float a = atan(k.y, length(k.xz) * 1.) * 9. / 1.5708; float f = fract(a), w = fwidth(a); float s = smoothstep(.5 - w, .5 + w, f) - smoothstep(1. - w, 1., f); gl_FragColor = vec4(vec3(mix(.04, .95, s)) * (.75 + .25 * abs(dot(m, e))), 1.); }' });
const clay = new T.MeshStandardMaterial({ color: 0x9a9a98, roughness: .55, side: T.DoubleSide });
export function shots(car, views, o = {}) { const s = scene(car, o), w = o.w ?? 1920, h = o.h ?? 1080, was = []; r.setSize(w, h); const swap = o.zebra ? zebra : o.clay ? clay : null; if (swap) car.group.traverse(x => { if (x.isMesh && !x.material.transparent) { was.push([x, x.material, x.visible]); x.material = swap; } });
  if (o.hide) car.group.traverse(x => { if (x.isMesh && x.visible && o.hide(x)) { was.push([x, x.material, true]); x.visible = false; } });
  const out = views.map(([at, to, fov]) => { const c = new T.PerspectiveCamera(fov ?? 30, w / h, .05, 60); c.position.set(at[0], at[1] - car.spec.cgHeight, at[2]); c.lookAt(to[0], to[1] - car.spec.cgHeight, to[2]); r.render(s, c); return r.domElement.toDataURL(o.png ? 'image/png' : 'image/jpeg', .94); }); for (const [x, m, on] of was.reverse()) { x.material = m; x.visible = on; } return out; }
Object.assign(window, { T, r, lab: { make, wheels, wear, shots, kitted, read, quiet, G }, ready: true });
if (!navigator.webdriver && q.get('kit')) { const c = await kitted({ file: q.get('kit') }); shots(c, [[[-4.3, .9, -3.6], [0, .55, 0], 30]]); }
