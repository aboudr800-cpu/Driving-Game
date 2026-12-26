import { Matrix4, Quaternion, Vector3 } from 'three';

export const VIEWS = ['chase', 'cockpit', 'hood'];
const v = new Vector3(), target = new Vector3(), Y = new Vector3(0, 1, 0), q = new Quaternion(), m = new Matrix4();
const wrap = a => Math.atan2(Math.sin(a), Math.cos(a));

// Keeps a point inside the tube the car is driving through: it slides along the wall and under the lamps and fans
// instead of passing through them. Outside tunnels nothing changes.
const GAZE = .1; // how far down the driver looks, the same in every car
const WALL = 7.75 - .45, SPRING = 3.2, CROWN = 2.6, MID = 8.15, qa = {}, qb = {};
export function inTube(p, car, world) {
  const own = world.road(car.x, car.z, qa), here = world.road(p.x, p.z, qb), inside = r => Math.abs(r.lat) < 40 && world.kind[r.i] === 1; if (!(Math.abs(own.lat) < 17) || !(inside(own) || inside(here))) return p;
  const s = own.lat < 0 ? -1 : 1, up = p.y - here.y - here.lat * here.bank, across = (here.lat + up * here.bank) * s - MID; let x = across, y = Math.max(.35, up);
  if (y <= SPRING) x = Math.max(-WALL, Math.min(WALL, x)); else { const r = Math.hypot(x / WALL, (y - SPRING) / CROWN); if (r > 1) { x /= r; y = SPRING + (y - SPRING) / r; } }
  const d = (x - across) * s - (y - up) * here.bank; p.x -= here.dz * d; p.z += here.dx * d; p.y += y - up + d * here.bank; return p;
}

export class CameraRig {
  constructor(camera) { this.camera = camera; this.view = 0; this.yaw = 0; this.pull = 0; this.lookX = 0; this.lookY = 0; this.y = 0; this.shake = 0; this.fresh = true; this.glance = false; this.lean = 0; }
  get name() { return VIEWS[this.view]; }
  next() { this.glance = false; this.view = (this.view + 1) % VIEWS.length; this.fresh = true; }

  update(dt, car, body, input, set, world) {
    const cam = this.camera, name = this.name, ease = r => 1 - Math.exp(-r * dt);
    const speed = car.vel.length(), recent = performance.now() - input.mouse.at < 1500;
    if (!recent) { input.mouse.x *= 1 - ease(5); input.mouse.y *= 1 - ease(5); }
    input.mouse.y = Math.max(-.7, Math.min(.9, input.mouse.y));
    this.lookX += (input.look.x * (name === 'chase' ? Math.PI * .9 : 1.7) - this.lookX) * ease(9);
    this.lookY += (input.look.y * .6 - this.lookY) * ease(9);
    const lx = this.lookX + input.mouse.x, ly = this.lookY + input.mouse.y;
    this.shake = Math.max(0, this.shake - dt * 3);

    v.set(0, 0, -1).applyQuaternion(body.quaternion);
    const heading = Math.atan2(-v.x, -v.z);
    const base = name === 'chase' ? set.chaseFov : set.cockpitFov;
    const fov = base + Math.min(1, speed / 80) ** 1.3 * (name === 'chase' ? 14 : 7);
    if (cam.fov !== fov) { cam.fov = fov; cam.updateProjectionMatrix(); }

    if (name === 'chase') {
      // Follow the direction of travel a little, so a drift shows the side of the car.
      const travel = speed > 4 && car.speed > 0 ? wrap(Math.atan2(-car.vel.x, -car.vel.z) - heading) * .55 : 0;
      const want = heading + travel;
      if (this.fresh) { this.yaw = want; this.y = body.position.y; this.pull = 0; }
      this.yaw += wrap(want - this.yaw) * ease(set.follow);
      this.y += (body.position.y - this.y) * ease(14);
      this.pull += (Math.max(-6, Math.min(9, car.accel ?? 0)) * .06 - this.pull) * ease(3);
      const a = this.yaw - lx + (input.back ? Math.PI : 0), d = set.distance + this.pull + car.spec.length / 2 - 2.4;
      const pitch = Math.max(-.12, Math.min(1.2, Math.atan2(set.height - 1, set.distance) + ly));
      target.set(body.position.x, this.y - car.spec.cgHeight + 1.25, body.position.z); // the same distance behind the bumper and point above the road for every car
      cam.position.set(target.x + Math.sin(a) * d * Math.cos(pitch), target.y + Math.sin(pitch) * d, target.z + Math.cos(a) * d * Math.cos(pitch));
      cam.position.y = Math.max(cam.position.y, world.sample(cam.position.x, cam.position.z).h + .4);
      inTube(cam.position, body.position, world); cam.up.copy(Y); cam.lookAt(target);
    } else {
      const e = car.spec.eye;
      if (name === 'cockpit') v.set(e[0], e[1] + set.seatHeight, e[2] + set.seatBack); else if (car.spec.hood) v.fromArray(car.spec.hood); else v.set(0, car.spec.height * .86, -.75);
      v.y -= car.spec.cgHeight + car.spec.drop; v.applyQuaternion(body.quaternion);
      cam.position.copy(body.position).add(v);
      cam.quaternion.copy(body.quaternion)
        .multiply(q.setFromAxisAngle(Y, -lx + (input.back ? Math.PI : 0) + (name === 'cockpit' ? car.beta * -.35 : 0)))
        .multiply(q.setFromAxisAngle(v.set(1, 0, 0), -ly - (name === 'cockpit' ? GAZE : .03)));
    }
    // Leaning over to read the touchscreen; `panel` is its middle and the direction it faces, in the world.
    this.lean += ((this.glance && name === 'cockpit' && this.panel ? 1 : 0) - this.lean) * ease(7); if (name !== 'cockpit') this.lean = 0;
    if (this.lean > .002 && this.panel) { const { at, out, up, wide, high } = this.panel, k = this.lean, far = Math.max(wide * 1.02 / Math.min(cam.aspect, 2), high * .62) / Math.tan(cam.fov * Math.PI / 360) ; target.copy(at).addScaledVector(out, far); cam.up.copy(up); m.lookAt(target, at, up); cam.position.lerp(target, k); cam.quaternion.slerp(q.setFromRotationMatrix(m), k); cam.up.copy(Y); }
    const s = (this.shake * .05 + Math.max(0, speed - 45) * .00012) * set.shake;
    if (s) cam.position.add(v.set(Math.random() - .5, Math.random() - .5, Math.random() - .5).multiplyScalar(s));
    this.fresh = false;
  }
}
