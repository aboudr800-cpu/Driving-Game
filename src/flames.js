// Fire from the exhaust: a tongue along the pipe and a round flash, gone in a tenth of a second.
// The SVJ burns hotter, as in photos of the real one: a white-hot jet with sharp blue and violet edges.
// The Huracan with its turbo kit throws a torch two metres long from each of its two pipes, that burns for most of a second, or longer from higher revs: a blue jet first, then white-hot fire that tears away from the pipes. It takes letting go of the gas at 6000 rpm or more (torch.js); otherwise the same pipes give the ordinary flame. That one is a simulated flame, filmed from the side and from behind.
import * as T from 'three';
import { onCar, SPOTS } from './shapes.js';
import { Glows } from './lights.js';
import { burnt, extra, FILM, film, torched, torchOf } from './torch.js';
import SIDE from './flames/side.webp';
import BACK_VIEW from './flames/back.webp';

const MAX = 48, PUFFS = 2, HOT = { svj: true };
// The filmed torch: 54 pictures at 60 a second, from the side 6 across and 9 down, each 3.66 m long and half as high, and from behind 9 across and 6 down, each 1.45 m wide. `TAKES`: how many can burn at once, each from both pipes. Two pipes were filmed side by side, so one flame is drawn at `SLIM` of that width, and the blue jet from behind is cut out of the picture of one pipe.
const TAKES = 12, SLIM = .44, LIFT = .35, tipsOf = spec => torchOf(spec) ? [torchOf(spec)] : SPOTS[spec.id]?.tips ?? []; // where a car's flames come out
class Torch {
  constructor(scene) {
    const g = this.geo = new T.InstancedBufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute([-1, 0, 0, 1, 0, 0, 1, 1, 0, -1, 1, 0], 3)); g.setIndex([0, 1, 2, 0, 2, 3]);
    const put = (n, k) => { const a = new T.InstancedBufferAttribute(new Float32Array(TAKES * 4 * k), k); a.setUsage(T.DynamicDrawUsage); g.setAttribute(n, a); return a; }; this.at = put('at', 3); this.go = put('go', 3); this.look = put('look', 4); this.melt = put('melt', 2); // melt: a second picture that goes over into the first, and how much of it is left. go: which way, as long as the flame is large. look: which picture, how bright, 0 from the side or 1 from behind, and which way round
    this.pics = { side: { value: null }, back: { value: null } }; this.gain = { value: 1 }; this.lift = { value: 0 }; this.lit = [];
    const m = new T.ShaderMaterial({ transparent: true, depthWrite: false, blending: T.CustomBlending, blendSrc: T.OneFactor, blendDst: T.OneMinusSrcAlphaFactor, blendSrcAlpha: T.ZeroFactor, blendDstAlpha: T.OneFactor, side: T.DoubleSide, uniforms: { ...this.pics, gain: this.gain, lift: this.lift },
      vertexShader: `uniform float lift; attribute vec3 at, go; attribute vec4 look; attribute vec2 melt; varying vec2 q, m; varying vec4 k; varying float see; void main() { q = vec2(position.x * .5 + .5, position.y); k = look; m = melt; float size = length(go); vec3 way = go / size, to = normalize(cameraPosition - at), p = at; float along = abs(dot(way, to)); p.y += lift * (1. - smoothstep(4.5, 7., distance(cameraPosition, at)));
        if (look.z < .5) { vec3 up = normalize(cross(way, to) + 1e-5); if (up.y < 0.) up = -up; p += way * (q.y * 3.66 - .065) * size + up * (q.x - .453) * look.w * 1.83 * ${SLIM} * size; see = smoothstep(.02, .4, sqrt(max(0., 1. - along * along))); }
        else { vec3 r = normalize(cross(vec3(0., 1., 0.), to)), u = cross(to, r); vec2 o = vec2((q.x - .5) * look.w, q.y - .44); see = smoothstep(.62, .96, along) * .7;
          if (look.x < 11.) { p += way * .05 + (r * o.x + u * (q.y - .5)) * .2 * size; q = vec2(.445, .44) + (q - .5) * .17; } else p += way * .5 * size + (r * o.x + u * o.y) * 1.45 * ${SLIM * .8} * size; }
        gl_Position = projectionMatrix * viewMatrix * vec4(p, 1.); }`,
      fragmentShader: `uniform sampler2D side, back; uniform float gain; varying vec2 q, m; varying vec4 k; varying float see;
        vec3 frame(float n) { vec2 p = clamp(k.z < .5 ? vec2(q.y, q.x) : q, .006, .994); return k.z < .5 ? texture2D(side, vec2((mod(n, 6.) + p.x) / 6., 1. - (floor(n / 6. + .001) + 1. - p.y) / 9.)).rgb : texture2D(back, vec2((mod(n, 9.) + p.x) / 9., 1. - (floor(n / 9. + .001) + 1. - p.y) / 6.)).rgb; }
        void main() { float n = floor(k.x), rim = k.z > .5 && k.x < 11. ? smoothstep(.085, .05, distance(q, vec2(.445, .44))) : 1.; vec3 c = rim * mix(frame(n), frame(min(n + 1., 53.)), k.x - n); if (m.y > 0.) c = mix(c, frame(floor(m.x + .5)), m.y); gl_FragColor = vec4(c * (1. + dot(c, vec3(.3)) * 1.3) * k.y * see * gain, clamp(dot(c, vec3(.5, .3, 0.)) * 1.2, 0., .85) * see); }` }); // its brightest parts are far brighter than a picture can hold, and hide what is behind them
    this.mesh = new T.Mesh(g, m); this.mesh.frustumCulled = false; this.mesh.renderOrder = 6; this.mesh.visible = false; scene.add(this.mesh);
  }
  // The pictures are only fetched for a player who meets such a car.
  load() { if (this.asked) return; this.asked = true; const get = (url, to) => new T.TextureLoader().load(url, t => { t.colorSpace = T.SRGBColorSpace; t.generateMipmaps = false; t.minFilter = T.LinearFilter; to.value = t; }); get(SIDE, this.pics.side); get(BACK_VIEW, this.pics.back); }
  // The first bang off the gas lights it, for `more` seconds longer than the film. While it burns the next bangs only feed it.
  light(car, group, loud, more = 0) { this.lit.push({ car, group, age: 0, loud, more, turn: Math.random() < .5 ? 1 : -1 }); if (this.lit.length > TAKES) this.lit.shift(); }
  feed(car, loud) { const now = this.lit.filter(f => f.car === car).at(-1); if (now && now.age < .34) now.loud = Math.max(now.loud, loud); return !!now; }
  update(dt, glows, dark) {
    let i = 0; this.gain.value = 1.7 - .8 * dark; this.lit = this.lit.filter(f => {
      const t = f.age * 60, more = f.more * 60, [n] = film(t, more); if (t >= FILM - 1 + more || !f.group.parent) return false; const tip = torchOf(f.car.spec) ?? [.1, .5, 2], size = .72 + .38 * Math.min(1, f.loud);
      if (this.pics.side.value && this.pics.back.value) for (const side of [-1, 1]) { // the pipes point a little apart, and never burn quite alike: one runs behind the other, turned over
        onCar(f.car.spec, f.group, tip, side, _p); _d.set(side * .1, 0, 1).normalize().applyQuaternion(f.group.quaternion); const own = side === f.turn, long = size * (own ? 1 : .92), [at, old, left] = film(own ? t : Math.max(0, t - 1.6), more, own ? 0 : 2);
        for (const view of [0, 1]) { this.at.setXYZ(i, _p.x, _p.y, _p.z); this.go.setXYZ(i, _d.x * long, _d.y * long, _d.z * long); this.look.setXYZW(i, at, .75 + .35 * f.loud, view, own ? 1 : -1); this.melt.setXY(i, old, left); i++; } }
      const blue = n < 11, k = (blue ? .35 : Math.min(1, (n - 10) / 4) * Math.min(1, (FILM - n) / 14)) * (.85 + .15 * Math.sin(t * 2.3 + f.turn)); for (const side of [-1, 1]) { onCar(f.car.spec, f.group, tip, side, _p); _d.set(side * .1, 0, 1).normalize().applyQuaternion(f.group.quaternion); for (const far of blue ? [.12] : [.35, 1.1]) glows?.add(_p.x + _d.x * far * size, _p.y + _d.y * far * size, _p.z + _d.z * far * size, (blue ? .25 : 1) * k * .5, (blue ? .4 : .5) * k * .5, (blue ? 1 : .14) * k * .5, blue ? .6 : 1.1); }
      f.age += dt; return true; });
    this.geo.instanceCount = i; this.mesh.visible = i > 0; if (i) this.at.needsUpdate = this.go.needsUpdate = this.look.needsUpdate = this.melt.needsUpdate = true;
  }
}
export class Flames {
  constructor(scene) {
    const g = this.geo = new T.InstancedBufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute([-1, 0, 0, 1, 0, 0, 1, 1, 0, -1, 1, 0], 3)); g.setIndex([0, 1, 2, 0, 2, 3]);
    const put = (n, k) => { const a = new T.InstancedBufferAttribute(new Float32Array(MAX * (PUFFS + 2) * k), k); a.setUsage(T.DynamicDrawUsage); g.setAttribute(n, a); return a; }; this.at = put('at', 3); this.go = put('go', 3); this.look = put('look', 4); // look: age 0 to 1, strength, a random number, and what it is: 0 tongue, 1 round flash, 2 blue jet, 3 blue fireball
    this.gain = { value: 1 }; this.torch = new Torch(scene);
    const m = new T.ShaderMaterial({ transparent: true, depthWrite: false, blending: T.AdditiveBlending, side: T.DoubleSide, uniforms: { gain: this.gain, lift: this.torch.lift },
      vertexShader: `uniform float lift; attribute vec3 at, go; attribute vec4 look; varying vec2 q; varying vec4 k; void main() { q = position.xy; k = look; vec3 p = at, to = cameraPosition - at; if (look.z > 1.5) p.y += lift * (1. - smoothstep(4.5, 7., length(to)));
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
  get all() { return [this.mesh, this.torch.mesh, this.shine.points]; }

  // Fire has no depth of its own, so the motion blur would take it for the road behind it and drag it out into a long smear. It is left out of the
  // picture of the world, and drawn over it once the blur is done.
  without(run) { const f = this.all, seen = f.map(o => o.visible); f.forEach(o => { o.visible = false; }); try { run(); } finally { f.forEach((o, i) => { o.visible = seen[i]; }); } }
  // In the mirrors the Huracan's tail would hide the flames of its turbo kit from the driver altogether, so there they burn a little higher and show over it (its ordinary ones are known by a seed above 2).
  mirrored(run) { const l = this.torch.lift; l.value = LIFT; try { run(); } finally { l.value = 0; } }
  get burning() { return this.all.some(o => o.visible); }
  draw(renderer, camera, world) {
    if (!this.burning) return; this.shine.scale.value = world.scale.value; this.shine.fog.value = world.fog.value; const auto = renderer.autoClear; renderer.autoClear = false; for (const o of this.all) if (o.visible) renderer.render(o, camera); renderer.autoClear = auto;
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
    for (const { car, group } of cars) if (torchOf(car.spec)) { this.torch.load(); const revs = torched(car); if (revs && car.bangs.length) { this.torch.light(car, group, Math.max(...car.bangs.splice(0).map(b => b.loud)), extra(revs)); burnt(car); } else car.bangs = car.bangs.filter(b => !this.torch.feed(car, b.loud)); }
    for (const { car, group } of cars) for (const { loud, long } of car.bangs.splice(0)) for (const tip of tipsOf(car.spec)) for (const side of SPOTS[car.spec.id].single ? [1] : [-1, 1]) if (Math.random() < .55 + loud * .4 || HOT[car.spec.id]) this.lit.push({ car, group, tip, side, age: 0, hot: HOT[car.spec.id], life: HOT[car.spec.id] ? .09 + long * .9 + Math.random() * .03 : .06 + .08 * loud + Math.random() * .03, loud: loud * (.75 + Math.random() * .4), seed: Math.random() + (torchOf(car.spec) ? 2 : 0) });
    if (this.lit.length > MAX) this.lit.splice(0, this.lit.length - MAX); let i = 0;
    this.lit = this.lit.filter(f => {
      if (f.age > f.life || !f.group.parent) return false; onCar(f.car.spec, f.group, f.tip, f.side, _p); if (f.hot) { i = this.burn(f, i, glows); f.age += dt; return true; } _d.fromArray(SPOTS[f.car.spec.id].way ?? BACK).multiply(_side.set(f.side, 1, 1)).applyQuaternion(f.group.quaternion).multiplyScalar((.3 + .75 * f.loud) * (.65 + .35 * Math.min(1, f.age / .03)));
      for (const round of [0, 1]) { this.at.setXYZ(i, _p.x, _p.y, _p.z); this.go.setXYZ(i, _d.x, _d.y, _d.z); this.look.setXYZW(i, f.age / f.life, f.loud, f.seed, round); i++; }
      const k = (1 - f.age / f.life) * f.loud; glows?.add(_p.x + _d.x * .4, _p.y + _d.y * .4, _p.z + _d.z * .4, .8 * k, .36 * k, .1 * k, 1.15); f.age += dt; return true;
    });
    this.torch.update(dt, glows, dark); glows.points.visible = glows.n > 0; if (glows.n) glows.finish(_p, 0, 0); this.geo.instanceCount = i; this.mesh.visible = i > 0; if (i) this.at.needsUpdate = this.go.needsUpdate = this.look.needsUpdate = true;
  }
}
const BACK = [0, .06, 1], _p = new T.Vector3(), _side = new T.Vector3(), _d = new T.Vector3(), _c = new T.Vector3();
