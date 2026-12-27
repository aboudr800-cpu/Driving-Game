// The 400R's turbo: a real RB26's whistle, played faster and slower, and its flutter when the throttle shuts on a spinning turbo.
import SPOOL from './turbo/nismo-spool.wav?inline';
import FLUTTER from './turbo/nismo.wav?inline';
const CLIPS = { nismo: [SPOOL, FLUTTER] }, clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));

// How fast the turbo spins, 0 to 1: it climbs with the revs, after a moment to get going. The times come from recordings of a Nismo 400R.
export class Spool {
  constructor() { this.spin = 0; this.armed = false; }
  // Returns how hard it blows off at this moment, 0 for not at all.
  update(dt, rpm, throttle, redline) {
    const goal = clamp(throttle) * clamp((rpm / redline - .12) / .88) ** .7; if (throttle > .5) this.armed = true;
    const vent = this.armed && throttle < .25 && this.spin > .4 ? this.spin : 0; if (throttle < .25) this.armed = false;
    this.spin += (goal - this.spin) * (1 - Math.exp(-dt / (goal > this.spin ? .3 : .22))); return vent;
  }
  get pitch() { return 2200 + 5400 * this.spin; } // 7.6 kHz at the top, where the flutter takes over
}

export class Turbo {
  constructor(ctx, id, read, to) {
    this.ctx = ctx; this.spool = new Spool(); const [spool, flutter] = CLIPS[id].map(c => read(ctx, c)); this.clip = flutter; this.out = ctx.createGain(); this.out.connect(to); this.count = 0;
    this.loop = ctx.createBufferSource(); this.whistle = ctx.createGain(); this.loop.buffer = spool; this.loop.loop = true; this.whistle.gain.value = 0; this.loop.connect(this.whistle).connect(this.out); this.loop.start(0, Math.random() * 3);
  }
  update(car, level, bend = 1) {
    const t = this.ctx.currentTime, dt = clamp(t - (this.at ?? t), 0, .1), gas = car.shift > 0 ? 0 : car.pedal ?? car.throttle, vent = this.spool.update(dt, car.rpm, gas, car.spec.redline), s = this.spool.spin; this.at = t; // the foot, so the limiter's quick cuts do not count
    this.out.gain.setTargetAtTime(level, t, .05); this.loop.playbackRate.setTargetAtTime(this.spool.pitch / 5000 * bend, t, .03); this.whistle.gain.setTargetAtTime(gas < .25 ? 0 : s ** 1.7, t, .035); // off the gas the flutter has a whistle of its own
    if (gas > .4) this.hush(.09); // back on the gas the air has somewhere to go again
    if (!vent) return; this.hush(.02); const src = this.ctx.createBufferSource(), g = this.ctx.createGain(); src.buffer = this.clip; src.playbackRate.value = bend * (.98 + .04 * Math.random()); g.gain.value = .45 + .55 * vent; src.connect(g).connect(this.out); src.start(t); this.now = { src, g }; this.count++;
  }
  hush(k) { if (!this.now) return; const { src, g } = this.now, t = this.ctx.currentTime; g.gain.setTargetAtTime(0, t, k); src.stop(t + k * 7); this.now = null; }
  stop() { this.hush(.01); this.loop.stop(); this.out.disconnect(); }
}
