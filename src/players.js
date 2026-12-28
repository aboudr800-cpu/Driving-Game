// Friends' cars on this computer: where they are right now, worked out from the last thing we heard, and bumping into them.
// Pure maths, so the tests can run it. party.js draws them.
import { Quaternion, Vector3 } from 'three';
import { carHull } from './shapes.js';
import { overlap } from './traffic.js';

const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), wheel = () => ({ x: 0, z: 0, drop: 0, prevDrop: 0, steer: 0, prevSteer: 0, spin: 0, omega: 0, slide: 0, grounded: true, paved: true, contact: new Vector3(), normal: new Vector3(0, 1, 0) });

export class Remote {
  constructor(id) {
    Object.assign(this, { id, spec: null, window: 0, bangs: [], heard: false, quiet: 0, jump: -1, steer: 0, rpm: 900, throttle: 0, pedal: 0, gear: 1, blip: 0, grounded: 4, braking: false, beams: false, near: false, radio: false, channel: 1, apart: false, hit: 0, drifting: 0, slideSound: 0 });
    this.pos = new Vector3(0, -500, 0); this.prevPos = this.pos.clone(); this.quat = new Quaternion(); this.prevQuat = new Quaternion(); this.vel = new Vector3(); this.ang = new Vector3(); this.fwd = new Vector3(0, 0, -1); this.right = new Vector3(1, 0, 0); this.up = new Vector3(0, 1, 0);
    this.at = new Vector3(); this.way = new Quaternion(); this.off = new Vector3(); this.turn = new Quaternion(); this.wheels = Array.from({ length: 4 }, wheel);
  }
  setSpec(s) {
    this.spec = s; const front = -s.wheelbase * (1 - s.frontWeight), rear = s.wheelbase * s.frontWeight; this.wheels.forEach((w, i) => { w.x = (i & 1 ? .5 : -.5) * (s.tracks?.[i >> 1] ?? s.track); w.z = i < 2 ? front : rear; w.front = i < 2; });
    this.inertia = s.mass / 12 * (s.width ** 2 + s.length ** 2) * 1.1;
  }
  get speed() { return this.vel.dot(this.fwd); }

  // News from the other computer, `age` seconds old. It is carried forward to now, and the picture glides over instead of jumping.
  take(o, age) {
    if (this.heard && o.t <= this.t) return false; this.t = o.t; const placed = this.heard && o.jump === this.jump; this.jump = o.jump; this.quiet = 0; age = clamp(age, 0, .3);
    _p.copy(o.pos); _q.set(o.quat.x, o.quat.y, o.quat.z, o.quat.w).normalize(); this.vel.copy(o.vel); this.ang.copy(o.ang); this.advance(_p, _q, age);
    if (placed && this.pos.distanceToSquared(_p) < 400) { this.off.copy(this.pos).sub(_p); this.turn.copy(_q).invert().premultiply(this.quat); } else { this.off.set(0, 0, 0); this.turn.identity(); this.prevPos.copy(_p); this.prevQuat.copy(_q); this.apart = false; }
    this.at.copy(_p); this.way.copy(_q); if (!placed) { this.pos.copy(_p); this.quat.copy(_q); }
    for (const k of ['rpm', 'throttle', 'pedal', 'gear', 'blip', 'beams', 'near', 'radio', 'channel']) this[k] = o[k]; this.windowTo = o.window; this.braking = o.brake; this.steerTo = o.steer; this.dropTo = o.drop; this.grounded = o.grounded ? 4 : 0; this.wheels.forEach((w, i) => { w.omega = o.omega[i >> 1]; w.slide = o.slide[i >> 1]; w.paved = !o.off; }); this.slideSound = Math.max(...o.slide) * (o.off ? .2 : 1);
    this.heard = true; return true;
  }
  // Rolls a place forward along the arc the car is on.
  advance(p, q, dt) {
    if (!dt) return; const w = this.ang.length(); if (w > .001) { _t.setFromAxisAngle(_a.copy(this.ang).divideScalar(w), w * dt); q.premultiply(_t).normalize(); this.vel.applyAxisAngle(_y, this.ang.y * dt); } p.addScaledVector(this.vel, dt);
  }
  step(dt) {
    if (!this.heard) return; this.prevPos.copy(this.pos); this.prevQuat.copy(this.quat); this.quiet += dt; if (this.quiet > .35) { const k = Math.exp(-dt * 2.5); this.vel.multiplyScalar(k); this.ang.multiplyScalar(k); this.throttle = 0; for (const w of this.wheels) { w.omega *= k; w.slide = 0; } this.slideSound = 0; }
    this.advance(this.at, this.way, dt); const k = Math.exp(-dt * 8); this.off.multiplyScalar(k); this.turn.slerp(_i, 1 - k); this.pos.copy(this.at).add(this.off); this.quat.copy(this.way).premultiply(this.turn).normalize();
    this.fwd.set(0, 0, -1).applyQuaternion(this.quat); this.right.set(1, 0, 0).applyQuaternion(this.quat); this.up.set(0, 1, 0).applyQuaternion(this.quat);
    this.window += ((this.windowTo ?? 0) - this.window) * Math.min(1, dt * 8); const e = Math.min(1, dt * 14); this.steer += ((this.steerTo ?? 0) - this.steer) * e; this.wheels.forEach((w, i) => { w.prevDrop = w.drop; w.prevSteer = w.steer; w.drop += ((this.dropTo?.[i] ?? 0) - w.drop) * e; w.steer = w.front ? this.steer : 0; w.spin += w.omega * dt; });
  }
  // Where each tyre touches the road, for smoke and skid marks.
  touch() { for (const w of this.wheels) { w.grounded = this.grounded > 0; w.normal.copy(this.up); w.contact.copy(this.pos).addScaledVector(this.right, w.x).addScaledVector(this.fwd, -w.z).addScaledVector(this.up, -this.spec.cgHeight + w.drop); } }
}

const box = c => ({ x: c.pos.x, z: c.pos.z, yaw: Math.atan2(-c.fwd.x, -c.fwd.z), hw: c.spec.width / 2, hl: c.spec.length / 2, hull: carHull(c.spec) });
// Two players' cars. Each computer only moves its own car, and the other side does the same for theirs. Returns how hard it was.
export function collide(car, o) {
  if (!o.heard || !o.spec || o.quiet > 1.5) return 0; const reach = (car.spec.length + o.spec.length) / 2 + .6, dx = o.pos.x - car.pos.x, dz = o.pos.z - car.pos.z; if (dx * dx + dz * dz > reach * reach) { o.apart = true; return 0; }
  if (Math.abs(car.pos.y - o.pos.y) > 1.6) return 0; const h = overlap(box(car), box(o)); if (!h) { o.apart = true; return 0; } if (!o.apart) return 0; // just put down on top of each other: no bang until they have come apart
  const M = car.spec.mass, N = o.spec.mass, IY = car.inertia.y, ax = h.x - car.pos.x, az = h.z - car.pos.z, bx = h.x - o.pos.x, bz = h.z - o.pos.z, wy = car.ang.y, wo = o.ang.y;
  const vx = car.vel.x + wy * az - o.vel.x - wo * bz, vz = car.vel.z - wy * ax - o.vel.z + wo * bx, into = vx * h.nx + vz * h.nz, share = N / (M + N), give = Math.min(h.depth, .25) * share; car.pos.x -= h.nx * give; car.pos.z -= h.nz * give; if (into <= 0) return 0;
  const ra = az * h.nx - ax * h.nz, rb = bz * h.nx - bx * h.nz, inv = 1 / M + ra * ra / IY + 1 / N + rb * rb / o.inertia, J = into * 1.12 / inv; let tx = vx - into * h.nx, tz = vz - into * h.nz; const l = Math.hypot(tx, tz), F = l > .01 ? Math.min(.2 * J, l * .3 / inv) / l : 0; tx = -tx * F - h.nx * J; tz = -tz * F - h.nz * J;
  car.vel.x += tx / M; car.vel.z += tz / M; car.ang.y += (az * tx - ax * tz) / IY; car.hit = Math.max(car.hit, into);
  // Assume the other car reacts too, until we hear from it, or one bump would be felt many times over.
  o.vel.x -= tx / N; o.vel.z -= tz / N; o.ang.y -= (bz * tx - bx * tz) / o.inertia; return into;
}
const _p = new Vector3(), _a = new Vector3(), _y = new Vector3(0, 1, 0), _q = new Quaternion(), _t = new Quaternion(), _i = new Quaternion();
