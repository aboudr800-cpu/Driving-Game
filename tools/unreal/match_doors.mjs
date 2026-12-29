// The doors of the browser game (unreal/Reference/doorMotion.js) and of C++ (Foot/Doors.cpp), opened and shut at the same moments:  node tools/unreal/match_doors.mjs
import { execFileSync, spawnSync } from 'node:child_process';
import fs from 'node:fs'; import os from 'node:os'; import path from 'node:path';
import { ask, carried, moved, shut, strapAngle } from '../../unreal/Reference/doorMotion.js';
const src = 'unreal/Source/ForARide', at = fs.mkdtempSync(path.join(os.tmpdir(), 'doors-')), exe = path.join(at, 'doors'), LIST = JSON.parse(fs.readFileSync('unreal/Reference/doors.json')), KEY = { latch: 'l', swing: 's', stop: 't', thud: 'd' };
execFileSync('g++', ['-std=c++20', '-O2', '-ffp-contract=off', '-Wall', '-Wextra', '-Wshadow', '-Werror', `-I${src}`, 'unreal/Tests/Doors.cpp', `${src}/Foot/Doors.cpp`, `${src}/Driving/RideMath.cpp`, '-o', exe], { stdio: 'inherit' }); execFileSync(exe, { stdio: 'inherit' });
let s = 5; const rnd = () => (s = s * 16807 % 2147483647) / 2147483647; let most = 0, n = 0, bad = 0;
for (const id in LIST) for (const dt of [1 / 240, 1 / 60, .031]) {
  const q = LIST[id], N = 3000; let d = shut(), want = false, text = `${id} ${dt} ${N}\n`; const js = [];
  for (let k = 0; k < N; k++) { if (rnd() < dt * .7) want = !want; d = ask(d, want); d = moved(d, dt, q.time ?? 1); text += +want + '\n'; js.push([d.at, d.v, ...carried(q.L, d.at, q.L.handle.at), carried(q.R, d.at, [0, 0, 1], true)[0], q.R.strap ? strapAngle(q.R, d.at) : 0, d.heard.map(h => KEY[h]).join('') || '-']); }
  const cpp = spawnSync(exe, ['play'], { input: text, maxBuffer: 1 << 26 }).stdout.toString().replaceAll('\r', '').trim().split('\n').map(l => l.split(' ')); let far = 0, same = cpp.length === N; js.forEach((x, i) => { for (let k = 0; k < 7; k++) far = Math.max(far, Math.abs(x[k] - cpp[i]?.[k])); same &&= x[7] === cpp[i]?.[7]; }); n += N; if (!(far < 1e-6) || !same) { bad++; console.log(id, dt, far, same); } most = Math.max(most, far);
}
fs.rmSync(at, { recursive: true }); console.log(`${n} moments of doors, furthest apart ${most.toExponential(1)}, ${bad ? bad + ' runs DIFFERENT' : 'all the same'}`); process.exit(bad ? 1 : 0);
