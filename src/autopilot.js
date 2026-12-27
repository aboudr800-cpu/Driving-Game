// Keeps the car in its lane while its driver is in the menu of a shared game, where the road does not wait.

const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
export class Autopilot {
  constructor(world) { this.world = world; this.state = { steer: 0, throttle: 0, brake: 0, handbrake: false }; this.on = false; }
  // Call when the menu opens: a parked car stays parked, a moving one keeps going.
  begin(car) { const q = this.world.road(car.pos.x, car.pos.z, _q), lat = Math.abs(q.lat), lanes = lat < Infinity ? this.world.lanes(q.i) : [0]; this.on = true; this.park = !(car.speed > 4) || lat > lanes.at(-1) + 3; this.lat = lanes.reduce((a, b) => Math.abs(b - lat) < Math.abs(a - lat) ? b : a); this.want = clamp(car.speed, 18, 29); this.look = 0; }
  drive(car, traffic, remotes = [], dt) {
    const s = this.state, w = this.world, q = w.road(car.pos.x, car.pos.z, _q); if (this.park || q.lat === Infinity) { s.steer = s.throttle = 0; s.brake = car.speed > .6 ? .6 : 0; s.handbrake = car.vel.length() < 1; return s; }
    s.handbrake = false; const side = q.lat < 0 ? -1 : 1, v = Math.max(0, car.speed), ahead = Math.round((8 + v * .7) / 5), i = w.step(q.i, ahead * side), p = w.pts[i], d = w.dir[i], x = p.x - d.z * this.lat * side - car.pos.x, z = p.z + d.x * this.lat * side - car.pos.z;
    const f = car.fwd, r = car.right, angle = Math.atan2(x * r.x + z * r.z, x * f.x + z * f.z); s.steer = clamp(angle * (5 - Math.min(3, v / 14)), -1, 1);
    // Slow down for whoever is in front.
    if ((this.look -= dt) <= 0) { this.look = .1; this.room = 200; this.lead = 40; for (const c of [...traffic.list, ...remotes]) { const cx = (c.pos ?? c).x - car.pos.x, cz = (c.pos ?? c).z - car.pos.z, on = cx * f.x + cz * f.z, by = Math.abs(cx * r.x + cz * r.z); if (on > 0 && by < 1.9 && on < this.room) { this.room = on - ((c.length ?? c.spec?.length ?? 4.5) + car.spec.length) / 2; this.lead = c.v ?? c.speed ?? 0; } } }
    const want = Math.min(this.want, traffic.limit ? traffic.limit({ s: traffic.along(q), side }) * .95 : 99), end = w.roads && !w.roads[w.of[q.i]].loop && w.step(q.i, 12 * side) === w.step(q.i, 13 * side); if (end) { s.throttle = 0; s.brake = v > .5 ? .7 : 0; s.handbrake = v < 1; return s; } // where a mountain road ends, wait for the driver
    const safe = this.room < 160 ? Math.min(want, this.lead + (this.room - 6 - v * .9) * .35) : want, push = clamp((safe - v) * .35, -1, .8); s.throttle = Math.max(0, push); s.brake = push < -.12 ? -push : 0; if (safe < 1 && v < 1) { s.throttle = 0; s.brake = 0; s.handbrake = true; } return s;
  }
}
const _q = {};
