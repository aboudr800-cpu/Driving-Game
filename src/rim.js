// The last step before a force reaches a real steering wheel, in newton metres: friction, damping, the ends of the steering, and everything that keeps a strong motor calm and safe.
// It works from the rim's own angle and speed, so it runs as close to the wheel as it can: in rimWorker.js where the wheel helper reports the angle, or else in the page.
const clamp = (x, a = -1, b = 1) => Math.min(b, Math.max(a, x)), TURN = Math.PI / 180;

export class Rim {
  constructor() { this.lag = .05; this.fresh(); }
  fresh() { this.soft = 0; this.rise = .6; this.out = 0; this.ease = 1; this.trust = 1; this.shakes = 0; this.swing = 0; this.peak = 0; this.steady = 9; this.clipped = 0; this.wild = 0; this.stuck = 0; this.fast = 0; }
  // A fresh start, or a car that was just put somewhere else: the force comes back gently.
  calm() { this.soft = 0; this.rise = .6; this.out = 0; }
  // The page stood still for a moment: what it felt before is out of date, but the corner is still there.
  hitch() { this.soft = Math.min(this.soft, .4); this.rise = 5; }
  // Whatever the wheel and its delays are like: a rim that shivers faster than hands can turn it is being shaken by the forces, so they back off until it stops.
  // Hands go to and fro up to about three times a second. This only counts swings shorter than any of those, and several in a row.
  calmed(dt, speed) {
    this.swing += dt; this.steady += dt; this.peak = Math.max(this.peak, Math.abs(speed)); if (this.steady > .5) this.ease = Math.min(1, this.ease + dt * .5);
    const to = Math.sign(speed); if (to && to !== this.to) { this.shakes = this.swing < .09 && this.peak > 60 ? this.shakes + 1 : 0; this.to = to; this.swing = this.peak = 0; if (this.shakes >= 5) { this.ease = Math.max(.5, this.ease * .8); this.steady = 0; } } return this.ease;
  }
  // `pull` is what the car does to the wheel, positive to the right. `angle` and `speed` are the rim's, in degrees. `o`: limit (the most that may ever be felt), damp and rub (sliders, 0 to 1), smooth, low,
  // spring, lock (degrees to the end of the steering, 0 if the wheel stops there itself), v (the car's speed), jank (seconds the page is late now and then),
  // stiff (how hard the pull changes as the rim turns) and late (seconds the pull itself is behind the rim, where that is more than `lag`, the lateness of everything done here).
  update(dt, pull, angle, speed, o) {
    if (!(dt > 0)) return this.out; this.soft = Math.min(1, this.soft + dt * this.rise); this.trust = Math.min(1, this.trust + dt * .15); const { limit, v } = o, w = speed * TURN * clamp(Math.abs(speed) / 8, 0, 1), moving = clamp(v / 4, 0, 1); let f = pull;
    // The weight on the front wheels wants to stand straight too (caster lifts the nose as they turn). It is small, and it is what keeps a fast car from weaving with the hands off. Further round it fades, so that it never hides tyres letting go.
    const nose = (2.6 * clamp((v - 8) / 40, 0, 1) + 3.6 * clamp((v - 45) / 35, 0, 1)) * Math.min(1.5, limit / 8); f -= angle * TURN * Math.exp(-((angle / 40) ** 2)) * nose;
    // Every force reaches the wheel a little late. Steadying that is too stiff for its lateness pushes a rim that has already turned back, and shakes it harder and harder. So the lateness sets the most it may be.
    // The stiffer the tyres pull for every degree the rim is turned, the more damping a given lateness asks for (`stiff`, newton metres for each radian). What cannot be damped is taken off the pull instead.
    const late = this.lag + (o.jank ?? 0), behind = Math.max(this.lag, o.late ?? 0), firm = Math.min(1, limit / 3), most = clamp((.0125 + .006 * moving) / (late + .006), .05, .9), need = ((o.stiff ?? 0) + nose * 1.6) * (behind + .008) * 1.15, b = Math.min(most * (.8 + .2 * o.damp), Math.max((.07 + .7 * o.damp) * firm, need * (.85 + o.damp))), rub = 2.2 * o.rub * (.35 + .65 * moving) * firm, grab = Math.min(rub * 6, most * .5), fine = clamp((.0125 + .006 * moving) / (this.lag + .006), .05, .9) * .9;
    f = f * (need > fine ? Math.max(.6, fine / need) : 1) - clamp(angle / 450) * o.spring * .9 * limit;
    const past = o.lock ? Math.abs(angle) - o.lock : 0; if (past > 0) f = -Math.sign(angle) * limit * clamp(past / 16 + .1, 0, 1) * (angle * speed < 0 ? .35 : 1); // the end of the steering, where the wheel itself has no stop there; on the way back it lets go, so nothing bounces
    f -= clamp(w * b, -.6 * limit, .6 * limit) + clamp(w * grab, -rub, rub);
    const big = Math.abs(f) / (limit || 1); this.clipped += ((big > 1 ? 1 : 0) - this.clipped) * Math.min(1, dt * 1.5); f = Math.sign(f) * limit * (big < .8 || past > 0 ? Math.min(1, big) : .8 + .2 * Math.tanh((big - .8) / .2)); // near the top it presses together instead of being cut off, so there is always something left to feel
    // The last safety, here because it must not wait for the page: a rim that keeps speeding up against the force is being pushed the wrong way, and so is one that stays at the very end of what it can report. Then everything lets go, and strength comes back slowly.
    const fast = Math.abs(speed); this.wild = fast < 700 ? 0 : fast > 950 && fast > this.fast + .2 && this.out * speed < 0 ? this.wild + dt : this.wild; this.fast = fast; this.stuck = o.end && Math.abs(angle) >= o.end * .995 && fast < 5 && this.out * angle < 0 ? this.stuck + dt : 0; if (this.wild > .05 || this.stuck > .3) { this.trust = 0; this.out = 0; this.wild = 0; this.stuck = .3; return 0; }
    f *= this.soft * this.trust * this.calmed(dt, speed); if (f * speed > 0) f *= 1 - clamp((Math.abs(speed) - 450) / 450, 0, 1); // never spins the rim up to where it could hurt a hand
    const step = (f - this.out) * (1 - Math.exp(-dt / (.0012 + .06 * o.smooth ** 2))); this.out += clamp(step, -1500 * dt, 1500 * dt); const m = Math.abs(this.out); return Math.sign(this.out) * Math.min(limit, m + o.low * this.soft * clamp(m / .15, 0, 1) * (1 - m / (limit || 1)));
  }
}

// How fast the rim turns, from single readings of its angle as they come in.
export class Track {
  constructor() { this.angle = 0; this.speed = 0; this.at = null; }
  see(angle, now) { const dt = this.at === null ? 0 : (now - this.at) / 1000; if (dt >= .1 || !dt && this.at === null) this.speed = 0; else if (dt > 0) this.speed += ((angle - this.angle) / Math.max(.001, dt) - this.speed) * (1 - Math.exp(-dt * 160)); this.angle = angle; this.at = Math.max(now, this.at ?? now); }
  // A rim at rest sends nothing new.
  rest(now, dt) { if (this.at !== null && now - this.at > 12) this.speed *= Math.exp(-dt * 60); }
}

// Plays the pulls of the car's steps back evenly. The page works them out in bunches, whenever drawing the picture leaves it time; the wheel gets them one after the other, as they would have come.
// If the page falls silent the pull fades away: nothing may go on pushing for a game that has stopped.
export class Player {
  constructor(step = 1 / 240) { this.step = step; this.rim = new Rim(); this.fresh(); }
  fresh() { this.q = []; this.end = 0; this.head = 0; this.gap = .006; this.heard = null; this.pull = 0; this.o = null; }
  // `pulls` in newton metres, a step apart; `o` is what the rim needs to know (see Rim).
  hear(pulls, o, now) {
    if (this.heard !== null) { const g = Math.min(.05, (now - this.heard) / 1000); this.gap = Math.max(g, this.gap + (g - this.gap) * .04); } this.heard = now; this.o = o; for (const p of pulls) { this.q.push(p); this.end += this.step; } if (this.end - this.head > .08) this.head = this.end - this.wait; while (this.q.length > 60) this.q.shift();
  }
  get wait() { return Math.min(.022, Math.max(.003, this.gap + .001)); }
  update(dt, now, angle, speed) {
    if (!this.o) return 0; const silent = now - this.heard; if (silent > 400) { this.rim.calm(); this.pull = 0; return 0; }
    this.head = Math.min(this.end, this.head + dt * (1 + Math.min(.3, Math.max(-.3, (this.end - this.head - this.wait) * 25)))); const n = this.q.length, x = Math.max(0, n - 1 - (this.end - this.head) / this.step), i = Math.floor(x), a = this.q[i] ?? 0, b = this.q[i + 1] ?? a; this.pull = n ? a + (b - a) * (x - i) : 0;
    const left = Math.min(1, Math.max(0, 1 - (silent - 70) / 130)); return this.rim.update(dt, this.pull * left, angle, speed, left < 1 ? { ...this.o, spring: 0, stiff: 0 } : this.o) * Math.min(1, left * 2);
  }
}
