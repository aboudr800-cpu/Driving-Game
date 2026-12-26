// Skid marks, tyre smoke and knock-over cones.
import * as T from 'three';
import { Flames } from './flames.js';

export class Effects {
  constructor(scene, world) {
    this.world = world; this.max = 3000; this.head = 0; this.last = [null, null, null, null];
    const g = new T.BufferGeometry(); this.pos = new Float32Array(this.max * 18); this.alpha = new Float32Array(this.max * 6);
    g.setAttribute('position', new T.BufferAttribute(this.pos, 3)); g.setAttribute('alpha', new T.BufferAttribute(this.alpha, 1));
    this.marks = new T.Mesh(g, new T.ShaderMaterial({ transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2,
      side: T.DoubleSide, vertexShader: 'attribute float alpha;varying float a;void main(){a=alpha;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
      fragmentShader: 'varying float a;void main(){gl_FragColor=vec4(.012,.012,.013,a);}' }));
    this.marks.frustumCulled = false; scene.add(this.marks);

    this.puffs = 420; this.next = 0; const s = new T.BufferGeometry();
    this.p = Array.from({ length: this.puffs }, () => ({ life: 0, v: new T.Vector3(), tint: 0 }));
    this.sp = new Float32Array(this.puffs * 3); this.sd = new Float32Array(this.puffs * 3);
    s.setAttribute('position', new T.BufferAttribute(this.sp, 3)); s.setAttribute('data', new T.BufferAttribute(this.sd, 3));
    this.scale = { value: 800 }; this.light = { value: 1 }; // how lit the smoke is
    this.smoke = new T.Points(s, new T.ShaderMaterial({ transparent: true, depthWrite: false, uniforms: { scale: this.scale, light: this.light },
      vertexShader: 'attribute vec3 data;uniform float scale;varying vec2 d;void main(){d=data.yz;vec4 p=modelViewMatrix*vec4(position,1.);gl_Position=projectionMatrix*p;vec4 n=projectionMatrix*vec4(p.xy,min(p.z+data.x*.6,p.z*.4),1.);gl_Position.z=n.z/n.w*gl_Position.w;gl_PointSize=min(700.,data.x*scale/max(.5,-p.z));}',
      fragmentShader: 'varying vec2 d;uniform float light;void main(){vec2 c=gl_PointCoord-.5;float f=smoothstep(.5,.0,length(c));gl_FragColor=vec4(mix(vec3(.8,.81,.83),vec3(.5,.44,.33),d.y)*light,f*f*d.x);\n#include <colorspace_fragment>\n}' }));
    this.flames = new Flames(scene);
    this.smoke.frustumCulled = false; this.smoke.renderOrder = 5; scene.add(this.smoke);

    const cg = new T.ConeGeometry(.17, .68, 18).translate(0, .37, 0), orange = new T.MeshStandardMaterial({ color: 0xff5316, roughness: .6 }), white = new T.MeshStandardMaterial({ color: 0xf2f2f2, roughness: .5 });
    this.cones = [];
    const add = (x, z) => { const m = new T.Group(), a = new T.Mesh(cg, orange), b = new T.Mesh(new T.CylinderGeometry(.075, .112, .15, 18, 1, true), white), c = new T.Mesh(new T.BoxGeometry(.42, .04, .42), orange); b.position.y = .4; c.position.y = .02; m.add(a, b, c); m.children.forEach(k => { k.castShadow = true; }); m.position.set(world.pad.x + x, world.pad.y, world.pad.z + z); scene.add(m); this.cones.push({ m, home: m.position.clone(), v: new T.Vector3(), w: new T.Vector3(), loose: false }); };
    for (let i = 0; i < 9; i++) add(-30 + i * 7, 34 - Math.abs(i - 4) * 1.6);
    for (let i = 0; i < 12; i++) { const a = i / 12 * Math.PI * 2; add(Math.cos(a) * 17, Math.sin(a) * 17); }
  }

  resetCones() { for (const c of this.cones) { c.m.position.copy(c.home); c.m.quaternion.identity(); c.loose = false; c.v.set(0, 0, 0); } }

  // `spray` is water thrown up by the tyres: a thin mist that stays low and is gone sooner than smoke.
  puff(at, vel, amount, dirt, spray = false) {
    const i = this.next; this.next = (i + 1) % this.puffs; const p = this.p[i];
    p.life = 1; p.spray = spray; p.amount = amount; p.tint = dirt; p.v.copy(vel).multiplyScalar(.18).add(_a.set((Math.random() - .5) * 1.4, (.7 + Math.random() * .8) * (spray ? .45 : 1), (Math.random() - .5) * 1.4));
    this.sp.set([at.x, at.y + .15, at.z], i * 3);
  }

  // Smoke, spray and tyre marks of one car. `last` remembers where each of its marks ended.
  lay(dt, car, wet, last) {
    let dirty = false; const pace = car.vel.length();
    if (wet > .2 && pace > 9) for (const w of car.wheels) if (!w.front && w.grounded && w.paved && Math.random() < dt * 20 * wet) this.puff(w.contact, car.vel, .036 * wet * Math.min(1, pace / 28), 0, true);
    car.wheels.forEach((w, i) => {
      const dirt = !w.paved, on = w.grounded && (dirt ? car.vel.length() > 5 && w.slip > .5 : w.slide > .12);
      if (!on) { last[i] = null; return; }
      const strength = (dirt ? .25 : Math.min(.75, w.slide * .8)) * (1 - wet * .8);
      if (Math.random() < dt * (dirt ? 25 : 44 * w.slide)) this.puff(w.contact, car.vel, dirt ? .22 : .17 * w.slide * (1 - wet * .6), dirt ? 1 : 0);
      const L = last[i];
      if (L && L.c.distanceToSquared(w.contact) < .09) return;
      _a.copy(car.vel).setY(0); if (_a.lengthSq() < .5) _a.copy(car.fwd); _a.cross(w.normal).normalize().multiplyScalar(.12);
      const now = { c: w.contact.clone(), l: w.contact.clone().sub(_a).addScaledVector(w.normal, .022), r: w.contact.clone().add(_a).addScaledVector(w.normal, .022), a: strength };
      if (L && L.c.distanceToSquared(now.c) < 16) {
        const k = this.head; this.head = (k + 1) % this.max;
        [L.l, L.r, now.l, L.r, now.r, now.l].forEach((v, j) => v.toArray(this.pos, k * 18 + j * 3));
        this.alpha.set([L.a, L.a, now.a, L.a, now.a, now.a], k * 6); dirty = true;
      }
      last[i] = now;
    });
    return dirty;
  }

  update(dt, car, wet = 0, traffic = [], friends = []) {
    let dirty = this.lay(dt, car, wet, this.last); for (const f of friends) if (f.car.pos.distanceToSquared(car.pos) < 90000) dirty = this.lay(dt, f.car, wet, f.last) || dirty;
    if (wet > .2) for (const c of traffic) if (c.v > 9 && Math.hypot(c.x - car.pos.x, c.z - car.pos.z) < 85 && Math.random() < dt * (c.heavy ? 18 : 9) * wet) { const l = c.length * .46, s = (Math.random() - .5) * c.width; this.puff(_b.set(c.x + Math.sin(c.yaw) * l + Math.cos(c.yaw) * s, c.y, c.z + Math.cos(c.yaw) * l - Math.sin(c.yaw) * s), _c.set(-Math.sin(c.yaw) * c.v, 0, -Math.cos(c.yaw) * c.v), (c.heavy ? .055 : .034) * wet, 0, true); }
    if (dirty) { this.marks.geometry.attributes.position.needsUpdate = true; this.marks.geometry.attributes.alpha.needsUpdate = true; }

    this.p.forEach((p, i) => {
      if (p.life <= 0) { this.sd[i * 3 + 1] = 0; return; }
      p.life -= dt / (p.spray ? .9 : 1.5); const age = 1 - p.life;
      this.sp[i * 3] += p.v.x * dt; this.sp[i * 3 + 1] += p.v.y * dt; this.sp[i * 3 + 2] += p.v.z * dt; p.v.multiplyScalar(1 - dt * 1.2);
      this.sd.set([p.spray ? .5 + age * 2.3 : .7 + age * 4.2, Math.max(0, p.life) * p.amount, p.tint], i * 3);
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
const _a = new T.Vector3(), _b = new T.Vector3(), _c = new T.Vector3(), _q = new T.Quaternion(), _s = {};
