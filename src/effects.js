// Skid marks, tyre smoke and knock-over cones.
import * as T from 'three';
import { Flames } from './flames.js';
import SMOKE_A from './smoke/a.webp';
import SMOKE_B from './smoke/b.webp';

export class Effects {
  constructor(scene, world) {
    this.world = world; this.max = 6000; this.head = 0; this.last = [null, null, null, null]; this.fresh_ = [];
    const g = new T.BufferGeometry(); this.pos = new Float32Array(this.max * 18); this.tread = new Float32Array(this.max * 24); this.aside = new Float32Array(this.max * 6);
    g.setAttribute('position', new T.BufferAttribute(this.pos, 3).setUsage(T.DynamicDrawUsage)); g.setAttribute('tread', new T.BufferAttribute(this.tread, 4).setUsage(T.DynamicDrawUsage)); g.setAttribute('aside', new T.BufferAttribute(this.aside, 1).setUsage(T.DynamicDrawUsage)); g.setDrawRange(0, 0);
    // Rubber left on asphalt. It darkens whatever it lies on, by day, by lamplight and in shade alike, and never lights it up. `tread`: metres across from the
    // middle, metres along, half the width, and how much rubber. `aside`: 1 where the tyre was sliding sideways.
    this.marks = new T.Mesh(g, new T.ShaderMaterial({ transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2, side: T.DoubleSide,
      blending: T.CustomBlending, blendSrc: T.ZeroFactor, blendDst: T.SrcColorFactor, blendSrcAlpha: T.ZeroFactor, blendDstAlpha: T.OneFactor,
      vertexShader: 'attribute vec4 tread;attribute float aside;varying float side;varying vec4 t;varying vec2 at;varying float away;void main(){t=tread;side=aside;at=position.xz;vec4 p=modelViewMatrix*vec4(position,1.);away=-p.z;gl_Position=projectionMatrix*p;}',
      fragmentShader: `varying float side;varying vec4 t;varying vec2 at;varying float away;
        float h(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
        float n(vec2 p){vec2 i=floor(p),f=fract(p);f*=f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1.,0.)),f.x),mix(h(i+vec2(0.,1.)),h(i+1.),f.x),f.y);}
        void main(){float w=t.z,u=t.x/max(w,.01),a=t.w;vec2 s=vec2(t.x,t.y);
          float px=fwidth(t.x),fine=1.-smoothstep(.008,.03,px),mid=1.-smoothstep(.05,.2,px); // detail finer than a pixel gives way to its average
          float edge=1.-smoothstep(.78,1.,abs(u)+(n(vec2(s.y*9.,u*2.+7.))-.5)*.22*mid);                      // worn, uneven sides
          float groove=smoothstep(.30,.42,abs(fract((u*.5+.5)*5.)-.5)),ribs=1.-groove*.62*(1.-side)*mid*step(abs(u),.8);   // the grooves of the tread leave clean stripes
          float streak=n(vec2(s.x*70.,s.y*1.7))*.6+n(vec2(s.x*190.,s.y*4.))*.4;streak=mix(.5,streak,mid);   // drawn out along the way it slid
          float grain=mix(.5,n(at*95.)*.55+n(at*230.)*.45,fine);                                              // only the tops of the stones take the rubber
          float patchy=.78+.44*n(vec2(s.y*.9,3.))*n(vec2(s.y*.23,9.))*1.6,wall=mix(.82,1.12,smoothstep(.35,.85,abs(u))); // the shoulders press hardest
          float k=clamp(a*edge*ribs*patchy*wall*(.42+.9*streak)*mix(.6,1.25,smoothstep(.25,.7,grain)),0.,.9)*exp(-away*.0016);
          gl_FragColor=vec4(vec3(1.)-k*vec3(.93,.945,.955),1.);}` }));
    this.marks.frustumCulled = false; scene.add(this.marks);

    // Smoke: a puff worked out as a real fluid and photographed 64 times while it billows out and comes apart (tools/build_smoke.py), lit from
    // six sides so that it takes the sun from wherever that stands. A tyre that has only just let go gives a thin haze low by the wheel; it
    // takes a second or two of spinning for it to get hot and smoke properly.
    this.puffs = 480; this.next = 0; const s = new T.BufferGeometry();
    this.p = Array.from({ length: this.puffs }, () => ({ life: 0, v: new T.Vector3(), tint: 0 })); this.heat = new WeakMap();
    this.sp = new Float32Array(this.puffs * 3); this.sd = new Float32Array(this.puffs * 3); this.sk = new Float32Array(this.puffs * 3);
    s.setAttribute('position', new T.BufferAttribute(this.sp, 3)); s.setAttribute('data', new T.BufferAttribute(this.sd, 3)); s.setAttribute('kind', new T.BufferAttribute(this.sk, 3)); // kind: how it is turned and whether mirrored, and how far through its pictures it is
    this.scale = { value: 800 }; this.light = { value: 1 }; this.sun = { value: new T.Vector3(0, 1, 0) }; // how lit the smoke is, and from where on the screen
    const sheet = url => { const t = new T.TextureLoader().load(url); t.flipY = false; t.generateMipmaps = false; t.minFilter = T.LinearFilter; return { value: t }; };
    this.smoke = new T.Points(s, new T.ShaderMaterial({ transparent: true, depthWrite: false, uniforms: { scale: this.scale, light: this.light, sun: this.sun, sheetA: sheet(SMOKE_A), sheetB: sheet(SMOKE_B) },
      vertexShader: 'attribute vec3 data, kind;uniform float scale;varying vec2 d;varying vec3 k;varying float close;void main(){d=data.yz;k=kind;vec4 p=modelViewMatrix*vec4(position,1.);close=smoothstep(1.2,6.5,-p.z);gl_Position=projectionMatrix*p;vec4 n=projectionMatrix*vec4(p.xy,min(p.z+data.x*.35,p.z*.4),1.);gl_Position.z=n.z/n.w*gl_Position.w;gl_PointSize=min(1000.,data.x*scale/max(.5,-p.z));}',
      fragmentShader: `varying vec2 d;varying vec3 k;varying float close;uniform float light;uniform vec3 sun;uniform sampler2D sheetA,sheetB;
        vec2 cell(vec2 q,float n){n=min(n,63.);return (vec2(mod(n,8.),floor(n/8.))+clamp(q,.004,.996))/8.;}
        void main(){if(d.x<=0.)discard;float a=k.x*6.2831,s=sin(a),o=cos(a),way=k.y>.5?-1.:1.;mat2 turn=mat2(o,s,-s,o);vec2 c=turn*(gl_PointCoord-.5)*vec2(1.);c.x*=way;if(max(abs(c.x),abs(c.y))>.498)discard;c+=.5;
          float n=clamp(k.z,0.,1.)*62.9,f=fract(n);n=floor(n);vec2 p=cell(c,n),q=cell(c,n+1.);vec3 A=mix(texture2D(sheetA,p).rgb,texture2D(sheetA,q).rgb,f),B=mix(texture2D(sheetB,p).rgb,texture2D(sheetB,q).rgb,f);
          float thick=max(0.,B.b-.03)/.97;if(thick<.004)discard;
          vec2 l=turn*vec2(sun.x,-sun.y);l.x*=way;l.y=-l.y;vec2 h=turn*vec2(0.,-1.);h.x*=way;h.y=-h.y; // the light and the sky, seen the way this picture is turned
          float direct=A.r*max(l.x,0.)+A.g*max(-l.x,0.)+A.b*max(l.y,0.)+B.r*max(-l.y,0.)+B.g*max(sun.z,0.)+(1.-thick*.75)*max(-sun.z,0.);
          float sky=A.r*max(h.x,0.)+A.g*max(-h.x,0.)+A.b*max(h.y,0.)+B.r*max(-h.y,0.);
          direct=smoothstep(.12,.95,direct);sky=smoothstep(.1,.9,sky);vec3 lit=vec3(.97,1.,1.04)*direct*1.15+vec3(.7,.85,1.08)*(.3+.62*sky);lit=mix(lit,lit*vec3(.72,.6,.42),d.y);
          gl_FragColor=vec4(lit*light*1.18,min(.5,thick*d.x)*close);
          #include <colorspace_fragment>
        }` }));
    this.flames = new Flames(scene);
    this.smoke.frustumCulled = false; this.smoke.renderOrder = 5; scene.add(this.smoke);

    const cg = new T.ConeGeometry(.17, .68, 18).translate(0, .37, 0), orange = new T.MeshStandardMaterial({ color: 0xff5316, roughness: .6 }), white = new T.MeshStandardMaterial({ color: 0xf2f2f2, roughness: .5 });
    this.cones = [];
    const add = (x, z) => { const m = new T.Group(), a = new T.Mesh(cg, orange), b = new T.Mesh(new T.CylinderGeometry(.075, .112, .15, 18, 1, true), white), c = new T.Mesh(new T.BoxGeometry(.42, .04, .42), orange); b.position.y = .4; c.position.y = .02; m.add(a, b, c); m.children.forEach(k => { k.castShadow = true; }); m.position.set(world.pad.x + x, world.pad.y, world.pad.z + z); scene.add(m); this.cones.push({ m, home: m.position.clone(), v: new T.Vector3(), w: new T.Vector3(), loose: false }); };
    if (world.name === 'canyon') return; // its stations are for parking, not for practice
    for (let i = 0; i < 9; i++) add(-30 + i * 7, 34 - Math.abs(i - 4) * 1.6);
    for (let i = 0; i < 12; i++) { const a = i / 12 * Math.PI * 2; add(Math.cos(a) * 17, Math.sin(a) * 17); }
  }

  resetCones() { for (const c of this.cones) { c.m.position.copy(c.home); c.m.quaternion.identity(); c.loose = false; c.v.set(0, 0, 0); } }

  // `spray` is water thrown up by the tyres: a thin mist that stays low and is gone sooner than smoke.
  puff(at, vel, amount, dirt, spray = false, hot = 0) {
    const i = this.next; this.next = (i + 1) % this.puffs; const p = this.p[i], back = Math.random() * .016; // spread along the way travelled, so they join into a trail
    p.life = 1; p.spray = spray; p.amount = amount; p.tint = dirt; p.hot = hot; p.long = spray ? .9 : 1.1 + hot * .9 + Math.random() * .6; p.big = .8 + Math.random() * .5; p.v.copy(vel).multiplyScalar(.16).add(_a.set((Math.random() - .5) * 1.3, (.25 + Math.random() * .55 + hot * .35) * (spray ? .8 : 1), (Math.random() - .5) * 1.3));
    this.sp.set([at.x - vel.x * back, at.y + .12, at.z - vel.z * back], i * 3); this.sk.set([Math.random(), Math.random(), 0], i * 3);
  }

  // Smoke, spray and tyre marks of one car. `last` remembers where each of its marks ended.
  lay(dt, car, wet, last) {
    let dirty = false; const pace = car.vel.length();
    if (wet > .2 && pace > 9) for (const w of car.wheels) if (!w.front && w.grounded && w.paved && Math.random() < dt * 20 * wet) this.puff(under(car, w), car.vel, .036 * wet * Math.min(1, pace / 28) * broad(car, 2), 0, true);
    car.wheels.forEach((w, i) => {
      const dirt = !w.paved, on = w.grounded && (dirt ? car.vel.length() > 5 && w.slip > .5 : w.slide > .12);
      const slides = on && !dirt ? w.slide : 0, was = this.heat.get(w) ?? 0, hot = Math.min(1, Math.max(0, was + dt * (slides > .3 ? slides * .55 : -.4))); this.heat.set(w, hot);
      if (!on) { last[i] = null; return; } const at = under(car, w);
      const level = this.smokiness ?? 1, thick = w.slide * (.25 + .75 * hot); if (Math.random() < dt * (dirt ? 12 : 6 + 11 * thick) * Math.min(1, level * 1.4)) this.puff(at, car.vel, (dirt ? .16 : .05 + .21 * thick) * level * Math.min(1, w.slide * 1.6) * (1 - wet * .65), dirt ? 1 : 0, false, dirt ? .3 : hot);
      if (dirt) { last[i] = null; return; } // only asphalt takes rubber
      const L = last[i];
      if (L && L.c.distanceToSquared(at) < .04) return;
      // Across the way it moves: a rolling or spinning tyre leaves its width, one going sideways the length of its footprint as well.
      _a.copy(L ? _b.copy(at).sub(L.c) : car.vel).setY(0); if (_a.lengthSq() < .01) _a.copy(car.fwd); _a.normalize(); const turn = Math.min(1, Math.abs(_a.dot(car.right))), half = (w.front ? .125 : .15) * broad(car, i) * Math.sqrt(1 - turn * turn) + .1 * turn;
      _a.cross(w.normal).normalize().multiplyScalar(half); const l = at.clone().sub(_a), r = at.clone().add(_a); if (!this.world.sample(l.x, l.z, _s).paved || !this.world.sample(r.x, r.z, _s).paved) { last[i] = null; return; }
      const joined = L && L.c.distanceToSquared(at) < 16, rubber = joined ? Math.min(.98, (w.slide - .1) * 1.25) * (1 - wet * .75) : 0;
      const now = { c: at.clone(), l: l.addScaledVector(w.normal, .022), r: r.addScaledVector(w.normal, .022), h: half, a: rubber, t: turn, on: joined ? (L.on + L.c.distanceTo(at)) % 4096 : Math.random() * 900 };
      if (joined && now.on > L.on) {
        const k = this.head; this.head = (k + 1) % this.max; const put = (v, e, j, side) => { v.toArray(this.pos, k * 18 + j * 3); this.tread.set([e.h * side, e.on, e.h, e.a], k * 24 + j * 4); this.aside[k * 6 + j] = e.t; };
        put(L.l, L, 0, -1); put(L.r, L, 1, 1); put(now.l, now, 2, -1); put(L.r, L, 3, 1); put(now.r, now, 4, 1); put(now.l, now, 5, -1); this.fresh_.push(k); dirty = true;
      }
      last[i] = now;
    });
    return dirty;
  }

  update(dt, car, wet = 0, traffic = [], friends = []) {
    let dirty = this.lay(dt, car, wet, this.last); for (const f of friends) if (f.car.pos.distanceToSquared(car.pos) < 90000) dirty = this.lay(dt, f.car, wet, f.last) || dirty;
    if (wet > .2) for (const c of traffic) if (c.v > 9 && Math.hypot(c.x - car.pos.x, c.z - car.pos.z) < 85 && Math.random() < dt * (c.heavy ? 18 : 9) * wet) { const l = c.length * .46, s = (Math.random() - .5) * c.width; this.puff(_b.set(c.x + Math.sin(c.yaw) * l + Math.cos(c.yaw) * s, c.y, c.z + Math.cos(c.yaw) * l - Math.sin(c.yaw) * s), _c.set(-Math.sin(c.yaw) * c.v, 0, -Math.cos(c.yaw) * c.v), (c.heavy ? .055 : .034) * wet, 0, true); }
    if (dirty) { const g = this.marks.geometry; for (const [n, size] of [['position', 18], ['tread', 24], ['aside', 6]]) { const a = g.attributes[n]; for (const k of this.fresh_) a.addUpdateRange(k * size, size); a.needsUpdate = true; } this.fresh_.length = 0; this.laid = Math.max(this.laid ?? 0, this.head * 6, this.head < (this.was ?? 0) ? this.max * 6 : 0); this.was = this.head; g.setDrawRange(0, this.laid); } // only what is new goes to the graphics card

    this.p.forEach((p, i) => {
      if (p.life <= 0) { this.sd[i * 3 + 1] = 0; return; }
      p.life -= dt / p.long; const age = 1 - p.life;
      this.sp[i * 3] += p.v.x * dt; this.sp[i * 3 + 1] += p.v.y * dt; this.sp[i * 3 + 2] += p.v.z * dt; p.v.multiplyScalar(1 - dt * 1.2);
      this.sk[i * 3] += dt * (this.sk[i * 3 + 1] - .5) * .09; this.sk[i * 3 + 2] = p.spray ? .55 + age * .4 : age ** .7;
      this.sd.set([p.spray ? .7 + age * 2.8 : (.75 + Math.sqrt(age) * (1.4 + 1.5 * p.hot)) * p.big, Math.min(1, age * 16) * Math.max(0, p.life) ** 1.4 * p.amount * (p.spray ? 1.6 : 1), p.tint], i * 3);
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
const broad = (car, i) => car.spec.tires?.[i >> 1].broad ?? 1; // how wide a tire is next to the one the car came with: wider ones leave wider marks and throw up more water
// The spot where a wheel stands on the road as it is seen. With the wheels a car came with that is where the handling has it, as it always was.
const under = (car, w) => { const to = car.spec.stands?.[w.front ? 0 : 1]; return to === undefined ? w.contact : _u.copy(w.contact).addScaledVector(car.right, Math.sign(w.x) * to - w.x); };
const _u = new T.Vector3(), _a = new T.Vector3(), _b = new T.Vector3(), _c = new T.Vector3(), _q = new T.Quaternion(), _s = {};
