// Fire from the exhaust: a tongue along the pipe and a round flash, gone in a tenth of a second.
// The SVJ burns hotter, as in photos of the real one: white at the pipe, then a soft blue and violet cloud that billows back and curls up.
import * as T from 'three';
import { onCar, SPOTS } from './shapes.js';

const MAX = 48, PUFFS = 4, HOT = { svj: true };
export class Flames {
  constructor(scene) {
    const g = this.geo = new T.InstancedBufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute([-1, 0, 0, 1, 0, 0, 1, 1, 0, -1, 1, 0], 3)); g.setIndex([0, 1, 2, 0, 2, 3]);
    const put = (n, k) => { const a = new T.InstancedBufferAttribute(new Float32Array(MAX * (PUFFS + 1) * k), k); a.setUsage(T.DynamicDrawUsage); g.setAttribute(n, a); return a; }; this.at = put('at', 3); this.go = put('go', 3); this.look = put('look', 4); // look: age 0 to 1, strength, a random number, and what it is: 0 tongue, 1 round flash, 2 blue jet, 3 blue cloud
    this.gain = { value: 1 };
    const m = new T.ShaderMaterial({ transparent: true, depthWrite: false, blending: T.AdditiveBlending, side: T.DoubleSide, uniforms: { gain: this.gain },
      vertexShader: `attribute vec3 at, go; attribute vec4 look; varying vec2 q; varying vec4 k; void main() { q = position.xy; k = look; vec3 p = at, to = cameraPosition - at;
        if (look.w > 2.5) { vec3 r = normalize(cross(vec3(0., 1., 0.), to)), u = normalize(cross(to, r)); p += (r * q.x + u * (q.y * 2. - 1.)) * length(go); } else if (look.w > 1.5) { vec3 side = normalize(cross(go, to) + 1e-5); p += go * (q.y * 1.15 - .08) + side * q.x * length(go) * .42; } else if (look.w < .5) { vec3 side = normalize(cross(go, to) + 1e-5); p += go * q.y + side * q.x * length(go) * .2; } else { vec3 r = normalize(cross(vec3(0., 1., 0.), to)), u = normalize(cross(to, r)); p += (r * q.x + u * (q.y * 2. - 1.)) * length(go) * .36 + go * .18; }
        gl_Position = projectionMatrix * viewMatrix * vec4(p, 1.); }`,
      fragmentShader: `varying vec2 q; varying vec4 k; uniform float gain; float h(vec2 p) { return fract(sin(dot(p, vec2(12.99, 78.23))) * 43758.5); } float n(vec2 p) { vec2 i = floor(p), f = fract(p); f *= f * (3. - 2. * f); return mix(mix(h(i), h(i + vec2(1., 0.)), f.x), mix(h(i + vec2(0., 1.)), h(i + 1.), f.x), f.y); }
        float f(vec2 p) { return n(p) * .5 + n(p * 2.1 + 7.) * .28 + n(p * 4.3 + 3.) * .14 + n(p * 8.7) * .08; }
        void blue() {
          vec2 s = vec2(k.z * 57., k.z * 23.); float a, hot, age = k.x;
          if (k.w > 2.5) { vec2 p = vec2(q.x, q.y * 2. - 1.), w = vec2(f(p * 1.5 + s + age * .7), f(p * 1.5 + s.yx - age * .9)) - .5; float r = length(p + w * 1.1), d = f(p * 2.3 + w * 2.6 + s); // folds of gas
            a = smoothstep(.85, .1, r) * smoothstep(.22 + .3 * age, .75, d + .28 * (1. - r)) * smoothstep(1., .7, length(p)); a *= smoothstep(0., .12, age) * pow(1. - age, 1.4); hot = smoothstep(.5, 0., r) * (1. - age) * .35; }
          else { float w = f(vec2(q.x * 1.6 + s.x, q.y * 2.6 - age * 5.)) - .5, x = abs(q.x + w * 1.1 * q.y), wide = mix(.34, .8, smoothstep(0., .6, q.y)); a = pow(smoothstep(wide, 0., x), 1.3) * smoothstep(1., .35, q.y + w * .6) * smoothstep(0., .07, q.y); a *= smoothstep(1., .45, age); hot = smoothstep(.75, .1, q.y + w * .5) * smoothstep(wide * .9, 0., x); }
          vec3 c = mix(mix(vec3(.34, .3, .8), vec3(.5, .66, 1.3), smoothstep(.1, .6, a)), vec3(2.6, 2.8, 3.2), hot); gl_FragColor = vec4(c * a * (.5 + .7 * k.y) * gain, 1.); }
        void main() { if (k.w > 1.5) { blue(); return; } float a, hot; float fade = (1. - k.x) * smoothstep(0., .08, k.x + .04);
          if (k.w < .5) { float w = n(vec2(q.x * 2. + k.z * 31., q.y * 4. - k.x * 9.)); float x = abs(q.x + (w - .5) * .7 * q.y), wide = mix(.42, .95, smoothstep(0., .35, q.y)) * pow(1. - q.y, .6); a = smoothstep(wide, wide * .25, x) * smoothstep(1., .75, q.y + (w - .5) * .5); hot = smoothstep(.55, 0., q.y) * smoothstep(wide * .8, 0., x); }
          else { vec2 p = vec2(q.x, q.y * 2. - 1.); float r = length(p), t = n(normalize(p + 1e-4) * 2.6 + k.z * 40.); a = smoothstep(.45 + .5 * t, .08, r); hot = smoothstep(.4, 0., r); a *= .8; }
          vec3 c = mix(vec3(1.5, .36, .05), vec3(2.2, 1.5, .8), hot) + vec3(.1, .22, .9) * smoothstep(.3, 0., q.y) * (1. - hot) * (1. - k.w); gl_FragColor = vec4(c * a * fade * (.6 + 1.5 * k.y), 1.); }` });
    this.mesh = new T.Mesh(g, m); this.mesh.frustumCulled = false; this.mesh.renderOrder = 6; this.mesh.visible = false; scene.add(this.mesh); this.lit = [];
  }

  // One of the SVJ's: a jet from the pipe and a few clouds that the wind carries off, growing and rising as they cool.
  burn(f, i, glows) {
    const a = f.age / f.life, put = (p, x, y, z, age, kind, seed) => { this.at.setXYZ(i, p.x, p.y, p.z); this.go.setXYZ(i, x, y, z); this.look.setXYZW(i, age, f.loud, seed, kind); i++; };
    _d.set(0, .05, 1).applyQuaternion(f.group.quaternion); const long = (.34 + .42 * f.loud) * (.6 + .4 * Math.min(1, f.age / .025)); put(_p, _d.x * long, _d.y * long, _d.z * long, a, 2, f.seed);
    const wind = 1 + Math.min(1.6, (f.car.vel?.length() ?? 0) * .035);
    for (let n = 0; n < PUFFS; n++) { const s = (f.seed * 97.3 + n * .618) % 1, late = n * .07, age = (a - late) / (1 - late); if (age <= 0) continue; const back = (.14 + n * .1 + age * .38 * wind) * (.55 + .6 * f.loud), size = (.13 + .035 * n + .19 * Math.sqrt(age)) * (.6 + .6 * f.loud);
      _c.copy(_p).addScaledVector(_d, back); _c.x += (s - .5) * .2 * age; _c.y += .03 * n + (.1 + .22 * s) * age; _c.z += (((s * 7.7) % 1) - .5) * .2 * age; put(_c, size, 0, 0, age, 3, s); }
    const k = (1 - a) * f.loud; glows?.add(_p.x + _d.x * .15, _p.y + _d.y * .15, _p.z + _d.z * .15, .34 * k, .4 * k, .8 * k, 1.1); return i;
  }

  // `cars` holds { car, group }; each car's `bangs` are the pops its exhaust just made, 0 to 1 loud.
  update(dt, cars, glows, dark = 0) {
    this.gain.value = 1.5 - 1.2 * dark; // the eye opens up at night, and the blue would wash out to white
    for (const { car, group } of cars) for (const loud of car.bangs.splice(0)) for (const tip of SPOTS[car.spec.id]?.tips ?? []) for (const side of [-1, 1]) if (Math.random() < .55 + loud * .4) this.lit.push({ car, group, tip, side, age: 0, hot: HOT[car.spec.id], life: HOT[car.spec.id] ? .13 + .13 * loud + Math.random() * .05 : .06 + .08 * loud + Math.random() * .03, loud: loud * (.75 + Math.random() * .4), seed: Math.random() });
    if (this.lit.length > MAX) this.lit.splice(0, this.lit.length - MAX); let i = 0;
    this.lit = this.lit.filter(f => {
      if (f.age > f.life || !f.group.parent) return false; onCar(f.car.spec, f.group, f.tip, f.side, _p); if (f.hot) { i = this.burn(f, i, glows); f.age += dt; return true; } _d.set(0, .06, 1).applyQuaternion(f.group.quaternion).multiplyScalar((.3 + .75 * f.loud) * (.65 + .35 * Math.min(1, f.age / .03)));
      for (const round of [0, 1]) { this.at.setXYZ(i, _p.x, _p.y, _p.z); this.go.setXYZ(i, _d.x, _d.y, _d.z); this.look.setXYZW(i, f.age / f.life, f.loud, f.seed, round); i++; }
      const k = (1 - f.age / f.life) * f.loud; glows?.add(_p.x + _d.x * .4, _p.y + _d.y * .4, _p.z + _d.z * .4, .8 * k, .36 * k, .1 * k, 1.15); f.age += dt; return true;
    });
    this.geo.instanceCount = i; this.mesh.visible = i > 0; if (i) this.at.needsUpdate = this.go.needsUpdate = this.look.needsUpdate = true;
  }
}
const _p = new T.Vector3(), _d = new T.Vector3(), _c = new T.Vector3();
