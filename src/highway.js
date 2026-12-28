// Builds the highway around the car as it drives: road, barriers, tunnels, bridges, hills, forest and signs.
// Scenery pieces and photo textures come from src/scenery/kit.bin (built by tools/build_kit.py, credited in CREDITS.md).
import * as T from 'three';
import { G, GLINTS, lit } from './lights.js';
import { read } from './realCar.js';
import { CHUNK, EDGE, GAP, HALF_ROAD, LANES, MEDIAN, noise, RAIL, smooth, STEP_M } from './world.js';
import KIT from './scenery/kit.bin?inline';
import { bytes } from './bytes.js';
const TREES = import.meta.glob('./scenery/trees/*.webp', { eager: true, import: 'default' }), SHAPES = import.meta.glob('./scenery/trees/*.json', { eager: true, import: 'default' });
import ASPHALT from './scenery/road/asphalt.webp';
import ASPHALT_N from './scenery/road/asphalt_n.webp';
import WORN from './scenery/road/worn.webp';
import WORN_N from './scenery/road/worn_n.webp';

import { loadClose } from './closeTrees.js';
import { inView } from './inView.js';
import { many, send } from './many.js';
import { patches, STAND } from './thrift.js';
import { FAR, GROUND, PLANT, rank, ROAD, SEA } from './order.js';

// The road's own pictures, 4096 across. `size` shrinks them for slower graphics cards.
export async function loadKit(size = 4096) {
  const [kit, close, ...road] = await Promise.all([read(KIT), loadClose(), ...Object.entries({ ...Object.fromEntries(Object.entries(TREES).map(([k, v]) => ['3d/' + k.match(/(\w+)\.webp/)[1], v])), asphalt: ASPHALT, asphalt_n: ASPHALT_N, worn: WORN, worn_n: WORN_N }).map(async ([name, file]) => {
    const t = new T.Texture(await createImageBitmap(new Blob([await bytes(file)], { type: 'image/webp' }), { premultiplyAlpha: 'none', colorSpaceConversion: 'none', ...(name.startsWith('3d/') ? {} : { resizeWidth: size, resizeHeight: size, resizeQuality: 'high' }) })); t.flipY = false; return [name, t];
  })]); kit.road = Object.fromEntries(road); kit.close = close; return kit;
}
const REACH = 15, NEAR = 3, WIDE = 380, FAR_CUT = 330, FAR_NEAR = 2300, SNAP = 240, TREE3D = 120, LITE = 50, CLOSE = 36, MOST = 512; // pieces each way, detailed pieces each way, metres
const BAY = 3, ROWS = [0, -5.6, -19.1, -24.7]; // the car park: metres between bays, and where its rows stand
const SIDES = [RAIL + .1, 18, 22, 28, 36, 46, 58, EDGE, 90, 112, 138, 168, 202, 240, 284, 330, WIDE]; // how far from the middle of the road the hills beside it have their corners
const OVER = [0, ...SIDES]; // and on top of a tunnel
const STREETS = { x: 17.5, z: 3142.5, wide: 230, deep: 184 }; // where the city's streets run: one every `wide` metres across the map and every `deep` metres down it
export const LAMP_GAP = 12, BORE = 8.15; // tunnel lights every 12 m; each bore's middle is this far from the centre line
export const canvas = (w, h, draw) => { const c = document.createElement('canvas'); c.width = w; c.height = h; draw(c.getContext('2d'), w, h); return c; };
const _see = new T.Frustum(), _all = new T.Matrix4(), _ball = new T.Sphere();
// Things that never move need their places worked out only once.
export const still = o => { o.updateMatrixWorld(true); o.updateMatrixWorld = () => {}; return o; };
const ORIGIN = { x: 0, y: 0, z: 0 };
export const random = seed => () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };

// Adds code to a standard material. Each entry is [stage, marker, replacement]; "@" in the replacement stands for the marker itself.
// `kind` says how rain and snow treat it (see lights.js).
export function patch(m, key, edits, uniforms = {}, kind) {
  m.onBeforeCompile = s => { Object.assign(s.uniforms, uniforms); for (const [stage, mark, code] of edits) { const k = stage === 'v' ? 'vertexShader' : 'fragmentShader', tag = `#include <${mark}>`; s[k] = s[k].replace(tag, code.replace('@', tag)); } lit(s, kind); };
  m.customProgramCacheKey = () => key; return m;
}

// Light from the rows of lamps on both walls of a tunnel, worked out exactly for every pixel.
// p is across the bore, up, and along; n is the way the surface faces in the same terms.
export const LAMPLIGHT = `
vec3 lampColor(float kind) { return kind > 1.5 ? vec3(1., .62, .27) : vec3(.93, .97, 1.); }
float lamplight(vec3 p, vec3 n) {
  float e = .05, base = floor(p.z / ${LAMP_GAP}.) * ${LAMP_GAP}. + 6.;
  for (int k = -1; k <= 1; k++) for (int s = -1; s <= 1; s += 2) {
    vec3 d = vec3(float(s) * 6.35, 5.35, base + float(k) * ${LAMP_GAP}.) - p; float r = dot(d, d), l = sqrt(r); d /= l;
    e += max(0., dot(n, d) * .85 + .15) * (.3 + .7 * max(0., dot(vec2(-d.x, -d.y), vec2(-.55 * float(s), -.83)))) / (r + .6) * smoothstep(19., 11., l);
  }
  return e;
}`;

// How much sky light the car blocks from the ground beneath it. This is what makes it sit on the road. It ends a hand's width outside the
// body: any further and it looks like a shadow that never moves.
export const carShade = { place: { value: new T.Vector4(0, -999, 0, 0) }, size: { value: new T.Vector4(1, 2.3, .8, 1.4) } }; // middle and heading; half width, half length, half track, half wheelbase
export const UNDER = `
uniform vec4 carPlace, carSize; varying vec3 vWorldAt;
float underCar() {
  vec3 d = vWorldAt - carPlace.xyz; if (abs(d.y) > 2.) return 1.;
  float s = sin(carPlace.w), c = cos(carPlace.w); vec2 p = abs(vec2(d.x * c - d.z * s, d.x * s + d.z * c));
  vec2 q = p - carSize.xy + .6; float body = length(max(q, 0.)) + min(max(q.x, q.y), 0.) - .6; vec2 t = max(abs(p - carSize.zw) - vec2(.12, .1), 0.);
  float open = mix(.13, 1., smoothstep(-.62, .16, body)); open *= mix(.35, 1., smoothstep(0., .2, length(t)));
  return mix(open, 1., smoothstep(.1, 1.4, d.y));
}`;

// The same photograph laid again and again would show; each patch of ground takes its piece from somewhere else, and patches melt into each other.
export const LAID = `
vec4 gLay; float gMelt; void lay(vec2 p) { float k = gNoise(p * .23) * 7., i = floor(k), f = fract(k); gLay = vec4(sin(vec2(3., 7.) * i), sin(vec2(3., 7.) * (i + 1.))); gMelt = smoothstep(.25, .75, f); }
vec3 laid(sampler2D t, vec2 p, vec2 x, vec2 y) { if (gMelt <= 0.) return textureGrad(t, p + gLay.xy, x, y).rgb; vec3 b = textureGrad(t, p + gLay.zw, x, y).rgb; return gMelt >= 1. ? b : mix(textureGrad(t, p + gLay.xy, x, y).rgb, b, gMelt); } // x and y: how fast p changes across the screen, taken by the caller before any choice is made`;

// The last steps of a road surface: shine, ripples, streaks of light on wet asphalt, tunnel lamps and the shade under the car. `across` is the place across the bore.
export const ROAD_END = across => [
  ['f', 'roughnessmap_fragment', 'float roughnessFactor = mix(mix(mix(clamp(roughness * (.62 + .5 * surf.z), .5, 1.) - white * .25, .3, damp), .075, pool), .9, lies);'],
  ['f', 'normal_fragment_maps', `@
    { vec3 a = dFdx(-vViewPosition), b = dFdy(-vViewPosition); vec2 s = dFdx(vRoad.xy), t = dFdy(vRoad.xy); float turn = sign(s.x * t.y - s.y * t.x); normal = normalize(normal + (normalize(a * t.y - b * s.y + 1e-12) * surf.x + normalize(b * s.x - a * t.x + 1e-12) * surf.y) * turn * .75 * (1. - .5 * white)); }
    { normal = normalize(mix(normal, nonPerturbedNormal, .55 * damp + .44 * pool)); float near = smoothstep(45., 4., length(vViewPosition)) * pool * gFall;
      if (near > .01) { vec2 c = vec2(across, along) * 3.2, id = floor(c); float t = fract(gTime * 1.7 + gHash(id)), r = length(fract(c) - .5), w = sin((r - t * .5) * 48.) * smoothstep(.09, .0, abs(r - t * .5)) * (1. - t); vec2 o = (fract(c) - .5) / (r + .01) * w * near * .22; normal = normalize(normal + (viewMatrix * vec4(o.x, 0., o.y, 0.)).xyz); } }`],
  ['f', 'lights_fragment_end', `@
    if (damp > .03) { // lights of other vehicles, drawn out into long streaks by the wet road
      vec3 at = vWorldAt; for (int i = 0; i < ${GLINTS}; i++) { float kind = gGlint[i].w; if (kind * across <= 0. && vRoad.z < 1.5) continue; kind -= sign(kind) * 100.; // the barrier in the middle hides the lamps beyond it
         vec3 d = gGlint[i].xyz - at; float r2 = dot(d, d); if (r2 > 40000.) continue;
        float stray = log(max(d.y, .05) * length(vViewPosition) / (max(cameraPosition.y - at.y, .05) * sqrt(r2))); // 0 where a mirror would show the lamp; keeps the streak from running all the way to your feet
        vec3 l = normalize((viewMatrix * vec4(d / sqrt(r2), 0.)).xyz); vec3 c = kind > 0. ? vec3(1., .95, .86) * kind : vec3(1., .035, .015) * -kind; reflectedLight.directSpecular += c * exp(-1.1 * stray * stray) * BRDF_GGX(l, geometryViewDir, normal, material) * max(dot(normal, l), 0.) * 9. / (r2 + 3.) * (1. - r2 / 40000.) * damp; } }`],
  ['f', 'aomap_fragment', `@\nif (vBore.x > .5) { float e = lamplight(vec3(${across}, 0., along), vec3(0., 1., 0.)); reflectedLight.directDiffuse *= 0.; reflectedLight.indirectDiffuse = diffuseColor.rgb * (lampColor(vBore.x) * (e * 11. + .1) + gDay * vBore.y);
    reflectedLight.directSpecular *= .35; reflectedLight.indirectSpecular = lampColor(vBore.x) * e * .12 + gDay * .7 * vBore.y * .1; }
    { // keep the colour of the light and only dim it: taking away the blue of the sky alone would leave a brown patch
      float o = underCar(); const vec3 Y = vec3(.2126, .7152, .0722); float sunny = dot(reflectedLight.directDiffuse, Y), sky = dot(reflectedLight.indirectDiffuse, Y), k = (sunny * mix(o, 1., .35) + sky * o) / max(sunny + sky, 1e-5);
      reflectedLight.directDiffuse *= k; reflectedLight.indirectDiffuse *= k; reflectedLight.directSpecular *= o; reflectedLight.indirectSpecular *= o; reflectedLight.directDiffuse += gUnder; }`],
  // How much of its surroundings the wet road mirrors here. post.js reads it from the picture's alpha and draws the reflection.
  ['f', 'opaque_fragment', '@\n{ float face = max(dot(normalize(vViewPosition), nonPerturbedNormal), 0.); gl_FragColor.a = 1. - damp * (.04 + .96 * pow(1. - face, 5.)) * mix(.42, 1., pool) * (1. - lies) * (1. - white * .4); }'],
];

// City ground, seen from above: streets with lines, kerbs and pavements; between them paving, parks and parking. Needs vMap, vP, seen, wide and g; gives `block`.
export const BLOCKS = `vec2 s = vec2(mod(vMap.x + ${(STREETS.x + STREETS.wide / 2).toFixed(1)}, ${STREETS.wide}.) - ${(STREETS.wide / 2).toFixed(1)}, mod(vMap.y - ${(STREETS.z - STREETS.deep / 2).toFixed(1)}, ${STREETS.deep}.) - ${(STREETS.deep / 2).toFixed(1)}), a = abs(s); bool ns = a.x < a.y; float d = min(a.x, a.y), run = ns ? vMap.y : vMap.x, off = max(a.x, a.y), f = fwidth(ns ? vMap.x : vMap.y) + fwidth(run) * .15 + .004;
          #define EDGE(x) smoothstep(-f, f, x)
          #define MARK(x, w) clamp((w * .5 - abs(x)) / f + .5, 0., 1.) * min(1., w / f)
          vec3 tar = texture2D(street, vP.xz / 4.).rgb * (.8 + .5 * wide.g), pave = texture2D(street, vP.zx / 5.).rgb * vec3(1.75, 1.72, 1.65); vec2 tile = abs(fract(vMap / 1.2) - .5); pave *= .85 - .25 * smoothstep(.47, .495, max(tile.x, tile.y)) * smoothstep(60., 20., seen);
          vec3 road = tar * .3; float open = step(11., off); road = mix(road, vec3(.62), (MARK(d, .14) * step(fract(run / 10.), .5) + MARK(d - 6.5, .14)) * open); road = mix(road, vec3(.62), step(fract(d / .9), .5) * step(d, 6.) * step(abs(off - 12.5), 1.5) * .9);
          vec2 lot = floor((vMap - vec2(${(-STREETS.x).toFixed(1)}, ${STREETS.z.toFixed(1)}) - 10.) / 46.); float h = gHash(lot + 3.7); vec3 bays = tar * .36; vec2 q = vec2(vMap.x, mod(vMap.y, 17.)); bays = mix(bays, vec3(.6), (MARK(fract(q.x / 2.8) * 2.8 - 1.4, .11) * step(q.y, 10.6) + MARK(q.y - 5.3, .11)) * .85);
          vec3 yard = h < .3 ? g * 1.05 : h < .62 ? pave * vec3(.62, .6, .57) * (.8 + .3 * gHash(lot)) : bays;
          vec3 block = mix(road, vec3(.42, .42, .4) * (.7 + .6 * pave.g), EDGE(d - 7.)); block = mix(block, pave * .62, EDGE(d - 7.3)); block = mix(block, yard, EDGE(d - 10.5));`;
export const tex = (c, srgb = true) => { const t = c.isTexture ? c : new T.CanvasTexture(c); t.wrapS = t.wrapT = T.RepeatWrapping; t.anisotropy = 16; if (srgb) t.colorSpace = T.SRGBColorSpace; t.needsUpdate = true; return t; };

export class Highway {
  constructor(scene, world, kit, env) {
    Object.assign(this, { scene, world, kit, chunks: new Map(), queue: [], shadows: true, pic: (n, srgb) => tex(kit.road[n] ?? kit.textures[kit.names[n]], srgb) });
    this.materials(env); this.pieces(); this.root = new T.Group(); scene.add(this.root);
    this.far(); this.rest();
  }

  materials(env) {
    const std = o => new T.MeshStandardMaterial({ envMap: env, envMapIntensity: 1, ...o }), pic = this.pic, u = v => ({ value: v });
    // Hills: grass, forest floor, trees from above and rock, chosen by steepness, distance and what grows there.
    const landU = { grass: u(pic('grass')), floorT: u(pic('floor')), rock: u(pic('rock')), rockN: u(pic('rock_n', false)), grassN: u(pic('grass_n', false)), canopy: u(pic('canopy')), street: u(pic('asphalt')) };
    const land = (key, extra) => patch(std({ roughness: 1, side: T.DoubleSide }), key, [
      ['v', 'common', '@\nattribute vec3 mask; varying vec3 vMask, vP, vN; varying vec2 vMap;'], ['v', 'begin_vertex', '@\nvMask = mask; vMap = (modelMatrix * vec4(position, 1.)).xz; vP = position; vN = normal;'],
      ['f', 'common', `@\nvarying vec3 vMask, vP, vN; uniform sampler2D grass, floorT, rock, rockN, grassN, canopy, street; varying vec2 vMap; vec3 triW, crown; float rockK, grassK, woodK;
      // Tree tops seen from afar: a dome for every tree. xy is which way it leans, z how high, w a number of its own.
      vec4 crowns(vec2 p) { vec2 i = floor(p), f = fract(p), at = vec2(0.); float best = 9., id = 0.; for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) { vec2 g = vec2(float(a), float(b)), c = i + g; float h = gHash(c), k = gHash(c + 71.3); vec2 o = f - g - .5 - (vec2(h, k) - .5) * .98; float r = .5 + .75 * fract(h * 7.3 + k), d = dot(o, o) / (r * r); if (d < best) { best = d; at = o / r; id = k; } } return vec4(at, max(0., 1. - best), id); }
      vec3 tri(sampler2D t, float s) { return texture2D(t, vP.zy / s).rgb * triW.x + texture2D(t, vP.xz / s).rgb * triW.y + texture2D(t, vP.xy / s).rgb * triW.z; }`],
      ['f', 'map_fragment', `${extra}
        vec3 N = normalize(vN); triW = pow(abs(N), vec3(5.)); triW /= triW.x + triW.y + triW.z; float seen = length(vViewPosition);
        vec3 wide = texture2D(grass, vP.xz / 60.).rgb, g = mix(texture2D(grass, vP.zx / 2.6).rgb, texture2D(grass, vP.xz / 3.7 + .31).rgb, smoothstep(.35, .65, gNoise(vP.xz * .37))); float patchy = wide.g * 2.4;
        g = mix(g, wide, smoothstep(40., 260., seen) * .7) * vec3(.38, .57, .42) * (.6 + .45 * patchy);
        vec3 under = mix(texture2D(floorT, vP.xz / 3.2).rgb, texture2D(floorT, vP.zx / 4.7 + .4).rgb, smoothstep(.35, .65, gNoise(vP.zx * .29))) * vec3(.42, .45, .3); float leafy = texture2D(canopy, vP.xz / 80. + .37).g;
        float far_ = smoothstep(120., 420., seen), stand = gNoise(vMap / 130.) * .6 + gNoise(vMap / 41.) * .4; vec4 top = vec4(0., 0., .5, .5); float fine = smoothstep(.95, .25, fwidth(vMap.x / 7.5) + fwidth(vMap.y / 7.5)) * step(100., seen); if (fine > .01) top = mix(top, crowns(vMap * mat2(.829, .559, -.559, .829) / 8.5 + 2.6 * vec2(gNoise(vMap / 19.), gNoise(vMap / 19. + 40.)) + 1.1 * vec2(gNoise(vMap / 6.1 + 9.), gNoise(vMap / 6.1 + 77.))), fine); crown = vec3(top.xy, 0.) * fine;
        vec3 above = mix(vec3(.013, .027, .011), vec3(.036, .056, .017), clamp(stand * .9 + (top.w - .5) * .7 * fine + leafy * .3, 0., 1.)) * mix(1., .4 + 1. * sqrt(top.z), fine) * 1.25;
        float tall = vP.y + (gNoise(vMap / 90.) - .5) * 90. + (gNoise(vMap / 23.) - .5) * 30.; g = mix(g, g * vec3(1.02, .74, .72), far_);
        vec3 wood = mix(under, above, smoothstep(160., 380., seen)); float woody = smoothstep(.35, .65, vMask.x + (patchy - .8) * .3 + far_ * (.22 + (stand - .5) * .5)) * (1. - smoothstep(640., 760., tall)); vec3 c = mix(g, wood, woody);
        rockK = smoothstep(.3, .48, 1. - abs(N.y) + (patchy - .8) * .25); if (vMask.z > .5) rockK = 1.;
        if (rockK > .01) c = mix(c, mix(mix(tri(rock, 14.), tri(rock, 53.), .35 + smoothstep(100., 700., seen) * .4) * vec3(.4, .41, .41), g * 1.1, smoothstep(.62, .85, N.y + (patchy - .8) * .4) * .8), rockK); { float snowy = smoothstep(790., 930., tall) * smoothstep(.5, .8, N.y); c = mix(c, vec3(.62, .66, .72), snowy); woodK = woody * far_ * (1. - rockK) * (1. - snowy); } grassK = (1. - rockK) * smoothstep(60., 20., seen);
        float built = smoothstep(.4, .6, vMask.y);
        if (built > .01) { // city blocks: streets with lines, kerbs and pavements; between them paving, parks and parking
          ${BLOCKS} c = mix(c, block, built); rockK *= 1. - built; grassK *= 1. - built; }
        diffuseColor.rgb *= c;`],
      ['f', 'normal_fragment_begin', 'vec3 normal = normalize(vNormal); vec3 nonPerturbedNormal = normal;'], ['f', 'aomap_fragment', '@\nreflectedLight.directSpecular *= 0.; reflectedLight.indirectSpecular *= 0.;'],
      ['f', 'normal_fragment_maps', '@\nif (woodK > .01) normal = normalize(normal + (viewMatrix * vec4(crown.x, 0., crown.y, 0.)).xyz * woodK * .6);\nif (grassK > .01) { vec2 n = texture2D(grassN, vP.zx / 2.6).xy * 2. - 1.; normal = normalize(normal + (viewMatrix * vec4(n.y, 0., n.x, 0.)).xyz * grassK * .8); }\nif (rockK > .01 && seen < 700.) { vec3 t = tri(rockN, 14.) * 2. - 1.; normal = normalize(normal + normalize(vec3(viewMatrix * vec4(1., 0., 0., 0.))) * t.x * rockK + normalize(vec3(viewMatrix * vec4(0., 1., 0., 0.))) * t.y * rockK); }'],
    ], { ...landU, eye: this.eye = u(new T.Vector3()) }, 'out');
    this.land = rank(land('land', ''), GROUND); this.farLand = rank(land('farland', `if (vMask.z < ${FAR_CUT}. && distance(vP.xz, eye.xz) < ${FAR_NEAR}.) discard;`.replace('vMask.z', 'vMask.z * 1000.')), FAR);
    // The far mesh uses mask.z for its distance to the road, so rock there comes from steepness alone.
    const compile = this.farLand.onBeforeCompile; this.farLand.onBeforeCompile = s => { compile(s); s.fragmentShader = s.fragmentShader.replace('if (vMask.z > .5) rockK = 1.;', '').replace('uniform sampler2D grass', 'uniform vec3 eye; uniform sampler2D grass'); };

    // Road surface. Lines are drawn from real distances, so they stay sharp at any range.
    const ao = pic('asphalt'), an = pic('asphalt_n', false);
    // The same photograph laid again and again would show (see LAID).
    const paint = `
      float across = vRoad.x, along = vRoad.y, side = abs(across), fx = fwidth(across) + .003, blur = smoothstep(30., 200., length(vViewPosition));
      vec2 here = vec2(across, along); lay(here); vec2 hx = dFdx(here), hy = dFdy(here); float tired = smoothstep(.5, .72, gNoise(here * vec2(.09, .021) + 7.) + .22 * (gNoise(here * .8) - .5)); /* new or worn: where it is all the one, the other is not even looked up */ vec3 sharp = laid(asphaltT, here / 4., hx / 4., hy / 4.), old = tired > 0. ? laid(wornT, here / 3., hx / 3., hy / 3.) * vec3(2.05, 2.02, 2.15) : vec3(0.), wide = texture2D(asphaltT, here.yx / 48.).rgb;
      vec3 base = mix(mix(sharp, old, tired), wide, .22 + .35 * blur) * vec3(.352, .35, .342);
      surf = mix(tired < 1. ? laid(asphaltN, here / 4., hx / 4., hy / 4.) : vec3(0.), tired > 0. ? laid(wornN, here / 3., hx / 3., hy / 3.) : vec3(0.), tired); surf.xy = (surf.xy * 2. - 1.) * (1. - .85 * blur);
      { // repairs: rectangles cut out and filled with newer, darker asphalt, their edges sealed with tar; and the joints between paving passes
        float strip = floor((across + 40.) / 3.6), cell = floor(along / 56.); vec2 id = vec2(strip, cell); float h = gHash(id + .7); vec2 q = vec2(fract((across + 40.) / 3.6) * 3.6 - 1.8, along - (cell + .5) * 56. + (gHash(id + 9.) - .5) * 22.), size = vec2(.75 + .75 * gHash(id + 4.), 1.5 + 13. * gHash(id + 2.));
        vec2 e = size - abs(q); float in_ = min(e.x, e.y) + (gNoise(here * 5.) - .5) * .03, px = fwidth(in_) + .004, cut = smoothstep(-px, px, in_) * step(h, .17), seam = smoothstep(.035 + px, .02, abs(in_)) * step(h, .17);
        base = mix(base, sharp * vec3(.2, .2, .205), cut * .8); base *= 1. - .6 * seam; float joint = min(abs(side - 5.12), abs(side - 8.72)) + (gNoise(vec2(along * 1.7, side)) - .5) * .05; base *= 1. - .42 * smoothstep(.02 + fx, .006, joint) * smoothstep(.35, .55, gNoise(vec2(along * .05, 3.))) * min(1., .03 / fx); }
      float lane = min(min(abs(side - ${LANES[0]}), abs(side - ${LANES[1]})), abs(side - ${LANES[2]})); if (vRoad.z > .5) base *= 1. - .13 * smoothstep(.45, .1, abs(lane - .82)) - .1 * smoothstep(.42, 0., lane) * gNoise(vec2(across * 3., along * .25)); // tyres polish it, engines drip on it
      float worn = sharp.g * .7 + .3 * gNoise(here * 2.3), dash = step(fract(along / 24.), .3334);
      #define LINE(at, w) clamp((w * .5 - abs(side - at)) / fx + .5, 0., 1.) * min(1., w / fx)
      float cross = step(1.5, vRoad.z); float white = LINE(1.35, .2) * (1. - cross * step(.5, fract(along / 4.))) + LINE(12.25, .2) + (LINE(5., .15) + LINE(8.6, .15)) * dash; white = clamp(white, 0., 1.) * smoothstep(.12, .42, worn + .12);
      white *= step(.5, vRoad.z);
      if (vRoad.z < .5) { // the car park: rows of bays, and arrows for the way round
        vec2 p = vec2(across - 140., along); float fz = fwidth(along) + .003, bays = 0.;
        #define BAR(d, w, f) clamp((w * .5 - abs(d)) / f + .5, 0., 1.) * min(1., w / f)
        ${ROWS.map(r => `bays = max(bays, BAR(fract(p.x / ${BAY}. + .5) * ${BAY}. - ${BAY}. * .5 + (fract(p.x / ${BAY}. + .5) < .5 ? 1. : -1.) * ${BAY / 2}, .11, fx) * step(abs(p.y - ${r.toFixed(1)}), 2.7) * step(abs(p.x), ${(BAY * 6.5 + .1).toFixed(2)}));`).join('\n        ')}
        for (float r = -2.8; r > -24.; r -= 19.1) bays = max(bays, BAR(p.y - r, .11, fz) * step(abs(p.x), ${(BAY * 6.5 + .06).toFixed(2)}));
        bays = max(bays, max(BAR(fract(p.y / ${BAY}. + .5) * ${BAY}. - ${BAY}. * .5 + (fract(p.y / ${BAY}. + .5) < .5 ? 1. : -1.) * ${BAY / 2}, .11, fz) * step(abs(p.x - 58.), 2.7), BAR(p.x - 60.75, .11, fx)) * step(abs(p.y), 31.6));
        { vec2 a = vec2(mod(p.x + 6.5, 13.) - 6.5, p.y + 12.3); float on = step(abs(p.x), 19.6); float shaft = step(abs(a.y), .08) * step(abs(a.x + .5), 1.); float tip = step(abs(a.y), (1.3 - a.x) * .38) * step(.5, a.x) * step(a.x, 1.3); bays = max(bays, max(shaft, tip) * on); }
        white = bays * smoothstep(.1, .4, worn + .1); }
      base = mix(base, vec3(.72, .72, .69), white * .92);
      // Wet: darker, with standing water in the hollows and wheel tracks. Snow: packed away where cars drive.
      float open = vBore.x > .5 ? smoothstep(.03, .4, vBore.y) : 1., damp = gAir.y * open, track = smoothstep(.42, .1, abs(lane - .82)) * step(side, 12.2), hollow = gNoise(vec2(across * .5, along * .11)) * .65 + gNoise(vec2(across, along) * .9) * .35;
      float pool = damp * smoothstep(.44, .84, hollow + track * .12); base *= 1. - .5 * damp;
      float drift = gNoise(vec2(across * 1.3, along * .35)), lies = gAir.z * open * clamp(1.04 - track * (.75 + .3 * drift) - .3 * smoothstep(12., 3., side) * drift, 0., 1.); base = mix(base, vec3(.6, .64, .7), lies * .95); pool *= 1. - lies;
      diffuseColor.rgb *= base;`;
    this.road = patch(std({ roughness: .86, side: T.DoubleSide }), 'road', [
      ['v', 'common', '@\nattribute vec3 road; attribute vec2 bore; varying vec3 vRoad, vWorldAt; varying vec2 vBore;'], ['v', 'begin_vertex', '@\nvRoad = road; vBore = bore; vWorldAt = (modelMatrix * vec4(position, 1.)).xyz;'],
      ['f', 'common', `@\nvarying vec3 vRoad; varying vec2 vBore;\n#define UNDER_LATER\n#define BEAMED max(step(0., vRoad.x * gSide), step(1.5, vRoad.z))\n uniform sampler2D asphaltT, asphaltN, wornT, wornN; uniform float gFall; vec3 surf;${LAID}${LAMPLIGHT}${UNDER}`], ['f', 'map_fragment', paint],
      ...ROAD_END(`side - ${BORE}`),
    ], { asphaltT: u(ao), asphaltN: u(an), wornT: u(pic('worn')), wornN: u(pic('worn_n', false)), carPlace: carShade.place, carSize: carShade.size, gFall: this.fall = u(0) }); rank(this.road, ROAD);

    // Tunnel lining: tiled lower walls, bare concrete above.
    this.lining = patch(std({ side: T.DoubleSide, roughness: .6 }), 'lining', [
      ['v', 'common', '@\nattribute vec4 at; attribute vec4 face; varying vec4 vAt, vFace;'], ['v', 'begin_vertex', '@\nvAt = at; vFace = face;'],
      ['f', 'common', `@\nvarying vec4 vAt, vFace; uniform sampler2D concreteT;${LAMPLIGHT}`],
      ['f', 'map_fragment', `float x = vAt.x, h = vAt.y, z = vAt.z, girth = vAt.w; vec3 raw = texture2D(concreteT, vec2(z, girth) / 4.).rgb * vec3(.72, .72, .7) * (.8 + .4 * texture2D(concreteT, vec2(girth, z) / 24.).g);
        vec2 g = vec2(z / 1.5, h / .75), f = abs(fract(g) - .5), w = fwidth(g) + .001; float gap = max(smoothstep(.5 - w.x - .012, .5, f.x), smoothstep(.5 - w.y - .02, .5, f.y)) * exp(-w.x * 6.);
        vec3 tile = vec3(.78, .79, .75) * (.93 + .07 * fract(sin(dot(floor(g + .5), vec2(12.9, 78.2))) * 437.5)) * (1. - gap * .5) * mix(.55, 1., smoothstep(0., 1.4, h)); // grime near the road
        float low = step(h, 3.05) ; vec3 c = mix(raw, tile, low); c = mix(c, vec3(.75, .5, .03), step(abs(h - 3.12), .07)); c = mix(c, vec3(.05), step(h, .28) * .8);
        float ring = abs(fract(z / 12.) - .5) * 12.; c *= 1. - .5 * smoothstep(.06, .0, 6. - ring) * (1. - low); diffuseColor.rgb *= c;`],
      ['f', 'aomap_fragment', `@\n{ float e = lamplight(vec3(x, h, z), vec3(vFace.xy, 0.)); reflectedLight.directDiffuse = gUnder; reflectedLight.directSpecular *= .3; reflectedLight.indirectDiffuse = diffuseColor.rgb * (lampColor(vFace.z) * (e * 8. + .09) + gDay * vFace.w); reflectedLight.indirectSpecular = lampColor(vFace.z) * e * .1 * low; }`],
    ], { concreteT: u(pic('concrete')) });
    this.lining.shadowSide = T.DoubleSide;

    const con = pic('concrete'), cn = pic('concrete_n', false);
    const plain = () => std({ map: con, normalMap: cn, color: 0xc9c9c4, roughness: .95, side: T.DoubleSide }); this.dry = plain(); this.concrete = patch(plain(), 'concrete', [], {}, 'out');
    this.steel = std({ color: 0xaab0b3, metalness: .7, roughness: .42, side: T.DoubleSide });
    this.panel = std({ color: 0xcfe0e4, transparent: true, opacity: .32, roughness: .15, metalness: .1, side: T.DoubleSide, forceSinglePass: true, depthWrite: false });
    this.kitMats = Object.fromEntries(Object.entries(this.kit.mats).map(([k, d]) => {
      const m = std({ color: new T.Color(...d.color), metalness: d.metal, roughness: d.rough, side: T.DoubleSide }), t = this.kit.textures; if (d.map !== undefined) m.map = tex(t[d.map]); if (d.bump !== undefined) m.normalMap = tex(t[d.bump], false);
      if (d.glow) m.emissive = new T.Color(...d.glow);
      patch(m, 'kit', [['v', 'common', '@\nattribute float shade; varying float vShade;'], ['v', 'begin_vertex', '@\nvShade = shade;'], ['f', 'common', '@\nvarying float vShade;'], ['f', 'aomap_fragment', '@\nreflectedLight.indirectDiffuse *= mix(.35, 1., vShade); reflectedLight.indirectSpecular *= mix(.35, 1., vShade);']], {}, 'out');
      return [k, m];
    }));
    this.tunnelMats = Object.fromEntries(Object.entries(this.kitMats).map(([k, m]) => { const c = m.clone(); c.envMapIntensity = .12; patch(c, 'kitdry', [['v', 'common', '@\nattribute float shade; varying float vShade;'], ['v', 'begin_vertex', '@\nvShade = shade;'], ['f', 'common', '@\nvarying float vShade;'], ['f', 'aomap_fragment', '@\nreflectedLight.indirectDiffuse *= mix(.35, 1., vShade); reflectedLight.indirectSpecular *= mix(.35, 1., vShade);']]); return [k, c]; }));

    this.closeTo ??= { value: CLOSE };
    // Trees: photographed slices. Light wraps around the whole crown instead of catching the flat cards.
    const TINT = { small0: new T.Color(1.35, 1.12, .62), bush0: new T.Color(.5, .62, .3) }, leafy = (map, far, full, name) => rank(patch(std({ map,  alphaTest: .42, side: T.DoubleSide, roughness: 1, envMapIntensity: .9, alphaToCoverage: true, color: (far ? new T.Color(.68, .71, .58) : full ? new T.Color(1.02, 1, 1.12) : new T.Color(.9, .92, .84)).multiply(full?.close ? name === 'small0' ? new T.Color(1.02, .92, .66) : new T.Color(.98, 1.04, .94) : TINT[name] ?? new T.Color(1, 1, 1)) }), far ? 'treefar' : full?.close ? 'treeclose' : full ? 'tree3d' : 'tree', [
      ...(far ? [['v', 'begin_vertex', '@\n{ vec3 c = (modelMatrix * instanceMatrix * vec4(0., 0., 0., 1.)).xyz; vec2 d = normalize(cameraPosition.xz - c.xz); mat3 im = mat3(instanceMatrix); float s2 = dot(im[0], im[0]); transformed.xz = (transpose(im) * vec3(d.y, 0., -d.x)).xz * position.x / sqrt(s2); }']] : []),
      // Near the car every tree is a real 3D one; further off the flat pictures take over, one pixel at a time.
      ...(far ? [] : [['v', 'common', '@\nuniform vec3 eye; varying float vAway;' + (full ? 'uniform float gTime, closeTo; attribute float deep; varying float vDeep, vNear;' : '')], ['f', 'common', '@\nvarying float vAway;' + (full ? 'varying float vNear; uniform sampler2D leafN; uniform vec2 bark; varying float vDeep;' : '')],
        ['v', 'begin_vertex', `@\n{ vec2 c = (modelMatrix * instanceMatrix * vec4(0., 0., 0., 1.)).xz; float d_ = distance(c, eye.xz); ${full?.close ? 'vNear = 1.; vAway = closeTo > 0. ? smoothstep(closeTo * .8, closeTo, d_) : 1.;' : full ? `vAway = smoothstep(${TREE3D - 14}., ${TREE3D}., d_);` : `vAway = smoothstep(${TREE3D - 28}., ${TREE3D - 14}., d_);`} transformed *= vAway ${full ? '>= 1.' : '<= 0.'} ? 0. : 1.; ${full && !full.close ? 'vNear = closeTo > 0. ? smoothstep(closeTo * .6, closeTo * .8, d_) : 1.; transformed *= vNear <= 0. ? 0. : 1.;' : ''} ${full ? 'vDeep = deep; transformed.xz += vec2(sin(gTime * 1.1 + c.x), cos(gTime * .8 + c.y)) * .003 * position.y; transformed.y += sin(gTime * 1.7 + position.x * 2. + position.z * 3. + c.x) * .012 * length(position.xz);' : ''} }`],
        ['f', 'map_fragment', `float dots = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))); if ((dots < vAway) == ${!!full}${full ? ' || dots >= vNear' : ''}) discard;\n@` + (full ? '\nbool isBark = vMapUv.x < bark.x && vMapUv.y > bark.y; diffuseColor.rgb *= isBark ? vec3(1.55, 1.3, 1.02) : vec3(1.);' : '')]]),
      ['f', 'normal_fragment_begin', `vec3 normal = normalize(vNormal); vec3 nonPerturbedNormal = normal;
        ${full ? `if (!isBark) { vec3 px = dFdx(-vViewPosition), py = dFdy(-vViewPosition); vec2 ux = dFdx(vMapUv), uy = dFdy(vMapUv); float s = sign(ux.x * uy.y - ux.y * uy.x); vec3 r = normalize((px * uy.y - py * ux.y) * s + 1e-9), d = normalize((py * ux.x - px * uy.x) * s + 1e-9); vec2 l = texture2D(leafN, vMapUv).xy * 2. - 1.;
          normal = normalize(mix(normal, r * l.x - d * l.y + normalize(cross(px, py) + 1e-12) * sqrt(max(0., 1. - dot(l, l))), .6)); }` : ''}`],
      // Needles let light through: against the sun a tree glows at its edges and never goes black. Deep in the crown less light gets in.
      ['f', 'aomap_fragment', `@\nreflectedLight.directSpecular *= 0.; reflectedLight.indirectSpecular *= 0.;
        { ${full ? 'float open_ = vDeep; bool leaf = !isBark;' : 'float open_ = 1.; bool leaf = true;'} vec3 L = directLight.direction, tint = BRDF_Lambert(material.diffuseContribution) * vec3(1.25, 1.2, .72);
          if (leaf) reflectedLight.directDiffuse += directLight.color * tint * (.55 * max(0., -dot(L, normal)) + .35 * (1. - abs(dot(L, normal))) + 2.2 * pow(max(0., -dot(L, geometryViewDir)), 5.)) * open_;
          reflectedLight.directDiffuse *= mix(.55, 1., open_); reflectedLight.indirectDiffuse *= mix(.4, 1., open_) * ${full ? '(leaf ? 1.7 : 1.5)' : '1.35'}; }`],
      ['f', 'alphatest_fragment', '{ vec2 px = vMapUv * vec2(textureSize(map, 0)); float mip = max(0., .5 * log2(max(dot(dFdx(px), dFdx(px)), dot(dFdy(px), dFdy(px))))); diffuseColor.a *= 1. + mip * ' + (full?.close ? '.2' : full ? '.13' : '.22') + '; }\n@'],
    ], { eye: this.eye, gTime: G.gTime, closeTo: this.closeTo, ...full }, 'tree'), PLANT);
    this.leafy = leafy;
    this.trees = Object.entries(this.kit.trees).map(([name, { tall, wide }]) => {
      const map = pic(name), quad = (list) => { const p = [], n = [], uv = [], ix = []; list.forEach(([a, panel], q) => { for (const [x, y] of [[-1, 0], [1, 0], [1, 1], [-1, 1]]) { const px = Math.sin(a) * x * wide / 2, pz = -Math.cos(a) * x * wide / 2, l = Math.hypot(px, wide * .5 * (.35 + y), pz); if (list.length > 1) p.push(px, y * tall, pz); else p.push(x * wide / 2, y * tall, 0); n.push(px / l, wide * .5 * (.35 + y) / l, pz / l); uv.push((panel + (x + 1) / 2) / 4, 1 - y); } ix.push(...[0, 1, 2, 0, 2, 3].map(k => k + q * 4)); }); const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(p, 3)); g.setAttribute('normal', new T.Float32BufferAttribute(n, 3)); g.setAttribute('uv', new T.Float32BufferAttribute(uv, 2)); g.setIndex(ix); return g; };
      const far = quad([[0, 3]]); far.setAttribute('normal', new T.Float32BufferAttribute([0, .45, 0, 0, .45, 0, 0, .75, 0, 0, .75, 0], 3)); map.wrapS = map.wrapT = T.ClampToEdgeWrapping;
      return { name, tall, near: quad([0, 1, 2].map(k => [k * Math.PI / 3 + Math.PI / 2, k])), far, matNear: leafy(map, false, null, name), matFar: leafy(map, true, null, name), ...(([full, lite]) => ({ full, lite }))(this.tree3d(name, leafy)), close: this.closeUp(name, std) };
    });
  }

  // One batch of every kind of tree, filled with whichever stand near the car.
  tree3d(name, leafy) {
    const d = SHAPES[`./scenery/trees/${name}.json`], g = new T.BufferGeometry(); for (const [k, a, n] of [['position', 'pos', 3], ['normal', 'nor', 3], ['uv', 'uv', 2]]) g.setAttribute(k, new T.Float32BufferAttribute(d[a].flat(), n)); g.setAttribute('deep', new T.Float32BufferAttribute(d.deep ?? d.pos.map(() => 1), 1)); g.setIndex(d.ix);
    const mat = leafy(this.pic('3d/' + name, true), false, { leafN: { value: this.pic('3d/' + name + '_n', false) }, bark: { value: d.bark ? new T.Vector2(d.bark, 1 - d.bark) : new T.Vector2(-1, 2) } }, name);
    // From LITE metres on, a lighter version of the same tree does. Where the finest ones stand close by, it does everywhere else: one change of shape less.
    const light = d.lite && g.clone().setIndex(d.lite), make = g => { const m = new T.InstancedMesh(g, mat, 2600); m.count = 0; m.frustumCulled = false; m.receiveShadow = true; m.instanceMatrix.setUsage(T.DynamicDrawUsage); return m; }; return [make(g), light ? make(light) : null];
  }

  // The version with real twigs, for the trees beside the road: [foliage, trunk], sharing one list of places.
  closeUp(name, std) {
    const { pics, trees } = this.kit.close, d = trees[name]; if (!d) return null; const kind = name === 'small0' ? 'leaf' : 'fir', close = { close: { value: 1 }, leafN: { value: pics[kind + '_twig_n'] }, bark: { value: kind === 'fir' ? new T.Vector2(.135, -1) : new T.Vector2(-1, 2) } };
    const wood = rank(patch(std({ map: pics[kind + '_bark'], normalMap: pics[kind + '_bark_n'], roughness: .95, envMapIntensity: .7, color: kind === 'fir' ? new T.Color(2.3, 2, 1.75) : new T.Color(1.1, 1.05, .95) }), 'trunkclose', [
      ['v', 'common', '@\nuniform vec3 eye; uniform float closeTo, gTime; attribute float deep; varying float vDeep, vAway;'], ['f', 'common', '@\nvarying float vDeep, vAway;'],
      ['v', 'begin_vertex', '@\n{ vec2 c = (modelMatrix * instanceMatrix * vec4(0., 0., 0., 1.)).xz; vDeep = deep; vAway = closeTo > 0. ? smoothstep(closeTo * .8, closeTo, distance(c, eye.xz)) : 1.; transformed *= vAway >= 1. ? 0. : 1.; transformed.xz += vec2(sin(gTime * 1.1 + c.x), cos(gTime * .8 + c.y)) * .003 * position.y; }'],
      ['f', 'map_fragment', 'if (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))) < vAway) discard;\n@'],
      ['f', 'aomap_fragment', '@\nreflectedLight.directDiffuse *= mix(.5, 1., vDeep); reflectedLight.indirectDiffuse *= mix(.45, 1.1, vDeep); reflectedLight.indirectSpecular *= vDeep * .6;']], { eye: this.eye, closeTo: this.closeTo, gTime: G.gTime }, 'tree'), PLANT);
    const list = [[d.leaf, this.leafy(pics[kind + '_twig'], false, close, name)], [d.trunk, wood]].map(([g, mat]) => { const m = new T.InstancedMesh(g, mat, MOST); m.count = 0; m.frustumCulled = false; m.receiveShadow = true; return m; }); list[1].instanceMatrix = list[0].instanceMatrix; list.tall = d.tall; list[0].instanceMatrix.setUsage(T.DynamicDrawUsage); (this.fine ??= []).push(...list); return list;
  }

  plant(pos) {
    const at = this.planted ??= new T.Vector3(1e9, 0, 0); if (Math.hypot(at.x - pos.x, at.z - pos.z) < 8 && this.grown === this.chunks.size) return; at.copy(pos); this.grown = this.chunks.size;
    const ox = Math.round(pos.x / SNAP) * SNAP, oz = Math.round(pos.z / SNAP) * SNAP, n = this.trees.map(() => 0), few = this.trees.map(() => 0), far = (TREE3D + 10) ** 2; for (const t of this.trees) for (const m of [t.full, t.lite, ...(t.close ?? [])]) if (m) { if (!m.parent) this.scene.add(m); m.position.set(ox, 0, oz); m.updateMatrixWorld(); }
    const by = this.trees.map(() => 0), reach = (this.closeTo.value + 10) ** 2 * (this.closeTo.value > 0);
    for (const g of this.chunks.values()) for (const [near, , k] of g.userData.lods) { const s = near.boundingSphere, gx = g.position.x, gz = g.position.z; if (Math.hypot(s.center.x + gx - pos.x, s.center.z + gz - pos.z) > s.radius + TREE3D + 10) continue;
      const a = near.instanceMatrix.array, t = this.trees[k]; for (let i = 0; i < a.length; i += 16) { const x = a[i + 12] + gx, z = a[i + 14] + gz; const d2 = (x - pos.x) ** 2 + (z - pos.z) ** 2, lite = t.lite && (t.close && this.closeTo.value > 0 || d2 > LITE * LITE), count = lite ? few : n, out = (lite ? t.lite : t.full).instanceMatrix.array; if (d2 > far || count[k] >= 2600) continue; if (t.close && d2 < reach && by[k] < MOST) { const c = by[k]++ * 16, v = t.besides ??= new Float32Array(MOST * 16); for (let j = 0; j < 16; j++) v[c + j] = a[i + j]; v[c + 12] = x - ox; v[c + 14] = z - oz; } const o = count[k]++ * 16; for (let j = 0; j < 16; j++) out[o + j] = a[i + j]; out[o + 12] = x - ox; out[o + 14] = z - oz; } }
    this.trees.forEach((t, k) => { for (const [m, c] of [[t.full, n[k]], [t.lite, few[k]]]) if (m) { m.count = c; m.visible = c > 0; send(m.instanceMatrix, c); } t.beside = by[k]; });
  }
  // The finest trees are heavy, so only those this camera can see are drawn at all. Called once a frame, when the camera stands where it will.
  look(camera) {
    _see.setFromProjectionMatrix(_all.multiplyMatrices(camera.projectionMatrix, camera.matrixWorldInverse)); const near = this.closeTo.value, eye = this.eye.value; // the same place the shaders measure from: any other would leave trees that neither version draws
    for (const t of this.trees) {
      if (!t.close) continue; const from = t.besides, [leaf, trunk] = t.close, to = leaf.instanceMatrix.array; let n = 0; for (let i = 0; i < (t.beside ?? 0) * 16 && near > 0; i += 16) {
        const x = from[i + 12] + leaf.position.x, z = from[i + 14] + leaf.position.z, tall = Math.hypot(from[i + 4], from[i + 5], from[i + 6]) * t.close.tall; if ((x - eye.x) ** 2 + (z - eye.z) ** 2 > near * near) continue; _ball.center.set(x, from[i + 13] + tall / 2, z); _ball.radius = tall * .62; if (!inView(_see, _ball)) continue; for (let j = 0; j < 16; j++) to[n + j] = from[i + j]; n += 16; }
      leaf.count = trunk.count = n / 16; leaf.visible = trunk.visible = n > 0; send(leaf.instanceMatrix, n / 16);
    }
  }
  // Runs something, such as drawing a mirror or a reflection, with the plain trees and no blades of grass.
  plainly(run) { const near = this.closeTo.value, fine = this.fine ?? [], seen = fine.map(o => o.visible); this.closeTo.value = 0; fine.forEach(o => { o.visible = false; }); try { run(); } finally { this.closeTo.value = near; fine.forEach((o, i) => { o.visible = seen[i]; }); } }

  // Kit pieces by name, each a list of [geometry, material name].
  pieces() { this.kitParts = {}; for (const p of this.kit.parts) (this.kitParts[p.group] ??= []).push([p.geo, p.mat]); }

  // A point beside the road: `lat` metres right of the middle, `up` metres above the surface, leaning with the road.
  spot(i, lat, up, o = this.origin, out = new T.Vector3()) {
    const w = this.world, f = Math.floor(i), t = i - f, j = w.at(f), p = w.pts[j], d = w.dir[j], b = w.bank[j], side = lat - up * b;
    out.set(p.x - d.z * side - o.x, p.y + lat * b + up - o.y, p.z + d.x * side - o.z);
    if (t) { const k = w.at(f + 1), q = w.pts[k], e = w.dir[k]; out.x += t * (q.x - p.x - (e.z - d.z) * side); out.y += t * (q.y - p.y + lat * (w.bank[k] - b)); out.z += t * (q.z - p.z + (e.x - d.x) * side); }
    return out;
  }

  // Where to stand a kit piece. turn = 1 faces it back along the road.
  stand(i, lat, up, { turn = 0, scale = 1, lean = true, sy = scale, sx = scale } = {}) {
    const j = this.world.at(Math.floor(i)), d = this.world.dir[j], b = lean ? this.world.bank[j] : 0, m = new T.Matrix4();
    const X = new T.Vector3(-d.z, b, d.x).normalize(), Z = new T.Vector3(-d.x, 0, -d.z), Y = new T.Vector3().crossVectors(Z, X); if (turn) { X.negate(); Z.negate(); }
    return m.makeBasis(X.multiplyScalar(sx), Y.multiplyScalar(sy), Z.multiplyScalar(scale)).setPosition(this.spot(i, lat, up));
  }

  instanced(group, name, list, { shadow = true, mats = this.kitMats } = {}) {
    if (!list.length) return;
    let first; for (const [geo, mat] of this.kitParts[name]) { const m = many(geo, mats[mat], list.length); if (first) m.instanceMatrix = first; else { list.forEach((x, k) => m.setMatrixAt(k, x)); first = m.instanceMatrix; } m.castShadow = shadow; m.receiveShadow = true; m.computeBoundingSphere(); group.add(m); }
  }

  geometry(arrays, idx) { const g = new T.BufferGeometry(); for (const [k, [a, n]] of Object.entries(arrays)) g.setAttribute(k, new T.Float32BufferAttribute(a, n)); g.setIndex(idx); if (!arrays.normal) g.computeVertexNormals(); g.computeBoundingSphere(); return g; }

  mesh(group, geo, mat, { cast = false, receive = true } = {}) { const m = new T.Mesh(geo, mat); m.castShadow = cast; m.receiveShadow = receive; group.add(m); (group.userData.own ??= []).push(geo); return m; }

  // Sweeps a cross-section, given as [lat, up] points, along road points a to b.
  // A padded, striped nose on the end of the barrier, so an opening shows from far off.
  cushion(group, i, e) {
    if (!this.nose) {
      const R = .46, H = 1.1, P = [], N = [], U = [], I = [], ring = [[R, -1.1], ...Array.from({ length: 13 }, (_, k) => { const a = k / 12 * Math.PI; return [Math.cos(a) * R, Math.sin(a) * R]; }), [-R, -1.1]]; let along = 0;
      ring.forEach(([x, z], k) => { if (k) along += Math.hypot(x - ring[k - 1][0], z - ring[k - 1][1]); const l = z > 0 ? R : 1, nx = z > 0 ? x / l : Math.sign(x), nz = z > 0 ? z / l : 0; for (const y of [0, H]) { P.push(x, y, z); N.push(nx, 0, nz); U.push(along / 1.1, y / 1.1); } if (k) { const b = k * 2; I.push(b - 2, b - 1, b, b, b - 1, b + 1); } });
      const top = P.length / 3; P.push(0, H, -.3); N.push(0, 1, 0); U.push(0, 0); for (const [x, z] of ring) { P.push(x, H, z); N.push(0, 1, 0); U.push(0, 0); } for (let k = 1; k < ring.length; k++) I.push(top, top + k + 1, top + k);
      const t = tex(canvas(256, 256, (x, W) => { x.fillStyle = '#f2b90c'; x.fillRect(0, 0, W, W); x.fillStyle = '#141414'; for (let k = -1; k < 4; k++) { x.beginPath(); x.moveTo(k * 128, W); x.lineTo(k * 128 + 64, W); x.lineTo(k * 128 + 64 + 128, 0); x.lineTo(k * 128 + 128, 0); x.fill(); } }));
      this.nose = [this.geometry({ position: [P, 3], normal: [N, 3], uv: [U, 2] }, I), new T.MeshStandardMaterial({ map: t, emissiveMap: t, emissive: 0xffffff, emissiveIntensity: .1, roughness: .55, side: T.DoubleSide })];
    }
    const m = new T.Mesh(...this.nose); m.applyMatrix4(this.stand(i, 0, 0, { turn: e < 0 })); m.castShadow = m.receiveShadow = true; group.add(m);
  }
  sweep(a, b, prof, step = 2, tile = 3) {
    const pos = [], uv = [], ix = [], n = prof.length, v = new T.Vector3(); let girth = [0], rows = 0; for (let k = 1; k < n; k++) girth.push(girth[k - 1] + Math.hypot(prof[k][0] - prof[k - 1][0], prof[k][1] - prof[k - 1][1]));
    for (let i = a; ; i = Math.min(b, i + step)) { prof.forEach(([lat, up], k) => { this.spot(i, lat, up, this.origin, v); pos.push(v.x, v.y, v.z); uv.push(((i - a) * STEP_M) / tile, girth[k] / tile); }); rows++; if (i === b) break; }
    const P = [], U = [], q = (r, k) => (r * n + k);
    for (let r = 0; r < rows - 1; r++) for (let k = 0; k < n - 1; k++) { const base = P.length / 3; for (const j of [q(r, k), q(r, k + 1), q(r + 1, k), q(r + 1, k + 1)]) { P.push(pos[j * 3], pos[j * 3 + 1], pos[j * 3 + 2]); U.push(uv[j * 2], uv[j * 2 + 1]); } ix.push(base, base + 1, base + 2, base + 1, base + 3, base + 2); }
    return { position: P, uv: U, index: ix }; // each face has its own corners, so edges stay crisp
  }
  sweeps(group, list, mat, opt) {
    if (!list.length) return; const P = [], U = [], I = []; for (const s of list) { const base = P.length / 3; for (const v of s.position) P.push(v); for (const v of s.uv) U.push(v); for (const v of s.index) I.push(v + base); }
    return this.mesh(group, this.geometry({ position: [P, 3], uv: [U, 2] }, I), mat, opt);
  }

  tunnelAt(i) { for (const [k, t] of this.world.tunnels.entries()) { const j = i < t.from ? i + this.world.n : i; if (j >= t.from && j <= t.to) return { k, t, near: Math.min(j - t.from, t.to - j) * STEP_M, color: k % 3 === 1 ? 2 : 1 }; } return null; }

  // What lies at the side of the road, as a height above sea level.
  ground(i, lat, kind) {
    const w = this.world, j = w.at(i), p = w.pts[j], d = w.dir[j], b = w.bank[j], x = p.x - d.z * lat, z = p.z + d.x * lat;
    if (!kind && Math.abs(lat) < RAIL) return p.y + lat * b - .3;
    let h = w.beside(x, z, lat, p.y, b, kind); if (w.inPad(x, z, w.pad.r + 3)) h = Math.min(h, w.pad.y - .35); return h;
  }

  // The same, but on the hillside as it is drawn: flat faces between `rows` along the road and SIDES across it. On a peak that lies metres
  // below the true ground, and whatever stands there would float. `seen` remembers the corners.
  drawnGround(i, lat, kind, [a, b], seen) {
    const s = Math.sign(lat), l = Math.abs(lat), L = OVER, k = Math.max(0, L.findIndex(v => v > l) - 1), r = Math.max(a, Math.min(b - 1, a + Math.floor((i - a) / 2) * 2)), e = Math.min(b, r + 2);
    const at = (j, n) => { const key = j * 64 + n * 2 + (s > 0); let v = seen.get(key); if (v === undefined) seen.set(key, v = this.ground(j, s * L[n], kind) - (L[n] === WIDE ? 14 : 0)); return v; };
    const u = Math.min(1, (l - L[k]) / (L[k + 1] - L[k])), v = (i - r) / (e - r), A = at(r, k), B = at(r, k + 1), C = at(e, k), D = at(e, k + 1);
    return Math.min(u + v < 1 ? A + (B - A) * u + (C - A) * v : D + (C - D) * (1 - u) + (B - D) * (1 - v), v > u ? A + (C - A) * v + (D - C) * u : A + (B - A) * u + (D - B) * v); // whichever way the face is folded
  }

  // The k-th of the four tunnel lamps nearest to a place on the road.
  boreLamp(q, k, out) { const m = (q.i + q.t) * STEP_M, base = Math.round((m - 6) / LAMP_GAP) + (k >> 1) - ((m - 6) / LAMP_GAP > Math.round((m - 6) / LAMP_GAP) ? 0 : 1); return this.spot((base * LAMP_GAP + 6) / STEP_M, (q.lat < 0 ? -1 : 1) * BORE + (k & 1 ? 6.2 : -6.2), 5.3, ORIGIN, out); }

  hasLamp(i) { // at road points 6, 18, 30 and so on
    const w = this.world, j = w.at(i); if (w.open[j] || w.open[w.at(j - 1)] || w.kind[j] === 1) return false; const p = w.pts[j]; if (this.urban(p.x, p.z) > .4 || Math.min(w.at(j - w.start), w.at(w.start - j)) < 60) return true;
    return w.tunnels.some(t => [t.from, t.to].some(m => Math.min(w.at(j - m), w.at(m - j)) < 45));
  }
  // The street lamps around the car, nearest first: [middle of the pole's head, across].
  lampsNear(here) {
    const mid = Math.round((here - 6) / 12); if (this.lampMid === mid) return this.lampList; this.lampMid = mid; this.lampList = []; const zero = { x: 0, y: 0, z: 0 };
    for (let k = 0; k <= 26; k++) for (const s of k ? [1, -1] : [1]) { const i = (mid + s * k) * 12 + 6; if (this.hasLamp(i)) this.lampList.push({ mid: this.spot(i, 0, 10.8, zero), heads: [this.spot(i, -3.7, 10.95, zero), this.spot(i, 3.7, 10.95, zero)] }); } return this.lampList;
  }

  forest(x, z, h) { const m = smooth(4200, 2600, z); return m <= 0 ? 0 : smooth(.27, .42, noise(x / 420 + 50, z / 420) * .6 + noise(x / 110, z / 110 + 30) * .4 + smooth(4100, 3000, z) * .3) * smooth(4200, 3300, z); }
  urban(x, z) { return smooth(3500, 3900, z + 500 * (noise(x / 900, z / 900) - .5)) * smooth(6930, 6890, z); }

  // One 192 m piece. Written in steps, so building it never holds up a frame.
  *build(c) {
    const w = this.world, a0 = c * CHUNK, b0 = a0 + CHUNK, mid = w.pts[w.at(a0 + CHUNK / 2)], rnd = random(c * 7919 + 13);
    const origin = this.origin = new T.Vector3(Math.round(mid.x / SNAP) * SNAP, 0, Math.round(mid.z / SNAP) * SNAP), group = new T.Group(); group.position.copy(origin); group.userData = { own: [], lods: [], c };
    const use = () => { this.origin = origin; }, runs = [], kindAt = i => w.kind[w.at(i)], gapped = i => w.open[w.at(i)] || w.open[w.at(i - 1)];
    for (let i = a0; i < b0;) { let e = i; while (e < b0 && kindAt(e) === kindAt(i)) e++; runs.push([i, e, kindAt(i)]); i = e; }

    // Road surface.
    { const P = [], N = [], U = [], R = [], B = [], I = [], lats = [-HALF_ROAD - .2, -MEDIAN, MEDIAN, HALF_ROAD + .2], v = new T.Vector3();
      for (const [a, b, kind] of runs) for (let i = a; ; i = Math.min(b, i + 2)) {
        const first = i === a, base = P.length / 3, t = kind === 1 ? this.tunnelAt(w.at(i)) : null;
        for (const e of lats) { const l = kind === 1 && Math.abs(e) > 15 ? Math.sign(e) * 15.95 : e; this.spot(i, l, 0, origin, v); P.push(v.x, v.y, v.z); N.push(0, 1, 0); U.push(l / 6, (i - a0) * STEP_M / 6); R.push(l, (i - a0) * STEP_M, gapped(i) ? 2 : 1); B.push(t ? t.color : 0, t ? .55 * Math.exp(-t.near / 11) : 0); }
        if (!first) for (const k of [0, 1, 2]) I.push(base + k, base + k - 4, base + k + 1, base + k + 1, base + k - 4, base + k - 3);
        if (i === b) break;
      }
      this.mesh(group, this.geometry({ position: [P, 3], normal: [N, 3], uv: [U, 2], road: [R, 3], bore: [B, 2] }, I), this.road); }
    yield; use();

    // Barriers, bridge edges and tunnel lining.
    const conc = [], curb = [], steel = [], glass = [], post = [], fans = [], lights = [], phones = [], exits = [], portals = [], piers = [], columns = [], lamps = [], stripes = [], cliffs = [], rocks = [];
    const jersey = [[-MEDIAN, 0], [-.3, .09], [-.15, .36], [-.1, 1.02], [.1, 1.02], [.15, .36], [.3, .09], [MEDIAN, 0]], beam = [[0, .42], [.075, .5], [0, .58], [.075, .68], [0, .76]];
    const padOpen = (i, s) => { if (s < 0) return false; const v = this.spot(i, RAIL, 0, { x: 0, y: 0, z: 0 }); return w.inPad(v.x, v.z, w.pad.r - .5); };
    for (const [a, b, kind] of runs) {
      for (let i = a; i < b;) { if (w.open[w.at(i)]) { i++; continue; } let e = i; while (e < b && !w.open[w.at(e)]) e++; (kind === 1 ? curb : conc).push(this.sweep(i, e, kind === 1 ? [[-MEDIAN, 0], [-MEDIAN, .3], [MEDIAN, .3], [MEDIAN, 0]] : jersey)); i = e; }
      for (const s of [-1, 1]) {
        if (kind === 0) {
          let from = -1; for (let i = a; i <= b; i++) { const open = i === b || padOpen(i, s) || padOpen(i + 1, s); if (!open && from < 0) from = i; if (open && from >= 0) { steel.push(this.sweep(from, i, beam.map(([o, h]) => [s * (RAIL + .05 - o), h]), 2)); from = -1; } if (!open) post.push(this.stand(i, s * (RAIL + .12), -.05, { turn: s < 0 })); }
        } else if (kind === 2) {
          conc.push(this.sweep(a, b, [[s * RAIL, 0], [s * (RAIL + .02), .95], [s * (RAIL + .3), .95], [s * (RAIL + .3), -.5], [s * (RAIL - .4), -.75], [s * 11.4, -.95], [s * 11.2, -2.4], [s * 4, -2.4], [s * 3.8, -.95], [0, -.95]]));
          const q = w.pts[w.at((a + b) >> 1)]; if (this.urban(q.x, q.z) > .5 && noise(c * .37 + s * 9, 4) > .47) { glass.push(this.sweep(a, b, [[s * (RAIL + .16), .95], [s * (RAIL + .16), 3.1], [s * (RAIL - .35), 3.7]], 2)); for (let i = a; i < b; i++) steel.push(this.rib(i, s)); }
        }
      }
      if (kind === 2) for (let i = Math.ceil(a / 12) * 12; i < b; i += 12) if (i > a + 1) { const top = w.pts[w.at(i)].y - 2.4, low = this.ground(i, 0, 2); if (top - 3.4 > low - 1) { piers.push(this.stand(i, 0, -2.4)); columns.push(this.stand(i, 0, -5.7, { lean: false, sy: -(top - 3.3 - low + 3), sx: 1 })); } }
      if (kind === 1) this.bore(group, a, b, a0, { fans, lights, phones, exits });
      yield; use();
    }
    // Portals and cut faces where the road changes from ground to tunnel or bridge.
    for (let i = a0; i < b0; i++) { const A = kindAt(i - 1), B = kindAt(i); if (A === B) continue; if (A === 1 || B === 1) { portals.push(this.stand(i, 0, 0, { turn: A === 1 })); for (const s of [-1, 1]) for (let k = 0; k < 5; k++) stripes.push(this.stand(i + (B === 1 ? -1 : 1) * (.6 + k * .45), s * (RAIL - .4), 0, { turn: 0 }).multiply(new T.Matrix4().makeRotationY(Math.PI / 2))); } this.face(group, i, A, B); }

    // Lamps over the median: all through the city, and near tunnel mouths and the rest area.
    for (let i = a0 + 6; i < b0; i += 12) if (this.hasLamp(i)) lamps.push(this.stand(i, 0, 0));
    for (const c of w.gaps) for (const e of [-1, 1]) { const i = w.at(c + e * GAP); if (i >= a0 && i < b0) this.cushion(group, i, e); }

    this.sweeps(group, conc, this.concrete, { cast: true }); this.sweeps(group, curb, this.dry, { cast: true }); this.sweeps(group, steel, this.steel, { cast: true }); this.sweeps(group, glass, this.panel, { receive: false });
    this.instanced(group, 'post', post, { shadow: false }); this.instanced(group, 'portal', portals); this.instanced(group, 'pier', piers); this.instanced(group, 'column', columns); this.instanced(group, 'lamp', lamps); this.instanced(group, 'stripes', stripes);
    const T_ = { shadow: false, mats: this.tunnelMats }; this.instanced(group, 'fan', fans, T_); this.instanced(group, 'light', lights, T_); this.instanced(group, 'phone', phones, T_); this.instanced(group, 'exit', exits, T_);
    yield; use();
    this.signs(group, c, a0); yield; use();

    // Hills beside the road, and the forest on them. Deep inside a tunnel nothing outside can be seen.
    const deep = runs.length === 1 && runs[0][2] === 1 && Math.min(this.tunnelAt(w.at(a0)).near, this.tunnelAt(w.at(b0 - 1)).near) > 500; group.userData.deep = deep;
    if (!deep) {
      const lats = SIDES, all = [...lats.map(l => -l).reverse(), ...lats], cover = [...lats.map(l => -l).reverse(), 0, ...lats];
      for (const [a, b, kind] of runs) for (const L of kind ? [cover] : [all.slice(0, lats.length), all.slice(lats.length)]) {
        const rows = [a - 2]; for (let i = a; ; i = Math.min(b, i + 2)) { rows.push(i); if (i === b) break; } rows.push(b + 2);
        const n = L.length, V = []; let count = 0;
        for (const i of rows) { const j = w.at(i), p = w.pts[j], d = w.dir[j]; for (const l of L) V.push([p.x - d.z * l - origin.x, this.ground(i, l, kind) - (Math.abs(l) === WIDE ? 14 : 0), p.z + d.x * l - origin.z]); if (++count % 6 === 0) { yield; use(); } }
        const P = [], N = [], M = [], I = [], m = rows.length;
        for (let r = 1; r < m - 1; r++) for (let k = 0; k < n; k++) {
          const q = V[r * n + k], u = V[r * n + Math.max(0, k - 1)], e = V[r * n + Math.min(n - 1, k + 1)], f = V[(r + 1) * n + k], g = V[(r - 1) * n + k]; const ex = e[0] - u[0], ey = e[1] - u[1], ez = e[2] - u[2], fx = f[0] - g[0], fy = f[1] - g[1], fz = f[2] - g[2];
          let nx = ey * fz - ez * fy, ny = ez * fx - ex * fz, nz = ex * fy - ey * fx; const l = Math.hypot(nx, ny, nz) * Math.sign(ny || 1); P.push(...q); N.push(nx / l, ny / l, nz / l);
          const x = q[0] + origin.x, z = q[2] + origin.z; M.push(this.forest(x, z) * (kind === 1 ? 1 : smooth(20, 40, Math.abs(L[k]))), this.urban(x, z) * smooth(25, 33, Math.abs(L[k])), 0);
          if (r < m - 2 && k < n - 1) { const s = (r - 1) * n + k; I.push(s, s + n, s + 1, s + 1, s + n, s + n + 1); }
        }
        this.mesh(group, this.geometry({ position: [P, 3], normal: [N, 3], mask: [M, 3] }, I), this.land, { cast: kind === 1 });
        yield; use();
      }
      const lists = this.trees.map(() => []), up = new T.Vector3(0, 1, 0), qt = new T.Quaternion();
      const seen = new Map(), stand = (i, l, kind) => this.drawnGround(i, l, kind, runs.find(([a, b]) => i >= a && i < b), seen);
      const idx = Object.fromEntries(this.trees.map((t, k) => [t.name, k]));
      for (let k = 0; k < 2600; k++) {
        const f = rnd() * CHUNK, i = a0 + Math.floor(f), kind = kindAt(i), least = kind === 1 && kindAt(i - 2) === 1 && kindAt(i + 2) === 1 ? 0 : RAIL + 5, l = (k < 1500 ? least + rnd() ** 1.3 * (150 - least) : 130 + rnd() * 235) * (rnd() < .5 ? -1 : 1); if (k % 100 === 99) { yield; use(); }
        const j = w.at(i), p = w.pts[j], d = w.dir[j], t = (f % 1) * STEP_M, x = p.x - d.z * l + d.x * t, z = p.z + d.x * l + d.z * t; if (w.inPad(x, z, w.pad.r + 7)) continue;
        const wood = this.forest(x, z), town = this.urban(x, z);
        if (town > .3) { // in the city: a planted strip beside the expressway, and trees along the pavements
          const near = (v, wide) => Math.abs(((v % wide) + wide * 1.5) % wide - wide / 2), sx = near(x + STREETS.x, STREETS.wide), sz = near(z - STREETS.z, STREETS.deep), m = Math.min(sx, sz), strip = kind === 0 && Math.abs(l) > 19 && Math.abs(l) < 23.5, kerb = Math.abs(l) > 27 && m > 8.2 && m < 9.9 && Math.max(sx, sz) > 13;
          if (!strip && !kerb || kind === 1) continue; const low = strip && rnd() < .6, s = 1.6 + rnd() * (low ? 1.6 : .9), name = low ? 'bush0' : 'small0', h = stand(a0 + f, l, kind);
          lists[idx[name]].push(new T.Matrix4().compose(new T.Vector3(x - origin.x, h - .15, z - origin.z), qt.setFromAxisAngle(up, rnd() * 6.3), new T.Vector3(s, s, s))); continue;
        }
        const pick = rnd(), edge = kind !== 1 && Math.abs(l) < 24; if (!edge && pick > wood * .97 + .018) continue;
        const h = stand(a0 + f, l, kind), slope = Math.abs(this.ground(i, l + 3, kind) - this.ground(i, l, kind)) / 3; if (slope > 1.1 || h < 1) continue;
        if (kind === 2 && Math.abs(l) < 34 && h > p.y - 24) continue;
        const r = rnd(), kindOf = edge ? 'bush0' : r < .42 ? 'fir0' : r < .72 ? 'fir1' : r < .93 ? 'young0' : 'small0', s = edge ? 1.5 + rnd() * 2 : kindOf === 'young0' ? .7 + rnd() * .9 : kindOf === 'small0' ? 1.3 + rnd() * 1 : .75 + rnd() * .6;
        if (edge && rnd() > .5) continue;
        lists[idx[kindOf]].push(new T.Matrix4().compose(new T.Vector3(x - origin.x, h - .25, z - origin.z), qt.setFromAxisAngle(up, rnd() * 6.3), new T.Vector3(s, s, s)));
        if (slope > .55 && Math.abs(l) > 26 && Math.abs(l) < 60 && rnd() < .12) cliffs.push(new T.Matrix4().compose(new T.Vector3(x - origin.x, h - 2.5, z - origin.z), qt.setFromAxisAngle(up, Math.atan2(-d.x, -d.z) + (l > 0 ? -1 : 1) * Math.PI / 2 + rnd() - .5), new T.Vector3(3 + rnd() * 2, 2.5 + rnd() * 2, 3)));
        else if (rnd() < .02) rocks.push(new T.Matrix4().compose(new T.Vector3(x - origin.x, h - .3, z - origin.z), qt.setFromAxisAngle(up, rnd() * 6), new T.Vector3(2, 2 + rnd() * 2, 2.4)));
      }
      for (const [k, t] of this.trees.entries()) { yield; use(); if (!lists[k].length) continue; const near = new T.InstancedMesh(t.near, t.matNear, lists[k].length), far = new T.InstancedMesh(t.far, t.matFar, lists[k].length); lists[k].forEach((m, q) => near.setMatrixAt(q, m)); far.instanceMatrix = near.instanceMatrix; near.computeBoundingSphere(); far.boundingSphere = near.boundingSphere; near.castShadow = this.shadows; near.userData.tree = true; near.receiveShadow = true; group.add(near, far); group.userData.lods.push([near, far, k]); }
      yield; use();
      this.instanced(group, 'cliff', cliffs); this.instanced(group, 'boulder', rocks);
    }
    return group;
  }

  // Steel frame between the clear panels on city bridges.
  rib(i, s) { const v = new T.Vector3(), P = [], U = [], pr = [[RAIL + .1, .9], [RAIL + .1, 3.12], [RAIL - .42, 3.74], [RAIL - .38, 3.8], [RAIL + .22, 3.16], [RAIL + .22, .9]], d = this.world.dir[this.world.at(i)], ix = [];
    for (const z of [-.06, .06]) for (const [l, h] of pr) { this.spot(i, s * l, h, this.origin, v); P.push(v.x + d.x * z, v.y, v.z + d.z * z); U.push(0, 0); }
    for (let k = 0; k < 5; k++) ix.push(k, k + 1, k + 6, k + 1, k + 7, k + 6); return { position: P, uv: U, index: ix }; }

  // Both tubes of a tunnel, from road point a to b, with lights, fans, emergency phones and exit signs.
  bore(group, a, b, a0, { fans, lights, phones, exits }) {
    const prof = [[-7.75, 0], [-7.75, 1.6], [-7.75, 3.2]]; for (let k = 1; k <= 18; k++) { const t = Math.PI * k / 18; prof.push([-Math.cos(t) * 7.75, 3.2 + Math.sin(t) * 4.6]); } prof.push([7.75, 1.6], [7.75, 0]);
    const nor = prof.map(([x, y]) => { if (y <= 3.2) return [-Math.sign(x), 0]; const u = x / 7.75 ** 2, v = (y - 3.2) / 4.6 ** 2, l = Math.hypot(u, v); return [-u / l, -v / l]; }), girth = [0]; for (let k = 1; k < prof.length; k++) girth.push(girth[k - 1] + Math.hypot(prof[k][0] - prof[k - 1][0], prof[k][1] - prof[k - 1][1]));
    const P = [], N = [], A = [], F = [], I = [], n = prof.length, v = new T.Vector3(), w = this.world;
    for (const s of [-1, 1]) for (let i = a; ; i = Math.min(b, i + 2)) {
      const base = P.length / 3, t = this.tunnelAt(w.at(i)), d = w.dir[w.at(i)];
      prof.forEach(([x, y], k) => { this.spot(i, s * (BORE + x), y, this.origin, v); P.push(v.x, v.y, v.z); N.push(-d.z * nor[k][0] * s, nor[k][1], d.x * nor[k][0] * s); A.push(x, y, (i - a0) * STEP_M, girth[k]); F.push(nor[k][0], nor[k][1], t.color, .5 * Math.exp(-t.near / 9)); });
      if (i > a) for (let k = 0; k < n - 1; k++) { const q = base + k; I.push(q, q + 1, q - n, q + 1, q + 1 - n, q - n); }
      if (i === b) break;
    }
    this.mesh(group, this.geometry({ position: [P, 3], normal: [N, 3], at: [A, 4], face: [F, 4] }, I), this.lining, { cast: true });
    for (let k = 0; k < 16; k++) { const i = a0 + (6 + k * LAMP_GAP) / STEP_M; if (i < a || i >= b) continue; for (const s of [-1, 1]) for (const u of [-1, 1]) lights.push(this.stand(i, s * (BORE + u * 6.45), 5.5).multiply(new T.Matrix4().makeRotationZ(-u * .75))); }
    for (const s of [-1, 1]) {
      if (a <= a0 + 24 && b > a0 + 24 && this.tunnelAt(w.at(a0 + 24)).near > 60) { for (const u of [-1.7, 1.7]) fans.push(this.stand(a0 + 24, s * (BORE + u), 6.35)); }
      if (a <= a0 + 10 && b > a0 + 10) phones.push(this.stand(a0 + 10, s * (BORE + 7.66), 0, { turn: s < 0 }));
      if (a <= a0 + 34 && b > a0 + 34) exits.push(this.stand(a0 + 34, s * (BORE + 7.68), 0, { turn: s < 0 }));
    }
  }

  // Vertical rock or bank where the land steps up to a tunnel or down under a bridge.
  face(group, i, A, B) {
    const lats = []; for (let l = -EDGE - 6; l <= EDGE + 6; l += 3) lats.push(l); lats.push(-22.01, -21.99, 21.99, 22.01); lats.sort((a, b) => a - b);
    const P = [], N = [], M = [], I = [], j = this.world.at(i), d = this.world.dir[j], y = this.world.pts[j].y, o = this.origin, wall = (lo, hi) => {
      const base = P.length / 3; lats.forEach((l, k) => { const p = this.world.pts[j], x = p.x - d.z * l - o.x, z = p.z + d.x * l - o.z; P.push(x, lo[k], z, x, Math.max(lo[k], hi[k]), z); for (let q = 0; q < 2; q++) { N.push(A === 1 || B === 2 ? d.x : -d.x, .05, A === 1 || B === 2 ? d.z : -d.z); M.push(0, 0, 1); } if (k) { const s = base + k * 2; I.push(s - 2, s - 1, s, s - 1, s + 1, s); } }); };
    const ha = lats.map(l => this.ground(i, l, A)), hb = lats.map(l => this.ground(i, l, B)), lo = ha.map((v, k) => Math.min(v, hb[k]) - .5), hi = ha.map((v, k) => Math.max(v, hb[k]) + .05);
    if (A === 1 || B === 1) { wall(lo, hi.map((v, k) => Math.abs(lats[k]) < 22 ? Math.min(v, y - .4) : v)); wall(lo.map((v, k) => Math.abs(lats[k]) < 22 ? Math.max(v, y + 12.6) : v), hi); } else wall(lo, hi);
    this.mesh(group, this.geometry({ position: [P, 3], normal: [N, 3], mask: [M, 3] }, I), this.land);
  }

  // Green overhead signs, tunnel name plates and distance posts.
  signs(group, c, a0) {
    const w = this.world, board = (draw, wide, tall, i, lat, up, turn, wx = 1024) => {
      const cv = canvas(wx, Math.round(wx * tall / wide), draw), t = tex(cv), m = new T.MeshStandardMaterial({ map: t, emissiveMap: t, emissive: 0xffffff, emissiveIntensity: .12, roughness: .45 }), g = new T.PlaneGeometry(wide, tall), mesh = new T.Mesh(g, m); mesh.applyMatrix4(this.stand(i, lat, up, { turn })); mesh.receiveShadow = true; group.add(mesh); group.userData.own.push(g, t, m);
      const back = new T.Mesh(g, this.steel); back.matrixAutoUpdate = false; back.matrix.copy(mesh.matrix).multiply(new T.Matrix4().makeRotationY(Math.PI)).multiply(new T.Matrix4().makeTranslation(0, 0, .03)); back.castShadow = true; group.add(back); };
    const F = (x, size, weight = 600) => { x.font = `${weight} ${size}px "Yu Gothic UI","Hiragino Sans","Noto Sans JP","Noto Sans CJK JP","IPAGothic",system-ui,sans-serif`; };
    const green = lines => (x, W, H) => { x.fillStyle = '#0a6b43'; x.fillRect(0, 0, W, H); x.strokeStyle = '#fff'; x.lineWidth = 7; x.beginPath(); x.roundRect(13, 13, W - 26, H - 26, 26); x.stroke(); x.fillStyle = '#fff'; x.textAlign = 'left'; const row = (H - 50) / lines.length; lines.forEach(([jp, en, km], k) => { const y = 25 + row * k; F(x, row * .5, 700); x.fillText(jp, 60, y + row * .52); F(x, row * .25); x.fillText(en, 62, y + row * .84); if (km) { x.textAlign = 'right'; F(x, row * .52, 700); x.fillText(km, W - 60, y + row * .62); x.textAlign = 'left'; } }); };
    const last = w.n / CHUNK, frac = c / last, mi = i => Math.max(1, Math.round(i * CHUNK * STEP_M / 1609)), CITY = [0, last], PASS = .5 * last;
    if (c % 13 === 4 && !w.kind[w.at(a0 + 20)] === !w.kind[w.at(a0 + 28)] && w.kind[w.at(a0 + 24)] !== 1) for (const s of [1, -1]) {
      const i = a0 + 24; this.instanced(group, 'gantry', [this.stand(i, s > 0 ? 0 : -17.3, 0)]);
      const city = s > 0 ? mi(CITY[1] - c) : mi(c), pass = s > 0 ? mi(c < PASS ? PASS - c : last - c + PASS) : mi(c > PASS ? c - PASS : c + PASS);
      const rows = [['新東都', 'Shin-Toto', `${city} mi`], ['白峰峠', 'Shiramine Pass', `${pass} mi`]].sort((p, q) => parseInt(p[2]) - parseInt(q[2]));
      board(green(rows), 6.4, 3, i, s * 6.2, 6.9, s < 0); board(green([[frac > .2 && frac < .8 ? '山岳環状線' : '湾岸環状線', frac > .2 && frac < .8 ? 'Mountain Loop' : 'Bayside Loop', 'C2']]), 3.6, 1.7, i, s * 12.4, 6.9, s < 0, 768);
    }
    for (const g of w.gaps) for (const s of [1, -1]) for (const [back, text] of [[121, '0.3 mi'], [GAP + 12, '50 yd']]) { // where the barrier opens, first from afar and then right at it
      const i = w.at(g - s * back); if (i < a0 || i >= a0 + CHUNK || w.kind[i] === 1) continue;
      board((x, W, H) => { x.fillStyle = '#0a6b43'; x.fillRect(0, 0, W, H); x.strokeStyle = '#fff'; x.lineWidth = 9; x.strokeRect(14, 14, W - 28, H - 28); x.lineWidth = 34; x.lineCap = 'butt'; x.beginPath(); x.moveTo(W * .25, H * .8); x.lineTo(W * .25, H * .4); x.arc(W * .17, H * .4, W * .08, 0, Math.PI, true); x.lineTo(W * .09, H * .55); x.stroke(); x.fillStyle = '#fff'; x.beginPath(); x.moveTo(W * .03, H * .53); x.lineTo(W * .15, H * .53); x.lineTo(W * .09, H * .74); x.fill(); x.textAlign = 'center'; F(x, H * .2, 700); x.fillText('転回所', W * .65, H * .32); F(x, H * .17, 700); x.fillText('U-turn', W * .65, H * .56); F(x, H * .2, 700); x.fillText(text, W * .65, H * .84); }, 3.6, 2.3, i, s * (RAIL + 2.4), 3.6, s < 0, 768);
      this.instanced(group, 'column', [-1.2, 1.2].map(o => this.stand(i, s * (RAIL + 2.4 + o), 2.6, { sx: .018, sy: -5, scale: .05, lean: false })), {});
    }
    for (let i = a0; i < a0 + CHUNK; i++) for (const [k, t] of w.tunnels.entries()) for (const s of [1, -1]) if (i === (s > 0 ? t.from - 14 : t.to + 14) && w.kind[w.at(i)] !== 1) {
      const [jp, en] = NAMES[k % NAMES.length]; board((x, W, H) => { x.fillStyle = '#0a6b43'; x.fillRect(0, 0, W, H); x.strokeStyle = '#fff'; x.lineWidth = 8; x.strokeRect(14, 14, W - 28, H - 28); x.fillStyle = '#fff'; x.textAlign = 'center'; F(x, H * .3, 700); x.fillText(jp + 'トンネル', W / 2, H * .4); F(x, H * .15); x.fillText(`${en} Tunnel`, W / 2, H * .6); F(x, H * .2, 700); x.fillText(`${((t.to - t.from) * STEP_M / 1609).toFixed(1)} mi`, W / 2, H * .86); }, 3.6, 2.3, i, s * (RAIL + 2.4), 3.6, s < 0, 768);
      this.instanced(group, 'column', [-1.2, 1.2].map(o => this.stand(i, s * (RAIL + 2.4 + o), 2.6, { sx: .018, sy: -5, scale: .05, lean: false })), {});
    }
  }

  // The rest area where everyone starts.
  rest() {
    const w = this.world, p = w.pad, i = w.start, d = w.dir[i], o = this.origin = new T.Vector3(Math.round(p.x / SNAP) * SNAP, 0, Math.round(p.z / SNAP) * SNAP), group = new T.Group(); group.position.copy(o); group.userData = { own: [] };
    const P = [], N = [], U = [], R = [], B = [], I = [], ring = 96, rows = [0, 20, 40, 60, p.r + .4];
    for (const r of rows) for (let k = 0; k <= ring; k++) { const a = k / ring * Math.PI * 2, x = p.x + Math.cos(a) * r, z = p.z + Math.sin(a) * r, along = (x - p.x) * d.x + (z - p.z) * d.z; P.push(x - o.x, p.y - .012, z - o.z); N.push(0, 1, 0); U.push((x - o.x) / 6, (z - o.z) / 6); R.push(40 + (x - p.x) * -d.z + (z - p.z) * d.x + 100, along, 0); B.push(0, 0); }
    for (let r = 0; r < rows.length - 1; r++) for (let k = 0; k < ring; k++) { const a = r * (ring + 1) + k, b = a + ring + 1; I.push(a, a + 1, b, a + 1, b + 1, b); }
    this.mesh(group, this.geometry({ position: [P, 3], normal: [N, 3], uv: [U, 2], road: [R, 3], bore: [B, 2] }, I), this.road);
    // Guardrail around it, open where it meets the road.
    const beam = [[0, .42], [.075, .5], [0, .58], [.075, .68], [0, .76]], pos = [], ix = [], posts = []; let run = 0;
    for (let k = 0; k <= 160; k++) { const a = k / 160 * Math.PI * 2, x = p.x + Math.cos(a) * p.r, z = p.z + Math.sin(a) * p.r, on = !(w.road(x, z).lat < RAIL + .3); if (!on) { run = 0; continue; } const base = pos.length / 3; for (const [q, h] of beam) pos.push(x - o.x - Math.cos(a) * q, p.y + h, z - o.z - Math.sin(a) * q); if (run++) for (let j = 0; j < 4; j++) ix.push(base + j, base + j + 1, base + j - 5, base + j + 1, base + j - 4, base + j - 5); posts.push(new T.Matrix4().makeRotationY(-a).setPosition(x - o.x + Math.cos(a) * .1, p.y - .05, z - o.z + Math.sin(a) * .1)); }
    this.mesh(group, this.geometry({ position: [pos, 3] }, ix), this.steel, { cast: true }); this.instanced(group, 'post', posts);
    const blocks = []; for (let k = 0; k < 7; k++) { const a = 1.2 + k * .025; blocks.push(new T.Matrix4().makeRotationY(-a + Math.PI / 2).setPosition(p.x + Math.cos(a) * 74 - o.x, p.y, p.z + Math.sin(a) * 74 - o.z)); } this.instanced(group, 'median', blocks);
    this.root.add(group);
  }

  // Everything too far away to need detail: one coarse map of the whole region, and the sea.
  far() {
    const w = this.world, S = 60, n = 480, O = -n * S / 2, P = new Float32Array((n + 1) ** 2 * 3), M = new Float32Array((n + 1) ** 2 * 3), I = new Uint32Array(n * n * 6), D = new Float32Array((n + 1) ** 2).fill(999);
    for (let i = 0; i < w.n; i += 6) { const p = w.pts[i], cx = Math.round((p.x - O) / S), cz = Math.round((p.z - O) / S); for (let a = -9; a <= 9; a++) for (let b = -9; b <= 9; b++) { const k = (cz + b) * (n + 1) + cx + a, d = Math.hypot(O + (cx + a) * S - p.x, O + (cz + b) * S - p.z); if (d < D[k]) D[k] = d; } }
    for (let j = 0; j <= n; j++) for (let i = 0; i <= n; i++) { const k = j * (n + 1) + i, x = O + i * S, z = O + j * S; P.set([x, z > 7400 ? -8 : w.terrain(x, z) - (D[k] < 60 ? 6 : 0), z], k * 3); M.set([this.forest(x, z), this.urban(x, z), D[k] / 1000], k * 3); if (i < n && j < n) I.set([k, k + n + 1, k + 1, k + 1, k + n + 1, k + n + 2], (j * n + i) * 6); }
    const g = new T.BufferGeometry(); g.setAttribute('position', new T.BufferAttribute(P, 3)); g.setAttribute('mask', new T.BufferAttribute(M, 3)); g.setIndex(new T.BufferAttribute(I, 1)); g.computeVertexNormals();
    // Drawn in squares, and in the car's reflections as one plain sheet with a sixteenth of the corners.
    const { list, far } = patches(g, n, 10, 4), wide = new T.Mesh(far, this.farLand), near = new T.Group(); for (const p of list) near.add(new T.Mesh(p, this.farLand)); wide.layers.set(STAND); this.scene.add(near, wide); (this.fine ??= []).push(near);
    const sea = new T.Mesh(new T.PlaneGeometry(60000, 30000).rotateX(-Math.PI / 2), new T.MeshStandardMaterial({ color: 0x0b2a38, roughness: .16, metalness: 0, envMap: this.concrete.envMap, envMapIntensity: .9 })); rank(sea.material, SEA); sea.position.set(0, 0, 21800); this.scene.add(sea);
  }

  // Keep the pieces around the car ready, nearest first, working a little each frame.
  update(pos, budget = 2) {
    const w = this.world, q = w.road(pos.x, pos.z, this._q ??= {}), last = w.n / CHUNK; this.eye.value.copy(pos); if (q.lat !== Infinity) this.here = Math.floor(q.i / CHUNK); this.here ??= Math.floor(w.start / CHUNK);
    const gap = c => { const d = Math.abs(c - this.here); return Math.min(d, last - d); };
    for (const [c, g] of this.chunks) { const d = gap(c); if (d > REACH + 1) { this.root.remove(g); g.traverse(o => { if (o.isInstancedMesh) o.dispose(); }); g.userData.own.forEach(x => x.dispose()); this.chunks.delete(c); } else for (const [near, far] of g.userData.lods) { near.visible = d <= NEAR; far.visible = d > NEAR; } }
    this.plant(pos); const until = performance.now() + budget;
    do {
      if (!this.job) { let best = null; for (let d = 0; d <= REACH && best === null; d++) for (const c of [this.here + d, this.here - d]) { const k = ((c % last) + last) % last; if (!this.chunks.has(k)) { best = k; break; } } if (best === null) return true; this.job = { c: best, steps: this.build(best) }; }
      const r = this.job.steps.next(); if (r.done) { this.chunks.set(this.job.c, r.value); this.root.add(still(r.value)); this.job = null; }
    } while (performance.now() < until);
    return false;
  }

  setShadows(on) { this.shadows = on; this.root.traverse(o => { if (o.userData.tree) o.castShadow = on; }); }
}

const NAMES = [['白峰', 'Shiramine'], ['霧ヶ岳', 'Kirigatake'], ['鷹取', 'Takatori'], ['天狗', 'Tengu'], ['雪見', 'Yukimi'], ['龍神', 'Ryujin'], ['黒沢', 'Kurosawa'], ['月影', 'Tsukikage'], ['杉谷', 'Sugitani'], ['朝日', 'Asahi'], ['熊野', 'Kumano'], ['滝沢', 'Takizawa'], ['風越', 'Kazakoshi'], ['紅葉', 'Momiji']];
