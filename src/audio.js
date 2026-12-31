// Engines are built from real recordings, one loop per engine speed (see CREDITS.md), blended as the revs change.
// Each car has one set of loops for pulling and one for slowing down.
// The SVJ's, the M4's, the Porsche's and the Trackhawk's are the turns of a real one's engine, recorded outside, laid end to end; see tools/build_turns.py. Their cabins are the same, muffled.
// The McLaren's is rebuilt from measurements of real recordings, one inside the car and one outside.
// The SVJ's idle is a recording played as it is. Tyres, wind and knocks are synthesised.
import { overrun } from './overrun.js';
import REAL from './pops/real.json'; // cars with backfires of their own, and how long each lasts before its tail
import MCLAREN from './engines/mclaren.json';
import { buildLoop, RATE } from './engineLoops.js';
import Forge from './forge.js?worker&inline';
import { bytes } from './bytes.js';
import { once, until } from './stock.js';
import { Turbo, TURBOS } from './turbo.js';
import { Valley } from './echo.js';
import CITY from './ambience/city.mp3?inline';
import TYRES from './ambience/tyres.mp3?inline';
import DIESEL from './ambience/diesel.mp3?inline';

// Backfires: the Lamborghini's own, small to big; and for the other cars a crack with a low boom under it.
const POPS = { svj: [], huracan: [], m4: [], mclaren: [], gt2rs: [], nismo: [], rx7: [], nascar: [], gtd: [], gtd1: [], trackhawk: [], viper: [], boom: [], other: [] };
for (const [path, data] of Object.entries(import.meta.glob('./pops/*.wav', { query: '?inline', import: 'default', eager: true })).sort()) POPS[path.match(/(svj|huracan|m4|gt2rs|nismo|rx7|nascar|gtd1|gtd|trackhawk|viper|mclaren|boom)-/)?.[1] ?? 'other'].push(clip(data));

// The loops are plain 16-bit mono WAVs, so reading them directly keeps the loop points exact.
function samples(raw) {
  const view = new DataView(raw.buffer); if (raw.length < 44 || view.getUint32(0) !== 0x52494646) throw new Error('not a sound file'); // some servers answer with a page instead
  const n = (raw.length - 44) >> 1, data = new Float32Array(n), whole = new Int16Array(raw.buffer, 44, n);
  for (let i = 0; i < n; i++) data[i] = whole[i] / 32768;
  return { data, rate: view.getUint32(24, true) };
}
// One recording. `made` is empty until it has been fetched.
function clip(from, rpm) { return { from, rpm, made: null, async fetch() { this.made ??= { ...samples(await bytes(from)), rpm }; }, play(ctx) { const { data, rate } = this.made; if (!this.buffer) { this.buffer = ctx.createBuffer(1, data.length, rate); this.buffer.copyToChannel(data, 0); } return this.buffer; } }; }

const clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));
const ROAR = { svj: 3, huracan: 3, m4: 3, gt2rs: 3, nismo: 3, rx7: 3, nascar: 3, gtd: 3, gtd1: 3, trackhawk: 3, viper: 3, mclaren: 4 }; // the same for the cars with backfires of their own
const BANG = 2.9; // how loud a full backfire is; the engine flat out peaks at about .7

const MEASURED = { svj: {}, huracan: {}, m4: {}, trackhawk: {}, mclaren: MCLAREN, gt2rs: {}, nismo: {}, rx7: {}, nascar: {}, gtd: {}, gtd1: {}, viper: {}, explorer: {} }, built = {};
// Real idles, heard whenever the engine is near that speed: the same loop for both views, with or without gas.
const IDLES = {}; for (const [path, data] of Object.entries(import.meta.glob('./engines/idle/*.wav', { query: '?inline', import: 'default', eager: true }))) { const [, id, rpm] = path.match(/(\w+)-(\d+)\.wav$/); IDLES[id] = clip(data, +rpm); }
const idles = id => IDLES[id] ? [false, true].flatMap(inside => [false, true].map(off => ({ inside, off, raw: true, own: IDLES[id], get made() { return this.own.made; } }))) : [];
const TURNS = {}; for (const t of Object.entries(import.meta.glob(['./engines/*/*.wav', '!./engines/idle/*'], { query: '?inline', import: 'default', eager: true })).map(([path, data]) => { const [, car, kind, rpm] = path.match(/(\w+)\/(\w+)-(\d+)\.wav$/); return Object.assign(clip(data, +rpm), { car, kind }); }).sort((a, b) => a.rpm - b.rpm)) (TURNS[t.car] ??= []).push(t);
const turns = id => [false, true].flatMap(inside => [false, true].flatMap(off => (TURNS[id] ?? []).filter(t => t.kind === 'idle' || (t.kind === 'off') === off).map(own => ({ inside, off, turns: true, own, get made() { return own.made; } }))));
const jobs = id => built[id] ??= idles(id).concat(turns(id), Object.entries(MEASURED[id]).flatMap(([view, m]) => m.loops.map((l, i) => ({ inside: view === 'inside', off: l.off, recipe: { l, phase: m.phase, seed: i + 1 }, make() { this.made ??= buildLoop(l, m.phase, i + 1); } }))));
// Everything recorded that a car needs, each once: its loops, its backfires (its own, or the common ones) and its turbo.
const TURBO = Object.fromEntries(Object.entries(TURBOS).map(([id, list]) => [id, list.map(from => clip(from))])), bangs = id => REAL[id] ? [id] : ['other', 'boom'];
const clips = id => [...new Set(jobs(id).flatMap(j => j.own ?? [])), ...bangs(id).flatMap(k => POPS[k]), ...(TURBO[id] ?? [])], pause = () => new Promise(r => setTimeout(r, 4));
export const soundFiles = id => MEASURED[id] ? clips(id).map(c => c.from) : [];
// The loops that are worked out are made beside the game (forge.js), or here a little at a time where the browser will not have that or it falls silent.
async function forge(list) {
  const done = await new Promise(end => {
    let hand, left = list.length, slow; const stop = ok => { clearTimeout(slow); hand?.terminate(); end(ok); }, watch = () => { clearTimeout(slow); slow = setTimeout(stop, 4e3, false); };
    try { hand = new Forge(); } catch { end(false); return; }
    hand.onerror = e => { e.preventDefault?.(); stop(false); }; hand.onmessage = ({ data: { n, data, rpm } }) => { list[n].made ??= { data, rpm }; if (--left) watch(); else stop(true); }; watch(); list.forEach((j, n) => hand.postMessage({ n, ...j.recipe }));
  });
  if (!done) for (const j of list) if (!j.made) { j.make(); await pause(); }
}
// Gets a car's sounds ready to be played, while the one before it is still heard. Resolves to whether they are; asking again after a failure fetches only what is missing.
const ask = once('sounds', async id => {
  const worked = jobs(id).filter(j => j.recipe && !j.made), list = clips(id).filter(c => !c.made), inside = list[0]?.from.startsWith('data:'); // unpacked from the page itself, one after the other
  await Promise.all([worked.length ? forge(worked) : null, ...(inside ? [(async () => { for (const c of list) { await c.fetch(); await pause(); } })()] : list.map(c => c.fetch()))]);
});
export async function prepare(id) { return !MEASURED[id] || ask(id); }
// Which recording a car speaks with. The Mustang has two: its look says which. The newer one idles faster and is let go sooner than the car in the game, so its
// engine speeds are read off a scale of their own: [the car's idle, the recording's, a speed near the top, the recording's].
const SCALE = { gtd: [694, 855, 7450, 6900], trackhawk: [700, 799, 6200, 6100], viper: [800, 697, 6500, 6500], explorer: [700, 900, 6600, 6600] };
export const voiceOf = spec => spec.voice ?? (spec.id === 'gtd' && spec.look?.voice === 1 ? 'gtd1' : spec.id);
export const tuneOf = (voice, rpm) => { const s = SCALE[voice]; return s ? Math.max(200, s[1] + (rpm - s[0]) * (s[3] - s[1]) / (s[2] - s[0])) : rpm; };
const heard = id => !MEASURED[id] || jobs(id).every(j => j.made) && clips(id).every(c => c.made);
// Sounds that belong to no car. How long each is before it repeats. Fetched at the start, so they are here when the engine starts.
const AROUND = { calm: { from: CITY, whole: 26 }, roar: { from: TYRES, whole: 4 }, truck: { from: DIESEL, whole: 5.2046 } }, around = once('sound', async key => { AROUND[key].raw ??= await bytes(AROUND[key].from); });
export const prepareAround = () => { for (const key in AROUND) around(key); };

const THUNDER = import.meta.glob('./ambience/thunder-*.mp3', { query: '?inline', import: 'default' });
// Thunder `away` metres off: a sharp crack close by, a dull roll from afar, for air swallows the high notes first. Kept well under the engine. Never the same recording twice running.
export function thunderFor(away, dice, last) {
  const takes = (away < 1100 ? ['near-0', 'near-1', 'near-2'] : ['far-0', 'far-1', 'near-1']).filter(k => k !== last);
  return { take: takes[Math.min(takes.length - 1, Math.floor(dice * takes.length))], loud: 1.1 / (1 + away / 1100), top: Math.max(350, 9000 * Math.exp(-away / 800)) };
}

// How much of the outside is heard from the seat, 0 to 1: the window, and in a car without a roof a good part of it always.
export const heardOpen = (spec, window) => { const bare = spec.sound.airy ?? 0; return bare + (1 - bare) * window; };

// How dull a shut cabin makes the sound: where the high notes stop, in Hz. `sealed` below 1 is a better sealed car; an open window undoes it.
export const dullness = (spec, from, by, open) => from * (spec.sound.sealed ?? 1) ** (1 - open) * by ** open;
// A supercharger's whine follows the engine: these many times its speed, how sharp each tone is, and its share of the cut.
export const WHINE = [[12, 6, .6], [30, 7, 1], [54, 3, 1]];

export class Sound {
  hush(on) { this.hushed = on; if (this.gate) this.gate.gain.setTargetAtTime(on ? 0 : 1, this.ctx.currentTime, .04); }
  start(spec, volume) {
    if (this.ctx) { this.ctx.resume(); return; }
    const c = this.ctx = new (window.AudioContext || window.webkitAudioContext)();
    this.master = c.createGain(); this.master.gain.value = volume;
    const comp = c.createDynamicsCompressor(); comp.threshold.value = -14; comp.ratio.value = 5;
    this.cabin = c.createBiquadFilter(); this.cabin.type = 'lowpass'; this.cabin.frequency.value = 18000;
    // Loud peaks are rounded off at the very end instead of clipping.
    const soft = c.createWaveShaper(), half = c.createGain(); half.gain.value = 1 / 3; soft.oversample = '2x'; soft.curve = Float32Array.from({ length: 4097 }, (_, i) => { const x = (i / 2048 - 1) * 3, a = Math.abs(x); return a < .7 ? x : Math.sign(x) * (.7 + .29 * Math.tanh((a - .7) / .29)); });
    this.post = c.createGain(); comp.connect(this.post).connect(this.master).connect(half).connect(soft).connect(this.gate = c.createGain()).connect(c.destination); this.gate.gain.value = this.hushed ? 0 : 1;
    // Music goes past the main volume, which has its own slider, and through a limiter, so it can be loud without breaking up.
    const cap = c.createDynamicsCompressor(), even = c.createGain(); cap.threshold.value = -7; cap.knee.value = 3; cap.ratio.value = 20; cap.attack.value = .002; cap.release.value = .12; even.gain.value = .66; this.tunes = c.createGain(); this.tunes.connect(cap).connect(even).connect(half);
    // In a tunnel the walls hand the sound back: fuller, louder, with more boom.
    const room = this.room = c.createBiquadFilter(); room.type = 'peaking'; room.frequency.value = 170; room.Q.value = .6; room.gain.value = 0; this.lift = c.createGain(); this.dip = c.createGain(); room.connect(this.lift).connect(this.dip).connect(comp); this.cabin.connect(room);
    this.outer = c.createGain(); this.outer.connect(this.cabin); // everything out on the road, which a shut window keeps out
    // Tunnel echo: hard early slaps off the walls, then a long dull tail.
    const ir = c.createBuffer(2, c.sampleRate * 4.5, c.sampleRate), wet = c.createConvolver(); this.echo = c.createGain(); this.echo.gain.value = 0;
    for (let ch = 0; ch < 2; ch++) {
      const h = ir.getChannelData(ch); let soft = 0; for (let i = 0; i < h.length; i++) { const t = i / c.sampleRate, k = Math.min(.9, .25 + t * .4); soft += (Math.random() * 2 - 1 - soft) * (1 - k); h[i] = soft * Math.exp(-t * 1.45) * Math.min(1, t * 60) * .8; }
      for (const [ms, a] of [[17, .9], [31, .7], [46, .62], [63, .5], [88, .4], [121, .3]]) h[Math.round((ms + ch * 3.1) * c.sampleRate / 1000)] += a * 3;
      for (let n = 1; n < 18; n++) h[Math.round((n * 45.3 + (ch ? 6 : 0)) * c.sampleRate / 1000)] += 2.9 * .83 ** n * (n & 1 ? 1 : -1); // slap from wall to wall, 15 m apart
    }
    wet.buffer = ir; this.cabin.connect(this.echo).connect(wet).connect(comp);
    this.direct = c.createGain(); this.direct.connect(room); this.direct.connect(this.echo); // already recorded from the seat, so the cabin does not muffle it again
    // Backfires have a way of their own past the compressor, which would flatten them. In a tunnel they ring the most.
    this.bang = c.createGain(); this.shut = c.createBiquadFilter(); this.shut.type = 'lowpass'; this.shut.frequency.value = 18000; const ring = c.createGain(); ring.gain.value = 1.5; this.bang.connect(this.shut).connect(this.post); this.shut.connect(ring).connect(this.echo);
    this.comp = comp;
    const n = c.createBuffer(1, c.sampleRate * 3, c.sampleRate), d = n.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    // The player's taste in engine tone: deeper one way, sharper the other.
    this.taste = [this.cabin, this.direct].map(to => { const low = c.createBiquadFilter(), high = c.createBiquadFilter(); low.type = 'lowshelf'; low.frequency.value = 170; high.type = 'highshelf'; high.frequency.value = 1100; low.connect(high).connect(to); return { low, high }; });
    this.setTone(this.toneTaste ?? 0);
    const noise = (type, freq, q) => {
      const s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain();
      s.buffer = n; s.loop = true; f.type = type; f.frequency.value = freq; f.Q.value = q; g.gain.value = 0;
      s.connect(f).connect(g).connect(this.cabin); s.start(0, Math.random() * 2); return { f, g };
    };
    this.buffet = noise('lowpass', 78, 2.5); this.buffet.g.disconnect(); this.buffet.g.connect(this.direct); this.motor = noise('bandpass', 420, 3); this.motor.g.disconnect(); this.motor.g.connect(this.direct);
    // Wind is a deep rush that swells and sinks, with hardly any hiss in it: twice through the filter.
    this.wind = noise('lowpass', 200, .5); { const soft = c.createBiquadFilter(); soft.type = 'lowpass'; soft.frequency.value = 300; soft.Q.value = .5; this.wind.g.disconnect(); this.wind.g.connect(soft).connect(this.cabin); this.wind.soft = soft; } this.road = noise('lowpass', 170, .5);
    this.skid = noise('bandpass', 950, 7); this.skid2 = noise('bandpass', 1500, 9); this.dirt = noise('bandpass', 300, .6);
    this.intake = noise('bandpass', 700, 1.2);
    const osc = c.createOscillator(); osc.type = 'triangle'; const og = c.createGain(); og.gain.value = 0;
    osc.connect(og).connect(this.cabin); osc.start(); this.whine = { osc, g: og };
    this.noise = n; for (const [key, a] of Object.entries(AROUND)) until(() => around(key)).then(async () => { const b = await c.decodeAudioData(a.raw.buffer); b.whole = a.whole; this[key] = b; this.passing = null; });
    this.setCar(spec);
  }

  // -1 deep to 1 sharp.
  setTone(x) { this.toneTaste = x; this.taste?.forEach(t => { t.low.gain.value = -7 * x; t.high.gain.value = 7 * x; }); }

  setCar(spec) {
    this.spec = spec;
    if (!this.ctx) return;
    this.engine?.stop(); const engine = this.engine = new Engine(this, spec, this.taste[0].low, this.taste[1].low, this.bang); this.turbo?.stop(); this.turbo = this.blowing(spec, this.direct);
    if (!heard(engine.voice)) until(() => prepare(engine.voice), () => this.engine === engine).then(ok => { if (ok && this.engine === engine) this.setCar(spec); }); // silent for now: it starts as soon as its sounds are here
  }

  blowing(spec, to) { return spec.sound.turbo && heard(voiceOf(spec)) ? new Turbo(this.ctx, TURBO[spec.id].map(c => c.play(this.ctx)), to) : null; }

  update(car, inside, volume, covered = 0) {
    this.within = inside; if (!this.ctx) return;
    const t = this.ctx.currentTime, set = (p, v, k = .03) => p.setTargetAtTime(v, t, k), { rpm, spec } = car, r = rpm / spec.redline, v = car.vel.length(), views = this.engine.views, glass = car.window ?? 0, open = Math.max(heardOpen(spec, glass), Math.min(1, (car.ajar ?? 0) * 1.6));
    set(this.master.gain, volume * .78); set(this.cabin.frequency, inside ? dullness(spec, 2600, 5.4, open) : 18000, .1); set(this.outer.gain, inside ? .62 + .63 * open : 1, .08);
    set(this.echo.gain, covered * (inside ? .55 + .85 * open : 1.45), .12); set(this.room.gain, covered * (inside ? 3 + 2 * open : 5.5), .12); set(this.lift.gain, 1 + covered * (inside ? .15 + .15 * open : .35), .12); set(this.post.gain, 1 + covered * (inside ? .06 + .04 * open : .1), .12); set(this.bang.gain, inside ? .95 + .15 * open : 1, .08); set(this.shut.frequency, inside ? dullness(spec, 4200, 4, open) : 18000, .1); this.engine.update(car, inside, 1, open);
    set(this.buffet.g.gain, inside ? glass * Math.min(.85, (v / 45) ** 2 * .7) * (1 + .35 * Math.sin(t * 13) * Math.sin(t * 3.1)) : 0, .06); set(this.motor.g.gain, inside && this.winding ? .09 : 0, .02); const load = this.engine.load;
    this.turbo?.update(car, spec.sound.turbo * (inside ? .85 + .15 * open : 1));
    set(this.intake.g.gain, views ? 0 : .04 * load * r); set(this.intake.f.frequency, 350 + 1500 * r);
    set(this.whine.osc.frequency, 900 + rpm * .8);
    set(this.whine.g.gain, views ? 0 : spec.sound.whistle * load * r * r * .03, .08);
    { const gust = 1 + .22 * Math.sin(t * .83) * Math.sin(t * .37 + 1) + .14 * Math.sin(t * 2.3 + 2 * Math.sin(t * .6)), top = (inside ? 150 + v * 4.4 + open * (180 + v * 5) : 190 + v * 7) * (.9 + .2 * gust); // gusts, and the faster and the more open, the brighter
      set(this.wind.g.gain, Math.min(.62, (v / 90) ** 2 * .9) * (inside ? .55 + 1.3 * open : 1) * (spec.sound.wind ?? 1) * gust, .12); set(this.wind.f.frequency, top, .12); set(this.wind.soft.frequency, top * 1.5, .12); }
    set(this.road.g.gain, car.grounded ? Math.min(.35, v * .006) * (1 + covered * .9) : 0);
    const slide = car.slideSound, off = car.wheels.some(x => x.grounded && !x.paved);
    set(this.skid.g.gain, slide * .5, .05); set(this.skid2.g.gain, slide * slide * .28, .05);
    set(this.skid.f.frequency, 760 + Math.min(420, v * 9) + Math.sin(t * 23) * 25);
    set(this.dirt.g.gain, off ? Math.min(.6, v * .03) : 0);
  }

  // Rock faces throwing the sound back, on the map that has them.
  canyon(walls, right, dt, covered, inside, open) {
    if (!this.ctx) return; if (!this.valley) { this.valley = new Valley(this.ctx, this.comp); const steady = this.ctx.createGain(); steady.gain.value = .7; for (const from of [this.cabin, this.direct]) from.connect(steady); steady.connect(this.valley.in); this.shut.connect(this.valley.in); }
    this.valley.update(walls, right, dt, (1 - covered) * (inside ? .5 + .5 * open : 1) * (this.echoes ?? 1));
  }

  // Friends' cars: their engines, exhausts and tyres, from where they are. `list` holds { id, car, x, z, d } as seen from the ear.
  // `level` is the player's own choice of how loud friends' cars are.
  friends(list, right, dt, covered, level = 1) {
    if (!this.ctx) return; const c = this.ctx, t = c.currentTime, set = (p, v, k = .05) => p.setTargetAtTime(v, t, k); this.far ??= new Map();
    for (const [id, f] of this.far) if (!list.some(o => o.id === id && o.d < 340 && o.car.spec === f.spec)) { f.engine.stop(); f.turbo?.stop(); f.squeal.stop(); f.pan.disconnect(); this.far.delete(id); }
    for (const o of list) {
      let f = this.far.get(o.id); if (!f) {
        if (o.d > 300 || !o.car.spec || !heard(voiceOf(o.car.spec))) continue; const dull = c.createBiquadFilter(), out = c.createGain(), pan = c.createStereoPanner(), squeal = c.createBufferSource(), band = c.createBiquadFilter(), skid = c.createGain(); dull.type = 'lowpass'; out.gain.value = 0; dull.connect(out).connect(pan).connect(this.outer);
        squeal.buffer = this.noise; squeal.loop = true; band.type = 'bandpass'; band.frequency.value = 980; band.Q.value = 7; skid.gain.value = 0; squeal.connect(band).connect(skid).connect(dull); squeal.start(0, Math.random() * 2);
        f = { spec: o.car.spec, dull, out, pan, squeal, skid, d: o.d, pull: 0, engine: new Engine(this, o.car.spec, dull, null, dull), turbo: this.blowing(o.car.spec, dull) }; this.far.set(o.id, f);
      }
      if (dt > 0) f.pull += (clamp((f.d - o.d) / dt, -110, 110) - f.pull) * Math.min(1, dt * 7); f.d = o.d;
      const bend = clamp(340 / (340 - f.pull), .75, 1.45); f.engine.update(o.car, false, bend); f.turbo?.update(o.car, o.car.spec.sound.turbo, bend); set(f.skid.gain, o.car.slideSound * .5); set(f.out.gain, 1.9 * level / (1 + (Math.max(0, o.d - 2) / (14 + 12 * covered)) ** 1.35) * clamp((330 - o.d) / 80) * (1 + covered * .4)); set(f.dull.frequency, 16000 / (1 + o.d / 28)); set(f.pan.pan, clamp((o.x * right.x + o.z * right.z) / (o.d + 2), -.85, .85));
    }
  }

  // Rain on the road or drumming on the roof, wind, and thunder rolling in from `strikes` metres away.
  weather(now, wet, speed, covered, inside, strikes) {
    if (!this.ctx) return; const c = this.ctx, t = c.currentTime, out = 1 - covered, set = (p, v) => p.setTargetAtTime(v, t, .15);
    if (!this.rain) { const mk = (type, f, q, to) => { const s = c.createBufferSource(), b = c.createBiquadFilter(), g = c.createGain(); s.buffer = this.noise; s.loop = true; b.type = type; b.frequency.value = f; b.Q.value = q; g.gain.value = 0; s.connect(b).connect(g).connect(to); s.start(0, Math.random() * 2); return { b, g }; }; this.rain = { hiss: mk('highpass', 2600, .3, this.outer), roof: mk('bandpass', 620, .6, this.direct), gust: mk('bandpass', 260, .9, this.outer), tyres: mk('bandpass', 3200, .5, this.outer) }; }
    const r = this.rain, level = this.rainLevel ?? 1; set(r.hiss.g.gain, now.rain * out * .028 * level); set(r.roof.g.gain, inside ? now.rain * out * (.045 + speed * .0008) * level : 0); set(r.gust.g.gain, Math.max(0, now.wind - 3) * .012 * out * (1 + .6 * Math.sin(t * .7) * Math.sin(t * .23))); set(r.tyres.g.gain, wet * out * Math.min(.055, speed * .0014) * level);
    if (now.rain > .3 && !this.claps) { this.claps = {}; for (const [path, get] of Object.entries(THUNDER)) get().then(async data => { this.claps[path.match(/(\w+-\d)\.mp3$/)[1]] = await c.decodeAudioData(Uint8Array.from(atob(data.slice(data.indexOf(',') + 1)), k => k.charCodeAt(0)).buffer); }).catch(() => {}); } // fetched when the first storm draws near
    for (const away of strikes) { const s = thunderFor(away, Math.random(), this.lastClap), b = this.claps?.[s.take]; if (!b) continue; this.lastClap = s.take;
      const n = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain(), p = c.createStereoPanner(); n.buffer = b; n.playbackRate.value = .9 + Math.random() * .16; f.type = 'lowpass'; f.frequency.value = s.top; g.gain.value = s.loud * (1 - .75 * covered); p.pan.value = Math.random() - .5; n.connect(f).connect(g).connect(p).connect(this.outer); n.start(t);
    }
  }

  // A loop from src/ambience: the files carry a quarter of a second of overlap at both ends.
  around(b) { const s = this.ctx.createBufferSource(); s.buffer = b; s.loop = true; s.loopStart = .15; s.loopEnd = .15 + b.whole; s.start(0, .15 + Math.random() * b.whole); return s; }
  // The city around the car park, far off: fades as you drive away, and a shut cabin keeps most of it out.
  town(near, covered, inside) {
    if (!this.ctx || !this.calm) return; const c = this.ctx; if (!this.city) { this.city = c.createGain(); this.city.gain.value = 0; this.around(this.calm).connect(this.city).connect(this.outer); }
    this.city.gain.setTargetAtTime(near * (1 - covered) * (inside ? .7 : 1) * .5, c.currentTime, .6);
  }

  // The closest few vehicles: tyres and engine, louder and brighter with speed, bending in pitch as they pass. And horns.
  traffic(traffic, camera, dt, covered, inside, friends = [], level = 1) {
    if (!this.ctx) return; const c = this.ctx, t = c.currentTime, e = camera.matrixWorld.elements, ear = camera.position;
    this.passing ??= Array.from({ length: 9 }, () => {
      const mk = (type, f) => { const s = c.createBufferSource(), b = c.createBiquadFilter(), g = c.createGain(); s.buffer = this.noise; s.loop = true; b.type = type; b.frequency.value = f; s.connect(b).connect(g); s.start(0, Math.random() * 2); return { s, b, g }; };
      const tyre = mk('lowpass', 5000), low = mk('lowpass', 160), o = c.createOscillator(), og = c.createGain(), pan = c.createStereoPanner(), out = c.createGain(); tyre.b.Q.value = .3; if (this.roar) { tyre.s.stop(); tyre.s = this.around(this.roar); tyre.s.connect(tyre.b); } const rattle = c.createGain(); rattle.gain.value = 0; const truck = this.truck && this.around(this.truck); truck?.connect(rattle).connect(out); o.type = 'sawtooth'; o.frequency.value = 60; const of = c.createBiquadFilter(); of.type = 'lowpass'; of.frequency.value = 320;
      o.connect(of).connect(og).connect(out); tyre.g.connect(out); low.g.connect(out); out.gain.value = 0; out.connect(pan).connect(this.outer); o.start(); return { tyre, low, o, og, rattle, truck, pan, out, who: null, d: 0 };
    });
    const near = [...traffic.list, ...friends].map(v => { const x = v.x - ear.x, z = v.z - ear.z; return { v, x, z, d: Math.max(1.5, Math.hypot(x, z, v.y + 1 - ear.y) - v.length * .3) }; }).filter(a => a.d < 190).sort((a, b) => a.d - b.d).slice(0, 9);
    for (const p of this.passing) if (!near.some(a => a.v === p.who)) { p.who = null; p.out.gain.setTargetAtTime(0, t, .06); }
    for (const a of near) {
      let p = this.passing.find(q => q.who === a.v); if (!p) { p = this.passing.find(q => !q.who); if (!p) continue; p.who = a.v; p.d = a.d; p.pull = 0; }
      const v = a.v.v, big = a.v.heavy ? 1.9 : a.v.slow ? 1.35 : 1, set = (q, x, k = .05) => q.setTargetAtTime(x, t, k);
      if (dt > 0) p.pull += (clamp((p.d - a.d) / dt, -110, 110) - p.pull) * Math.min(1, dt * 9); p.d = a.d; const bend = clamp(340 / (340 - p.pull), .75, 1.45), near1 = 1 / (1 + (a.d / (9 + 5 * covered)) ** 1.35);
      set(p.out.gain, near1 * (1 + covered * .5) * (friends.includes(a.v) ? 1 : level)); set(p.pan.pan, clamp((a.x * e[0] + a.z * e[2]) / (a.d + 2), -.85, .85));
      set(p.tyre.g.gain, (v / 30) ** 1.6 * .5 * big); set(p.tyre.b.frequency, clamp((1600 + v * 130) * bend * 14 / (14 + a.d), 350, 9000)); set(p.tyre.s.playbackRate, bend * (.72 + v * .009) / Math.sqrt(big)); set(p.rattle.gain, a.v.heavy ? .5 : a.v.slow ? .14 : 0, .1); if (p.truck) set(p.truck.playbackRate, (a.v.heavy ? 1.15 : 1.7) * (1 + v * .013) * bend * (1 + .06 * clamp(a.v.acc, -1, 1))); set(p.low.g.gain, (v / 30) * .55 * big);
      set(p.o.frequency, (a.v.heavy ? 38 + v * 1.1 : 52 + v * 2.2) * bend * (1 + .08 * clamp(a.v.acc, -1, 1))); set(p.og.gain, (a.v.heavy ? .24 : .1) * (.5 + .5 * clamp(a.v.acc, 0, 1)));
    }
    for (const h of traffic.honks.splice(0)) {
      const d = Math.hypot(h.x - ear.x, h.z - ear.z); if (d > 120) continue; const g = c.createGain(), f = c.createBiquadFilter(), long = h.heavy ? .9 : .22 + Math.random() * .4; f.type = 'lowpass'; f.frequency.value = h.heavy ? 900 : 2600;
      const loud = .16 / (1 + d / 14); g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(loud, t + .015); g.gain.setValueAtTime(loud, t + long); g.gain.linearRampToValueAtTime(0, t + long + .05);
      for (const q of h.heavy ? [150, 188, 224] : [408 + (h.drift % 1) * 30, 508 + (h.drift % 1) * 38]) { const o = c.createOscillator(); o.type = 'sawtooth'; o.frequency.value = q; o.connect(f); o.start(t); o.stop(t + long + .08); } f.connect(g).connect(this.outer);
    }
  }

  // One stroke of the wipers, heard inside: a soft rub, drier and squeakier on dry glass, and a small thump where it turns round.
  wipe(water, length) {
    if (!this.ctx) return; const c = this.ctx, t = c.currentTime, long = length / 2, s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain(); s.buffer = this.noise; s.loop = true; f.type = 'bandpass'; f.Q.value = .9;
    f.frequency.setValueAtTime(380, t); f.frequency.linearRampToValueAtTime(620, t + long / 2); f.frequency.linearRampToValueAtTime(360, t + long); g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(.03 + .02 * (1 - water), t + long / 2); g.gain.linearRampToValueAtTime(0, t + long);
    s.connect(f).connect(g).connect(this.master); s.start(t, Math.random() * .5); s.stop(t + long + .05);
    const o = c.createOscillator(), b = c.createGain(); o.frequency.value = 74; b.gain.setValueAtTime(0, t); b.gain.linearRampToValueAtTime(.06, t + .012); b.gain.exponentialRampToValueAtTime(.0005, t + .1); o.connect(b).connect(this.master); o.start(t); o.stop(t + .12);
  }

  // A shift paddle: a small dry click as it is pulled and a softer one as it springs back. Heard inside only.
  click() {
    if (!this.ctx || !this.within) return; const c = this.ctx;
    for (const [wait, pitch, loud] of [[.13, 2600, .3], [.33, 1900, .15]]) { const t = c.currentTime + wait, s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain(); s.buffer = this.noise; f.type = 'bandpass'; f.frequency.value = pitch; f.Q.value = 2.2; g.gain.setValueAtTime(loud, t); g.gain.exponentialRampToValueAtTime(.0004, t + .028); s.connect(f).connect(g).connect(this.master); s.start(t, Math.random(), .04); }
  }

  // The buttons of the cabin, much softer than a paddle: 'key' in and 'up' out again, a 'toggle' that snaps over, and the relay of the hazard lights, 'tick' and 'tock'. Heard inside only.
  key(kind) {
    if (!this.ctx || !this.within) return; const c = this.ctx, [pitch, sharp, loud, long] = { key: [3200, 1.8, .11, .012], up: [2100, 1.8, .06, .012], toggle: [1500, 1.6, .17, .018], tick: [1900, 3, .05, .014], tock: [1350, 3, .05, .014] }[kind], t = c.currentTime, s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain();
    s.buffer = this.noise; f.type = 'bandpass'; f.frequency.value = pitch; f.Q.value = sharp; g.gain.setValueAtTime(loud, t); g.gain.exponentialRampToValueAtTime(.0004, t + long * 2.2); s.connect(f).connect(g).connect(this.master); s.start(t, Math.random(), .06);
  }

  // A car's door: the handle and the lock letting go, the hinges as it starts to swing, the strap that catches it, and the thud of a heavy door with its lock snapping in. It comes from the car itself, so from the seat it is as muffled
  // as the engine. `loud`: less for a friend's, by how far off it is.
  door(kind, loud = 1) {
    if (this.ctx?.state !== 'running' || loud < .02) return; const c = this.ctx, t0 = c.currentTime, burst = (wait, type, from, to, sharp, level, long) => { const t = t0 + wait, s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain(); s.buffer = this.noise; s.loop = true; f.type = type; f.frequency.setValueAtTime(from, t); f.frequency.exponentialRampToValueAtTime(to, t + long); f.Q.value = sharp; g.gain.setValueAtTime(.0004, t); g.gain.exponentialRampToValueAtTime(level * loud, t + Math.min(.004, long / 4)); g.gain.exponentialRampToValueAtTime(.0004, t + long); s.connect(f).connect(g).connect(this.cabin); s.start(t, Math.random() * 2); s.stop(t + long + .02); };
    const boom = (wait, from, to, level, long) => { const t = t0 + wait, o = c.createOscillator(), g = c.createGain(); o.frequency.setValueAtTime(from, t); o.frequency.exponentialRampToValueAtTime(to, t + long); g.gain.setValueAtTime(.0004, t); g.gain.exponentialRampToValueAtTime(level * loud, t + .006); g.gain.exponentialRampToValueAtTime(.0004, t + long); o.connect(g).connect(this.cabin); o.start(t); o.stop(t + long + .02); };
    if (kind === 'latch') { burst(0, 'bandpass', 2300, 1700, 2.4, .26, .022); burst(.045, 'bandpass', 1250, 820, 1.8, .42, .04); boom(.045, 150, 92, .2, .07); }
    else if (kind === 'swing') burst(0, 'bandpass', 320, 210, 1.1, .05, .5);
    else if (kind === 'stop') { boom(0, 118, 74, .16, .1); burst(0, 'lowpass', 520, 200, .8, .09, .07); }
    else if (kind === 'thud') { boom(0, 96, 44, .95, .2); burst(0, 'lowpass', 900, 150, .7, .8, .13); burst(.012, 'bandpass', 1500, 900, 1.6, .22, .045); burst(.055, 'bandpass', 2100, 1500, 2.2, .13, .025); burst(.09, 'bandpass', 240, 160, 1.2, .12, .16); }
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

// One car's engine and exhaust. `outside` and `seat` are where the two kinds of loops play, `pipes` where the pops do. Friends' cars have no seat.
class Engine {
  constructor(sound, spec, outside, seat, pipes) {
    Object.assign(this, { sound, spec, pipes, voice: voiceOf(spec), heat: 0, slow: 0, wait: 0, burst: 0, press: 0, tick: 0, seed: 7, load: 0 });
    const c = this.ctx = sound.ctx, at = c.currentTime + .02, // All together: the loops stay in step, so blends never beat against each other.
      ready = heard(this.voice), loops = (ready ? jobs(this.voice) : []).filter(j => seat || !j.inside).map(j => { const { data, rpm } = j.made; if (!j.buffer) { j.buffer = c.createBuffer(1, data.length, RATE); j.buffer.copyToChannel(data, 0); } return { buffer: j.buffer, ref: rpm, off: j.off, inside: j.inside, raw: j.raw, turns: j.turns }; });
    this.pops = ready ? Object.fromEntries(bangs(this.voice).map(k => [k, POPS[k].map(p => p.play(c))])) : null; // without its sounds an engine only throws flames
    if (seat && loops.some(e => e.turns)) { const body = c.createBiquadFilter(); body.type = 'lowshelf'; body.frequency.value = 280; body.gain.value = 5; body.connect(seat); seat = body; } // the deep end comes through the bodywork
    if (spec.sound.clear) { const lift = c.createBiquadFilter(), rasp = c.createBiquadFilter(); lift.type = 'highshelf'; lift.frequency.value = 1300; lift.gain.value = spec.sound.clear; rasp.type = 'peaking'; rasp.frequency.value = 900; rasp.Q.value = .7; rasp.gain.value = 3; const air = c.createBiquadFilter(); air.type = 'highshelf'; air.frequency.value = 2800; air.gain.value = spec.sound.clear / 2; lift.connect(rasp).connect(air).connect(outside); outside = lift; } // a recording that came out dull
    if (seat && spec.sound.cabin) { const lift = c.createBiquadFilter(), body = c.createBiquadFilter(); lift.type = 'highshelf'; lift.frequency.value = 520; lift.gain.value = spec.sound.cabin; body.type = 'peaking'; body.frequency.value = 1100; body.Q.value = .6; body.gain.value = spec.sound.cabin / 2; const air = c.createBiquadFilter(); air.type = 'highshelf'; air.frequency.value = 2000; air.gain.value = spec.sound.cabin / 2; lift.connect(body).connect(air).connect(seat); seat = lift; } // the same for the recording from the seat
    if (seat && spec.sound.calmer) this.hum = WHINE.map(([times, q, part]) => { const f = c.createBiquadFilter(); f.type = 'peaking'; f.Q.value = q; f.gain.value = 0; f.connect(seat); seat = f; return { f, times, cut: part * spec.sound.calmer }; }); // the whine, softer from the seat
    this.views = !ready || loops.some(e => e.inside !== undefined);
    this.loops = loops.map(({ buffer, ref, off, inside, raw, turns }) => {
      const src = c.createBufferSource(), tone = c.createBiquadFilter(), out = c.createGain();
      src.buffer = buffer; src.loop = true; tone.type = 'lowpass'; out.gain.value = 0; src.playbackRate.value = tuneOf(this.voice, spec.idle) / ref; // all at the same engine speed from the first moment, or they would drift apart and cancel each other
      src.connect(tone).connect(out).connect(inside ? seat : outside); src.start(at);
      return { src, tone, out, off, ref, inside, raw, turns };
    });
  }
  stop() { for (const e of this.loops) { e.src.stop(); e.out.disconnect(); } }

  // `bend` is the change in pitch as it comes or goes; `open` lets the outside in through the window.
  update(car, inside, bend = 1, open = 0) {
    this.car = car;
    const t = this.ctx.currentTime, set = (p, v, k = .03) => p.setTargetAtTime(v, t, k), { throttle } = car, { spec, views } = this, r = car.rpm / spec.redline, rpm = tuneOf(this.voice, car.rpm), v = car.vel.length(), dt = clamp(t - (this.at ?? t), 0, .1); this.at = t;
    const push = Math.max(throttle, (car.blip ?? 0) * .7);
    this.load += (push - this.load) * (1 - Math.exp(-dt / (push > this.load ? .045 : .11)));
    for (const h of this.hum ?? []) { set(h.f.frequency, Math.min(15000, rpm / 60 * h.times), .018); set(h.f.gain, -h.cut * (1 - open), .08); }
    // Fade between the loops either side of the current engine speed, and between pulling and slowing down.
    for (const seat of views ? [false, true] : [undefined]) for (const off of [false, true]) {
      const heard = !views ? inside ? .85 + .3 * open : 1 : inside ? seat ? 1 - .3 * open : .55 * open : seat ? 0 : 1, set1 = this.loops.filter(e => e.off === off && (!views || e.inside === seat)); if (!set1.length) continue; const hi = set1.findIndex(e => e.ref > rpm), top = hi < 0 ? set1.length - 1 : hi, low = hi < 0 ? top : Math.max(0, hi - 1);
      const x = top === low ? 1 : clamp(Math.log(rpm / set1[low].ref) / Math.log(set1[top].ref / set1[low].ref)), on = clamp(this.load * 2.2);
      set1.forEach((e, i) => {
        const w = (i === top ? x : i === low ? 1 - x : 0) * (off ? 1 - on : on) * heard;
        set(e.src.playbackRate, rpm / e.ref * bend, .018);
        const g = w * (e.turns ? 2.3 : e.raw ? 1.6 : 2.1) * (off ? views ? .62 : .5 : .5 + .32 * this.load) * (.95 + .4 * r) * spec.sound.loud; set(e.out.gain, g);
        set(e.tone.frequency, e.turns ? e.inside ? (1500 + 1900 * this.load) * (spec.sound.sealed ?? 1) ** (1 - open) + 9000 * open : 16000 : e.raw ? inside ? 5000 : 15000 : Math.max(spec.sound.clear && !e.inside ? 11000 : 0, Math.min(20000, (off ? 2200 + 5200 * r : 900 + 3200 * r + 9000 * this.load * (.35 + r)) * spec.sound.bright)));
      });
    }
    // The exhaust runs on its own clock of 120 steps a second, so it never depends on the screen's refresh rate.
    for (this.tick += dt; this.tick >= 1 / 120; this.tick -= 1 / 120) { this.long = this.sound.crackle; this.hard = this.sound.hard; overrun(this, car, r, v, t); }
  }

  random() { this.seed = (this.seed * 16807) % 2147483647; return this.seed / 2147483647; }

  // One real backfire, or a quick run of them, just as recorded. The next waits for the last bang but rings over its tail.
  roar(at, level) {
    const c = this.ctx, id = this.voice, set = this.pops[id], when = Math.max(at, c.currentTime); if (when < (this.busy ?? 0)) return;
    let i = Math.round(clamp(level + (this.random() - .5) * .34) * (set.length - 1)); if (i === this.lastPop) i = i ? i - 1 : 1; this.lastPop = i;
    const s = c.createBufferSource(), g = c.createGain(), long = REAL[id][i], loud = ROAR[id] * (.25 + .75 * level); s.buffer = set[i]; s.playbackRate.value = .97 + this.random() * .06; g.gain.value = loud; s.connect(g).connect(this.pipes); s.start(when);
    this.busy = when + long + .02;
    if (this.pipes === this.sound.bang) { const d = this.sound.dip.gain; d.cancelScheduledValues(when); d.setTargetAtTime(1 - .55 * Math.min(1, level + .2), when, .004); d.setTargetAtTime(1, when + long, .07); }
    this.flame(level, long);
  }
  flame(level, long = 0) { if (level > .34 && this.car?.bangs && this.car.bangs.length < 4) this.car.bangs.push({ loud: clamp((level - .2) * 1.2), long }); } // the loud ones throw a flame

  // One recorded backfire, pitched for the car's pipes.
  pop(at, level) {
    if (!this.pops) return this.flame(level); if (REAL[this.voice]) return this.roar(at, level); this.flame(level);
    const { pops } = this, c = this.ctx, set = pops.other, when = Math.max(at, c.currentTime), f = c.createBiquadFilter(); f.type = 'lowpass'; f.frequency.value = 1300 + level * 10000; f.connect(this.pipes); // quiet pops are duller
    const play = (buffer, rate, loud) => { const s = c.createBufferSource(), g = c.createGain(); s.buffer = buffer; s.playbackRate.value = rate * (.92 + this.random() * .16); g.gain.value = loud; s.connect(g).connect(f); s.start(when); };
    if (level > .4 && this.pipes === this.sound.bang) { const d = this.sound.dip.gain; d.setTargetAtTime(1 - .72 * Math.min(1, level), when, .003); d.setTargetAtTime(1, when + .1, .08); } // everything else makes way for an instant, as ears do
    let i = Math.floor(this.random() * set.length); if (i === this.lastPop) i = i ? i - 1 : 1; this.lastPop = i;
    play(set[i], .9, BANG * level ** .9 * 1.05); if (level > .3) play(pops.boom[Math.floor(this.random() * pops.boom.length)], 1.1, BANG * .5 * (level - .2));
  }
}
