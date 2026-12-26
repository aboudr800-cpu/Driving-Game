// Cars made from the detailed models in src/models (built by tools/build_cars.py, credited in CREDITS.md).
import * as T from 'three';

const FILES = import.meta.glob('./models/*.bin', { query: '?inline', import: 'default', eager: true }), models = {};
export const hasModel = id => id in models;

async function read(uri) {
  const packed = Uint8Array.from(atob(uri.slice(uri.indexOf(',') + 1)), c => c.charCodeAt(0));
  const buf = await new Response(new Blob([packed]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
  const size = new DataView(buf).getUint32(0, true), head = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 4, size))), base = 4 + size;
  const textures = await Promise.all(head.images.map(async ([at, n]) => {
    const t = new T.Texture(await createImageBitmap(new Blob([new Uint8Array(buf, base + at, n)], { type: 'image/jpeg' })));
    t.flipY = false; t.wrapS = t.wrapT = T.RepeatWrapping; t.colorSpace = T.SRGBColorSpace; t.anisotropy = 8; t.needsUpdate = true; return t;
  }));
  const parts = head.parts.map(p => {
    const g = new T.BufferGeometry(), n = p.verts, I = p.wide ? Uint32Array : Uint16Array;
    const raw = new Uint16Array(buf, base + p.pos, n * 4), pos = new Float32Array(n * 3);
    for (let i = 0; i < n; i++) for (let k = 0; k < 3; k++) pos[i * 3 + k] = p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k];
    g.setAttribute('position', new T.BufferAttribute(pos, 3));
    g.setAttribute('normal', new T.InterleavedBufferAttribute(new T.InterleavedBuffer(new Int8Array(buf, base + p.nor, n * 4), 4), 3, 0, true));
    if (p.uv !== undefined) g.setAttribute('uv', new T.BufferAttribute(new Float32Array(buf, base + p.uv, n * 2), 2));
    g.setIndex(new T.BufferAttribute(new I(buf, base + p.idx, p.tris * 3), 1)); g.computeBoundingSphere();
    return { group: p.group, mat: p.mat, geo: g };
  });
  return { ...head, textures, parts };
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

    this.steering = new T.Group(); this.steering.position.fromArray(m.steering.at); this.axis = new T.Vector3().fromArray(m.steering.axis);
    this.rim = fill(new T.Group(), 'steering'); this.steering.add(this.rim); shell.add(this.steering);

    const size = spec.wheelRadius / m.wheel.radius;
    this.wheels = [0, 1, 2, 3].map(i => {
      const g = new T.Group(), side = new T.Group(), spin = fill(new T.Group(), 'wheel'); side.add(spin, fill(new T.Group(), 'caliper'));
      side.scale.set(i % 2 ? -size : size, size, size); if (mods.wide) side.scale.x *= 1.08; // the model is a left wheel
      g.add(side); g.userData.spin = spin; root.add(g); return g;
    });
    this.x = m.wheel.x + (mods.wide ? .03 : 0);

    const carbon = this.mats.extra = new T.MeshPhysicalMaterial({ color: 0x15161a, roughness: .35, clearcoat: 1 });
    const box = (w, h, d, x, y, z) => { const b = new T.Mesh(this.own(new T.BoxGeometry(w, h, d)), carbon); b.position.set(x, y, z); b.castShadow = b.receiveShadow = true; shell.add(b); return b; };
    if (mods.wing && spec.id === 'm4') { // the SVJ already carries its own wing; its upgrade is a second blade
      const a = box(1.6, .022, .3, 0, 1.33, 2.12); a.rotation.x = .1; for (const x of [-1, 1]) { box(.018, .2, .36, x * .8, 1.3, 2.12); const u = box(.02, .36, .1, x * .42, 1.16, 2.06); u.rotation.x = -.25; }
    } else if (mods.wing) { const a = box(1.5, .016, .1, 0, 1.2, 2.17); a.rotation.x = .35; for (const x of [-.6, .6]) box(.014, .09, .08, x, 1.15, 2.15); }
    if (mods.wide && spec.id === 'm4') for (const z of [-spec.wheelbase / 2, spec.wheelbase / 2]) for (const x of [-1, 1]) {
      const f = new T.Mesh(this.own(new T.TorusGeometry(spec.wheelRadius * 1.1, .035, 10, 40, Math.PI * .94)), carbon); f.scale.z = 1.5;
      f.rotation.set(-Math.PI * .03, Math.PI / 2, 0, 'YXZ'); f.position.set(x * .925, spec.wheelRadius + .005, z); f.castShadow = true; shell.add(f);
    }
    this.light = new T.PointLight(0xfff4e6, 0, 2.2, 1.6); this.light.position.set(0, spec.eye[1] + .06, spec.eye[2] - this.mid - .15); shell.add(this.light);
  }

  own(g) { (this.owned ??= []).push(g); return g; }

  material(d, mods, spec) {
    const o = { color: new T.Color(...d.color), metalness: d.metal, roughness: Math.max(.05, d.rough) }; // colours are stored linear
    if (d.role === 'paint') { const p = new T.MeshPhysicalMaterial({ color: spec.paint ?? 0x888888, metalness: .45, roughness: .34, clearcoat: 1, clearcoatRoughness: .03, side: T.DoubleSide }); (this.paints ??= []).push(p); return p; }
    if (d.role === 'glass') return this.glass = new T.MeshPhysicalMaterial({ color: 0x05080a, roughness: .02, metalness: 0, transparent: true, opacity: .55, side: T.DoubleSide, depthWrite: false });
    if (d.role === 'lens') return new T.MeshPhysicalMaterial({ color: 0x222222, roughness: .03, transparent: true, opacity: .16, depthWrite: false });
    if (d.role === 'cluster') {
      const c = this.canvas = document.createElement('canvas'); c.width = 1024; c.height = 400;
      this.tex = new T.CanvasTexture(c); this.tex.colorSpace = T.SRGBColorSpace; this.tex.anisotropy = 8;
      return new T.MeshBasicMaterial({ map: this.tex, toneMapped: false, side: T.DoubleSide });
    }
    if (d.role === 'screen') return this.screen();
    if (d.map !== undefined) { o.map = this.model.textures[d.map]; if (d.repeat[0] !== 1 || d.repeat[1] !== 1) { o.map = o.map.clone(); o.map.repeat.set(...d.repeat); } }
    if (d.glow) { o.emissive = new T.Color(...d.glow); if (o.map) o.emissiveMap = o.map; }
    if (d.dull) { o.roughness = Math.max(.75, o.roughness); o.metalness *= .3; }
    if (d.role === 'rim' && mods.wheels) { o.color.set(0x9a7436); o.metalness = .9; o.roughness = .28; }
    if (d.alpha !== undefined) { o.transparent = true; o.opacity = d.alpha; }
    o.side = T.DoubleSide;
    const m = d.coat ? new T.MeshPhysicalMaterial({ ...o, clearcoat: 1, clearcoatRoughness: .04 }) : new T.MeshStandardMaterial(o);
    if (d.role === 'brake') { m.emissive.set(0xff1408); (this.brakes ??= []).push(m); }
    return m;
  }

  // The centre screen: the app layout is here, the working music app comes later.
  screen() {
    const c = document.createElement('canvas'), x = c.getContext('2d'); c.width = 768; c.height = 256; const apps = [['Music', '#e0483e'], ['Map', '#3c8f5a'], ['Phone', '#4a9c3f'], ['Car', '#3f6fae'], ['Climate', '#2f93a3'], ['Settings', '#767c84']];
    x.fillStyle = '#0b0e12'; x.fillRect(0, 0, 768, 256); x.textAlign = 'center'; x.font = '500 21px system-ui';
    apps.forEach(([n, col], i) => { const u = 69 + i * 126; x.fillStyle = col; x.beginPath(); x.roundRect(u - 42, 62, 84, 84, 20); x.fill(); x.fillStyle = '#fff'; x.font = '600 40px system-ui'; x.fillText(n[0], u, 118); x.font = '500 21px system-ui'; x.fillText(n, u, 182); });
    this.screenTex = new T.CanvasTexture(c); this.screenTex.colorSpace = T.SRGBColorSpace; this.screenTex.anisotropy = 8;
    return new T.MeshBasicMaterial({ map: this.screenTex, toneMapped: false, side: T.DoubleSide });
  }

  setPaint(hex) { for (const p of this.paints) p.color.set(hex); }
  setInside(on) { if (this.inside === on) return; this.inside = on; if (this.glass) this.glass.opacity = on ? .06 : .55; this.light.intensity = on ? .7 : 0; }

  update(car, brake) {
    this.wheels.forEach((g, i) => {
      const w = car.wheels[i];
      g.position.set(Math.sign(w.x) * this.x, car.spec.wheelRadius - car.spec.cgHeight + w.drop, w.z);
      g.rotation.y = -w.steer; g.userData.spin.rotation.x = -w.spin;
    });
    this.rim.quaternion.setFromAxisAngle(this.axis, -car.steer * 5);
    for (const b of this.brakes ?? []) b.emissiveIntensity = brake ? 6 : .9;
  }

  drawCluster(car, mph, gear) {
    const x = this.canvas.getContext('2d'), { redline } = car.spec, r = Math.min(1, car.rpm / redline), svj = car.spec.id === 'svj';
    const text = (s, px, u, v, col = '#f4f3ee', w = 600) => { x.font = `${w} ${px}px system-ui`; x.fillStyle = col; x.fillText(s, u, v); };
    x.fillStyle = '#050608'; x.fillRect(0, 0, 1024, 400); x.textAlign = 'center'; x.textBaseline = 'middle'; x.lineCap = 'butt';
    const dial = (cx, cy, R, from, to, n, value, label, hot, col) => {
      const a = k => from + (to - from) * k;
      x.lineWidth = R * .09; x.strokeStyle = '#22262b'; x.beginPath(); x.arc(cx, cy, R, from, to); x.stroke();
      if (hot < 1) { x.strokeStyle = '#8a1712'; x.beginPath(); x.arc(cx, cy, R, a(hot), to); x.stroke(); }
      x.strokeStyle = value > hot ? '#ff4a26' : col; x.beginPath(); x.arc(cx, cy, R, from, a(value)); x.stroke();
      for (let i = 0; i <= n; i++) { const t = a(i / n), c = Math.cos(t), s = Math.sin(t); x.lineWidth = 4; x.strokeStyle = '#cfd3d6'; x.beginPath(); x.moveTo(cx + c * R * .84, cy + s * R * .84); x.lineTo(cx + c * R * .94, cy + s * R * .94); x.stroke(); text(label(i), R * .13, cx + c * R * .72, cy + s * R * .72, '#cfd3d6', 500); }
    };
    if (svj) {
      dial(512, 215, 180, Math.PI * .8, Math.PI * 2.2, 9, Math.min(1, car.rpm / 9000), i => i, redline / 9000, '#f2c21a');
      text(gear, 120, 512, 205); text('x1000 rpm', 20, 512, 285, '#9aa0a6', 500); text(mph, 58, 848, 216); text('mph', 22, 848, 258, '#9aa0a6', 500);
      text('CORSA', 25, 176, 190, '#f2c21a'); text('V12', 24, 176, 228, '#9aa0a6', 500);
    } else {
      dial(200, 205, 165, Math.PI * .78, Math.PI * 1.95, 10, Math.min(1, mph / 200), i => i * 20, 1, '#4c8dff');
      dial(824, 205, 165, Math.PI * 1.05, Math.PI * 2.22, 8, Math.min(1, car.rpm / 8000), i => i, redline / 8000, '#4c8dff');
      text(mph, 92, 200, 205); text('mph', 24, 200, 262, '#9aa0a6', 500); text(gear, 92, 824, 205); text('x1000', 24, 824, 262, '#9aa0a6', 500);
      x.fillStyle = '#17325f'; x.fillRect(452, 330, 40, 8); x.fillStyle = '#4c8dff'; x.fillRect(492, 330, 40, 8); x.fillStyle = '#d3202b'; x.fillRect(532, 330, 40, 8); text('SPORT', 34, 512, 292); text(Math.round(car.rpm / 10) * 10, 44, 512, 190); text('rpm', 24, 512, 230, '#9aa0a6', 500);
    }
    this.tex.needsUpdate = true;
  }

  dispose() { // geometry and pictures stay loaded for the next time this car is picked
    for (const m of Object.values(this.mats)) m.dispose(); this.owned?.forEach(g => g.dispose()); this.tex?.dispose(); this.screenTex?.dispose(); this.light.dispose();
  }
}
