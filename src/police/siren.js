// The siren, in one place. THIS IS THE FILE TO CHANGE when the real recording arrives.
//
// For now it is made here, from two tones that sweep up and down through the kind of horn a siren has. To use recordings instead, put them in this folder as wail.mp3 and yelp.mp3
// (or .wav, .ogg, .m4a): mono, one siren only without engine or traffic, 5 to 20 seconds that begin and end at the same point of the sweep so that they can go round and round. One of the two is enough.
const FILES = import.meta.glob('./*.{mp3,wav,ogg,m4a}', { query: '?url', import: 'default', eager: true }), fileOf = name => Object.entries(FILES).find(([k]) => k.startsWith(`./${name}.`))?.[1];
const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), loaded = {};
const load = async (ctx, name) => { const url = fileOf(name); if (!url || loaded[name] !== undefined) return; loaded[name] = null; try { loaded[name] = await ctx.decodeAudioData(await (await fetch(url)).arrayBuffer()); } catch (e) { console.error('A siren could not be read', e); } };

// How high the siren sounds at a moment: a slow wail, or a quick yelp for when they are close.
const pitch = (t, yelp) => { const p = yelp ? t * 3.1 % 1 : t * .24 % 1, up = yelp ? .55 : .38, x = p < up ? p / up : 1 - (p - up) / (1 - up); return 560 + 880 * (x * x * (3 - 2 * x)); };

export class Siren {
  constructor(sound) {
    const c = this.ctx = sound.ctx; load(c, 'wail'); load(c, 'yelp'); this.out = c.createGain(); this.dull = c.createBiquadFilter(); this.pan = c.createStereoPanner(); this.out.gain.value = 0; this.dull.type = 'lowpass'; this.dull.connect(this.out).connect(this.pan).connect(sound.outer);
    const horn = c.createBiquadFilter(), body = c.createBiquadFilter(); horn.type = 'bandpass'; horn.frequency.value = 1500; horn.Q.value = .7; body.type = 'peaking'; body.frequency.value = 2600; body.gain.value = 5; horn.connect(body).connect(this.dull);
    this.tones = [1, 1.004].map((by, i) => { const o = c.createOscillator(), g = c.createGain(); o.type = i ? 'square' : 'sawtooth'; g.gain.value = i ? .28 : .4; o.connect(g).connect(horn); o.start(); return { o, by, g }; }); this.phase = Math.random() * 4; this.away = 1e3; this.pull = 0; this.tape = null;
  }
  // Heard from (x, z) metres away with `right` as the way to the right ear.
  update(on, x, z, d, right, dt, covered, yelp) {
    const c = this.ctx, t = c.currentTime, set = (p, v, k = .04) => p.setTargetAtTime(v, t, k); if (dt > 0) { this.pull += (clamp((this.away - d) / dt, -90, 90) - this.pull) * Math.min(1, dt * 6); this.phase += dt; } this.away = d; const bend = clamp(340 / (340 - this.pull), .78, 1.35);
    const kind = yelp && loaded.yelp || !loaded.wail ? 'yelp' : 'wail', tape = loaded[kind]; if (tape && this.tape?.buffer !== tape) { this.tape?.stop(); this.tape = c.createBufferSource(); this.tape.buffer = tape; this.tape.loop = true; this.tape.connect(this.dull); this.tape.start(); for (const o of this.tones) o.g.gain.value = 0; }
    if (this.tape) set(this.tape.playbackRate, bend); else for (const { o, by } of this.tones) set(o.frequency, pitch(this.phase, yelp) * by * bend, .012);
    set(this.out.gain, on ? .5 / (1 + (Math.max(0, d - 4) / 22) ** 1.25) * (1 + covered * .6) : 0, on ? .05 : .15); set(this.dull.frequency, 900 + 9000 / (1 + d / 60)); set(this.pan.pan, clamp((x * right.x + z * right.z) / (d + 3), -.8, .8));
  }
  stop() { this.out.gain.setTargetAtTime(0, this.ctx.currentTime, .1); this.gone ??= setTimeout(() => { for (const { o } of this.tones) o.stop(); this.tape?.stop(); this.out.disconnect(); this.pan.disconnect(); }, 600); }
}
