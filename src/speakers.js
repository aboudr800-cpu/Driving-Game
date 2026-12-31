// What the car's own speakers and its cabin do to the music. YouTube's player keeps its sound to itself, so only the radio and the driver's own songs come through here.
// `sub`: decibels of deep bass at `deep` Hz. `floor`: nothing below this many Hz. `body`: where the doors ring, and how much. `top`: how far the highs are softened.
// `drive`: how soon small speakers start to strain. `room`: how much comes back off the glass and seats. `airy`: how much of the car is open to the outside. `trim`: evens out loudness.
export const SYSTEMS = {
  m4: { sub: 5, deep: 58, floor: 28, body: [170, 2.5, .9], top: -3.5, drive: .1, room: .34, airy: 0, trim: -1.7 },
  svj: { sub: 3, deep: 72, floor: 42, body: [210, 3, 1], top: -3, drive: .15, room: .28, airy: .6, trim: -0.7 },
  huracan: { sub: 3, deep: 70, floor: 42, body: [205, 3, 1], top: -3, drive: .13, room: .37, airy: 0, trim: -1.3 },
  trackhawk: { sub: 8, deep: 50, floor: 24, body: [150, 2, .8], top: -4, drive: .12, room: .42, airy: 0, trim: -2.4 },
  mclaren: { sub: 3, deep: 70, floor: 42, body: [200, 3, 1], top: -3, drive: .12, room: .36, airy: 0, trim: -1.3 },
  gt2rs: { sub: 3.5, deep: 66, floor: 40, body: [190, 3, 1], top: -3.5, drive: .14, room: .38, airy: 0, trim: -1.4 },
  nismo: { sub: 3, deep: 78, floor: 52, body: [230, 4, 1.1], top: -6, drive: .25, room: .36, airy: 0, right: true, trim: -1.4 },
  rx7: { sub: 7, deep: 56, floor: 32, body: [180, 3, .9], top: -3.5, drive: .2, room: .38, airy: 0, right: true, trim: -2.6 },
  nascar: { sub: 0, deep: 90, floor: 190, body: [950, 6, .8], top: -9, drive: .8, room: .5, airy: .7, trim: 1 },
  gtd: { sub: 6, deep: 55, floor: 30, body: [170, 2.5, .9], top: -3.5, drive: .12, room: .36, airy: 0, trim: -1.9 },
};
const mix = (a, b, k) => a + (b - a) * k, dB = v => 10 ** (v / 20);

// How everything is set for a car (`s`), from the seat or outside, with the window this far open, at this strength. At 0 the music comes through untouched.
export function settings(s, inside, open, k) {
  const air = Math.max(open, s.airy), out = inside ? 0 : k;
  return { floor: 10 * (s.floor / 10) ** k, sub: k * (s.sub - (inside ? 2 * air : 0)), body: k * s.body[1], top: k * s.top, room: k * s.room * (inside ? 1 - .5 * air : .15), drive: k * s.drive,
    door: 20000 * ((420 * 13 ** air) / 20000) ** out, across: out * .5, near: inside ? k * .9 : 0, late: inside ? k * .0006 : 0, level: dB(k * s.trim) * mix(1, .38 + .37 * air, out) };
}

// The first bounces inside a car: a handful within 25 thousandths of a second, softer and duller each time, different for each ear.
function bounces(c) {
  const n = Math.round(c.sampleRate * .06), b = c.createBuffer(2, n, c.sampleRate), taps = [[[2.3, .7], [4.1, -.5], [6.7, .42], [9.8, .3], [13.9, -.24], [19.5, .17]], [[2.9, .66], [4.8, .48], [7.4, -.4], [11.2, .3], [15.1, .22], [22.3, -.15]]];
  taps.forEach((list, ch) => { const d = b.getChannelData(ch); for (const [ms, g] of list) { const at = ms / 1000 * c.sampleRate, w = c.sampleRate * (.00005 + ms * .000012); let sum = 0; const from = Math.max(0, Math.floor(at - 4 * w)), to = Math.min(n - 1, Math.ceil(at + 4 * w)); for (let i = from; i <= to; i++) sum += Math.exp(-(((i - at) / w) ** 2) / 2); for (let i = from; i <= to; i++) d[i] += g * Math.exp(-(((i - at) / w) ** 2) / 2) / sum; } }); return b;
}
// Bass can lift loud music past full scale, so the curve reaches to three times that instead of cutting it off hard.
const REACH = 3, strain = drive => { const n = 2049, a = new Float32Array(n), g = 1 + drive * 3; for (let i = 0; i < n; i++) { const x = (i / (n - 1) * 2 - 1) * REACH; a[i] = drive < .01 ? x : Math.tanh(x * g + drive * .12) / g - Math.tanh(drive * .12) / g; } return a; };

// Bass, treble and the rest, as set on the dash or in the settings. Everything at 0 changes nothing.
export class Tone {
  constructor(c, to) {
    const eq = (type, f, q) => { const b = c.createBiquadFilter(); b.type = type; b.frequency.value = f; if (q) b.Q.value = q; return b; }; this.ctx = c; this.in = this.sub = eq('peaking', 45, .9); this.bass = eq('lowshelf', 150); this.mids = eq('peaking', 900, .6); this.treble = eq('highshelf', 4500); this.pan = c.createStereoPanner(); this.out = c.createGain();
    this.sub.connect(this.bass).connect(this.mids).connect(this.treble).connect(this.pan).connect(this.out).connect(to);
  }
  // `v`: sub, bass, mids and treble in decibels, balance from -1 (left) to 1, and speedLoud, how much louder it gets with speed (metres per second).
  update(v, speed) {
    const t = this.ctx.currentTime, to = (p, x) => { if (Math.abs((p.aim ?? NaN) - x) < 1e-3) return; p.aim = x; p.setTargetAtTime(x, t, .05); }; for (const k of ['sub', 'bass', 'mids', 'treble']) to(this[k].gain, v[k]); to(this.pan.pan, v.balance);
    to(this.out.gain, Math.round((1 + v.speedLoud * Math.min(1, speed / 70)) * 50) / 50);
  }
}

export class Speakers {
  constructor(c, from, to) {
    const eq = (type, f, q) => { const b = c.createBiquadFilter(); b.type = type; b.frequency.value = f; if (q) b.Q.value = q; return b; }, gain = v => { const g = c.createGain(); g.gain.value = v; return g; };
    this.ctx = c; this.floor = eq('highpass', 10, -3); this.sub = eq('peaking', 60, .8); this.body = eq('peaking', 180, 1); this.top = eq('highshelf', 4200); this.fit = gain(1 / REACH); this.shape = c.createWaveShaper(); this.door = eq('lowpass', 20000, -3); this.out = gain(1);
    from.connect(this.floor).connect(this.sub).connect(this.body).connect(this.top).connect(this.fit).connect(this.shape);
    // Left and right: the nearer speaker a touch louder and sooner. From outside the car both blend into one.
    const split = c.createChannelSplitter(2), join = c.createChannelMerger(2); this.side = [0, 1].map(i => { const wait = c.createDelay(.01), own = gain(1), other = gain(0); split.connect(wait, i); wait.connect(own); wait.connect(other); own.connect(join, 0, i); other.connect(join, 0, 1 - i); return { wait, own, other }; });
    const two = gain(1); two.channelCount = 2; two.channelCountMode = 'explicit'; this.shape.connect(two).connect(split); join.connect(this.door);
    this.room = gain(0); const box = c.createConvolver(); box.normalize = false; box.buffer = bounces(c); join.connect(this.room).connect(box).connect(this.door); this.door.connect(this.out).connect(to);
  }
  update(id, inside, open, k) {
    const s = SYSTEMS[id] ?? SYSTEMS.m4, key = [id, inside, Math.round(open * 50), k].join(); if (key === this.key) return; const first = !this.key; this.key = key;
    const v = settings(s, inside, open, k), t = this.ctx.currentTime, to = (p, x) => first ? p.setValueAtTime(x, t) : p.setTargetAtTime(x, t, .06);
    to(this.floor.frequency, v.floor); to(this.sub.frequency, s.deep); to(this.sub.gain, v.sub); to(this.body.frequency, s.body[0]); to(this.body.Q, s.body[2]); to(this.body.gain, v.body); to(this.top.gain, v.top); to(this.room.gain, v.room); to(this.door.frequency, Math.min(20000, v.door)); to(this.out.gain, v.level);
    if (this.drive !== v.drive) { this.drive = v.drive; this.shape.curve = strain(v.drive); }
    this.side.forEach((e, i) => { const near = i === (s.right ? 1 : 0); to(e.own.gain, dB(near ? v.near / 2 : -v.near / 2) * (1 - v.across)); to(e.other.gain, v.across); to(e.wait.delayTime, near ? 0 : v.late); });
  }
}
