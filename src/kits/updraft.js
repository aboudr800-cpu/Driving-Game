// The Updraft kit in three.js: reads the file build.py makes, dresses its parts, and hangs them on a RealCar of the 765.
import * as T from 'three';

const kits = {};
export async function read(url) {
  if (kits[url]) return kits[url]; const b = await new Response(new Blob([await (await fetch(url)).arrayBuffer()]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer(), n = new DataView(b).getUint32(0, true), h = JSON.parse(new TextDecoder().decode(new Uint8Array(b, 4, n))), o = 4 + n;
  for (const p of h.parts) {
    const g = p.geo = new T.BufferGeometry(), raw = new Uint16Array(b, o + p.pos, p.verts * 4), oct = new Int16Array(b, o + p.nor, p.verts * 2), at = new Float32Array(p.verts * 3), nor = new Int16Array(p.verts * 4), shade = new Float32Array(p.verts);
    for (let i = 0; i < p.verts; i++) {
      for (let k = 0; k < 3; k++) at[i * 3 + k] = p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k]; shade[i] = raw[i * 4 + 3] / 65535;
      let x = oct[i * 2] / 32767, y = oct[i * 2 + 1] / 32767; const z = 1 - Math.abs(x) - Math.abs(y); if (z < 0) [x, y] = [(1 - Math.abs(y)) * (x < 0 ? -1 : 1), (1 - Math.abs(x)) * (y < 0 ? -1 : 1)]; const l = 32767 / Math.hypot(x, y, z); nor[i * 4] = x * l; nor[i * 4 + 1] = y * l; nor[i * 4 + 2] = z * l;
    }
    g.setAttribute('position', new T.BufferAttribute(at, 3)); g.setAttribute('normal', new T.InterleavedBufferAttribute(new T.InterleavedBuffer(nor, 4), 3, 0, true)); g.setAttribute('shade', new T.BufferAttribute(shade, 1)); g.setIndex(new T.BufferAttribute(new (p.wide ? Uint32Array : Uint16Array)(b, o + p.idx, p.tris * 3), 1));
    if (p.uv !== undefined) { const u = new Uint16Array(b, o + p.uv, p.verts * 2), v = new Float32Array(p.verts * 2); for (let i = 0; i < v.length; i++) v[i] = p.uvLo[i & 1] + u[i] / 65535 * p.uvSize[i & 1]; g.setAttribute('uv', new T.BufferAttribute(v, 2)); }
    g.computeBoundingSphere();
  }
  for (const c of h.cut) c.bits = new Uint8Array(b, o + c.at, Math.ceil(c.tris / 8)); return kits[url] = h;
}

// The kit's materials get everything the car's own outside has from the car's paint itself: baked shade, rain, snow, street lamps. Only its color and finish are left out.
function outside(paint, m, key, body = '', normal = '') {
  m.onBeforeCompile = s => { paint.onBeforeCompile(s); s.fragmentShader = s.fragmentShader.replace('kind = int(body.a + .5);', 'kind = 0;').replace('if (band.x > .5)', 'if (false)').replace(/\{ float z = vAt\.z, w = z < .*?kind = 7; \} \}/gs, '');
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec2 vWeave;').replace('#include <begin_vertex>', `#include <begin_vertex>\n${m.defines?.WOVEN ? 'vWeave = uv;' : 'vWeave = position.zy;'}`);
    s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec2 vWeave;\nfloat wHash(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }' + RIBS).replace('#include <alphatest_fragment>', body + '\n#include <alphatest_fragment>').replace('#include <normal_fragment_maps>', '#include <normal_fragment_maps>\n' + normal); };
  m.customProgramCacheKey = () => paint.customProgramCacheKey() + 'updraft' + key; return m;
}

// The same twill at any distance: once a tow is too small to be seen, what is drawn are the ribs of a cloth twice as coarse, and then of one twice as coarse again, each fainter, so that a wing or a splitter some metres
// away still shows two directions of thread that take the light in turn, and not flat gray. Four samples a pixel keep it still as the car moves.
const RIBS = `
float ribs1(vec2 p) { vec2 i = floor(p); return step(mod(i.x + i.y, 4.), 1.5) * 2. - 1.; }
float ribs(vec2 q, vec2 dx, vec2 dy) { return .25 * (ribs1(q + dx * .125 + dy * .375) + ribs1(q - dx * .125 - dy * .375) + ribs1(q + dx * .375 - dy * .125) + ribs1(q - dx * .375 + dy * .125)); }`;
// Two by two twill of 2.1 mm tows under gloss lacquer. A tow is a bundle of fibres that shines across its own run, so warp and weft light up in turn as one walks around the car; the lacquer
// on top stays smooth. The coordinates are metres of cloth, its threads laid level and upright, so that the ribs of the twill climb at 45 degrees. From further off the weave melts into the sheen the two make together, before it could flicker.
const WEAVE = `
{ const float W = .0021; vec2 cloth = vWeave, q = cloth / W, i = floor(q), f = fract(q) - .5; float at = mod(i.x + i.y, 4.), px = max(length(dFdx(q)), length(dFdy(q))), near = smoothstep(.62, .2, px), far = smoothstep(.9, .45, px); bool warp = at < 2.; float side = warp ? f.x : f.y, along = ((warp ? at + f.y : at - 2. + f.x) + .5) * .5 - .5;
  vec3 X = dFdx(-vViewPosition), Y = dFdy(-vViewPosition); vec2 a = dFdx(cloth), b = dFdy(cloth); float det = a.x * b.y - a.y * b.x; if (abs(det) > 1e-16) {
  vec3 t = normalize((X * b.y - Y * a.y) * sign(det)), u = normalize((Y * a.x - X * b.x) * sign(det)), sun = normalize((viewMatrix * vec4(-.45, .85, -.3, 0.)).xyz), h = normalize(normalize(vViewPosition) + sun); vec2 s = vec2(dot(h, u), dot(h, t)), shine = pow(max(vec2(0.), 1. - s * s), vec2(14.)); vec3 run = warp ? u : t, over = warp ? t : u;
  float gap = smoothstep(.5, .37, abs(side)) * smoothstep(.5, .4, abs(along)), hair = mix(1., .78 + .44 * wHash(vec2(floor(side * 9.) + i.x * 13., i.y * 7. + (warp ? 0. : 3.))), smoothstep(.16, .05, px)), mean = dot(shine, vec2(.5)), own = mix(mean, warp ? shine.x : shine.y, far);
  float lod = max(0., log2(px / .34)), l0 = floor(lod), k0 = exp2(-l0), rib = mix(ribs(q * k0, dFdx(q) * k0, dFdy(q) * k0) * pow(.80, l0), ribs(q * k0 * .5, dFdx(q) * k0 * .5, dFdy(q) * k0 * .5) * pow(.80, l0 + 1.), smoothstep(.25, .95, lod - l0)) * (1. - far) * smoothstep(5.5, 3., lod);
  own += rib * .5 * (shine.x - shine.y); float tone = mix(1. + .42 * rib, warp ? 1.32 : .68, far) * mix(1., mix(.30, 1.06, gap) * hair, near); diffuseColor.rgb = vec3(.0225, .0228, .0238) * tone + vec3(.062, .063, .066) * own * mix(1., gap, near * .7); roughnessFactor = .40;
  normal = normalize(normal + (over * side * .5 + run * along * .34) * near + run * (warp ? .07 : -.07) * far + (t - u) * .05 * rib); } }`;
// A sheet of hexagon mesh, 7 mm from wire to wire: the holes are really open.
const HEXES = `{ const float S = .0072; vec2 p = vWeave / S, r = vec2(1., 1.7320508), h = r * .5, a = mod(p, r) - h, b = mod(p - h, r) - h, g = dot(a, a) < dot(b, b) ? a : b; g = abs(g); float d = .5 - max(dot(g, normalize(r)), g.x), w = fwidth(p.x) + fwidth(p.y), wire = 1. - smoothstep(.095 - w * .5, .095 + w * .5, d); wire = mix(wire, .36, smoothstep(.5, 1.4, w)); if (wire < .5 * wHash(floor(gl_FragCoord.xy)) + .25) discard; diffuseColor.rgb *= .5 + 6. * min(d, .1); }`;
// Steel that has been hot: straw, then violet and blue, in the last hand's breadth of the pipes.
const HEAT = `{ float k = clamp((vAt.z - 2.50) / .055, 0., 1.); diffuseColor.rgb *= mix(vec3(1.), mix(vec3(1., .86, .68), vec3(.66, .66, .86), smoothstep(.45, 1., k)), .55 * smoothstep(0., .5, k)); }`;

export function mats(car) {
  const paint = car.mats.ext_black_39, D = T.DoubleSide, P = o => new T.MeshPhysicalMaterial({ side: D, ...o }), S = o => new T.MeshStandardMaterial({ side: D, ...o }), W = m => { m.defines = { ...m.defines, WOVEN: 1, USE_UV: '' }; return m; };
  return { paint, carbon: outside(paint, W(P({ color: 0x1c1c1e, metalness: .25, roughness: .4, clearcoat: .62, clearcoatRoughness: .03, specularIntensity: .6 })), 'carbon', '', WEAVE), mesh: outside(paint, W(S({ color: 0x3a3c42, metalness: .25, roughness: .5 })), 'mesh', HEXES),
    dark: outside(paint, S({ color: 0x08080a, roughness: .85 }), 'dark'), rubber: outside(paint, S({ color: 0x0d0d0e, roughness: .62 }), 'rubber'), gloss: outside(paint, P({ color: 0x050506, roughness: .3, clearcoat: 1, clearcoatRoughness: .03 }), 'gloss'), bolt: outside(paint, P({ color: 0x55585e, metalness: 1, roughness: .26 }), 'bolt'), washer: outside(paint, P({ color: 0x15161a, metalness: .9, roughness: .34, clearcoat: .5, clearcoatRoughness: .2 }), 'washer'),
    contact: Object.assign(new T.MeshBasicMaterial({ color: 0, transparent: true, depthWrite: false, fog: false }), { onBeforeCompile: s => { s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nattribute float shade; varying float vDim;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvDim = shade;'); s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying float vDim;').replace('#include <opaque_fragment>', 'diffuseColor.a = vDim;\n#include <opaque_fragment>'); }, customProgramCacheKey: () => 'updraftcontact' }),
    mark: outside(paint, S({ color: 0xd4d6da, roughness: .5 }), 'mark'), metal: outside(paint, P({ color: 0x3c3e44, metalness: .6, roughness: .42 }), 'metal'), steel: outside(paint, P({ color: 0xb4b5b8, metalness: 1, roughness: .2 }), 'steel', HEAT) };
}

// aero: 'wing', or anything else for the car without it (the lip on the tail stays). plain: without the maker's badges, for pictures.
export function wear(car, kit, { aero = 'wing', plain = false } = {}) {
  const web = car.mats.ext_black_37; Object.assign(web, { metalness: .3, roughness: .5 }).color.setScalar(3); // the car's perforated tail is drawn as black metal in the dark: its webs could not be seen, only a ragged hole. Satin black, like the frame around it
  car.kitAbout = kit; const m = car.kitMats = mats(car), g = car.kit = new T.Group(), cut = new Map(); for (const c of kit.cut) if (!c.set || plain) { const was = cut.get(c.part); cut.set(c.part, was ? was.map((v, i) => v | c.bits[i]) : c.bits); }
  for (const [part, bits] of cut) { const src = car.model.parts[part].geo, at = src.index.array, keep = [], on = []; car.shell.traverse(o => { if (o.isMesh && o.geometry === src) on.push(o); }); for (let t = 0; t < at.length / 3; t++) if (!(bits[t >> 3] >> (t & 7) & 1)) keep.push(at[t * 3], at[t * 3 + 1], at[t * 3 + 2]); const h = src.clone(); h.setIndex(keep); for (const o of on) if (keep.length) o.geometry = h; else o.visible = false; }
  for (const p of kit.parts) if (!p.set || p.set === aero) { const x = new T.Mesh(p.geo, m[p.mat] ?? car.mats[p.mat]); x.castShadow = x.receiveShadow = p.mat !== 'contact'; x.userData.kit = p.mat; g.add(x); }
  car.shell.add(g); return car;
}
