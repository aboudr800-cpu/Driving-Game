// The cabin in other colours and materials. Which triangle belongs to which part comes from src/interiors (made by tools/interiors/zones.py); the colours are laid on by the car's own materials,
// so its lighting, shadows, creases, icons and stitches stay what they were. Nothing is touched until something is chosen, and undress() puts everything back.
import * as T from 'three';
import { bytes } from './bytes.js';
import { once } from './stock.js';
import { cleanInterior, material, painted, ZONES } from './interiors/sets.js';
import WEAVES from './interiors/weaves.webp';
export * from './interiors/sets.js';

const FILES = import.meta.glob('./interiors/*.bin', { query: '?inline', import: 'default', eager: true }), maps = {}, seams = {}, lifts = {}, N = 512, ROWS = 9, SLICE = 4, SIZE = ZONES.length + 1;
const rest = () => new Promise(r => setTimeout(r));

// Which zone every triangle is in: one byte with zone and marks, one for how light the ground of its panel is, and one with more marks.
const loadZones = once('cabin', async id => {
  const buf = await new Response(new Blob([await bytes(FILES[`./interiors/${id}.bin`])]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer(), size = new DataView(buf).getUint32(0, true), head = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 4, size)));
  seams[id] = new T.Vector3(...head.seam ?? [0, 0, 0]); lifts[id] = head.lift ?? []; maps[id] = new Map(head.parts.map(p => [p.part, { mark: new Uint8Array(buf, 4 + size + p.at, p.tris), tone: new Uint8Array(buf, 4 + size + p.at + p.tris, p.tris), more: new Uint8Array(buf, 4 + size + p.at + p.tris * 2, p.tris) }]));
});

// Leather grain, holes, nap, weave and so on, one layer each: slope in the first two numbers, light and dark in the third, height in the last. Shared by every car.
const weave = { value: null };
const loadWeaves = once('weaves', async () => {
  const pic = await createImageBitmap(new Blob([await bytes(WEAVES)], { type: 'image/webp' }), { colorSpaceConversion: 'none' }), c = document.createElement('canvas'); c.width = N * 2; c.height = N; const x = c.getContext('2d', { willReadFrequently: true }), out = new Uint8Array(N * N * 4 * ROWS), wrap = N - 1;
  // A little at a time, so that the picture keeps moving; more at once where the pictures take long anyway, or it would never end.
  let since = performance.now(), slice = SLICE; for (let k = 0; k < ROWS; k++) {
    x.drawImage(pic, 0, -k * N); const d = x.getImageData(0, 0, N * 2, N).data, h = (i, j) => d[((j & wrap) * N * 2 + (i & wrap)) * 4]; let o = k * N * N * 4;
    for (let j = 0; j < N; j++) { if (performance.now() - since > slice) { const was = performance.now(); await rest(); since = performance.now(); slice = Math.max(SLICE, (since - was) / 3); } for (let i = 0; i < N; i++) { const u = (h(i - 1, j) - h(i + 1, j)) / 96, v = (h(i, j - 1) - h(i, j + 1)) / 96, l = Math.sqrt(u * u + v * v + 1); out[o++] = (u / l * .5 + .5) * 255 + .5; out[o++] = (v / l * .5 + .5) * 255 + .5; out[o++] = d[(j * N * 2 + N + i) * 4]; out[o++] = h(i, j); } }
  }
  pic.close(); const t = new T.DataArrayTexture(out, N, N, ROWS); t.wrapS = t.wrapT = T.RepeatWrapping; t.minFilter = T.LinearMipmapLinearFilter; t.magFilter = T.LinearFilter; t.generateMipmaps = true; t.anisotropy = 8; t.needsUpdate = true; weave.value = t;
});

// The same mesh with its zones written on it. Where two zones meet, the corners they share are doubled, so that no colour runs across the seam.
const worn = new WeakMap();
function zoned(geo, { mark, tone, more: also }, lift) {
  if (worn.has(geo)) return worn.get(geo); const { tris } = geo.userData.cut ?? geo.userData.from ?? {}; if (tris) [mark, tone, also] = [mark, tone, also].map(l => Uint8Array.from(tris, t => l[t])); // only a piece of the part (pieces.js), or what a body kit has left of it (kits.js)
  const I = geo.index.array, n = geo.attributes.position.count, key = new Int32Array(n).fill(-1), more = [], extra = new Map(), J = new Uint32Array(I.length);
  for (let t = 0; t < mark.length; t++) { const k = mark[t] | tone[t] << 8 | also[t] << 16; for (let c = 0; c < 3; c++) { const v = I[t * 3 + c]; if (key[v] < 0) key[v] = k; let to = v; if (key[v] !== k) { const id = v * 1048576 + k; to = extra.get(id); if (to === undefined) { to = n + more.length; extra.set(id, to); more.push([v, k]); } } J[t * 3 + c] = to; } }
  const all = n + more.length, g = new T.BufferGeometry(), P = geo.attributes.position.array, pos = new Float32Array(all * 3), S = geo.attributes.normal.data.array, nor = new Int8Array(all * 4), U = geo.attributes.uv?.array, uv = U && new Float32Array(all * 2), cabin = new Uint8Array(all * 4);
  pos.set(P); nor.set(S.subarray(0, n * 4)); uv?.set(U.subarray(0, n * 2)); const put = (i, k) => { cabin[i * 4] = k & 15; cabin[i * 4 + 1] = k >> 4 & 15; cabin[i * 4 + 2] = k >> 8 & 255; cabin[i * 4 + 3] = k >> 16; }; for (let i = 0; i < n; i++) put(i, Math.max(0, key[i]));
  more.forEach(([v, k], m) => { const i = n + m; for (let c = 0; c < 3; c++) pos[i * 3 + c] = P[v * 3 + c]; for (let c = 0; c < 4; c++) nor[i * 4 + c] = S[v * 4 + c]; if (uv) { uv[i * 2] = U[v * 2]; uv[i * 2 + 1] = U[v * 2 + 1]; } put(i, k); });
  // The seat was shaded under a sheet of lettering that is gone now.
  for (const [x, y, z, r, light] of lift) for (let i = 0; i < all; i++) { if ((cabin[i * 4] !== 1) || nor[i * 4 + 3] >= light) continue; const d = Math.hypot(pos[i * 3] - x, pos[i * 3 + 1] - y, pos[i * 3 + 2] - z) / r; if (d < 1.6) nor[i * 4 + 3] += (light - nor[i * 4 + 3]) * Math.min(1, (1.6 - d) / .5); }
  g.setAttribute('position', new T.BufferAttribute(pos, 3)); const both = new T.InterleavedBuffer(nor, 4); g.setAttribute('normal', new T.InterleavedBufferAttribute(both, 3, 0, true)); g.setAttribute('shade', new T.InterleavedBufferAttribute(both, 1, 3, true)); if (uv) g.setAttribute('uv', new T.BufferAttribute(uv, 2)); g.setAttribute('cabin', new T.BufferAttribute(cabin, 4));
  g.setIndex(new T.BufferAttribute(all > 65535 ? J : new Uint16Array(J), 1)); g.boundingBox = geo.boundingBox; g.boundingSphere = geo.boundingSphere; g.userData.again = Uint32Array.from(more, m => m[0]); worn.set(geo, g); return g; // `again`: which corner each of the doubled ones is a copy of (doors.js)
}

const HEAD = `
flat varying vec4 vCabin; uniform vec3 cSeam; uniform vec4 cTone[${SIZE}], cFeel[${SIZE}], cMore[${SIZE}]; uniform highp sampler2DArray cWeave;
// One look at the weave, laid flat onto the side the surface faces, or mixed from two or three sides where it turns the corner. d: which way it leans, in the car's directions.
vec2 cLook(vec3 p, vec3 n, float layer, float tile, out vec3 d) {
  vec3 w = abs(n); w *= w; w *= w; w *= w; w = max(w - .02 * (w.x + w.y + w.z), 0.); w /= w.x + w.y + w.z; p /= tile; vec3 px = dFdx(p), py = dFdy(p); vec2 o = vec2(0.); d = vec3(0.); vec4 t;
  if (w.x > .01) { t = textureGrad(cWeave, vec3(p.zy, layer), px.zy, py.zy); d.zy += (t.xy * 2. - 1.) * w.x; o += t.zw * w.x; }
  if (w.y > .01) { t = textureGrad(cWeave, vec3(p.xz, layer), px.xz, py.xz); d.xz += (t.xy * 2. - 1.) * w.y; o += t.zw * w.y; }
  if (w.z > .01) { t = textureGrad(cWeave, vec3(p.xy, layer), px.xy, py.xy); d.xy += (t.xy * 2. - 1.) * w.z; o += t.zw * w.z; }
  return o; }`;
// The colour. What the picture shows beyond the plain ground of its panel stays: icons and metal as they are, creases and shading as lighter and darker of the new colour, drawn stitches as thread.
const COLOUR = `#include <color_fragment>
  vec3 cWas = diffuseColor.rgb; float cLoose = 0.; int cZone = int(vCabin.x + .5), cMark = int(vCabin.y + .5), cAlso = int(vCabin.w + .5); float cOn = 0., cRough = 0., cMetal = 0., cSheen = 0., cJoin = 1.; vec3 cLean = vec3(0.); bool cFlat = false;
  if ((cAlso & 4) != 0) { float up = vAt.y - cSeam.z, line = max(fwidth(up), .0008); cZone = int((up > 0. ? cSeam.y : cSeam.x) + .5); cJoin = smoothstep(line * .5, line * 1.6, abs(up)); }
  { bool thread = (cMark & 1) != 0, cloth = (cMark & 2) != 0; vec4 t = cTone[cZone]; vec3 was = diffuseColor.rgb; float ground = pow(vCabin.z / 255., 2.2), light = ground, bright = ground;
  #ifdef USE_MAP
    light = dot(sampledDiffuseColor.rgb, vec3(.2126, .7152, .0722)); bright = max(sampledDiffuseColor.r, max(sampledDiffuseColor.g, sampledDiffuseColor.b));
  #endif
    float sewn = thread ? smoothstep(.05, .24, bright) : 0.; if (t.a > .5) {
      vec4 feel = cFeel[cZone], more = cMore[cZone]; vec3 c = t.rgb; float l = dot(c, vec3(.2126, .7152, .0722)); vec2 look = vec2(.5); if (feel.x == 1. && (cAlso & 2) != 0) feel.x = 0.; /* holes only where someone sits */ if (feel.x > -.5) look = cLook(vAt, normalize(vFace), feel.x, feel.y, cLean); float slow = 0.;
      // No hide is one even colour: over a hand's breadth it is a little lighter here, a little smoother there. Pale suede shows far less of its nap than dark suede does.
      if (feel.x > -.5 && feel.x < 1.5) { more.y *= mix(1., .55, smoothstep(.1, .5, l)); slow = sin(vAt.x * 23. + sin(vAt.z * 17.) * 1.3) * sin(vAt.y * 19. + sin(vAt.x * 13.) * 1.1 + vAt.z * 21.); c *= 1. + slow * .045; } else if (feel.x == 2.) more.y *= mix(1., .4, smoothstep(.1, .45, l));
      // Bundles of carbon shine where they lie across the way you look, so the weave turns over as you move past it.
      else if (feel.x == 4.) { vec3 a = abs(vFace), q = normalize(vViewPosition) * mat3(normalMatrix); vec2 e = a.x > a.y && a.x > a.z ? q.zy : a.y > a.z ? q.xz : q.xy; float over = smoothstep(.4, .6, look.x), lie = mix(e.x, e.y, over); c *= mix(.35, 1.9, pow(1. - min(1., lie * lie * 1.6), 2.)); }
      c *= max(0., 1. + (look.x * 2. - 1.) * more.y);
      if (!cloth && !thread && (cMark & 4) == 0) { float k = clamp(light / max(ground, 1e-4), .05, 2.); c *= mix(1., k, mix(.6, .25, smoothstep(.02, .35, l))); }
      cSheen = more.z;
      float keep = cloth || thread || (cAlso & 1) != 0 || (cMark & 4) != 0 ? 0. : smoothstep(.09 + 2. * ground, .17 + 4. * ground, bright); cOn = 1. - keep; diffuseColor.rgb = mix(c * (.25 + .75 * cJoin), was, keep); cRough = feel.w + (.5 - look.y) * (feel.x > -.5 && feel.x < 1.5 ? .26 : .18) * step(feel.w, .6) * step(.2, feel.w) + slow * .05; cMetal = more.x; cLean *= feel.z * cOn; cFlat = cloth; }
    if (sewn > 0. && cTone[${SIZE - 1}].a > .5) { diffuseColor.rgb = mix(t.a > .5 ? diffuseColor.rgb : was * (1. - sewn), cTone[${SIZE - 1}].rgb * (.55 + .5 * light), sewn); if (cOn < .5) { cOn = sewn; cMetal = 0.; } cRough = mix(cRough > 0. ? cRough : .6, .6, sewn); cLean *= 1. - sewn; } else cLoose = sewn; }`;
const patch = (m, u) => {
  const own = m.onBeforeCompile, key = m.customProgramCacheKey?.() ?? ''; m = Object.assign(m.clone(), { color: m.color, name: m.name, alphaTest: m.alphaTest }); // the colour is shared, as the trim's own follows the paint
  m.onBeforeCompile = s => {
    own(s); Object.assign(s.uniforms, u, { cWeave: weave }); s.vertexShader = s.vertexShader.replace('void main() {', `attribute vec4 cabin; flat varying vec4 vCabin; uniform vec4 cTone[${SIZE}];\nvoid main() {\nvCabin = cabin;`).replace('#include <project_vertex>', '#include <project_vertex>\nif ((int(cabin.w + .5) & 8) != 0 && cTone[int(cabin.x + .5)].a > .5) gl_Position = vec4(0., 0., 2., 1.); // lettering for a black seat goes when the seat gets another cover');
    // The edge of a shadow is softened with a fine pattern, tied to the picture, that nobody sees on black but that draws ribs over light leather. Here it is left out.
    s.fragmentShader = s.fragmentShader.replace('#include <shadowmap_pars_fragment>', () => T.ShaderChunk.shadowmap_pars_fragment.replaceAll('interleavedGradientNoise( gl_FragCoord.xy )', '.15')).replace('void main() {', HEAD + '\nvoid main() {').replace('#include <color_fragment>', COLOUR).replace('#include <roughnessmap_fragment>', '#include <roughnessmap_fragment>\nroughnessFactor = mix(roughnessFactor, cRough, cOn);').replace('#include <metalnessmap_fragment>', '#include <metalnessmap_fragment>\nmetalnessFactor = mix(metalnessFactor, cMetal, cOn);')
      .replace('#include <normal_fragment_maps>', '#include <normal_fragment_maps>\nvec3 cSmooth = cFlat ? nonPerturbedNormal : normal;')
      .replace('#include <clearcoat_normal_fragment_maps>', '#include <clearcoat_normal_fragment_maps>\nif (cOn > .5) { normal = normalize(cSmooth + normalMatrix * cLean); diffuseColor.rgb *= 1. + cSheen * cOn * pow(1. - abs(dot(normal, normalize(vViewPosition))), 3.); }')
      // The one colour for accents (realCar.js) is laid on last. It still goes where the car as built wears it, going by the picture as it was, but gives way wherever a zone has a colour of its own; stitches without one stay with it.
      .replace(/(int kind = 0;)( float lit = dot\(diffuseColor\.rgb[^\n]*? )(diffuseColor\.rgb = mix\(diffuseColor\.rgb, tone\.rgb, tone\.a\);)/, '$1 vec3 cNow = diffuseColor.rgb; diffuseColor.rgb = cWas;$2diffuseColor.rgb = cNow; tone.a *= 1. - cOn * (1. - cLoose); $3')
      // Light bounces about in corners, the more so the lighter they are: a cream seat's folds are warm, not grey.
      .replace('#include <aomap_fragment>', '#include <aomap_fragment>\nif (cOn > .5) { float s = clamp(vShade, 0., 1.), k = mix(.24, 1., s * sqrt(s)); vec3 a = diffuseColor.rgb; reflectedLight.indirectDiffuse *= max(vec3(1.), ((k * (2.0404 * a - .3324) - (4.7951 * a - .6417)) * k + (2.7552 * a + .6903))); }');
    if (!s.fragmentShader.includes('uniform mat3 normalMatrix')) s.fragmentShader = s.fragmentShader.replace('void main() {', 'uniform mat3 normalMatrix;\nvoid main() {');
  };
  m.customProgramCacheKey = () => key + 'cabin'; return m;
};

const _c = new T.Color();
function write(car, id, v) {
  const u = car.cabinWear.uniforms; for (let i = 0; i < SIZE; i++) u.cTone.value[i].w = 0;
  ZONES.forEach(({ id: zone }, k) => { const w = v[zone]; if (!w) return; const i = k + 1, m = material(w.material), flat = painted(id, zone); _c.set(w.color); u.cTone.value[i].set(_c.r, _c.g, _c.b, 1); u.cFeel.value[i].set(flat ? -1 : m.weave, m.tile, m.bump, flat ? .42 : m.rough); u.cMore.value[i].set(m.metal, flat ? 0 : m.tone, m.sheen, 0); });
}
// Trims the cabin of `car` (a RealCar) in what `v` says; null puts it back as it came. Changing colours on a car that is dressed already takes no time at all. Resolves to whether it worked.
// `before` gets the meshes that are about to change, as [geometry, material], and is waited for: a car that is on screen has the shaders built first (outfit3d.js).
export async function dressInterior(car, v, id = car.spec.id, before = null) {
  v = cleanInterior(id, v); const turn = car.cabinTurn = (car.cabinTurn ?? 0) + 1; if (!v || !car.model) { undress(car); return true; }
  const ok = await Promise.all([loadZones(id), loadWeaves('all')]); if (car.cabinTurn !== turn) return false; if (!ok.every(Boolean)) return false;
  if (!car.cabinWear) { const four = () => ({ value: Array.from({ length: SIZE }, () => new T.Vector4()) }); car.cabinWear = { uniforms: { cSeam: { value: seams[id] }, cTone: four(), cFeel: four(), cMore: four() }, made: new Map(), on: null }; }
  const w = car.cabinWear; if (w.on) { write(car, id, v); return true; }
  car.buttons?.rest(); // what is copied from is the model with every switch where it was built
  const part = new Map(car.model.parts.map((p, i) => [p.geo, i])), swap = [];
  const all = []; for (const g of [car.shell, car.rim]) g.traverse(x => { if (x.isMesh && x.material.isMeshStandardMaterial && !all.includes(x)) all.push(x); }); // the pedals and paddles hang on groups of their own
  for (const x of all) { const { cut, from } = x.geometry.userData, z = maps[id].get(part.get(cut?.of ?? x.geometry) ?? from?.part); if (!z || cut && !cut.tris.some(t => z.mark[t] || z.more[t])) continue; let m = w.made.get(x.material); if (!m) { w.made.set(x.material, m = car.extra(patch(x.material, w.uniforms))); } const g = zoned(x.geometry, z, lifts[id]); if (cut && !(car.owned ?? []).includes(g)) car.own(g); swap.push([x, x.geometry, x.material, g, m]); }
  if (before) { await before(swap.map(s => [s[3], s[4]])); if (car.cabinTurn !== turn) return false; }
  write(car, id, v); for (const [x, , , g, m] of swap) { x.geometry = g; x.material = m; } w.on = swap; return true;
}
export function undress(car) { car.cabinTurn = (car.cabinTurn ?? 0) + 1; const w = car.cabinWear; if (!w?.on) return; for (const [x, g, m] of w.on) { x.geometry = g; x.material = m; } w.on = null; }
