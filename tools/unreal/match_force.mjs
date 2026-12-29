// The last step before a force reaches the wheel, in the browser game (unreal/Reference/rim.js) and in C++ (Force/Rim.cpp), given the same pulls, angles and speeds:  node tools/unreal/match_force.mjs
import { execFileSync, spawnSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { Rim } from '../../unreal/Reference/rim.js';
const src = 'unreal/Source/ForARide', at = fs.mkdtempSync(path.join(os.tmpdir(), 'force-')), exe = path.join(at, 'force'), drive = ['CarPhysics', 'CarSpec', 'RideMath'].map(f => `${src}/Driving/${f}.cpp`);
execFileSync('g++', ['-std=c++20', '-O2', '-ffp-contract=off', `-I${src}`, 'unreal/Tests/Force.cpp', ...['Rim', 'Feel', 'Controls', 'WheelLoop'].map(f => `${src}/Force/${f}.cpp`), ...drive, '-pthread', '-o', exe], { stdio: 'inherit' });
let s = 9; const rnd = () => (s = s * 16807 % 2147483647) / 2147483647; let most = 0, n = 0, bad = 0;
for (let run = 0; run < 60; run++) {
  const o = { limit: 2 + 20 * rnd(), damp: rnd(), rub: rnd(), smooth: rnd() * .9, low: rnd() < .5 ? 0 : rnd() * .5, spring: rnd() < .5 ? 0 : rnd(), lock: rnd() < .3 ? 0 : 200 + 300 * rnd(), end: 450, v: 80 * rnd(), stiff: 25 * rnd(), late: .05 * rnd(), jank: rnd() < .7 ? 0 : .05 * rnd() }, lag = .01 + .04 * rnd(), rim = new Rim(); rim.lag = lag;
  let a = 0, v = 0, text = [o.limit, o.damp, o.rub, o.smooth, o.low, o.spring, o.lock, o.end, o.v, o.stiff, o.late, o.jank, lag].join(' ') + '\n'; const js = [], wild = run % 6 === 5 ? 1500 : 250;
  for (let k = 0; k < 4000; k++) { const dt = .001 + .003 * rnd(), pull = 12 * Math.sin(k * .01 + run) + 3 * rnd(); v += (wild * Math.sin(k * (.004 + .05 * (run % 5))) - v) * .1; a = Math.max(-450, Math.min(450, a + v * dt)); text += `${dt} ${pull} ${a} ${v}\n`; js.push(rim.update(dt, pull, a, v, o)); }
  const cpp = spawnSync(exe, ['play'], { input: text, maxBuffer: 1 << 26 }).stdout.toString().trim().split('\n').map(Number); let far = 0; js.forEach((x, i) => { far = Math.max(far, Math.abs(x - cpp[i])); }); n += js.length; if (!(far < 1e-9) || cpp.length !== js.length) bad++; most = Math.max(most, far);
}
fs.rmSync(at, { recursive: true }); console.log(`${n} forces in 60 runs, furthest apart ${most.toExponential(1)} N m, ${bad ? bad + ' runs DIFFERENT' : 'all the same'}`); process.exit(bad ? 1 : 0);
