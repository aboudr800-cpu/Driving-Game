// Plays the same short drives through the browser game's sound code, on a pretend sound card, and through the C++ CarSound, and compares every voice: pitch, gain and filter.
//   node tools/unreal/match_sound.mjs     (needs a C++ compiler: g++ or clang++; the copies in unreal/Reference are the browser's code)
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { Vehicle } from '../../unreal/Reference/vehicle.js';
import { CARS, fit } from '../../unreal/Reference/cars.js';
import { read, files, commit } from './export_sounds.mjs';

const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'sound-')), here = f => path.join(dir, f), code = 'unreal/Source/ForARide/';

// A pretend sound card: it only keeps track of what each knob would be at the time shown by `now`.
let now = 0; const starts = [];
class Knob {
  constructor(v) { this.base = { at: 0, v, to: v, k: 1 }; this.next = []; }
  setTargetAtTime(to, at, k) { this.settle(); at = Math.max(at, now); let i = this.next.length; while (i && this.next[i - 1].at > at) i--; this.next.splice(i, 0, { at, to, k }); }
  setValueAtTime() {} exponentialRampToValueAtTime() {}
  cancelScheduledValues(at) { this.settle(); this.next = this.next.filter(e => e.at < at); }
  settle() { while (this.next.length && this.next[0].at <= now) { const e = this.next.shift(); this.base = { ...e, v: this.at(e.at) }; } }
  at(t) { const { at, v, to, k } = this.base; return to + (v - to) * Math.exp((at - t) / k); }
  get value() { this.settle(); return this.at(now); }
  set value(v) { this.base = { at: now, v, to: v, k: 1 }; this.next = []; }
}
class Node {
  constructor(hz = 350) { for (const [k, v] of Object.entries({ gain: 1, frequency: hz, Q: 1, playbackRate: 1, threshold: 0, knee: 0, ratio: 1, attack: 0, release: 0, delayTime: 0, pan: 0 })) this[k] = new Knob(v); }
  connect(to) { this.to = to; return to; } disconnect() {} start(when = 0) { starts.push({ src: this, when }); } stop(when = now) { this.end = when; }
}
class Card {
  sampleRate = 8000; destination = new Node(); get currentTime() { return now; } resume() {}
  createBuffer(_, n, rate) { return { rate, getChannelData: () => new Float32Array(n), copyToChannel() {} }; } async decodeAudioData() { return {}; }
}
for (const k of ['Gain', 'BiquadFilter', 'BufferSource', 'DynamicsCompressor', 'WaveShaper', 'Convolver', 'StereoPanner', 'Delay']) Card.prototype[`create${k}`] = () => new Node(); Card.prototype.createOscillator = () => new Node(440);

// The browser's own files, with the bundler's ways of loading replaced. The recordings themselves stay out of it: a moment of silence stands for each.
const silence = Buffer.alloc(48); silence.write('RIFF', 0, 'latin1'); silence.writeUInt32LE(32000, 24); const clip = `data:,${silence.toString('base64')}`;
if (commit('gtd') === commit('svj')) throw new Error('the Mustang has lost its own sound');
const OWN = ['gtd', 'trackhawk', 'huracan'], wavs = [...files('svj', 'engines').filter(f => !OWN.some(k => f.includes(`/${k}/`))), ...files('svj', 'pops').filter(f => !OWN.some(k => f.includes(`/${k}-`))), ...OWN.flatMap(k => [...files(k, `engines/${k}/`), ...files(k, 'pops').filter(f => f.includes(`/${k}-`))])].filter(f => f.endsWith('.wav')).map(f => './' + f);
globalThis.window = { AudioContext: Card }; globalThis.FOUND = like => { const start = [like].flat()[0].includes('pops') ? './pops/' : like.includes?.('./engines/idle/*.wav') ? './engines/idle/' : './engines/'; return Object.fromEntries(wavs.filter(f => f.startsWith(start)).map(f => [f, clip])); };
for (const f of ['audio', 'overrun', 'turbo', 'engineLoops']) fs.writeFileSync(here(f + '.js'), fs.readFileSync(`unreal/Reference/${f}.js`, 'utf8').replace(/^import (\w+) from '\.\/([^']+)\.json';/gm, (_, name, file) => `const ${name} = ${read('huracan', file + '.json')};`)
  .replace(/^import (\w+) from '[^']+\?inline';/gm, `const $1 = '${clip}';`).replace(/^import \{ Valley \}.*$/m, 'class Valley {}').replace(/import\.meta\.glob\(/g, 'FOUND('));
fs.writeFileSync(here('package.json'), '{"type":"module"}'); const { Sound } = await import(pathToFileURL(here('audio.js')).href);

// Short drives in the real driving model: idling, pulling through the gears, letting go, braking down through them, blips and half throttle, at uneven frame rates.
let seed = 7; const rnd = () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const flat = { sample: (x, z, o = {}) => Object.assign(o, { h: 0, paved: true }), normal: (x, z, o) => o.set(0, 1, 0), slick: 1, spawn: () => ({ x: 0, z: 0, yaw: 0 }), road: (x, z, o = {}) => Object.assign(o, { lat: Infinity }), side: () => null, rail: (x, z, o) => Object.assign(o, { depth: 0 }), stub: () => null, free: () => false };
const PLAN = [[.5, 0, 0], [5, 1, 0], [1.2, 0, 0], [.8, 1, 0], [2.5, 0, .7], [.6, .45, 0], [.3, 0, 0], [2, 1, 0], [2.5, 0, .25], [1, 0, 1]];
function record(spec, inside) {
  const car = new Vehicle(spec, flat, { grip: 1, drift: 1, steering: 1, stiffness: 1, power: 1, realism: .5, snap: .4 }), frames = []; car.launch({ x: 0, z: 0, yaw: 0 }, 0); let t = 0;
  for (const [long, throttle, brake] of PLAN) for (let left = long * 240; left > 0;) { const n = rnd() < .01 ? 40 : 2 + Math.floor(rnd() * 5); left -= n; for (let i = 0; i < n; i++) car.step({ steer: 0, throttle, brake, handbrake: false }); const last = t; t += n / 240 * (.98 + rnd() * .04);
    frames.push({ t, dt: frames.length ? t - last : 0, rpm: car.rpm, throttle: car.throttle, pedal: car.pedal, blip: car.blip, shift: car.shift, v: car.vel.length(), window: inside ? Math.max(0, Math.min(1, t / 4 - 1)) : 0 }); }
  return frames;
}

const runs = [], lines = [];
for (let car = 0; car < CARS.length; car++) for (const inside of [false, true]) for (const wild of [false, true]) {
  const mods = { engine: wild ? 2 : 0, exhaust: wild }, spec = fit(CARS[car], mods), taste = wild ? { crackle: 8, hard: 2 } : { crackle: 4, hard: 1 }, frames = record(spec, inside), want = [], shots = [];
  now = 0; const sound = Object.assign(new Sound(), taste); sound.start(spec, 1); await null; let twist = 11; const chance = Math.random; Math.random = () => (twist = twist * 16807 % 2147483647) / 2147483647; starts.length = 0;
  const loops = [...sound.engine.loops].sort((a, b) => a.inside - b.inside || a.off - b.off || a.ref - b.ref), named = new Map(Object.entries(sound.pops).flatMap(([k, l]) => l.map((b, i) => [b, k === 'boom' ? `common_boom_${i}` : `${k === 'other' ? 'common' : k}_pop_${String(i).padStart(2, '0')}`]))), puffs = [];
  for (const [n, f] of frames.entries()) {
    now = f.t; const row = {}; const state = { ...f, spec, vel: { length: () => f.v }, slideSound: 0, wheels: [], grounded: 4, bangs: [] };
    sound.update(state, inside, 1);
    for (const { src, when } of starts.splice(0)) { const puff = sound.turbo && src.buffer === sound.turbo.clip; if (puff) puffs.push(src); shots.push([puff ? `${spec.id}_flutter` : named.get(src.buffer), Math.max(0, when - now), src.playbackRate.value, src.to.gain.value * (puff ? sound.turbo.out.gain.value : 1), puff || src.to.to === sound.bang ? 20000 : src.to.to.frequency.value, n]); }
    row.pitch = loops.map(e => e.src.playbackRate.value); row.gain = loops.map(e => e.out.gain.value); row.filter = loops.map(e => e.tone.frequency.value); row.blower = [0, 1, 2].flatMap(k => { const h = sound.engine.hum?.[k]; return h ? [h.f.frequency.value, h.f.gain.value] : [350, 0]; });
    const T = sound.turbo; row.rest = [sound.cabin.frequency.value, sound.bang.gain.value, sound.shut.frequency.value, sound.dip.gain.value, T ? T.loop.playbackRate.value : 1, T ? T.whistle.gain.value * T.out.gain.value : 0, T ? puffs.reduce((s, p) => s + (now < (p.end ?? Infinity) ? p.to.gain.value * T.out.gain.value : 0), 0) : 0]; want.push(row);
  }
  Math.random = chance; runs.push({ id: spec.id, inside, wild, want, shots, loops: loops.length });
  lines.push([car, mods.engine, +wild, +inside, taste.crackle, taste.hard, frames.length].join(' '), ...frames.map(f => [f.dt, f.rpm, f.throttle, f.pedal, f.blip, f.shift, f.v, f.window].join(' ')));
}
fs.writeFileSync(here('in'), `${runs.length}\n${lines.join('\n')}\n`);
const cxx = ['g++', 'clang++'].find(n => { try { execFileSync(n, ['--version'], { stdio: 'ignore' }); return true; } catch { return false; } }); if (!cxx) throw new Error('no C++ compiler');
execFileSync(cxx, ['-std=c++20', '-O2', '-ffp-contract=off', '-Wall', '-Wextra', '-Wshadow', '-Werror', 'unreal/Tests/Sound.cpp', ...['Driving/RideMath', 'Driving/CarSpec', 'Sound/CarSound'].map(f => `${code}${f}.cpp`), '-o', here('sound')], { stdio: 'inherit' });
execFileSync(here('sound'), [here('in'), here('out'), here('shots')]); const raw = fs.readFileSync(here('out')), out = new Float64Array(raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length)), heard = runs.map(() => []);
for (const l of fs.readFileSync(here('shots'), 'utf8').trim().split('\n')) { const [run, n, name, ...v] = l.split(' '); heard[+run].push([name, ...v.map(Number), +n]); } fs.rmSync(dir, { recursive: true, force: true });

let at = 0, bad = 0; const table = {}, off = (a, b) => Math.abs(a - b) / Math.max(1, Math.abs(a));
for (const [k, r] of runs.entries()) {
  const row = table[`${r.id} ${r.inside ? 'inside' : 'outside'}`] ??= { frames: 0, loops: r.loops, pitch: 0, gain: 0, filter: 0, rest: 0, loudest: 0, shots: 0, flutters: 0, shot: 0, wrong: 0 }, most = (key, a, b) => { const d = off(a, b); if (!(d <= row[key])) row[key] = d; };
  if (out[at++] !== r.loops) throw new Error(`${r.id}: ${out[at - 1]} loops for ${r.loops}`);
  for (const w of r.want) { row.frames++; for (let i = 0; i < r.loops; i++) { most('pitch', w.pitch[i], out[at++]); most('gain', w.gain[i], out[at++]); most('filter', w.filter[i], out[at++]); } row.loudest = Math.max(row.loudest, ...w.gain); for (const v of [...w.blower, ...w.rest]) most('rest', v, out[at++]); }
  // Backfires that start in the same frame may be listed in either order.
  const order = l => l.sort((a, b) => a[5] - b[5] || a[1] - b[1] || (a[0] < b[0] ? -1 : 1)), a = order(r.shots), b = order(heard[k]); row.wrong += Math.abs(a.length - b.length);
  a.forEach((s, i) => { if (s[0]?.endsWith('_flutter')) row.flutters++; else row.shots++; if (!b[i] || s[0] !== b[i][0] || s[5] !== b[i][5]) row.wrong++; else for (let j = 1; j < 5; j++) most('shot', s[j], b[i][j]); });
}
if (at !== out.length) throw new Error(`${out.length} figures for ${at}`);
const e = v => v.toExponential(0);
for (const [name, r] of Object.entries(table)) { const good = !r.wrong && r.shots > 0 && r.loudest > .1 && [r.pitch, r.gain, r.filter, r.rest, r.shot].every(v => v < 1e-6); if (!good) bad++; console.log(`${good ? 'same' : 'NOT '} ${name}: ${r.frames} frames, ${r.loops} loops, most apart: pitch ${e(r.pitch)} gain ${e(r.gain)} filter ${e(r.filter)} turbo, blower and cabin ${e(r.rest)}; ${r.shots} backfires${r.flutters ? ` ${r.flutters} flutters` : ''}, ${r.wrong} wrong, most apart ${e(r.shot)}; loudest loop ${r.loudest.toFixed(2)}`); }
console.log(`${Object.keys(table).length - bad} of ${Object.keys(table).length} the same`); if (bad) process.exitCode = 1;
