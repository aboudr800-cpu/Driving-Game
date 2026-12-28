// Heaps of cloud with flat undersides, 1.3 km up. They are followed step by step through the layer, which is slow, so the whole sky is painted
// into a picture one tile a frame. Two finished pictures fade into each other, and each is slid along as the car drives and the wind blows.
import * as T from 'three';
import { FullScreenQuad } from 'three/addons/postprocessing/Pass.js';

const SIDE = 8, LOW = 1300, DEEP = 1500, WIND = [2.9, .95]; // tiles along a side; the layer; metres per second
export const READ = `
uniform sampler2D heapA, heapB; uniform vec4 fromA, fromB; uniform float heapFade;
vec4 heapIn(sampler2D map, vec4 from, vec3 D) { vec3 d = normalize(vec3(D.xz * (1700. / max(D.y, .02)) + (cameraPosition.xz - from.xy), 1700.).xzy); vec2 p = d.xz / (abs(d.x) + d.y + abs(d.z)); return textureLod(map, vec2(p.x + p.y, p.x - p.y) * .5 + .5, 0.); }
vec4 heap(vec3 D) { if (D.y < .02) return vec4(0.); vec4 b = heapIn(heapB, fromB, D); return heapFade > .999 ? b : mix(heapIn(heapA, fromA, D), b, heapFade); }`;
const PAINT = `
varying vec2 vUv; uniform sampler2D noiseMap; uniform vec3 S, sunlight, horizon; uniform vec2 eye; uniform float cover, night, steps, texel;
float noise(vec2 p, float level) { return textureLod(noiseMap, p / 32., level).r; }
float puff(vec3 q, float fine) {
  float h = (q.y - ${LOW}.) / ${DEEP}.; if (h < 0. || h > 1.) return 0.; vec2 p = q.xz * .00042;
  float d = noise(p, fine - 2.) * .75 + noise(p * 2.13 + 7.7, fine - 1.) * .42 - mix(.66, -.36, cover) - .5 * h * h; if (d < -.34) return 0.;
  // Bulges on bulges: folded noise, sheared with height so that no two levels look alike.
  float a = abs(noise(p * 4.1 + vec2(h * 2.3, -h * 1.7), fine)), b = abs(noise(p * 9.3 + vec2(-h * 4.1, h * 5.3), fine + 1.)), c = abs(noise(p * 21. + vec2(h * 11., h * 8.), fine + 2.)), e = abs(noise(p * 47. + vec2(-h * 21., h * 25.), fine + 3.));
  d += .3 - (a * .62 + b * .36 + c * .2 + e * .11) * (.55 + .75 * h); return clamp(d * 5.5, 0., 1.) * smoothstep(0., .05, h);
}
void main() {
  vec2 e = vUv * 2. - 1., p = vec2(e.x + e.y, e.x - e.y) * .5; vec3 D = normalize(vec3(p.x, 1. - abs(p.x) - abs(p.y), p.y)); gl_FragColor = vec4(0.); if (D.y < .02 || cover < .02) return;
  float from = ${LOW}. / D.y, to = min(${LOW + DEEP}. / D.y, from + 6500.), step_ = (to - from) / steps, t = from + step_ * (float(int[9](2, 7, 6, 9, 5, 1, 4, 3, 8)[int(gl_FragCoord.x) % 3 + int(gl_FragCoord.y) % 3 * 3]) - .5) / 9.; // nine neighbours start at nine different depths, in the order of a magic square so that no side is ahead; evened out afterwards, they count for nine times the steps
  float left = 1., fine = clamp(log2(from * texel * .0011), -1., 4.), m = max(dot(D, S), 0.), glow = .8 + .5 * pow(m, 6.) + 1.6 * pow(m, 60.); vec3 sum = vec3(0.);
  for (float i = 0.; i < steps; i++, t += step_) {
    vec3 q = vec3(eye.x, 0., eye.y) + D * t; float d = puff(q, fine); if (d < .004) continue;
    float deep = puff(q + S * 70., fine) * 80. + puff(q + S * 220., fine) * 170. + puff(q + S * 560., fine + 1.) * 330., h = (q.y - ${LOW}.) / ${DEEP}., lit = max(exp(-deep * .0085), .42 * exp(-deep * .0016));
    float a = 1. - exp(-d * step_ * .014); sum += left * a * (sunlight * .68 * lit * glow + horizon * (.72 + 1. * h) + night * vec3(.003, .0035, .005)); left *= 1. - a; if (left < .015) break;
  }
  gl_FragColor = vec4(sum, 1. - left) * exp(-from / 23000.) * smoothstep(.02, .07, D.y);
}`;

const EVEN = 'varying vec2 vUv; uniform sampler2D map; uniform float px; void main() { vec4 c = vec4(0.); for (float y = -1.; y < 2.; y++) for (float x = -1.; x < 2.; x++) c += textureLod(map, vUv + vec2(x, y) * px, 0.); gl_FragColor = c / 9.; }';

// What the sky needs to know to show them. To be added before it is first drawn.
export const slots = () => ({ heapA: { value: null }, heapB: { value: null }, fromA: { value: new T.Vector4() }, fromB: { value: new T.Vector4() }, heapFade: { value: 1 } });

export class Clouds {
  constructor(renderer, air) {
    this.renderer = renderer; this.air = air; this.maps = []; this.next = 0; this.since = 9; this.size = 0; const u = v => ({ value: v });
    this.quad = new FullScreenQuad(new T.ShaderMaterial({ vertexShader: 'varying vec2 vUv; void main() { vUv = uv; gl_Position = vec4(position.xy, 0., 1.); }', fragmentShader: PAINT, depthTest: false, depthWrite: false, blending: T.NoBlending,
      uniforms: { noiseMap: air.noiseMap, S: u(new T.Vector3(0, 1, 0)), sunlight: u(new T.Color()), horizon: u(new T.Color()), eye: u(new T.Vector2()), cover: u(0), night: u(0), steps: u(48), texel: u(1) } }));
    this.even = new FullScreenQuad(new T.ShaderMaterial({ vertexShader: 'varying vec2 vUv; void main() { vUv = uv; gl_Position = vec4(position.xy, 0., 1.); }', fragmentShader: EVEN, depthTest: false, depthWrite: false, blending: T.NoBlending, uniforms: { map: u(null), px: u(1) } }));
    this.resize(1024);
  }
  resize(size) {
    if (size === this.size) return; this.size = size; this.maps.forEach(m => m.dispose()); this.raw?.dispose(); [this.raw, ...this.maps] = [0, 1, 2, 3].map(() => new T.WebGLRenderTarget(size, size, { type: T.HalfFloatType, depthBuffer: false, generateMipmaps: false })); this.whole = true;
  }
  // What the picture is of is held still until all its tiles are done.
  begin(now, x, z) {
    const u = this.quad.material.uniforms, a = this.air; this.at = { x, z, time: now, cover: a.cover.value, light: a.sunlight.value.clone() }; u.S.value.copy(this.sun); u.sunlight.value.copy(a.sunlight.value); u.horizon.value.copy(a.horizon.value); u.night.value = a.night.value; u.cover.value = a.cover.value;
    u.eye.value.set(x + now * WIND[0], z + now * WIND[1]); u.texel.value = 2048 / this.size; this.next = 0;
  }
  paint(tiles, steps) {
    const r = this.renderer, was = r.getRenderTarget(), auto = r.autoClear, n = this.size / SIDE, to = this.raw; r.autoClear = false; this.quad.material.uniforms.steps.value = steps; to.scissorTest = true;
    for (; tiles-- > 0 && this.next < SIDE * SIDE; this.next++) { to.scissor.set(this.next % SIDE * n, Math.floor(this.next / SIDE) * n, n, n); r.setRenderTarget(to); this.quad.render(r); } r.setRenderTarget(was); r.autoClear = auto;
  }
  show(fade) {
    const m = this.maps, r = this.renderer, was = r.getRenderTarget(), auto = r.autoClear, u = this.even.material.uniforms; u.map.value = this.raw.texture; u.px.value = 1 / this.size; r.autoClear = false; r.setRenderTarget(m[2]); this.even.render(r); r.setRenderTarget(was); r.autoClear = auto;
    this.maps = [m[1], m[2], m[0]]; this.was = this.is ?? this.at; this.is = this.at; this.since = fade ? 0 : 9; }

  // `sun`: the direction the light comes from. The colours are those of the sky itself.
  update(dt, now, x, z, sun, shut) {
    const a = this.air; this.sun = sun; this.since += dt; const at = this.at, l = a.sunlight.value, off = at ? Math.max(Math.abs(at.cover - a.cover.value) * 4, Math.abs(at.light.r - l.r) + Math.abs(at.light.b - l.b)) : 9; this.idle = (this.idle ?? 0) + dt;
    const jumped = this.is && Math.hypot(x - this.is.x, z - this.is.z) > 800; // sliding a picture that far would tear the clouds into stripes
    if (this.whole || (off > .9 || jumped) && !shut) { this.whole = false; this.begin(now, x, z); this.paint(SIDE * SIDE, 28); this.show(false); this.begin(now, x, z); this.rough = true; }
    else if (!shut && (this.rough || this.idle > .007)) { this.idle = 0; if (this.next >= SIDE * SIDE && (this.rough || this.since > FADE)) { this.show(true); this.begin(now, x, z); this.rough = false; } else this.paint(this.rough ? 3 : 1, 48); }
    a.heapA.value = this.maps[0].texture; a.heapB.value = this.maps[1].texture; a.heapFade.value = Math.min(1, this.since / FADE); for (const [k, p] of [['fromA', this.was], ['fromB', this.is]]) a[k].value.set(p.x + (p.time - now) * WIND[0], p.z + (p.time - now) * WIND[1], 0, 0);
  }
}
const FADE = 1;
