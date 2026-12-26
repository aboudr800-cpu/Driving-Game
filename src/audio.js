// Engines are real recordings held at fixed engine speeds (see CREDITS.md), blended as the revs change.
// Tyres, wind and knocks are synthesised.
const LOOPS = Object.entries(import.meta.glob('./engines/*.wav', { query: '?inline', import: 'default', eager: true }))
  .map(([path, data]) => { const [, car, rpm] = path.match(/(\w+)-(\d+)\.wav$/); return { car, ref: +rpm, data }; })
  .sort((a, b) => a.ref - b.ref);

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
    this.engine = LOOPS.filter(l => l.car === spec.id).map(({ ref, data }) => {
      const c = this.ctx, src = c.createBufferSource(), tone = c.createBiquadFilter(), out = c.createGain();
      src.buffer = readWav(c, data); src.loop = true; tone.type = 'lowpass'; out.gain.value = 0;
      src.connect(tone).connect(out).connect(this.cabin); src.start(0, Math.random() * src.buffer.duration);
      return { src, tone, out, ref };
    });
  }

  update(car, inside, volume) {
    if (!this.ctx) return;
    const t = this.ctx.currentTime, set = (p, v, k = .03) => p.setTargetAtTime(v, t, k);
    const { rpm, throttle, spec } = car, r = rpm / spec.redline, v = car.vel.length(), wob = 1 + Math.sin(t * 31) * .004;
    set(this.master.gain, volume * .85); set(this.cabin.frequency, inside ? 2600 : 18000, .1);
    this.load = (this.load ?? 0) + (throttle - (this.load ?? 0)) * .2;
    // Fade between the two recordings either side of the current engine speed.
    const refs = this.engine.map(e => e.ref), hi = refs.findIndex(x => x > rpm), top = hi < 0 ? refs.length - 1 : hi, low = hi < 0 ? top : Math.max(0, hi - 1);
    const x = top === low ? 1 : clamp(Math.log(rpm / refs[low]) / Math.log(refs[top] / refs[low]));
    this.engine.forEach((e, i) => {
      const w = i === top ? x : i === low ? 1 - x : 0;
      set(e.src.playbackRate, rpm / e.ref * wob, .015);
      set(e.out.gain, Math.sqrt(w) * 2.1 * (.42 + .4 * this.load) * (.95 + .4 * r) * spec.sound.loud);
      set(e.tone.frequency, (900 + 3200 * r + 9000 * this.load * (.35 + r)) * spec.sound.bright);
    });
    // Crackles from the exhaust when lifting off at high revs.
    if (throttle > .5) this.hot = 1; else this.hot = Math.max(0, (this.hot ?? 0) - .012);
    if (spec.sound.pops && throttle < .05 && this.hot > .1 && r > .4 && Math.random() < .16 * this.hot) this.pop(r);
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
