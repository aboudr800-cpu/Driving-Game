// Car physics: a rigid body on four sprung wheels with a slip-based tyre model,
// an engine and gearbox, and GTA-style driving assists on top.
// Car space: +X right, +Y up, -Z forward. Fixed time step.
import { carHull } from './shapes.js';
import { PLAIN, tyreCurve } from './tires.js';
import { LANES, MEDIAN, noise, RAIL } from './world.js';
import { Matrix4, Quaternion, Vector3 } from 'three';

export const STEP = 1 / 240;
const G = 9.81, clamp = (x, a, b) => Math.max(a, Math.min(b, x));
const DONUT_GRIP = .08; // how much of their hold spinning rear tyres lose
const PEAK_LONG = .11, PEAK_LAT = .15;
const SHARP = .125; // with a real steering wheel the tyres answer sooner, turn-in is quicker and moving weight costs grip. On a controller the cars keep the feel their drifts were tuned for.
const ROLL = .45; // metres a tyre rolls before it pushes sideways with nearly all it has
const TRAIL = .036, CASTER = .013, SCRUB = .012; // metres: how far behind the steering axis the side force acts (the tyre's own share shrinks as it slides), and how far beside it the tyre stands
const mix = (a, b, t) => a + (b - a) * t;
const SLOW = 3; // m/s: below this, slip is damped so a parked car stays still

export const DEFAULT_TUNE = { grip: 1, drift: 1, steering: 1, stiffness: 1, power: 1, realism: .5, snap: .4 };

export { tyreCurve }; // how a tyre's hold grows and falls with its slip: see tires.js

// The small bumps of a real road, in metres: far too low to see, but a wheel's rim passes them on. Longer than a metre, so that no step jumps over one at any speed.
const bumps = (x, z) => (noise(x / 1.3, z / 1.3) - .5) * .003 + (noise(x / 2.9 + 31, z / 2.9) - .5) * .008 + (noise(x / 8.3, z / 8.3 + 17) - .5) * .016;
const lane = (w, i) => { const l = w.lanes?.(i) ?? LANES; return l[1] ?? l[0]; };
export class Vehicle {
  constructor(spec, world, tune = { ...DEFAULT_TUNE }) {
    this.world = world; this.tune = tune;
    this.pos = new Vector3(); this.quat = new Quaternion();
    this.prevPos = new Vector3(); this.prevQuat = new Quaternion();
    this.vel = new Vector3(); this.ang = new Vector3();
    this.right = new Vector3(); this.up = new Vector3(); this.fwd = new Vector3();
    this.force = new Vector3(); this.torque = new Vector3();
    this.manual = false; this.assists = true; this.window = 0; this.bangs = []; // window: 0 shut to 1 open. bangs: exhaust pops waiting to be shown as flames
    this.setSpec(spec);
    this.place(world.spawn());
  }

  setSpec(s) {
    this.build(s);
    this.taps = 0; this.tapWay = 1; this.chosen = 0; // clicks of the shift paddles, the last one's way, and how long an automatic still keeps the gear they chose
    this.gear = 1; this.rpm = s.idle; this.shift = 0; this.sinceShift = 1; this.steer = this.turning = this.asked = this.asking = 0; this.throttle = 0; this.pedal = 0;
    this.demand = 0; this.lastGas = 0; this.sport = 0; this.blip = 0; this.pedalMoving = 0;
    this.drifting = 0; this.beta = 0; this.hit = 0; this.clutch = 0; this.donut = 0; this.donutTo = 0; this.ring = 0; this.revs = .3; this.tc = 1; this.slideSound = 0; this.grounded = 4; this.column = 0; this.air = 1; this.abs = 0;
  }
  // Other wheels, another ride height or a body kit on the car as it stands or drives: it keeps its place, its speed and its gear, and its wheels go on turning. Only its weight hangs a little higher or lower than before.
  refit(s) {
    const was = this.wheels, up = s.cgHeight - this.spec.cgHeight; this.build(s); this.wheels = was.map((w, i) => { const { tire, radius, x, z } = this.wheels[i]; return Object.assign(w, { omega: w.omega * w.radius / radius, tire, radius, x, z, prevComp: null }); });
    _f.set(0, up, 0).applyQuaternion(this.quat); this.pos.add(_f); this.prevPos.add(_f);
  }
  // What follows from the car's data alone.
  build(s) {
    this.spec = s;
    const front = -s.wheelbase * (1 - s.frontWeight), rear = s.wheelbase * s.frontWeight, [x, y] = (s.tracks ?? [s.track, s.track]).map(t => t / 2), [tf, tr] = s.tires ?? [PLAIN, PLAIN]; // what is on each axle, next to what the car came with: see tires.js
    this.wheels = [[-x, front], [x, front], [-y, rear], [y, rear]].map(([wx, wz], i) => ({
      tire: i < 2 ? tf : tr, radius: s.wheelRadius * (i < 2 ? tf : tr).size,
      x: wx, z: wz, front: i < 2, load: 0, omega: 0, spin: 0, steer: 0, comp: 0, prevComp: 0,
      drop: 0, prevDrop: 0, prevSteer: 0, slip: 0, slide: 0, grounded: false, paved: true, contact: new Vector3(), normal: new Vector3(0, 1, 0),
    }));
    this.driven = s.wheelRadius * (tr.size + (tf.size - tr.size) * s.frontDrive); this.loose = tr.grab + (tf.grab - tr.grab) * s.frontDrive; this.scrub = SCRUB + (s.scrub ?? 0);
    const m = s.mass / 12, { length: l, width: w, height: h } = s;
    this.inertia = new Vector3(m * (h * h + l * l), m * (w * w + l * l) * 1.1, m * (w * w + h * h) * 1.3);
    this.lazy = this.inertia.y; this.keen = Math.min(this.lazy, s.mass * s.wheelbase ** 2 * s.frontWeight * (1 - s.frontWeight) * (s.swing ?? 1.2)); // about the upright axis: on a controller, and with a steering wheel
    // Braking moves weight onto the front wheels, so they get the bigger share of the brakes: as much as lets them lock just before the rear ones do.
    { const z = 1.05 * s.grip * (tf.long + tr.long) / 2, f = s.frontWeight + z * s.cgHeight / s.wheelbase, r = (1 - f) * s.rearGrip * (tr.long / tf.long); this.bias = clamp(f / (f + r) + .02, .55, .82); }
    this.travel = .2; this.dive = clamp(((s.nose ?? .1) - s.drop) * .32 - .006, .004, .04); this.squat = .07 - s.drop * .5;
  }

  place({ x, z, yaw }, settled = false) { // settled: right on its wheels, for a car that is only looked at and so has no time to drop onto its springs
    this.pos.set(x, this.world.sample(x, z).h + this.spec.cgHeight + (settled ? 0 : .03), z);
    const n = this.world.normal(x, z, new Vector3());
    this.quat.setFromUnitVectors(new Vector3(0, 1, 0), n).multiply(new Quaternion().setFromAxisAngle(new Vector3(0, 1, 0), yaw));
    this.vel.set(0, 0, 0); this.ang.set(0, 0, 0);
    this.prevPos.copy(this.pos); this.prevQuat.copy(this.quat);
    for (const w of this.wheels) { w.omega = 0; w.prevComp = null; w.sy = 0; } this.column = 0; this.air = 1;
    this.gear = 1; this.chosen = 0; this.drifting = 0; this.held = 0; this.righting = this.tipped = 0; this.landing = this.aloft = 0; this.thrown = this.leant = this.flung = this.leaned = this.lifted = 0; this.crossed = 9; this.wasOut = 0; this.bend = 9; this.wasVx = this.wasVz = undefined; this.shift = 0; this.donut = this.burnout = this.neutral = 0; this.revs = .3;
  }

  // Already moving at `v`, along the slope of the road: a level push would drive it into a climb or launch it off a descent.
  // The wheels start settled on the ground, so it neither drops nor hops.
  launch(p, v) {
    this.place(p); this.vel.set(0, 0, -v).applyQuaternion(this.quat); this.pos.y -= .03; this.prevPos.copy(this.pos); for (const w of this.wheels) w.omega = v / w.radius;
    if (v > 3 && !this.manual) while (this.gear < this.spec.gears.length && this.wheelRpm() > this.spec.redline * .55) this.gear++;
  }

  // Put the car back upright on the nearest bit of road.
  reset() {
    const q = this.world.road(this.pos.x, this.pos.z);
    this.place(q.lat === Infinity ? this.world.spawn() : this.world.spawn(q.i, (q.lat < 0 ? -1 : 1) * lane(this.world, q.i)));
  }

  get speed() { return -(this.vel.x * -this.fwd.x + this.vel.y * -this.fwd.y + this.vel.z * -this.fwd.z); }
  ratio(g = this.gear) { return g < 0 ? -this.spec.reverse * this.spec.final : this.spec.gears[g - 1] * this.spec.final; }

  // In an automatic it is a request, as in a real car: it takes the gear if the engine allows it, keeps it a while, and then goes back to choosing by itself.
  shiftBy(d) {
    this.taps++; this.tapWay = d;
    if (!this.manual) { const g = this.gear + d; if (this.gear < 1 || g < 1 || g > this.spec.gears.length || this.shift > 0 || d > 0 && this.wheelRpm(g) < this.spec.idle * 1.15) return; this.shiftTo(g); if (this.gear === g) this.chosen = 6; return; }
    let g = this.gear + d;
    if (g === 0) g += Math.sign(d); // reverse sits directly below first
    if (g < -1 || g > this.spec.gears.length) return;
    this.shiftTo(g, true);
  }

  // `forced` is the driver's own choice: any forward gear, at any speed, even one that overrevs the engine. Only reverse waits until the car has nearly stopped.
  shiftTo(g, forced = false) {
    if (g < 0 && this.speed > 2 || !forced && this.gear < 0 && this.speed < -2) return;
    if (!forced && g > 0 && g < this.gear && this.wheelRpm(g) > this.spec.redline * 1.03) return; // protects the engine
    if (g > 0 && g < this.gear) this.blip = 1;
    this.flare = g < 0 || this.gear < 0 ? 0 : Math.sign(this.gear - g); this.rose = this.gear > 0 && g > this.gear; this.gear = g; this.shift = this.spec.shiftTime; this.sinceShift = 0;
  }

  axleOmega() {
    const [a, b, c, d] = this.wheels, f = this.spec.frontDrive;
    return (a.omega + b.omega) / 2 * f + (c.omega + d.omega) / 2 * (1 - f);
  }
  wheelRpm(g = this.gear) { return this.axleOmega() * this.ratio(g) * 60 / (2 * Math.PI); }

  engineTorque(rpm) {
    const c = this.spec.curve;
    if (rpm <= c[0][0]) return c[0][1] * this.spec.torque;
    for (let i = 1; i < c.length; i++) if (rpm <= c[i][0]) {
      const [r0, t0] = c[i - 1], [r1, t1] = c[i];
      return (t0 + (t1 - t0) * (rpm - r0) / (r1 - r0)) * this.spec.torque;
    }
    return c.at(-1)[1] * this.spec.torque;
  }

  apply(f, at) {
    this.force.add(f);
    this.torque.add(_t.subVectors(at, this.pos).cross(f));
  }

  // input: { steer -1..1 (right positive), throttle 0..1, brake 0..1, handbrake bool }
  step(input, dt = STEP) {
    const s = this.spec, { tune } = this;
    this.prevPos.copy(this.pos); this.prevQuat.copy(this.quat);
    for (const w of this.wheels) { w.prevDrop = w.drop; w.prevSteer = w.steer; } this.wasFacing = this.facing ?? 0;
    _m.makeRotationFromQuaternion(this.quat).extractBasis(this.right, this.up, this.fwd); this.fwd.negate();
    const vF = this.vel.dot(this.fwd), vR = this.vel.dot(this.right), v = this.vel.length();
    const yawRate = this.ang.dot(this.up); // positive turns left
    this.beta = v > 3 && (vF > 0 || this.gear > 0) ? Math.atan2(vR, vF) : 0; // past a right angle too, so a spin is still a slide
    // How far the tail itself slides. In the middle of the car even a clean tight turn looks like a slide of 15 degrees, because the front is led round and the back only follows.
    this.tail = v > 1.5 && (vF > 0 || this.gear > 0) ? Math.atan2(vR + yawRate * this.wheels[2].z, Math.max(vF, vF < 0 ? vF : 1.5)) * Math.min(1, (v - 1.5) / 2) : 0;
    this.force.set(0, -s.mass * G, 0); this.torque.set(0, 0, 0);

    // Pedals. In automatic, brake doubles as reverse once stopped.
    let gas = input.throttle, brake = input.brake;
    if (!this.manual) {
      if (this.gear > 0 && brake > .1 && gas < .1 && vF < .6) { this.gear = -1; this.sinceShift = 0; }
      else if (this.gear < 0 && gas > .1 && vF > -.6) { this.gear = 1; this.sinceShift = 0; }
      if (this.gear < 0) [gas, brake] = [brake, gas];
    }
    const hand = input.handbrake, pull = input.pull ?? (hand ? 1 : 0); // a real handbrake can be pulled a little
    // A real steering wheel turns the front wheels itself: `aid` says how much the game may still help. Its clutch pedal and H-shifter count here too.
    const held = input.wheel, peak = held ? SHARP : PEAK_LAT; this.inertia.y = held ? this.keen : this.lazy; const aid = held ? held.catch : 1, tcs = held?.tc ?? 1, abs = held?.abs ?? 1; let foot = input.clutch ?? 0;
    if (this.manual && input.gate != null) { if (input.gate && input.gate !== this.gear && input.gate <= s.gears.length && !this.shift && (!held?.strict || foot > .5)) this.shiftTo(input.gate, true); if (input.gate !== this.gear) foot = 1; } // between two gears nothing is driven
    // Burnout: both pedals held right down with the car standing. The front brakes hold it while the rear tyres spin and smoke.
    const both = this.assists && gas > .6 && brake > .6 && !hand && this.gear > 0 && v < 7;
    this.burnout = both ? Math.min(1, (this.burnout ?? 0) + dt * 25) : Math.max(0, (this.burnout ?? 0) - dt * 8); const burn = this.burnout; if (burn && this.gear > 1 && !this.manual) this.gear = 1;
    if (gas < .02 && brake < .02 && v < .5) brake = v < .06 ? 1 : .3 * (1 - v); // hold on hills

    // Drift state: starts from the handbrake or a big slide, ends once the car is straight again.
    const ab = Math.abs(this.beta), out = Math.abs(this.tail);
    // A flick: the wheel held right over to one side, thrown right across to the other with the foot off the gas, and hard back on the gas while it is still there. The weight that swings over breaks the rear tyres loose.
    // All of it has to be meant: somebody who swerves through the traffic, or a computer at the wheel, never asks for this.
    const over = Math.abs(input.steer) > .9 ? Math.sign(input.steer) : 0; this.thrown = Math.max(0, (this.thrown ?? 0) - dt); this.crossed = (this.crossed ?? 9) + dt;
    if (over && over === this.leant) this.leaned += dt; else if (over) { this.flung = over === -this.leant && this.leaned > .25 && this.crossed < .3 ? over : 0; this.leant = over; this.leaned = 0; this.lifted = 0; } if (over) this.crossed = 0; else if (this.crossed > .3) this.leant = this.flung = 0;
    if (gas < .1) this.lifted = (this.lifted ?? 0) + dt; if (this.flung && this.leaned > .6) this.flung = 0;
    if (this.flung && over === this.flung && gas > .8 && this.lifted > .15) { this.flung = 0; if (this.assists && !input.wheel && !hand && v > 13 && v < 50 && this.drifting < .3) this.thrown = .9; }
    if (this.assists && v > 6 && (hand && Math.abs(input.steer) > .2 || Math.min(ab, out) > .24 && gas > .3)) this.drifting = Math.min(1, this.drifting + dt * 6);
    else if (this.thrown > 0 && gas > .5 && v > 6) this.drifting = Math.min(1, this.drifting + dt * 6);
    else if (ab < .1 || gas < .1 && !hand || v < 5) this.drifting = Math.max(0, this.drifting - dt * 2.5);
    // Donuts: a good push of gas with the wheel well turned, slow and in a low gear, breaks the rear tyres loose and swings the
    // car round its nose. From there the pedal sets how fast the rear wheels spin, and with that how fast and how wide the car
    // goes round. A short lift is forgiven; staying off the gas, braking or straightening the wheel lets the tyres bite again.
    const lock = Math.sign(input.steer), low = this.gear === 1 || this.gear === 2;
    this.floored = gas > .85 && Math.abs(input.steer) > .85 && brake < .1 ? (this.floored ?? 0) + dt : 0; // held right down on full lock while rolling: that is asking for one too
    const spinning = this.assists && !hand && low && brake < .1 && gas > (this.donut ? .12 : .5) && Math.abs(input.steer) > (this.donut ? .14 : .5) && (this.donut ? v < 18 && lock === this.donutTo : v < (ab > .35 ? 14 : this.floored > .15 ? 14 : 6)) && (!held || held.donuts); // a slide that has come right round carries on as a donut
    if (spinning) { this.donutTo = lock; this.donut = Math.min(1, this.donut + dt * 1.3); this.revs += (gas - this.revs) * Math.min(1, dt * 6); } else { this.donut = Math.max(0, this.donut - dt * (brake > .1 ? 4 : 1.8)); if (!this.donut) this.revs = .3; }
    // How far the wheel is turned sets the size of the circle: full lock spins the car almost on the spot, easing off opens it up into a wide ring.
    const lazy = clamp((.88 - Math.abs(input.steer)) / .6, 0, 1); this.ring = this.donut ? this.ring + (lazy - this.ring) * Math.min(1, dt * 2.5) : 0;
    // How hard the car's way really bends towards the inside of its slide. Against a barrier it does not bend at all, and then no slide is held: it would only grind the car to a stop and swing it round.
    const curls = -Math.sign(this.beta) * ((this.vel.z - (this.wasVz ?? this.vel.z)) * this.vel.x - (this.vel.x - (this.wasVx ?? this.vel.x)) * this.vel.z) / Math.max(v, 1) / dt; this.wasVx = this.vel.x; this.wasVz = this.vel.z;
    this.bend = this.drifting > 0 ? this.bend + (clamp(curls, -20, 20) - this.bend) * Math.min(1, dt * 4) : 9;
    const donut = this.donut, ring = this.ring; if (donut) this.drifting = Math.max(this.drifting, donut);
    const drift = this.drifting, real = tune.realism; // 0 arcade, 1 realistic

    // Steering: less lock at speed, plus automatic counter-steer towards where the car is moving.
    const mu = s.grip * tune.grip * (this.world.slick ?? 1) * mix(1, .82, real), wet = clamp((1 - (this.world.slick ?? 1)) / .2, 0, 1.5), [ahead, behind] = [this.wheels[0].tire, this.wheels[2].tire].map(t => t.lat * t.outer * t.even * (1 - t.wet * wet)); // what each axle holds in a corner now, next to the car's own tyres: rain takes the most from those without grooves
    const rounds = clamp(this.bend / (mu * G) * 5 - .5, 0, 1); // 1 in a slide that really goes round, 0 against a barrier
    const limit = mix(s.steerLock, clamp(Math.atan(s.wheelbase * (mu * ahead) * G * 1.05 / Math.max(v * v, 1)) + peak * this.wheels[0].tire.slip * mix(1.15, 1.5, real), 0, s.steerLock), held ? held.help : 1);
    // A real steering wheel is never argued with: what steers into the slide there is the pull of the front tyres on the rim.
    const counter = this.assists && (!held || donut) ? this.beta * (mix(.45, .25, real) + .4 * drift) * tune.drift * (1 - donut) * (held ? 0 : 1) + this.beta * 1.15 * donut : 0; // in a donut the front wheels follow the slide, so they do not drag the car to a stop
    // Letting go of the wheel in a slide must not throw the car straight: with the gas on, the lock it was held at bleeds away over a moment instead of
    // vanishing. Steering further in, or across to the other side, counts at once. How long it takes goes by the player's snap-back setting.
    const { snap } = tune, asks = input.steer, hangs = this.assists && !held && !donut && gas > .2 && ab > .12 ? Math.min(1, drift * 2) : 0;
    this.held = hangs && asks * this.held >= 0 && Math.abs(asks) < Math.abs(this.held) ? Math.sign(this.held) * Math.max(Math.abs(asks), Math.abs(this.held) - dt * mix(12, .22 + 1.6 * snap ** 1.5, hangs)) : asks; const wheel = this.held;
    const target = clamp(wheel * limit * (1 - donut * Math.min(1, ab / .5)) + counter, -s.steerLock * 1.15, s.steerLock * 1.15);
    // The front wheels get going gently, turn at a hand's pace and ease into place, instead of setting off and stopping dead. In a slide they are quicker, to catch it.
    const pace = mix(1, 1.6, drift) * tune.steering, flow = (at, to, speed, most) => { const go = speed + (clamp((to - at) * 13 * pace, -most, most) - speed) * (1 - Math.exp(-dt * 48 * pace)); return [at + go * dt, go]; };
    if (held) { this.steer += clamp(target - this.steer, -14 * dt, 14 * dt); this.turning = 0; } else [this.steer, this.turning] = flow(this.steer, target, this.turning ?? 0, (mix(3.4, 2, real) + 3 * drift) * tune.steering);
    // What is seen of it. The game steers into a slide by itself, but the wheel in the car and the front tyres are shown the way the player steers. Only with the
    // stick let go do they follow the slide. A real steering wheel is always shown exactly as it is held.
    if (held) { this.asked = asks; this.asking = 0; } else [this.asked, this.asking] = flow(this.asked ?? 0, asks, this.asking ?? 0, 5 * tune.steering); const own = held ? 1 : clamp(Math.abs(this.asked) * 6, 0, 1) * clamp(Math.max(drift, (ab - .06) * 8), 0, 1); this.owned = held ? 1 : (this.owned ?? 0) + (own - (this.owned ?? 0)) * Math.min(1, dt * 14);
    this.facing = mix(this.steer, this.asked * s.steerLock * (held ? 1 : .75), this.owned); if (own > .9 && this.facing * this.asked < 0) this.facing = 0;

    // Suspension.
    const k = s.mass * (2 * Math.PI * s.ride) ** 2 / 4 * tune.stiffness, damp = 2 * .42 * Math.sqrt(k * s.mass / 4);
    const down = s.downforce * v * v;
    // Coming down from the air the dampers firm right up on the way back out, so the springs give the landing back slowly instead of throwing the car up again.
    this.aloft = this.grounded === 0 ? (this.aloft ?? 0) + dt : 0; if (this.aloft > .08) this.landing = 1; else if (this.grounded > 1) this.landing = Math.max(0, (this.landing ?? 0) - dt / 1.1); const firm = Math.min(1, (this.landing ?? 0) * 2);
    let grounded = 0;
    for (const w of this.wheels) {
      _p.copy(this.pos).addScaledVector(this.right, w.x).addScaledVector(this.fwd, -w.z);
      const g = this.world.sample(_p.x, _p.z, _s);
      this.world.normal(_p.x, _p.z, w.normal);
      const slope = Math.max(.2, this.up.dot(w.normal));
      if (held && w.bumpy !== false) g.h += (w.bump = bumps(_p.x, _p.z) * (g.paved ? 1 : 2.2) * w.tire.harsh); const height = (_p.y - g.h) * w.normal.y / slope;
      const sag = G / (2 * Math.PI * s.ride) ** 2 / tune.stiffness;
      w.paved = g.paved;
      w.comp = s.cgHeight + sag - height; // height is measured from the centre of mass
      w.grounded = w.comp > 0 && this.up.y > .1;
      if (w.prevComp === null) w.prevComp = w.comp;
      const cd = (w.comp - w.prevComp) / dt; w.prevComp = w.comp;
      w.load = 0; w.jolt = w.side = w.skid = 0; // what a steering wheel feels
      w.drop = clamp(w.comp - sag, -.12, .14);
      if (!w.grounded) continue;
      grounded++; w.jolt = clamp(cd, -4, 4);
      const bump = Math.max(0, w.comp - this.travel) * k * (cd < 0 ? 1.2 : 5); // bump stop: soft rubber, which swallows most of what it takes
      const low = Math.max(0, w.comp - sag - (w.front ? this.dive : this.squat)) * k * 6 * (cd < 0 ? 1 - .75 * firm : 1); // a second, firmer spring stops the nose before it reaches the road, and the tail when a wing presses on it
      w.load = Math.max(0, k * w.comp + bump + low + damp * clamp(cd, -4, 4) * (cd > 0 ? .8 + .5 * firm : 1.1 + 2.4 * firm));
      w.contact.copy(_p).addScaledVector(this.up, -height);
    }
    for (let i = 0; i < 4; i += 2) { // anti-roll bars
      const a = this.wheels[i], b = this.wheels[i + 1];
      if (!a.grounded || !b.grounded) continue;
      const t = clamp((a.comp - b.comp) * k * .4, -a.load, b.load);
      a.load = Math.max(0, a.load + t); b.load = Math.max(0, b.load - t);
    }
    this.grounded = grounded;
    // As the nose gets light under power, the rear axle's links push the tail up instead of letting it squat, so the front wheels stay on the road at launch.
    const keep = .95 * clamp(1.25 - (this.wheels[0].load + this.wheels[1].load) / (s.mass * G) * 5, 0, 1);

    // Engine and gearbox.
    this.sinceShift += dt; this.shift = Math.max(0, this.shift - dt);
    const ratio = this.ratio(), wheelRpm = Math.max(0, this.wheelRpm());
    const launch = s.idle + gas * (s.redline * .42 - s.idle); // clutch slip when pulling away
    // The handbrake locks the driven wheels, so the clutch is dipped: the engine keeps nearly the revs it had and sags a little,
    // rather than dying to idle with the wheels. It eases back in as they spin up again.
    this.clutch = hand && v > 2 ? 1 : Math.max(0, this.clutch - dt * 3.5);
    const rolling = this.clutch > 0 && this.gear > 0 ? Math.min(s.redline * .97, v / this.driven * ratio * 60 / (2 * Math.PI) * .88) * Math.min(1, this.clutch * 2) : 0;
    // Standing on the handbrake the clutch is right in: the car stays put and the pedal revs the engine freely, up to its limiter. Letting go drops the clutch.
    const parked = hand && v < (this.neutral ? 2.5 : 1.2); const open = parked || foot > .55; this.neutral = open ? 1 : Math.max(0, (this.neutral ?? 0) - dt * 2.5); if (foot > .55) this.pushed = 1; else if (!this.neutral) this.pushed = 0;
    const free = Math.max(wheelRpm, rolling, Math.abs(this.gear) === 1 ? launch : s.idle);
    // Changing gear, the revs swing past the new speed before they settle: a stab upwards on the way down the gears, a dip on the way up.
    const swing = this.sinceShift < .42 && v > 3 ? 1 + (this.flare > 0 ? .13 : -.1) * Math.abs(this.flare ?? 0) * Math.sin(Math.PI * this.sinceShift / .42) : 1, most = s.redline * (this.manual && wheelRpm > s.redline * 1.03 ? 1.16 : 1.02);
    if (open) { this.limiter = this.rpm > s.redline * .985 ? .06 : Math.max(0, (this.limiter ?? 0) - dt); const to = this.limiter ? s.idle : s.idle + gas ** .8 * (s.redline * 1.04 - s.idle); this.rpm = Math.max(s.idle * .97, this.rpm + (to - this.rpm) * Math.min(1, dt * (to > this.rpm ? 5.5 : this.limiter ? 1.6 : 2.6))); }
    else this.rpm += (Math.min(Math.max(s.idle, free * swing), most) - this.rpm) * Math.min(1, dt * mix(this.sinceShift < .3 ? 16 : 28, 5, this.neutral));
    let cut = this.shift > 0 || wheelRpm > s.redline && !open || open && this.limiter ? 0 : 1;
    let slipMax = 0;
    for (const w of this.wheels) if (!w.front || s.frontDrive) slipMax = Math.max(slipMax, w.slipLong ?? 0);
    if (this.assists) { // traction control, relaxed while drifting
      const allowed = PEAK_LONG * this.loose * (1.8 + 2.7 * drift * tune.drift);
      this.tc = clamp(1 - (slipMax - allowed) / (PEAK_LONG * this.loose * (2 + 3 * drift)), .12, 1);
      // Going sideways the tyres hardly roll, so any wheelspin looks endless and would shut the engine down in the middle of a slide.
      // There it goes by how much faster than the car itself the wheels turn: the pedal keeps them spinning, and the car keeps its power.
      if (drift) { const keep = Math.max(allowed * v, 3 + 3 * gas); this.tc = mix(this.tc, clamp((v + keep + 2 - wheelRpm / ratio * Math.PI / 30 * this.driven) / 2, .12, 1), drift); }
      // Spinning tyres take little torque to keep going, so a pedal alone would run to the limiter. Here it asks for a wheel speed.
      if (donut) this.tc = mix(this.tc, clamp((s.redline * (.3 + .6 * this.revs) - wheelRpm) / (s.redline * .09), 0, 1) / Math.max(gas, .3), donut);
      // Slow, with a real steering wheel well turned and the pedal right down, the driver is asking for the tail to come round: it gets the power, as in the sport setting of a real car.
      const play = held && !donut ? clamp((Math.abs(asks) - .2) / .3, 0, 1) * clamp((gas - .55) / .3, 0, 1) * clamp((20 - v) / 8, 0, 1) : 0; if (play) this.tc = mix(this.tc, 1, play);
      if (tcs < 1 && !donut) this.tc = mix(1, this.tc, tcs);
    } else this.tc = 1;
    if (burn) this.tc = mix(this.tc, clamp((s.redline * (.25 + .6 * gas) - wheelRpm) / (s.redline * .09), 0, 1), burn);
    this.throttle = gas * cut; this.pedal = gas;
    // A pedal held part way lets in only so much air: the faster the engine turns, the less it still pulls. So spinning tyres settle at the speed the foot asks for, and a slide can be held on the gas.
    const air = held && this.gear > 0 ? clamp(1 - (this.rpm / s.redline - .3 - .8 * gas) / .22, 0, 1) : 1;
    const engine = this.engineTorque(this.rpm) * gas * air * cut * this.tc * tune.power;
    const enginebrake = !this.shift && wheelRpm > s.idle * 1.2 ? s.torque * .13 * Math.min(2, wheelRpm / s.redline) * (this.manual && wheelRpm > s.redline * 1.03 || gas < .02 ? 1 : Math.max(0, 1 - gas / .3) * (1 - drift)) : 0; // too low a gear drags the car down, gas or not
    const bite = this.pushed && !open && !hand ? clamp((this.rpm - wheelRpm) / 3000, 0, 1) * s.torque * tune.power * this.neutral : 0; // letting the clutch up on high revs hands the spin of the engine to the wheels
    const drive = parked ? 0 : (engine - enginebrake + bite) * ratio * .9 * (1 - foot);
    // Automatic: picks the one gear that suits the speed and pedal, and goes straight to it.
    // The pedal is followed quickly going down but let go slowly, so lifting briefly does not cause an upshift.
    this.demand += (gas - this.demand) * Math.min(1, dt * (gas > this.demand ? 14 : .9));
    this.pedalMoving = Math.max(0, this.pedalMoving - dt);
    if (gas > this.lastGas + .004) this.pedalMoving = .05; // still being pressed: wait to see how far
    this.lastGas = gas;
    this.sport += (Math.max(gas, brake) - this.sport) * dt * (Math.max(gas, brake) > this.sport ? .8 : .07); // how hard it has been driven lately
    this.blip = Math.max(0, this.blip - dt * 6); // short rev to match the lower gear
    this.chosen = this.manual || wheelRpm > s.redline * .985 || wheelRpm < s.idle * 1.1 && this.gear > 1 ? 0 : Math.max(0, this.chosen - dt);
    if (!this.manual && !this.chosen && this.gear > 0 && !this.shift && grounded > 1 && !(hand && v > 3) && !donut && !burn) {
      const top = s.gears.length, want = Math.max(this.demand, gas), ground = Math.max(0, vF) / this.driven * 60 / (2 * Math.PI);
      const slipping = drift > .5 || slipMax > .3, coasting = gas < .05;
      let g = this.gear;
      if (coasting) {
        // Slowing down: never change up. Hold the gear, then work down one at a time so the engine stays in its
        // useful range; higher when braking or after hard driving, lower when just rolling along.
        const keep = s.redline * Math.min(.72, .33 + .14 * this.sport + .36 * brake);
        if (wheelRpm > s.redline * .99 && g < top && this.sinceShift > .4) g++;
        else if (g > 1 && this.sinceShift > s.shiftTime + .16 && ground * this.ratio(g - 1) < (g === 2 ? Math.min(keep, s.redline * .3) : Math.max(keep, s.redline * .25 * this.ratio(g - 1) / this.ratio(g)))) g--;
      } else {
        const upAt = s.redline * (slipping ? .97 : .36 + .61 * want ** 1.3), downTo = s.redline * (.24 + .58 * want ** 1.3);
        // Spinning tyres are no speed: as long as the next gear would leave the engine nothing to pull with, this one is held, up against the limiter if need be.
        const carries = g >= top || v / this.driven * 60 / (2 * Math.PI) * this.ratio(g + 1) > s.redline * .3 * Math.min(1, want * 1.4);
        if (wheelRpm > (this.pedalMoving ? s.redline * .97 : upAt) && carries && g < top && this.sinceShift > .4) {
          g++;
          // Cruising: skip gears too, as long as the engine is not left lugging.
          if (want < .4) while (g < top && ground * this.ratio(g) > upAt) g++;
        } else if (this.pedalMoving === 0 && this.sinceShift > (this.rose && want > .8 && drift < .1 ? 1.2 : .25)) { // spinning wheels may have forced it up: not straight back down again
          while (g > 1 && ground * this.ratio(g - 1) < downTo) g--;
        }
      }
      if (g !== this.gear) this.shiftTo(g);
    }

    // Tyres.
    const brakeTotal = s.brake * s.mass * G * s.wheelRadius * 1.15;
    const toFront = s.frontDrive * (1 - .9 * drift) * (1 - burn); // all-wheel-drive cars send power rearwards in a drift
    const tail = Math.max(0, .45 - s.frontWeight) * 2.5; // with the engine in the back, little rests on the front wheels that hold a burnout
    this.slideSound = 0; let turning = 0, anti = 0; // newton metres about the front wheels' steering axes, pulling to the left when positive
    for (const w of this.wheels) w.omega0 = w.omega; // so both sides of an axle see the same moment
    for (let i = 0; i < 4; i++) {
      const w = this.wheels[i], mate = this.wheels[i ^ 1], T = w.tire, R = w.radius, inward = -Math.sign(w.x), PL = PEAK_LONG * T.grab, PS = peak * T.slip;
      w.steer = w.front ? this.steer : 0;
      const share = (w.front ? toFront : 1 - toFront) / 2;
      let torque = drive * share + (share ? (mate.omega0 - w.omega0) * s.diffLock * .2 : 0);
      let stop = brake * brakeTotal * (w.front ? this.bias : (1 - this.bias) * (1 - burn)) / 2 * Math.max(1, T.long); // stickier tyres come with pads to match
      if (pull && !w.front) stop += brakeTotal * .8 * pull; else if (parked) stop += brakeTotal * .3;
      const inertia = s.wheelInertia * T.inertia + share * .06 * ratio * ratio;
      let stiffness = 0, Fx = 0;
      if (w.grounded && w.load > 0) {
        _f.copy(this.fwd).multiplyScalar(Math.cos(w.steer)).addScaledVector(this.right, Math.sin(w.steer));
        _f.addScaledVector(w.normal, -_f.dot(w.normal)).normalize();
        _r.crossVectors(_f, w.normal);
        _v.subVectors(w.contact, this.pos); _v.crossVectors(this.ang, _v).add(this.vel);
        const vl = _v.dot(_f), vs = _v.dot(_r), ref = Math.max(Math.abs(vl), SLOW);
        const sl = (w.omega * R - vl) / ref, sy = w.sy = held ? (w.sy ?? 0) + (-vs / ref - (w.sy ?? 0)) * (1 - Math.exp(-dt * Math.max(Math.abs(vl), 13) / (ROLL * T.relax))) : T.lag ? (w.sy ?? 0) + (-vs / ref - (w.sy ?? 0)) * (1 - Math.exp(-dt * Math.max(Math.abs(vl), 13) / (ROLL * T.lag))) : -vs / ref;
        // A leaning tyre rolls round like a cone and pushes the way it leans; on both sides that evens out, until one of them carries more. Leaning and wide tyres also climb the grooves of the road, which a steering wheel feels as tramlining.
        const rolls = clamp(Math.abs(vl) / SLOW - .3, 0, 1), groove = held && T.tram ? T.tram * rolls * clamp((bumps(w.contact.x + _r.x * .12, w.contact.z + _r.z * .12) - bumps(w.contact.x - _r.x * .12, w.contact.z - _r.z * .12)) / .24, -.02, .02) : 0, own = T.thrust ? T.thrust * inward * rolls + groove : groove;
        const a = sl / PL, b = (sy + own) / PS, rho = Math.hypot(a, b);
        let grip = mu * (w.paved ? 1 : .62 * T.dirt) * (1 - T.wet * wet) * (w.front ? 1 + (.25 + tail) * burn : held ? 1 + (s.rearGrip - 1) * (1 - .8 * clamp((Math.abs(b) - 1) / 1.2, 0, 1))  : mix(s.rearGrip, Math.min(s.rearGrip, 1.04), drift * rounds * (1 - donut))); // the held front wheels bite; and wide rear tyres are only better as long as they do not slide
        if (!w.front) grip *= (1 - DONUT_GRIP * donut) * (1 - (.58 + tail) * burn) * (1 - (hand ? .24 * pull : Math.max(.1 * drift * aid, this.thrown > 0 ? .3 * Math.min(1, this.thrown * 3) : 0)) * Math.min(1.3, tune.drift));
        if (!w.front && s.bite && !hand) grip *= 1 + s.bite * (held ? clamp(sl / .04, .5, 1) * clamp(1.4 - Math.abs(b), 0, 1) : clamp(1.2 - Math.abs(input.steer) * 4, 0, 1) * (1 - brake)) * (1 - drift) * (1 - donut) * (1 - burn);
        // The more weight a tyre carries, the less each kilogram of it holds. So weight that moves from one side of the car to the other costs grip, and where it moves decides which end lets go.
        const still = s.mass * G * (w.front ? s.frontWeight : 1 - s.frontWeight) / 2, full = w.load / still, sens = held ? clamp((1 - (s.loadSense ?? .1) * T.sense * (full - 1)) * 1.03, .6, 1.25) : T.even;
        const F = grip * sens * w.load * tyreCurve(rho, T.slide, T.sharp), n = rho > 1e-6 ? F / rho : 0;
        // Up to its limit a tyre stretches further one way than the other; once it slides, it pushes straight against the slide.
        const past = held ? clamp((rho - 1) / 2, 0, 1) : 0, sm = Math.hypot(sl, sy); let ux = rho > 1e-6 ? a / rho : 0, uy = rho > 1e-6 ? b / rho : 0; if (past && sm) { ux = mix(ux, sl / sm, past); uy = mix(uy, sy / sm, past); const l = Math.hypot(ux, uy); ux /= l; uy /= l; }
        const TL = T.long * (sl > 0 ? 1 + (T.pull - 1) * (w.paved ? Math.max(0, 1 - wet) : 0) * clamp(1.5 - Math.abs(b), 0, 1) : 1); Fx = F * ux * mix(1, 1.14, real * (1 - past)) * TL; const Fy = F * uy * T.lat * mix(T.inner, T.outer, clamp(.5 + b * inward * 1.5, 0, 1)); w.side = Fy; w.skid = b; // forwards and sideways a tyre holds differently, and leaning helps the outside one
        if (w.front) turning += Fy * (TRAIL * (.3 + .7 * Math.min(1.8, full)) * T.trail * Math.max(0, 1 - Math.sqrt(b * b + a * a * .5) / (1.15 * T.late)) + CASTER) + Math.sign(w.x) * (Fx * this.scrub + (s.scrub ? s.scrub * w.load * w.jolt * .12 : 0)) + (groove ? groove * w.load * .9 : 0); // what the driver feels: the tyres twist the steering back towards the way they are going
        stiffness = rho > 1e-6 ? n * TL / PL / ref * R : 0;
        w.slipLong = Math.abs(sl); w.slip = rho;
        w.slide = rho > 1.25 ? Math.min(1, (rho - 1.25) * .5) * Math.min(1, Math.hypot(vs, w.omega * R - vl) / 4) : 0;
        // Side force acts part-way up to the centre of mass: visible body roll, but hard to flip.
        _p.copy(w.contact);
        this.apply(_v.copy(w.normal).multiplyScalar(w.load), _p);
        this.apply(_v.copy(_f).multiplyScalar(Fx), !w.front && Fx > 0 ? _k.copy(_p).addScaledVector(this.up, s.cgHeight * keep) : _p);
        _p.addScaledVector(this.up, s.cgHeight * mix(.3, .1, real));
        this.apply(_v.copy(_r).multiplyScalar(Fy), _p);
      } else { w.slip = w.slide = 0; w.slipLong = 0; w.sy = 0; }
      if (this.assists && abs && brake > 0 && !hand && v > 4 && w.omega * R < vF) { const ease = clamp(1 - (w.slipLong - PL * .9) / (PL * .7), .12, 1); stop *= mix(1, ease, abs); if (ease < .9) anti = 1; } // ABS
      // Semi-implicit so the stiff tyre force stays stable at this step size.
      const eff = inertia + dt * stiffness * R;
      w.omega += dt * (torque - Fx * R) / eff;
      const d = dt * stop / eff;
      w.omega = Math.abs(w.omega) <= d ? 0 : w.omega - Math.sign(w.omega) * d;
      w.spin += w.omega * dt;
      this.slideSound = Math.max(this.slideSound, w.paved ? w.slide : w.slide * .2);
    }

    this.column = -turning; this.abs = anti;

    // Air drag and downforce.
    this.force.addScaledVector(this.vel, -.6 * s.dragArea * v - s.mass * .012 * G / Math.max(v, 1) * (grounded / 4));
    this.air = (this.air ?? 1) + (grounded / 4 - (this.air ?? 1)) * Math.min(1, dt * 12); // over a crest it fades instead of being switched off
    if (grounded) {
      const press = this.up.clone().addScaledVector(this.vel, -this.up.dot(this.vel) / Math.max(v * v, 1)).normalize(); // square to the way the car goes, for a tail that squats must not turn it into a push from behind
      this.force.addScaledVector(press, -down * this.air);
      if (s.rearDownforce) this.apply(_v.copy(press).multiplyScalar(-s.rearDownforce * v * v * this.air), _p.copy(this.pos).addScaledVector(this.fwd, -this.wheels[2].z));
    }

    // Stability help: calms unwanted spins, and stops a drift from turning into a spin-out.
    if (donut && grounded > 1) {
      // More gas swings the tail further out and turns faster: a wide lazy circle on little gas, a tight spin on full.
      const side = -this.donutTo, out = v > 1.5 ? Math.atan2(vR * side, vF) : 0, pace = (3.4 + 1.4 * this.revs) * mix(1, 2.15, ring), size = Math.max(2.5 * 5.6 ** ring * mix(1.25, .95, this.revs), v * v / 9.5);
      const spin = clamp(1.2 + 1.7 * this.revs + 3 * (.4 + .4 * this.revs - out), .3, 3.2) * mix(.7, 1, Math.min(1, Math.abs(input.steer))), round = clamp(v / size + 2.6 * (.5 + .3 * this.revs - out), 0, 2.6);
      this.torque.addScaledVector(this.up, clamp((side * mix(spin, round, ring) - yawRate) * 8, -6, 6) * donut * this.inertia.y);
      if (v > pace) this.force.addScaledVector(this.vel, -s.mass * 5 * donut * (1 - pace / v)); // and keeps it from running wide
      else if (ring && v > 2) this.force.addScaledVector(this.vel, s.mass * Math.min(4, (pace - v) * 1.6) * ring * donut * Math.min(1, gas * 1.5) / v); // sideways tyres push little along a wide ring
      if (v > .5) { // helps the path bend round with the car, so the circle keeps its size without stopping it
        _v.crossVectors(this.up, this.vel).normalize(); const has = this.force.dot(_v) * side / s.mass, tight = (4 + 1.6 * this.revs) * Math.min(1, v / 3);
        this.force.addScaledVector(_v, side * s.mass * mix(tight, clamp(v * v / size - has, -6, 9), ring) * donut); }
    } else if (this.assists && grounded > 1 && v > 4) {
      const most = mu * Math.min(ahead, behind) * (held ? Math.min(1, s.rearGrip) * (G + (down + s.rearDownforce * v * v) / s.mass) : G) / v, want = clamp(-vF / s.wheelbase * Math.tan(wheel * limit), -most, most);
      let over = Math.abs(yawRate) > Math.abs(want) || yawRate * want < 0 ? yawRate - want : 0; if (held) over = Math.sign(over) * Math.max(0, Math.abs(over) - .05);
      let help = -over * (mix(3.2, 1.3, real) * (1 - drift) + mix(.7, .45, real) * drift) * aid;
      // How far the tail may come out goes by how far the wheel is turned: a little lock is a small slide, not a spin.
      // The limit opens at once but closes slowly, so easing off or crossing the wheel in the middle of a slide lets the car come
      // back by itself instead of being yanked straight. The player sets how hard it pulls and how fast it closes.
      const asked = mix(.24 + .46 * Math.min(1, Math.abs(wheel)), .5, clamp((v - 20) / 10, 0, 1)) + (s.slide ?? 0) * Math.min(1, .35 + Math.abs(wheel));
      this.room = Math.max(asked, (this.room ?? asked) - dt * (.08 + .5 * snap * snap)); const past = Math.min(ab - this.room, .8);
      if (past > 0) help += (-Math.sign(this.beta) * past * mix(16, 11, real) * tune.drift - yawRate * 1.2 * Math.min(1, past / .12)) * mix(snap, Math.min(1, snap * 3), clamp(past / .3, 0, 1)) * aid;
      // A slide goes to an angle and stays there: the stick says how far out, the gas keeps it alive, and what swings past is caught. It works on what the tyres do and never replaces them.
      const going = drift * tune.drift * Math.min(1, mu); if (!held && going > 0) {
        const side = -Math.sign(this.beta) || 1, lock = Math.max(0, wheel * side), goal = (.72 * Math.sqrt(lock) + (s.slide ?? 0) * Math.min(1, lock * 2)) * clamp(.3 + 1.1 * gas, 0, 1) * rounds, rate = (ab - (this.wasOut ?? ab)) / dt, push = clamp((goal - ab) * 16 - clamp(rate, -3, 3) * 5, -4, 4);
        help += -side * (hand ? 0 : push > 0 ? push * clamp((gas - .12) / .25, 0, 1) * Math.min(1, lock * 5) : push * (gas > .2 ? 1 : .35)) * going;
      }
      this.torque.addScaledVector(this.up, help * this.inertia.y);
    }
    this.wasOut = ab;
    if (grounded === 0) { // level out gently in the air
      _v.crossVectors(this.up, _y); this.torque.addScaledVector(_v, this.inertia.x * 3);
      this.torque.addScaledVector(this.ang, -this.inertia.x * .8);
    }

    // Two wheels lifted, after a barrier or a ridge: the car is caught and set down again instead of rolling right over.
    if (grounded < 4 && this.up.y > .2) { if (grounded) this.world.normal(this.pos.x, this.pos.z, _n); else _n.copy(_y); const lean = _v.crossVectors(this.up, _n).dot(this.fwd), far = Math.abs(lean) - .07; if (far > 0) this.torque.addScaledVector(this.fwd, this.inertia.z * (Math.sign(lean) * far * 130 - this.ang.dot(this.fwd) * Math.min(9, far * 90))); }

    this.bodyContact(dt);

    // Integrate.
    this.vel.addScaledVector(this.force, dt / s.mass);
    this.addSpin(this.torque, dt); this.rightItself(dt);
    this.railContact(input);
    this.pos.addScaledVector(this.vel, dt);
    _q.set(this.ang.x * dt / 2, this.ang.y * dt / 2, this.ang.z * dt / 2, 0).multiply(this.quat);
    this.quat.set(this.quat.x + _q.x, this.quat.y + _q.y, this.quat.z + _q.z, this.quat.w + _q.w).normalize();
  }

  // Angular impulse through the body-space inertia.
  addSpin(torque, scale = 1) {
    this.ang.addScaledVector(this.right, torque.dot(this.right) * scale / this.inertia.x)
      .addScaledVector(this.up, torque.dot(this.up) * scale / this.inertia.y)
      .addScaledVector(this.fwd, torque.dot(this.fwd) * scale / this.inertia.z);
  }

  // A car that has come to rest on its side, its roof or its nose rolls back onto its wheels by itself, the short way round.
  rightItself(dt) {
    if (!this.righting && !(this.grounded < 3 && this.touch && this.vel.length() < 8)) { this.tipped = 0; return; } // nothing to do: that is known without looking at the ground
    const n = this.world.normal(this.pos.x, this.pos.z, _n), level = this.up.dot(n);
    if (!this.righting) { this.tipped = level < .75 && this.grounded < 3 && this.touch && this.vel.length() < 8 ? (this.tipped ?? 0) + dt : 0; if (this.tipped < .7) return; this.righting = dt; }
    this.righting += dt; if (level > .93 || this.righting > 5) { this.ang.multiplyScalar(.3); this.righting = this.tipped = 0; this.landing = 1; return; }
    _r.crossVectors(this.up, n); if (_r.length() < .15) _r.copy(this.fwd); _r.normalize(); // flat on the roof either way is as short: over its side
    const pace = 2.6 * Math.min(1, this.righting * 3) * clamp((1 - level) * 4, .35, 1); this.ang.lerp(_r.multiplyScalar(pace), Math.min(1, dt * 25)); const slow = Math.exp(-dt * 3); this.vel.x *= slow; this.vel.z *= slow; this.vel.y = Math.min(this.vel.y, 2.5);
  }

  // Stops the shell sinking into the ground after a hard landing or a roll.
  bodyContact() {
    const s = this.spec; this.touch = this.grounded > 0;
    for (let i = 0; i < 8; i++) {
      _p.copy(this.pos).addScaledVector(this.right, (i & 1 ? .5 : -.5) * s.width * .9)
        .addScaledVector(this.fwd, (i & 2 ? .5 : -.5) * s.length * .92)
        .addScaledVector(this.up, i & 4 ? s.height - s.cgHeight : .16 - s.cgHeight);
      const depth = this.world.sample(_p.x, _p.z, _s).h - _p.y;
      if (depth <= 0) continue; this.touch = true;
      _v.subVectors(_p, this.pos); _v.crossVectors(this.ang, _v).add(this.vel);
      const N = clamp(depth * s.mass * 350 - _v.y * s.mass * 6, 0, s.mass * 60);
      _v.y = 0; const l = _v.length();
      _v.multiplyScalar(l > .01 ? -N * .35 / Math.max(l, 1) : 0); _v.y = N;
      this.apply(_v, _p);
    }
  }

  // The end of the barrier at an opening: a post that may meet any part of the car.
  stubContact(s) {
    const e = this.world.stub?.(this.pos.x, this.pos.z); if (!e) return null; const f = this.fwd, r = this.right, fl = Math.hypot(f.x, f.z), rl = Math.hypot(r.x, r.z); if (fl < .5 || rl < .5) return null;
    const dx = e.x - this.pos.x, dz = e.z - this.pos.z, a = (dx * f.x + dz * f.z) / fl, b = (dx * r.x + dz * r.z) / rl, pa = s.length / 2 + e.r - Math.abs(a), pb = s.width / 2 + e.r - Math.abs(b); if (pa <= 0 || pb <= 0) return null;
    _p.set(e.x, this.pos.y, e.z); return pa < pb ? { depth: pa, nx: -Math.sign(a) * f.x / fl, nz: -Math.sign(a) * f.z / fl } : { depth: pb, nx: -Math.sign(b) * r.x / rl, nz: -Math.sign(b) * r.z / rl };
  }

  // The car's outline against a solid box: the shortest way out, and the point where they meet. Null when they are apart.
  boxContact(shape, o) {
    const f = this.fwd, r = this.right, fl = Math.hypot(f.x, f.z), rl = Math.hypot(r.x, r.z); if (fl < .5 || rl < .5) return null; const x0 = this.pos.x - o.x, z0 = this.pos.z - o.z;
    const car = shape.map(h => [x0 + r.x * h[0] - f.x * h[1], z0 + r.z * h[0] - f.z * h[1]]), box = [[1, 1], [1, -1], [-1, 1], [-1, -1]].map(([p, q]) => [o.ux * o.a * p - o.uz * o.b * q, o.uz * o.a * p + o.ux * o.b * q]); let best = null;
    for (const [k, nx, nz] of [[0, o.ux, o.uz], [0, -o.uz, o.ux], [1, f.x / fl, f.z / fl], [1, r.x / rl, r.z / rl]]) for (const e of [1, -1]) { // out along e * n
      const X = nx * e, Z = nz * e, low = car.reduce((a, p) => p[0] * X + p[1] * Z < a[0] * X + a[1] * Z ? p : a), high = box.reduce((a, p) => p[0] * X + p[1] * Z > a[0] * X + a[1] * Z ? p : a), depth = (high[0] - low[0]) * X + (high[1] - low[1]) * Z; if (depth <= 0) return null;
      if (!best || depth < best.depth - 1e-4) best = { depth, nx: X, nz: Z, at: k ? high : low }; }
    if (best) _p.set(best.at[0] + o.x, this.pos.y, best.at[1] + o.z); return best;
  }

  railContact({ steer = 0, throttle = 0, brake = 0 } = {}, dt = STEP) {
    const s = this.spec, w = this.world, side = w.side?.(this.pos.x, this.pos.z), out = Math.abs(w.road?.(this.pos.x, this.pos.z, _s).lat ?? 0), reach = s.length * .6; if (w.free ? out < Infinity && w.free(_s, out, reach) : out > MEDIAN + reach && out < RAIL - reach) return; // nowhere near either barrier
    // The car's real outline, seen from above; of its front half and its back half, the point that is furthest in.
    const shape = carHull(s) ?? [[-s.width / 2, -s.length / 2], [s.width / 2, -s.length / 2], [-s.width / 2, s.length / 2], [s.width / 2, s.length / 2]], most = [0, 0], at = [null, null];
    const solids = w.solids?.(this.pos.x, this.pos.z, s.length * .6);
    for (const h of shape) { _p.copy(this.pos).addScaledVector(this.right, h[0]).addScaledVector(this.fwd, -h[1]); const k = h[1] < 0 ? 0 : 1, { depth } = w.rail(_p.x, _p.z, _s, solids ? null : side); if (depth > most[k]) { most[k] = depth; at[k] = h; } }
    for (let i = 0; i < 3 + (solids?.length ?? 0); i++) {
      let c; if (i < 2) { const h = at[i]; if (!h) continue; _p.copy(this.pos).addScaledVector(this.right, h[0]).addScaledVector(this.fwd, -h[1]); c = w.rail(_p.x, _p.z, _s, solids ? null : side); } else c = i < 3 ? this.stubContact(s) : this.boxContact(shape, solids[i - 3]);
      if (!c?.depth) continue;
      _n.set(c.nx, 0, c.nz); _r.subVectors(_p, this.pos);
      _v.crossVectors(this.ang, _r).add(this.vel);
      const into = _v.dot(_n);
      this.pos.addScaledVector(_n, c.depth * .5);
      if (into >= 0) continue;
      // Steering away swings the other end of the car into the barrier, and that knock would turn it straight back, over and over: the car stays stuck
      // to the wall. So the more the wheel is turned away, the more such a knock only moves the car clear, without turning it, and nothing scrapes.
      // With the nose (or, in reverse, the tail) pushed into it, the car swings round whichever way the wheel is turned, as long as the pedal is down. Leaning on it at a shallow angle
      // still slides the car along.
      const back = this.gear < 0, press = clamp(((back ? 1 : -1) * this.fwd.dot(_n) - (this.right.dot(_n) * steer > -.02 ? .3 : .8)) * 6, 0, 1) * ((back ? brake : throttle) > .1 && i === +back && this.vel.length() < 9 ? 1 : 0) * Math.min(1, Math.abs(steer) * 2);
      if (press && this.assists) { const now = this.ang.dot(this.up), want = -Math.sign(steer) * (back ? -1 : 1) * 2 * press; if (Math.abs(now) < Math.abs(want) || now * want < 0) this.ang.addScaledVector(this.up, clamp(want - now, -9 * dt, 9 * dt)); }
      const away = Math.max(press, clamp(this.right.dot(_n) * steer * 3, 0, 1)), turn = _t.crossVectors(_r, _n).dot(this.up), free = turn * steer > 0 === this.vel.dot(this.fwd) > -.5 ? away : 0;
      const arm = _t.multiplyScalar(1 - free), inv = 1 / s.mass + arm.dot(this.up) ** 2 / this.inertia.y;
      const J = -into * 1.12 / inv;
      if (-into > this.hit) { this.hit = -into; this.hitAt = _t.subVectors(_p, this.pos).dot(this.fwd) / (s.length / 2); } // 1 at the nose, -1 at the tail
      _f.copy(_v).addScaledVector(_n, -into); _f.y = 0; // scraping friction
      const l = _f.length(); if (l > .1) _f.multiplyScalar(-Math.min(.1 * J * (1 - away), l * s.mass * .2) / l); else _f.set(0, 0, 0);
      _f.addScaledVector(_n, J);
      this.vel.addScaledVector(_f, 1 / s.mass);
      this.ang.addScaledVector(this.up, _r.cross(_f).dot(this.up) * (1 - free) / this.inertia.y);
    }
  }
}

const _m = new Matrix4(), _q = new Quaternion(), _k = new Vector3(), _y = new Vector3(0, 1, 0), _s = {};
const [_p, _v, _f, _r, _n, _t] = Array.from({ length: 6 }, () => new Vector3());
