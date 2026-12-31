// Drives the browser game's cars and the Unreal version's through the same random inputs and compares where they end up, to a fraction of a millimetre.
//   node tools/unreal/match_driving.mjs [runs per car] [seed]     (needs a C++ compiler: g++ or clang++)
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { Vehicle } from '../../unreal/Reference/vehicle.js';
import { CARS, fit } from '../../unreal/Reference/cars.js';
import { KITS } from '../../unreal/Reference/kits/list.js';
import { cleanRims, stockEnds, TIRES } from '../../unreal/Reference/wheelFit.js';
import { noise } from '../../unreal/Reference/world.js';

const each = +(process.argv[2] ?? 24), dir = fs.mkdtempSync(path.join(os.tmpdir(), 'ride-')), code = 'unreal/Source/ForARide/Driving/', parts = ['exhaust', 'wing', 'wide', 'lowered', 'wheels', 'splitter', 'skirts', 'hood', 'roof'];
let seed = +(process.argv[3] ?? 7); const rnd = () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }, flip = p => rnd() < p;
const ground = kind => { const high = (x, z) => kind === 1 ? 9 * noise(x / 61, z / 61) + .5 * noise(x / 11, z / 11) : 0, E = .35, two = kind === 2; return {
  sample: (x, z, o = {}) => Object.assign(o, { h: high(x, z), paved: kind !== 1 || noise(x / 40 + 9, z / 40) < .56 }), normal: (x, z, o) => kind === 1 ? o.set(-(high(x + E, z) - high(x - E, z)) / (2 * E), 1, -(high(x, z + E) - high(x, z - E)) / (2 * E)).normalize() : o.set(0, 1, 0),
  slick: kind === 1 ? .9 : 1, spawn: () => ({ x: 0, z: 0, yaw: 0 }), road: (x, z, o = {}) => Object.assign(o, { lat: two ? x : Infinity }), side: x => two ? x < 0 ? -1 : 1 : null, rail: (x, z, o) => Object.assign(o, { depth: two && Math.abs(x) >= 6 ? Math.abs(x) - 6 : 0, nx: x > 0 ? -1 : 1, nz: 0 }),
  stub: (x, z) => two ? { x: 2.5, z: Math.floor(z / 90 + .5) * 90 + 30, r: .3 } : null, solids: two ? (x, z) => [{ x: -3, z: Math.floor(z / 90 + .5) * 90, ux: .8, uz: .6, a: 1.2, b: .5 }] : undefined, free: () => false }; };

let flicks = 0; const lines = [], want = [], label = [], shaky = [];
const state = c => [c.pos.x, c.pos.y, c.pos.z, c.quat.x, c.quat.y, c.quat.z, c.quat.w, c.speed, c.rpm, c.gear, c.steer, c.donut, c.drifting, c.column, c.hit, c.wheels[2].omega, c.facing, c.slideSound];
for (let car = 0; car < CARS.length; car++) for (let k = 0; k < each; k++) {
  const engine = k < 2 ? 0 : Math.floor(rnd() * (CARS[car].swap ? 5 : 4)), mods = { engine }; for (const p of parts) mods[p] = k > 1 && flip(.4); const kind = k % 3, manual = flip(.35), assists = flip(.85), wheel = flip(.4), w = { help: rnd(), catch: rnd(), tc: flip(.5) ? 1 : rnd(), abs: flip(.5) ? 1 : rnd(), strict: flip(.3), donuts: flip(.5) };
  const tune = k < 2 ? { grip: 1, drift: 1, steering: 1, stiffness: 1, power: 1, realism: .5, snap: .4 } : { grip: .8 + rnd() * .5, drift: .6 + rnd() * .8, steering: .7 + rnd() * .6, stiffness: .7 + rnd() * .8, power: .7 + rnd() * .6, realism: rnd(), snap: rnd() }, speed = flip(.4) ? 0 : rnd() * 45, steps = 240 * 12;
  const id = CARS[car].id, kit = k > 1 && flip(.4) ? KITS.filter(q => q.car === id)[Math.floor(rnd() * 2)] : null; mods.ride = k > 1 && flip(.4) ? Math.round(rnd() * 60) - 45 : 0; if (kit) mods.kit = kit.id; const own = stockEnds(id), end = o => ({ size: o.size + Math.floor(rnd() * 3) - 1, width: o.width + Math.floor(rnd() * 5) / 2 - 1, concave: .5, spacing: Math.floor(rnd() * 30), camber: -rnd() * 6, stretch: flip(.5) ? 0 : rnd(), tire: TIRES[Math.floor(rnd() * 5)].id }), rims = k > 1 && flip(.7) ? cleanRims(id, { style: null, front: end(own.front), rear: end(own.rear) }, { ...mods, ...(kit && { flare: kit.flare, arch: kit.arch, room: kit.room }) }) : null, fitted = kit ? { ...mods, flare: kit.flare, arch: kit.arch, room: kit.room } : mods;
  const wheels = [mods.ride, kit ? KITS.indexOf(kit) : -1, +!!rims, ...['front', 'rear'].flatMap(e => { const r = rims?.[e] ?? own[e]; return [r.size, r.width, r.concave, r.spacing, r.camber, r.stretch, TIRES.findIndex(t => t.id === r.tire)]; })];
  lines.push([car, engine, ...parts.map(p => +mods[p]), ...wheels, kind, +manual, +assists, +wheel, w.help, w.catch, w.tc, w.abs, +w.strict, +w.donuts, tune.grip, tune.drift, tune.steering, tune.stiffness, tune.power, tune.realism, tune.snap, speed, steps].join(' ')); label.push(`${CARS[car].id} run ${k}, ${['flat', 'hills', 'walls'][kind]}${wheel ? ', steering wheel' : ''}${manual ? ', manual' : ''}`);
  const start = (x, yaw) => { const c = new Vehicle(fit(CARS[car], fitted, rims), ground(kind), tune); c.manual = manual; c.assists = assists; c.launch({ x, z: 0, yaw }, speed); c.ang.y = yaw; return c; }, c = start(1, 0), twins = [start(1 + 1e-12, 1e-12), start(1 - 1e-12, -1e-12)]; let left = 0, input, most = 0; const flick = [];
  // Two twins start a hair to either side. Where they drift away the car was balanced on a knife's edge, such as being steered while rolling dead straight, and no two computers would agree.
  for (let s = 0; s < steps; s++) {
    if (!left) { const style = rnd(); input = style < .2 ? { steer: Math.sign(rnd() - .5) * (.6 + .4 * rnd()), throttle: 1, brake: 0 } : style < .3 ? { steer: 0, throttle: 1, brake: 1 } : { steer: flip(.3) ? 0 : rnd() * 2 - 1, throttle: flip(.3) ? 0 : flip(.4) ? 1 : rnd(), brake: flip(.75) ? 0 : rnd() }; input.handbrake = flip(.12); input.clutch = wheel && flip(.2) ? rnd() : 0; const way = flip(.15) ? flip(.5) ? 1 : -1 : 0, gate = wheel && manual && flip(.3) ? Math.floor(rnd() * 6) : -1; input.gate = gate < 0 ? null : gate; if (wheel) input.wheel = w;
      if (!flick.length && flip(.1)) { const way = flip(.5) ? 1 : -1; flick.push([100, -way, .6], [80, way, 0], [300, way, 1]); } // now and then a flick into a drift, which chance alone would never find
      const [long, steer, throttle] = flick.shift() ?? []; if (long) Object.assign(input, { steer, throttle, brake: 0, handbrake: false, clutch: 0 });
      left = Math.min(steps - s, long ?? 20 + Math.floor(rnd() * 420)); lines.push([left, input.steer, input.throttle, input.brake, +input.handbrake, input.clutch, way, gate].join(' ')); if (way) { for (const v of [c, ...twins]) v.shiftBy(way); } }
    left--; for (const v of [c, ...twins]) v.step(input); if (c.thrown > .899) flicks++; if (s % 60 === 59) { want.push(state(c)); most = Math.max(most, ...twins.map(v => c.pos.distanceTo(v.pos))); }
  }
  shaky.push(most);
}
fs.writeFileSync(dir + '/in', `${label.length}\n${lines.join('\n')}\n`);
const cxx = ['g++', 'clang++'].find(n => { try { execFileSync(n, ['--version'], { stdio: 'ignore' }); return true; } catch { return false; } }); if (!cxx) throw new Error('no C++ compiler');
execFileSync(cxx, ['-std=c++20', '-O2', '-ffp-contract=off', '-Wall', '-Wextra', '-Wshadow', '-Werror', 'unreal/Tests/Drive.cpp', ...['RideMath', 'CarSpec', 'CarPhysics', '../Wheels/WheelFit', '../Wheels/Handling'].map(f => `${code}${f}.cpp`), '-Iunreal/Source/ForARide', '-o', dir + '/drive'], { stdio: 'inherit' }); const t0 = performance.now(); execFileSync(dir + '/drive', [dir + '/in', dir + '/out']); const took = performance.now() - t0;
const got = fs.readFileSync(dir + '/out', 'utf8').trim().split('\n').map(l => l.split(' ').map(Number)), names = ['x', 'y', 'z', 'qx', 'qy', 'qz', 'qw', 'speed', 'rpm', 'gear', 'steer', 'donut', 'drift', 'column', 'hit', 'wheel', 'facing', 'slide']; fs.rmSync(dir, { recursive: true });
if (got.length !== want.length) throw new Error(`${got.length} results for ${want.length}`); const per = want.length / label.length; let bad = 0, worst = 0;
for (let r = 0; r < label.length; r++) { let off = 0; for (let s = r * per; s < (r + 1) * per; s++) { const d = Math.hypot(want[s][0] - got[s][0], want[s][1] - got[s][1], want[s][2] - got[s][2]); off = Math.max(off, d); if (!(d < Math.max(1e-4, shaky[r] * 30))) { bad++; if (bad < 9) { const f = names.map((n, i) => [n, want[s][i], got[s][i]]).filter(([, a, b]) => !(Math.abs(a - b) < 1e-3 * Math.max(1, Math.abs(a)))); console.log(`${label[r]}: ${d.toFixed(5)} m apart (${shaky[r].toExponential(0)} by itself) after ${(s % per + 1) / 4} s`, JSON.stringify(f.slice(0, 6))); } break; } } worst = Math.max(worst, off); }
const loose = shaky.filter(x => x > 1e-5).length;
console.log(`${label.length} drives of 12 s, ${CARS.length} cars, ${flicks} flicks into a drift: ${label.length - bad} the same, ${bad} not. Furthest apart: ${worst.toExponential(1)} m; ${loose} drives are so finely balanced that the browser game drifts from itself too. One second of driving costs the C++ ${(took / label.length / 12).toFixed(2)} ms.`); process.exit(bad ? 1 : 0);
