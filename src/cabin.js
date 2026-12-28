// Seen from the driver's seat: rain on the glass, the wipers that clear it, and mirrors that show what is behind.
import * as T from 'three';
import { FullScreenQuad } from 'three/addons/postprocessing/Pass.js';
import { G } from './lights.js';

const u = v => ({ value: v }), _a = new T.Vector3(), _b = new T.Vector3(), _c = new T.Vector3(), Y = new T.Vector3(0, 1, 0);
// The windscreen's curve: how far it bulges at x and the distance s up the slope.
const CURVE = 'uniform vec2 up; uniform float curve[6]; float bulge(vec2 q) { float x = q.x * q.x, s = q.y; return curve[0] + curve[1] * x + curve[2] * s + curve[3] * s * s + curve[4] * x * s + curve[5] * x * x; }\n';

// Drops: every little square of glass gets one now and then, at a time that depends only on the drop clock. `since` is when the blade last passed.
const DROPS = `
uniform float drops, water, snow, run, fast;
vec3 rnd(vec3 p) { p = fract(p * vec3(.1031, .1030, .0973)); p += dot(p, p.yxz + 33.33); return fract((p.xxy + p.yxx) * p.zyx); }
// Gives the slope of the drop's surface and how much of this spot it covers.
vec3 beads(vec2 p, float cell, float every, float share, float since, float salt) {
  vec2 id = floor(p / cell), f = fract(p / cell) - .5; vec3 h = rnd(vec3(id, salt)); float t = drops / every + h.x, k = floor(t), age = fract(t), landed = (k - h.x) * every;
  vec3 g = rnd(vec3(id, salt + 7. + mod(k, 97.))); float r = .1 + .27 * g.z * g.z + .05 * min(1., age * 4.); vec2 d = (f - (g.xy - .5) * (1. - 2. * r)) / r; d.x *= 1. + .3 * (h.z - .5); d += .16 * sin(d.yx * 2.5 + h.zy * 20.);
  float l = length(d), on = step(h.y, share) * step(since, landed) * smoothstep(1., .9, age); return vec3(d * smoothstep(1.15, .6, l), smoothstep(1., .82, l) * on);
}
// Drops heavy enough to run, down when slow and up the glass when the wind takes them.
vec3 runners(vec2 p, float since, float share) {
  float way = fast > .5 ? 1. : -1., still = abs(fast * 2. - 1.); vec2 cell = vec2(.034, .15), q = vec2(p.x + .004 * sin(p.y * 47.) + .0025 * sin(p.y * 113.), p.y - run); float col = floor(q.x / cell.x); q.y += rnd(vec3(col, 3., 1.)).x * cell.y;
  vec2 id = floor(q / cell), f = (fract(q / cell) - .5) * cell; vec3 h = rnd(vec3(id, 5.)); f.x -= (h.x - .5) * cell.x * .5; float r = .0022 + .0026 * h.y; vec2 d = f / r; d.y *= .75; float l = length(d), on = step(h.z, share) * smoothstep(.0, .6, drops - since - h.x * 2.) * still;
  float back = -f.y * way, tail = smoothstep(.05, .0, back) * step(0., back) * smoothstep(1., .5, abs(f.x) / (r * .5)); float dots = tail * step(.45, rnd(vec3(floor(p.y * 260.), col, 9.)).x);
  return vec3(d * smoothstep(1.2, .5, l) + vec2(f.x / r, 0.) * dots, max(smoothstep(1., .8, l), dots * .8) * on);
}
vec3 wetGlass(vec2 p, float since) {
  float open = since < -1e5 ? 1. : 0.; vec3 a = beads(p, .021, 5., water * .5, since, 1.), b = beads(p + .37, .0125, 3.6, water * .75, since, 2.), c = beads(p + .71, .0068, 2.6, water, since, 3.), d = runners(p, since, water * .55);
  vec3 o = c; o = mix(o, b, b.z); o = mix(o, a, a.z); return mix(o, d, d.z);
}`;

const AIM = [[-.13, -.045, 1], [0, -.035, 1], [.17, -.045, 1]], WIDE = [1.7, 1.15, 1.9]; // where each mirror points, and how much more than flat glass it shows

export class Cabin {
  constructor(renderer) {
    this.renderer = renderer; this.on = true; this.turn = 0;
    this.behind = new T.WebGLRenderTarget(4, 4, { type: T.HalfFloatType, depthBuffer: false, generateMipmaps: true, minFilter: T.LinearMipmapLinearFilter });
    this.copy = new FullScreenQuad(new T.ShaderMaterial({ uniforms: { map: u(null) }, vertexShader: 'varying vec2 v; void main() { v = uv; gl_Position = vec4(position.xy, 0., 1.); }', fragmentShader: 'varying vec2 v; uniform sampler2D map; void main() { gl_FragColor = vec4(min(texture2D(map, v).rgb, vec3(12.)), 1.); }', depthTest: false, depthWrite: false }));
    this.wet = { drops: u(0), water: u(0), snow: u(0), run: u(0), fast: u(0) }; this.sweep = { now: u(new T.Vector4()), clock: u(new T.Vector4()) };
    this.camera = new T.PerspectiveCamera(); this.camera.matrixAutoUpdate = false; this.eye = new T.Vector3(1e9, 0, 0);
  }

  // Takes over the glass, wipers and mirrors of the car now being driven.
  fit(model, spec) {
    // The SVJ's engine cover would fill its middle mirror, so that one looks past it.
    this.dispose(); this.past = { svj: 2.7, mclaren: 2.2 }[spec.id] ?? .03; this.model = model; const m = model.model; this.parts = model.moving; if (!this.parts) return; const { up, curve, s } = m.screen;
    const shape = this.shape = { up: u(new T.Vector2(...up)), curve: u(curve) };
    // Wipers: the real arms, turned about their pivots and kept against the curve of the glass.
    m.wipers.forEach((w, i) => { for (const mesh of this.parts.wipers[i]) this.arm(mesh, w, this.angles[i], shape); });
    // The glass gets a second, wet skin.
    const wipe = m.wipers.map(w => new T.Vector4(...w.pivot, w.angle, w.sweep)), blade = m.wipers.map(w => new T.Vector3(w.miss, ...w.reach));
    const mat = this.skin = new T.ShaderMaterial({ transparent: true, depthWrite: false, side: T.DoubleSide, uniforms: { ...shape, ...this.wet, ...this.sweep, wipe: u(wipe), blade: u(blade), ends: u(new T.Vector2(...s)), world: u(this.behind.texture), size: u(this.size ??= new T.Vector2(1, 1)), day: G.gDay, air: G.gAir, back: u(spec.id === 'svj' ? .47 : -9), slide: u(new T.Vector2()), sill: u(new T.Vector2(-9, 0)), open: u(0) },
      vertexShader: 'uniform vec2 slide, sill; uniform float open; varying float over; varying vec3 at, face; void main() { at = position; face = normal; vec3 p = position; p.xy += slide * open; over = p.y - sill.x - sill.y * p.z; gl_Position = projectionMatrix * modelViewMatrix * vec4(p, 1.); }',
      fragmentShader: `varying float over; varying vec3 at, face; uniform vec2 up, ends, size; uniform sampler2D world; uniform vec4 wipe[2], now, clock, air; uniform vec3 blade[2], day; uniform float back;${DROPS}
        // The drop clock when a blade last passed here.
        float wiped(vec2 q) { float best = -1e6; for (int i = 0; i < 2; i++) { vec2 d = q - wipe[i].xy; float r = length(d); if (r < blade[i].y || r > blade[i].z) continue; float a = (atan(d.y, d.x) - wipe[i].z - asin(clamp(blade[i].x / r, -1., 1.))) / wipe[i].w; if (a < 0. || a > 1.) continue;
            float u = acos(1. - 2. * a) / 6.2831853, v = 1. - u, k = now.x, t = clock.x < -1e5 ? -1e6 : now.y < .5 ? mix(clock.x, clock.z, v) : k > v ? mix(clock.x, clock.w, v / k) : k > u ? mix(clock.x, clock.w, u / k) : clock.y < -1e5 ? -1e6 : mix(clock.y, clock.z, v); best = max(best, t); } return best; }
        void main() {
          if (over < 0.) discard; vec3 n = normalize(face); vec2 p; float since = -1e6, s = dot(at.yz, up); bool front = abs(n.y) > .7 && s < ends.y + .01 && at.z < -.1;
          if (front) { p = vec2(at.x, s); since = wiped(p); } else if (abs(n.x) > .6) p = fast > .5 ? vec2(at.y, at.z) : vec2(at.z, at.y); else if (at.z > back && at.z > -.3) p = vec2(at.x, at.z - at.y); else discard;
          vec3 g = wetGlass(p, since); vec2 here = gl_FragCoord.xy / size; float l = length(g.xy);
          // A drop is a tiny lens: it shows the view upside down, darker at the rim and with a glint on top.
          vec2 tilt = abs(n.x) > .6 ? vec2(g.x * -sign(n.x), g.y) : g.xy; vec3 seen = textureLod(world, clamp(here - tilt * vec2(.07, .13), .002, .998), 1.6).rgb; seen *= mix(1.05, .5, smoothstep(.55, 1., l)); seen += (day * .1 + air.x * .5) * smoothstep(.45, .1, length(g.xy - vec2(-.3, .42)));
          vec3 flake = day * .55 + .02 + textureLod(world, here, 5.).rgb * .35; seen = mix(seen, flake, snow * .85);
          // Between the drops a wet film softens the view until the blade takes it away.
          float film = (since < -1e5 ? 1. : smoothstep(0., 2.6, drops - since)) * water * water * .5; float w = sin(p.x * 60. + sin(p.y * 41.) * 2.) * sin(p.y * 53. + run * 20.); vec3 blur = textureLod(world, here + w * vec2(.004, .006), 2.6).rgb;
          float fresh = since < -1e5 ? 0. : smoothstep(.22, 0., drops - since) * water * .22; film = max(film, fresh); gl_FragColor = vec4(mix(blur, seen, g.z), max(film, g.z * .96)); }` });
    // The driver's window carries its drops along as it slides.
    const side = this.sideSkin = new T.ShaderMaterial({ transparent: true, depthWrite: false, side: T.DoubleSide, vertexShader: mat.vertexShader, fragmentShader: mat.fragmentShader }); side.uniforms = { ...mat.uniforms, ...model.pane };
    this.skins = [...this.parts.glass, ...(this.parts.pane ? [this.parts.pane] : [])].map(g => { const x = new T.Mesh(g.geometry, g === this.parts.pane ? side : mat); x.renderOrder = 3; x.visible = false; g.parent.add(x); return x; });
    // Mirrors.
    this.mirrors = this.parts.mirrors.map((mesh, i) => { if (!mesh) return null;
      const pts = mesh.geometry.attributes.position, c = mesh.geometry.boundingBox.getCenter(new T.Vector3()), box = mesh.geometry.boundingBox, wide = (box.max.x - box.min.x) / (box.max.y - box.min.y), rt = new T.WebGLRenderTarget(Math.round(i === 1 ? 256 * Math.min(4, wide) : 512), i === 1 ? 256 : Math.round(512 / wide), { type: T.HalfFloatType, samples: 4 }), see = new T.Matrix4();
      const m = new T.ShaderMaterial({ side: T.DoubleSide, uniforms: { ...this.wet, map: u(rt.texture), see: u(see), mid: u(c), tint: u(1), rain: u(i === 1 ? 0 : 1), day: G.gDay }, vertexShader: 'uniform mat4 see; varying vec4 to; varying vec3 at; void main() { at = position; to = see * vec4(position, 1.); gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.); }',
        fragmentShader: `varying vec4 to; varying vec3 at; uniform sampler2D map; uniform vec3 mid, day; uniform float tint, rain;${DROPS}
          void main() { vec2 q = to.xy / to.w * .5 + .5; vec3 c = texture2D(map, q).rgb; if (rain * water > .02) { vec2 p = at.xy; vec3 a = beads(p, .015, 6., water * .4, -1e6, 1.), b = beads(p + .37, .008, 4., water * .6, -1e6, 2.); a = mix(b, a, a.z); c = mix(c, mix(texture2D(map, clamp(q - a.xy * vec2(-.2, .3), .01, .99)).rgb * mix(1., .55, smoothstep(.5, 1., length(a.xy))), day * .6, snow * .8), a.z * .95); }
            gl_FragColor = vec4(c * tint * vec3(.94, .98, 1.), 1.); }` });
      return { mesh, c, pts, rt, m, see, plain: mesh.material, i, cam: new T.Matrix4(), proj: new T.Matrix4(), fov: 20, fresh: false };
    }).filter(Boolean); this.eye.set(1e9, 0, 0); this.shown = false;
  }
  angles = [u(0), u(0)];

  arm(mesh, w, angle, shape) {
    const m = mesh.material, was = m.onBeforeCompile; m.userData.moves = true; const key = m.customProgramCacheKey(); mesh.frustumCulled = false; mesh.castShadow = false;
    m.onBeforeCompile = s => {
      was(s); Object.assign(s.uniforms, shape, { turn: angle, pivot: u(new T.Vector2(...w.pivot)), low: u(w.low) });
      s.vertexShader = s.vertexShader.replace('#include <common>', `#include <common>\nuniform float turn, low; uniform vec2 pivot;${CURVE}vec2 swing(vec2 q) { float c = cos(turn), s = sin(turn); return vec2(c * q.x - s * q.y, s * q.x + c * q.y); }`)
        .replace('#include <beginnormal_vertex>', '#include <beginnormal_vertex>\n{ vec3 n = objectNormal; vec2 q = swing(vec2(n.x, dot(n.yz, up))); float h = n.y * up.y - n.z * up.x; objectNormal = vec3(q.x, up * q.y + vec2(up.y, -up.x) * h); }')
        .replace('#include <begin_vertex>', '#include <begin_vertex>\n{ vec2 q = vec2(position.x, dot(position.yz, up)); float h = position.y * up.y - position.z * up.x - bulge(q); q = pivot + swing(q - pivot); h += bulge(q) + (.002 - low) * smoothstep(0., .25, abs(turn)); transformed = vec3(q.x, up * q.y + vec2(up.y, -up.x) * h); }');
    }; m.customProgramCacheKey = () => key + '-wiper'; m.needsUpdate = true;
  }

  // Called every frame: turns the arms and dates the drops.
  update(wipers, dt, speed, inside, dark) {
    const w = this.wet, s = this.sweep; w.drops.value = wipers.drops % 5e4; w.water.value = wipers.water; w.snow.value = wipers.snow; const want = speed > 13 ? 1 : 0; w.fast.value += Math.sign(want - w.fast.value) * Math.min(Math.abs(want - w.fast.value), dt * 1.5);
    w.run.value = (w.run.value + dt * (w.fast.value > .5 ? Math.min(1.1, (speed - 8) * .025) : -.05) * (wipers.water > .02 ? 1 : 0)) % 1000; s.now.value.set(wipers.at / wipers.length, wipers.moving ? 1 : 0, 0, 0); s.clock.value.set(wipers.start, wipers.last, wipers.ended, wipers.drops);
    if (!this.parts) return; this.model.model.wipers.forEach((p, i) => { this.angles[i].value = p.sweep * wipers.reach; }); const wet = inside && wipers.water > .01; for (const k of this.skins) k.visible = wet; this.dripping = wet;
    const live = inside && this.on; if (live !== this.shown) { this.shown = live; for (const m of this.mirrors) { m.mesh.material = live ? m.m : m.plain; m.fresh = false; } } for (const m of this.mirrors) m.m.uniforms.tint.value = (m.i === 1 ? .82 : .88) * (1 - (m.i === 1 ? .5 : .25) * dark);
  }

  // Where each mirror has to look from so that it shows the road behind to an eye at this place in the car.
  aim(eye) {
    const turn = this.model.doors?.turn ?? 0; if (this.eye.distanceToSquared(eye) < 1e-8 && turn === this.turned) return; this.eye.copy(eye); this.turned = turn;
    for (const m of this.mirrors) {
      m.door = m.i === 1 ? null : this.model.doors?.matrix(m.i ? 'R' : 'L') ?? null; const from_ = m.door ? _d.copy(eye).applyMatrix4(_near.copy(m.door).invert()) : eye; // on an open door the mirror stays set as it was, and the eye sees it from another side
      const out = _a.set(...AIM[m.i]).normalize(), n = _b.copy(eye).sub(m.c).normalize().add(out).normalize(), from = _c.copy(from_).addScaledVector(n, -2 * _b.dot(new T.Vector3().copy(from_).sub(m.c)));
      m.cam.lookAt(from, m.c, Y).setPosition(from); const inv = new T.Matrix4().copy(m.cam).invert(), p = new T.Vector3(); let x = 0, y = 0, far = 0; for (let i = 0; i < m.pts.count; i++) { p.fromBufferAttribute(m.pts, i).applyMatrix4(inv); x = Math.max(x, Math.abs(p.x / p.z)); y = Math.max(y, Math.abs(p.y / p.z)); far = Math.max(far, -p.z); }
      m.near = far + (m.i === 1 ? this.past : .03); m.see.makePerspective(-x, x, y, -y, 1, 10).multiply(inv); const k = WIDE[m.i] * m.near; m.proj.makePerspective(-x * k, x * k, y * k, -y * k, m.near, 1400); m.fov = 2 * Math.atan(y * WIDE[m.i]) * 180 / Math.PI;
    }
  }

  // Draws one mirror a frame, or all that are in sight when `all` is set.
  reflect(scene, camera, eye, glows, all) {
    if (!this.shown || !this.parts) return; this.aim(eye); const shell = this.model.shell; shell.updateWorldMatrix(true, false); _view.multiplyMatrices(camera.projectionMatrix, camera.matrixWorldInverse); _field.setFromProjectionMatrix(_view);
    const seen = this.mirrors.filter(m => _field.intersectsSphere(_ball.set(m.door ? _a.copy(m.c).applyMatrix4(m.door).applyMatrix4(shell.matrixWorld) : _a.copy(m.c).applyMatrix4(shell.matrixWorld), .16))); if (!seen.length) return; const now = performance.now(), gap = all ? 11 : 4; if (now - (this.drawn ?? 0) < gap && seen.every(m => m.fresh)) return; this.drawn = now; // no mirror needs more than about 80 pictures a second
    const todo = all ? seen : [seen.find(m => !m.fresh) ?? seen[this.turn++ % seen.length]], r = this.renderer, auto = r.shadowMap.autoUpdate, size = glows.scale.value, cam = this.camera;
    r.shadowMap.autoUpdate = false; for (const m of this.mirrors) m.mesh.visible = false; for (const k of this.skins) k.visible = false;
    for (const m of todo) {
      cam.matrix.multiplyMatrices(shell.matrixWorld, m.door ? _near.multiplyMatrices(m.door, m.cam) : m.cam); cam.matrixWorldNeedsUpdate = true; cam.updateMatrixWorld(true); cam.projectionMatrix.copy(m.proj); cam.projectionMatrixInverse.copy(m.proj).invert(); cam.near = m.near; cam.far = 1400; cam.fov = m.fov;
      glows.scale.value = m.rt.height / 2 / Math.tan(m.fov * Math.PI / 360); r.setRenderTarget(m.rt); r.render(scene, cam); m.fresh = true;
    }
    glows.scale.value = size; r.setRenderTarget(null); r.shadowMap.autoUpdate = auto; for (const m of this.mirrors) m.mesh.visible = true; for (const k of this.skins) k.visible = this.dripping;
  }

  // Keeps a copy of the outside world for the drops to bend. Called after the world is drawn and before the cabin.
  grab(target) {
    if (!this.dripping) return; const w = Math.ceil(target.width / 2), h = Math.ceil(target.height / 2), r = this.renderer; if (this.behind.width !== w || this.behind.height !== h) this.behind.setSize(w, h); this.size.set(target.width, target.height);
    const auto = r.autoClear; this.copy.material.uniforms.map.value = target.texture; r.setRenderTarget(this.behind); this.copy.render(r); r.setRenderTarget(target); r.autoClear = auto;
  }

  dispose() { this.skin?.dispose(); this.sideSkin?.dispose(); for (const m of this.mirrors ?? []) { m.rt.dispose(); m.m.dispose(); } this.mirrors = []; this.skins = []; this.parts = null; this.skin = null; }
}
const _d = new T.Vector3(), _near = new T.Matrix4(), _view = new T.Matrix4(), _field = new T.Frustum(), _ball = new T.Sphere();
