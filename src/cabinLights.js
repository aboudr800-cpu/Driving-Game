// The lights inside a car: stars in the ceiling, LED strips along the doors, the dash and the middle console and under the dash for the feet, a dome light and two map lights. All of them light the cabin
// round them. Where everything is comes from cabinLights.json (tools/build_cabin_lights.mjs), what is switched on from the car's look and cabinState.js, and how it comes on and moves from cabinMotion.js.
import * as T from 'three';
import PLACES from './cabinLights.json' with { type: 'json' };
import { FITTED } from './cabinState.js';
import { fade, hush, mode, turned, welcome } from './cabinMotion.js';

export const hasLights = id => id in PLACES && !!(FITTED[id].stars || FITTED[id].ambient), LAMPS = ['dome', 'mapL', 'mapR'];
// The strips in the order the shader has them. `n`: how far along they are when the colours flow, from the feet up to the doors; `w`: how strong each is.
const LINES = [['doorL', .055, 5], ['doorR', .055, 6], ['dash', .05, 4], ['consoleL', .03, 2], ['consoleR', .03, 3], ['feetL', .36, 0], ['feetR', .6, 1]], SAME = { rearL: 0, rearR: 1, dashL: 2, dashR: 2 };
const smooth = (a, b, x) => { x = Math.min(1, Math.max(0, (x - a) / (b - a))); return x * x * (3 - 2 * x); };

// What the cabin's materials need to be lit by all this. Each strip is a straight line of light from A to B, in the car's own coordinates; A.w is how strong it is. cabinN says what there is to work out at all:
// 1 the strips, 2 the lamps; with everything off, and in cars far away, it is 0 and costs nothing.
export const LED_HEAD = `\n#define LEDS ${LINES.length}\nuniform vec4 ledA[LEDS]; uniform vec3 ledB[LEDS], ledC[LEDS], ledAll, ledTop; uniform vec4 lampP[3], lampD[3]; uniform vec3 lampC, lampR; uniform int cabinN; varying vec3 vCab, vCabN;
vec3 ledLight(vec3 p, vec3 n) { vec3 sum = ledAll; for (int i = 0; i < LEDS; i++) { if (ledA[i].w <= 0.) continue; vec3 A = ledA[i].xyz, E = ledB[i] - A, d = A + E * clamp(dot(E, p - A) / dot(E, E), 0., 1.) - p; float r2 = dot(d, d); sum += ledC[i] * (ledA[i].w * clamp(dot(n, d) / sqrt(r2 + 1e-6) * .8 + .22, 0., 1.) / (.014 + r2 * (1. + .8 * r2))); }
  return sum * (1. - .95 * smoothstep(.35, .75, n.y) * smoothstep(ledTop.x, ledTop.x + .03, p.y) * smoothstep(ledTop.y + .12, ledTop.y, p.z)) * mix(1., .4, smoothstep(ledTop.x, ledTop.x + .2, p.y)); } // the top of the dash stays dark, or the windscreen would mirror it; and a strip in its groove throws little up at the pillars and the ceiling
vec3 lampLight(vec3 p, vec3 n) { vec3 sum = vec3(0.); for (int i = 0; i < 3; i++) { if (lampP[i].w <= 0.) continue; vec3 d = lampP[i].xyz - p; float r2 = dot(d, d); vec3 l = d / sqrt(r2 + 1e-6); sum += lampC * (lampP[i].w * smoothstep(lampD[i].w, mix(lampD[i].w, 1., .68), dot(-l, lampD[i].xyz)) * clamp(dot(n, l), 0., 1.) / (r2 + .01)); } return sum; }
// The glass of a lamp that is on: whatever is pale round the place of the lamp glows itself.
vec3 lampGlass(vec3 p, vec3 c) { float pale = smoothstep(.1, .38, max(c.r, c.g)), sum = 0.; for (int i = 0; i < 3; i++) if (lampP[i].w > 0.) { vec3 d = lampP[i].xyz - p; sum += lampP[i].w * exp(-dot(d, d) / (lampR[i] * lampR[i])); } return lampC * mix(vec3(1.), c / max(max(c.r, c.g), .01), .35) * pale * min(sum, 1.6); }\n`;
// Light colours throw back so much that a cream cabin would drown in the colour of the strips; they get less of it. The baked shadows count here too.
// It stops where the cabin does: the same materials are used on the outside and under the hood.
export const LED_ADD = `\nif (cabinN > 0) { vec3 cN = normalize(vCabN) * faceDirection, cLit = vec3(0.); float cS = clamp(vShade, 0., 1.); if ((cabinN & 1) != 0) cLit += ledLight(vCab, cN) * mix(.3, 1., cS) / (1. + 1.6 * dot(material.diffuseContribution, vec3(.2126, .7152, .0722)));
  if ((cabinN & 2) != 0) { cLit += lampLight(vCab, cN) * mix(.45, 1., cS); totalEmissiveRadiance += lampGlass(vCab, diffuseColor.rgb); } reflectedLight.directDiffuse += BRDF_Lambert(material.diffuseContribution + .03) * cLit * smoothstep(roof.z - .25, roof.z - .05, vCab.z) * smoothstep(1.35, 1.05, vCab.z) * smoothstep(1.02, .92, abs(vCab.x)); }`;
// Where each spot is in the car, for parts that hang on groups of their own too, such as the steering wheel. Taken as the difference to the car's own place, so that it stays exact many miles from the middle of the map.
export const LED_VERTEX = ['\nvarying vec3 vCab, vCabN; uniform vec3 ledAt; uniform mat3 ledRot;', '\n{ mat3 r = ledRot * mat3(modelMatrix); vCab = r * transformed + ledRot * (modelMatrix[3].xyz - ledAt); vCabN = r * objectNormal; }'];
// The small light that stands in for what the seats and the sky throw back (realCar.js) must not shine on the ceiling just above it.
export const LED_CEILING = T.ShaderChunk.lights_fragment_begin.replace('getPointLightInfo( pointLight, geometryPosition, directLight );', 'getPointLightInfo( pointLight, geometryPosition, directLight ); directLight.color *= smoothstep(-.8, -.25, vCabN.y * faceDirection);');

const WARM = [1, .745, .479], RED = [1, .05, .02]; // the lamps' light, linear: #FFE0B8, and what a race car has so that the driver's eyes stay used to the dark
export class CabinLights {
  constructor(id) {
    const { stars = [], strips = {}, lamps = {}, top = [9, 9], power = 1, unseen = [] } = PLACES[id] ?? {}, own = this.owned = [], g = this.group = new T.Group(), keep = o => { own.push(o); return o; }, v3 = n => Array.from({ length: n }, () => new T.Vector3()); this.id = id; this.power = power;
    const lines = LINES.map(([k, w]) => { const l = k === 'dash' ? strips.dashR ?? strips.dashL : strips[k]; return l ? [l[0], l.at(-1), w] : [[0, 0, 0], [0, 0, 1], 0]; });
    this.lamps = LAMPS.map(k => lamps[k] ?? null); this.now = { dome: 0, mapL: 0, mapR: 0, ambient: 0, stars: 0 }; this.want = { dome: false, mapL: false, mapR: false }; this.quiet = 1; this.near = true; this.dim = 1; this.day = 1; this.tint = [0, 0, 0]; this.fresh = true; this.wake = -1; this.time = 0;
    this.uniforms = { ledAt: { value: new T.Vector3() }, ledRot: { value: new T.Matrix3() }, ledA: { value: lines.map(([a, , w]) => new T.Vector4(...a, w)) }, ledB: { value: lines.map(([, b]) => new T.Vector3(...b)) }, ledC: { value: v3(LINES.length) }, ledAll: { value: new T.Vector3() }, ledTop: { value: new T.Vector3(top[0], top[1], 0) }, cabinN: { value: 0 },
      lampP: { value: this.lamps.map(l => new T.Vector4(...l?.at ?? [0, 0, 0], 0)) }, lampD: { value: this.lamps.map(l => new T.Vector4(...l ? new T.Vector3(...l.to).normalize().toArray() : [0, -1, 0], l?.edge ?? 0)) }, lampR: { value: new T.Vector3(...this.lamps.map(l => l?.glass ?? .01)) }, lampC: { value: new T.Vector3(...id === 'nascar' ? RED : WARM) } };

    // The strips: thin tubes in one mesh, each with its own colour, a bright core and ends that die away.
    const pos = [], nor = [], on = [], ends = [], idx = [], runs = this.runs = {};
    for (const [k, line] of Object.entries(strips)) { if (unseen.includes(k)) continue; const curve = new T.CatmullRomCurve3(line.map(p => new T.Vector3(...p))), long = curve.getLength(), t = new T.TubeGeometry(curve, Math.round(long / .012), .0028, 6), n = pos.length / 3, i = LINES.findIndex(l => l[0] === k), s = i < 0 ? SAME[k] : i;
      pos.push(...t.attributes.position.array); nor.push(...t.attributes.normal.array); for (let j = 0; j < t.attributes.uv.count; j++) { const u = t.attributes.uv.getX(j); on.push(s); ends.push(Math.min(u, 1 - u) * long); } runs[k] = [idx.length, idx.length + t.index.count]; for (const j of t.index.array) idx.push(j + n); t.dispose(); }
    const geo = keep(new T.BufferGeometry()); geo.setAttribute('position', new T.Float32BufferAttribute(pos, 3)); geo.setAttribute('normal', new T.Float32BufferAttribute(nor, 3)); geo.setAttribute('strip', new T.Float32BufferAttribute(on, 1)); geo.setAttribute('ends', new T.Float32BufferAttribute(ends, 1)); geo.setIndex(idx);
    this.tube = keep(new T.ShaderMaterial({ uniforms: { tint: { value: v3(LINES.length) } }, vertexShader: `attribute float strip, ends; uniform vec3 tint[${LINES.length}]; varying vec3 vTint, vN, vV; varying float vEnd; void main() { vTint = tint[int(strip + .5)]; vEnd = ends; vec4 p = modelViewMatrix * vec4(position, 1.); vN = normalMatrix * normal; vV = -p.xyz; gl_Position = projectionMatrix * p; }`,
      fragmentShader: 'varying vec3 vTint, vN, vV; varying float vEnd; void main() { float f = abs(dot(normalize(vN), normalize(vV))), top = max(vTint.r, max(vTint.g, vTint.b)); gl_FragColor = vec4((mix(vTint, vec3(top), .02 + .13 * f * f) * (.72 + .4 * f)) * smoothstep(-.004, .02, vEnd), 1.); }' }));
    this.strips = new T.Mesh(geo, this.tube); this.strips.visible = false; if (idx.length) g.add(this.strips);

    // The stars: ends of glass fibre in the cloth, white, a few of them larger. They never shrink below a pixel or so, and dim instead. A third of them twinkle, each at its own pace. `up` counts from 0 to 1 while they come on, one after another.
    const at = [], size = []; for (let i = 0; i < stars.length; i += 4) { at.push(stars[i], stars[i + 1], stars[i + 2]); size.push(stars[i + 3]); }
    const dots = keep(new T.BufferGeometry()); dots.setAttribute('position', new T.Float32BufferAttribute(at, 3)); dots.setAttribute('size', new T.Float32BufferAttribute(size, 1));
    this.sky = keep(new T.ShaderMaterial({ transparent: true, depthWrite: false, blending: T.AdditiveBlending, uniforms: { bright: { value: 0 }, tall: { value: 1000 }, up: { value: 0 }, time: { value: 0 }, twinkle: { value: 1 } },
      vertexShader: `attribute float size; uniform float tall, bright, up, time, twinkle; varying float b; void main() { float h = fract(sin(dot(position.xz, vec2(127.1, 311.7))) * 43758.5453), k = smoothstep(h * .75, h * .75 + .25, up); if (twinkle > 0. && fract(h * 7.) < .34) k *= 1. + .34 * twinkle * sin(time * (.7 + 1.9 * h) + 40. * h);
        vec4 p = modelViewMatrix * vec4(position, 1.); float px = .0085 * size * tall * projectionMatrix[1][1] * .5 / max(.05, -p.z), big = clamp(px, 2.6, 40.); b = k * bright * min(1., px * px / (big * big)) * (.6 + .4 * size); gl_PointSize = big;
        // A star is drawn facing the eye, and the ceiling it sits on slants away behind it: lift it towards the eye by as much as the cloth would cut into it.
        float d = length(p.xyz), wide = big / (tall * projectionMatrix[1][1] * .5) * -p.z * .5, flat_ = abs(dot(normalize(p.xyz), normalMatrix * vec3(0., 1., 0.))); p.xyz *= 1. - min(.06, .003 + wide / max(flat_, .03)) / d; gl_Position = projectionMatrix * p; }`,
      fragmentShader: 'varying float b; void main() { float r = length(gl_PointCoord - .5) * 2.; gl_FragColor = vec4(vec3(.94, .97, 1.) * b * (exp(-r * r * 22.) * 1.6 + .16 * exp(-r * r * 4.) * smoothstep(1., .6, r)), 1.); }' }));
    this.stars = new T.Points(dots, this.sky); this.stars.renderOrder = 3; this.stars.visible = false; this.stars.onBeforeRender = r => { const t = r.getRenderTarget(); this.sky.uniforms.tall.value = t ? t.height : r.domElement.height; }; if (at.length) g.add(this.stars);
  }
  // `look`: what is chosen for good. The first look a car gets is there at once; later changes fade.
  set(look) { this.look = look; const c = _c.set(look.led); this.goal = [c.r, c.g, c.b]; if (this.fresh) { this.fresh = false; this.tint = [...this.goal]; Object.assign(this.now, { ambient: +this.lit(), stars: +this.starry() }); } this.stale = true; }
  // The lamps, as cabinState.js has them.
  shine(on) { for (const k of LAMPS) this.want[k] = !!on[k]; this.stale = true; }
  // `dim` is 1 by day and near 0 at night, when the eye opens up and the same light looks many times brighter. Under a roof (`cover`) it is as good as night.
  night(dim, cover = 0) { this.dim = dim; this.day = smooth(.5, 1, dim) * (1 - cover); this.stale = true; }
  welcome() { this.wake = 0; }
  lit() { return this.look.leds && this.look.ledBright > 0; }
  starry() { return this.look.stars && this.look.starBright > 0; }
  // How much light the lamps give, 0 to 1: the picture's exposure must not follow it (post.js).
  get glow() { return Math.max(...LAMPS.map(k => this.now[k])) * this.quiet; }
  // `courtesy`: a door is open in the dark (doors.js), and the dome light comes on for it, whatever its switch says.
  // `beat`: 0 to 1, for the music mode; `speed` in metres a second. Nothing is worked out while nothing changes.
  update(dt, speed = 0, beat = 0) {
    if (!this.look) return; const { now, want, look, uniforms: u } = this, goal = { dome: +(want.dome || !!this.courtesy), mapL: +want.mapL, mapR: +want.mapR, ambient: +this.lit(), stars: +this.starry() }; let busy = !!this.stale; this.time += dt;
    for (const k in goal) if (now[k] !== goal[k]) { now[k] = fade(k, now[k], goal[k], dt); busy = true; }
    if (this.tint.some((v, i) => v !== this.goal[i])) { const k = 1 - Math.exp(-dt * 9); this.tint = this.tint.map((v, i) => Math.abs(v - this.goal[i]) < .002 ? this.goal[i] : v + (this.goal[i] - v) * k); busy = true; }
    if (this.wake >= 0) { this.wake += dt; busy = true; } const hello = this.wake >= 0 ? welcome(this.wake) : null; if (!hello) this.wake = -1;
    if (now.dome + now.mapL + now.mapR > 0) { const q = hush(this.quiet, speed, dt); if (q !== this.quiet) { this.quiet = q; busy = true; } } else this.quiet = Math.abs(speed) > 2.2 ? .45 : 1;
    if (now.ambient > 0 && look.mode !== 'steady') busy = true; if (now.stars > 0) this.sky.uniforms.time.value = this.time % 3600; if (!busy) return; this.stale = false;

    // Lime or white light looks four times as bright as blue of the same strength, so what a strip throws on the cabin goes by how bright its colour looks.
    const eye = .22 + .78 * this.dim, [r, g_, b] = this.tint, top = Math.max(r, g_, b, .001), looks = (r * .2126 + g_ * .7152 + b * .0722) / top, base = now.ambient * look.ledBright * this.power, throw_ = 1.92 * base * eye / top ** .5 / (.72 + 1.55 * looks) * (1 - .8 * this.day), tube = now.ambient * (.16 + .5 * look.ledBright) * eye * 1.7; let any = 0; u.ledAll.value.set(0, 0, 0);
    LINES.forEach(([k, w, n], i) => { const m = mode(look.mode, this.time, n, beat), low = n < 2 || n > 4, l = m.level * (hello ? hello[low ? 'low' : 'high'] : 1), c = m.hue || look.mode === 'flow' ? turned(this.tint, m.hue, look.mode === 'flow') : this.tint; u.ledC.value[i].fromArray(c).multiplyScalar(throw_ * l); this.tube.uniforms.tint.value[i].fromArray(c).multiplyScalar(tube * l); if (u.ledA.value[i].w > 0) { u.ledAll.value.add(u.ledC.value[i]); any++; } });
    u.ledAll.value.multiplyScalar(any ? .08 / any : 0); const lamps = this.lamps.map((l, i) => l ? Math.max(now[LAMPS[i]] * this.quiet, i ? 0 : hello?.dome ?? 0) * (l.power ?? (i ? 4.3 : 2.3)) * eye * (1 - .5 * this.day) : 0); lamps.forEach((v, i) => { u.lampP.value[i].w = this.near ? v : 0; });
    u.cabinN.value = !this.near ? 0 : (throw_ > 0 && any ? 1 : 0) | (lamps.some(v => v > 0) ? 2 : 0); this.strips.visible = tube > 0; this.stars.visible = now.stars > 0; const s = this.sky.uniforms; s.bright.value = 5 * look.starBright ** 1.6 * eye; s.up.value = now.stars; s.twinkle.value = look.twinkle ? 1 : 0;
    this.seen = lamps[0] > 0 ? [...u.lampC.value].map(v => v * lamps[0] * .4) : any && throw_ > 0 ? this.tint.map(v => v * tube) : null; // what the cabin looks like from far off, as one spot of light
  }
  // Where the car is now.
  at(shell) { shell.updateWorldMatrix(true, false); const m = shell.matrixWorld; this.uniforms.ledAt.value.setFromMatrixPosition(m); this.uniforms.ledRot.value.setFromMatrix4(m).transpose(); }
  // Friends' cars get the full light only from close by.
  detail(near) { if (near !== this.near) { this.near = near; this.stale = true; } }
  dispose() { for (const o of this.owned) o.dispose(); }
}
const _c = new T.Color();
