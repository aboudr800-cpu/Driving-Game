// Fire from the exhaust: a tongue along the pipe and a round flash, gone in a tenth of a second.
// The SVJ burns hotter, as in photos of the real one: a white-hot jet with sharp blue and violet edges.
import * as T from 'three';
import { onCar, SPOTS } from './shapes.js';
import { Glows } from './lights.js';

const MAX = 48, PUFFS = 2, HOT = { svj: true };
export class Flames {
  constructor(scene) {
    const g = this.geo = new T.InstancedBufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute([-1, 0, 0, 1, 0, 0, 1, 1, 0, -1, 1, 0], 3)); g.setIndex([0, 1, 2, 0, 2, 3]);
    const put = (n, k) => { const a = new T.InstancedBufferAttribute(new Float32Array(MAX * (PUFFS + 2) * k), k); a.setUsage(T.DynamicDrawUsage); g.setAttribute(n, a); return a; }; this.at = put('at', 3); this.go = put('go', 3); this.look = put('look', 4); // look: age 0 to 1, strength, a random number, and what it is: 0 tongue, 1 round flash, 2 blue jet, 3 blue fireball
    this.gain = { value: 1 };
    const m = new T.ShaderMaterial({ transparent: true, depthWrite: false, blending: T.AdditiveBlending, side: T.DoubleSide, uniforms: { gain: this.gain },
      vertexShader: `attribute vec3 at, go; attribute vec4 look; varying vec2 q; varying vec4 k; void main() { q = position.xy; k = look; vec3 p = at, to = cameraPosition - at;
        if (look.w > 2.5) { vec3 r = normalize(cross(vec3(0., 1., 0.), to)), u = normalize(cross(to, r)); p += (r * q.x + u * (q.y * 2. - 1.)) * length(go); } else if (look.w > 1.5) { vec3 side = normalize(cross(go, to) + 1e-5); p += go * (q.y * 1.15 - .08) + side * q.x * length(go) * .42; } else if (look.w < .5) { vec3 side = normalize(cross(go, to) + 1e-5); p += go * q.y + side * q.x * length(go) * .2; } else { vec3 r = normalize(cross(vec3(0., 1., 0.), to)), u = normalize(cross(to, r)); p += (r * q.x + u * (q.y * 2. - 1.)) * length(go) * .36 + go * .18; }
        gl_Position = projectionMatrix * viewMatrix * vec4(p, 1.); }`,
      fragmentShader: `varying vec2 q; varying vec4 k; uniform float gain; float h(vec2 p) { return fract(sin(dot(p, vec2(12.99, 78.23))) * 43758.5); } float n(vec2 p) { vec2 i = floor(p), f = fract(p); f *= f * (3. - 2. * f); return mix(mix(h(i), h(i + vec2(1., 0.)), f.x), mix(h(i + vec2(0., 1.)), h(i + 1.), f.x), f.y); }
        float f(vec2 p) { return n(p) * .5 + n(p * 2.1 + 7.) * .28 + n(p * 4.3 + 3.) * .14 + n(p * 8.7) * .08; }
        void blue() { // edges are drawn sharp: soft ones look like smoke
          vec2 s = vec2(k.z * 57., k.z * 23.); float a, hot, age = k.x;
          if (k.w > 2.5) { vec2 p = vec2(q.x, q.y * 2. - 1.), w = vec2(f(p * 1.7 + s + age), f(p * 1.7 + s.yx - age)) - .5; float r = length(p + w * 1.3), full = 1. - smoothstep(0., 1., age) * .75; a = smoothstep(.62 * full, .36 * full, r) * smoothstep(1., .8, length(p)) * step(age, .999); hot = smoothstep(.42 * full, .08, r); }
          else { float w = f(vec2(q.x * 2.2 + s.x, q.y * 3.2 - age * 7.)) - .5, lick = f(vec2(q.x * 4. + s.y, q.y * 1.7 - age * 5.)) - .5, x = abs(q.x + w * 1.3 * q.y), wide = mix(.26, .78, smoothstep(0., .4, q.y)) * pow(max(1. - q.y * .86, 0.), .7), end = q.y + lick * .9 + smoothstep(.55, 1., age) * .5;
            a = smoothstep(wide, wide * .55, x) * smoothstep(.95, .72, end) * smoothstep(0., .04, q.y); hot = smoothstep(.8, .3, end) * smoothstep(.7, .4, q.y) * smoothstep(wide * .8, wide * .1, x); }
          a *= smoothstep(1., .75, age) * smoothstep(1., .82, q.y) * smoothstep(1., .85, abs(q.x)); vec3 c = mix(mix(vec3(.3, .16, 1.1), vec3(.25, .62, 1.9), smoothstep(.2, .9, a)), vec3(2.3, 2.5, 2.9), hot); gl_FragColor = vec4(c * a * (.75 + .6 * k.y) * gain, 1.); }
        void main() { if (k.w > 1.5) { blue(); return; } float a, hot; float fade = (1. - k.x) * smoothstep(0., .08, k.x + .04);
          if (k.w < .5) { float w = n(vec2(q.x * 2. + k.z * 31., q.y * 4. - k.x * 9.)); float x = abs(q.x + (w - .5) * .7 * q.y), wide = mix(.42, .95, smoothstep(0., .35, q.y)) * pow(1. - q.y, .6); a = smoothstep(wide, wide * .25, x) * smoothstep(1., .75, q.y + (w - .5) * .5); hot = smoothstep(.55, 0., q.y) * smoothstep(wide * .8, 0., x); }
          else { vec2 p = vec2(q.x, q.y * 2. - 1.); float r = length(p), t = n(normalize(p + 1e-4) * 2.6 + k.z * 40.); a = smoothstep(.45 + .5 * t, .08, r); hot = smoothstep(.4, 0., r); a *= .8; }
          vec3 c = mix(vec3(1.5, .36, .05), vec3(2.2, 1.5, .8), hot) + vec3(.1, .22, .9) * smoothstep(.3, 0., q.y) * (1. - hot) * (1. - k.w); gl_FragColor = vec4(c * a * fade * (.6 + 1.5 * k.y), 1.); }` });
    this.mesh = new T.Mesh(g, m); this.mesh.frustumCulled = false; this.mesh.renderOrder = 6; this.mesh.visible = false; scene.add(this.mesh); this.lit = []; this.shine = new Glows(scene, [], MAX * 2); this.shine.points.visible = false;
  }

  // Fire has no depth of its own, so the motion blur would take it for the road behind it and drag it out into a long smear. It is left out of the
  // picture of the world, and drawn over it once the blur is done.
  without(run) { const f = [this.mesh, this.shine.points], seen = f.map(o => o.visible); f.forEach(o => { o.visible = false; }); try { run(); } finally { f.forEach((o, i) => { o.visible = seen[i]; }); } }
  get burning() { return this.mesh.visible || this.shine.points.visible; }
  draw(renderer, camera, world) {
    if (!this.mesh.visible && !this.shine.points.visible) return; this.shine.scale.value = world.scale.value; this.shine.fog.value = world.fog.value; const auto = renderer.autoClear; renderer.autoClear = false; for (const o of [this.mesh, this.shine.points]) if (o.visible) renderer.render(o, camera); renderer.autoClear = auto;
  }

  // One of the SVJ's: a long jet of fire from the pipe that flickers for as long as the bang holds, with a ball of fire bursting off it at the start.
  burn(f, i, glows) {
    const a = f.age / f.life, put = (p, x, y, z, age, kind, seed) => { this.at.setXYZ(i, p.x, p.y, p.z); this.go.setXYZ(i, x, y, z); this.look.setXYZW(i, age, f.loud, seed, kind); i++; };
    _d.set(0, .07, 1).applyQuaternion(f.group.quaternion); const flick = .8 + .2 * Math.sin(f.age * 190 + f.seed * 40) * Math.sin(f.age * 83 + f.seed * 9), long = (.5 + .75 * f.loud) * (.5 + .5 * Math.min(1, f.age / .02)) * flick;
    put(_p, _d.x * long, _d.y * long, _d.z * long, a, 2, f.seed); put(_p, _d.x * long * .62, _d.y * long * .62, _d.z * long * .62, a, 2, (f.seed * 7.3) % 1); // a short bright one inside the long one
    for (let n = 0; n < PUFFS; n++) { const s = (f.seed * 97.3 + n * .618) % 1, age = (f.age - n * .022) / .085; if (age <= 0 || age >= 1) continue;
      _c.copy(_p).addScaledVector(_d, (.22 + n * .3 + age * .3) * (.5 + .6 * f.loud)); _c.y += (s - .3) * .1; put(_c, (.15 + .13 * Math.sqrt(age)) * (.6 + .6 * f.loud), 0, 0, age, 3, s); }
    const k = .7 * Math.min(1, (1 - a) * 2.5) * f.loud * flick; glows?.add(_p.x + _d.x * .3, _p.y + _d.y * .3, _p.z + _d.z * .3, .4 * k, .55 * k, 1.2 * k, 1.3); return i;
  }

  // `cars` holds { car, group }; each car's `bangs` are the pops its exhaust just made: `loud`, 0 to 1, and `long`, the seconds it holds.
  update(dt, cars, dark = 0) {
    const glows = this.shine; glows.start();
    this.gain.value = 1.5 - .95 * dark; // the eye opens up at night, and the blue would wash out to white
    for (const { car, group } of cars) for (const { loud, long } of car.bangs.splice(0)) for (const tip of SPOTS[car.spec.id]?.tips ?? []) for (const side of SPOTS[car.spec.id].single ? [1] : [-1, 1]) if (Math.random() < .55 + loud * .4 || HOT[car.spec.id]) this.lit.push({ car, group, tip, side, age: 0, hot: HOT[car.spec.id], life: HOT[car.spec.id] ? .09 + long * .9 + Math.random() * .03 : .06 + .08 * loud + Math.random() * .03, loud: loud * (.75 + Math.random() * .4), seed: Math.random() });
    if (this.lit.length > MAX) this.lit.splice(0, this.lit.length - MAX); let i = 0;
    this.lit = this.lit.filter(f => {
      if (f.age > f.life || !f.group.parent) return false; onCar(f.car.spec, f.group, f.tip, f.side, _p); if (f.hot) { i = this.burn(f, i, glows); f.age += dt; return true; } _d.fromArray(SPOTS[f.car.spec.id].way ?? BACK).multiply(_side.set(f.side, 1, 1)).applyQuaternion(f.group.quaternion).multiplyScalar((.3 + .75 * f.loud) * (.65 + .35 * Math.min(1, f.age / .03)));
      for (const round of [0, 1]) { this.at.setXYZ(i, _p.x, _p.y, _p.z); this.go.setXYZ(i, _d.x, _d.y, _d.z); this.look.setXYZW(i, f.age / f.life, f.loud, f.seed, round); i++; }
      const k = (1 - f.age / f.life) * f.loud; glows?.add(_p.x + _d.x * .4, _p.y + _d.y * .4, _p.z + _d.z * .4, .8 * k, .36 * k, .1 * k, 1.15); f.age += dt; return true;
    });
    glows.points.visible = glows.n > 0; if (glows.n) glows.finish(_p, 0, 0); this.geo.instanceCount = i; this.mesh.visible = i > 0; if (i) this.at.needsUpdate = this.go.needsUpdate = this.look.needsUpdate = true;
  }
}
const BACK = [0, .06, 1], _p = new T.Vector3(), _side = new T.Vector3(), _d = new T.Vector3(), _c = new T.Vector3();
