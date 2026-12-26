// Fire from the exhaust: a tongue along the pipe and a round flash, gone in a tenth of a second.
import * as T from 'three';
import { onCar, SPOTS } from './shapes.js';

const MAX = 48;
export class Flames {
  constructor(scene) {
    const g = this.geo = new T.InstancedBufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute([-1, 0, 0, 1, 0, 0, 1, 1, 0, -1, 1, 0], 3)); g.setIndex([0, 1, 2, 0, 2, 3]);
    const put = (n, k) => { const a = new T.InstancedBufferAttribute(new Float32Array(MAX * 2 * k), k); a.setUsage(T.DynamicDrawUsage); g.setAttribute(n, a); return a; }; this.at = put('at', 3); this.go = put('go', 3); this.look = put('look', 4); // look: age 0 to 1, strength, a random number, and 1 for the round flash
    const m = new T.ShaderMaterial({ transparent: true, depthWrite: false, blending: T.AdditiveBlending, side: T.DoubleSide,
      vertexShader: `attribute vec3 at, go; attribute vec4 look; varying vec2 q; varying vec4 k; void main() { q = position.xy; k = look; vec3 p = at, to = cameraPosition - at;
        if (look.w < .5) { vec3 side = normalize(cross(go, to) + 1e-5); p += go * q.y + side * q.x * length(go) * .2; } else { vec3 r = normalize(cross(vec3(0., 1., 0.), to)), u = normalize(cross(to, r)); p += (r * q.x + u * (q.y * 2. - 1.)) * length(go) * .36 + go * .18; }
        gl_Position = projectionMatrix * viewMatrix * vec4(p, 1.); }`,
      fragmentShader: `varying vec2 q; varying vec4 k; float h(vec2 p) { return fract(sin(dot(p, vec2(12.99, 78.23))) * 43758.5); } float n(vec2 p) { vec2 i = floor(p), f = fract(p); f *= f * (3. - 2. * f); return mix(mix(h(i), h(i + vec2(1., 0.)), f.x), mix(h(i + vec2(0., 1.)), h(i + 1.), f.x), f.y); }
        void main() { float a, hot; float fade = (1. - k.x) * smoothstep(0., .08, k.x + .04);
          if (k.w < .5) { float w = n(vec2(q.x * 2. + k.z * 31., q.y * 4. - k.x * 9.)); float x = abs(q.x + (w - .5) * .7 * q.y), wide = mix(.42, .95, smoothstep(0., .35, q.y)) * pow(1. - q.y, .6); a = smoothstep(wide, wide * .25, x) * smoothstep(1., .75, q.y + (w - .5) * .5); hot = smoothstep(.55, 0., q.y) * smoothstep(wide * .8, 0., x); }
          else { vec2 p = vec2(q.x, q.y * 2. - 1.); float r = length(p), t = n(normalize(p + 1e-4) * 2.6 + k.z * 40.); a = smoothstep(.45 + .5 * t, .08, r); hot = smoothstep(.4, 0., r); a *= .8; }
          vec3 c = mix(vec3(1.5, .36, .05), vec3(2.2, 1.5, .8), hot) + vec3(.1, .22, .9) * smoothstep(.3, 0., q.y) * (1. - hot) * (1. - k.w); gl_FragColor = vec4(c * a * fade * (.6 + 1.5 * k.y), 1.); }` });
    this.mesh = new T.Mesh(g, m); this.mesh.frustumCulled = false; this.mesh.renderOrder = 6; this.mesh.visible = false; scene.add(this.mesh); this.lit = [];
  }

  // `cars` holds { car, group }; each car's `bangs` are the pops its exhaust just made, 0 to 1 loud.
  update(dt, cars, glows) {
    for (const { car, group } of cars) for (const loud of car.bangs.splice(0)) for (const tip of SPOTS[car.spec.id]?.tips ?? []) for (const side of [-1, 1]) if (Math.random() < .55 + loud * .4) this.lit.push({ car, group, tip, side, age: 0, life: .06 + .08 * loud + Math.random() * .03, loud: loud * (.75 + Math.random() * .4), seed: Math.random() });
    if (this.lit.length > MAX) this.lit.splice(0, this.lit.length - MAX); let i = 0;
    this.lit = this.lit.filter(f => {
      if (f.age > f.life || !f.group.parent) return false; onCar(f.car.spec, f.group, f.tip, f.side, _p); _d.set(0, .06, 1).applyQuaternion(f.group.quaternion).multiplyScalar((.3 + .75 * f.loud) * (.65 + .35 * Math.min(1, f.age / .03)));
      for (const round of [0, 1]) { this.at.setXYZ(i, _p.x, _p.y, _p.z); this.go.setXYZ(i, _d.x, _d.y, _d.z); this.look.setXYZW(i, f.age / f.life, f.loud, f.seed, round); i++; }
      const k = (1 - f.age / f.life) * f.loud; glows?.add(_p.x + _d.x * .4, _p.y + _d.y * .4, _p.z + _d.z * .4, .8 * k, .36 * k, .1 * k, 1.15); f.age += dt; return true;
    });
    this.geo.instanceCount = i; this.mesh.visible = i > 0; if (i) this.at.needsUpdate = this.go.needsUpdate = this.look.needsUpdate = true;
  }
}
const _p = new T.Vector3(), _d = new T.Vector3();
