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

    // Smoke: torn, softly lit wisps. A tyre that has only just let go gives a thin haze low by the wheel; it takes a second or two of
    // spinning for it to get hot and smoke properly. Each wisp spreads, thins and comes apart into shreds as it goes.
    this.puffs = 480; this.next = 0; const s = new T.BufferGeometry();
    this.p = Array.from({ length: this.puffs }, () => ({ life: 0, v: new T.Vector3(), tint: 0 })); this.heat = new WeakMap();
    this.sp = new Float32Array(this.puffs * 3); this.sd = new Float32Array(this.puffs * 3); this.sk = new Float32Array(this.puffs * 3);
    s.setAttribute('position', new T.BufferAttribute(this.sp, 3)); s.setAttribute('data', new T.BufferAttribute(this.sd, 3)); s.setAttribute('kind', new T.BufferAttribute(this.sk, 3)); // kind: which piece of the cloud picture and how it is turned, and how far gone
    this.scale = { value: 800 }; this.light = { value: 1 }; this.sun = { value: new T.Vector3(0, 1, 0) }; // how lit the smoke is, and from where on the screen
    this.smoke = new T.Points(s, new T.ShaderMaterial({ transparent: true, depthWrite: false, uniforms: { scale: this.scale, light: this.light, sun: this.sun, cloud: { value: cloud() } },
      vertexShader: 'attribute vec3 data, kind;uniform float scale;varying vec2 d;varying vec3 k;varying float close;void main(){d=data.yz;k=kind;vec4 p=modelViewMatrix*vec4(position,1.);close=smoothstep(.6,2.2,-p.z);gl_Position=projectionMatrix*p;vec4 n=projectionMatrix*vec4(p.xy,min(p.z+data.x*.6,p.z*.4),1.);gl_Position.z=n.z/n.w*gl_Position.w;gl_PointSize=min(700.,data.x*scale/max(.5,-p.z));}',
      fragmentShader: `varying vec2 d;varying vec3 k;varying float close;uniform float light;uniform vec3 sun;uniform sampler2D cloud;
        void main(){vec2 c=vec2(gl_PointCoord.x-.5,.5-gl_PointCoord.y);float l=length(c)*2.;if(l>1.||d.x<=0.)discard;
          float a=k.x*6.2831,s=sin(a),o=cos(a);vec2 q=mat2(o,s,-s,o)*c*.42+vec2(k.y,k.y*7.3);float n=texture2D(cloud,q).r*.65+texture2D(cloud,q*2.3+.37).r*.35;
          float body=1.-l*l,f=smoothstep(.0,.5,body*1.15+(n-.5)*1.9-.42-k.z*.45)*smoothstep(1.,.55,l);
          vec2 e=vec2(texture2D(cloud,q+vec2(.02,0.)).r,texture2D(cloud,q+vec2(0.,.02)).r)-texture2D(cloud,q).r;vec3 m=normalize(vec3(c*1.6-mat2(o,-s,s,o)*e*5.,.75));
          float lit=.5+.5*dot(m,sun);gl_FragColor=vec4(mix(mix(vec3(.5,.61,.8),vec3(.86,.87,.88),lit),vec3(.5,.44,.33)*(.7+.4*lit),d.y)*light,f*d.x*close);
          #include <colorspace_fragment>
        }` }));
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
  puff(at, vel, amount, dirt, spray = false, hot = 0) {
    const i = this.next; this.next = (i + 1) % this.puffs; const p = this.p[i], back = Math.random() * .016; // spread along the way travelled, so they join into a trail
    p.life = 1; p.spray = spray; p.amount = amount; p.tint = dirt; p.hot = hot; p.long = spray ? .9 : 1.1 + hot * .9 + Math.random() * .5; p.v.copy(vel).multiplyScalar(.16).add(_a.set((Math.random() - .5) * 1.3, (.25 + Math.random() * .55 + hot * .35) * (spray ? .8 : 1), (Math.random() - .5) * 1.3));
    this.sp.set([at.x - vel.x * back, at.y + .12, at.z - vel.z * back], i * 3); this.sk.set([Math.random(), Math.random(), 0], i * 3);
  }

  // Smoke, spray and tyre marks of one car. `last` remembers where each of its marks ended.
  lay(dt, car, wet, last) {
    let dirty = false; const pace = car.vel.length();
    if (wet > .2 && pace > 9) for (const w of car.wheels) if (!w.front && w.grounded && w.paved && Math.random() < dt * 20 * wet) this.puff(w.contact, car.vel, .036 * wet * Math.min(1, pace / 28), 0, true);
    car.wheels.forEach((w, i) => {
      const dirt = !w.paved, on = w.grounded && (dirt ? car.vel.length() > 5 && w.slip > .5 : w.slide > .12);
      const slides = on && !dirt ? w.slide : 0, was = this.heat.get(w) ?? 0, hot = Math.min(1, Math.max(0, was + dt * (slides > .3 ? slides * .55 : -.4))); this.heat.set(w, hot);
      if (!on) { last[i] = null; return; }
      const strength = (dirt ? .25 : Math.min(.75, w.slide * .8)) * (1 - wet * .8);
      const thick = w.slide * (.25 + .75 * hot); if (Math.random() < dt * (dirt ? 25 : 12 + 30 * thick)) this.puff(w.contact, car.vel, dirt ? .2 : (.05 + .17 * thick) * Math.min(1, w.slide * 1.6) * (1 - wet * .65), dirt ? 1 : 0, false, dirt ? .3 : hot);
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
      p.life -= dt / p.long; const age = 1 - p.life;
      this.sp[i * 3] += p.v.x * dt; this.sp[i * 3 + 1] += p.v.y * dt; this.sp[i * 3 + 2] += p.v.z * dt; p.v.multiplyScalar(1 - dt * 1.2);
      this.sk[i * 3] += dt * (this.sk[i * 3 + 1] - .5) * .09; this.sk[i * 3 + 2] = p.spray ? .3 : age;
      this.sd.set([p.spray ? .5 + age * 2.3 : .55 + Math.sqrt(age) * (1.3 + 1.7 * p.hot), Math.min(1, age * 14) * Math.max(0, p.life) ** 1.3 * p.amount * (p.spray ? 1.3 : 1), p.tint], i * 3);
    });
    this.smoke.geometry.attributes.position.needsUpdate = true; this.smoke.geometry.attributes.data.needsUpdate = this.smoke.geometry.attributes.kind.needsUpdate = true;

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
// A cloudy picture that repeats without a seam: layers of soft noise, each finer than the last.
function cloud(n = 128) {
  const d = new Float32Array(n * n); let part = .5; for (let g = 4; g <= 64; g *= 2, part *= .55) { const v = Float32Array.from({ length: g * g }, Math.random), at = (x, y) => v[(y % g) * g + x % g]; for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) { const X = x * g / n, Y = y * g / n, i = X | 0, j = Y | 0, a = (X - i) ** 2 * (3 - 2 * (X - i)), b = (Y - j) ** 2 * (3 - 2 * (Y - j)); d[y * n + x] += part * ((at(i, j) * (1 - a) + at(i + 1, j) * a) * (1 - b) + (at(i, j + 1) * (1 - a) + at(i + 1, j + 1) * a) * b); } }
  let lo = 9, hi = 0; for (const v of d) { lo = Math.min(lo, v); hi = Math.max(hi, v); } const t = new T.DataTexture(Uint8Array.from(d, v => (v - lo) / (hi - lo) * 255), n, n, T.RedFormat); t.wrapS = t.wrapT = T.RepeatWrapping; t.magFilter = T.LinearFilter; t.minFilter = T.LinearMipmapLinearFilter; t.generateMipmaps = true; t.needsUpdate = true; return t;
}
