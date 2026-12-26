// Engines are real recordings held at fixed engine speeds (see CREDITS.md), blended as the revs change.
// Tyres, wind and knocks are synthesised.
const LOOPS = Object.entries(import.meta.glob('./engines/*.wav', { query: '?inline', import: 'default', eager: true }))
  .map(([path, data]) => { const [, car, rpm, cycles] = path.match(/(\w+)-(\d+)-(\d+)\.wav$/); return { car, rpm: +rpm, cycles: +cycles, data }; })
  .sort((a, b) => a.rpm - b.rpm);

// The loops are plain 16-bit mono WAVs, so reading them directly keeps the loop points exact.
function readWav(ctx, uri) {
  const bytes = Uint8Array.from(atob(uri.slice(uri.indexOf(',') + 1)), c => c.charCodeAt(0)), view = new DataView(bytes.buffer);
  const n = (bytes.length - 44) >> 1, buf = ctx.createBuffer(1, n, view.getUint32(24, true)), d = buf.getChannelData(0);
  for (let i = 0; i < n; i++) d[i] = view.getInt16(44 + i * 2, true) / 32768;
  return buf;
}

const clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));

export class Sound {
  start(spec, volume) {
    if (this.ctx) { this.ctx.resume(); return; }
    const c = this.ctx = new (window.AudioContext || window.webkitAudioContext)();
    this.master = c.createGain(); this.master.gain.value = volume;
    const comp = c.createDynamicsCompressor(); comp.threshold.value = -14; comp.ratio.value = 5;
    this.cabin = c.createBiquadFilter(); this.cabin.type = 'lowpass'; this.cabin.frequency.value = 18000;
    this.cabin.connect(comp).connect(this.master).connect(c.destination);
    const n = c.createBuffer(1, c.sampleRate * 3, c.sampleRate), d = n.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    const noise = (type, freq, q) => {
      const s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain();
      s.buffer = n; s.loop = true; f.type = type; f.frequency.value = freq; f.Q.value = q; g.gain.value = 0;
      s.connect(f).connect(g).connect(this.cabin); s.start(0, Math.random() * 2); return { f, g };
    };
    this.wind = noise('bandpass', 500, .4); this.road = noise('lowpass', 170, .5);
    this.skid = noise('bandpass', 950, 7); this.skid2 = noise('bandpass', 1500, 9); this.dirt = noise('bandpass', 300, .6);
    this.intake = noise('bandpass', 700, 1.2);
    const osc = c.createOscillator(); osc.type = 'triangle'; const og = c.createGain(); og.gain.value = 0;
    osc.connect(og).connect(this.cabin); osc.start(); this.whine = { osc, g: og };
    this.noise = n;
    this.setCar(spec);
  }

  setCar(spec) {
    this.spec = spec;
    if (!this.ctx) return;
    this.engine?.forEach(e => { e.src.stop(); e.out.disconnect(); });
    const at = this.ctx.currentTime + .02; // all together: the loops stay in step, so blends never beat against each other
    this.makePops(); this.heat = 0;
    this.engine = LOOPS.filter(l => l.car === spec.id).map(({ cycles, data }) => {
      const c = this.ctx, src = c.createBufferSource(), tone = c.createBiquadFilter(), out = c.createGain();
      src.buffer = readWav(c, data); src.loop = true; tone.type = 'lowpass'; out.gain.value = 0;
      src.connect(tone).connect(out).connect(this.cabin); src.start(at);
      return { src, tone, out, ref: cycles * 120 / src.buffer.duration };
    });
  }

  update(car, inside, volume) {
    if (!this.ctx) return;
    const t = this.ctx.currentTime, set = (p, v, k = .03) => p.setTargetAtTime(v, t, k);
    const { rpm, throttle, spec } = car, r = rpm / spec.redline, v = car.vel.length(), dt = clamp(t - (this.at ?? t), 0, .1);
    this.at = t;
    set(this.master.gain, volume * .78); set(this.cabin.frequency, inside ? 2600 : 18000, .1);
    this.load = (this.load ?? 0) + (throttle - (this.load ?? 0)) * (1 - Math.exp(-dt / .045));
    // Fade between the two recordings either side of the current engine speed.
    const refs = this.engine.map(e => e.ref), hi = refs.findIndex(x => x > rpm), top = hi < 0 ? refs.length - 1 : hi, low = hi < 0 ? top : Math.max(0, hi - 1);
    const x = top === low ? 1 : clamp(Math.log(rpm / refs[low]) / Math.log(refs[top] / refs[low]));
    this.engine.forEach((e, i) => {
      const w = i === top ? x : i === low ? 1 - x : 0;
      set(e.src.playbackRate, rpm / e.ref, .015);
      set(e.out.gain, w * 2.1 * (.42 + .4 * this.load) * (.95 + .4 * r) * spec.sound.loud);
      set(e.tone.frequency, (900 + 3200 * r + 9000 * this.load * (.35 + r)) * spec.sound.bright);
    });
    if (spec.sound.pops) this.overrun(car, r, t, dt);
    set(this.intake.g.gain, .04 * this.load * r); set(this.intake.f.frequency, 350 + 1500 * r);
    set(this.whine.osc.frequency, spec.id === 'trackhawk' ? rpm * .42 : 900 + rpm * .8);
    set(this.whine.g.gain, spec.sound.whistle * this.load * r * r * .03, .08);
    set(this.wind.g.gain, Math.min(.5, (v / 90) ** 2 * .5)); set(this.wind.f.frequency, 350 + v * 9);
    set(this.road.g.gain, car.grounded ? Math.min(.35, v * .006) : 0);
    const slide = car.slideSound, off = car.wheels.some(x => x.grounded && !x.paved);
    set(this.skid.g.gain, slide * .5, .05); set(this.skid2.g.gain, slide * slide * .28, .05);
    set(this.skid.f.frequency, 760 + Math.min(420, v * 9) + Math.sin(t * 23) * 25);
    set(this.dirt.g.gain, off ? Math.min(.6, v * .03) : 0);
  }

  // Exhaust pops: a bang or two just after lifting off at high revs, then an uneven crackle that dies away.
  // Timed in seconds, so it is the same at any frame rate.
  overrun(car, r, t, dt) {
    const pedal = car.pedal ?? car.throttle;
    if (pedal > .6 && r > .45) this.heat = Math.min(1, (this.heat ?? 0) + dt * 1.6);
    else if (pedal > .15) this.heat = Math.max(0, (this.heat ?? 0) - dt * .5);
    const lifted = pedal < .08 && (this.lastPedal ?? 0) >= .08, up = car.gear > (this.lastGear ?? car.gear);
    this.lastPedal = pedal; this.lastGear = car.gear;
    if (up && pedal > .75 && r > .6) this.pop(t + .03, .55);
    if (lifted && this.heat > .35 && r > .5) { // the bang
      this.pop(t + .09 + Math.random() * .05, .75 + .25 * r);
      if (Math.random() < .6) this.pop(t + .22 + Math.random() * .1, .6);
      this.nextPop = t + .32;
    }
    if (pedal < .08 && this.heat > .05 && r > .3) {
      if (t >= (this.nextPop ?? 0)) {
        const burst = Math.random() < .3 ? 3 : 1; let at = t + .01; // sometimes a quick stutter
        for (let i = 0; i < burst; i++) { this.pop(at, (.16 + .4 * Math.random() ** 2) * (.4 + .6 * this.heat)); at += .035 + Math.random() * .04; }
        this.nextPop = at + .05 - Math.log(1 - Math.random()) * (.13 + .4 * (1 - this.heat));
      }
      this.heat = Math.max(0, this.heat - dt * .55);
    }
  }

  // Each pop is a pressure spike ringing down the exhaust pipe with a short burst of noise.
  makePops() {
    const c = this.ctx, rate = c.sampleRate, base = this.spec.id === 'svj' ? 150 : this.spec.id === 'trackhawk' ? 88 : 112;
    this.pops = Array.from({ length: 10 }, () => {
      const n = Math.floor(rate * .22), b = c.createBuffer(1, n, rate), d = b.getChannelData(0), tune = base * (.88 + Math.random() * .24);
      const modes = [[1, 1, .038], [2.1, .7, .026], [3.7, .5, .017], [6.3, .32, .011], [10.4, .2, .007]].map(([f, a, k]) => [tune * f * (.96 + Math.random() * .08), a * (.7 + Math.random() * .6), k]);
      let low = 0, peak = 0;
      for (let i = 0; i < n; i++) {
        const t = i / rate, rise = Math.min(1, t / .0007); let v = 0;
        for (const [f, a, k] of modes) v += a * Math.sin(2 * Math.PI * f * t) * Math.exp(-t / k);
        low += (Math.random() * 2 - 1 - low) * (.12 + .5 * Math.exp(-t / .008)); // noise that darkens as it fades
        v = Math.tanh((v + low * 1.9 * Math.exp(-t / .016)) * 1.5) * rise * Math.min(1, (n - i) / (rate * .02)); d[i] = v; peak = Math.max(peak, Math.abs(v));
      }
      for (let i = 0; i < n; i++) d[i] /= peak;
      return b;
    });
  }
  pop(at, level) {
    const c = this.ctx, s = c.createBufferSource(), g = c.createGain(), f = c.createBiquadFilter();
    s.buffer = this.pops[Math.floor(Math.random() * this.pops.length)]; s.playbackRate.value = .9 + Math.random() * .25;
    f.type = 'lowpass'; f.frequency.value = 1400 + level * 6500; g.gain.value = level * .95; // quiet pops are duller
    s.connect(f).connect(g).connect(this.cabin); s.start(Math.max(at, c.currentTime));
  }

  hit(force) {
    if (!this.ctx) return;
    const c = this.ctx, s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain(), t = c.currentTime;
    s.buffer = this.noise; f.type = 'lowpass'; f.frequency.value = 260 + force * 90;
    g.gain.setValueAtTime(clamp(force / 9) * 1.3, t); g.gain.exponentialRampToValueAtTime(.001, t + .35);
    s.connect(f).connect(g).connect(this.cabin); s.start(t, Math.random() * 2, .4);
  }
  pause() { this.ctx?.suspend(); }
}
