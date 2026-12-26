// Synthesised sound. The engine is short loops of exhaust pulses, crossfaded by engine speed.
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
    this.engine = [.18, .5, .95].map(f => {
      const c = this.ctx, src = c.createBufferSource(), tone = c.createBiquadFilter(), out = c.createGain(), ref = f * spec.redline;
      src.buffer = this.loop(spec, ref); src.loop = true; tone.type = 'lowpass'; out.gain.value = 0;
      src.connect(tone).connect(out).connect(this.cabin); src.start();
      return { src, tone, out, ref };
    });
  }

  // Twelve engine cycles, each cylinder firing with its own strength, ringing through the exhaust.
  loop({ sound: s }, rpm) {
    const rate = this.ctx.sampleRate, cycles = 12, len = Math.round(cycles * 120 / rpm * rate), x = new Float32Array(len);
    const each = Array.from({ length: s.cylinders }, (_, i) => ({ a: 1 + s.uneven * Math.sin(i * 2.4 + 1) * 1.6, t: s.uneven * .16 * Math.sin(i * 3.9) }));
    for (let k = 0; k < cycles; k++) each.forEach((c, i) => {
      const at = Math.floor((k + (i + c.t + 1) / s.cylinders) / cycles * len), a = c.a * (.93 + Math.random() * .14);
      const width = rate * .0011 / s.bright;
      for (let j = 0; j < width * 7; j++) x[(at + j) % len] += a * (Math.exp(-j / width) - .55 * Math.exp(-j / (width * 1.9))) * (1 + (Math.random() - .5) * .35);
    });
    const out = new Float32Array(len);
    for (const [f, r, g] of [[s.body, .985, .1], [s.body * 2.7, .975, .1], [s.body * 6.1, .95, .12 * s.bright], [s.body * 13, .9, .1 * s.bright]]) {
      const b = 2 * r * Math.cos(2 * Math.PI * f / rate); let y1 = 0, y2 = 0;
      for (let pass = 0; pass < 2; pass++) for (let i = 0; i < len; i++) { // second pass makes the loop seamless
        const y = x[i] + b * y1 - r * r * y2; y2 = y1; y1 = y; if (pass) out[i] += y * g;
      }
    }
    let mean = 0, power = 0; for (const v of out) mean += v / len;
    for (let i = 0; i < len; i++) { out[i] += x[i] * .5 - mean; power += out[i] ** 2 / len; }
    const buf = this.ctx.createBuffer(1, len, rate), d = buf.getChannelData(0), k = .55 / Math.sqrt(power);
    for (let i = 0; i < len; i++) d[i] = Math.tanh(out[i] * k) * .6;
    return buf;
  }

  update(car, inside, volume) {
    if (!this.ctx) return;
    const t = this.ctx.currentTime, set = (p, v, k = .03) => p.setTargetAtTime(v, t, k);
    const { rpm, throttle, spec } = car, r = rpm / spec.redline, v = car.vel.length(), wob = 1 + Math.sin(t * 31) * .004;
    set(this.master.gain, volume * 1.5); set(this.cabin.frequency, inside ? 2600 : 18000, .1);
    this.load = (this.load ?? 0) + (throttle - (this.load ?? 0)) * .2;
    const w = [clamp(1 - (r - .18) / .32), 0, clamp((r - .5) / .4)]; w[1] = clamp(1 - w[0] - w[2]);
    this.engine.forEach((e, i) => {
      set(e.src.playbackRate, rpm / e.ref * wob, .015);
      set(e.out.gain, Math.sqrt(w[i]) * (.42 + .4 * this.load) * (.95 + .4 * r) * spec.sound.loud);
      set(e.tone.frequency, (500 + 2600 * r + 7500 * this.load * (.35 + r)) * spec.sound.bright);
    });
    // Crackles from the exhaust when lifting off at high revs.
    if (throttle > .5) this.hot = 1; else this.hot = Math.max(0, (this.hot ?? 0) - .012);
    if (spec.sound.pops && throttle < .05 && this.hot > .1 && r > .4 && Math.random() < .16 * this.hot) this.pop(r);
    set(this.intake.g.gain, .1 * this.load * r); set(this.intake.f.frequency, 350 + 1500 * r);
    set(this.whine.osc.frequency, spec.id === 'trackhawk' ? rpm * .42 : 900 + rpm * .8);
    set(this.whine.g.gain, spec.sound.whistle * this.load * r * r * .05, .08);
    set(this.wind.g.gain, Math.min(.5, (v / 90) ** 2 * .5)); set(this.wind.f.frequency, 350 + v * 9);
    set(this.road.g.gain, car.grounded ? Math.min(.35, v * .006) : 0);
    const slide = car.slideSound, off = car.wheels.some(x => x.grounded && !x.paved);
    set(this.skid.g.gain, slide * .5, .05); set(this.skid2.g.gain, slide * slide * .28, .05);
    set(this.skid.f.frequency, 760 + Math.min(420, v * 9) + Math.sin(t * 23) * 25);
    set(this.dirt.g.gain, off ? Math.min(.6, v * .03) : 0);
  }

  pop(r) {
    const c = this.ctx, s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain(), t = c.currentTime + Math.random() * .03;
    s.buffer = this.noise; f.type = 'bandpass'; f.frequency.value = 260 + Math.random() * 900; f.Q.value = 1.1;
    g.gain.setValueAtTime((.35 + Math.random() * .7) * (.5 + r * .6), t); g.gain.exponentialRampToValueAtTime(.001, t + .05 + Math.random() * .05);
    s.connect(f).connect(g).connect(this.cabin); s.start(t, Math.random() * 2, .12);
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
