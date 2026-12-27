// Paint finishes, from gloss to carbon fibre, drawn by the car's own materials so every painted part can have any of them.
import { FINISHES } from './cars.js';

const K = Object.fromEntries(FINISHES.map((name, i) => [name, i + 1])), is = name => `kind == ${K[name]}`;
// Turns the plain colour `c` into what the finish makes of it: also how metallic and rough it is, and how thick its lacquer. 0 leaves everything as built.
const FINISH = `
float fHash(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float fNoise(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f); return mix(mix(fHash(i), fHash(i + vec2(1., 0.)), f.x), mix(fHash(i + vec2(0., 1.)), fHash(i + 1.), f.x), f.y); }
// Paint flakes: irregular facets, each lying at a tilt of its own, so they glint one by one and still look like flakes from a hand's breadth away.
// Gives the tilt in xy, a number of its own in z and how close its edge is in w.
vec4 fFacet(vec2 p) { vec2 i = floor(p), f = p - i, own = vec2(0.); float a = 9., b = 9.; for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) { vec2 g = vec2(x, y), c = i + g, o = vec2(fHash(c), fHash(c + 41.7)); float d = length(g + o - f); if (d < a) { b = a; a = d; own = c; } else if (d < b) b = d; } return vec4(fHash(own + 7.1) - .5, fHash(own + 19.3) - .5, fHash(own + 3.7), b - a); }
vec3 gLean = vec3(0.); // how far the surface under the lacquer leans, along the two ways the pattern is laid; z turns it on
vec3 fTurn(vec3 c, float a) { const vec3 k = vec3(.57735); return max(c * cos(a) + cross(k, c) * sin(a) + k * dot(k, c) * (1. - cos(a)), 0.); }
void finished(int kind, inout vec3 c, inout float metal, inout float rough, inout float coat, inout float haze, vec3 at, vec3 face, vec3 n, vec3 v) {
  if (kind == 0) return; vec3 a = abs(face); vec2 p = a.y > max(a.x, a.z) ? at.xz : a.x > a.z ? at.zy : at.xy; float px = max(length(dFdx(p)), length(dFdy(p))), edge = 1. - clamp(abs(dot(n, v)), 0., 1.), luma = dot(c, vec3(.2126, .7152, .0722));
  coat = 1.; haze = .03; metal = .45; rough = .34;
  if (${is('Metallic')}) { metal = .85; rough = .3; const float W = .0007; float near = smoothstep(1.4, .4, px / W); if (near > 0.) { vec4 f = fFacet(p / W); c *= mix(1., .62 + .76 * f.z, near); gLean = vec3(f.xy * .22 * near, 1.); } }
  else if (${is('Pearlescent')}) { metal = .4; rough = .26; vec3 sheen = .5 + .5 * cos(6.2832 * (edge * 1.15 + vec3(.0, .33, .62))); c = mix(c, mix(vec3(luma * .4 + .6), sheen, .55), .12 + .5 * edge * edge) ; }
  else if (${is('Satin')}) { metal = .5; rough = .42; coat = .25; haze = .5; }
  else if (${is('Matte')}) { metal = .08; rough = .78; coat = 0.; }
  else if (${is('Chrome')}) { metal = 1.; rough = .05; c = mix(c, vec3(.92), .12); }
  else if (${is('Carbon fiber')}) { // light colours stay as light as they were picked, dark ones look like bare weave;
    // 2x2 twill: threads that go over two and under two, each a bundle of fine fibres that rounds off at its sides and dives at its ends
    const float W = .0042; vec2 q = p / W, i = floor(q), f = fract(q) - .5; float step_ = mod(i.x + i.y, 4.), fine = px / W, near = smoothstep(.95, .3, fine), far = smoothstep(2.6, .9, fine); bool over = step_ < 2.;
    float side = over ? f.x : f.y, along = ((over ? step_ + f.y : step_ - 2. + f.x) + .5) * .5 - .5; // -.5 to .5 both across the thread and along the stretch of it that shows
    float round_ = sqrt(max(0., 1. - 3.6 * side * side)), dive = smoothstep(.5, .36, abs(along)), gap = smoothstep(.5, .4, abs(side)) * dive, hair = fNoise(vec2(side * 26. + i.x * 7. + i.y * 13., along * 3.));
    float strand = mix(1., .72 + .56 * hair, smoothstep(.09, .02, fine)), tone = mix(.9, (over ? 1.12 : .8) * mix(1., (.45 + .55 * gap) * (.7 + .3 * round_) * strand, near), far);
    float light = smoothstep(.03, .5, luma); tone = mix(tone, .62 + .42 * tone, light); c = (vec3(.02) * (1. - light) + c * mix(.3, 1.08, light)) * tone; metal = mix(.5, .08, light); rough = .36; vec2 lean = vec2(side * .62, along * .3); gLean = vec3((over ? lean : lean.yx) * near + (over ? vec2(.0, .07) : vec2(.07, 0.)) * (far - near), 1.); }
  else if (${is('Forged carbon')}) { // chopped flakes pressed together, every one lying its own way
    float best = 9., tone = 0.; for (int k = 0; k < 2; k++) { vec2 q = p / (k == 0 ? .034 : .021) + float(k) * 7.3, i = floor(q); for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) { vec2 g = i + vec2(x, y); float h = fHash(g + float(k) * 31.), t = h * 6.2832; vec2 d = q - g - vec2(h, fHash(g + 5.)); d = vec2(d.x * cos(t) + d.y * sin(t), d.y * cos(t) - d.x * sin(t)) * vec2(.65, 1.5); float l = max(abs(d.x), abs(d.y)) + h * .3; if (l < best) { best = l; tone = fHash(g + 17.); } } } float light = smoothstep(.03, .5, luma); c = (vec3(.014) * (1. - light) + c * mix(.6, 1.05, light)) * mix(.18 + 1.1 * tone * tone, .55 + .5 * tone, light); metal = mix(.4, .08, light); rough = .3; }
  else if (${is('Brushed metal')}) { metal = 1.; rough = .36; coat = .15; haze = .3; float s = fNoise(p.yx * vec2(1400., 9.)) * .6 + fNoise(p.yx * vec2(420., 4.)) * .4; s = mix(s, .5, smoothstep(.0008, .004, px)); c = mix(c, vec3(.75), .1) * (.7 + .6 * s); rough += .16 * (s - .5); }
  else if (${is('Candy')}) { metal = .92; rough = .24; vec3 deep = c * c / max(luma, .02); c = mix(mix(c, deep, .45) * 1.25, deep * .35, edge * edge); }
  else if (${is('Color-shift')}) { metal = .82; rough = .26; float s = max(max(c.r, c.g), c.b); vec3 rich = mix(vec3(s * .25, s * .1, s), c, smoothstep(0., .12, s - min(min(c.r, c.g), c.b))); c = fTurn(max(rich, vec3(.02)), edge * 3.4); }
  else if (${is('Metal flake')}) { metal = .8; rough = .28; const float W = .0017; float near = smoothstep(1.3, .35, px / W), glint = .16;
    if (near > 0.) { vec4 f = fFacet(p / W), g = fFacet(p / (W * .55) + 9.4); vec3 look = normalize(vec3(dot(v, vec3(1., .3, .2)), dot(v, vec3(.2, 1., .3)), 1.2)); float catch_ = pow(max(0., 1. - 1.7 * length(f.xy * 1.5 + look.xy * .5 - .12)), 3.) * smoothstep(0., .06 + px / W, f.w) * 2.2 + pow(max(0., 1. - 1.9 * length(g.xy * 1.5 - look.yx * .5 + .1)), 3.) * smoothstep(0., .06 + 2. * px / W, g.w) * 1.1; glint = mix(.16, catch_, near); gLean = vec3(f.xy * .5 * near, 1.); c *= mix(1., .7 + .6 * f.z, near); }
    c = c * .8 + (c * 1.6 + .5) * glint; }
}`;

// `pick`: the shader line that sets `tone` (its fourth number: how much of it shows) and `kind` for this spot.
export function finished(m, uniforms, pick, key) {
  const own = m.onBeforeCompile, was = m.customProgramCacheKey();
  m.onBeforeCompile = s => {
    own(s); Object.assign(s.uniforms, uniforms);
    s.fragmentShader = s.fragmentShader.replace('void main() {', `${Object.keys(uniforms).map(u => `uniform vec4 ${u};`).join('')}\n${FINISH}\nvoid main() {`).replace('#include <lights_physical_fragment>', `float gCoat = 0., gHaze = .03; int gKind = 0; { vec4 tone = vec4(0.); int kind = 0; ${pick} diffuseColor.rgb = mix(diffuseColor.rgb, tone.rgb, tone.a); gKind = kind; finished(kind, diffuseColor.rgb, metalnessFactor, roughnessFactor, gCoat, gHaze, vAt, normalize(vFace), normal, normalize(vViewPosition));
  if (gLean.z > 0.) { vec3 a = abs(normalize(vFace)); vec2 p = a.y > max(a.x, a.z) ? vAt.xz : a.x > a.z ? vAt.zy : vAt.xy, dx = dFdx(p), dy = dFdy(p); vec3 X = dFdx(-vViewPosition), Y = dFdy(-vViewPosition); float det = dx.x * dy.y - dx.y * dy.x;
    if (abs(det) > 1e-14) { vec3 t = (X * dy.y - Y * dx.y) / det, b = (Y * dx.x - X * dy.x) / det; normal = normalize(normal + (t / max(length(t), 1e-6)) * gLean.x + (b / max(length(b), 1e-6)) * gLean.y); } } }
#ifndef USE_CLEARCOAT
if (gKind > 0) roughnessFactor = mix(roughnessFactor, min(roughnessFactor, .16), gCoat * .8); // no lacquer on this one: let the surface itself shine instead
#endif
#include <lights_physical_fragment>
#ifdef USE_CLEARCOAT
if (gKind > 0) { material.clearcoat = gCoat; material.clearcoatRoughness = max(gHaze, .02); }
#endif`);
  };
  m.customProgramCacheKey = () => was + 'finish' + key; return m;
}
