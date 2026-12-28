import { Matrix4, Quaternion, Vector3 } from 'three';

// Where the driver's eyes are. With the steering wheel hidden the view moves in over the dials, for players with a real wheel in front of them.
export const seatOf = ({ eye: e }, set, v) => set.rimless === 'on' ? v.set(e[0], e[1] + set.seatHeight - .01, e[2] + set.seatBack - .27) : v.set(e[0], e[1] + set.seatHeight, e[2] + set.seatBack);
export const VIEWS = ['chase', 'cockpit', 'hood'];
const v = new Vector3(), target = new Vector3(), Y = new Vector3(0, 1, 0), q = new Quaternion(), m = new Matrix4();
const wrap = a => Math.atan2(Math.sin(a), Math.cos(a));

// Keeps a point inside the tube the car is driving through: it slides along the wall and under the lamps and fans
// instead of passing through them. Outside tunnels nothing changes.
const GAZE = .1; // how far down the driver looks, the same in every car
const WALL = 7.75 - .45, SPRING = 3.2, CROWN = 2.6, BORE = 8.15, qa = {}, qb = {};
export function inTube(p, car, world) {
  const own = world.road(car.x, car.z, qa), here = world.road(p.x, p.z, qb), inside = r => Math.abs(r.lat) < 40 && world.kind[r.i] === 1; if (!(Math.abs(own.lat) < 17) || !(inside(own) || inside(here))) return p;
  const s = own.lat < 0 ? -1 : 1, MID = world.roads ? 0 : BORE, up = p.y - here.y - here.lat * here.bank, across = (here.lat + up * here.bank) * s - MID; let x = across, y = Math.max(.35, up);
  if (y <= SPRING) x = Math.max(-WALL, Math.min(WALL, x)); else { const r = Math.hypot(x / WALL, (y - SPRING) / CROWN); if (r > 1) { x /= r; y = SPRING + (y - SPRING) / r; } }
  const d = (x - across) * s - (y - up) * here.bank; p.x -= here.dz * d; p.z += here.dx * d; p.y += y - up + d * here.bank; return p;
}

// Puts the camera `far` behind a point, in a tunnel only as far as the walls allow. It always stays on its line through the point, so the
// picture never swings round; where a wall is close it climbs over the car instead of closing right up to it.
const WALK = 2.2; // m/s
const LEAST = 3.6, STEEP = 1.2, w = { x: 0, y: 0, z: 0 };
export function boom(at, yaw, pitch, far, car, world, out) {
  const spot = (p, l) => { w.x = out.x = at.x + Math.sin(yaw) * l * Math.cos(p); w.y = out.y = at.y + Math.sin(p) * l; w.z = out.z = at.z + Math.cos(yaw) * l * Math.cos(p); return w; };
  const free = (p, l) => { spot(p, l); inTube(w, car, world); return Math.hypot(w.x - out.x, w.y - out.y, w.z - out.z) < .02; };
  const reach = p => { for (let l = .5; l < far; l += .5) if (!free(p, l)) { let a = l - .5, b = l; for (let i = 0; i < 6; i++) { const m = (a + b) / 2; if (free(p, m)) a = m; else b = m; } return a; } return free(p, far) ? far : far - .25; };
  let p = pitch, l = reach(p); const need = Math.min(far, LEAST);
  if (l < need) { // climb until there is room, or to the angle with the most
    let best = l, top = p; for (let q = p + .1; q <= STEEP; q += .1) { const n = reach(q); if (n >= need) { let a = q - .1, b = q; for (let i = 0; i < 5; i++) { const m = (a + b) / 2; if (reach(m) >= need) b = m; else a = m; } best = need; top = b; break; } if (n > best) { best = n; top = q; } } l = Math.min(best, reach(top)); p = top;
  }
  spot(p, l); return { pitch: p, length: l };
}

export class CameraRig {
  constructor(camera) { this.camera = camera; this.view = 0; this.yaw = 0; this.pull = 0; this.lookX = 0; this.lookY = 0; this.y = 0; this.shake = 0; this.fresh = true; this.glance = false; this.lean = 0; }
  get name() { return VIEWS[this.view]; }
  next() { this.glance = false; this.view = (this.view + 1) % VIEWS.length; this.fresh = true; }

  // Whether a view turned with the mouse stays where it is. From the seat it waits, so that there is time to reach a button there: for as long as one is pointed at, and for 2.5 seconds after the mouse was last moved.
  // On the move the road matters more: it goes back sooner, and at once when the car is steered. Once it has started back, only the mouse stops it. `aim`: a button is under the pointer; `busy`: one is held down.
  stays(now, speed, { mouse, state }) {
    const turned = now - mouse.at, still = now - Math.max(mouse.at, mouse.moved ?? -1e9), steer = state?.steer ?? 0; if (mouse.held || turned < 100) this.steerWas = steer; if (mouse.held || this.busy && this.name === 'cockpit') { this.going = false; return true; }
    if (this.name !== 'cockpit') return turned < 600; const slow = speed < WALK, hard = Math.abs(steer - (this.steerWas ?? steer)) > .3; if (still < 100 && !hard) this.going = false;
    if (this.going || hard || !(slow ? this.aim || still < 2500 : still < (this.aim ? 1200 : 600))) this.going = true; return !this.going;
  }

  update(dt, car, body, input, set, world) {
    const cam = this.camera, name = this.name, ease = r => 1 - Math.exp(-r * dt);
    const speed = car.vel.length(), recent = this.stays(performance.now(), speed, input); // stays wherever it is put for as long as the button is down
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
    this.near = name === 'hood' ? .3 * Math.min(1, .74 / Math.tan(fov * Math.PI / 360)) * (1 - .66 * Math.min(1, Math.abs(lx) * 3 + Math.max(0, ly) * 4 + (input.back ? 1 : 0))) : .3; // over the hood nothing closer than this is drawn: less when looking aside or down, so the car never shows a cut edge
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
      // Walls push the camera in at once, and it eases back out when they are gone.
      const room = boom(target, a, pitch, d, body.position, world, cam.position); if (this.fresh) { this.rise = 0; this.far = d; }
      const rise = room.pitch - pitch, near = room.length < this.far || rise > this.rise; this.far += (room.length - this.far) * ease(near ? 16 : 3.5); this.rise += (rise - this.rise) * ease(near ? 16 : 3.5); if (Math.abs(this.far - d) < .01) this.far = d;
      boom(target, a, pitch + this.rise, Math.min(d, this.far), body.position, world, cam.position);
      cam.position.y = Math.max(cam.position.y, world.sample(cam.position.x, cam.position.z).h + .4); cam.up.copy(Y); cam.lookAt(target);
    } else if (input.back) { // looking back from the seat or the hood: straight out from the tail, not at the inside of the car
      const s = car.spec; v.set(0, s.height * .72 - s.cgHeight - s.drop, s.wheelbase * (s.frontWeight - .5) + s.length / 2 + .3).applyQuaternion(body.quaternion); cam.position.copy(body.position).add(v);
      cam.quaternion.copy(body.quaternion).multiply(q.setFromAxisAngle(Y, Math.PI - lx)).multiply(q.setFromAxisAngle(v.set(1, 0, 0), -ly - .06));
    } else {
      const e = car.spec.eye;
      if (name === 'cockpit') seatOf(car.spec, set, v); else if (car.spec.hood) v.fromArray(car.spec.hood); else v.set(0, car.spec.height * .86, -.75);
      v.y -= car.spec.cgHeight + car.spec.drop; v.applyQuaternion(body.quaternion);
      cam.position.copy(body.position).add(v);
      cam.quaternion.copy(body.quaternion)
        .multiply(q.setFromAxisAngle(Y, -lx + (input.back ? Math.PI : 0) + (name === 'cockpit' ? car.beta * -.35 : 0)))
        .multiply(q.setFromAxisAngle(v.set(1, 0, 0), -ly - (name === 'cockpit' ? GAZE : .03)));
    }
    // Leaning over to read the touchscreen; `panel` is its middle and the direction it faces, in the world.
    this.lean += ((this.glance && name === 'cockpit' && this.panel ? 1 : 0) - this.lean) * ease(7); if (name !== 'cockpit' || input.back) this.lean = 0;
    if (this.lean > .002 && this.panel) { const { at, out, up, wide, high } = this.panel, k = this.lean, far = Math.max(wide * .56 / Math.min(cam.aspect, 2), high * .56) / Math.tan(cam.fov * Math.PI / 360); target.copy(at).addScaledVector(out, far); cam.up.copy(up); m.lookAt(target, at, up); cam.position.lerp(target, k); cam.quaternion.slerp(q.setFromRotationMatrix(m), k); cam.up.copy(Y); }
    const s = (this.shake * .05 + Math.max(0, speed - 45) * .00012) * set.shake;
    if (s) cam.position.add(v.set(Math.random() - .5, Math.random() - .5, Math.random() - .5).multiplyScalar(s));
    this.fresh = false;
  }
}
