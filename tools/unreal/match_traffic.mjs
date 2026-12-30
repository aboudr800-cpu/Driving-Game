// Plays the same traffic in the browser game and in the C++ version, with a car that weaves through it and runs into people, and compares everybody's place second by second.
//   node tools/unreal/match_traffic.mjs <folder with canyon.ride and highway.ride> [seconds]     (needs a C++ compiler: g++ or clang++)
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import zlib from 'node:zlib';
import { Backroad } from '../../src/backroad.js';
import { KINDS, Traffic } from '../../src/traffic.js';
import { Canyon, unpack } from '../../unreal/Reference/canyon.js';
import { CARS, fit, STOCK } from '../../unreal/Reference/cars.js';
import { Vehicle } from '../../unreal/Reference/vehicle.js';
import { World } from '../../unreal/Reference/world.js';
const folder = process.argv[2] ?? 'unreal/Data', seconds = +(process.argv[3] ?? 40), f = zlib.gunzipSync(fs.readFileSync('src/scenery/canyon.bin')), canyon = new Canyon(unpack(f.buffer.slice(f.byteOffset, f.byteOffset + f.byteLength))), dir = fs.mkdtempSync(path.join(os.tmpdir(), 'ride-')), code = 'unreal/Source/ForARide/Driving/', F = Math.fround;
const cxx = ['g++', 'clang++'].find(n => { try { execFileSync(n, ['--version'], { stdio: 'ignore' }); return true; } catch { return false; } }); execFileSync(cxx, ['-std=c++20', '-O2', '-ffp-contract=off', '-Wall', '-Wextra', '-Wno-misleading-indentation', '-Werror', 'unreal/Tests/Drivers.cpp', ...['RideMath', 'CarSpec', 'CarPhysics', 'RideMap', 'Circuit', 'Traffic'].map(n => `${code}${n}.cpp`), '-o', dir + '/traffic'], { stdio: 'inherit' });
const highway = new World(); for (const w of [highway, canyon]) w.pts.forEach((p, i) => { const d = w.dir[i]; p.x = F(p.x); p.y = F(p.y); p.z = F(p.z); d.x = F(d.x); d.z = F(d.z); w.bank[i] = F(w.bank[i]); }); // rounded as in the file
const random = seed => () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }, names = Object.keys(KINDS); let other = 0; const long = highway.pts.reduce((s, p, i) => { const q = highway.pts[(i + 1) % highway.n]; return s + Math.hypot(q.x - p.x, q.y - p.y, q.z - p.z); }, 0); // from point to point, as the C++ measures it
for (const [name, world, make] of [['highway', highway, r => new Traffic(highway, r)], ['canyon', canyon, r => new Backroad(canyon, r)]]) {
  const runs = [], said = []; for (let k = 0; k < 8; k++) {
    const seed = 100 + k * 77, car = k % CARS.length, amount = [1, 1.6, .5, 1][k % 4], pace = k % 3 ? 1 : .8, t = make(random(seed)), c = new Vehicle(fit(CARS[car], STOCK), world), steps = 240 * seconds, lines = [], out = [], p = {}, a = {}; t.amount = amount; t.pace = pace; if (name === 'highway') { t.length = long; t.gap = long / world.n; } let s = 900 + k * (name === 'canyon' ? 1700 : 5200), hits = 0;
    for (let i = 0; i < steps; i++) {
      const time = i / 240, v = name === 'canyon' ? 20 + 6 * Math.sin(time * .3) : 38 + 9 * Math.sin(time * .23 + k), lat = name === 'canyon' ? 2.1 + 1.2 * Math.sin(time * .5 + k) : 6.8 + 4.6 * Math.sin(time * .41 + k); s += v / 240; t.spot(s, lat, p); const y = p.y + .5; t.spot(s + .5, name === 'canyon' ? 2.1 + 1.2 * Math.sin((time + .5 / v) * .5 + k) : 6.8 + 4.6 * Math.sin((time + .5 / v) * .41 + k), a);
      const l = Math.hypot(a.x - p.x, a.z - p.z), fx = (a.x - p.x) / l, fz = (a.z - p.z) / l, row = [p.x, y, p.z, fx * v, fz * v, fx, fz]; lines.push(row.join(' ')); c.pos.set(row[0], row[1], row[2]); c.vel.set(row[3], 0, row[4]); c.fwd.set(fx, 0, fz); c.ang.set(0, 0, 0); hits += t.step(1 / 240, c); if (i % 240 === 239) out.push([hits, t.honks.length, t.list.map(o => [o.id, names.indexOf(o.kind), o.x, o.y, o.z, o.yaw, o.v, o.signal, +!!o.loose])]);
    }
    runs.push([car, seed, amount, pace, steps].join(' ') + '\n' + lines.join('\n')); said.push(out);
  }
  fs.writeFileSync(dir + '/in', runs.length + '\n' + runs.join('\n') + '\n'); execFileSync(dir + '/traffic', [`${folder}/${name}.ride`, dir + '/in', dir + '/out'], { stdio: 'inherit' }); const got = fs.readFileSync(dir + '/out', 'utf8').trim().split('\n').map(l => l.split(' ').map(Number)); let at = 0;
  said.forEach((out, k) => { let same = 0, worst = 0, people = 0, first = 0, knocked = 0; out.forEach(([hits, honks, list], sec) => {
    const g = got[at++], theirs = new Map(); for (let i = 3; i < g.length; i += 9) theirs.set(g[i], g.slice(i, i + 9)); let ok = g[0] === list.length && g[2] === honks, far = 0; for (const o of list) { const q = theirs.get(o[0]); people++; knocked += o[8]; if (!q || q[1] !== o[1] || q[7] !== o[7] || q[8] !== o[8]) { ok = false; continue; } far = Math.max(far, Math.hypot(q[2] - o[2], q[4] - o[4]), Math.abs(q[3] - o[3])); }
    if (ok && far < .05) { same++; worst = Math.max(worst, far); } else first ||= sec + 1; }); const last = out.at(-1); if (same < seconds * .6) other++; // a pile-up can be so finely balanced that a hair decides it
    console.log(`${name} ${k}: ${same} of ${seconds} seconds the same${first ? ` (first other one: ${first})` : ''}, ${(people / seconds).toFixed(0)} vehicles, ${knocked ? 'some knocked about' : 'nobody hit'}, felt ${last[0].toFixed(1)}, furthest apart ${(worst * 1000).toFixed(2)} mm`); });
}
fs.rmSync(dir, { recursive: true }); process.exit(other > 2 ? 1 : 0);
