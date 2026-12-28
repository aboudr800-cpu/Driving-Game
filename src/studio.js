// The photo studio of the workshop: soft boxes, a polished dark floor, and a camera that goes round the car.
// It only draws when something moved. Once everything stands still it takes some twenty more pictures, each with the camera and the lamp moved by a hair, and lays them over
// one another: edges, shadows and the blur of the floor come out as in a photograph. Then it stops, and costs nothing until the next touch.
import * as T from 'three';
import { G } from './lights.js';
import { ready } from './ready.js';

const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), ease = (k, dt) => 1 - Math.exp(-k * dt), halton = (i, b) => { let f = 1, r = 0; for (; i > 0; i = Math.floor(i / b)) r += (f /= b) * (i % b); return r; };
const NEAR = .06, FAR = 40, FOV = 26, LAMP = new T.Vector3(-2.6, 5.4, -1.7), SEEN = 7; // SEEN: from how many pictures on the better one replaces what is on screen

// What stands behind everything, by direction. The floor fades into it, so there is no edge where they meet.
const WALL = `vec3 wall(vec3 d) { float e = abs(d.y); return mix(vec3(.0140, .0152, .0170), vec3(.056, .061, .068), exp(-e * 5.2)) * mix(1., .62, smoothstep(.0, 1., e)); }`;
// Soft boxes as the paint and the metal see them: c is where one hangs, u its long side, s half its size.
const ENV = `varying vec3 d;
float box(vec3 n, vec3 c, vec3 u, vec2 s, float soft) { c = normalize(c); float f = dot(n, c); if (f <= 0.) return 0.; vec3 a = normalize(cross(u, c)), b = cross(c, a); vec2 p = vec2(dot(n, a), dot(n, b)) / f, e = smoothstep(s, s * (1. - soft), abs(p)), q = p / s; return e.x * e.y * (.30 + .95 * exp(-dot(q, q) * 1.5)); } // brighter in the middle, where the lamp is
void main() { vec3 n = normalize(d); vec3 c = mix(vec3(.040, .042, .046), vec3(.085, .088, .095), smoothstep(-.05, .9, n.y)); c = mix(c, vec3(.014, .015, .017), smoothstep(.02, -.10, n.y));
  vec3 up = vec3(0., 1., 0.), cool = vec3(.93, .97, 1.05), warm = vec3(1.03, 1., .965);
  c += warm * 7.4 * box(n, vec3(-.30, 1., .0), vec3(0., 0., 1.), vec2(.27, 1.35), .28) + cool * .55 * box(n, vec3(.35, 1., 0.), vec3(0., 0., 1.), vec2(.9, 1.6), .8);                       // the big one over the car
  c += cool * 3.6 * box(n, vec3(-1., .36, -.72), up, vec2(.20, .34), .30) + cool * .85 * box(n, vec3(-1., .17, .25), up, vec2(.75, .11), .8); // left: a tall one ahead, a low wide card along the side
  c += cool * 3.0 * box(n, vec3(-.8, .42, 1.2), up, vec2(.16, .40), .30);                                       // left, behind
  c += cool * 2.6 * box(n, vec3(1., .40, -.50), up, vec2(.18, .36), .30) + cool * 1.0 * box(n, vec3(1., .22, .55), up, vec2(.55, .14), .7); // right
  c += cool * 2.4 * box(n, vec3(.15, .30, -1.), up, vec2(.75, .07), .5) + cool * 2.8 * box(n, vec3(.1, .34, 1.), up, vec2(.8, .08), .5);     // bars ahead and behind
  // A wheel's face is a bowl: its upper half looks down and out, at the floor beside the car, and its lower half up at the lamps. So the floor there is lit, as it is in any studio, and a wide pale card stands low on each side, from the floor to well over the hub,
  // a little ahead of the wheels. A dark gap is left between the two, or metal would have no shape.
  float side = abs(n.x) / max(length(n.xz), 1e-4), fore = -n.z / max(length(n.xz), 1e-4);
  c += cool * .60 * box(n, vec3(-1., .11, -.30), up, vec2(.90, .33), .70) + cool * .54 * box(n, vec3(1., .11, -.30), up, vec2(.90, .33), .70);
  if (n.y < 0.) { float d = -n.y; c += warm * .46 * smoothstep(.05, .20, d) * (1. - .85 * smoothstep(.55, .93, d)) * smoothstep(.25, .80, side) * (.72 + .28 * sin(fore * 5. + d * 6.)); }
  gl_FragColor = vec4(c, 1.); }`;

const quad = (() => { const g = new T.BufferGeometry(); g.setAttribute('position', new T.BufferAttribute(new Float32Array([-1, -1, 0, 3, -1, 0, -1, 3, 0]), 3)); return g; })();
class Pass { // one picture made from another
  constructor(fragment, uniforms, o = {}) { this.u = uniforms; this.scene = new T.Scene(); this.eye = new T.Camera(); const m = this.mesh = new T.Mesh(quad, new T.ShaderMaterial({ uniforms, depthTest: false, depthWrite: false, toneMapped: false, vertexShader: 'varying vec2 at; void main() { at = position.xy * .5 + .5; gl_Position = vec4(position.xy, 0., 1.); }', fragmentShader: 'varying vec2 at;\n' + fragment, ...o })); m.frustumCulled = false; this.scene.add(m); }
  to(r, target) { r.setRenderTarget(target); r.render(this.scene, this.eye); }
}

export class Studio {
  constructor(canvas, { samples = 24 } = {}) {
    const r = this.r = new T.WebGLRenderer({ canvas, antialias: false, alpha: false, stencil: false, powerPreference: 'high-performance' }); r.toneMapping = T.NoToneMapping; r.shadowMap.enabled = true; r.shadowMap.type = T.PCFShadowMap; r.shadowMap.autoUpdate = false; r.info.autoReset = false; r.autoClear = false;
    r.debug.onShaderError = (gl, p, v, f) => console.error('SHADER', gl.getShaderInfoLog(f)?.slice(0, 900), gl.getShaderInfoLog(v)?.slice(0, 500), gl.getProgramInfoLog(p));
    this.canvas = canvas; this.most = samples; this.ratio = 1; this.shots = 0; this.dirty = true; this.slow = 0; this.stage = { x: 0, y: 0, w: 1, h: 1 }; this.counts = { calls: 0, triangles: 0 };
    G.gAir.value.set(0, 0, 0, 0); for (const l of [...G.gLamp.value, ...G.gGlint.value]) l.set(0, 1e4, 0, 0); // no weather and no street lamps in here

    const s = this.scene = new T.Scene(), pm = new T.PMREMGenerator(r), sky = new T.Scene(); sky.add(new T.Mesh(new T.SphereGeometry(10, 96, 64), new T.ShaderMaterial({ side: T.BackSide, vertexShader: 'varying vec3 d; void main() { d = normalize(position); gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.); }', fragmentShader: ENV })));
    s.environment = pm.fromScene(sky, 0, .1, 100, { size: 512 }).texture; pm.dispose(); s.environmentIntensity = 1;
    this.lamp = new T.DirectionalLight(0xfff6ea, 1.7); this.lamp.position.copy(LAMP); this.lamp.castShadow = true; const sh = this.lamp.shadow; sh.mapSize.set(2048, 2048); Object.assign(sh.camera, { left: -3.2, right: 3.2, top: 3.2, bottom: -3.2, near: 1, far: 12 }); sh.bias = -.0004; sh.normalBias = .006; sh.radius = 3; s.add(this.lamp);
    this.kick = new T.DirectionalLight(0xdfe9ff, .9); this.kick.position.set(3.5, 2.6, 3.2); s.add(this.kick);

    this.camera = new T.PerspectiveCamera(FOV, 1, NEAR, FAR); this.eye = { yaw: -.72, pitch: .1, far: 7, x: 0, y: .55, z: 0 }; this.goal = { ...this.eye }; this.twin = new T.PerspectiveCamera(); this.twin.matrixAutoUpdate = this.twin.matrixWorldAutoUpdate = false;
    const hdr = (o = {}) => new T.WebGLRenderTarget(4, 4, { type: T.HalfFloatType, ...o }); this.view = hdr({ samples: 4 }); this.sum = hdr({ depthBuffer: false }); this.mirror = hdr({ generateMipmaps: true, minFilter: T.LinearMipmapLinearFilter, depthTexture: new T.DepthTexture(4, 4, T.UnsignedIntType) });
    const TONE = `uniform sampler2D from; uniform float light, k;
      // Keeps the colour of a paint up to where a lamp shines in it, and only then goes to white; the darkest parts are pulled down a little.
      vec3 film(vec3 c) { c = max(c, vec3(0.)) * light; float x = min(c.r, min(c.g, c.b)); c -= (x < .08 ? x - 6.25 * x * x : .04) * .62; float p = max(c.r, max(c.g, c.b)); if (p < .74) return c; float q = 1. - .0676 / (p + .26 - .74); c *= q / p; return mix(vec3(q), c, 1. / (.15 * (p - q) + 1.)); }\n`;
    this.exposure = { value: .88 };
    this.tone = new Pass(TONE + `void main() { vec3 c = film(texture2D(from, at).rgb); gl_FragColor = vec4(min(c, vec3(1.)), 1.); }`, { from: { value: this.view.texture }, light: this.exposure, k: { value: 1 } }, { blending: T.AdditiveBlending, transparent: true });
    this.out = new Pass(TONE + `uniform float mapped; float grain(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(.06711056, .00583715)))); }
      void main() { vec3 c = texture2D(from, at).rgb * k; if (mapped < .5) c = min(film(c), vec3(1.)); c = mix(c * 12.92, 1.055 * pow(max(c, vec3(1e-6)), vec3(1. / 2.4)) - .055, step(vec3(.0031308), c)); gl_FragColor = vec4(c + (grain(gl_FragCoord.xy) - .5) / 255., 1.); }`, { from: { value: null }, light: this.exposure, k: { value: 1 }, mapped: { value: 0 } });

    // How close the car is to the floor at every spot of it, seen from below: the dark under a car is what makes it stand on the ground.
    const under = () => new T.WebGLRenderTarget(256, 512, { type: T.HalfFloatType, depthBuffer: false }); this.low = new T.WebGLRenderTarget(256, 512, { type: T.HalfFloatType }); this.lowA = under(); this.lowB = under(); const c = this.lowEye = new T.OrthographicCamera(-1.6, 1.6, 3.2, -3.2, 0, 1); c.up.set(0, 0, -1); c.position.set(0, 0, 0); c.lookAt(0, 1, 0);
    this.lowMat = new T.ShaderMaterial({ side: T.DoubleSide, vertexShader: 'varying float h; void main() { vec4 p = modelMatrix * vec4(position, 1.); h = p.y; gl_Position = projectionMatrix * viewMatrix * p; }', fragmentShader: 'varying float h; void main() { gl_FragColor = vec4(smoothstep(.06, .0, h), exp(-max(h, 0.) * 3.2), 0., 1.); }' });
    const BLUR = `uniform sampler2D from; uniform vec2 way; void main() { vec2 s = vec2(0.); float w = 0., v = 0.; for (int i = -12; i <= 12; i++) { float x = float(i) / 12., g = exp(-x * x * 3.); s.x += texture2D(from, at + way * x * .10).r * g; s.y += texture2D(from, at + way * x).g * g; w += g; } gl_FragColor = vec4(s / w, 0., 1.); }`;
    this.blurX = new Pass(BLUR, { from: { value: this.low.texture }, way: { value: new T.Vector2(.11, 0) } }); this.blurY = new Pass(BLUR, { from: { value: this.lowA.texture }, way: { value: new T.Vector2(0, .055) } });

    s.background = null; const back = this.back = new T.Mesh(new T.SphereGeometry(20, 48, 32), new T.ShaderMaterial({ side: T.BackSide, depthWrite: false, vertexShader: 'varying vec3 d; void main() { d = (modelMatrix * vec4(position, 1.)).xyz - cameraPosition; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.); }', fragmentShader: `varying vec3 d; ${WALL} void main() { gl_FragColor = vec4(wall(normalize(d)), 1.); }` })); back.renderOrder = -9; s.add(back);
    this.floorU = { mirror: { value: this.mirror.texture }, deep: { value: this.mirror.depthTexture }, under: { value: this.lowB.texture }, size: { value: new T.Vector2() }, lens: { value: 1 }, turn: { value: 0 }, lods: { value: 6 }, stray: { value: new T.Color() } }; { const k = this.kick; this.floorU.stray.value.copy(k.color).multiplyScalar(k.intensity * k.position.clone().normalize().y / Math.PI); } // the second lamp is for the car only, as it casts no shadow
    const m = new T.MeshStandardMaterial({ color: 0x33363a, roughness: .7, metalness: 0 }); m.onBeforeCompile = x => { Object.assign(x.uniforms, this.floorU); x.vertexShader = x.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vOn;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvOn = (modelMatrix * vec4(transformed, 1.)).xyz;');
      x.fragmentShader = x.fragmentShader.replace('#include <common>', `#include <common>\nvarying vec3 vOn; uniform sampler2D mirror, deep, under; uniform vec2 size; uniform float lens, turn, lods; uniform vec3 stray; ${WALL}
        float zAt(vec2 p) { float d = textureLod(deep, p, 0.).r; return d >= 1. ? 1e3 : ${(NEAR * FAR).toFixed(4)} / (${FAR.toFixed(1)} - d * ${(FAR - NEAR).toFixed(4)}); }
        vec2 disc(float i, float n, float a) { float t = i * 2.3999632 + a; return sqrt((i + .5) / n) * vec2(cos(t), sin(t)); }`).replace('#include <opaque_fragment>', `
        vec3 ray = vOn - cameraPosition; float away = length(ray); ray /= away; float r = length(vOn.xz), zf = vViewPosition.z, slope = away / zf; vec2 on = vec2(.5 - vOn.x / 3.2, .5 - vOn.z / 6.4), low = on.x > 0. && on.x < 1. && on.y > 0. && on.y < 1. ? texture2D(under, on).rg : vec2(0.);
        vec3 lamp = max(vec3(0.), reflectedLight.directDiffuse - stray * diffuseColor.rgb) * (1. - .9 * low.g) * exp(-r * r * .035), sky = diffuseColor.rgb * .30 * exp(-r * r * .02) * (1. - .97 * low.g); vec3 col = (lamp + sky) * (1. - .9 * low.r);
        // The reflection gets softer the further away what it shows is, as on a floor that is polished but not a mirror.
        vec2 p = gl_FragCoord.xy / size; p.x = 1. - p.x; vec2 shape = vec2(size.y / size.x, 1.); float a = turn + 6.2832 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))), t = 0., n = 0., z0 = zAt(p); if (z0 < 900.) { t = (z0 - zf) * 2.; n = 2.; }
        for (int i = 0; i < 8; i++) { float z = zAt(p + disc(float(i), 8., a) * shape * .055); if (z < 900.) { t += max(0., z - zf); n += 1.; } } t = n > 0. ? max(t / n, 0.) : 1.; float wide = clamp(t * slope * .017 / (zf + t) * lens, 0., .06), lod = clamp(log2(wide * size.y * .5) - 1.2, 0., lods); vec4 sum = vec4(0.);
        for (int i = 0; i < 14; i++) { vec4 c = textureLod(mirror, p + disc(float(i), 14., a) * shape * wide, lod); sum += vec4(min(c.rgb, vec3(3.)), c.a); } sum /= 14.; vec3 bounce = reflect(ray, vec3(0., 1., 0.)), seen = sum.rgb + (1. - sum.a) * wall(bounce);
        float glance = 1. - clamp(-ray.y, 0., 1.), shine = .045 + .60 * pow(glance, 4.2); col += seen * shine;
        outgoingLight = mix(col, wall(ray), smoothstep(3.6, 9.5, r)); diffuseColor.a = 1.;\n#include <opaque_fragment>`); };
    m.customProgramCacheKey = () => 'studio floor'; const f = this.floor = new T.Mesh(new T.CircleGeometry(28, 96).rotateX(-Math.PI / 2), m); f.receiveShadow = true; s.add(f);
    this.hands(canvas);
  }

  // Where on the page the car is to stand, in the page's own pixels: the panels cover the rest.
  frame(w, h, stage, dpr = Math.min(2, devicePixelRatio || 1)) {
    if (w === this.w && h === this.h && dpr === this.dpr && JSON.stringify(stage) === JSON.stringify(this.stage)) return; const fresh = w !== this.w || h !== this.h || dpr !== this.dpr; const first = !this.w; this.w = w; this.h = h; this.dpr = dpr; this.stage = stage; if (fresh) this.sized(); if (this.preset) { this.go(this.preset, first); } this.touch();
  }
  sized() { const k = this.dpr * this.ratio, W = Math.max(2, Math.round(this.w * k)), H = Math.max(2, Math.round(this.h * k)); this.r.setPixelRatio(1); this.r.setSize(W, H, false); this.view.setSize(W, H); this.sum.setSize(W, H); this.mirror.setSize(W >> 1, H >> 1); this.floorU.size.value.set(W, H); this.floorU.lods.value = Math.max(0, Math.floor(Math.log2(Math.min(W, H) / 2)) - 2); }
  touch(shape = false) { this.dirty = true; this.shots = 0; if (shape) this.shape = true; }

  // Puts a car in the studio. `view` holds the camera's places for it.
  async prepare(model) { await ready(model, { renderer: this.r, scene: this.scene, camera: this.camera, target: () => this.view }); }
  put(model) { if (this.car) this.scene.remove(this.car); this.car = model; if (model) this.scene.add(model); this.touch(true); }

  // Points the camera. o: { yaw, pitch, at: [x, y, z], box: [half width, half height] of what has to be in view }.
  go(o, now = false) {
    this.preset = o; const g = this.goal, t = Math.tan(FOV * Math.PI / 360), { w, h } = this.stage, far = Math.max(o.box[0] * this.h / (t * w), o.box[1] * this.h / (t * h)); Object.assign(g, { yaw: o.yaw, pitch: o.pitch, far, x: o.at[0], y: o.at[1], z: o.at[2] }); const e = this.eye; e.yaw = g.yaw + Math.atan2(Math.sin(e.yaw - g.yaw), Math.cos(e.yaw - g.yaw)); if (now) Object.assign(e, g); this.touch();
  }
  hands(el) {
    const down = new Map(), g = this.goal; let gap = 0, mid = null; const free = () => { this.preset = null; this.onfree?.(); this.touch(); };
    const turn = (dx, dy) => { g.yaw -= dx * .0052; g.pitch = clamp(g.pitch + dy * .0042, -.03, 1.42); free(); }, zoom = k => { g.far = clamp(g.far * k, .75, 13); free(); };
    const pan = (dx, dy) => { const k = g.far * 2 * Math.tan(FOV * Math.PI / 360) / this.h, s = Math.sin(g.yaw), c = Math.cos(g.yaw); g.x = clamp(g.x - dx * k * c, -1.6, 1.6); g.z = clamp(g.z + dx * k * s, -2.8, 2.8); g.y = clamp(g.y + dy * k, .02, 1.6); free(); };
    el.addEventListener('contextmenu', e => e.preventDefault()); el.addEventListener('pointerdown', e => { el.setPointerCapture(e.pointerId); down.set(e.pointerId, [e.clientX, e.clientY]); gap = 0; mid = null; });
    for (const n of ['pointerup', 'pointercancel']) el.addEventListener(n, e => { down.delete(e.pointerId); gap = 0; mid = null; });
    el.addEventListener('pointermove', e => { const was = down.get(e.pointerId); if (!was) return; const dx = e.clientX - was[0], dy = e.clientY - was[1]; down.set(e.pointerId, [e.clientX, e.clientY]);
      if (down.size === 1) { if (e.buttons & 2 || e.shiftKey) pan(dx, dy); else turn(dx, dy); return; } const [a, b] = [...down.values()], d = Math.hypot(a[0] - b[0], a[1] - b[1]), m = [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2]; if (gap) zoom(gap / Math.max(20, d)); if (mid) pan(m[0] - mid[0], m[1] - mid[1]); gap = Math.max(20, d); mid = m; });
    el.addEventListener('wheel', e => { e.preventDefault(); zoom(Math.exp(clamp(e.deltaY * (e.deltaMode ? 30 : 1), -240, 240) * .0011)); }, { passive: false });
    el.addEventListener('keydown', e => { const k = { ArrowLeft: [-26, 0], ArrowRight: [26, 0], ArrowUp: [0, 20], ArrowDown: [0, -20] }[e.key]; if (k) { turn(...k); e.preventDefault(); } else if (e.key === '+' || e.key === '=') zoom(.9); else if (e.key === '-') zoom(1.1); });
  }

  // One step. `moving`: something on the car moved since the last one. Returns whether another picture is wanted.
  step(dt, moving) {
    const e = this.eye, g = this.goal, k = ease(this.calm ? 60 : 7, dt); let off = 0; for (const n in g) { const d = g[n] - e[n]; off = Math.max(off, Math.abs(d)); e[n] += d * k; } if (off > .0004) this.touch(); else if (off) Object.assign(e, g); if (moving) this.touch(true);
    if (this.dirty) { this.dirty = false; this.draw(0); this.show(false); this.govern(dt); return true; } this.last = 0; if (this.shots >= this.most) return false;
    this.draw(this.shots + 1); this.r.setRenderTarget(this.sum); if (!this.shots) { this.r.setClearColor(0, 0); this.r.clear(); } this.tone.to(this.r, this.sum); this.shots++; if (this.shots >= Math.min(SEEN, this.most)) this.show(true); return this.shots < this.most;
  }
  show(still) { const u = this.out.u; u.from.value = still ? this.sum.texture : this.view.texture; u.k.value = still ? 1 / this.shots : 1; u.mapped.value = +still; this.out.to(this.r, null); }
  // A computer that cannot keep up gets a coarser picture while things move.
  govern(dt) { if (this.fixed || !(dt < .25)) return; if (this.last && dt > .024) this.slow++; else this.slow = Math.max(0, this.slow - 2); this.last = 1; if (this.slow > 24 && this.ratio * this.dpr > .7) { this.ratio *= .8; this.slow = 0; this.sized(); this.touch(); } }

  aim(n) { // n: which of the pictures; the first is taken from exactly where the camera stands
    const { camera: c, eye: e, stage: s } = this, C = Math.cos(e.pitch), at = this.at ??= new T.Vector3(); at.set(e.x, e.y, e.z); c.position.set(Math.sin(e.yaw) * C, Math.sin(e.pitch), Math.cos(e.yaw) * C).multiplyScalar(e.far).add(at); c.position.y = Math.max(.05, c.position.y); c.aspect = this.w / this.h;
    c.up.set(0, 1, 0); c.lookAt(at); if (n > 1) { const a = n * 2.4, q = Math.sqrt((n - .5) / this.most) * Math.min(.004, .0009 * e.far); c.translateX(Math.cos(a) * q); c.translateY(Math.sin(a) * q); c.lookAt(at); } // a lens has some width: what lies far behind goes a little soft
    const jx = n ? halton(n, 2) - .5 : 0, jy = n ? halton(n, 3) - .5 : 0, k = this.dpr * this.ratio; c.setViewOffset(this.w, this.h, this.w / 2 - (s.x + s.w / 2) + jx / k, this.h / 2 - (s.y + s.h / 2) + jy / k, this.w, this.h); c.updateMatrixWorld(); this.back.position.copy(c.position);
    // The same camera below the floor, turned about left to right so that all faces keep their outside.
    const t = this.twin, V = t.matrixWorldInverse.copy(c.matrixWorldInverse), m = V.elements; for (let i = 0; i < 4; i++) m[4 + i] *= -1; for (let i = 0; i < 16; i += 4) m[i] *= -1; t.matrixWorld.copy(V).invert(); t.projectionMatrix.copy(c.projectionMatrix); t.projectionMatrix.elements[8] *= -1; t.projectionMatrixInverse.copy(t.projectionMatrix).invert(); t.near = NEAR; t.far = FAR;
    this.floorU.lens.value = 1 / Math.tan(FOV * Math.PI / 360); this.floorU.turn.value = n * 1.7;
    const l = this.lamp.position.copy(LAMP); if (n) { l.x += (halton(n, 5) - .5) * 1.5; l.z += (halton(n, 7) - .5) * 2.2; }
  }
  draw(n) {
    const { r, scene: s } = this; this.aim(n); r.info.reset(); if (this.shape) { this.shape = false; this.beneath(); r.shadowMap.needsUpdate = true; } else if (n || this.jogged) r.shadowMap.needsUpdate = true; this.jogged = n > 0;
    this.floor.visible = this.back.visible = false; r.setRenderTarget(this.mirror); r.setClearColor(0, 0); r.clear(); r.render(s, this.twin); this.floor.visible = this.back.visible = true; r.setRenderTarget(this.view); r.clear(); r.render(s, this.camera); this.counts = { calls: r.info.render.calls, triangles: r.info.render.triangles };
  }
  beneath() { const { r, scene: s } = this; if (!this.car) return; this.floor.visible = this.back.visible = false; s.overrideMaterial = this.lowMat; r.setRenderTarget(this.low); r.setClearColor(0, 1); r.clear(); r.render(s, this.lowEye); s.overrideMaterial = null; this.floor.visible = this.back.visible = true; this.blurX.to(r, this.lowA); this.blurY.to(r, this.lowB); }
}
