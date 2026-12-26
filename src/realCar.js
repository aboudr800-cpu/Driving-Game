// Cars made from the detailed models in src/models (built by tools/build_cars.py, credited in CREDITS.md).
import * as T from 'three';
import { lit } from './lights.js';
import { STEP } from './vehicle.js';
import { bytes } from './bytes.js';

const FILES = import.meta.glob('./models/*.bin', { query: '?inline', import: 'default', eager: true }), models = {};
export const hasModel = id => id in models;

export async function read(uri) {
  const packed = await bytes(uri);
  const buf = await new Response(new Blob([packed]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
  const size = new DataView(buf).getUint32(0, true), head = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 4, size))), base = 4 + size;
  const textures = await Promise.all(head.images.map(async ([at, n]) => {
    const t = new T.Texture(await createImageBitmap(new Blob([new Uint8Array(buf, base + at, n)], { type: 'image/webp' }), { premultiplyAlpha: 'none', colorSpaceConversion: 'none' }));
    t.flipY = false; t.wrapS = t.wrapT = T.RepeatWrapping; t.anisotropy = 8; return t;
  }));
  const parts = head.parts.map(p => {
    const g = new T.BufferGeometry(), n = p.verts, I = p.wide ? Uint32Array : Uint16Array;
    const raw = new Uint16Array(buf, base + p.pos, n * 4), pos = new Float32Array(n * 3);
    for (let i = 0; i < n; i++) for (let k = 0; k < 3; k++) pos[i * 3 + k] = p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k];
    g.setAttribute('position', new T.BufferAttribute(pos, 3));
    g.setAttribute('normal', new T.InterleavedBufferAttribute(new T.InterleavedBuffer(new Int8Array(buf, base + p.nor, n * 4), 4), 3, 0, true));
    g.setAttribute('shade', new T.InterleavedBufferAttribute(g.attributes.normal.data, 1, 3, true)); // baked soft shadowing
    g.computeBoundingBox();
    if (p.uv !== undefined) g.setAttribute('uv', new T.BufferAttribute(new Float32Array(buf, base + p.uv, n * 2), 2));
    g.setIndex(new T.BufferAttribute(new I(buf, base + p.idx, p.tris * 3), 1)); g.computeBoundingSphere();
    return { group: p.group, mat: p.mat, geo: g };
  });
  for (const m of Object.values(head.mats)) if (m.map !== undefined) textures[m.map].colorSpace = T.SRGBColorSpace;
  for (const t of textures) t.needsUpdate = true;
  return { ...head, textures, parts };
}

// Fine leather grain, drawn as a bump picture.
let grain;
function leather() {
  if (grain) return grain;
  const N = 256, h = new Float32Array(N * N), cells = 26, pts = []; let seed = 5; const rnd = () => (seed = seed * 16807 % 2147483647) / 2147483647;
  for (let i = 0; i < cells * cells; i++) pts.push([(i % cells + rnd()) / cells * N, (Math.floor(i / cells) + rnd()) / cells * N]);
  for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) {
    let a = 1e9, b = 1e9; const cx = Math.floor(x / N * cells), cy = Math.floor(y / N * cells);
    for (let j = -2; j <= 2; j++) for (let i = -2; i <= 2; i++) {
      const p = pts[(cy + j + cells) % cells * cells + (cx + i + cells) % cells]; let dx = Math.abs(p[0] - x), dy = Math.abs(p[1] - y); dx = Math.min(dx, N - dx); dy = Math.min(dy, N - dy);
      const d = Math.hypot(dx, dy); if (d < a) { b = a; a = d; } else if (d < b) b = d;
    }
    h[y * N + x] = Math.min(1, (b - a) / 4.5) ** .6 * 1.6; // creases between the cells
  }
  const px = new Uint8Array(N * N * 4), at = (i, j) => h[(j + N) % N * N + (i + N) % N];
  for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) {
    const dx = at(x - 1, y) - at(x + 1, y), dy = at(x, y - 1) - at(x, y + 1), l = Math.hypot(dx, dy, 1);
    px.set([(dx / l * .5 + .5) * 255, (dy / l * .5 + .5) * 255, 255, 255], (y * N + x) * 4);
  }
  grain = new T.DataTexture(px, N, N); grain.wrapS = grain.wrapT = T.RepeatWrapping; grain.generateMipmaps = true; grain.minFilter = T.LinearMipmapLinearFilter; grain.magFilter = T.LinearFilter; grain.anisotropy = 8; grain.needsUpdate = true;
  return grain;
}

// Baked shadowing dims light from the surroundings, as it does in life; direct sun is left alone.
// The shade value is clamped because edges can fall just outside its range.
// Grain is laid flat onto each surface from whichever side it faces, so it needs no picture coordinates.
function shaded(m, rough) {
  m.onBeforeCompile = s => {
    if (rough) s.uniforms.grain = { value: leather() };
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nattribute float shade; varying float vShade; varying vec3 vAt, vFace;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvShade = clamp(shade, 0., 1.); vAt = position; vFace = normal;');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>\nvarying float vShade; varying vec3 vAt, vFace;${rough ? '\nuniform sampler2D grain; uniform mat3 normalMatrix;' : ''}`).replace('#include <aomap_fragment>',
      '#include <aomap_fragment>\n{ float s = clamp(vShade, 0., 1.), k = mix(.24, 1., s * sqrt(s)); reflectedLight.indirectDiffuse *= k; reflectedLight.indirectSpecular *= k;\n#ifdef USE_CLEARCOAT\nclearcoatSpecularIndirect *= k;\n#endif\n}');
    if (rough) s.fragmentShader = s.fragmentShader.replace('#include <normal_fragment_maps>', `#include <normal_fragment_maps>
      { vec3 a = abs(vFace), d; vec2 g;
        if (a.x > a.y && a.x > a.z) { g = texture2D(grain, vAt.zy * 19.).xy * 2. - 1.; d = vec3(0., g.y, g.x); }
        else if (a.y > a.z) { g = texture2D(grain, vAt.xz * 19.).xy * 2. - 1.; d = vec3(g.x, 0., g.y); }
        else { g = texture2D(grain, vAt.xy * 19.).xy * 2. - 1.; d = vec3(g, 0.); }
        normal = normalize(normal + normalize(normalMatrix * vec3(0., 0., 1.)) * d.z * .2 + normalize(normalMatrix * vec3(1., 0., 0.)) * d.x * .2 + normalize(normalMatrix * vec3(0., 1., 0.)) * d.y * .2); }`);
  };
  const own = m.onBeforeCompile; m.onBeforeCompile = s => { own(s); lit(s); };
  m.customProgramCacheKey = () => rough ? 'grain' : 'shaded'; return m;
}

export const loadModels = () => Promise.all(Object.entries(FILES).map(async ([path, uri]) => {
  const id = path.match(/(\w+)\.bin$/)[1];
  try { models[id] = await read(uri); } catch (e) { console.error(`Could not load the ${id} model`, e); } // the stand-in body is used instead
}));

export class RealCar {
  constructor(spec) {
    const m = this.model = models[spec.id], root = this.group = new T.Group(), shell = this.shell = new T.Group(), { mods } = spec; root.add(shell);
    this.mid = spec.wheelbase * (spec.frontWeight - .5); shell.position.set(0, -spec.cgHeight - spec.drop, this.mid);
    this.mats = Object.fromEntries(Object.entries(m.mats).map(([k, v]) => [k, this.material(v, mods, spec)]));
    const fill = (g, name) => { for (const p of m.parts) if (p.group === name) { const x = new T.Mesh(p.geo, this.mats[p.mat]), see = this.mats[p.mat].transparent; x.castShadow = !see; x.receiveShadow = !see; if (see) x.renderOrder = 2; g.add(x); } return g; };
    fill(shell, 'body');
    // Parts that cabin.js works: wiper arms with a material each, mirror glass, and the windows.
    const some = (name, own) => m.parts.filter(p => p.group === name).map(p => { const x = new T.Mesh(p.geo, own ? this.extra(this.material(m.mats[p.mat], mods, spec)) : this.mats[p.mat]); x.receiveShadow = true; shell.add(x); return x; });
    if (m.wipers) this.moving = { wipers: [some('wiper0', true), some('wiper1', true)], mirrors: [0, 1, 2].map(i => some('mirror' + i)[0]), glass: shell.children.filter(x => x.material === this.glass) };

    // The driver's window slides down along its own slope; whatever is below the sill is not drawn.
    this.pane = { slide: { value: new T.Vector2(...(m.window?.slide ?? [0, 0])) }, sill: { value: new T.Vector2(...(m.window?.sill ?? [-9, 0])) }, open: { value: 0 } };
    if (m.window && this.moving) { const p = m.parts.find(p => p.group === 'window'), g = this.side = this.extra(this.glass.clone()), x = this.moving.pane = new T.Mesh(p.geo, g); x.renderOrder = 2; shell.add(x);
      g.onBeforeCompile = s => { Object.assign(s.uniforms, this.pane); s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nuniform vec2 slide, sill; uniform float open; varying float vOver;').replace('#include <begin_vertex>', '#include <begin_vertex>\ntransformed.xy += slide * open; vOver = transformed.y - sill.x - sill.y * transformed.z;'); s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying float vOver;').replace('#include <clipping_planes_fragment>', 'if (vOver < 0.) discard;\n#include <clipping_planes_fragment>'); lit(s); }; g.customProgramCacheKey = () => 'pane'; }

    this.turn = 0; this.steering = new T.Group(); this.steering.position.fromArray(m.steering.at); this.axis = new T.Vector3().fromArray(m.steering.axis);
    this.rim = fill(new T.Group(), 'steering'); this.steering.add(this.rim); shell.add(this.steering);

    // Front and rear wheels can differ in size; the bigger rear one matches the physics.
    const size = spec.wheelRadius / m.rear.radius;
    this.wheels = [0, 1, 2, 3].map(i => {
      const g = new T.Group(), side = new T.Group(), end = i < 2 ? 'F' : 'R', w = i < 2 ? m.front : m.rear, spin = new T.Group(), axle = new T.Group(), rest = new T.Group();
      // Spin around the axle the model's wheel really has: tilted ones would wobble around a level one.
      axle.rotation.z = w.lean ?? 0; axle.position.y = w.axle ?? 0; axle.updateMatrix(); rest.matrixAutoUpdate = false; rest.matrix.copy(axle.matrix).invert(); axle.add(spin.add(fill(rest, 'wheel' + end))); side.add(axle, fill(new T.Group(), 'caliper' + end));
      side.scale.set(i % 2 ? -size : size, size, size); if (mods.wide) side.scale.x *= 1.06; // the model is a left wheel
      g.add(side); Object.assign(g.userData, { spin, x: w.x + (mods.wide ? .025 : 0), radius: w.radius * size, ratio: m.rear.radius / w.radius }); root.add(g); return g;
    });
    if (mods.wing) fill(shell, 'wing'); if (mods.wide) fill(shell, 'kit');

    const carbon = this.mats.extra = new T.MeshPhysicalMaterial({ color: 0x15161a, roughness: .35, clearcoat: 1 });
    const box = (w, h, d, x, y, z) => { const b = new T.Mesh(this.own(new T.BoxGeometry(w, h, d)), carbon); b.position.set(x, y, z); b.castShadow = b.receiveShadow = true; shell.add(b); return b; };
    if (mods.wing && spec.id === 'svj') { // the SVJ already carries its own wing; its upgrade is a second blade
      const a = box(1.36, .014, .1, 0, 1.105, 2.2); a.rotation.x = .3; for (const x of [-.5, .5]) box(.012, .06, .07, x, 1.075, 2.18);
    }
    if (mods.wing && spec.id === 'trackhawk') { // a blade over the roof's edge
      const a = box(1.24, .016, .2, 0, 1.7, 2.05); a.rotation.x = .1; for (const x of [-.45, .45]) box(.014, .09, .13, x, 1.665, 2.02);
    }
    this.light = new T.PointLight(0xfff4e6, 0, 2.2, 1.6); this.light.position.set(0, spec.eye[1] + .06, spec.eye[2] - this.mid - .15); shell.add(this.light);
  }

  dim = 1;
  extra(m) { (this.extras ??= []).push(m); return m; }
  own(g) { (this.owned ??= []).push(g); return g; }

  material(d, mods, spec) {
    const o = { color: new T.Color(...d.color), metalness: d.metal, roughness: Math.max(.05, d.rough) }; // colours are stored linear
    if (d.role === 'paint') { const p = new T.MeshPhysicalMaterial({ color: spec.paint ?? 0x888888, metalness: .45, roughness: .34, clearcoat: 1, clearcoatRoughness: .03, side: T.DoubleSide }); (this.paints ??= []).push(p); return shaded(p); }
    if (d.role === 'glass') return this.glass = new T.MeshPhysicalMaterial({ color: 0x05080a, roughness: .02, metalness: 0, transparent: true, opacity: .55, side: T.DoubleSide, depthWrite: false });
    if (d.role === 'lens') return new T.MeshPhysicalMaterial({ color: 0x222222, roughness: .03, transparent: true, opacity: .16, depthWrite: false });
    if (d.role === 'cluster') {
      const c = this.canvas = document.createElement('canvas'); c.width = 1024; c.height = 400;
      this.tex = new T.CanvasTexture(c); this.tex.colorSpace = T.SRGBColorSpace; this.tex.anisotropy = 8;
      return this.dials = new T.MeshBasicMaterial({ map: this.tex, color: new T.Color(.55, .55, .55), side: T.DoubleSide });
    }
    if (d.role === 'screen') return this.screen(spec);
    const pic = (i, [x, y]) => { let t = this.model.textures[i]; if (x !== 1 || y !== 1) { t = t.clone(); t.repeat.set(x, y); } return t; };
    if (d.map !== undefined) o.map = pic(d.map, d.repeat);
    if (d.bump !== undefined) { o.normalMap = pic(d.bump, d.bumpRepeat); o.normalScale = new T.Vector2(1, -1); }
    if (d.cut) { o.alphaTest = .45; o.polygonOffset = true; o.polygonOffsetFactor = o.polygonOffsetUnits = -1; }
    if (d.glow) { o.emissive = new T.Color(...d.glow); if (o.map) o.emissiveMap = o.map; }
    if (d.dull) { o.roughness = Math.max(.75, o.roughness); o.metalness *= .3; }
    if (d.role === 'rim' && mods.wheels) { delete o.map; o.color.set(0x9a7436); o.metalness = .9; o.roughness = .28; }
    if (d.alpha !== undefined) { o.transparent = true; o.opacity = d.alpha; }
    o.side = T.DoubleSide;
    const m = d.coat ? new T.MeshPhysicalMaterial({ ...o, clearcoat: 1, clearcoatRoughness: .04 }) : new T.MeshStandardMaterial(o);
    if (d.role === 'brake') { m.emissive.set(0xff1408); (this.brakes ??= []).push(m); }
    if (d.role === 'trim') (this.trims ??= []).push(m);
    return shaded(m, d.grain);
  }

  // The centre screen, shaped like the real one. dash.js draws on it.
  screen(spec) {
    const c = this.screenCanvas = document.createElement('canvas'); c.width = 1024; c.height = { svj: 580, trackhawk: 772 }[spec.id] ?? 408; this.screenPad = spec.id === 'svj' ? [52, 38] : [0, 0]; // how much of it the frame covers
    this.screenTex = new T.CanvasTexture(c); this.screenTex.colorSpace = T.SRGBColorSpace; this.screenTex.anisotropy = 8;
    return this.display = new T.MeshBasicMaterial({ map: this.screenTex, color: new T.Color(.45, .45, .45), side: T.DoubleSide, polygonOffset: true, polygonOffsetFactor: -6, polygonOffsetUnits: -60 });
  }

  setPaint(hex) { // the stitching and piping follow the paint, as if ordered to match
    for (const p of this.paints) p.color.set(hex);
    for (const t of this.trims ?? []) { const h = t.color.set(hex).getHSL({}); t.color.setHSL(h.h, h.s, Math.min(.5, Math.max(.16, h.l * .8))); }
  }
  setInside(on) { if (this.inside === on) return; this.inside = on; for (const g of [this.glass, this.side]) if (g) g.opacity = on ? .06 : .55; this.light.intensity = on ? 1.3 * this.dim : 0; }
  // Screens and lamps turn down after dark, when eyes are more sensitive.
  setNight(dark) { const d = 1 - .84 * dark; if (Math.abs(d - this.dim) < .004) return; this.dim = d; this.dials?.color.setScalar(.55 * d); this.display?.color.setScalar(.45 * d); this.light.intensity = this.inside ? 1.3 * d * d : 0; }

  // k is how far the picture is between the last two physics steps.
  update(car, brake, k = 1, dt = 1 / 60) {
    this.pane.open.value = car.window ?? 0;
    this.wheels.forEach((g, i) => {
      const w = car.wheels[i];
      g.position.set(Math.sign(w.x) * g.userData.x, g.userData.radius - car.spec.cgHeight + w.prevDrop + (w.drop - w.prevDrop) * k, w.z);
      g.rotation.y = -(w.prevSteer + (w.steer - w.prevSteer) * k); g.userData.spin.rotation.x = -(w.spin - w.omega * STEP * (1 - k)) * g.userData.ratio;
    });
    this.rim.quaternion.setFromAxisAngle(this.axis, -(this.turn += (car.steer * 5 - this.turn) * (1 - Math.exp(-dt * 16))));
    for (const b of this.brakes ?? []) b.emissiveIntensity = (brake ? 6 : .9) * (.35 + .65 * this.dim);
  }

  drawCluster(car, mph, gear) {
    const x = this.canvas.getContext('2d'), { redline } = car.spec, r = Math.min(1, car.rpm / redline), one = { svj: [9, '#f2c21a', 'CORSA', 'V12'], trackhawk: [7, '#e0322a', 'TRACK', 'V8'] }[car.spec.id]; // one big rev counter
    const text = (s, px, u, v, col = '#f4f3ee', w = 600) => { x.font = `${w} ${px}px system-ui`; x.fillStyle = col; x.fillText(s, u, v); };
    x.fillStyle = '#050608'; x.fillRect(0, 0, 1024, 400); x.textAlign = 'center'; x.textBaseline = 'middle'; x.lineCap = 'butt';
    const dial = (cx, cy, R, from, to, n, value, label, hot, col) => {
      const a = k => from + (to - from) * k;
      x.lineWidth = R * .09; x.strokeStyle = '#22262b'; x.beginPath(); x.arc(cx, cy, R, from, to); x.stroke();
      if (hot < 1) { x.strokeStyle = '#8a1712'; x.beginPath(); x.arc(cx, cy, R, a(hot), to); x.stroke(); }
      x.strokeStyle = value > hot ? '#ff4a26' : col; x.beginPath(); x.arc(cx, cy, R, from, a(value)); x.stroke();
      for (let i = 0; i <= n; i++) { const t = a(i / n), c = Math.cos(t), s = Math.sin(t); x.lineWidth = 4; x.strokeStyle = '#cfd3d6'; x.beginPath(); x.moveTo(cx + c * R * .84, cy + s * R * .84); x.lineTo(cx + c * R * .94, cy + s * R * .94); x.stroke(); text(label(i), R * .13, cx + c * R * .72, cy + s * R * .72, '#cfd3d6', 500); }
    };
    if (one) {
      dial(512, 215, 180, Math.PI * .8, Math.PI * 2.2, one[0], Math.min(1, car.rpm / one[0] / 1000), i => i, redline / one[0] / 1000, one[1]);
      text(gear, 74, 512, 150); text(mph, 104, 512, 236); text('mph', 24, 512, 300, '#9aa0a6', 500);
      text(one[2], 25, 176, 190, one[1]); text(one[3], 24, 176, 228, '#9aa0a6', 500); text(Math.round(car.rpm / 10) * 10, 40, 848, 200); text('rpm', 22, 848, 238, '#9aa0a6', 500);
    } else {
      dial(200, 205, 165, Math.PI * .78, Math.PI * 1.95, 10, Math.min(1, mph / 200), i => i * 20, 1, '#4c8dff');
      dial(824, 205, 165, Math.PI * 1.05, Math.PI * 2.22, 8, Math.min(1, car.rpm / 8000), i => i, redline / 8000, '#4c8dff');
      text(mph, 92, 200, 205); text('mph', 24, 200, 262, '#9aa0a6', 500); text(gear, 92, 824, 205); text('x1000', 24, 824, 262, '#9aa0a6', 500);
      x.fillStyle = '#17325f'; x.fillRect(452, 330, 40, 8); x.fillStyle = '#4c8dff'; x.fillRect(492, 330, 40, 8); x.fillStyle = '#d3202b'; x.fillRect(532, 330, 40, 8); text('SPORT', 34, 512, 292); text(Math.round(car.rpm / 10) * 10, 44, 512, 190); text('rpm', 24, 512, 230, '#9aa0a6', 500);
    }
    this.tex.needsUpdate = true;
  }

  dispose() { // geometry and pictures stay loaded for the next time this car is picked
    for (const m of Object.values(this.mats)) m.dispose(); this.extras?.forEach(m => m.dispose()); this.owned?.forEach(g => g.dispose()); this.tex?.dispose(); this.screenTex?.dispose(); this.light.dispose();
  }
}
