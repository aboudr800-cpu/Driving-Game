// Cars made from the detailed models in src/models (built by tools/build_cars.py, credited in CREDITS.md).
import { shiftLights } from './shift.js';
import * as T from 'three';
import { lit } from './lights.js';
import { STEP } from './vehicle.js';
import { lightThrough, LOOK } from './cars.js';
import { finished } from './finish.js';
import { bytes } from './bytes.js';
import { once } from './stock.js';
import { CAR, rankAll } from './order.js';
import { Driver, hasSeat } from './driver.js';
import { Paddles, swapMarks } from './paddles.js';
import { clump, shadeOnly } from './thrift.js';
import { CabinLights, LED_ADD, LED_CEILING, LED_HEAD, LED_VERTEX } from './cabinLights.js';
import { fittings, symbols } from './cabinFittings.js';
import { Doors, hasDoors } from './doors.js';

const FILES = import.meta.glob('./models/*.bin', { query: '?inline', import: 'default', eager: true }), models = {};
export const hasModel = id => id in models; // here and unpacked, so a RealCar can be made of it
export const modelFile = id => FILES[`./models/${id}.bin`];
const rest = () => new Promise(r => setTimeout(r)), SLICE = 4; // ms of work between two breaths, as a car can be unpacked while driving

export async function read(uri) {
  const packed = await bytes(uri);
  const buf = await new Response(new Blob([packed]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
  const size = new DataView(buf).getUint32(0, true), head = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 4, size))), base = 4 + size;
  const textures = await Promise.all(head.images.map(async ([at, n]) => {
    const t = new T.Texture(await createImageBitmap(new Blob([new Uint8Array(buf, base + at, n)], { type: 'image/webp' }), { premultiplyAlpha: 'none', colorSpaceConversion: 'none' }));
    t.flipY = false; t.wrapS = t.wrapT = T.RepeatWrapping; t.anisotropy = 8; return t;
  }));
  for (const [name, m] of Object.entries(head.mats)) m.name = name;
  const parts = []; let since = performance.now(); for (const p of head.parts) {
    if (performance.now() - since > SLICE) { await rest(); since = performance.now(); }
    const g = new T.BufferGeometry(), n = p.verts, I = p.wide ? Uint32Array : Uint16Array;
    const raw = new Uint16Array(buf, base + p.pos, n * 4), pos = new Float32Array(n * 3);
    for (let i = 0; i < n; i++) for (let k = 0; k < 3; k++) pos[i * 3 + k] = p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k];
    g.setAttribute('position', new T.BufferAttribute(pos, 3));
    g.setAttribute('normal', new T.InterleavedBufferAttribute(new T.InterleavedBuffer(new Int8Array(buf, base + p.nor, n * 4), 4), 3, 0, true));
    g.setAttribute('shade', new T.InterleavedBufferAttribute(g.attributes.normal.data, 1, 3, true)); // baked soft shadowing
    if (p.bone !== undefined) { g.setAttribute('skinIndex', new T.BufferAttribute(new Uint8Array(buf, base + p.bone, n * 4), 4)); g.setAttribute('skinWeight', new T.BufferAttribute(new Uint8Array(buf, base + p.weight, n * 4), 4, true)); }
    if (p.col !== undefined) g.setAttribute('color', new T.BufferAttribute(new Uint8Array(buf, base + p.col, n * 4), 4, true));
    g.computeBoundingBox();
    if (p.uv !== undefined) g.setAttribute('uv', new T.BufferAttribute(new Float32Array(buf, base + p.uv, n * 2), 2));
    g.setIndex(new T.BufferAttribute(new I(buf, base + p.idx, p.tris * 3), 1)); g.computeBoundingSphere();
    parts.push({ group: p.group, mat: p.mat, geo: g });
  }
  for (const m of Object.values(head.mats)) if (m.map !== undefined) textures[m.map].colorSpace = T.SRGBColorSpace;
  for (const t of textures) t.needsUpdate = true;
  return { ...head, textures, parts };
}

// Fine twill, far finer than the suit's own pictures: slope of the threads in red and green, how deep a spot lies in blue. 16 ribs, about 3.5 cm of cloth; it fades out where the ribs get smaller than the screen can show.
let threads;
function twill() {
  if (threads) return threads;
  const N = 256, h = (x, y) => { x = (x + N) % N; y = (y + N) % N; const rib = (x + y) / 16 % 1, over = Math.sin(rib * Math.PI) ** .7, strand = Math.sin((x - y + N) / 8 % 1 * Math.PI); return over * (.72 + .28 * strand); }, px = new Uint8Array(N * N * 4);
  for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) px.set([128 + 90 * (h(x - 1, y) - h(x + 1, y)), 128 + 90 * (h(x, y - 1) - h(x, y + 1)), 255 * h(x, y), 255], (y * N + x) * 4);
  threads = new T.DataTexture(px, N, N); threads.wrapS = threads.wrapT = T.RepeatWrapping; threads.minFilter = T.LinearMipmapLinearFilter; threads.magFilter = T.LinearFilter; threads.generateMipmaps = true; threads.anisotropy = 16; threads.needsUpdate = true; return threads;
}
// The suit's sheet holds 3 x 2 pictures of different sizes; the numbers are how often the weave fits across each.
// Puts colours in the place of light and dark on suit, gloves and helmet, and keeps folds, seams and shading. The gloves are the lower left of the suit's six pictures.
const toned = (s, tones, cloth) => {
  Object.assign(s.uniforms, Object.fromEntries((cloth ? ['suit', 'trim', 'gloves', 'mark'] : ['helmet', 'shell']).map(k => ['w_' + k, tones[k]]))); const pair = (dark, light, base, white) => `{ vec4 lo = ${dark}, hi = ${light}; vec3 a = lo.a > .5 ? lo.rgb * clamp(sqrt(l / ${base}), .55, 1.5) : diffuseColor.rgb, b = hi.a > .5 ? hi.rgb * min(l / ${white}, 1.2) : diffuseColor.rgb; diffuseColor.rgb = mix(a, b, smoothstep(.035, .15, l)); }`;
  s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>\nuniform vec4 ${cloth ? 'w_suit, w_trim, w_gloves, w_mark' : 'w_helmet, w_shell'};`).replace('#include <color_fragment>', cloth ? `{ float l = dot(diffuseColor.rgb, vec3(.2126, .7152, .0722)); if (vMapUv.x < .33333 && vMapUv.y > .5) ${pair('w_gloves', 'w_mark', '.0145', '.46')} else ${pair('w_suit', 'w_trim', '.0055', '.6')} }\n#include <color_fragment>` : `#include <color_fragment>\n{ float l = dot(diffuseColor.rgb, vec3(.2126, .7152, .0722)); ${pair('w_shell', 'w_helmet', '.004', '.62')} }`);
};
const weave = s => {
  s.uniforms.twill = { value: twill() };
  s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>
uniform sampler2D twill;
vec4 threads(vec2 uv) { vec2 c = floor(uv * vec2(3., 2.)), k = c.y < .5 ? (c.x < .5 ? vec2(46., 27.) : c.x < 1.5 ? vec2(46., 41.) : vec2(14., 30.)) : (c.x < .5 ? vec2(12., 13.) : c.x < 1.5 ? vec2(22., 15.) : vec2(16., 9.)); vec2 at = uv * vec2(3., 2.) * k * .68, one = fwidth(at) * 16.; vec4 t = texture2D(twill, at); return mix(t, vec4(.502, .502, .64, 1.), smoothstep(.2, .42, max(one.x, one.y))); }`)
    .replace('#include <map_fragment>', '#include <map_fragment>\nvec4 weave = threads(vMapUv); diffuseColor.rgb *= .84 + .24 * weave.b;')
    .replace('#include <normal_fragment_maps>', T.ShaderChunk.normal_fragment_maps.replace('mapN.xy *= normalScale;', 'mapN.xy = mapN.xy * normalScale + (weave.xy - .502) * .75;'));
};

// Fine leather grain, drawn as a bump picture.
let grain;
function leather() {
  if (grain) return grain;
  const N = 256, h = new Float32Array(N * N), cells = 26, pts = []; let seed = 5; const rnd = () => (seed = seed * 16807 % 2147483647) / 2147483647;
  for (let i = 0; i < cells * cells; i++) pts.push([(i % cells + rnd()) / cells * N, (Math.floor(i / cells) + rnd()) / cells * N]);
  for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) {
    let a = 1e9, b = 1e9; const cx = Math.floor(x / N * cells), cy = Math.floor(y / N * cells);
    for (let j = -2; j <= 2; j++) for (let i = -2; i <= 2; i++) {
      const p = pts[(cy + j + cells) % cells * cells + (cx + i + cells) % cells]; let dx = Math.abs(p[0] - x), dy = Math.abs(p[1] - y); dx = Math.min(dx, N - dx); dy = Math.min(dy, N - dy);
      const d = Math.hypot(dx, dy); if (d < a) { b = a; a = d; } else if (d < b) b = d;
    }
    h[y * N + x] = Math.min(1, (b - a) / 4.5) ** .6 * 1.6; // creases between the cells
  }
  const px = new Uint8Array(N * N * 4), at = (i, j) => h[(j + N) % N * N + (i + N) % N];
  for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) {
    const dx = at(x - 1, y) - at(x + 1, y), dy = at(x, y - 1) - at(x, y + 1), l = Math.hypot(dx, dy, 1);
    px.set([(dx / l * .5 + .5) * 255, (dy / l * .5 + .5) * 255, 255, 255], (y * N + x) * 4);
  }
  grain = new T.DataTexture(px, N, N); grain.wrapS = grain.wrapT = T.RepeatWrapping; grain.generateMipmaps = true; grain.minFilter = T.LinearMipmapLinearFilter; grain.magFilter = T.LinearFilter; grain.anisotropy = 8; grain.needsUpdate = true;
  return grain;
}

// The wheel openings: middle above the hub's height at rest, size, and how far out the tyre's side may sit; front then rear.
const ARCH = { m4: [[0, .338, 1.008, .88], [0, .34, 1.012, .88]], svj: [[-.02, .343, .982, 1], [-.02, .365, 1.002, 1]], huracan: [[-.007, .371, .95, 1], [-.016, .395, .957, 1]], trackhawk: [[0, .43, .965, 1], [0, .44, .965, 1]], mclaren: [[0, .35, .95, 1], [0, .361, .958, 1]], gt2rs: [[0, .362, .918, 1], [0, .384, .938, 1]], nismo: [[0, .345, .915, 1], [0, .345, .915, 1]], rx7: [[-.043, .324, .912, 1], [-.038, .335, .972, 1]], nascar: [[0, .45, .985, 1], [0, .46, .985, 1]], gtd: [[0, .357, 1.02, 1], [0, .36, 1.025, 1]], viper: [[0, .33, .95, 1], [0, .376, .953, 1]], charger: [[0, .41, 1.034, 1], [0, .41, 1.034, 1]], explorer: [[0, .45, 1.0, 1], [0, .45, 1.0, 1]] };
// A tyre is only drawn inside its opening: whatever the springs or the steering push past the edge is behind the bodywork.
function tucked(m, arch) {
  const own = m.onBeforeCompile; m.onBeforeCompile = s => { own(s); Object.assign(s.uniforms, arch); s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nuniform vec3 carAt, carUp, carBack, archF, archR; uniform vec2 lock;').replace('#include <project_vertex>', `#include <project_vertex>
      { vec3 q = (modelMatrix * vec4(transformed, 1.)).xyz - carAt, side = cross(carUp, carBack); float y = dot(q, carUp), z = dot(q, carBack), x = dot(q, side); bool f = z < 0.; vec3 a = f ? archF : archR; y -= a.x; z -= a.y; vec3 along = carBack;
        if (f) { x -= sign(x) * lock.y; along = side * -sin(lock.x) + carBack * cos(lock.x); z = z * cos(lock.x) - x * sin(lock.x); } // measured the way the wheel points
        float r = length(vec2(y, z)); if (y > -.12 && r > a.z) { vec2 d = vec2(y, z) * (a.z / r - 1.); mvPosition.xyz += mat3(viewMatrix) * (carUp * d.x + along * d.y); gl_Position = projectionMatrix * mvPosition; } }`); };
  const key = m.customProgramCacheKey(); m.customProgramCacheKey = () => key + 'tucked'; m.userData.moves = true;
}

// Badges, prints and screens lie on the panels they belong to, a hair's breadth above them. So that they never flicker, they are taken for a little nearer to the eye than they are: by LIFT, the
// same from everywhere. polygonOffsetFactor would do it by how steeply a surface is seen: next to nothing from the front, but centimetres where it is seen from its edge. Engine and cabin parts are
// cut out in the same way as badges, and came through the hood and the doors as dark specks. The units that are left are for far away, where the depth buffer can no longer tell a millimetre.
const LIFT = .001;
function proud(m) {
  const own = m.onBeforeCompile, key = m.customProgramCacheKey(); m.onBeforeCompile = s => { own(s); s.vertexShader = s.vertexShader.replace('#include <project_vertex>', `#include <project_vertex>
    { vec4 q = projectionMatrix * vec4(mvPosition.xyz * (1. - ${LIFT.toFixed(4)} / max(length(mvPosition.xyz), .01)), 1.); gl_Position.z = q.z / q.w * gl_Position.w; }`); };
  m.customProgramCacheKey = () => key + 'proud'; Object.assign(m, { polygonOffset: true, polygonOffsetFactor: 0, polygonOffsetUnits: -2 }); return m;
}

// Rain stands on the bodywork in drops and runs down its sides; snow settles on top. Only the outside gets it.
const SKIN = `
float gDrop(vec2 p, float cell, float salt, float wet, out vec2 s) {
  vec2 i = floor(p / cell), f = fract(p / cell) - .5; float a = gHash(i + salt), b = gHash(i * 1.7 + salt + 9.), r = .15 + .27 * b * b, life = fract(gTime * .05 * (.6 + a) + b * 7.); vec2 d = (f - (vec2(a, fract(b * 13.)) - .5) * (1. - 2. * r)) / r; float l = length(d);
  float on = step(fract(a * 31.), wet) * smoothstep(0., .04, life) * smoothstep(1., .9, life); s = d * smoothstep(1.2, .7, l) * on; return smoothstep(1., .75, l) * on;
}
// Runs down the side: a heavy drop with a thin trail above it.
float gRun(vec2 p, float wet, out vec2 s) {
  float col = floor(p.x / .032), h = gHash(vec2(col, 4.)); p.y += gTime * (.05 + .16 * h) + h * 9.; p.x += .004 * sin(p.y * 37. + h * 6.); vec2 c = vec2(.032, .22), i = vec2(col, floor(p.y / c.y)), f = (fract(p / c) - .5) * c; float k = gHash(i + 3.); f.x -= (k - .5) * .016;
  float on = step(gHash(i + 8.), wet * .8), l = length(f / vec2(.0042, .006)), tail = smoothstep(.0028, .001, abs(f.x)) * step(0., f.y) * smoothstep(.1, 0., f.y); s = (f / vec2(.0042, .006) * smoothstep(1.2, .6, l) + vec2(f.x / .003, 0.) * tail * .6) * on; return max(smoothstep(1., .7, l), tail * .6) * on;
}
// Turns the surface under the drops, in the car's own directions. w: how much of this spot is water.
vec4 gSkin(vec3 at, vec3 n, float wet) {
  vec3 a = abs(n); vec2 p = a.y > a.x && a.y > a.z ? at.xz : a.x > a.z ? at.zy : at.xy, s, t; float px = length(fwidth(p)), fine = smoothstep(.009, .0025, px), big = smoothstep(.024, .007, px);
  float c = gDrop(p, .0125, 1., wet * .8, s) * fine; vec2 o = s * fine; float d = gDrop(p + .37, .024, 5., wet * .55, t) * big; o = mix(o, t * big, d); c = max(c, d);
  if (a.y < .75) { float e = gRun(p, wet, t) * big; o = mix(o, t * big, min(1., e * 1.5)); c = max(c, e); }
  return vec4(a.y > a.x && a.y > a.z ? vec3(o.x, 0., o.y) : a.x > a.z ? vec3(0., o.y, o.x) : vec3(o, 0.), c);
}`;
function rained(s, glass) {
  if (glass) { s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vAt, vFace;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvAt = position; vFace = normal;'); }
  s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>${glass ? '\nvarying vec3 vAt, vFace; uniform vec3 roof;' : ''}\nuniform mat3 normalMatrix;${SKIN}`).replace('#include <clearcoat_normal_fragment_maps>', `#include <clearcoat_normal_fragment_maps>
    float settled = 0.; ${glass ? 'if (roof.x > .99)' : ''} { float up = (nonPerturbedNormal * mat3(viewMatrix)).y; vec4 w = gAir.y > .02 ? gSkin(vAt, vFace, gAir.y) : vec4(0.); vec3 turn = normalMatrix * w.xyz * .55; normal = normalize(normal + turn);
      #ifdef USE_CLEARCOAT
      clearcoatNormal = normalize(clearcoatNormal + turn);
      #endif
      diffuseColor.rgb *= 1. - .22 * gAir.y * (1. - w.w); roughnessFactor = mix(roughnessFactor, .06, w.w); ${glass ? 'diffuseColor.a = mix(diffuseColor.a, .85, w.w * .6); diffuseColor.rgb += gDay * .12 * w.w;' : ''}
      settled = gAir.z * smoothstep(.55, .9, up) * smoothstep(.25, .75, gNoise(vAt.xz * 9.) * .6 + gNoise(vAt.xz * 41.) * .4 + gAir.z * .45) * ${glass ? '.3' : '.9'}; diffuseColor.rgb = mix(diffuseColor.rgb, vec3(.66, .7, .77), settled); diffuseColor.a = mix(diffuseColor.a, 1., settled); roughnessFactor = mix(roughnessFactor, .9, settled); metalnessFactor *= 1. - settled; }`)
    .replace('#include <lights_physical_fragment>', '#include <lights_physical_fragment>\n#ifdef USE_CLEARCOAT\nmaterial.clearcoat *= 1. - settled;\n#endif');
}

// Baked shadowing dims light from the surroundings, as it does in life; direct sun is left alone.
// The shade value is clamped because edges can fall just outside its range.
// Grain is laid flat onto each surface from whichever side it faces, so it needs no picture coordinates.
// `roof`: x, how much of the lamps' light gets in; y, how much of the sky's; z, where the windscreen starts. 1, 1 when seen from outside.
function shaded(m, rough, roof, out) {
  m.onBeforeCompile = s => {
    s.uniforms.roof = roof; const leds = !out && roof.leds; if (leds) Object.assign(s.uniforms, leds); if (rough) s.uniforms.grain = { value: leather() };
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nattribute float shade; varying float vShade; varying vec3 vAt, vFace;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvShade = clamp(shade, 0., 1.); vAt = position; vFace = normal;');
    if (leds) s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>' + LED_VERTEX[0]).replace('#include <project_vertex>', '#include <project_vertex>' + LED_VERTEX[1]);
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>\nvarying float vShade; varying vec3 vAt, vFace; uniform vec3 roof;\nfloat roofed(float a) { return mix(1., a, smoothstep(roof.z - .1, roof.z + .1, vAt.z) * smoothstep(1.02, .92, abs(vAt.x))); }\n#define ROOFED roofed(roof.x)${leds ? LED_HEAD : ''}${rough ? '\nuniform sampler2D grain; uniform mat3 normalMatrix;' : ''}`).replace('#include <aomap_fragment>',
      '#include <aomap_fragment>' + (leds ? LED_ADD : '') + '\n{ float s = clamp(vShade, 0., 1.), k = mix(.24, 1., s * sqrt(s)) * roofed(roof.y); reflectedLight.indirectDiffuse *= k; reflectedLight.indirectSpecular *= k;\n#ifdef USE_CLEARCOAT\nclearcoatSpecularIndirect *= k;\n#endif\n}');
    if (rough) s.fragmentShader = s.fragmentShader.replace('#include <normal_fragment_maps>', `#include <normal_fragment_maps>
      { vec3 a = abs(vFace), d; vec2 g;
        if (a.x > a.y && a.x > a.z) { g = texture2D(grain, vAt.zy * 19.).xy * 2. - 1.; d = vec3(0., g.y, g.x); }
        else if (a.y > a.z) { g = texture2D(grain, vAt.xz * 19.).xy * 2. - 1.; d = vec3(g.x, 0., g.y); }
        else { g = texture2D(grain, vAt.xy * 19.).xy * 2. - 1.; d = vec3(g, 0.); }
        normal = normalize(normal + normalize(normalMatrix * vec3(0., 0., 1.)) * d.z * .2 + normalize(normalMatrix * vec3(1., 0., 0.)) * d.x * .2 + normalize(normalMatrix * vec3(0., 1., 0.)) * d.y * .2); }`);
  };
  const own = m.onBeforeCompile; m.onBeforeCompile = s => { own(s); if (out) rained(s); lit(s); if (!out && roof.leds) s.fragmentShader = s.fragmentShader.replace('#include <lights_fragment_begin>', () => LED_CEILING); };
  m.customProgramCacheKey = () => (rough ? 'grain' : 'shaded') + (out ? 'out' : roof.leds ? 'led' : ''); return m;
}

// Resolves to whether the model is here. Until it is, or if it cannot be had, the stand-in body is used instead (carModel.js).
export const loadModel = once('model', async id => { models[id] = swapMarks(await read(modelFile(id)), id); });

// Which materials wear the second colour, and the calipers'. `where` keeps it to some of a material that is used all over the car.
const SECOND = { m4: ['Base_Material1.001'], svj: ['SVJLOGO_26', 'SVJLOGO_37'], huracan: ['Trim'], trackhawk: ['Coloured_Material'], mclaren: ['ext_black_39.001', 'ext_black_39.002'], gt2rs: ['Carbon1', 'Carbon1M'], nismo: ['Meshesbodytex1Mtl'], rx7: ['paint'], nascar: ['Blade'], gtd: ['Carbon'] };
const WHERE = { trackhawk: 'vAt.z < -1.75 || vAt.z > 1.9 && vAt.y < .95', gt2rs: '!(vAt.y < 1.12 && abs(vAt.x) < .72 && vAt.z > -.75 && vAt.z < 1.15)' }, CALIPER = { m4: 'Material.002', svj: 'SVJLOGO_73', huracan: 'Calliper', trackhawk: 'CalliperGloss_Material', mclaren: 'ext_black_36', gt2rs: 'paint1Mtl', nismo: 'Calliper', rx7: 'ext_ap_caliper', nascar: 'Calliper', gtd: 'Calliper' };
// The hood and the roof of each car seen from above: how far out from the middle the panel reaches at each distance along the car, then how high it lies at least. With `true` behind it, the line is the whole outline of the right half instead, as [out from the middle, along the car], for panels whose front or back edge is not straight.
const PANELS = {
  m4: { hood: [[[-2.31, .33], [-2.13, .5], [-2, .68], [-1.9, .757], [-1.7, .782], [-1.35, .8], [-.72, .785]], .6] },
  svj: { hood: [[[-2.3, .02], [-2.297, .1], [-2.23, .37], [-2.17, .545], [-2.03, .6], [-1.9, .655], [-1.7, .715], [-1.55, .765], [-1.37, .81], [-1.28, .81]], .45] },
  huracan: { hood: [[[0, -2.178], [.06, -2.178], [.085, -2.184], [.115, -2.206], [.16, -2.202], [.24, -2.186], [.32, -2.162], [.4, -2.134], [.437, -2.12], [.47, -2.08], [.49, -2.04], [.53, -1.96], [.57, -1.88], [.606, -1.8], [.638, -1.72], [.666, -1.64], [.698, -1.56], [.722, -1.48], [.746, -1.4], [.766, -1.32], [.77, -1.292], [.64, -1.366], [.48, -1.444], [.4, -1.476], [.28, -1.5], [0, -1.52]], .5, true], roof: [[[0, -.62], [.6, -.62], [.654, -.545], [.646, -.5], [.634, -.4], [.611, -.2], [.598, 0], [.586, .2], [.586, .45], [.592, .645], [.48, .594], [.4, .55], [.32, .51], [.28, .49], [.24, .474], [0, .47]], 1.04, true] }, // measured along the gaps of the real sheets: the hood is notched round the badge, and the roof runs out to its side creases and back to the engine cover
  trackhawk: { hood: [[[-2.215, .25], [-2.15, .5], [-2.05, .68], [-1.95, .79], [-1.85, .806], [-1.4, .845], [-1.15, .83], [-1.05, .77]], .9], roof: [[[-.38, .66], [-.2, .63], [0, .615], [.5, .6], [1.3, .58], [1.72, .56]], 1.4] },
  mclaren: { hood: [[[-2.34, .02], [-2.336, .12], [-2.32, .21], [-2.28, .29], [-2.2, .36], [-2, .475], [-1.8, .58], [-1.65, .66], [-1.55, .69], [-1.45, .7], [-1.38, .68], [-1.28, .63]], .45], roof: [[[-.52, .57], [.265, .54]], 1.03] },
  gt2rs: { hood: [[[-2.092, .1], [-2.07, .28], [-2, .4], [-1.9, .46], [-1.8, .5], [-1.5, .578], [-1.2, .652], [-1, .688], [-.7, .705]], .55], roof: [[[-.215, .555], [-.15, .54], [.895, .47]], 1.15] },
  nismo: { hood: [[[-2.187, .3], [-2.1, .5], [-2.02, .66], [-1.95, .692], [-1.7, .717], [-1.5, .736], [-1.2, .738], [-1, .726], [-.77, .7]], .55], roof: [[[-.27, .5], [.92, .475]], 1.15] },
  rx7: { hood: [[[-1.905, .03], [-1.89, .2], [-1.835, .4], [-1.6, .42], [-1.4, .468], [-1.2, .525], [-1, .598], [-.8, .66], [-.55, .73]], .42], roof: [[[-.06, .57], [.05, .585], [.2, .57], [.6, .56], [.8, .6], [.812, .5]], .98] },
  nascar: { hood: [[[-2.27, .03], [-2.186, .378], [-2.1, .549], [-2.014, .673], [-1.928, .763], [-1.843, .81], [-1.671, .84], [-1.499, .862], [-1.242, .88], [-.984, .885], [-.89, .87]], .66], roof: [[[-.3, .12], [-.205, .5], [-.12, .575], [0, .565], [.29, .552], [1.17, .548], [1.3, .54]], 1.22] },
  gtd: { hood: [[[-2.32, .28], [-2.21, .572], [-2.09, .718], [-1.97, .767], [-1.85, .785], [-1.73, .797], [-1.49, .814], [-.69, .832]], .6] },
};
// A shader line that turns those panels to carbon, whatever they are painted.
function carbonOn(id, mods) {
  const bits = ['hood', 'roof'].filter(k => mods[k] && PANELS[id]?.[k]).map(k => { const [line, low, whole] = PANELS[id][k], n = x => x.toFixed(4); if (whole) return `{ float z = vAt.z, x = abs(vAt.x); bool on = false; ${line.map(([x, z], i) => { const [u, w] = line[(i + 1) % line.length]; return z === w ? '' : `if (z >= ${n(Math.min(z, w))} && z < ${n(Math.max(z, w))} && x < ${n(x)} + (z - ${n(z)}) * ${n((u - x) / (w - z))}) on = !on;`; }).join(' ')} if (on && vAt.y > ${n(low)} && normalize(vFace).y > .2) { tone = vec4(vec3(.012), 1.); kind = 7; } }`; let out = '-1.';
    for (let i = line.length - 1; i > 0; i--) { const [a, u] = line[i - 1], [b, w] = line[i]; out = `z < ${n(b)} ? mix(${n(u)}, ${n(w)}, (z - ${n(a)}) / ${n(b - a)}) : ${out}`; } return `{ float z = vAt.z, w = z < ${n(line[0][0])} ? -1. : ${out}; if (abs(vAt.x) < w && vAt.y > ${n(low)} && normalize(vFace).y > .2) { tone = vec4(vec3(.012), 1.); kind = 7; } }`; });
  return [bits.join('\n'), bits.length ? id + !!mods.hood + !!mods.roof : ''];
}
// Panels that leave the factory in bare weave wear it until a colour or finish is chosen.
const woven = ([line, key]) => ['if (hue.a < .25) { tone = vec4(vec3(.012), 1.); kind = 7; }\n' + line, 'woven' + key];
// Lets the colour and finish be chosen while driving. `tint` colours the picture on the part, instead of covering it. The finish travels in the fourth number, with half added when a colour is chosen.
const hued = (m, hue, where = 'true', tint = false, [carbon, key] = ['', '']) => finished(m, { hue }, `if (${where}) { kind = int(floor(hue.a + .01)); tone = vec4(hue.rgb${tint ? ' * diffuseColor.rgb' : ''}, step(.25, fract(hue.a))); }\n${carbon}`, where + tint + key);
// What takes the colour of the interior accents, in cars whose stitching does not follow the paint: [how bright it is as built, which part of it].
const YELLOW = 'smoothstep(1.35, 1.9, min(diffuseColor.r, diffuseColor.g) / (diffuseColor.b + .012)) * smoothstep(.02, .06, diffuseColor.g)', STITCH = 'smoothstep(.05, .12, diffuseColor.g)', SEATS = 'step(vAt.y, 1.) * step(.16, vAt.y) * step(abs(vAt.x), .68) * step(-.5, vAt.z) * (1. - step(.72, vAt.y) * step(vAt.z, -.05))', VIVID = 'smoothstep(.45, .7, (diffuseColor.r - diffuseColor.b) / (diffuseColor.r + .01)) * smoothstep(.01, .05, diffuseColor.r)';
const ACCENT = {
  m4: { InteriorA_Material1: [.45, YELLOW] }, trackhawk: { InteriorTillingColourZoneA_Material: [.015] }, nismo: { Red: [.095], Suede: [.045] }, rx7: { int_vs_seat_leather: [.03], int_shroud_stitch: [.1], int_red: [.1] },
  mclaren: { ext_black_13: [.18, VIVID] }, nascar: { Material_4084_0: [.03], red_tape: [.11] }, gtd: { 'Material.011': [.02, SEATS], 'Material.022': [.25, STITCH] },
};
const accented = (m, accent, [bright, part = '1.']) => finished(m, { accent }, `float lit = dot(diffuseColor.rgb, vec3(.2126, .7152, .0722)); tone = vec4(accent.rgb * clamp(lit / ${bright.toFixed(4)}, .45, 1.5), step(.25, fract(accent.a)) * (${part}));`, 'accent' + bright + part);
// The body, with painted stripes laid over it by where each spot is on the car.
const striped = (m, body, stripe, band, [carbon, key]) => finished(m, { body, stripe, band }, `kind = int(body.a + .5); if (band.x > .5) { float x = abs(vAt.x), y = vAt.y, e = fwidth(x) + 1e-4, f = fwidth(y) + 1e-4, k;
      #define BAND(v, a, b, w) (smoothstep(a - w, a + w, v) * smoothstep(b + w, b - w, v))
      if (band.x < 1.5) k = BAND(x, .07, .29, e); else if (band.x < 2.5) k = max(smoothstep(.2 + e, .2 - e, x), BAND(x, .235, .26, e)); else k = max(BAND(y, .3, .4, f), BAND(y, .425, .44, f)) * step(.55, x) * smoothstep(.3, .4, abs(vFace.x));
      tone = vec4(stripe.rgb, k); if (k > .5) kind = int(stripe.a + .5); }\n${carbon}`, 'body' + key);
// The body's outline close to the ground, seen from above, for parts that have to follow it.
function hem(m) {
  if (m.hem) return m.hem; const N = 24, half = 1.1, S = .05, nose = new Array(N * 2 + 1).fill(9), sill = new Array(121).fill(0); let low = 9, tip = 9, floor = 9;
  const each = f => { for (const p of m.parts) if (p.group === 'body' && m.mats[p.mat].role !== 'glass') { const a = p.geo.attributes.position; for (let i = 0; i < a.count; i++) f(a.getX(i), a.getY(i), a.getZ(i)); } };
  each((x, y, z) => { if (y < .4) tip = Math.min(tip, z); }); each((x, y, z) => { if (z < tip + .5 && Math.abs(x) < .8) low = Math.min(low, y); if (Math.abs(z) < .6 && Math.abs(x) > .6) floor = Math.min(floor, y); });
  each((x, y, z) => { if (y < low + .14 && z < tip + 1) { const k = Math.round(x / S) + N; if (k >= 0 && k <= 2 * N) nose[k] = Math.min(nose[k], z); } if (y < floor + .14 && Math.abs(z) < 3) { const k = Math.round((z + 3) / S); sill[k] = Math.max(sill[k], Math.abs(x)); } });
  return m.hem = { N, S, nose, sill, low, tip, floor };
}

// How far a wheel is seen to be turned, between two steps of the car.
const seen = (car, w, k) => w.front && car.facing !== undefined ? car.wasFacing + (car.facing - car.wasFacing) * k : w.prevSteer + (w.steer - w.prevSteer) * k;
// The gear, large. An automatic's "D5" is the figure with a small D at its shoulder, so that it fits the frame a single figure fits.
const geared = (text, gear, x, y, px, w) => { const auto = /^D\d/.test(gear); text(auto ? gear.slice(1) : gear, px, x + (auto ? px * .1 : 0), y, '#ffffff', w); if (auto) text('D', px * .3, x - px * .34, y - px * .27, '#aeb6bd', w); };
export class RealCar {
  constructor(spec) {
    const m = this.model = models[spec.id], root = this.group = new T.Group(), shell = this.shell = new T.Group(), { mods } = spec; root.add(shell);
    this.mid = spec.wheelbase * (spec.frontWeight - .5); this.cover = 0; this.airy = spec.id === 'svj'; const hue = () => ({ value: new T.Vector4() }); this.hues = { second: hue(), rim: hue(), caliper: hue(), accent: hue(), body: hue(), stripe: hue(), band: hue() }; this.roof = { value: new T.Vector3(1, 1, spec.eye[2] - this.mid - 1.15) }; shell.position.set(0, -spec.cgHeight - spec.drop, this.mid); this.gone = false; this.outfit = null; // what it wears beyond its paint and parts: see outfit.js
    this.leds = new CabinLights(spec.id); this.roof.leds = this.leds.uniforms; shell.add(this.leds.group);
    this.first = spec.paints?.[0]; this.mats = Object.fromEntries(Object.entries(m.mats).map(([k, v]) => [k, this.lamps(k, this.material(v, mods, spec), spec)]));
    const fill = (g, name) => { for (const p of m.parts) if (p.group === name) { const x = new T.Mesh(p.geo, this.mats[p.mat]), see = this.mats[p.mat].transparent; x.castShadow = !see && this.mats[p.mat].alphaTest > 0; x.receiveShadow = !see; if (see) x.renderOrder = 2; g.add(x); } const s = this.shade(name); if (s) g.add(s); return g; };
    fill(shell, 'body');
    // Keys, plates and lamps that were not in the model (cabinFittings.js).
    { const f = fittings(spec.id); if (f) { const m = this.extra(shaded(new T.MeshStandardMaterial({ map: symbols(), roughness: .58, metalness: 0, side: T.DoubleSide }), false, this.roof)), x = this.fittings = new T.Mesh(f.geo, m); x.receiveShadow = true; shell.add(x); } }
    // Parts that cabin.js works: wiper arms with a material each, mirror glass, and the windows.
    const some = (name, own) => m.parts.filter(p => p.group === name).map(p => { const x = new T.Mesh(p.geo, own ? this.extra(this.material(m.mats[p.mat], mods, spec)) : this.mats[p.mat]); x.receiveShadow = true; shell.add(x); return x; });
    if (m.wipers) this.moving = { wipers: [some('wiper0', true), some('wiper1', true)], mirrors: [0, 1, 2].map(i => some('mirror' + i)[0]), glass: shell.children.filter(x => x.material === this.glass) };

    // The driver's window slides down along its own slope; whatever is below the sill is not drawn.
    this.pane = { slide: { value: new T.Vector2(...(m.window?.slide ?? [0, 0])) }, sill: { value: new T.Vector2(...(m.window?.sill ?? [-9, 0])) }, open: { value: 0 } };
    if (m.window && this.moving) { const p = m.parts.find(p => p.group === 'window'), g = this.side = this.extra(this.glass.clone()), x = this.moving.pane = new T.Mesh(p.geo, g); x.renderOrder = 2; shell.add(x);
      g.onBeforeCompile = s => { Object.assign(s.uniforms, this.pane); s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nuniform vec2 slide, sill; uniform float open; varying float vOver;').replace('#include <begin_vertex>', '#include <begin_vertex>\ntransformed.xy += slide * open; vOver = transformed.y - sill.x - sill.y * transformed.z;'); s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying float vOver;').replace('#include <clipping_planes_fragment>', 'if (vOver < 0.) discard;\n#include <clipping_planes_fragment>'); s.uniforms.roof = this.roof; rained(s, true); lit(s); }; g.customProgramCacheKey = () => 'pane'; }

    this.turn = 0; this.steering = new T.Group(); this.steering.position.fromArray(m.steering.at); this.steering.position.y += spec.column ?? 0; // some columns are set higher, so that the dials show through the wheel
    this.axis = new T.Vector3().fromArray(m.steering.axis);
    this.rim = fill(new T.Group(), 'steering'); this.steering.add(this.rim); shell.add(this.steering);
    { const p = new T.Vector3(); let R = 0; for (const x of this.rim.children) { const at = x.geometry.attributes.position; for (let i = 0; i < at.count; i++) { p.fromBufferAttribute(at, i); R = Math.max(R, p.addScaledVector(this.axis, -p.dot(this.axis)).length()); } } this.grip = R - .017; } // to the middle of the part you hold

    // Front and rear wheels can differ in size; the bigger rear one matches the physics.
    const size = spec.wheelRadius / m.rear.radius, arch = ARCH[spec.id], hub = r => r - spec.cgHeight - spec.drop, back = (w, i) => spec.wheelbase * (i ? spec.frontWeight : spec.frontWeight - 1);
    this.arch = { carAt: { value: new T.Vector3() }, carUp: { value: new T.Vector3() }, carBack: { value: new T.Vector3() }, lock: { value: new T.Vector2() } }; [m.front, m.rear].forEach((w, i) => { this.arch[i ? 'archR' : 'archF'] = { value: new T.Vector3(hub(w.radius * size) + arch[i][0], back(w, i), arch[i][1]) }; });
    const rolls = new Set(m.parts.filter(p => /^wheel/.test(p.group)).map(p => p.mat)); for (const p of m.parts) if (!/^wheel/.test(p.group)) rolls.delete(p.mat); for (const k of rolls) if (this.mats[k].isMeshStandardMaterial) tucked(this.mats[k], this.arch);
    this.wheels = [0, 1, 2, 3].map(i => {
      const g = new T.Group(), side = new T.Group(), end = i < 2 ? 'F' : 'R', w = i < 2 ? m.front : m.rear, spin = new T.Group(), axle = new T.Group(), rest = new T.Group();
      // Spin around the axle the model's wheel really has: tilted ones would wobble around a level one.
      axle.rotation.z = w.lean ?? 0; axle.position.y = w.axle ?? 0; axle.updateMatrix(); rest.matrixAutoUpdate = false; rest.matrix.copy(axle.matrix).invert(); axle.add(spin.add(fill(rest, 'wheel' + end))); side.add(axle, fill(new T.Group(), 'caliper' + end));
      side.scale.set(i % 2 ? -size : size, size, size); side.scale.x *= arch[i >> 1][3]; if (mods.wide) side.scale.x *= 1.03; // the model is a left wheel
      let edge = 0; g.add(side); g.updateMatrixWorld(true); side.traverse(o => { if (o.isMesh && o.parent.parent === spin) { o.geometry.computeBoundingBox(); const b = o.geometry.boundingBox.clone().applyMatrix4(o.matrixWorld); edge = Math.max(edge, b.max.x, -b.min.x); } });
      Object.assign(g.userData, { spin, x: Math.min(w.x + (mods.wide ? .025 : 0), arch[i >> 1][2] - edge), radius: w.radius * size, ratio: m.rear.radius / w.radius }); root.add(g); return g;
    });
    if (spec.id === 'huracan') fill(shell, mods.twin ? 'twin' : 'stock'); // the turbos hang where the bumper was
    if (mods.wing) fill(shell, 'wing'); if (mods.wide) fill(shell, 'kit');

    const carbon = this.mats.extra = new T.MeshPhysicalMaterial({ color: 0x15161a, roughness: .35, clearcoat: 1 });
    const box = (w, h, d, x, y, z) => { const b = new T.Mesh(this.own(new T.BoxGeometry(w, h, d)), carbon); b.position.set(x, y, z); b.castShadow = b.receiveShadow = true; shell.add(b); return b; };
    if (mods.wing && spec.id === 'svj') { // the SVJ already carries its own wing; its upgrade is a second blade
      const a = box(1.36, .014, .1, 0, 1.105, 2.2); a.rotation.x = .3; for (const x of [-.5, .5]) box(.012, .06, .07, x, 1.075, 2.18);
    }
    if (mods.wing && spec.id === 'trackhawk') { // a blade over the roof's edge
      const a = box(1.24, .016, .2, 0, 1.7, 2.05); a.rotation.x = .1; for (const x of [-.45, .45]) box(.014, .09, .13, x, 1.665, 2.02);
    }
    if (mods.wing && spec.id === 'huracan') { // it comes without one: a carbon wing on two posts, standing on the tail
      const a = box(1.56, .016, .27, 0, 1.13, 1.99), b = box(1.56, .03, .008, 0, 1.166, 2.118); a.rotation.x = .16; b.rotation.x = -.3; for (const x of [-.775, .775]) { box(.01, .13, .31, x, 1.125, 1.99); } for (const x of [-.42, .42]) { const p = box(.014, .33, .09, x, .98, 1.93); p.rotation.x = .24; }
    }
    // The SVJ's shift lights: ten lamps on each side of the wheel's top, filling from the ends towards the middle as the revs climb.
    if (spec.id === 'svj') { const x = this.rim.children.find(x => x.material === this.mats.SVJLOGO_67); if (x) {
      const g = x.geometry = this.own(x.geometry.clone()), at = g.attributes.position; g.computeBoundingBox(); const half = [...Array(at.count).keys()].map(i => Math.abs(at.getX(i) - (g.boundingBox.min.x + g.boundingBox.max.x) / 2));
      const quads = new Map(); for (let i = 0; i < g.index.count; i += 6) { const v = [...new Set(Array.from({ length: 6 }, (_, k) => g.index.getX(i + k)))]; quads.set(v, v.reduce((a, k) => a + half[k], 0) / v.length); }
      const rank = [...quads].sort((a, b) => b[1] - a[1]); g.setAttribute('color', new T.BufferAttribute(new Float32Array(at.count * 3), 3)); this.shift = { at: g.attributes.color, lamps: rank.map(([v], i) => [v, i >> 1]), time: 0, was: '' };
      x.material = this.extra(new T.MeshBasicMaterial({ vertexColors: true, side: T.DoubleSide })); x.castShadow = false; } }
    if (mods.wing && spec.id === 'mclaren') { // a taller lip along the back of its own wing
      const a = box(1.36, .012, .07, 0, .945, 2.13); a.rotation.x = .5;
    }
    if (mods.wing && spec.id === 'gt2rs') { // a gurney flap along the back of its own wing
      const a = box(1.5, .035, .008, 0, 1.325, 2.262); a.rotation.x = -.25;
    }
    if (mods.wing && spec.id === 'rx7') { // the same along the VeilSide wing
      const a = box(1.44, .045, .008, 0, 1.068, 2.165); a.rotation.x = -.2;
    }
    if (mods.wing && spec.id === 'gtd') { // and along the Mustang's
      const a = box(1.56, .04, .008, 0, 1.305, 2.418); a.rotation.x = -.2;
    }
    this.light = new T.PointLight(0xfff4e6, 0, 2.2, 1.6); // a trace of light off the seats and the sky behind
    // It stands in the scene beside the car, not in the car, so that it stays when the car is hidden: with every change in the number of lights all shaders are looked up again. main.js puts it there; friends' cars go without.
    this.lamp = new T.Vector3(0, spec.eye[1] + .06, spec.eye[2] - this.mid - .15).add(shell.position);
    if (mods.roof && spec.id === 'm4') { // its roof is one sheet of glass: lay a carbon one over it
      const src = m.parts.find(p => p.group === 'body' && m.mats[p.mat].role === 'glass').geo, a = src.attributes.position, at = src.index.array, keep = []; for (let i = 0; i < at.length; i += 3) { const [p, q, r] = [at[i], at[i + 1], at[i + 2]], z = (a.getZ(p) + a.getZ(q) + a.getZ(r)) / 3, x = Math.max(...[p, q, r].map(k => Math.abs(a.getX(k)))), y = Math.min(a.getY(p), a.getY(q), a.getY(r)); if (z > -.17 && z < 1.235 && x < .56 && y > 1.24) keep.push(p, q, r); }
      const g = this.own(new T.BufferGeometry()); g.setIndex(keep); for (const k of ['position', 'normal', 'shade']) g.setAttribute(k, src.attributes[k]); const p = this.extra(new T.MeshPhysicalMaterial({ color: 0x0c0c0d, metalness: .45, roughness: .34, clearcoat: 1, clearcoatRoughness: .03, side: T.DoubleSide, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }));
      const top = new T.Mesh(g, finished(shaded(p, false, this.roof, true), {}, 'kind = 7;', 'sheet')); top.position.y = .002; top.castShadow = top.receiveShadow = true; shell.add(top);
    }
    const blade = this.extra(new T.MeshStandardMaterial({ color: 0x08080a, roughness: .62, metalness: 0 }));
    if (mods.splitter) this.splitter(shell, blade, spec); if (mods.skirts) this.skirts(shell, blade, spec);
    this.spec = spec; this.crew = spec.crew ?? null; this.tones = Object.fromEntries(['suit', 'trim', 'gloves', 'mark', 'helmet', 'shell'].map(k => [k, { value: new T.Vector4() }])); this.paddles = new Paddles(this, spec.id); if (models.driver && hasSeat(spec.id)) this.driver = new Driver(models.driver, this, spec.id, k => this.suit(k));
    this.setLook(spec.look ?? LOOK); this.setCrew(this.crew); rankAll(root, CAR); this.doors = hasDoors(spec.id) ? new Doors(this) : null; // nothing of them is there until one is opened
  }
  // One plain shape throws the shadow of a whole group of parts: a car has a hundred of them, with half a million triangles.
  shade(name) {
    const m = this.model, had = m.shades ??= {}; if (!(name in had)) { const list = m.parts.filter(p => p.group === name && !this.mats[p.mat].transparent && !this.mats[p.mat].alphaTest).map(p => p.geo); had[name] = list.length ? clump(list) : null; }
    return had[name] && shadeOnly(had[name]);
  }
  // What the driver wears. It is lit like the rest of the cabin, by where each spot is once the body is posed.
  suit(kind) {
    const pic = models.driver.textures, cloth = kind === 'cloth' || kind === 'collar'; this.wear ??= {}; const key = cloth ? 'cloth' : kind; if (this.wear[key]) return this.wear[key];
    const m = this.wear[key] = this.extra(cloth ? new T.MeshStandardMaterial({ color: 0xdadada, map: pic[0], normalMap: pic[1], vertexColors: true, roughness: .86, normalScale: new T.Vector2(.8, .8) }) : kind === 'visor' ? new T.MeshPhysicalMaterial({ color: 0x020203, roughness: .04, metalness: 0, clearcoat: 1, clearcoatRoughness: .02 }) : kind === 'helmet' ? new T.MeshPhysicalMaterial({ vertexColors: true, roughness: .3, clearcoat: 1, clearcoatRoughness: .05 }) : kind === 'steel' ? new T.MeshStandardMaterial({ color: 0x55585c, roughness: .4, metalness: .8 }) : new T.MeshStandardMaterial({ vertexColors: true, roughness: .6 }));
    if (kind === 'steel') return m; if (kind === 'visor') { this.setCrew(this.crew); return m; }
    shaded(m, false, this.roof); const own = m.onBeforeCompile; m.onBeforeCompile = s => { own(s); if (cloth) weave(s); s.vertexShader = s.vertexShader.replace('vShade = clamp(shade, 0., 1.); vAt = position;', 'vShade = .86;').replace('#include <skinning_vertex>', '#include <skinning_vertex>\nvAt = transformed;'); if (cloth || kind === 'helmet') toned(s, this.tones, cloth); }; m.customProgramCacheKey = () => (cloth ? 'suit' : kind === 'helmet' ? 'helmet' : 'driver') + 'led'; m.userData.moves = true; return m;
  }
  // The driver's own colours (driverLook.js); without them black and white, as the pictures have it.
  setCrew(v) {
    this.crew = v; const c = new T.Color(); for (const k in this.tones) { const on = Number.isInteger(v?.[k]); c.set(on ? v[k] : 0); this.tones[k].value.set(c.r, c.g, c.b, on ? 1 : 0); }
    const m = this.wear?.visor; if (m) { const on = Number.isInteger(v?.visor); m.color.set(on ? v.visor : 0x020203); m.metalness = on ? .75 : 0; m.roughness = on ? .08 : .04; } // a coloured one is a mirror
  }
  // The stock car's lamps are printed on its body: only the red of the tail lamps lights up, and the paint around a lamp follows the car's.
  lamps(name, m, spec) {
    if (!spec.wrap || (name !== 'Tail' && name !== 'Head')) return m; const paint = this.lampPaint ??= { value: new T.Color(1, 1, 1) }, own = m.onBeforeCompile, key = m.customProgramCacheKey();
    m.onBeforeCompile = s => { own(s); s.uniforms.around = paint; s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nuniform vec3 around;').replace('#include <map_fragment>', '#include <map_fragment>\nfloat red = smoothstep(.06, .3, diffuseColor.r - diffuseColor.g); diffuseColor.rgb *= mix(vec3(1.), around, smoothstep(.45, .7, min(diffuseColor.g, diffuseColor.b)));').replace('#include <emissivemap_fragment>', '#include <emissivemap_fragment>\ntotalEmissiveRadiance *= red;'); }; m.customProgramCacheKey = () => key + 'lamps'; return m;
  }
  // A flat blade that follows the bottom of the nose, and hangs on two rods.
  splitter(shell, mat, spec) {
    const { N, S, nose, low, tip } = hem(this.model), pts = []; let end = N; while (end > 6 && !(Math.max(nose[N + end], nose[N - end]) < tip + .85)) end--;
    const z = k => { let a = 9; for (const s of [-1, 1]) for (let j = -1; j <= 1; j++) a = Math.min(a, nose[N + s * Math.min(end, Math.abs(k + j))]); return a; }, line = []; for (let k = 0; k <= end; k++) line.push(z(k)); const soft = line.map((v, k) => (v * 2 + (line[Math.abs(k - 1)] ?? v) + (line[k + 1] ?? v)) / 4);
    for (let k = -end; k <= end; k++) pts.push([k * S * (1 + .03 / (end * S)), soft[Math.abs(k)] - .042]);
    const sh = new T.Shape(); pts.forEach(([x, w], i) => i ? sh.lineTo(x, w) : sh.moveTo(x, w)); sh.lineTo(pts.at(-1)[0], soft[end] + .3); sh.lineTo(pts[0][0], soft[end] + .3);
    const geo = this.own(new T.ExtrudeGeometry(sh, { depth: .016, bevelEnabled: false })), y = Math.max(.07 + spec.drop, low - .004), blade = new T.Mesh(geo, mat); blade.rotation.x = Math.PI / 2; blade.position.y = y; blade.castShadow = blade.receiveShadow = true; shell.add(blade);
    for (const s of [-1, 1]) { const fin = new T.Mesh(this.own(new T.BoxGeometry(.01, .045, .2)), mat); fin.position.set(s * pts.at(-1)[0], y + .014, soft[end] + .14); fin.castShadow = true; shell.add(fin); }
  }
  // Blades along the sills between the wheels.
  skirts(shell, mat, spec) {
    const { S, sill, floor } = hem(this.model), a = Math.round((3 - spec.wheelbase / 2 + .44) / S), b = Math.round((3 + spec.wheelbase / 2 - .46) / S), y = Math.max(.08 + spec.drop, floor - .004), edge = []; for (let k = a; k <= b; k++) { let x = 0; for (let j = -2; j <= 2; j++) x = Math.max(x, sill[Math.min(b, Math.max(a, k + j))]); edge.push(x); }
    for (const s of [-1, 1]) { const sh = new T.Shape(), n = edge.length - 1; edge.forEach((x, i) => { const t = i / n, u = s * (x + .012 + .036 * Math.min(1, t * 6)), z = (a + i) * S - 3; if (i) sh.lineTo(u, z); else sh.moveTo(u, z); }); sh.lineTo(s * (edge[n] - .2), b * S - 3); sh.lineTo(s * (edge[0] - .2), a * S - 3);
      const m = new T.Mesh(this.own(new T.ExtrudeGeometry(sh, { depth: .014, bevelEnabled: false })), mat); m.rotation.x = Math.PI / 2; m.position.y = y; m.castShadow = m.receiveShadow = true; shell.add(m); const fin = new T.Mesh(this.own(new T.BoxGeometry(.01, .06, .16)), mat); fin.position.set(s * (edge[n] + .043), y + .02, b * S - 3.11); fin.castShadow = true; shell.add(fin); }
  }
  // Colours, finish, stripes, tint and underglow, all of which can change on the spot.
  setLook(l) {
    this.look = l; const c = new T.Color(), h = this.hues; for (const k of ['second', 'rim', 'caliper', 'accent']) { c.set(l[k] ?? 0); h[k].value.set(c.r, c.g, c.b, (l[k + 'Fin'] ?? 0) + ((l[k] ?? null) === null ? 0 : .5)); } this.trimmed();
    c.set(l.stripe); h.stripe.value.set(c.r, c.g, c.b, l.stripeFin || 1); h.body.value.set(0, 0, 0, l.paintFin || 1); h.band.value.x = l.stripes;
    this.tinted(); this.leds.set(l);
  }
  // Seen from the seat the glass is perfectly clear, whatever the tint.
  // The tint goes on every window alike, the windscreen too.
  tinted() { const t = this.look?.tint ?? LOOK.tint, on = this.inside, out = 1 - lightThrough(t); for (const g of [this.glass, this.side]) if (g) g.opacity = on ? 0 : out; }

  dim = 1;
  extra(m) { (this.extras ??= []).push(m); return m; }
  own(g) { (this.owned ??= []).push(g); return g; }

  material(d, mods, spec) {
    const o = { color: new T.Color(...d.color), metalness: d.metal, roughness: Math.max(.05, d.rough) }; // colours are stored linear
    if (d.role === 'paint') { const wrap = this.wrap = d.map !== undefined ? { value: 1 } : null, p = new T.MeshPhysicalMaterial({ ...(wrap && { map: this.model.textures[d.map] }), color: spec.paint ?? 0x888888, metalness: wrap ? .15 : .45, roughness: .34, clearcoat: 1, clearcoatRoughness: .03, side: T.DoubleSide }); (this.paints ??= []).push(p); p.userData.outside = true;
      shaded(p, false, this.roof, true); if (wrap) { p.map.anisotropy = 16; const own = p.onBeforeCompile, key = p.customProgramCacheKey(); p.onBeforeCompile = s => { own(s); s.uniforms.wrap = wrap; s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nuniform float wrap;').replace('#include <map_fragment>', 'diffuseColor.rgb = mix(diffuseColor.rgb, texture2D(map, vMapUv).rgb, wrap);'); }; p.customProgramCacheKey = () => key + 'wrap'; } // a printed livery, or plain paint in its place
      return striped(p, this.hues.body, this.hues.stripe, this.hues.band, carbonOn(spec.id, mods)); }
    if (d.role === 'glass') { const g = this.glass = new T.MeshPhysicalMaterial({ color: 0x05080a, roughness: .02, metalness: 0, transparent: true, opacity: .55, side: T.DoubleSide, forceSinglePass: true }); 
      g.onBeforeCompile = s => { s.uniforms.roof = this.roof; rained(s, true); lit(s); }; g.customProgramCacheKey = () => 'glass' + spec.id; return g; }
    if (d.role === 'lens') return new T.MeshPhysicalMaterial({ color: 0x222222, roughness: .03, transparent: true, opacity: .16, depthWrite: false });
    if (d.role === 'cluster') {
      const c = this.canvas = document.createElement('canvas'); c.width = ['nismo', 'rx7', 'nascar', 'gtd'].includes(spec.id) ? 1536 : 1024; c.height = { huracan: 365, gt2rs: 335, nismo: 390, rx7: 648, nascar: 495, gtd: 624 }[spec.id] ?? 400;
      this.tex = new T.CanvasTexture(c); this.tex.colorSpace = T.SRGBColorSpace; this.tex.anisotropy = 8;
      return this.dials = new T.MeshBasicMaterial({ map: this.tex, color: new T.Color(.55, .55, .55), side: T.DoubleSide });
    }
    if (d.role === 'screen') return this.screen(spec);
    const pic = (i, [x, y]) => { let t = this.model.textures[i]; if (x !== 1 || y !== 1) { t = t.clone(); t.repeat.set(x, y); } return t; };
    if (d.map !== undefined) o.map = pic(d.map, d.repeat);
    if (d.bump !== undefined) { o.normalMap = pic(d.bump, d.bumpRepeat); o.normalScale = new T.Vector2(d.bumpBy ?? 1, -(d.bumpBy ?? 1)); }
    if (d.cut) o.alphaTest = .45;
    if (d.glow) { o.emissive = new T.Color(...d.glow); if (o.map) o.emissiveMap = o.map; }
    if (d.dull) { o.roughness = Math.max(.75, o.roughness); o.metalness *= .3; }
    if (d.role === 'rim' && mods.wheels) { delete o.map; o.color.set(0x9a7436); o.metalness = .9; o.roughness = .28; }
    if (d.alpha !== undefined) { o.transparent = true; o.opacity = d.alpha; }
    o.side = T.DoubleSide;
    const m = d.coat ? new T.MeshPhysicalMaterial({ ...o, clearcoat: 1, clearcoatRoughness: .04 }) : new T.MeshStandardMaterial(o);
    if (d.role === 'brake') { m.emissive.set(0xff1408); (this.brakes ??= []).push(m); }
    if (d.role === 'trim') (this.trims ??= []).push(m);
    shaded(m, d.grain, d.name === 'ext_win_decal' || d.name === 'Banner' ? { value: this.roof.value } : this.roof); if (d.cut) proud(m); // a sun strip lies on the outside of the glass, where the cabin's lights do not reach
    const name = d.name;
    if (d.role === 'rim') return hued(m, this.hues.rim, 'true', !!o.map && spec.id === 'nismo'); if (SECOND[spec.id]?.includes(name)) return hued(m, this.hues.second, WHERE[spec.id], false, spec.id === 'gtd' ? woven(carbonOn(spec.id, mods)) : carbonOn(spec.id, mods)); if (CALIPER[spec.id] === name) return hued(m, this.hues.caliper); const a = ACCENT[spec.id]?.[name]; return a ? accented(m, this.hues.accent, a) : m;
  }

  // The centre screen, shaped like the real one. dash.js draws on it.
  screen(spec) {
    const c = this.screenCanvas = document.createElement('canvas'); const k = this.screenScale = 1.2, [w, h] = { svj: [1280, 725], huracan: [800, 1182], trackhawk: [1280, 965], mclaren: [800, 1221], gt2rs: [1280, 817], nismo: [1280, 750], rx7: [1280, 886], nascar: [1280, 806], gtd: [1280, 633] }[spec.id] ?? [1280, 489]; c.width = w * k; c.height = Math.round(h * k); this.screenPad = { svj: [65, 48], mclaren: [20, 12] }[spec.id] ?? [0, 0]; // how much of it the frame covers
    this.screenTex = new T.CanvasTexture(c); this.screenTex.colorSpace = T.SRGBColorSpace; this.screenTex.anisotropy = 8;
    return this.display = proud(new T.MeshBasicMaterial({ map: this.screenTex, color: new T.Color(.45, .45, .45), side: T.DoubleSide }));
  }

  setPaint(hex) { // the stitching and piping follow the paint, as if ordered to match
    for (const p of this.paints) p.color.set(hex); if (this.wrap) { this.wrap.value = +(hex === this.first); this.lampPaint?.value.set(hex === this.first ? 0xffffff : hex); }
    this.painted = hex; this.trimmed();
  }
  // Unless they have a colour of their own.
  trimmed() {
    const own = this.look?.accent ?? null; for (const t of this.trims ?? []) { if (own !== null) { t.color.set(t.map ? 0xffffff : own); continue; } const h = t.color.set(this.painted ?? this.spec?.paint ?? 0x888888).getHSL({}); t.color.setHSL(h.h, h.s, Math.min(.5, Math.max(.16, h.l * .8))); }
  }
  // eye: where the camera sits, in the car's own coordinates; bare: the wheel is hidden, and the driver with it; crew: whether the player wants a driver at all.
  setInside(on, eye = null, bare = false, crew = true) { this.eye = eye; this.driver?.show(!crew ? 'off' : on ? bare ? 'off' : 'eyes' : 'out'); if (this.inside === on) return; this.inside = on; this.tinted(); this.shadeCabin(); }
  // Under a roof it is much darker than outside; the open SVJ less so. Direct sun still falls in, with its shadows.
  shadeCabin() { const d = this.dim, open = this.airy; this.light.intensity = this.inside ? .22 * d * d * (1 - .8 * this.cover) : 0; if (this.inside) { this.roof.value.x = open ? .6 : .42; this.roof.value.y = (open ? .72 : .6) * (.8 + .2 * d); } else { this.roof.value.x = this.roof.value.y = 1; } }
  // Screens and lamps turn down after dark, when eyes are more sensitive.
  setNight(dark, cover = 0) { const d = 1 - .84 * dark; if (Math.abs(d - this.dim) < .004 && Math.abs(cover - this.cover) < .02) return; this.dim = d; this.cover = cover; this.dials?.color.setScalar(.55 * d); this.display?.color.setScalar(.45 * d); this.leds.night(d, cover); this.shadeCabin(); }

  // The lights inside, as cabinState.js has them.
  shine(on) { this.leds.set(this.look); this.leds.shine(on); }
  // k is how far the picture is between the last two physics steps.
  update(car, brake, k = 1, dt = 1 / 60) {
    const { carAt, carUp, carBack } = this.arch; carAt.value.copy(this.group.position); carUp.value.set(0, 1, 0).applyQuaternion(this.group.quaternion); carBack.value.set(0, 0, 1).applyQuaternion(this.group.quaternion);
    this.doors?.update(dt); this.leds.at(this.shell); this.leds.update(dt, car.speed ?? 0, this.beat ?? 0);
    this.pane.open.value = car.window ?? 0; this.light.position.copy(this.lamp).applyQuaternion(this.group.quaternion).add(this.group.position);
    { this.arch.lock.value.set(seen(car, car.wheels[0], k), this.wheels[0].userData.x); }
    this.wheels.forEach((g, i) => {
      const w = car.wheels[i];
      g.position.set(Math.sign(w.x) * g.userData.x, g.userData.radius - car.spec.cgHeight + w.prevDrop + (w.drop - w.prevDrop) * k, w.z);
      g.rotation.y = -seen(car, w, k); g.userData.spin.rotation.x = -(w.spin - w.omega * STEP * (1 - k)) * g.userData.ratio;
    });
    this.rim.quaternion.setFromAxisAngle(this.axis, -(this.turn = car.rimTurn ?? this.turn + ((car.facing === undefined ? car.steer : car.wasFacing + (car.facing - car.wasFacing) * k) * 5 - this.turn) * (1 - Math.exp(-dt * 45))));
    if (this.shift) { const l = this.shift, { lit: n, flash } = shiftLights(car.rpm, car.spec.redline); l.time = flash ? (l.time + dt) % .12 : 0; const on = flash ? l.time < .07 ? 10 : 0 : n, now = `${on} ${this.dim.toFixed(2)}`;
      if (now !== l.was) { l.was = now; for (const [v, i] of l.lamps) for (const k of v) { const c = i < on ? i < 4 ? [.05, 1, .12] : i < 8 ? [1, .5, .01] : [1, .015, .01] : [.008, .008, .009], b = i < on ? 1.9 * this.dim : 1; l.at.setXYZ(k, c[0] * b, c[1] * b, c[2] * b); } l.at.needsUpdate = true; } }
    this.paddles.watch(car); this.paddles.update(dt);
    if (this.driver && this.driver.mode !== 'off' && !this.away) this.driver.pose({ gas: car.pedal ?? car.throttle ?? 0, brake: car.braked ?? (brake ? .8 : 0), shifting: car.shift > 0 || (car.sinceGear ?? 1) < .22, pull: this.paddles.pull, open: this.paddles.open, since: this.paddles.since }, dt, this.inside ? this.eye : null);
    for (const b of this.brakes ?? []) b.emissiveIntensity = (brake ? 6 : .9) * (.35 + .65 * this.dim);
  }

  // Clears the dials for a new picture, unless it would look just like the last one. At a steady pace nine in ten do, and sending one to the graphics card takes longer
  // than painting it. Numbers are told apart to a quarter: for the revs that is a fortieth of a pixel at the needle's tip.
  anew(x, ...shown) { const now = shown.map(v => typeof v === 'number' ? Math.floor(v * 4) : v).join(); if (now === this.shown) return false; this.shown = now; x.fillStyle = '#050608'; x.fillRect(0, 0, 1536, 648); return this.tex.needsUpdate = true; }

  drawCluster(car, mph, gear) {
    const x = this.canvas.getContext('2d'), { redline } = car.spec, r = Math.min(1, car.rpm / redline), one = { svj: [9, '#f2c21a', 'CORSA', 'V12'], huracan: [9, '#ff7a1a', 'CORSA', 'V10'], trackhawk: [7, '#e0322a', 'TRACK', 'V8'], mclaren: [9, '#ff7a1a', 'TRACK', 'V8'] }[car.spec.id]; // one big rev counter
    const text = (s, px, u, v, col = '#f4f3ee', w = 600) => { x.font = `${w} ${px}px system-ui`; x.fillStyle = col; x.fillText(s, u, v); };
    if (car.spec.id === 'gt2rs') return this.fiveDials(x, car, mph, gear, text); if (car.spec.id === 'nismo') return this.skylineDials(x, car, mph, gear, text); if (car.spec.id === 'rx7') return this.veilDials(x, car, mph, gear, text); if (car.spec.id === 'nascar') return this.raceDash(x, car, mph, gear, text); if (car.spec.id === 'gtd') return this.trackDash(x, car, mph, gear, text); if (!this.anew(x, car.rpm, mph, gear)) return; x.textAlign = 'center'; x.textBaseline = 'middle'; x.lineCap = 'butt';
    const dial = (cx, cy, R, from, to, n, value, label, hot, col) => {
      const a = k => from + (to - from) * k;
      x.lineWidth = R * .09; x.strokeStyle = '#22262b'; x.beginPath(); x.arc(cx, cy, R, from, to); x.stroke();
      if (hot < 1) { x.strokeStyle = '#8a1712'; x.beginPath(); x.arc(cx, cy, R, a(hot), to); x.stroke(); }
      x.strokeStyle = value > hot ? '#ff4a26' : col; x.beginPath(); x.arc(cx, cy, R, from, a(value)); x.stroke();
      for (let i = 0; i <= n; i++) { const t = a(i / n), c = Math.cos(t), s = Math.sin(t); x.lineWidth = 4; x.strokeStyle = '#cfd3d6'; x.beginPath(); x.moveTo(cx + c * R * .84, cy + s * R * .84); x.lineTo(cx + c * R * .94, cy + s * R * .94); x.stroke(); text(label(i), R * .13, cx + c * R * .72, cy + s * R * .72, '#cfd3d6', 500); }
    };
    if (one) {
      const [cy, R, side, low] = { svj: [244, 152, 408, 262], huracan: [200, 162, 336, 172], mclaren: [222, 164, 336, 190] }[car.spec.id] ?? [215, 180, 336, 190], big = R / 180; // the SVJ has a small window either side of the big one, and the McLaren's hood hangs over the top edge
      dial(512, cy, R, Math.PI * .8, Math.PI * 2.2, one[0], Math.min(1, car.rpm / one[0] / 1000), i => i, redline / one[0] / 1000, one[1]);
      text(gear, 74 * big, 512, cy - 65 * big); text(mph, 104 * big, 512, cy + 21 * big); text('mph', 24 * big, 512, cy + 85 * big, '#9aa0a6', 500);
      text(one[2], 25, 512 - side, low, one[1]); text(one[3], 24, 512 - side, low + 38, '#9aa0a6', 500); text(Math.round(car.rpm / 10) * 10, 40, 512 + side, low + 10); text('rpm', 22, 512 + side, low + 48, '#9aa0a6', 500);
    } else {
      dial(200, 205, 165, Math.PI * .78, Math.PI * 1.95, 10, Math.min(1, mph / 200), i => i * 20, 1, '#4c8dff');
      dial(824, 205, 165, Math.PI * 1.05, Math.PI * 2.22, 8, Math.min(1, car.rpm / 8000), i => i, redline / 8000, '#4c8dff');
      text(mph, 92, 200, 205); text('mph', 24, 200, 262, '#9aa0a6', 500); text(gear, 92, 824, 205); text('x1000', 24, 824, 262, '#9aa0a6', 500);
      x.fillStyle = '#17325f'; x.fillRect(452, 330, 40, 8); x.fillStyle = '#4c8dff'; x.fillRect(492, 330, 40, 8); x.fillStyle = '#d3202b'; x.fillRect(532, 330, 40, 8); text('SPORT', 34, 512, 292); text(Math.round(car.rpm / 10) * 10, 44, 512, 190); text('rpm', 24, 512, 230, '#9aa0a6', 500);
    }
  }

  // One round dial with `n` numbered steps, `fine` marks to each, a red band from `hot` on, and its needle at `value`, 0 to 1.
  face(x, text) {
    const A = Math.PI * .75, B = Math.PI * 2.25; return (cx, cy, R, n, value, label, hot = 1, fine = 2, big = .2) => {
      const at = k => A + (B - A) * k; x.fillStyle = '#08090b'; x.beginPath(); x.arc(cx, cy, R, 0, 7); x.fill();
      if (hot < 1) { x.lineWidth = R * .06; x.strokeStyle = '#c4161c'; x.beginPath(); x.arc(cx, cy, R * .93, at(hot), B); x.stroke(); }
      for (let i = 0; i <= n * fine; i++) { const t = at(i / n / fine), c = Math.cos(t), s = Math.sin(t), long = i % fine ? .89 : .84; x.lineWidth = i % fine ? 1.5 : 3; x.strokeStyle = '#e8e8e4'; x.beginPath(); x.moveTo(cx + c * R * long, cy + s * R * long); x.lineTo(cx + c * R * .96, cy + s * R * .96); x.stroke(); if (!(i % fine)) text(label(i / fine), R * big, cx + c * R * .68, cy + s * R * .68, '#f4f3ee', 600); }
      const t = at(Math.max(0, Math.min(1, value))), c = Math.cos(t), s = Math.sin(t); x.lineWidth = Math.max(3, R * .035); x.strokeStyle = '#ff3b1f'; x.beginPath(); x.moveTo(cx + c * R * .42, cy + s * R * .42); x.lineTo(cx + c * R * .9, cy + s * R * .9); x.stroke();
    };
  }

  // The Porsche's five round dials: the rev counter in the middle, speed to its left, a small display to its right.
  fiveDials(x, car, mph, gear, text) {
    x.textAlign = 'center'; x.textBaseline = 'middle'; x.lineCap = 'butt'; const { redline } = car.spec, face = this.face(x, text);
    const blow = this.boost = (this.boost ?? 0) + (Math.min(1, Math.max(0, (car.rpm - 1400) / 1500)) * (car.throttle ?? 0) - (this.boost ?? 0)) * .2; if (!this.anew(x, car.rpm, mph, gear, blow * 5e3)) return;
    face(88, 243, 88, 4, .5, i => i % 2 ? '' : 120 + i * 40, 1, 2, .22); text('OIL °F', 15, 88, 306, '#9aa0a6');
    face(935, 243, 88, 4, .82, i => ['0', '', '½', '', '1'][i], 1, 2, .24); text('FUEL', 15, 935, 306, '#9aa0a6');
    face(263, 199, 114, 11, mph / 220, i => i % 2 ? '' : i * 20, 1, 2, .15); text('mph', 19, 263, 199, '#9aa0a6');
    x.fillStyle = '#08090b'; x.beginPath(); x.arc(761, 199, 114, 0, 7); x.fill(); text('SPORT PLUS', 19, 761, 128, '#f2c21a'); text((blow * 22.5).toFixed(1), 46, 761, 176); text('psi boost', 17, 761, 210, '#9aa0a6'); x.fillStyle = '#22262b'; x.fillRect(695, 234, 132, 12); x.fillStyle = '#f2c21a'; x.fillRect(695, 234, 132 * blow, 12); text('PDK ' + gear, 22, 761, 270);
    face(513, 140, 140, 9, car.rpm / 9000, i => i, redline / 9000, 5, .17); text(mph, 58, 513, 140); text('mph', 16, 513, 176, '#9aa0a6'); text(gear, 44, 513, 222, '#f2c21a'); text('GT2 RS', 14, 513, 255, '#9aa0a6');
  }

  // The 400R's: rev counter and speedometer in front of the driver with two small ones, and three more over the middle of the dash.
  skylineDials(x, car, mph, gear, text) {
    x.textAlign = 'center'; x.textBaseline = 'middle'; x.lineCap = 'butt'; const { redline } = car.spec, face = this.face(x, text), gas = car.throttle ?? 0, ease = (k, v) => this[k] = (this[k] ?? 0) + (v - (this[k] ?? 0)) * .15;
    const blow = ease('boost', Math.min(1, Math.max(0, (car.rpm - 2200) / 1800)) * gas), front = ease('split', Math.min(1, gas * .3 + (car.slideSound ?? 0) * .7)); if (!this.anew(x, car.rpm, mph, gear, blow * 5e3, front * 5e3)) return;
    face(882, 208, 146, 11, car.rpm / 11000, i => i, redline / 11000, 5, .15); text('x1000 rpm', 16, 882, 166, '#9aa0a6'); x.fillStyle = '#1b0d05'; x.fillRect(846, 260, 72, 54); text(gear, 44, 882, 289, '#ff9a3c'); // a little smaller than its hole, whose lower right corner is out of sight
    face(1229, 212, 159, 10, mph / 200, i => i * 20, 1, 4, .13); text('mph', 20, 1229, 166, '#9aa0a6'); x.fillStyle = '#1b0d05'; x.fillRect(1184, 272, 90, 46); text(mph, 38, 1229, 297, '#ff9a3c');
    face(674, 285, 73, 2, .45, i => ['C', '', 'H'][i], .92, 2, .24); text('TEMP', 14, 674, 336, '#9aa0a6'); face(1448, 285, 73, 2, .8, i => ['E', '', 'F'][i], 1, 2, .24); text('FUEL', 14, 1448, 336, '#9aa0a6');
    face(79, 147, 76, 5, front, i => i * 10, 1, 2, .22); text('FRONT', 14, 79, 192, '#9aa0a6'); text('TORQUE', 14, 79, 208, '#9aa0a6'); face(272, 147, 76, 4, .15 + blow * .75, i => i * 5, 1, 5, .22); text('BOOST', 14, 272, 194, '#9aa0a6'); text('psi', 13, 272, 210, '#9aa0a6'); face(464, 147, 76, 4, .5, i => 100 + i * 50, .9, 2, .2); text('OIL °F', 14, 464, 196, '#9aa0a6');
  }

  // The RX-7's white VeilSide dials: rev counter, speed to its right, and boost, water and fuel to its left.
  veilDials(x, car, mph, gear, text) {
    x.textAlign = 'center'; x.textBaseline = 'middle'; const { redline } = car.spec, gas = car.throttle ?? 0, INK = '#26282b', A = Math.PI * .75, B = Math.PI * 2.25;
    const blow = this.boost = (this.boost ?? 0) + (Math.min(1, Math.max(0, (car.rpm - 2600) / 2200)) * gas - (this.boost ?? 0)) * .12; if (!this.anew(x, car.rpm, mph, gear, blow * 5e3)) return;
    const dial = (cx, cy, R, n, value, label, hot, fine, big, name) => {
      const at = k => A + (B - A) * k, g = x.createRadialGradient(cx, cy, R * .1, cx, cy, R); g.addColorStop(0, '#e9e8e4'); g.addColorStop(.8, '#d2d1cd'); g.addColorStop(1, '#a5a4a1'); x.fillStyle = g; x.beginPath(); x.arc(cx, cy, R, 0, 7); x.fill();
      if (hot < 1) { x.lineWidth = R * .13; x.strokeStyle = '#d0201c'; x.beginPath(); x.arc(cx, cy, R * .88, at(hot), B); x.stroke(); }
      for (let i = 0; i <= n * fine; i++) { const t = at(i / n / fine), c = Math.cos(t), s = Math.sin(t), long = i % fine ? .88 : .82; x.lineWidth = Math.max(2, R * (i % fine ? .01 : .02)); x.strokeStyle = INK; x.beginPath(); x.moveTo(cx + c * R * long, cy + s * R * long); x.lineTo(cx + c * R * .94, cy + s * R * .94); x.stroke(); if (!(i % fine)) text(label(i / fine), R * big, cx + c * R * .65, cy + s * R * .65, INK, 'italic 700'); }
      if (name) text(name, R * .17, cx, cy + R * .62, INK, 700); return () => {
        const t = at(Math.max(0, Math.min(1, value))), c = Math.cos(t), s = Math.sin(t), w = R * .022; x.fillStyle = '#c8140f'; x.beginPath(); x.moveTo(cx - c * R * .2 - s * w, cy - s * R * .2 + c * w); x.lineTo(cx + c * R * .86, cy + s * R * .86); x.lineTo(cx - c * R * .2 + s * w, cy - s * R * .2 - c * w); x.fill(); x.fillStyle = '#17181a'; x.beginPath(); x.arc(cx, cy, R * .09, 0, 7); x.fill(); };
    };
    const lcd = (cx, cy, w, h, s, px) => { x.fillStyle = '#1c0505'; x.fillRect(cx - w / 2, cy - h / 2, w, h); text(s, px, cx, cy + 2, '#ff4a34', 700); };
    const revs = dial(799, 280, 280, 10, car.rpm / 10000, i => i, redline / 10000, 5, .16, ''); text('x1000 r/min', 22, 799, 200, INK, 700); text('VeilSide', 32, 799, 370, INK, 'italic 700'); lcd(799, 452, 116, 92, gear, 80); revs();
    const pace = dial(1311, 352, 227, 11, mph / 220, i => i % 2 ? '' : i * 20, 1, 4, .15, ''); text('mph', 24, 1311, 285, INK, 700); lcd(1311, 420, 140, 62, mph, 56); pace(); // above the hole the old odometer sat in
    dial(371, 234, 103, 4, .1 + blow * .8, i => i * 5, 1, 5, .26, 'PSI')(); dial(378, 543, 103, 2, .46, i => ['C', '', 'H'][i], .9, 4, .28, 'WATER')(); dial(108, 407, 108, 2, .8, i => ['E', '', 'F'][i], 1, 4, .28, 'FUEL')();
  }

  // The Camaro's digital race dash: shift lights over a rev bar, the gear in the middle, speed and revs beside it, and the engine's health at the ends.
  raceDash(x, car, mph, gear, text) {
    x.textBaseline = 'middle'; x.textAlign = 'center'; const { redline } = car.spec, L = 60, W = 1416, MAX = 8000, { lit, flash } = shiftLights(car.rpm, redline), now = performance.now() / 1000, on = flash ? now % .12 < .07 ? 10 : 0 : lit, ease = (k, v) => this[k] = (this[k] ?? v) + (v - (this[k] ?? v)) * .04;
    const oil = Math.round(ease('oil', 22 + 58 * Math.min(1, car.rpm / 5000))), water = Math.round(ease('water', 196 + 18 * (car.throttle ?? 0))), hot = Math.round(ease('hot', 228 + 14 * Math.min(1, car.rpm / 7000))); if (!this.anew(x, car.rpm, mph, gear, on, oil, water, hot)) return;
    for (let i = 0; i < 10; i++) { x.fillStyle = i < on ? i < 4 ? '#19e04a' : i < 8 ? '#ffc400' : '#ff2415' : '#15181b'; x.beginPath(); x.roundRect(L + i * W / 10 + 5, 14, W / 10 - 10, 34, 8); x.fill(); }
    const at = v => L + W * v / MAX; x.fillStyle = '#14171a'; x.fillRect(L, 64, W, 74); x.fillStyle = '#4a0d0a'; x.fillRect(at(redline), 64, L + W - at(redline), 74);
    const end = at(Math.min(MAX, car.rpm)), g = x.createLinearGradient(L, 0, L + W, 0); g.addColorStop(0, '#0f8f3a'); g.addColorStop(.6, '#25d35a'); g.addColorStop(.78, '#f4c20d'); g.addColorStop(.875, '#ff2d1a'); x.fillStyle = g; x.fillRect(L, 64, end - L, 74); x.fillStyle = '#fff'; x.fillRect(end - 4, 60, 7, 82);
    for (let i = 0; i <= 16; i++) { x.fillStyle = '#050608'; x.fillRect(at(i * 500) - 1.5, i % 2 ? 112 : 64, 3, i % 2 ? 26 : 74); if (!(i % 2)) text(i / 2, 34, at(i * 500), 162, i * 500 >= redline ? '#ff5a48' : '#cfd3d6', 700); }
    x.strokeStyle = '#2a2f34'; x.lineWidth = 3; x.beginPath(); x.roundRect(642, 192, 252, 288, 16); x.stroke(); geared(text, gear, 768, 346, 250, 800);
    text(mph, 170, 468, 312, '#ffffff', 700); text('MPH', 32, 468, 432, '#8d949a', 700); text(Math.round(car.rpm / 10) * 10, 112, 1068, 322, '#ffffff', 700); text('RPM', 32, 1068, 432, '#8d949a', 700);
    const box = (cx, cy, name, value, bad) => { x.fillStyle = bad ? '#5a0f0a' : '#101316'; x.beginPath(); x.roundRect(cx - 112, cy - 64, 224, 128, 12); x.fill(); text(name, 26, cx, cy - 36, '#8d949a', 700); text(value, 62, cx, cy + 18, '#7fe3ff', 700); };
    box(172, 262, 'WATER °F', water); box(172, 404, 'OIL °F', hot); box(1364, 262, 'OIL PSI', oil); box(1364, 404, 'FUEL PSI', 74);
  }

  // The Mustang's wide display on its track page: a rev band that climbs and then runs level towards the red, speed, gear and boost under it.
  trackDash(x, car, mph, gear, text) {
    x.textBaseline = 'middle'; x.textAlign = 'center'; const { redline } = car.spec, MAX = 8000, now = performance.now() / 1000, { flash } = shiftLights(car.rpm, redline), ease = (k, v, s = .06) => this[k] = (this[k] ?? v) + (v - (this[k] ?? v)) * s;
    const psi = ease('boost', 12 * (car.throttle ?? 0) * Math.min(1, car.rpm / 3500), .15), hot = Math.round(ease('hot', 208 + 22 * Math.min(1, car.rpm / 7000), .02)), water = Math.round(ease('water', 192 + 14 * (car.throttle ?? 0), .02)), red = flash && now % .12 < .06; if (!this.anew(x, car.rpm, mph, gear, psi * 25, hot, water, red ? 1 : 0)) return;
    const bg = x.createLinearGradient(0, 0, 0, 624); bg.addColorStop(0, '#04070d'); bg.addColorStop(1, '#0b1626'); x.fillStyle = bg; x.fillRect(0, 0, 1536, 624);
    const L = 70, R = 1466, top = u => 78 + 92 * Math.max(0, 1 - u / .42) ** 1.7, at = v => L + (R - L) * v / MAX, band = (a, b, fill) => { x.fillStyle = fill; x.beginPath(); const n = 40, p = i => (a + (b - a) * i / n) / MAX; for (let i = 0; i <= n; i++) x.lineTo(L + (R - L) * p(i), top(p(i))); for (let i = n; i >= 0; i--) x.lineTo(L + (R - L) * p(i), top(p(i)) + 104); x.fill(); };
    band(0, MAX, '#121c2b'); band(redline - 350, MAX, '#5d0d0d'); const end = Math.min(MAX, Math.max(0, car.rpm)), g = x.createLinearGradient(L, 0, R, 0); g.addColorStop(0, '#1c5fd0'); g.addColorStop(.7, '#49b4ff'); g.addColorStop(.86, '#ffffff'); g.addColorStop(.92, '#ff3a26'); band(0, end, red ? '#ff2415' : g); band(Math.max(0, end - 45), end, '#ffffff');
    for (let i = 0; i <= 16; i++) { const u = i * 500 / MAX; x.fillStyle = '#04070d'; x.fillRect(at(i * 500) - 2, top(u) + (i % 2 ? 66 : 0), 4, i % 2 ? 40 : 106); if (!(i % 2)) text(i / 2, 46, Math.min(R - 12, Math.max(L + 12, at(i * 500))), top(u) + 138, i * 500 >= redline - 400 ? '#ff5a48' : '#d5dde6', 700); }
    geared(text, gear, 768, 408, 250, 700); text(mph, 176, 400, 398, '#ffffff', 700); text('MPH', 34, 400, 506, '#8fa3b8', 700); text(Math.round(car.rpm / 10) * 10, 100, 1136, 370, '#ffffff', 700); text('RPM', 30, 1136, 440, '#8fa3b8', 700);
    x.fillStyle = '#121c2b'; x.beginPath(); x.roundRect(990, 480, 292, 20, 10); x.fill(); x.fillStyle = '#49b4ff'; x.beginPath(); x.roundRect(990, 480, Math.max(20, 292 * psi / 12), 20, 10); x.fill(); text('BOOST  ' + psi.toFixed(1) + ' PSI', 26, 1136, 526, '#8fa3b8', 700);
    text('TRACK', 34, 768, 556, '#49b4ff', 700); const low = (cx, name, v) => { text(name, 24, cx, 480, '#8fa3b8', 700); text(v, 50, cx, 524, '#ffffff', 700); }; low(150, 'OIL °F', hot); low(1404, 'WATER °F', water);
    x.fillStyle = '#1b2c44'; x.fillRect(60, 584, 1416, 3);
  }

  // Puts the body at its height above the ground: as `spec` has it, or `drop` metres lower than the factory did. The wheels stay where they are, the openings around them, the seat and the lamp in the cabin go along.
  stand(spec, drop = spec.drop) { this.spec = spec; const y = -spec.cgHeight - drop, up = y - this.shell.position.y; if (!up) return; this.shell.position.y = y; this.arch.archF.value.x += up; this.arch.archR.value.x += up; this.lamp.y += up; }

  dispose() { // geometry and pictures stay loaded for the next time this car is picked
    this.gone = true; this.doors?.dispose(); this.outfit?.dispose(); this.driver?.dispose(); this.leds.dispose();
    for (const m of Object.values(this.mats)) m.dispose(); this.extras?.forEach(m => m.dispose()); this.owned?.forEach(g => g.dispose()); this.tex?.dispose(); this.screenTex?.dispose(); this.screenSpare?.tex.dispose(); this.light.dispose();
  }
}
