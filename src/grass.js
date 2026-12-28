// Real blades of grass around the car. They stand where the ground is painted green, in the ground's own colour there, so the one runs into the other.
// The spots come from the helper that shapes the land, one square of 16 m at a time; the rest is worked out on the graphics card.
import * as T from 'three';
import { patch, random } from './highway.js';
import { G } from './lights.js';

export const PLOT = 16, FIELD = 72; // metres
// A clump: `n` blades that each bend outwards. y runs from 0 at the root to 1 at the tip.
function clump(n) {
  const r = random(11), P = [], N = [], I = []; for (let b = 0; b < n; b++) {
    const a = b / n * 6.283 + r() * .9, away = .03 + .2 * Math.sqrt(r()), x = Math.cos(a * 2.4) * away, z = Math.sin(a * 2.4) * away, dx = Math.cos(a), dz = Math.sin(a), lean = .25 + r() * .55, tall = .62 + r() * .38, w = .0085 + r() * .005, k = P.length / 3;
    for (const [t, half] of [[0, 1], [.5, .85], [1, 0]]) { const out = lean * t * t * tall, y = tall * t * (1 - .18 * lean * t); for (const s of half ? [-1, 1] : [0]) { P.push(x + dx * out - dz * w * half * s, y, z + dz * out + dx * w * half * s); N.push(-dx * (.4 - .5 * t) - dz * s * .4, 1, -dz * (.4 - .5 * t) + dx * s * .4); } }
    I.push(k, k + 1, k + 2, k + 1, k + 3, k + 2, k + 2, k + 3, k + 4);
  }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(P, 3)); g.setAttribute('normal', new T.Float32BufferAttribute(N, 3)); g.setIndex(I); g.userData.plain = new T.Uint16BufferAttribute(Array.from({ length: n }, (_, b) => [b * 5, b * 5 + 1, b * 5 + 4]).flat(), 1); return g; // `plain`: the same blades without the bend, for further off
}

const GROW = size => `
{ vec3 c = (modelMatrix * vec4(spot.xyz, 1.)).xyz; vec4 grow = texture2D(growT, c.xz / ${size}. + .5); float d = distance(c.xz, eye.xz), odd = fract(spot.w * 7.31), odd2 = fract(spot.w * 23.7);
  // The same sums as the ground's own green.
  float broad = gNoise(c.xz / 37.) * .6 + gNoise(c.xz / 9.) * .4, broad2 = gNoise(c.xz / 210. + 5.), blades = gNoise(c.xz * 2.3) * .5 + gNoise(c.xz * 7.) * .5, green = max(grow.x * .9, grow.y * .62);
  float lush = green * .75 + broad2 * .4 + (broad - .5) * .5 + (blades - .5) * .35 - grow.z * .12, lawn = smoothstep(.24, .5, lush) * (1. - smoothstep(.2, .4, grow.w));
  vec3 soil = textureLod(scrubT, c.xz / 29., 5.).rgb * (.8 + .35 * broad2 + .1 * broad); soil *= mix(vec3(1.), vec3(1.12, .88, .74), grow.z * .8);
  vec3 leaf = dot(soil, vec3(.35, .5, .15)) * mix(vec3(1.2, 1.25, .5), vec3(.74, 1.12, .4), smoothstep(.3, .85, lush)) * (.72 + .55 * blades); leaf = mix(leaf, dot(leaf, vec3(.4, .5, .1)) * vec3(1.55, 1.25, .62), step(.8, odd2) * .8); // some of it is dry
  float tall = step(odd, lawn) * (.13 + .2 * odd2 * odd2 + .15 * lush) * smoothstep(${FIELD.toFixed(1)}, ${(FIELD * .72).toFixed(1)}, d), a = spot.w, t = position.y; vGrass = leaf * mix(.62, 1.42, t); vTip = t;
  mat2 turn = mat2(cos(a), sin(a), -sin(a), cos(a)); vec3 b = position; b.xz *= 1. + d * .035; b.xz = turn * b.xz * (.7 + tall * 1.6); float gust = gNoise(c.xz * .09 + gTime * vec2(.9, .6)), stir = (.05 + .22 * gust) * t * t * tall;
  transformed = tall > .01 ? spot.xyz + vec3(b.x + stir * (1. + .5 * sin(gTime * 5. + a * 9.)), b.y * tall - .02, b.z + stir * .6) : vec3(spot.x, spot.y - 5., spot.z); }`;
const NOISE = `float gHash(vec2 p) { vec3 q = fract(p.xyx * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float gNoise(vec2 p) { vec2 i = floor(p), f = fract(p); f *= f * (3. - 2. * f); return mix(mix(gHash(i), gHash(i + vec2(1., 0.)), f.x), mix(gHash(i + vec2(0., 1.)), gHash(i + 1.), f.x), f.y); }`;

export class Grass {
  constructor(size, eye, growT, scrubT, env) {
    this.far = FIELD;
    this.shape = clump(7); this.plots = new Map(); this.thick = 1; this.group = new T.Group(); this.group.matrixAutoUpdate = false;
    this.mat = patch(new T.MeshStandardMaterial({ side: T.DoubleSide, roughness: 1, envMap: env }), 'grass', [
      ['v', 'common', `@\nattribute vec4 spot; uniform vec3 eye; uniform float gTime; uniform sampler2D growT, scrubT; varying vec3 vGrass; varying float vTip;\n${NOISE}`], ['v', 'beginnormal_vertex', 'vec3 objectNormal = vec3(normal.x * cos(spot.w) - normal.z * sin(spot.w), 1.2, normal.x * sin(spot.w) + normal.z * cos(spot.w));'], ['v', 'begin_vertex', 'vec3 transformed;' + GROW(size)],
      ['f', 'common', '@\nvarying vec3 vGrass; varying float vTip;'], ['f', 'map_fragment', 'diffuseColor.rgb = vGrass;'], ['f', 'normal_fragment_begin', 'vec3 normal = normalize(vNormal); vec3 nonPerturbedNormal = normal;'],
      ['f', 'aomap_fragment', '@\nreflectedLight.directSpecular *= 0.; reflectedLight.indirectSpecular *= 0.; { float deep = mix(.6, 1.12, vTip); reflectedLight.indirectDiffuse *= deep; reflectedLight.directDiffuse *= deep; reflectedLight.directDiffuse += directLight.color * BRDF_Lambert(material.diffuseContribution) * vec3(1.1, 1.15, .6) * 1.6 * pow(max(0., -dot(directLight.direction, geometryViewDir)), 4.) * vTip; }'],
    ], { eye, gTime: G.gTime, growT, scrubT }, 'tree');
  }
  // The squares still missing around the car, nearest first.
  want(pos) {
    const n = Math.ceil(this.far / PLOT), a = Math.floor(pos.x / PLOT), b = Math.floor(pos.z / PLOT), list = []; if (!this.thick) { this.clear(); return list; }
    for (let j = -n; j <= n; j++) for (let i = -n; i <= n; i++) { const x0 = (a + i) * PLOT, z0 = (b + j) * PLOT, d = Math.hypot(x0 + PLOT / 2 - pos.x, z0 + PLOT / 2 - pos.z), key = a + i + ',' + (b + j); if (d < this.far + 8 && !this.plots.has(key)) list.push({ key, x0, z0, d }); }
    for (const [k, p] of this.plots) if (Math.hypot(p.x0 + PLOT / 2 - pos.x, p.z0 + PLOT / 2 - pos.z) > this.far + 30) this.drop(k); return list.sort((p, q) => p.d - q.d);
  }
  drop(k) { const p = this.plots.get(k); this.plots.delete(k); if (p.mesh) { this.group.remove(p.mesh); p.mesh.geometry.dispose(); } }
  clear() { for (const k of [...this.plots.keys()]) this.drop(k); }
  lay(p, { list, lo, hi }) {
    if (this.plots.get(p.key) !== p || !list.length) return; const g = new T.InstancedBufferGeometry(); g.index = this.shape.index; for (const k of ['position', 'normal']) g.setAttribute(k, this.shape.attributes[k]); g.setAttribute('spot', new T.InstancedBufferAttribute(list, 4)); g.instanceCount = 0;
    g.boundingSphere = new T.Sphere(new T.Vector3(PLOT / 2, (lo + hi) / 2 + .2, PLOT / 2), Math.hypot(PLOT * .75, (hi - lo) / 2 + .5)); p.n = list.length / 4; const m = p.mesh = new T.Mesh(g, this.mat); m.position.set(p.x0, 0, p.z0); m.receiveShadow = true; m.updateMatrixWorld(true); m.updateMatrixWorld = () => {}; this.group.add(m);
  }
  // Thick close by, thinner and wider further off.
  update(pos) { for (const p of this.plots.values()) if (p.mesh) { const d = Math.max(0, Math.hypot(p.x0 + PLOT / 2 - pos.x, p.z0 + PLOT / 2 - pos.z) - 10); p.mesh.geometry.instanceCount = Math.ceil(p.n * Math.min(1, this.thick * (d < 14 ? 1 : d < 34 ? .6 : .32))); const ix = d < 30 ? this.shape.index : this.shape.userData.plain; if (p.mesh.geometry.index !== ix) p.mesh.geometry.setIndex(ix); p.mesh.visible = d < this.far; } }
}

// What lies on the ground at the road's edge and under the trees: pine needles, twigs, dead leaves and small stones, every one a real shape. It thins out over the asphalt.
export const EDGE = 46; // metres
function scraps() {
  const r = random(23), P = [], N = [], B = [], I = [], piece = (kind, x, z, y, luck) => { const k = P.length / 3; return { k, put: (px, py, pz, nx, ny, nz) => { P.push(px, py, pz); N.push(nx, ny, nz); B.push(kind, luck, x, z); } }; }, spot = wide => { const a = r() * 6.283, d = wide * Math.sqrt(r()); return [Math.cos(a) * d, Math.sin(a) * d]; };
  const strip = (kind, long, w, curl, rise, steps) => { // a needle, twig or leaf: a narrow strip that curls along the ground, a little humped so that light catches one side
    const [x, z] = spot(.42), luck = r(), p = piece(kind, x, z, 0, luck); let a = r() * 6.283, X = x, Z = z; const bend = (r() - .5) * curl, y0 = r() * rise, lift = r() * rise; for (let i = 0; i <= steps; i++) { const t = i / steps, half = w * (kind === 3 ? Math.sin(.25 + 2.7 * t) : 1 - .55 * t), dx = Math.cos(a), dz = Math.sin(a), y = .003 + y0 + lift * 4 * t * (1 - t) + (kind === 3 ? .02 * Math.abs(t - .5) : 0); for (const s of [-1, 1]) p.put(X - dz * half * s, y + (s > 0 ? w * .7 : 0), Z + dx * half * s, dz * s * .55, 1, -dx * s * .55); X += dx * long / steps; Z += dz * long / steps; a += bend / steps; if (i < steps) { const k = p.k + i * 2; I.push(k, k + 1, k + 2, k + 1, k + 3, k + 2); } } };
  for (let i = 0; i < 30; i++) strip(0, .07 + r() * .11, .0024 + r() * .0016, 2.6, .03, 2); for (let i = 0; i < 2; i++) strip(1, .06 + r() * .15, .0025 + r() * .003, 1.1, .02, 3); for (let i = 0; i < 3; i++) strip(3, .035 + r() * .04, .010 + r() * .008, .9, .014, 3);
  for (let i = 0; i < 4; i++) { const [x, z] = spot(.45), p = piece(2, x, z, 0, r()), w = .005 + r() ** 4 * .03, tall = w * (.3 + r() * .45), n = 5, a = r() * 6; p.put(x, tall, z, 0, 1, 0); for (let k = 0; k < n; k++) { const b = a + k / n * 6.283, e = w * (.75 + r() * .5), dx = Math.cos(b), dz = Math.sin(b); p.put(x + dx * e * .7, tall * (.65 + r() * .25), z + dz * e * .7, dx * .7, .7, dz * .7); p.put(x + dx * e, -.004, z + dz * e, dx, .15, dz); } for (let k = 0; k < n; k++) { const q = p.k + 1 + k * 2, m = p.k + 1 + (k + 1) % n * 2; I.push(p.k, m, q, q, m, q + 1, m, m + 1, q + 1); } }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(P, 3)); g.setAttribute('normal', new T.Float32BufferAttribute(N, 3)); g.setAttribute('bit', new T.Float32BufferAttribute(B, 4)); g.setIndex(I); g.userData.plain = new T.Uint16BufferAttribute(I.slice(0, 12 * 16), 1); return g; // `plain`: about half the needles and nothing else, for further off
}
const LIE = `
{ vec3 c = (modelMatrix * vec4(spot.xyz, 1.)).xyz; float d = distance(c.xz, eye.xz), a = spot.w, kind = bit.x, luck = bit.y, own = fract(luck * 7.7 + a * 3.1), wood = lie.z;
  // Needles lie where firs stand; stones and dry leaves lie everywhere. Each piece goes away on its own as it gets too far off to be seen.
  float there = (kind < .5 ? step(own, .12 + wood * 1.5) : kind > 1.5 && kind < 2.5 ? step(own, .7 - .4 * wood) : step(own, .75)) * step(fract(own * 5.3 + .37), 1.25 - d / ${EDGE.toFixed(1)}) * smoothstep(${EDGE.toFixed(1)}, ${(EDGE * .8).toFixed(1)}, d);
  mat2 turn = mat2(cos(a), sin(a), -sin(a), cos(a)); vec3 b = position; vec2 mid = bit.zw; b.xz = mid + (b.xz - mid) * there * (kind < 1.5 ? 1. + min(.5, d * .02) : 1.); b.y = mix(-.05, b.y * (1. + min(1., d * .03)), there); b.xz = turn * b.xz * 1.15; b.y += dot(b.xz, lie.xy);
  transformed = spot.xyz + b; vec3 n3 = normal; n3.xz = turn * n3.xz; vLieN = normalize(n3 + vec3(-lie.x, 0., -lie.y));
  vec3 straw = mix(vec3(.105, .052, .022), vec3(.23, .135, .062), own * own), twig = mix(vec3(.10, .072, .05), vec3(.21, .17, .13), own), leafy = mix(vec3(.12, .062, .02), vec3(.26, .17, .06), own), stone = mix(vec3(.2, .185, .165), vec3(.42, .385, .34), own);
  vLie = (kind < .5 ? straw : kind < 1.5 ? twig : kind < 2.5 ? stone : leafy) * (.55 + .45 * smoothstep(.0, .03, position.y)) * mix(1., .8, wood); }`;
export class Litter extends Grass {
  constructor(size, eye, growT, scrubT, env) {
    super(size, eye, growT, scrubT, env); this.mat.dispose(); this.far = EDGE; this.shape.dispose(); this.shape = scraps();
    this.mat = patch(new T.MeshStandardMaterial({ side: T.DoubleSide, roughness: .8, envMap: env }), 'litter', [
      ['v', 'common', '@\nattribute vec4 spot, bit; attribute vec3 lie; uniform vec3 eye; varying vec3 vLie, vLieN;'], ['v', 'begin_vertex', 'vec3 transformed;' + LIE], ['v', 'defaultnormal_vertex', 'vec3 transformedNormal = normalMatrix * vec3(0., 1., 0.);'],
      ['f', 'common', '@\nvarying vec3 vLie, vLieN;'], ['f', 'map_fragment', 'diffuseColor.rgb = vLie * (1. - .45 * gAir.y);'], ['f', 'roughnessmap_fragment', 'float roughnessFactor = mix(.85, .35, gAir.y);'], ['f', 'normal_fragment_begin', 'vec3 normal = normalize((viewMatrix * vec4(vLieN, 0.)).xyz); vec3 nonPerturbedNormal = normal;'],
    ], { eye }, 'out');
  }
  lay(p, { list, lo, hi }) {
    if (this.plots.get(p.key) !== p || !list.length) return; const g = new T.InstancedBufferGeometry(), all = new T.InstancedInterleavedBuffer(list, 7); g.index = this.shape.index; for (const k of ['position', 'normal', 'bit']) g.setAttribute(k, this.shape.attributes[k]); g.setAttribute('spot', new T.InterleavedBufferAttribute(all, 4, 0)); g.setAttribute('lie', new T.InterleavedBufferAttribute(all, 3, 4)); g.instanceCount = 0;
    g.boundingSphere = new T.Sphere(new T.Vector3(PLOT / 2, (lo + hi) / 2, PLOT / 2), Math.hypot(PLOT * .75, (hi - lo) / 2 + .5)); p.n = list.length / 7; const m = p.mesh = new T.Mesh(g, this.mat); m.position.set(p.x0, 0, p.z0); m.receiveShadow = true; m.updateMatrixWorld(true); m.updateMatrixWorld = () => {}; this.group.add(m);
  }
  update(pos) { for (const p of this.plots.values()) if (p.mesh) { const d = Math.max(0, Math.hypot(p.x0 + PLOT / 2 - pos.x, p.z0 + PLOT / 2 - pos.z) - 10); p.mesh.geometry.instanceCount = Math.ceil(p.n * this.thick * (d < 8 ? 1 : d < 20 ? .8 : .55)); const ix = d < 8 ? this.shape.index : this.shape.userData.plain; if (p.mesh.geometry.index !== ix) p.mesh.geometry.setIndex(ix); p.mesh.visible = d < EDGE; } }
}
