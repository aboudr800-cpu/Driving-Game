// The sound of a turbocharger: a whistle that climbs as it spools up, and the flutter of air chopping back through it when the throttle shuts.
const LONG = .8; // seconds that a flutter lasts
const clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));

// How fast it spins, 0 to 1. The times come from the whistle in recordings of a Nismo 400R.
export class Spool {
  constructor() { this.spin = 0; this.armed = false; }
  // Returns how hard it flutters at this moment, 0 for not at all.
  update(dt, rpm, throttle, redline) {
    const goal = clamp(throttle) * clamp((rpm / redline - .16) / .34); if (goal > .5) this.armed = true;
    const vent = this.armed && throttle < .25 && this.spin > .35 ? this.spin : 0; if (throttle < .25) this.armed = false;
    this.spin += (goal - this.spin) * (1 - Math.exp(-dt / (goal > this.spin ? .38 : .22))); return vent;
  }
  get pitch() { return 1100 + 4600 * this.spin ** .8; } // 5.7 kHz flat out
}

// One flutter, measured from a car driving past (freesound.org/s/659544): twenty even chops a second, each a rush of air that slides down
// from 4.2 to 3 kHz with a hiss above it. Rebuilt because that recording is mostly road noise; the thump under each chop is added.
export function flutter(rate, seed) {
  const n = Math.round(rate * LONG), out = new Float32Array(n), band = q => { let low = 0, b = 0; return (x, f) => { const k = 2 * Math.sin(Math.PI * f / rate); low += k * b; b += k * (x - low - q * b); return b; }; };
  const rush = band(.42), thump = band(.5); let s = seed, next = 0, gap = .046, born = 0, loud = 1, dull = 0, peak = 0; const random = () => (s = s * 16807 % 2147483647) / 2147483647;
  for (let i = 0; i < n; i++) {
    const t = i / rate; if (t >= next) { born = t; next = t + gap * (.97 + .06 * random()); gap *= 1.02; loud = Math.exp(-t * 1.5) * (.88 + .24 * random()); }
    const age = t - born, x = (random() * 2 - 1) * loud * Math.min(1, age * 450) * Math.exp(-((Math.max(0, age - .007) / .011) ** 1.5)), slide = Math.exp(-t * .55) * (1.08 - 5 * Math.min(age, .03)); dull += .55 * (x - dull);
    out[i] = (rush(x, 4150 * slide) + (x - dull) * .5 + thump(x, 1050 * slide) * 1.5) * Math.min(1, (n - i) / rate * 12); peak = Math.max(peak, Math.abs(out[i]));
  }
  return out.map(x => x / peak);
}

export class Turbo {
  constructor(ctx, noise, to) {
    this.ctx = ctx; this.spool = new Spool(); this.out = ctx.createGain(); this.out.connect(to); this.air = ctx.createGain(); this.air.connect(this.out);
    this.tones = [[1, 1], [1.991, .42], [1.013, .3]].map(([h, level]) => { const osc = ctx.createOscillator(), g = ctx.createGain(); g.gain.value = 0; osc.connect(g).connect(this.out); osc.start(); return { h, level, osc, g }; }); // two turbos never spin quite alike
    this.hiss = ctx.createBufferSource(); this.band = ctx.createBiquadFilter(); this.breath = ctx.createGain(); this.hiss.buffer = noise; this.hiss.loop = true; this.band.type = 'bandpass'; this.band.Q.value = 2.2; this.breath.gain.value = 0; this.hiss.connect(this.band).connect(this.breath).connect(this.out); this.hiss.start();
    this.puffs = [11, 4242, 90001].map(seed => { const b = ctx.createBuffer(1, Math.round(ctx.sampleRate * LONG), ctx.sampleRate); b.copyToChannel(flutter(ctx.sampleRate, seed), 0); return b; }); this.turn = 0;
  }
  update(car, level, bend = 1) {
    const t = this.ctx.currentTime, set = (p, v, k = .03) => p.setTargetAtTime(v, t, k), dt = clamp(t - (this.at ?? t), 0, .1), { spool } = this; this.at = t;
    const gas = car.shift > 0 ? 0 : car.pedal ?? car.throttle, vent = spool.update(dt, car.rpm, gas, car.spec.redline), s = spool.spin, w = s ** 1.5; set(this.out.gain, level); // the foot, so the limiter's quick cuts do not count
    for (const o of this.tones) { set(o.osc.frequency, spool.pitch * o.h * bend, .02); set(o.g.gain, .085 * w * o.level); }
    set(this.band.frequency, spool.pitch * .8 * bend); set(this.breath.gain, .13 * s * s);
    if (gas > .4) set(this.air.gain, 0, .11); // back on the throttle: the air has somewhere to go again
    if (vent) { const p = this.ctx.createBufferSource(); p.buffer = this.puffs[this.turn++ % 3]; p.playbackRate.value = .94 + .12 * vent; this.air.gain.cancelScheduledValues(t); this.air.gain.setValueAtTime(2.1 * vent, t); p.connect(this.air); p.start(t); }
  }
  stop() { this.tones.forEach(o => o.osc.stop()); this.hiss.stop(); this.out.disconnect(); }
}
