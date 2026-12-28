// Lights and weather shared by every surface: street lamps, headlights, lightning, wet and snow. Plus lamp glows and falling rain.
import * as T from 'three';

export const GLINTS = 64;
const LAMPS = 16, UNDERS = 6, NEONS = 14, u = v => ({ value: v }), v4 = n => Array.from({ length: n }, () => new T.Vector4());
// One set of values, handed to every material by reference: change it here and the whole world follows.
export const G = { gLamp: u(v4(LAMPS)), gBeam: u(new T.Vector4()), gBeamF: u(new T.Vector3(0, 0, -1)), gBeamU: u(new T.Vector3(0, 1, 0)), gBeamR: u(new T.Vector3(1, 0, 0)), gAir: u(new T.Vector4()), gDay: u(new T.Vector3(.7, .8, 1)), gGlint: u(v4(GLINTS)), gTime: u(0), gSide: u(1), gSun: u(new T.Vector4(0, 1, 0, 1)), gUnderN: u(0), gUnderAt: u(v4(UNDERS)), gUnderF: u(v4(UNDERS)), gUnderU: u(v4(UNDERS)), gUnderC: u(v4(UNDERS)), gNeonN: u(0), gNeonAt: u(new T.Vector3()), gNeonA: u(v4(NEONS)), gNeonB: u(v4(NEONS)), gNeonC: u(v4(NEONS)) }; // gAir: lightning, wet, snow, night
const HEAD = `
uniform vec4 gLamp[${LAMPS}], gGlint[${GLINTS}], gBeam, gAir; uniform vec3 gBeamF, gBeamU, gBeamR, gDay; uniform vec4 gSun; uniform float gTime, gSide; uniform int gUnderN; uniform vec4 gUnderAt[${UNDERS}], gUnderF[${UNDERS}], gUnderU[${UNDERS}], gUnderC[${UNDERS}]; vec3 gUnder = vec3(0.);
// Underglow: a tube of light round the underside of a car, shining on whatever is close: road, wheels, kerbs, the car beside it.
// The nearest point of the tube lights each spot. A wet road also shows the tube itself, stretched towards the eye.
// The tube has round corners and draws in towards the nose and tail, as a car does. xy: the nearest point of it, z: how far round a corner that is, where no strip shines straight out.
vec3 gRim(vec2 p, vec2 b) { float y = min(abs(p.y) / b.y, 1.), k = 1. - .24 * y * y * y, bend = b.x * .72; vec2 s = vec2(p.x < 0. ? -1. : 1., p.y < 0. ? -1. : 1.), a = abs(p) / vec2(k, 1.), in_ = b - bend, e = a - in_, c; float turn = 0.;
  if (e.x > 0. && e.y > 0.) { vec2 n = e / max(length(e), 1e-4); c = in_ + n * bend; turn = 2. * n.x * n.y; } else c = e.x > e.y ? vec2(b.x, a.y) : vec2(a.x, b.y);
  return vec3(c * s * vec2(k, 1.), turn); }
vec3 gUnderglow(vec3 p, vec3 n, vec3 eye, float wet) {
  vec3 sum = vec3(0.); for (int i = 0; i < ${UNDERS}; i++) { if (i >= gUnderN) break; vec3 d = p - gUnderAt[i].xyz; if (dot(d, d) > 30.) continue;
    vec3 F = gUnderF[i].xyz, U = gUnderU[i].xyz, R = cross(F, U); vec2 size = vec2(gUnderF[i].w, gUnderU[i].w), q = vec2(dot(d, R), dot(d, F)); float h = dot(d, U);
    // The body keeps it out of the cabin: nothing of the car you sit in is lit, and seen from outside its seats, dash and floor stay dark.
    vec3 o = eye - gUnderAt[i].xyz; vec2 body = size + vec2(.25, .4), a = abs(q), in_ = abs(vec2(dot(o, R), dot(o, F))); float up = dot(o, U);
    if (in_.x < body.x && in_.y < body.y && up > 0. && up < 1.9 && a.x < body.x && a.y < body.y) continue;
    float cabin = smoothstep(size.x + .04, size.x - .04, a.x) * smoothstep(size.y * .54, size.y * .46, a.y) * smoothstep(.24, .34, h);
    vec3 rim = gRim(q, size); vec2 c = rim.xy - q; vec3 l = R * c.x + F * c.y + U * (.2 - h); float r2 = dot(l, l), r = sqrt(r2 + 1e-5), face = max(0., dot(n, l) / r * .8 + .2);
    float light = face * (1.05 - .4 * rim.z) / (1. + 4.5 * r2) * smoothstep(2.6, .2, r) * smoothstep(.75, .2, h) * (1. - cabin); // the sills keep it from climbing the doors
    sum += gUnderC[i].rgb * light;
    if (wet > .03 && n.y > .8 && cabin < .5) { vec3 v = reflect(normalize(p - eye), n); float t = (.13 - h) / max(dot(v, U), .02); if (t > 0. && t < 5.) { vec2 at = q + vec2(dot(v, R), dot(v, F)) * t; float off = length(gRim(at, size).xy - at), soft = .16 + .2 * t; gUnder += gUnderC[i].rgb * wet * .08 * exp(-off * off / (soft * soft)) * smoothstep(5., 1., t); } } }
  return sum; }
// Neon tubes of the nearest petrol station, each a straight line of light. They colour whatever stands near them, and anything smooth or wet shows
// the tubes themselves: sharp in paint, glass and puddles, a wide smear where the surface is rougher. Wet ground draws them out towards the eye.
uniform int gNeonN; uniform vec3 gNeonAt; uniform vec4 gNeonA[${NEONS}], gNeonB[${NEONS}], gNeonC[${NEONS}];
void gNeon(vec3 p, vec3 n, vec3 look, float rough, float wet, inout vec3 shone, inout vec3 seen) {
  vec3 R = reflect(look, n); float soft = .015 + rough * .42;
  for (int i = 0; i < ${NEONS}; i++) { if (i >= gNeonN) break; vec3 A = gNeonA[i].xyz, E = gNeonB[i].xyz - A, w = p - A; float c = dot(E, E), e = dot(E, w);
    vec3 d = A + E * clamp(e / c, 0., 1.) - p; float r = length(d) + 1e-4, out_ = smoothstep(55., 25., r); if (out_ <= 0.) continue;
    shone += gNeonC[i].rgb * gNeonA[i].w * clamp(dot(n, d) / r * .85 + .15, 0., 1.) / (.5 + r * (1. + r * .07)) * out_;
    float b = dot(R, E), k = max(c - b * b, 1e-3), s = max((b * e - c * dot(R, w)) / k, 0.); vec3 Q = A + E * clamp((e + b * s) / c, 0., 1.); s = dot(Q - p, R); if (s <= 0.) continue;
    vec3 miss = p + R * s - Q; miss.y *= mix(1., .3, wet); float off = length(miss) / (s + .2); seen += gNeonC[i].rgb * gNeonB[i].w * exp(-off * off / (soft * soft)) * .07 / (.07 + soft * s) * out_; } }
float gHash(vec2 p) { vec3 q = fract(p.xyx * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float gNoise(vec2 p) { vec2 i = floor(p), f = fract(p); f *= f * (3. - 2. * f); return mix(mix(gHash(i), gHash(i + vec2(1., 0.)), f.x), mix(gHash(i + vec2(0., 1.)), gHash(i + 1.), f.x), f.y); }
// Low beams: bright ahead, cut off just above level so they do not light the sky.
float gBeamAt(vec3 p, vec3 n) {
  vec3 d = p - gBeam.xyz; float f = dot(d, gBeamF); if (gBeam.w <= 0. || f < .1 || f > 130.) return 0.;
  float h = dot(d, gBeamR) / (f + 1.2), v = dot(d, gBeamU) / (f + .6), r = length(d);
  float shape = exp(-h * h * 5.5) * mix(.035, 1., smoothstep(.028, -.012, v)) * smoothstep(-1.1, -.28, v) * exp(-r / 27.) * smoothstep(.1, 2.5, f);
  float face = dot(n, -d / r); return gBeam.w * shape * smoothstep(-.02, .03, face) * (.3 + .7 * face);
}`;
const AFTER = `
#ifndef ROOFED
#define ROOFED 1.
#endif
#ifndef BEAMED
#define BEAMED 1.
#endif
{ float gOpen = ROOFED; // under a car's roof the lamps, beams and lightning outside barely reach
  vec3 gP = cameraPosition - vViewPosition * mat3(viewMatrix), gN = geometryNormal * mat3(viewMatrix);
  for (int i = 0; i < ${LAMPS}; i++) { vec3 d = gLamp[i].xyz - gP; float across = dot(d.xz, d.xz); if (gLamp[i].w <= 0. || across > 1764. || d.y < 0.) continue;
    float r2 = dot(d, d); vec3 l = d / sqrt(r2); IncidentLight gl; gl.visible = true; gl.direction = normalize((viewMatrix * vec4(l, 0.)).xyz);
    gl.color = vec3(1., .9, .76) * gLamp[i].w * gOpen * 190. / (r2 + 12.) * smoothstep(.1, .42, l.y) * smoothstep(1764., 900., across); RE_Direct(gl, geometryPosition, geometryNormal, geometryViewDir, geometryClearcoatNormal, material, reflectedLight); }
  reflectedLight.directDiffuse += BRDF_Lambert(material.diffuseContribution) * gOpen * (gBeamAt(gP, gN) * BEAMED * vec3(1., .96, .9) + gAir.x * vec3(2.6, 2.9, 3.6) * (.45 + .55 * max(gN.y, 0.)));
  if (gNeonN > 0 && distance(gP, gNeonAt) < 85.) { vec3 shone = vec3(0.), seen = vec3(0.), eye = normalize(gP - cameraPosition); float wet = gAir.y * ROOFED * step(.8, gN.y);
    gNeon(gP, gN, eye, material.roughness, wet, shone, seen); float edge = pow(1. - clamp(dot(-eye, gN), 0., 1.), 5.);
    reflectedLight.directDiffuse += BRDF_Lambert(material.diffuseContribution) * shone * gOpen; reflectedLight.directSpecular += seen * gOpen * mix(material.specularColorBlended, vec3(1.), edge * (1. - material.roughness * .8)); }
  if (gUnderN > 0) { vec3 sum = gUnderglow(gP, gN, cameraPosition, gAir.y * ROOFED); sum *= material.diffuseContribution; gUnder += sum;
#ifndef UNDER_LATER
    reflectedLight.directDiffuse += gUnder;
#endif
  } }`;
// Rain darkens what faces up and makes it shine; snow lies on it. "tree" lets snow cling to rounder shapes.
const SKYWARD = kind => `
{ float up = (normal * mat3(viewMatrix)).y, damp = gAir.y * (.35 + .65 * max(up, 0.)), lies = gAir.z * ${kind === 'tree' ? 'smoothstep(.25, 1., up) * .62' : 'smoothstep(.45, .85, up) * .94'};
  material.diffuseColor *= 1. - .34 * damp; material.diffuseContribution *= 1. - .34 * damp; ${kind === 'tree' ? '' : 'material.roughness = mix(material.roughness, max(.16, material.roughness * .42), damp * .85);'}
  material.diffuseColor = mix(material.diffuseColor, vec3(.66, .7, .77), lies); material.diffuseContribution = mix(material.diffuseContribution, vec3(.66, .7, .77), lies); }`;

// One pixel that is not a number, or too bright to store, would spread through the reflections and turn every car black.
// The test reads the bits, because a graphics driver may drop an ordinary one.
const SOUND = `
{ uvec3 b = floatBitsToUint(gl_FragColor.rgb) & uvec3(0x7f800000u); if (b.x == 0x7f800000u || b.y == 0x7f800000u || b.z == 0x7f800000u) gl_FragColor.rgb = vec3(0.); gl_FragColor.rgb = clamp(gl_FragColor.rgb, 0., 900.); }`;

// Call inside a material's onBeforeCompile. kind: undefined, 'out' for things under the open sky, or 'tree'.
export function lit(s, kind) {
  Object.assign(s.uniforms, G); s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>' + HEAD).replace('#include <lights_fragment_begin>', (kind ? SKYWARD(kind) : '') + '\n#include <lights_fragment_begin>\n' + AFTER).replace('#include <opaque_fragment>', '#include <opaque_fragment>' + SOUND);
}
// Materials without changes of their own get the shared lights too.
T.MeshStandardMaterial.prototype.onBeforeCompile = function (s) { lit(s); };

// Tell every surface about the cars that carry underglow, nearest first. Each: { model, eye distance }.
const _m = new T.Vector3(), _c = new T.Color();
export function underglow(models, eye, dark, covered) {
  const list = models.filter(m => m?.look?.under && m.group.visible).map(m => [m, m.group.position.distanceToSquared(eye)]).filter(a => a[1] < 40000).sort((a, b) => a[1] - b[1]).slice(0, UNDERS); G.gUnderN.value = list.length;
  list.forEach(([m, d], i) => { m.shell.updateWorldMatrix(true, false); const e = m.shell.matrixWorld.elements, { width, length } = m.spec, fade = 1 - Math.max(0, Math.sqrt(d) - 150) / 50, k = (.35 + 1.25 * Math.max(dark, covered)) * fade; _c.set(m.look.glow);
    _m.set(0, 0, 0).applyMatrix4(m.shell.matrixWorld); G.gUnderAt.value[i].set(_m.x, _m.y, _m.z, 1); G.gUnderF.value[i].set(-e[8], -e[9], -e[10], width / 2 - .2); G.gUnderU.value[i].set(e[4], e[5], e[6], length / 2 - .38); G.gUnderC.value[i].set(_c.r * k, _c.g * k, _c.b * k, 0); });
}

// Tell every surface about the neon of the station that is near, or that none is. `tubes`: [from, to, colour, how much it lights, how bright its mirror image is].
export function neon(at, tubes = [], power = 1) {
  G.gNeonN.value = at ? Math.min(NEONS, tubes.length) : 0; if (!at) return; G.gNeonAt.value.copy(at);
  tubes.slice(0, NEONS).forEach(([a, b, c, shine, image], i) => { G.gNeonA.value[i].set(a.x, a.y, a.z, shine * power); G.gNeonB.value[i].set(b.x, b.y, b.z, image * power); G.gNeonC.value[i].set(...c, 0); });
}

// Lights seen directly: soft round glows for lamps, headlights, tail lights and the red beacons on towers.
export class Glows {
  constructor(scene, beacons, max = 2800) {
    Object.assign(this, { max, beacons, n: 0, pos: new Float32Array(max * 3), col: new Float32Array(max * 3), size: new Float32Array(max), scale: u(800), fog: u(0) }); const g = this.geo = new T.BufferGeometry();
    g.setAttribute('position', new T.BufferAttribute(this.pos, 3)); g.setAttribute('tint', new T.BufferAttribute(this.col, 3)); g.setAttribute('size', new T.BufferAttribute(this.size, 1)); for (const a of Object.values(g.attributes)) a.setUsage(T.DynamicDrawUsage);
    const m = new T.ShaderMaterial({ transparent: true, premultipliedAlpha: true, depthWrite: false, blending: T.AdditiveBlending, uniforms: { scale: this.scale, fog: this.fog },
      vertexShader: 'attribute vec3 tint; attribute float size; uniform float scale, fog; varying vec3 c; void main() { vec4 p = modelViewMatrix * vec4(position, 1.); float d = length(p.xyz), px = size * scale / max(.5, -p.z) * (1. + min(2., d * fog * 2.)); c = tint * exp(-d * d * fog * fog) * min(1., px / 3.); p.xyz *= 1. - min(.45, d * .3) / d; gl_Position = projectionMatrix * p; gl_PointSize = clamp(px, 3., 420.); }',
      fragmentShader: 'varying vec3 c; void main() { float r = length(gl_PointCoord - .5) * 2.; float f = exp(-r * r * 26.) + .1 * exp(-r * r * 5.) * smoothstep(1., .6, r); gl_FragColor = vec4(c * f, 0.); }' });
    this.points = new T.Points(g, m); this.points.frustumCulled = false; this.points.renderOrder = 6; scene.add(this.points);
  }
  start() { this.n = 0; }
  add(x, y, z, r, g, b, size) { if (this.n >= this.max) return; const i = this.n++; this.pos[i * 3] = x; this.pos[i * 3 + 1] = y; this.pos[i * 3 + 2] = z; this.col[i * 3] = r; this.col[i * 3 + 1] = g; this.col[i * 3 + 2] = b; this.size[i] = size; }
  finish(eye, dark, time) {
    if (dark > .05) for (const [k, b] of this.beacons.entries()) if (Math.hypot(b.x - eye.x, b.z - eye.z) < 6000) { const p = .25 + .75 * Math.max(0, Math.sin(time * 2.1 + k * 1.7)) ** 2; this.add(b.x, b.y, b.z, 1.6 * p * dark, .05 * p, .03 * p, 3.4); }
    this.geo.setDrawRange(0, this.n); for (const a of Object.values(this.geo.attributes)) a.needsUpdate = true;
  }
}

// Rain and snow in a box that travels with the camera.
export class Falling {
  constructor(scene, count = 9000) {
    const g = new T.InstancedBufferGeometry(), at = new Float32Array(count * 4); for (let i = 0; i < at.length; i++) at[i] = Math.random(); this.count = count;
    g.setAttribute('position', new T.Float32BufferAttribute([-1, 0, 0, 1, 0, 0, 1, 1, 0, -1, 1, 0], 3)); g.setIndex([0, 1, 2, 0, 2, 3]); g.setAttribute('at', new T.InstancedBufferAttribute(at, 4));
    this.v = { drift: u(new T.Vector3()), streak: u(new T.Vector3(0, -.2, 0)), air: u(new T.Vector3()), snow: u(0), amount: u(0), px: u(.002), gBeam: G.gBeam, gBeamF: G.gBeamF, gLamp: G.gLamp, time: G.gTime }; this.last = new T.Vector3();
    this.mesh = new T.Mesh(g, new T.ShaderMaterial({ transparent: true, depthWrite: false, side: T.DoubleSide, uniforms: this.v,
      vertexShader: `attribute vec4 at; uniform vec3 drift, streak, air, gBeamF; uniform vec4 gBeam, gLamp[${LAMPS}]; uniform float snow, amount, px, time; varying vec4 c; varying vec2 q;
        void main() { vec3 box = vec3(44., 26., 44.), w = mod(at.xyz * box + drift - cameraPosition + box * .5, box) - box * .5; if (snow > .5) w.xz += sin(time * (.6 + at.w) + at.zx * 40.) * .35;
          float d = length(w), wide = snow > .5 ? .014 + .014 * at.w : .0028; vec3 side = normalize(cross(streak, w) + 1e-5), p = w + cameraPosition; float real = wide; wide = max(wide, d * px); vec3 go = snow > .5 ? streak + normalize(cross(side, w)) * wide * 2. : streak;
          p += side * position.x * wide + go * (position.y - .5); q = position.xy; vec3 e = p - gBeam.xyz; float f = dot(e, gBeamF); float lamp = 0.; for (int i = 0; i < ${LAMPS}; i++) { vec3 l = gLamp[i].xyz - p; if (l.y > 0.) lamp += gLamp[i].w * 9. / (dot(l, l) + 20.); }
          vec3 light = air + vec3(1., .85, .65) * lamp * .5 + vec3(1., .96, .9) * gBeam.w * .3 * smoothstep(.75, .96, f / (length(e) + .01)) * exp(-f / 16.);
          c = vec4(light, (snow > .5 ? 1.6 : .45) * real / wide * smoothstep(.25, 1.2, d) * smoothstep(22., 12., d)); if (at.w > amount) p = vec3(0., -9999., 0.); gl_Position = projectionMatrix * viewMatrix * vec4(p, 1.); }`,
      fragmentShader: 'varying vec4 c; varying vec2 q; void main() { float a = c.a * (1. - q.x * q.x) * smoothstep(0., .3, q.y) * smoothstep(1., .7, q.y); gl_FragColor = vec4(c.rgb, a); }' }));
    this.mesh.frustumCulled = false; this.mesh.renderOrder = 7; scene.add(this.mesh); g.instanceCount = count;
  }
  update(dt, now, covered, camera, light, height) {
    const snow = now.snow > now.rain, hard = (snow ? now.snow : now.rain) * (1 - covered), v = this.v; this.mesh.visible = hard > .02; v.amount.value = hard; v.snow.value = snow ? 1 : 0; _v.set(now.wind, snow ? -1.7 : -9.5, now.wind * .4);
    const p = camera.position, move = _w.copy(p).sub(this.last).divideScalar(Math.max(dt, .001)); this.last.copy(p); if (move.length() > 140 || dt <= 0) move.set(0, 0, 0); (this.go ??= new T.Vector3()).lerp(move, .3);
    v.drift.value.addScaledVector(_v, dt); for (const [a, n] of [['x', 44], ['y', 26], ['z', 44]]) v.drift.value[a] %= n; v.streak.value.copy(_v).sub(this.go).multiplyScalar(snow ? .008 : .02); v.air.value.fromArray(light); v.px.value = Math.tan(camera.fov * Math.PI / 360) / height * 1.1;
  }
}
const _v = new T.Vector3(), _w = new T.Vector3();
