// Stand-in car bodies built from a side profile. To be replaced by proper models.
import * as T from 'three';
import { CAR, rankAll } from './order.js';

// Side view, metres from the ground; x runs nose (-) to tail (+) relative to the car's middle.
const SHAPES = {
  m4: { hood: [[-2.4, .3], [-2.38, .62], [-2.2, .74], [-1.0, .95]], tail: [[1.5, 1.0], [2.25, 1.02], [2.38, .92], [2.36, .4]], roof: [-1.0, -.12, .62, 1.6], roofY: 1.39, tuck: .17 },
  svj: { hood: [[-2.47, .16], [-2.44, .4], [-2.0, .58], [-1.15, .78]], tail: [[.8, .92], [2.2, .9], [2.44, .82], [2.36, .35]], roof: [-1.2, -.22, .28, 1.35], roofY: 1.14, tuck: .24, wing: 1.12 },
  huracan: { hood: [[-2.36, .2], [-2.3, .45], [-1.9, .67], [-1.3, .82]], tail: [[1.1, 1.0], [1.9, .88], [2.06, .8], [2.08, .35]], roof: [-1.3, -.45, .4, 1.5], roofY: 1.17, tuck: .22 },
  trackhawk: { hood: [[-2.36, .32], [-2.38, .95], [-2.2, 1.08], [-1.05, 1.17]], tail: [[1.9, 1.16], [2.28, 1.12], [2.4, .95], [2.36, .42]], roof: [-1.05, -.4, 1.75, 2.2], roofY: 1.73, tuck: .15 },
  mclaren: { hood: [[-2.42, .2], [-2.36, .45], [-1.9, .64], [-1.3, .76]], tail: [[1.1, .9], [2.0, .88], [2.14, .8], [2.1, .35]], roof: [-1.3, -.4, .25, 1.2], roofY: 1.19, tuck: .22, wing: .93 },
  gt2rs: { hood: [[-2.26, .25], [-2.2, .5], [-1.8, .72], [-1.0, .84]], tail: [[1.2, .98], [1.9, .92], [2.2, .78], [2.18, .35]], roof: [-1.0, -.15, .3, 1.6], roofY: 1.29, tuck: .2, wing: 1.28 },
  rx7: { hood: [[-2.14, .15], [-2.08, .4], [-1.6, .62], [-.82, .75]], tail: [[1.5, .88], [2.1, .8], [2.24, .68], [2.2, .25]], roof: [-.8, .02, .65, 1.7], roofY: 1.14, tuck: .2, wing: 1.03 },
  nascar: { hood: [[-2.39, .15], [-2.3, .55], [-1.8, .82], [-.92, .92]], tail: [[1.75, 1.0], [2.35, .97], [2.55, .8], [2.5, .3]], roof: [-.92, -.2, 1.35, 2.0], roofY: 1.38, tuck: .22, wing: 1.12 },
  gtd: { hood: [[-2.3, .2], [-2.3, .65], [-1.85, .82], [-.8, 1.02]], tail: [[1.75, 1.08], [2.35, 1.05], [2.42, .85], [2.4, .35]], roof: [-.8, -.1, 1.0, 1.85], roofY: 1.37, tuck: .22, wing: 1.28 },
  nismo: { hood: [[-2.33, .25], [-2.3, .55], [-1.8, .74], [-.98, .88]], tail: [[1.65, .98], [2.2, .95], [2.3, .7], [2.33, .3]], roof: [-.92, -.24, .85, 1.6], roofY: 1.32, tuck: .2, wing: 1.1 },
};

const mesh = (geo, mat, shadow = true) => { const m = new T.Mesh(geo, mat); m.castShadow = shadow; m.receiveShadow = shadow; return m; };
const box = (w, h, d, mat, x, y, z) => { const m = mesh(new T.BoxGeometry(w, h, d), mat); m.position.set(x, y, z); return m; };

function quad(a, b, c, d, mat) {
  const g = new T.BufferGeometry().setFromPoints([a, b, c, a, c, d]); g.computeVertexNormals();
  return mesh(g, mat, false);
}
function bar(a, b, r, mat) {
  const m = mesh(new T.BoxGeometry(r, r * 1.3, a.distanceTo(b) + r), mat);
  m.position.copy(a).lerp(b, .5); m.lookAt(b); return m;
}

function wheel(spec, side) {
  const forged = spec.mods.wheels, g = new T.Group(), R = spec.wheelRadius, w = spec.mods.wide ? .31 : .27;
  const tyre = new T.MeshStandardMaterial({ color: 0x141414, roughness: .95 }), rim = new T.MeshStandardMaterial({ color: forged ? 0x8a6a3a : 0x55585c, metalness: .9, roughness: .3, side: T.DoubleSide });
  const profile = [[R * .73, -w / 2], [R * .95, -w / 2], [R, -w * .36], [R, w * .36], [R * .95, w / 2], [R * .73, w / 2]].map(p => new T.Vector2(...p));
  const t = mesh(new T.LatheGeometry(profile, 40), tyre); t.rotation.z = Math.PI / 2;
  const barrel = mesh(new T.CylinderGeometry(R * .74, R * .74, w * .94, 36, 1, true), rim); barrel.rotation.z = Math.PI / 2;
  g.add(t, barrel);
  for (let i = 0; i < (forged ? 14 : 10); i++) {
    const s = mesh(new T.BoxGeometry(forged ? .02 : .034, R * .72, .032), rim), a = forged ? i / 14 * Math.PI * 2 : i / 10 * Math.PI * 2 + (i % 2) * .16;
    s.position.set(side * w * .4, Math.cos(a) * R * .37, Math.sin(a) * R * .37); s.rotation.x = a; g.add(s);
  }
  const hub = mesh(new T.CylinderGeometry(.06, .06, .05, 20), rim); hub.rotation.z = Math.PI / 2; hub.position.x = side * w * .42; g.add(hub);
  const disc = mesh(new T.CylinderGeometry(R * .58, R * .58, .03, 32), new T.MeshStandardMaterial({ color: 0x8b8b8b, metalness: .8, roughness: .45 })); disc.rotation.z = Math.PI / 2;
  g.add(disc);
  return g;
}

export class CarModel {
  constructor(spec) {
    const s = SHAPES[spec.id], root = this.group = new T.Group(), shell = new T.Group(); root.add(shell); this.light = new T.PointLight(0, 0); // the detailed cars have one inside; a black one here keeps the number of lights, and so the shaders, the same
    const mid = spec.wheelbase * (spec.frontWeight - .5); // body middle, relative to the centre of mass
    shell.position.set(0, -spec.cgHeight - spec.drop, mid);
    const { mods } = spec;
    const paint = this.paint = new T.MeshPhysicalMaterial({ color: spec.paint ?? 0x888888, metalness: .45, roughness: .34, clearcoat: 1, clearcoatRoughness: .04 });
    const black = new T.MeshStandardMaterial({ color: 0x101113, roughness: .6 }), trim = new T.MeshStandardMaterial({ color: 0x1b1c1f, roughness: .85 });
    const glass = new T.MeshPhysicalMaterial({ color: 0x0b1013, metalness: 0, roughness: .03, transparent: true, opacity: .72, side: T.DoubleSide, depthWrite: false });
    const W = spec.width, half = W / 2, wb = spec.wheelbase / 2, arch = spec.wheelRadius * 1.13, base = .17;

    // Outer body with wheel arches cut from the outline. Shape x is flipped so the nose points to -Z.
    const outline = new T.Shape();
    const line = [...s.hood, ...s.tail];
    outline.moveTo(-line[0][0], base); line.forEach(p => outline.lineTo(-p[0], p[1])); outline.lineTo(-line.at(-1)[0], base);
    for (const z of [wb, -wb]) { // from tail to nose
      const y = spec.wheelRadius, dx = Math.sqrt(arch ** 2 - (y - base) ** 2), a = Math.asin((base - y) / arch);
      outline.lineTo(-(z + dx), base);
      for (let i = 0; i <= 18; i++) { const t = a + (Math.PI - 2 * a) * i / 18; outline.lineTo(-(z + Math.cos(t) * arch), y + Math.sin(t) * arch); }
    }
    const bevel = .07, skin = .34, side = new T.ExtrudeGeometry(outline, { depth: skin - bevel * 2, bevelThickness: bevel, bevelSize: .035, bevelSegments: 4, curveSegments: 12 });
    for (const x of [-half + bevel, half - skin + bevel]) { const m = mesh(side, paint); m.rotation.y = Math.PI / 2; m.position.x = x; shell.add(m); }
    // Hood, tail and floor between the two sides, leaving the cabin open.
    const inner = W - skin * 2 + .06, panel = (a, b) => { const p = i => new T.Vector3(i, 0, 0); const h = inner / 2;
      return quad(p(-h).setY(a[1]).setZ(a[0]), p(h).setY(a[1]).setZ(a[0]), p(h).setY(b[1]).setZ(b[0]), p(-h).setY(b[1]).setZ(b[0]), paint2); };
    const paint2 = paint.clone(); paint2.side = T.DoubleSide; this.paint2 = paint2;
    const lift = ps => ps.map(([x, y]) => [x, y + .03]);
    for (const ps of [lift(s.hood), lift(s.tail)]) for (let i = 1; i < ps.length; i++) shell.add(panel(ps[i - 1], ps[i]));
    shell.add(box(inner, .04, 4.4, black, 0, base + .03, 0));
    const [r0, r1, r2, r3] = s.roof, belt0 = s.hood.at(-1)[1] + .02, belt1 = s.tail[0][1] + .02;
    if (r3 < s.tail[0][0]) shell.add(panel([r3, belt1], [s.tail[0][0], s.tail[0][1] + .03]));

    // Greenhouse: pillars, roof and glass.
    this.glass = []; const pane = (...p) => { const m = quad(...p, glass); this.glass.push(m); return m; };
    const P = (x, y, z) => new T.Vector3(x, y, z), bw = half - .12, tw = bw - s.tuck, ry = s.roofY - .03;
    for (const x of [-1, 1]) {
      const a = P(x * bw, belt0, r0), b = P(x * tw, ry, r1), c = P(x * tw, ry, r2), d = P(x * bw, belt1, r3);
      const md = r1 + (r2 - r1) * .62, e = P(x * tw, ry, md), f = P(x * bw, belt1, md + .12);
      shell.add(bar(a, b, .06, black), bar(b, c, .07, paint), bar(c, d, .09, paint), bar(e, f, .07, black), pane(a, b, c, d));
      shell.add(box(.2, .13, .1, paint, x * (half + .06), belt0 + .1, r0 + .55));
    }
    shell.add(pane(P(-bw, belt0, r0), P(bw, belt0, r0), P(tw, ry, r1), P(-tw, ry, r1)));
    shell.add(pane(P(-tw, ry, r2), P(tw, ry, r2), P(bw, belt1, r3), P(-bw, belt1, r3)));
    shell.add(box(tw * 2 + .04, .045, r2 - r1 + .06, paint, 0, ry + .015, (r1 + r2) / 2));
    if (mods.wing) {
      const y = Math.max(s.wing ?? 0, s.tail[1][1]) + .2, carbon = new T.MeshPhysicalMaterial({ color: 0x17181a, roughness: .35, clearcoat: 1 });
      shell.add(box(W * .92, .03, .36, carbon, 0, y, 2.16)); for (const x of [-1, 1]) shell.add(box(.03, .24, .42, carbon, x * W * .46, y, 2.16), box(.03, y - s.tail[1][1] + .06, .16, carbon, x * .5, (y + s.tail[1][1]) / 2, 2.1));
    } else if (s.wing) { shell.add(box(W * .86, .03, .34, black, 0, s.wing, 2.2)); for (const x of [-.55, .55]) shell.add(box(.04, .26, .2, black, x, s.wing - .13, 2.16)); }

    if (mods.wide) for (const z of [-wb, wb]) for (const x of [-1, 1]) { // arch flares
      const f = mesh(new T.TorusGeometry(arch + .015, .045, 8, 24, Math.PI), black); f.rotation.y = Math.PI / 2; f.position.set(x * (half - .01), spec.wheelRadius, z); shell.add(f);
    }

    // Lights, bumpers, exhausts.
    const white = new T.MeshStandardMaterial({ color: 0xffffff, emissive: 0xdfeaff, emissiveIntensity: 1.6 });
    this.brakeLight = new T.MeshStandardMaterial({ color: 0x5a0508, emissive: 0xff1010, emissiveIntensity: .5 });
    const ny = s.hood[1][1], ty = s.tail[2][1], nz = s.hood[1][0], tz = s.tail[2][0];
    for (const x of [-1, 1]) {
      shell.add(box(.42, .055, .06, white, x * half * .66, ny - .03, nz - .03), box(.5, .06, .06, this.brakeLight, x * half * .62, ty - .07, tz + .03));
      for (const o of [.42, .56]) { const e = mesh(new T.CylinderGeometry(.05, .05, .14, 20, 1, true), new T.MeshStandardMaterial({ color: 0x999999, metalness: 1, roughness: .25, side: T.DoubleSide })); e.rotation.x = Math.PI / 2; e.position.set(x * o, .33, tz + .02); shell.add(e); }
    }
    shell.add(box(W * .6, ny * .34, .06, black, 0, ny * .52, s.hood[0][0] - .02), box(W * .75, .16, .08, black, 0, .33, tz - .02), box(W * .96, .03, .3, black, 0, base, nz + .14));

    // Simple cabin for the first-person view.
    const e = spec.eye, ez = e[2] - mid, cabin = this.cabin = new T.Group(); shell.add(cabin);
    const dashY = Math.min(belt0 - .02, e[1] - .17);
    cabin.add(box(bw * 1.9, .2, .5, trim, 0, dashY - .1, ez - .96), box(.34, .5, 1.1, trim, 0, dashY - .5, ez - .3));
    for (const x of [-1, 1]) cabin.add(box(.05, .5, 1.6, trim, x * (bw - .1), belt0 - .3, ez - .1), box(.5, .16, .55, trim, x * -e[0], e[1] - .72, ez - .02), box(.48, .62, .14, trim, x * -e[0], e[1] - .36, ez + .32));
    this.inside = new T.Group(); cabin.add(this.inside); // only drawn from the driver's seat
    for (const x of [-1, 1]) this.inside.add(box(.4, .05, Math.min(2.4, r3 - r0), trim, x * (half - .19), belt0 + .012, (r0 + Math.min(r3, r0 + 2.4)) / 2));
    this.inside.add(box(tw * 2, .02, r2 - r1, trim, 0, ry - .025, (r1 + r2) / 2));
    const c = this.canvas = document.createElement('canvas'); c.width = 512; c.height = 192;
    this.tex = new T.CanvasTexture(c); this.tex.colorSpace = T.SRGBColorSpace;
    const cluster = mesh(new T.PlaneGeometry(.34, .1275), this.cluster = new T.MeshBasicMaterial({ map: this.tex, color: new T.Color(.55, .55, .55) }), false);
    cluster.position.set(e[0], dashY + .065, ez - .66); cluster.rotation.x = -.18; cabin.add(cluster);
    cabin.add(box(.37, .15, .02, black, e[0], dashY + .06, ez - .69));
    this.steering = new T.Group(); this.steering.position.set(e[0], dashY - .135, ez - .44); this.steering.rotation.x = -.32;
    this.rim = new T.Group(); this.steering.add(this.rim); cabin.add(this.steering);
    this.rim.add(mesh(new T.TorusGeometry(.172, .016, 12, 40), black), box(.3, .035, .02, trim, 0, 0, 0), box(.035, .16, .02, trim, 0, -.08, 0), box(.11, .09, .035, trim, 0, 0, 0));

    this.wheels = [0, 1, 2, 3].map(i => { const g = new T.Group(), w = wheel(spec, i % 2 ? 1 : -1); g.add(w); g.userData.spin = w; root.add(g); return g; }); rankAll(root, CAR);
  }

  setPaint(hex) { this.paint.color.set(hex); this.paint2.color.set(hex); }
  setNight(dark) { this.cluster?.color.setScalar(.55 * (1 - .84 * dark)); }
  setInside(on) { this.inside.visible = on; for (const g of this.glass) g.visible = !on; }

  update(car, brake) {
    this.wheels.forEach((g, i) => {
      const w = car.wheels[i];
      g.position.set(w.x, car.spec.wheelRadius - car.spec.cgHeight + w.drop, w.z);
      g.rotation.y = -(w.front ? car.facing ?? w.steer : 0); g.userData.spin.rotation.x = -w.spin;
    });
    this.rim.rotation.z = -(car.rimTurn ?? (car.facing ?? car.steer) * 5);
    this.brakeLight.emissiveIntensity = brake ? 5 : .5;
  }

  drawCluster(car, mph, gear) {
    const x = this.canvas.getContext('2d'), r = Math.min(1, car.rpm / car.spec.redline), now = [Math.floor(car.rpm * 4), mph, gear].join(); if (now === this.shown) return; this.shown = now; // only what looks different is sent to the graphics card
    x.fillStyle = '#07090b'; x.fillRect(0, 0, 512, 192);
    x.fillStyle = '#2a2f34'; x.fillRect(24, 22, 464, 18); x.fillStyle = r > .9 ? '#ff4a26' : '#f4f3ee'; x.fillRect(24, 22, 464 * r, 18);
    x.textBaseline = 'alphabetic'; x.textAlign = 'right'; x.font = '700 120px system-ui'; x.fillText(mph, 310, 162);
    x.textAlign = 'left'; x.font = '400 34px system-ui'; x.fillText('mph', 322, 162); x.font = '700 64px system-ui'; x.fillText(gear, 420, 162);
    this.tex.needsUpdate = true;
  }

  dispose() { this.group.traverse(o => { o.geometry?.dispose(); o.material?.dispose?.(); }); this.tex.dispose(); }
}
