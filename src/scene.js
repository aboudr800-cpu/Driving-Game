import * as T from 'three';
import { Sky } from 'three/addons/objects/Sky.js';
import { HALF_ROAD, PAD, RAIL } from './world.js';

const rnd = (seed => () => (seed = (seed * 16807) % 2147483647) / 2147483647)(4242);
const canvas = (w, h, draw) => { const c = document.createElement('canvas'); c.width = w; c.height = h; draw(c.getContext('2d'), w, h); return c; };

function speckle(x, w, h, base, spread, count, size = 1.5) {
  x.fillStyle = `rgb(${base})`; x.fillRect(0, 0, w, h);
  for (let i = 0; i < count; i++) {
    const d = (rnd() - .5) * spread; x.fillStyle = `rgba(${d > 0 ? '255,250,240' : '0,0,0'},${Math.abs(d)})`;
    x.fillRect(rnd() * w, rnd() * h, size * (.5 + rnd()), size * (.5 + rnd()));
  }
}

function strip(world, from, to, lift, { uv = 24, skirt = 0 } = {}) {
  const n = world.n, pos = [], uvs = [], idx = [], steps = Math.max(1, Math.round((to - from) / 5));
  for (let i = 0; i <= n; i++) {
    const k = i % n, p = world.pts[k], d = world.dir[k];
    for (let j = 0; j <= steps; j++) {
      const lat = from + (to - from) * j / steps, onRoad = Math.max(-HALF_ROAD, Math.min(HALF_ROAD, lat));
      pos.push(p.x - d.z * lat, p.y + onRoad * world.bank[k] + lift - (Math.abs(lat) > HALF_ROAD + .1 ? skirt : 0), p.z + d.x * lat);
      uvs.push(j / steps, i * (world.length / n) / uv);
    }
  }
  const s = steps + 1;
  for (let i = 0; i < n; i++) for (let j = 0; j < steps; j++) { const a = i * s + j; idx.push(a, a + 1, a + s, a + 1, a + s + 1, a + s); }
  const g = new T.BufferGeometry();
  g.setAttribute('position', new T.Float32BufferAttribute(pos, 3)); g.setAttribute('uv', new T.Float32BufferAttribute(uvs, 2));
  g.setIndex(idx); g.computeVertexNormals(); return g;
}

export function buildScene(renderer, world) {
  const scene = new T.Scene(), sunDir = new T.Vector3().setFromSphericalCoords(1, T.MathUtils.degToRad(56), T.MathUtils.degToRad(215));
  const sky = new Sky(); sky.scale.setScalar(9000);
  sky.material.uniforms.rayleigh.value = 1.3;
  sky.material.uniforms.mieCoefficient.value = .004; sky.material.uniforms.mieDirectionalG.value = .8; sky.material.uniforms.sunPosition.value.copy(sunDir);
  const pm = new T.PMREMGenerator(renderer), env = new T.Scene(); env.add(sky);
  const ground = new T.Mesh(new T.CircleGeometry(4000, 32), new T.MeshBasicMaterial({ color: 0x50563f })); ground.rotation.x = -Math.PI / 2; ground.position.y = -30; env.add(ground);
  scene.environment = pm.fromScene(env, 0, 1, 20000).texture; scene.environmentIntensity = .55;
  scene.add(sky); scene.fog = new T.FogExp2(0xb4c6d6, .00042);
  const sun = new T.DirectionalLight(0xfff1dc, 3.6); sun.castShadow = true;
  Object.assign(sun.shadow.camera, { left: -55, right: 55, top: 55, bottom: -55, near: 1, far: 400 }); sun.shadow.bias = -.0004; sun.shadow.normalBias = .04;
  scene.add(sun, sun.target);

  const tex = (c, rx = 1, ry = 1, srgb = true) => { const t = new T.CanvasTexture(c); t.wrapS = t.wrapT = T.RepeatWrapping; t.repeat.set(rx, ry); t.anisotropy = renderer.capabilities.getMaxAnisotropy(); if (srgb) t.colorSpace = T.SRGBColorSpace; return t; };

  // Terrain: lowered under the road so it never pokes through.
  const size = 3400, seg = 560, g = new T.PlaneGeometry(size, size, seg, seg).rotateX(-Math.PI / 2), p = g.attributes.position, col = new Float32Array(p.count * 3), q = {};
  const c = new T.Color(), grass = new T.Color(0x6d7a43), dry = new T.Color(0x94895a), rock = new T.Color(0x77736c), forest = new T.Color(0x3f5232);
  for (let i = 0; i < p.count; i++) {
    const x = p.getX(i), z = p.getZ(i); world.sample(x, z, q);
    p.setY(i, q.h - (Math.abs(q.lat) < HALF_ROAD + 7 ? .55 : 0) - (Math.hypot(x, z) < PAD.r + 6 ? .3 : 0));
    const m = Math.sin(x * .05) * Math.cos(z * .043) * .5 + .5, slope = Math.min(1, Math.hypot(world.terrain(x + 3, z) - world.terrain(x - 3, z), world.terrain(x, z + 3) - world.terrain(x, z - 3)) / 5);
    c.copy(grass).lerp(dry, m * .7).lerp(forest, Math.min(1, Math.max(0, q.h - 25) / 50)).lerp(rock, Math.max(0, slope - .35) * 1.4).multiplyScalar(.85 + rnd() * .25); c.toArray(col, i * 3);
  }
  g.setAttribute('color', new T.BufferAttribute(col, 3)); g.computeVertexNormals();
  const detail = canvas(512, 512, (x, w, h) => { speckle(x, w, h, '205,205,205', .5, 26000, 3); });
  const land = new T.Mesh(g, new T.MeshStandardMaterial({ vertexColors: true, roughness: 1, map: tex(detail, 420, 420) })); land.receiveShadow = true; scene.add(land);

  // Road.
  const M = 1024, W = HALF_ROAD * 2, px = m => (m + HALF_ROAD) / W * M;
  const asphalt = canvas(M, M, (x, w, h) => {
    speckle(x, w, h, '74,75,77', .34, 70000, 2);
    for (const lane of [-5.55, -1.85, 1.85, 5.55]) for (const o of [-.8, .8]) { // darker wheel tracks
      const l = x.createLinearGradient(px(lane + o - .5), 0, px(lane + o + .5), 0); l.addColorStop(0, '#0000'); l.addColorStop(.5, 'rgba(0,0,0,.16)'); l.addColorStop(1, '#0000');
      x.fillStyle = l; x.fillRect(px(lane + o - .5), 0, M / W, h);
    }
    const mark = (m, color, dash) => { x.fillStyle = color; x.fillRect(px(m) - 3.5, 0, 7, dash ? h * .28 : h); };
    mark(-7.45, '#e8e8e0'); mark(7.45, '#e8e8e0'); mark(-.13, '#dca52a'); mark(.13, '#dca52a'); mark(-3.7, '#e8e8e0', 1); mark(3.7, '#e8e8e0', 1);
  });
  const rough = tex(canvas(512, 512, (x, w, h) => speckle(x, w, h, '128,128,128', .8, 60000, 1.5)), 5, 5, false);
  const roadMat = new T.MeshStandardMaterial({ map: tex(asphalt, 1, 2), roughness: .93, bumpMap: rough, bumpScale: .6 });
  const road = new T.Mesh(strip(world, -HALF_ROAD, HALF_ROAD, .012), roadMat); road.receiveShadow = true; scene.add(road);
  const verge = new T.MeshStandardMaterial({ color: 0x70734d, roughness: 1, map: tex(detail, 3, 1) });
  for (const s of [-1, 1]) { const e = [HALF_ROAD - .1, HALF_ROAD + 8.4].map(v => v * s).sort((a, b) => a - b), m = new T.Mesh(strip(world, ...e, -.01, { uv: 4 }), verge); m.receiveShadow = true; scene.add(m); }

  const padMap = tex(canvas(1024, 1024, (x, w, h) => speckle(x, w, h, '80,81,83', .35, 80000, 2)), 14, 14);
  const pad = new T.Mesh(new T.CircleGeometry(PAD.r, 96), new T.MeshStandardMaterial({ map: padMap, roughness: .93 })); pad.rotation.x = -Math.PI / 2; pad.position.y = .01; pad.receiveShadow = true; scene.add(pad);
  for (const r of [18, 40, PAD.r - 1]) { const m = new T.Mesh(new T.RingGeometry(r - .1, r + .1, 128), new T.MeshStandardMaterial({ color: 0xe8e8e0, roughness: .8 })); m.rotation.x = -Math.PI / 2; m.position.y = .025; m.receiveShadow = true; scene.add(m); }

  // Guardrail on the outside of the loop.
  const steel = new T.MeshStandardMaterial({ color: 0xa9adb0, metalness: .75, roughness: .42, side: T.DoubleSide });
  const rail = [], ri = [], lat = (RAIL + .06) * world.outer, prof = [[0, .42], [.07, .5], [0, .58], [.07, .68], [0, .76]];
  for (let i = 0; i <= world.n; i++) { const k = i % world.n, a = world.pts[k], d = world.dir[k]; for (const [o, y] of prof) { const l = lat + o * world.outer; rail.push(a.x - d.z * l, a.y + HALF_ROAD * world.outer * world.bank[k] + y, a.z + d.x * l); } }
  for (let i = 0; i < world.n; i++) for (let j = 0; j < 4; j++) { const a = i * 5 + j; ri.push(a, a + 1, a + 5, a + 1, a + 6, a + 5); }
  const rg = new T.BufferGeometry(); rg.setAttribute('position', new T.Float32BufferAttribute(rail, 3)); rg.setIndex(ri); rg.computeVertexNormals();
  const railMesh = new T.Mesh(rg, steel); railMesh.castShadow = true; scene.add(railMesh);
  const posts = new T.InstancedMesh(new T.BoxGeometry(.1, 1.1, .14), steel, world.n), m4 = new T.Matrix4();
  for (let i = 0; i < world.n; i++) { const a = world.pts[i], d = world.dir[i], l = lat + .16 * world.outer; m4.makeRotationY(Math.atan2(-d.x, -d.z)).setPosition(a.x - d.z * l, a.y + HALF_ROAD * world.outer * world.bank[i] + .2, a.z + d.x * l); posts.setMatrixAt(i, m4); }
  posts.castShadow = true; scene.add(posts);

  // Pines, in square blocks so distant or hidden ones are skipped.
  const cone = (r, h, y) => { const k = new T.ConeGeometry(r, h, 7, 1, true); k.translate(0, y, 0); return k; };
  const parts = [new T.CylinderGeometry(.16, .26, 2.4, 6).translate(0, 1, 0), cone(2.2, 3.6, 3.2), cone(1.75, 3.2, 5), cone(1.2, 2.8, 6.8), cone(.6, 1.9, 8.3)].map(a => a.toNonIndexed());
  const tp = [], tn = [], tc = [];
  parts.forEach((a, i) => { tp.push(...a.attributes.position.array); tn.push(...a.attributes.normal.array); for (let k = 0; k < a.attributes.position.count; k++) { const f = i ? .75 + i * .1 : 1; tc.push(...(i ? [.045 * f, .085 * f, .035 * f] : [.09, .06, .04])); } });
  const tree = new T.BufferGeometry(); for (const [n, a] of [['position', tp], ['normal', tn], ['color', tc]]) tree.setAttribute(n, new T.Float32BufferAttribute(a, 3));
  const blocks = new Map(), quat = new T.Quaternion(), up = new T.Vector3(0, 1, 0);
  for (let i = 0; i < 15000; i++) {
    const x = (rnd() - .5) * 2700, z = (rnd() - .5) * 2700; world.sample(x, z, q);
    if (Math.abs(q.lat) < 19 || Math.hypot(x, z) < PAD.r + 25 || Math.sin(x * .017 + 2) * Math.cos(z * .013) + rnd() * .9 < .35) continue;
    const s = .75 + rnd() * .95, k = Math.floor(x / 300) + ',' + Math.floor(z / 300);
    if (!blocks.has(k)) blocks.set(k, []);
    blocks.get(k).push(new T.Matrix4().compose(new T.Vector3(x, q.h - .3, z), quat.setFromAxisAngle(up, rnd() * 6.3), new T.Vector3(s, s * (.85 + rnd() * .4), s)));
  }
  const treeMat = new T.MeshStandardMaterial({ vertexColors: true, roughness: 1, side: T.DoubleSide }), trees = new T.Group();
  for (const list of blocks.values()) { const m = new T.InstancedMesh(tree, treeMat, list.length); list.forEach((x, i) => m.setMatrixAt(i, x)); m.computeBoundingSphere(); m.castShadow = true; trees.add(m); }
  scene.add(trees);

  return { scene, sun, trees, follow(pos) { // keep shadows centred on the car, snapped to avoid shimmer
    const s = 2; sun.target.position.set(Math.round(pos.x / s) * s, Math.round(pos.y / s) * s, Math.round(pos.z / s) * s);
    sun.position.copy(sun.target.position).addScaledVector(sunDir, 200); sky.position.set(pos.x, 0, pos.z);
  } };
}

// Skid marks, tyre smoke and knock-over cones.
export class Effects {
  constructor(scene, world) {
    this.world = world; this.max = 3000; this.head = 0; this.last = [null, null, null, null];
    const g = new T.BufferGeometry(); this.pos = new Float32Array(this.max * 18); this.alpha = new Float32Array(this.max * 6);
    g.setAttribute('position', new T.BufferAttribute(this.pos, 3)); g.setAttribute('alpha', new T.BufferAttribute(this.alpha, 1));
    this.marks = new T.Mesh(g, new T.ShaderMaterial({ transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2,
      side: T.DoubleSide, vertexShader: 'attribute float alpha;varying float a;void main(){a=alpha;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
      fragmentShader: 'varying float a;void main(){gl_FragColor=vec4(.012,.012,.013,a);}' }));
    this.marks.frustumCulled = false; scene.add(this.marks);

    this.puffs = 260; this.next = 0; const s = new T.BufferGeometry();
    this.p = Array.from({ length: this.puffs }, () => ({ life: 0, v: new T.Vector3(), tint: 0 }));
    this.sp = new Float32Array(this.puffs * 3); this.sd = new Float32Array(this.puffs * 3);
    s.setAttribute('position', new T.BufferAttribute(this.sp, 3)); s.setAttribute('data', new T.BufferAttribute(this.sd, 3));
    this.scale = { value: 800 };
    this.smoke = new T.Points(s, new T.ShaderMaterial({ transparent: true, depthWrite: false, uniforms: { scale: this.scale },
      vertexShader: 'attribute vec3 data;uniform float scale;varying vec2 d;void main(){d=data.yz;vec4 p=modelViewMatrix*vec4(position,1.);gl_Position=projectionMatrix*p;gl_PointSize=min(700.,data.x*scale/max(.5,-p.z));}',
      fragmentShader: 'varying vec2 d;void main(){vec2 c=gl_PointCoord-.5;float f=smoothstep(.5,.0,length(c));gl_FragColor=vec4(mix(vec3(.8,.81,.83),vec3(.5,.44,.33),d.y),f*f*d.x);\n#include <colorspace_fragment>\n}' }));
    this.smoke.frustumCulled = false; this.smoke.renderOrder = 5; scene.add(this.smoke);

    const cg = new T.ConeGeometry(.17, .68, 18).translate(0, .37, 0), orange = new T.MeshStandardMaterial({ color: 0xff5316, roughness: .6 }), white = new T.MeshStandardMaterial({ color: 0xf2f2f2, roughness: .5 });
    this.cones = [];
    const add = (x, z) => { const m = new T.Group(), a = new T.Mesh(cg, orange), b = new T.Mesh(new T.CylinderGeometry(.075, .112, .15, 18, 1, true), white), c = new T.Mesh(new T.BoxGeometry(.42, .04, .42), orange); b.position.y = .4; c.position.y = .02; m.add(a, b, c); m.children.forEach(k => { k.castShadow = true; }); m.position.set(x, 0, z); scene.add(m); this.cones.push({ m, home: m.position.clone(), v: new T.Vector3(), w: new T.Vector3(), loose: false }); };
    for (let i = 0; i < 9; i++) add(-55 + i * 14, 58 - Math.abs(i - 4) * 2.4);
    for (let i = 0; i < 12; i++) { const a = i / 12 * Math.PI * 2; add(Math.cos(a) * 17, Math.sin(a) * 17); }
  }

  resetCones() { for (const c of this.cones) { c.m.position.copy(c.home); c.m.quaternion.identity(); c.loose = false; c.v.set(0, 0, 0); } }

  puff(at, vel, amount, dirt) {
    const i = this.next; this.next = (i + 1) % this.puffs; const p = this.p[i];
    p.life = 1; p.amount = amount; p.tint = dirt; p.v.copy(vel).multiplyScalar(.18).add(_a.set((Math.random() - .5) * 1.4, .7 + Math.random() * .8, (Math.random() - .5) * 1.4));
    this.sp.set([at.x, at.y + .15, at.z], i * 3);
  }

  update(dt, car) {
    let dirty = false;
    car.wheels.forEach((w, i) => {
      const dirt = !w.paved, on = w.grounded && (dirt ? car.vel.length() > 5 && w.slip > .5 : w.slide > .12);
      if (!on) { this.last[i] = null; return; }
      const strength = dirt ? .25 : Math.min(.75, w.slide * .8);
      if (Math.random() < dt * (dirt ? 25 : 70 * w.slide)) this.puff(w.contact, car.vel, dirt ? .22 : .3 * w.slide, dirt ? 1 : 0);
      const L = this.last[i];
      if (L && L.c.distanceToSquared(w.contact) < .09) return;
      _a.copy(car.vel).setY(0); if (_a.lengthSq() < .5) _a.copy(car.fwd); _a.cross(w.normal).normalize().multiplyScalar(.12);
      const now = { c: w.contact.clone(), l: w.contact.clone().sub(_a).addScaledVector(w.normal, .022), r: w.contact.clone().add(_a).addScaledVector(w.normal, .022), a: strength };
      if (L && L.c.distanceToSquared(now.c) < 16) {
        const k = this.head; this.head = (k + 1) % this.max;
        [L.l, L.r, now.l, L.r, now.r, now.l].forEach((v, j) => v.toArray(this.pos, k * 18 + j * 3));
        this.alpha.set([L.a, L.a, now.a, L.a, now.a, now.a], k * 6); dirty = true;
      }
      this.last[i] = now;
    });
    if (dirty) { this.marks.geometry.attributes.position.needsUpdate = true; this.marks.geometry.attributes.alpha.needsUpdate = true; }

    this.p.forEach((p, i) => {
      if (p.life <= 0) { this.sd[i * 3 + 1] = 0; return; }
      p.life -= dt / 1.5; const age = 1 - p.life;
      this.sp[i * 3] += p.v.x * dt; this.sp[i * 3 + 1] += p.v.y * dt; this.sp[i * 3 + 2] += p.v.z * dt; p.v.multiplyScalar(1 - dt * 1.2);
      this.sd.set([.7 + age * 4.2, Math.max(0, p.life) * p.amount, p.tint], i * 3);
    });
    this.smoke.geometry.attributes.position.needsUpdate = true; this.smoke.geometry.attributes.data.needsUpdate = true;

    let struck = 0;
    for (const c of this.cones) {
      _a.copy(c.m.position).sub(car.pos); const x = _a.dot(car.right), z = _a.dot(car.fwd);
      if (Math.abs(x) < car.spec.width / 2 + .16 && Math.abs(z) < car.spec.length / 2 + .16 && car.vel.length() > .5 && Math.abs(_a.y) < 1.5) {
        if (!c.hitting) { struck = car.vel.length(); c.v.copy(car.vel).multiplyScalar(1.12).addScaledVector(car.right, Math.sign(x) * 2).setY(1.2 + car.vel.length() * .09); c.w.set(Math.random() - .5, Math.random() - .5, Math.random() - .5).multiplyScalar(14); c.loose = true; }
        c.hitting = true;
      } else c.hitting = false;
      if (!c.loose) continue;
      c.v.y -= 9.81 * dt; c.m.position.addScaledVector(c.v, dt);
      const sp = c.w.length(); if (sp > .01) c.m.quaternion.premultiply(_q.setFromAxisAngle(_a.copy(c.w).divideScalar(sp), sp * dt));
      const h = this.world.sample(c.m.position.x, c.m.position.z, _s).h + .15;
      if (c.m.position.y < h) { c.m.position.y = h; c.v.y = Math.abs(c.v.y) * .3; const k = Math.max(0, 1 - dt * 5); c.v.x *= k; c.v.z *= k; c.w.multiplyScalar(k); if (c.v.length() < .3) c.loose = false; }
    }
    return struck;
  }
}
const _a = new T.Vector3(), _q = new T.Quaternion(), _s = {};
