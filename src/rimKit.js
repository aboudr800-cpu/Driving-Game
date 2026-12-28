// The rim kit: makes one corner of a car (rim, tire, brake) for any settings, fast enough to follow a slider, and puts four of them on a RealCar.
// A style is a face, forged once by tools/rims for a 20 inch rim (src/rims/*.bin) and bent here to any depth and size; everything else is turned on a lathe in rimShape.js.
//   const kit = await dress(realCar, rims);  kit.set(rims);  kit.detail(false);  kit.undress();
import * as T from 'three';
import { MeshoptSimplifier as fewer } from 'three/examples/jsm/libs/meshopt_simplifier.module.js';
import { lit } from './lights.js';
import { finished } from './finish.js';
import { FINISHES as PAINTS } from './cars.js';
import { bytes } from './bytes.js';
import { once } from './stock.js';
import { LETTERS, tireGeometry, tireMaterials, disposeTire, loadTire, ownWall } from './tireKit.js';
import { corner as fitted, cleanRims } from './wheelFit.js';
import * as S from './rimShape.js';
import LIST from './rims/index.json';

export const STYLES = LIST;
const FILES = import.meta.glob('./rims/*.bin', { query: '?inline', import: 'default', eager: true }), styles = {};
const rest = () => new Promise(r => setTimeout(r)), MOST = 60e3, FAR = 2800; // triangles of a face from close by and from afar

// Fetches and unpacks a style, once. Gives what RimCorner.set wants, or null when it could not be had.
const open = once('rim', async id => {
  const [, buf] = await Promise.all([fewer.ready, bytes(FILES[`./rims/${id}.bin`]).then(S.unzip)]), st = S.openStyle(buf); st.id = id; await rest(); st.valve = S.gap(st); await rest(); // a breath between the steps: it can happen while driving
  const less = (idx, n, err) => { const from = idx instanceof Uint32Array ? idx : new Uint32Array(idx); return fewer.simplifyWithAttributes(from, st.pos, 3, st.nor, 3, [.004, .004, .004], null, Math.floor(n) * 3, err, ['ErrorAbsolute'])[0]; };
  const near = st.idx.length / 3 > MOST ? less(st.idx, MOST * .9, .00008) : st.idx; if (near !== st.idx) await rest(); let far = less(near, FAR, .012); if (far.length > FAR * 4) far = fewer.simplifySloppy(new Uint32Array(near), st.pos, 3, null, FAR * 3, .03)[0];
  st.near = new T.BufferAttribute(near, 1); st.far = new T.BufferAttribute(far, 1); st.cuts = new T.BufferAttribute(st.cut, 2); styles[id] = st;
});
export async function loadStyle(id) { if (styles[id]) return styles[id]; const [ok] = await Promise.all([open(id), brakes('caliper')]); return ok ? styles[id] : null; }
export const styleOf = id => styles[id] ?? null; // when it is already here

// The two calipers, cut from solid by tools/rims/bake_caliper.py.
let blocks = null;
const MADE = [S.PICKED, [.020, .019, .018, .1, .72, 0], [.42, .43, .45, 1, .3, 0]]; // the painted block, the pads, the pins
const brakes = once('brakes', async () => {
  await fewer.ready; const buf = await S.unzip(await bytes(FILES['./rims/caliper.bin'])), { head, base } = S.header(buf), out = {}; for (const end of ['front', 'rear']) {
    const p = head[end], { pos, raw, nor } = S.points(buf, base, p), g = new T.BufferGeometry(), far = new T.BufferGeometry(), tint = new Float32Array(p.verts * 3), stuff = new Float32Array(p.verts * 3), cut = new Float32Array(p.verts * 2);
    for (let i = 0; i < p.verts; i++) { const m = MADE[raw[i * 4 + 3]]; tint.set(m.slice(0, 3), i * 3); stuff.set(m.slice(3), i * 3); const z = pos[i * 3 + 2]; cut[i * 2 + 1] = Math.max(.25, Math.min(.9, .55 + z * 7)) * (raw[i * 4 + 3] === 1 ? .5 : 1); }
    for (const x of [g, far]) { x.setAttribute('position', new T.BufferAttribute(pos, 3)); x.setAttribute('normal', new T.BufferAttribute(nor, 3)); x.setAttribute('tint', new T.BufferAttribute(tint, 3)); x.setAttribute('stuff', new T.BufferAttribute(stuff, 3)); x.setAttribute('cut', new T.BufferAttribute(cut, 2)); x.boundingSphere = new T.Sphere(new T.Vector3(0, .15, 0), .17); }
    const all = new Uint16Array(buf, base + p.idx, p.tris * 3), turned = all.slice(); turned.set(new Uint16Array(buf, base + p.flipped, p.flippedTris * 3), p.mark[0] * 3); g.setIndex(new T.BufferAttribute(all, 1)); const right = new T.BufferGeometry(); for (const n in g.attributes) right.setAttribute(n, g.attributes[n]); right.boundingSphere = g.boundingSphere; right.setIndex(new T.BufferAttribute(turned, 1)); // the right side of a car is a mirror image, so its mark is drawn the other way round
     far.setIndex(new T.BufferAttribute(fewer.simplify(new Uint32Array(new Uint16Array(buf, base + p.far, p.farTris * 3)), pos, 3, 1500, .05)[0], 1)); out[end] = { near: g, right, far };
  } blocks = out;
});

// ---- Finishes. Every one is the same shader with other numbers, so that trying them on never makes the picture wait.
// metal, rough, coat (lacquer), haze (how dull the lacquer is), way (0: brushed along the spokes, 1: turned on a lathe), pull (how far the brushing draws a reflection out), grain (how much of it is seen), candy, flake,
// pocket: another finish for everything below the front of the face, which is then left bare metal. Colours are as they look on a screen.
const F = (name, color, o) => ({ name, color, metal: 1, rough: .3, coat: 1, haze: .04, way: 1, pull: 0, grain: 0, candy: 0, flake: 0, pocket: null, ...o });
export const FINISHES = {
  black: F('Gloss Black', 0x303236, { rough: .09, haze: .01 }), // nearly all of it is reflection: a black mirror
  'satin-black': F('Satin Black', 0x1b1c1e, { metal: .3, rough: .58, coat: 0 }),
  gunmetal: F('Gunmetal', 0x5b626d, { metal: .95, rough: .25, haze: .04, flake: .5 }),
  graphite: F('Satin Graphite', 0x74777b, { metal: .85, rough: .50, coat: .12, haze: .45 }),
  brushed: F('Brushed Clear', 0xb4b8bd, { rough: .27, coat: .55, haze: .08, way: 0, pull: .62, grain: 1 }),
  smoked: F('Brushed Smoked', 0x5f6063, { rough: .27, coat: .8, haze: .05, way: 0, pull: .62, grain: 1 }),
  polished: F('Polished', 0xdfe1e3, { rough: .075, coat: 0, pull: .18, grain: .10 }),
  chrome: F('Chrome', 0xeef0f2, { rough: .03, coat: 0 }),
  silver: F('Silver', 0xc3c6ca, { metal: .88, rough: .32, haze: .04, flake: .3 }),
  hyper: F('Hyper Silver', 0xb6bcc4, { metal: 1, rough: .16, haze: .02, flake: .6 }),
  bronze: F('Satin Bronze', 0x8a6238, { metal: .95, rough: .40, coat: .25, haze: .36 }),
  'gloss-bronze': F('Gloss Bronze', 0x84562b, { metal: .95, rough: .27, haze: .03, flake: .25 }),
  gold: F('Gold', 0xc7993f, { metal: .95, rough: .28, coat: .7, haze: .08 }),
  champagne: F('Champagne', 0xbfae8e, { metal: .93, rough: .31, coat: .8, haze: .06, flake: .25 }),
  copper: F('Copper', 0xb76b47, { metal: .97, rough: .27, coat: .8, haze: .05 }),
  white: F('White', 0xe4e5e3, { metal: 0, rough: .34, haze: .03 }),
  red: F('Candy Red', 0x9a0a16, { metal: .95, rough: .22, haze: .02, candy: 1 }),
  blue: F('Deep Blue', 0x17347a, { metal: .95, rough: .22, haze: .02, candy: 1 }),
  magnesium: F('Magnesium', 0x77736a, { metal: .85, rough: .52, coat: 0 }),
  machined: F('Machined and Black', 0xd2d5d8, { rough: .17, coat: .7, haze: .04, pull: .68, grain: .8, pocket: 'black' }),
  'machined-gunmetal': F('Machined and Gunmetal', 0xd2d5d8, { rough: .17, coat: .7, haze: .04, pull: .68, grain: .8, pocket: 'gunmetal' }),
  'machined-bronze': F('Machined and Bronze', 0xd2d5d8, { rough: .17, coat: .7, haze: .04, pull: .68, grain: .8, pocket: 'gloss-bronze' }),
  carbon: F('Carbon Fiber', 0x0a0a0b, { paint: 'Carbon fiber', fine: 1.5 }),
  forged: F('Forged Carbon', 0x74777c, { paint: 'Forged carbon', fine: 2.6 }),
};
const PLAINER = { turned: F('', 0xd2d5d8, { rough: .16, coat: .6, haze: .05, pull: .6, grain: .7 }), hardware: F('', 0x8d9096, { rough: .24, coat: 0 }) }; // a lip fresh from the lathe, and bolts nobody painted
// What a player's choice means: the name of a finish, a colour (gloss paint), or [colour, one of the car's own paint finishes].
export function finish(x) {
  if (Array.isArray(x)) return F('', col(x[0]), { paint: PAINTS.includes(x[1]) ? x[1] : 'Gloss' }); if (typeof x === 'number' || /^#/.test(x ?? '')) return F('', col(x), { metal: .25, rough: .32, haze: .03 }); return PLAINER[x] ?? FINISHES[x] ?? FINISHES[String(x).toLowerCase().replace(/ /g, '-')] ?? FINISHES.black;
}
const col = c => typeof c === 'number' ? c : new T.Color(c).getHex();

const HEAD = `
varying vec3 vAt, vFace; varying vec2 vCut; uniform mat3 normalMatrix;
// Rain leaves a film that shines. Snow dusts everything a little and stays where it can lie; a spinning wheel keeps no more than that.
void gWeather(inout vec3 c, inout float metal, inout float rough) { float wet = gAir.y; rough = mix(rough, max(.09, rough * .5), wet * .7); c *= 1. - .16 * wet;
  if (gAir.z > 0.) { float n = gNoise(vAt.xy * 130. + vAt.z * 71.) * .5 + gNoise(vAt.xy * 420. + vAt.z * 190.) * .5, up = (normalize(normalMatrix * vFace) * mat3(viewMatrix)).y, crust = gAir.z * (.16 * smoothstep(.35, .75, n) + .62 * smoothstep(.45, .95, up + (n - .5) * .7)) * vCut.y; c = mix(c, vec3(.6, .64, .7), crust); metal *= 1. - crust; rough = mix(rough, .9, crust); } }`;
// An edge thinner than a dot of the screen turns its light right round within that dot. Whether one of the few places the screen looks at happens to hit a lamp there is luck, and shows as a row of white dashes that crawl
// when anything moves: so the more the light turns within one dot, the less of a lamp's full strength it may show.
const CALM = `outgoingLight = min(outgoingLight, vec3(mix(24., .75, smoothstep(.12, .5, geometryRoughness))));\n#include <opaque_fragment>`;
const calm = s => { s.fragmentShader = s.fragmentShader.replace('#include <opaque_fragment>', CALM); };
// Only so much of the surroundings is seen from between the spokes; the sun and the lamps are left alone, they have shadows.
const SHADE = `#include <aomap_fragment>\n{ float k = vCut.y; reflectedLight.indirectDiffuse *= k; reflectedLight.indirectSpecular *= k;\n#ifdef USE_CLEARCOAT\nclearcoatSpecularIndirect *= k;\n#endif\n}`;
const base = (s, attrs = '', vary = '', set = '') => { s.vertexShader = s.vertexShader.replace('#include <common>', `#include <common>\nattribute vec2 cut; varying vec3 vAt, vFace; varying vec2 vCut;${attrs}${vary}`).replace('#include <begin_vertex>', `#include <begin_vertex>\nvAt = position; vFace = normal; vCut = cut;${set}`); };

const METAL = `${HEAD}
uniform vec4 uWay, uDeep, uCoat; uniform vec3 uDark; vec4 gPull; vec2 gLac;
void gMetal(inout vec3 c, inout float metal, inout float rough, inout vec3 n, vec3 v) {
  float front = uCoat.w > .5 ? clamp(.5 + (.00062 - vCut.x) / max(fwidth(vCut.x) * 1.1, 1e-6), 0., 1.) : 1., px = max(length(dFdx(vAt)), length(dFdy(vAt)));
  // Which way the tool went: round the axle, or out along the spokes.
  vec3 f = normalize(vFace), out_ = vec3(vAt.xy / max(length(vAt.xy), 1e-4), 0.), round_ = vec3(-out_.y, out_.x, 0.); bool lathe = uWay.x > .5 || abs(dot(out_, f)) > .85; vec3 g = lathe ? round_ : out_; g = normalize(g - f * dot(g, f) + 1e-5);
  float R = length(vAt.xy), turn = atan(vAt.y, vAt.x) * .2, across = lathe ? R * .8 + vAt.z * .6 : turn * .8, along = lathe ? turn : R, amount = uWay.z * front;
  if (amount > 0.) { float a = gNoise(vec2(across * 7000., along * 70.)) - .5, b = gNoise(vec2(across * 1900., along * 26. + 7.)) - .5, d = gNoise(vec2(across * 520., along * 11. + 3.)) - .5, k = a * smoothstep(.00022, .00005, px) * .9 + b * smoothstep(.0008, .0002, px) * .8 + d * smoothstep(.0030, .0008, px) * .55;
    c *= 1. + amount * .30 * k; rough *= 1. + amount * .55 * k; n = normalize(n + normalize(normalMatrix * cross(g, f)) * k * amount * .085); }
  float edge = 1. - clamp(abs(dot(n, v)), 0., 1.); if (uWay.w > .5) { vec3 deep = c * c / max(dot(c, vec3(.2126, .7152, .0722)), .02); c = mix(mix(c, deep, .45) * 1.25, deep * .3, edge * edge); }
  float flake = uCoat.z * front * smoothstep(.0011, .0003, px); if (flake > 0.) { vec2 q = vAt.xy * 2300. + vAt.z * 1700., i = floor(q); vec3 t = vec3(gHash(i), gHash(i + 41.7), gHash(i + 19.3)) - .5; n = normalize(n + t * .10 * flake); c *= 1. + t.x * .5 * flake; }
  c = mix(uDark, c, front); metal = mix(uDeep.x, metal, front); rough = mix(uDeep.y, rough, front); gLac = mix(uDeep.zw, uCoat.xy, front); gPull = vec4(normalize(normalMatrix * g), uWay.y * front); gWeather(c, metal, rough);
}`;
function metal(f) {
  const p = f.pocket ? finish(f.pocket) : f, m = new T.MeshPhysicalMaterial({ color: f.color, metalness: f.metal, roughness: f.rough, clearcoat: 1, clearcoatRoughness: .04, anisotropy: .5 }), dark = new T.Color(p.color);
  const u = { uWay: { value: new T.Vector4(f.way, f.pull, f.grain, f.candy) }, uDeep: { value: new T.Vector4(p.metal, p.rough, p.coat, p.haze) }, uCoat: { value: new T.Vector4(f.coat, f.haze, f.flake, f.pocket ? 1 : 0) }, uDark: { value: dark } };
  m.onBeforeCompile = s => { Object.assign(s.uniforms, u); base(s); s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>' + METAL).replace('#include <lights_physical_fragment>', `gMetal(diffuseColor.rgb, metalnessFactor, roughnessFactor, normal, normalize(vViewPosition));
#include <lights_physical_fragment>
    material.clearcoat = gLac.x; material.clearcoatRoughness = clamp(gLac.y + geometryRoughness, .045, 1.); { vec3 b = normalize(gPull.xyz - normal * dot(gPull.xyz, normal) + 1e-5); material.anisotropy = gPull.w; material.alphaT = mix(pow2(material.roughness), 1., pow2(gPull.w)); material.anisotropyB = b; material.anisotropyT = cross(b, normal); }`).replace('#include <aomap_fragment>', SHADE); calm(s); lit(s); };
  m.customProgramCacheKey = () => 'rim metal'; m.userData.moves = true; return m;
}
// The same paints the body can have, carbon weave among them.
function painted(f) {
  const c = new T.Color(f.color), m = new T.MeshPhysicalMaterial({ color: f.color, metalness: .4, roughness: .34, clearcoat: 1, clearcoatRoughness: .03 }); m.onBeforeCompile = s => { base(s); s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>' + HEAD).replace('#include <lights_physical_fragment>', 'gWeather(diffuseColor.rgb, metalnessFactor, roughnessFactor);\n#include <lights_physical_fragment>').replace('#include <aomap_fragment>', SHADE); calm(s); lit(s); };
  m.customProgramCacheKey = () => 'rim paint'; m.userData.moves = true; const p = finished(m, { hue: { value: new T.Vector4(c.r, c.g, c.b, PAINTS.indexOf(f.paint) + 1.5) } }, 'kind = int(floor(hue.a + .01)); tone = vec4(hue.rgb, 1.);', 'rim'), all = p.onBeforeCompile, fine = { value: f.fine ?? 1 };
  // The patterns are drawn for bodywork: on a wheel the cloth is finer and the chips are smaller.
  p.onBeforeCompile = s => { all(s); s.uniforms.fine = fine; const at = s.fragmentShader.indexOf('float gCoat = 0.'), end = s.fragmentShader.indexOf('#ifndef USE_CLEARCOAT', at); s.fragmentShader = s.fragmentShader.slice(0, at) + 'vec3 gAt = vAt * fine;\n' + s.fragmentShader.slice(at, end).replace(/\bvAt\b/g, 'gAt') + s.fragmentShader.slice(end); s.fragmentShader = s.fragmentShader.replace('void main() {', 'uniform float fine;\nvoid main() {'); }; return p;
}
// Bolts, hat, pads and calipers: what each spot is made of comes with its points, and what the player picked fills in the rest.
function parts(f) {
  const m = new T.MeshPhysicalMaterial({ color: f.color, metalness: f.metal, roughness: f.rough, clearcoat: 1, clearcoatRoughness: Math.max(.045, f.haze) }), coat = { value: f.coat };
  m.onBeforeCompile = s => { s.uniforms.uCoat = coat; base(s, '\nattribute vec3 tint, stuff;', ' varying vec3 vTint, vStuff;', ' vTint = tint; vStuff = stuff;'); s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>${HEAD}\nvarying vec3 vTint, vStuff; uniform float uCoat;`).replace('#include <lights_physical_fragment>', `if (vTint.x >= 0.) { diffuseColor.rgb = vTint; metalnessFactor = vStuff.x; roughnessFactor = vStuff.y; } gWeather(diffuseColor.rgb, metalnessFactor, roughnessFactor);\n#include <lights_physical_fragment>\nmaterial.clearcoat = vTint.x >= 0. ? vStuff.z : uCoat;`).replace('#include <aomap_fragment>', SHADE); calm(s); lit(s); };
  m.customProgramCacheKey = () => 'rim parts'; m.userData.moves = true; return m;
}
// Carbon-ceramic: chopped fibre in a dark matrix, drilled in rows that spiral outwards, dull where the pads never reach.
let chips; function fibre() {
  if (chips) return chips; const N = 512, h = new Float32Array(N * N).fill(.5); let seed = 11; const rnd = () => (seed = seed * 16807 % 2147483647) / 2147483647;
  for (let i = 0; i < 2600; i++) { const a = rnd() * Math.PI, l = 14 + rnd() * 34, w = 1.5 + rnd() * 2.6, x = rnd() * N, y = rnd() * N, v = rnd(), c = Math.cos(a), s = Math.sin(a), m = Math.ceil(l + w); for (let q = -m; q <= m; q++) for (let p = -m; p <= m; p++) { const u = p * c + q * s, t = q * c - p * s; if (Math.abs(u) < l && Math.abs(t) < w) h[((y + q | 0) + N) % N * N + ((x + p | 0) + N) % N] = v * (1 - .25 * Math.abs(t) / w) + .04 * (rnd() - .5); } }
  const px = new Uint8Array(N * N); for (let i = 0; i < px.length; i++) px[i] = Math.max(0, Math.min(255, h[i] * 255)); chips = new T.DataTexture(px, N, N, T.RedFormat); chips.wrapS = chips.wrapT = T.RepeatWrapping; chips.generateMipmaps = true; chips.minFilter = T.LinearMipmapLinearFilter; chips.magFilter = T.LinearFilter; chips.anisotropy = 8; chips.unpackAlignment = 1; chips.needsUpdate = true; return chips;
}
let ring; function rotor() {
  if (ring) return ring; const m = ring = new T.MeshStandardMaterial({ color: 0xffffff, metalness: .35, roughness: .4 });
  m.onBeforeCompile = s => { s.uniforms.chips = { value: fibre() }; base(s); s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>${HEAD}\nuniform sampler2D chips;`).replace('#include <lights_physical_fragment>', `{ float R = length(vAt.xy), px = length(fwidth(vAt.xy)) + 1e-6, flat_ = step(.9, abs(vFace.z)), k = (R - .1265) / .0125, row = floor(k), a = atan(vAt.y, vAt.x) / 6.2831853 * 20. + row * .29 * sign(vAt.x * 0. + 1.);
      vec2 d = vec2((fract(a) - .5) * 6.2831853 / 20. * R, (fract(k) - .5) * .0125); float r = length(d), on = flat_ * step(0., row) * step(row, 4.), hole = on * clamp(.5 + (.0031 - r) / px, 0., 1.), rim = on * (1. - hole) * smoothstep(.0043 + px, .0034, r) * smoothstep(.002, .0007, px);
      float t = texture2D(chips, vAt.xy / .085).r, band = smoothstep(.1175, .1185, R) * smoothstep(.1955, .1945, R) * flat_; vec3 c = vec3(.047, .047, .048) + vec3(.150, .148, .143) * t * t; c *= mix(.6, 1., band) * (1. - .97 * hole); diffuseColor.rgb = c; roughnessFactor = mix(.75, mix(.46, .30, t), band); roughnessFactor = mix(roughnessFactor, 1., hole); metalnessFactor *= band * (1. - hole);
      vec3 lean = vec3(d.y * vAt.xy / R + d.x * vec2(-vAt.y, vAt.x) / R, 0.) / max(r, 1e-5); normal = normalize(normal - normalize(normalMatrix * lean + 1e-6) * rim * .7); vec3 w = diffuseColor.rgb; float e = 0.; gWeather(w, e, roughnessFactor); diffuseColor.rgb = mix(w, c, gAir.z); }\n#include <lights_physical_fragment>`).replace('#include <aomap_fragment>', SHADE); calm(s); lit(s); };
  m.customProgramCacheKey = () => 'rim disc'; m.userData.moves = true; return m;
}

// Materials are shared by every corner that wants the same one. A few that nobody uses any more are kept, as the next click is often back.
const pool = new Map(); let clock = 0;
function take(kind, f) { const key = kind + JSON.stringify(f); let e = pool.get(key); if (!e) { pool.set(key, e = { m: kind === 'parts' ? parts(f) : f.paint ? painted(f) : metal(f), users: 0 }); e.m.userData.pool = e; } e.users++; e.at = ++clock; return e.m; }
function drop(m) { const e = m?.userData.pool; if (!e || --e.users > 0) return; const idle = [...pool].filter(([, e]) => e.users <= 0); if (idle.length > 12) { idle.sort((a, b) => a[1].at - b[1].at); const [key, old] = idle[0]; pool.delete(key); old.m.dispose(); } }

// ---- One corner.
const heapGeometry = () => { const g = new T.BufferGeometry(); g.boundingSphere = new T.Sphere(new T.Vector3(), .45); return g; };
// Shows what a heap holds. Its arrays are handed over once and refilled after that; only when one grew does the graphics card get new ones.
function show(g, h, names) { if (h.grew || !g.index) { if (g.index) g.dispose(); for (const [n, k] of names) { const a = new T.BufferAttribute(h[n === 'position' ? 'pos' : n === 'normal' ? 'nor' : n], k); a.setUsage(T.DynamicDrawUsage); g.setAttribute(n, a); } g.setIndex(new T.BufferAttribute(h.idx, 1)); g.index.setUsage(T.DynamicDrawUsage); h.grew = false; } else { for (const [n] of names) g.attributes[n].needsUpdate = true; g.index.needsUpdate = true; } g.setDrawRange(0, h.t * 3); }
const NONE = new T.BufferGeometry(), PLAIN = [['position', 3], ['normal', 3], ['cut', 2]], FULL = [...PLAIN, ['tint', 3], ['stuff', 3]], BLANK = new T.MeshBasicMaterial(), RUBBER = { color: 0x1c1c1d, metalness: 0, roughness: .8 };
const linear = (f, k = 1) => { const c = new T.Color(f.color); return [c.r * k, c.g * k, c.b * k, f.metal, Math.max(.1, f.rough), f.coat]; };

export class RimCorner {
  // end: 'front' or 'rear'; side: 'left' or 'right' of the car. `arch`: the wheel openings of a RealCar, so that no rubber is drawn outside them.
  // What has a direction (swept spokes, tread, where the caliper sits) is mirrored on the right, what carries letters (the tire's walls, the hub of a straight style) is not.
  constructor(end = 'front', side = 'left', arch = null) {
    this.end = end; this.side = side; this.arch = arch && { carAt: arch.carAt, carUp: arch.carUp, carBack: arch.carBack, archF: arch.archF, archR: arch.archR, well: { value: new T.Vector4(9, 9, 0, 0) } }; this.near = true; this.keys = {}; this.group = new T.Group(); this.spin = new T.Group(); this.fixed = new T.Group(); this.group.add(this.spin, this.fixed); const metal = this.metal = new T.Group(), hold = this.hold = new T.Group(); this.spin.add(metal); this.fixed.add(hold); if (side === 'right') metal.scale.x = hold.scale.x = -1;
    const mesh = (to, name, cast, g = heapGeometry()) => { const m = new T.Mesh(g, BLANK); m.name = 'rim ' + name; m.castShadow = cast; m.receiveShadow = true; m.visible = false; to.add(m); return m; };
    this.parts = { face: mesh(metal, 'face', true), lip: mesh(metal, 'lip', true), barrel: mesh(metal, 'barrel', true), bits: mesh(metal, 'bits', false), disc: mesh(metal, 'disc', false), caliper: mesh(hold, 'caliper', false, NONE), side: mesh(this.spin, 'side', true, NONE), tread: mesh(metal, 'tread', true, NONE), back: mesh(this.spin, 'back', false, NONE), rubber: mesh(this.spin, 'rubber', true) };
    this.drum = new S.Heap(4096); this.bits = new S.Heap(9000, 14000); this.disc = new S.Heap(3400); this.rubber = null; this.own = [];
  }
  // styleData: from loadStyle. info: from corner() in wheelFit.js. look: { face, barrel, lip, caliper, bolts, tire, letters, stretch }.
  // Only what changed is worked out again.
  set(style, info, look = {}) {
    const { keys, parts: P, near } = this, head = style.head, f = finish(look.face ?? head.finish), pocket = f.pocket, bar = look.barrel != null ? finish(look.barrel) : pocket ? finish(pocket) : head.valve ? FINISHES['satin-black'] : f, lip = look.lip != null ? finish(look.lip) : head.multi ? FINISHES.polished : pocket ? PLAINER.turned : f, bolts = finish(look.bolts ?? 'hardware'), caliper = finish(look.caliper ?? 'red');
    this.info = info; this.style = style; this.look = look; if (this.arch && info.well) this.arch.well.value.fromArray(info.well); const d = info.rimR - S.SEAT, zl = info.lip, zo = info.face, depth = info.depth, now = (k, ...v) => { const s = v.join(); if (keys[k] === s) return false; keys[k] = s; return true; };
    const mat = (mesh, kind, f) => { const m = take(kind, f); if (mesh.material !== m) { drop(mesh.material); mesh.material = m; } else drop(m); };
    mat(P.face, 'metal', f); mat(P.lip, 'metal', lip); mat(P.barrel, 'metal', bar); mat(P.bits, 'parts', bolts); mat(P.caliper, 'parts', caliper); P.disc.material = rotor();

    P.face.scale.x = this.side === 'right' && !head.swept ? -1 : 1; // a face with no direction may carry letters: it is not mirrored
    if (now('style', style.id)) { const g = P.face.geometry, n = style.n * 3; g.dispose(); for (const [k, a] of [['position', 3], ['normal', 3]]) g.setAttribute(k, new T.BufferAttribute(new Float32Array(n), a).setUsage(T.DynamicDrawUsage)); g.setAttribute('cut', style.cuts); keys.face = keys.level = null; }
    if (now('face', d, depth, zo)) { const { position, normal } = P.face.geometry.attributes; S.reshape(style, { depth, d, face: zo }, position.array, normal.array); position.needsUpdate = normal.needsUpdate = true; }
    if (now('level', near)) { P.face.geometry.setIndex(near ? style.near : style.far); keys.drum = keys.bits = keys.disc = null; }

    const same = P.lip.material === P.barrel.material, back = zo + Math.min(S.backAt(head, .238, depth), head.multi ? -.018 : -.012), clamps = head.faceBolts, seg = near ? 128 : 32, fine = near ? 3 : 1;
    if (now('drum', style.id, zl, zo, back, d, info.rimWidth)) { const h = this.drum.clear(), p = S.drum({ zl, zo, back, d, seat: info.rimWidth / 2, multi: head.multi, seg: fine }); h.turn(p.lip, seg); if (clamps) h.turn(S.clampRing(zl, d, fine), seg, { shade: 1 }); this.lipTris = h.t; h.turn(p.barrel, seg); show(P.lip.geometry, h, PLAIN); const g = P.barrel.geometry; for (const [n] of PLAIN) g.setAttribute(n, P.lip.geometry.attributes[n]); g.setIndex(P.lip.geometry.index); }
    P.lip.geometry.setDrawRange(0, (same ? this.drum.t : this.lipTris) * 3); P.barrel.geometry.setDrawRange(this.lipTris * 3, (this.drum.t - this.lipTris) * 3);

    const { scale: k, z } = info.brake, hubZ = info.hub ?? zo - depth, under = Math.min(zo + S.backAt(head, .07, depth) + .003, hubZ - .015), t = .034;
    if (now('bits', style.id, zl, zo, hubZ, d, k, z, under, f.color, f.rough)) {
      const h = S.hat(this.bits.clear(), { z, k, t, top: Math.max(under, z + .012), far: !near, seg: near ? 72 : 28 });
      if (near) { // bolts of the hub, of the lip and of the clamp ring; the cap; the valve
        if (head.lock) h.put(S.lock(), { z: hubZ - .008, look: S.PICKED }); else { for (let i = 0; i < 5; i++) { const a = Math.PI / 2 - Math.PI / 5 - i * Math.PI * .4; h.put(S.lug(), { x: .056 * Math.cos(a), y: .056 * Math.sin(a), z: hubZ - .0165, a, shade: .8, look: S.PICKED }); } h.put(S.cap(this.side === 'right'), { z: hubZ - .0035, look: linear(pocket ? finish(pocket) : f) }); }
        if (head.bolts) { const r = S.sized(head.boltsAt ?? .2140, d); for (let i = 0; i < head.bolts; i++) { const a = Math.PI / 2 - (i + .5) / head.bolts * Math.PI * 2; h.put(S.bolt(), { x: r * Math.cos(a), y: r * Math.sin(a), z: zo + .0001, k: .72, a, look: S.STEEL }); } }
        if (clamps) { const [n, R] = clamps, r = S.sized(R, d); for (let i = 0; i < n; i++) { const a = i / n * Math.PI * 2; h.put(S.bolt(), { x: r * Math.cos(a), y: r * Math.sin(a), z: zl + .0051, k: .92, a, look: S.STEEL }); } }
        const a = style.valve, r = S.sized(head.valve ? head.valve[0] : head.multi ? .2325 : .2392, d); h.put(S.valve(), { x: r * Math.cos(a), y: r * Math.sin(a), z: head.valve ? zo - .016 : head.multi ? zo - .006 : Math.min(zo - .006, back + .010), shade: .8 });
      } else if (!head.lock) h.turn([[.030, hubZ - .001, 0, 1], [0, hubZ, 0, 1]], 16, { look: linear(f) }); else h.turn(S.round([[.040, hubZ - .012, 0], [.036, hubZ + .015, .002], [0, hubZ + .013, 0]], 1), 16, { look: S.PICKED });
      show(P.bits.geometry, h, FULL);
    }
    if (now('disc', k, z)) { const h = this.disc.clear(), n = near ? 120 : 28; if (!near) h.turn([[.196, z - t / 2, 1, 0], [.196, z + t / 2, 1, 0], [.196, z + t / 2, 0, 1], [.1125, z + t / 2, 0, 1]], n, { shade: .58, k }); else for (const [a, b, s] of [[t / 2 - .0095, t / 2, .58], [-t / 2, -t / 2 + .0095, .22]]) h.turn(S.round(S.discRing(.196, .1125, z + a, z + b)), n, { shade: s, k }); show(P.disc.geometry, h, PLAIN); }
    if (blocks) { P.caliper.geometry = blocks[this.end][!near ? 'far' : this.side === 'right' ? 'right' : 'near']; const h = this.hold; h.scale.set(this.side === 'right' ? -k : k, k, 1); h.position.z = z; P.caliper.rotation.z = (this.end === 'front' ? -72 : 72) * Math.PI / 180; }

    // The tire keeps its own shape and pictures (tireKit.js). Where a car has arches, each car needs materials that know them.
    const kind = look.tire ?? 'street', stretch = look.stretch ?? 0, dims = { R: info.R, rimR: info.rimR, width: info.tireWidth, rimWidth: info.rimWidth, stretch };
    if (near) { if (now('tire', kind, info.R, info.rimR, info.tireWidth, info.rimWidth, stretch)) { const was = this.tire, t = this.tire = tireGeometry(kind, dims, { into: was }); if (was && was !== t) disposeTire(was); for (const n of ['side', 'tread', 'back']) P[n].geometry = t[n]; }
      const own = look.letters != null && kind in LETTERS; // letters in a colour of the player's own need a wall of their own
      if (now('rubber', kind, own)) { this.shed(); keys.letters = null; const m = { ...tireMaterials(kind) }; if (own) { m.side = this.wall = ownWall(kind); if (!this.arch) this.keep(m.side); } for (const n of ['side', 'tread', 'back']) P[n].material = this.arch ? this.keep(tucked(copy(m[n] ?? m.side), this.arch)) : m[n] ?? m.side; }
      if (own && now('letters', look.letters)) this.wall.paintLetters(look.letters === 'off' ? null : look.letters); }
    else if (now('plain', info.R, info.rimR, info.tireWidth, zl)) { const h = (this.rubber ??= new S.Heap(700)).clear().turn(S.plainTire({ R: info.R, rimR: info.rimR + .01, width: info.tireWidth, zl: info.rimWidth / 2 }), 36, { shade: .8 }); show(P.rubber.geometry, h, PLAIN); P.rubber.material = this.plain ??= (m => this.arch ? tucked(m, this.arch) : m)(new T.MeshStandardMaterial(RUBBER)); }
    for (const n in P) P[n].visible = near ? n !== 'rubber' && !(n === 'barrel' && same) : !['side', 'tread', 'back'].includes(n) && !(n === 'barrel' && same); return this;
  }
  // From afar: about 8,000 triangles instead of some 90,000. Works out what is missing from the last settings.
  detail(near) { if (this.near === near) return; this.near = near; if (this.style) this.set(this.style, this.info, this.look); }
  keep(m) { this.own.push(m); return m; } shed() { for (const m of this.own) m.dispose(); this.own.length = 0; }
  get triangles() { let n = 0; for (const m of Object.values(this.parts)) if (m.visible && m.geometry?.index) n += Math.min(m.geometry.index.count, m.geometry.drawRange.count) / 3; return n; }
  dispose() { const P = this.parts; this.shed(); this.plain?.dispose(); if (this.tire) disposeTire(this.tire); for (const n of ['face', 'lip', 'barrel', 'bits', 'disc', 'rubber']) P[n].geometry.dispose(); for (const n of ['face', 'lip', 'barrel', 'bits', 'caliper']) drop(P[n].material); this.group.removeFromParent(); this.style = null; }
}

// ---- A whole car.
// A tire that comes up past the edge of its opening goes up behind the fender, at its full height: only what would stand out through the bodywork there is moved in under it. (Making it smaller instead, as realCar.js does with the car's own thin
// overlap, took the top off the tires of lowered cars and left the rim bare.) well: how far out the fender stands 8 and 64 mm above the edge, and a body kit's own opening: how much higher its centre is, and its radius (0: as the car has it).
function tucked(m, arch) {
  const own = m.onBeforeCompile, was = m.customProgramCacheKey(); m.onBeforeCompile = function (s, r) { own.call(this, s, r); Object.assign(s.uniforms, arch); s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nuniform vec3 carAt, carUp, carBack, archF, archR; uniform vec4 well;').replace('#include <project_vertex>', `#include <project_vertex>
      { vec3 q = (modelMatrix * vec4(transformed, 1.)).xyz - carAt, side = cross(carUp, carBack); float y = dot(q, carUp), z = dot(q, carBack), x = dot(q, side); bool f = z < 0.; vec3 a = f ? archF : archR; y -= a.x + well.z; z -= a.y; float edge = well.w > 0. ? well.w : a.z, over = length(vec2(y, z)) - edge;
        if (y > -.12 && over > 0.) { float out_ = abs(x) - mix(well.x, well.y, clamp((over - .008) / .056, 0., 1.)); vec3 by = side * -sign(x) * max(out_, 0.) * smoothstep(0., .006, over); if (over > .075) by += (carUp * y + carBack * z) * ((edge + .075) / (over + edge) - 1.); // deeper than any fender: a hard landing
          mvPosition.xyz += mat3(viewMatrix) * by; gl_Position = projectionMatrix * mvPosition; } }`); };
  m.customProgramCacheKey = () => was + 'tucked'; m.userData.moves = true; return m;
}
// Another of the same material. three.js leaves the changes to the shader out, and would write the notes kept with it out as text.
function copy(m) { const notes = m.userData; m.userData = {}; const c = m.clone(); m.userData = notes; c.onBeforeCompile = m.onBeforeCompile; c.customProgramCacheKey = m.customProgramCacheKey; return c; }

const OUT = [new T.Matrix4().makeBasis(new T.Vector3(0, 0, 1), new T.Vector3(0, 1, 0), new T.Vector3(-1, 0, 0)), new T.Matrix4().makeBasis(new T.Vector3(0, 0, -1), new T.Vector3(0, 1, 0), new T.Vector3(1, 0, 0))]; // rim space on the left and on the right of a car
const SINK = .006; // how far the weight of the car presses its tires flat, metres
class Dressed {
  constructor(car, id, mods) { this.car = car; this.id = id; this.mods = mods; this.near = true; this.corners = null; this.asked = 0; }
  // Takes effect at once when the style is here already. Otherwise the car keeps what it has until the style has come; resolves to whether it did.
  set(rims) {
    this.want = rims = rims?.style ? cleanRims(this.id, rims, this.mods) : null; if (!rims?.style) { this.bare(); return Promise.resolve(true); } const st = styleOf(rims.style); if (st && blocks) { this.put(st, rims); return Promise.resolve(true); }
    const n = ++this.asked; return loadStyle(rims.style).then(st => { if (n === this.asked && this.want === rims && st) this.put(st, rims); return !!st; });
  }
  put(style, rims) {
    this.asked++; if (!this.corners) this.mount(); this.infos = { front: fitted(this.id, rims, 'front', this.mods), rear: fitted(this.id, rims, 'rear', this.mods) }; const mine = this.car.look, paint = mine?.caliper != null ? [mine.caliper, PAINTS[(mine.caliperFin || 1) - 1]] : 'red';
    this.corners.forEach((c, i) => {
      const end = i < 2 ? 'front' : 'rear', left = i % 2 === 0, info = this.infos[end], e = rims[end] ?? {}, g = this.car.wheels[i], was = this.was[i];
      c.near = this.near && c.close !== false; c.set(style, info, { face: rims.face, barrel: rims.barrel, lip: rims.lip, bolts: rims.bolts, caliper: rims.caliper ?? paint, tire: e.tire, letters: rims.letters, stretch: e.stretch });
      // The car's own update() moves these groups by the numbers it finds here, so steering, springs and rolling go on as before.
      g.userData.x = info.x; g.userData.radius = info.R; g.userData.ratio = was.ratio * was.radius / info.R;
      const lean = info.camber ?? 0, hub = info.hub ?? 0, hx = left ? -hub : hub, t = c.tilt, sink = Math.max(.002, SINK - Math.abs(lean) * .03); // it leans about the hub; the middle of the rim stays at the tire's own height, and the tire kit presses the low side flat
      t.rotation.z = left ? lean : -lean; t.position.set(hx, hub * Math.sin(Math.abs(lean)) - sink, 0); c.seat.position.x = -hx; c.sink = sink; if (c.tire) loadTire(c.tire, sink);
    });
  }
  mount() {
    const car = this.car; this.was = car.wheels.map(g => ({ ...g.userData, shown: g.children.map(x => [x, x.visible]) })); this.corners = car.wheels.map((g, i) => {
      const left = i % 2 === 0, c = new RimCorner(i < 2 ? 'front' : 'rear', left ? 'left' : 'right', car.arch), tilt = c.tilt = new T.Group(), seat = c.seat = new T.Group(); c.group.matrixAutoUpdate = false; c.group.matrix.copy(OUT[+!left]); seat.add(c.group); tilt.add(seat); for (const x of g.children) x.visible = false; g.add(tilt);
      const roll = c.spin.rotation, way = left ? -1 : 1; roll.z = way * (g.userData.spin.rotation.x ?? 0); g.userData.spin = { rotation: { get x() { return way * roll.z; }, set x(a) { roll.z = way * a; } } }; return c; });
  }
  // The light version, for cars in the distance.
  detail(near) { this.near = near; this.corners?.forEach(c => c.detail(near && c.close !== false)); }
  // The same for one wheel, 0 to 3: those on the far side of the car need not be drawn in full. Returns whether that changed anything.
  close(i, near) { const c = this.corners?.[i]; if (!c || (c.close !== false) === near) return false; c.close = near; c.detail(this.near && near); return true; }
  bare() { this.asked++; if (!this.corners) return; this.corners.forEach((c, i) => { c.dispose(); c.tilt.removeFromParent(); const g = this.car.wheels[i], { shown, ...was } = this.was[i]; was.spin.rotation.x = g.userData.spin.rotation.x; Object.assign(g.userData, was); for (const [x, on] of shown) x.visible = on; }); this.corners = this.infos = null; }
  undress() { this.want = null; this.bare(); worn.delete(this.car); }
}
const worn = new WeakMap();
// Puts rims on a RealCar, or takes them off again (null). `id` and the parts fitted (`mods`) are needed when the car does not carry its own spec.
export async function dress(car, rims, id = car.spec?.id, mods = car.spec?.mods) { let k = worn.get(car); if (!k) worn.set(car, k = new Dressed(car, id, mods)); else k.mods = mods; await k.set(rims); return k; }
export function undress(car) { worn.get(car)?.undress(); }
