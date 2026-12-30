// Compiles the code that makes the world's shapes and checks it on every map, several at a time.  node tools/unreal/check_world.mjs <folder with the .ride files> [squares for each map]
import { execFile, execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { promisify } from 'node:util';
const run = promisify(execFile), folder = process.argv[2] ?? 'unreal/Data', many = process.argv[3] ?? '40', code = 'unreal/Source/ForARide/', dir = fs.mkdtempSync(path.join(os.tmpdir(), 'ride-')), has = n => { try { execFileSync(n, ['--version'], { stdio: 'ignore' }); return true; } catch { return false; } };
const tests = ['Mesh', 'Plants', 'Litter', 'Surface', 'Mixer', 'Hud'].filter(t => fs.existsSync(`unreal/Tests/${t}.cpp`)), files = ['Driving/RideMap', 'Driving/Circuit', 'Driving/RideMath', 'World/RideMesh', 'World/RidePlants', 'World/RideLitter', 'Driving/CarSpec', 'Sound/CarSound', 'Sound/CarMixer', 'UI/Sheet', 'UI/Hud', 'UI/Menu', 'Wheels/WheelFit', 'Wheels/WheelShape', 'Wheels/Handling'].map(f => `${code}${f}.cpp`).filter(f => fs.existsSync(f)), cc = ['g++', 'clang++'].find(has), flags = ['-std=c++20', '-O2', '-ffp-contract=off', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-I' + code];
const SOLO = { Litter: 'the shapes', Surface: 'the materials', Mixer: 'the engines', Hud: 'the screens' }; let bad = false; try {
  const parts = await Promise.all([...files, ...tests.map(t => `unreal/Tests/${t}.cpp`)].map(async f => { const o = path.join(dir, (f.includes('Tests/') ? 'T_' : '') + path.basename(f) + '.o'); await run(cc, [...flags, '-c', f, '-o', o]); return o; }));
  for (const t of tests) execFileSync(cc, [...parts.slice(0, files.length), path.join(dir, `T_${t}.cpp.o`), '-o', path.join(dir, t)]);
  const jobs = tests.flatMap(t => SOLO[t] ? [[t, SOLO[t]]] : ['forest', 'canyon', 'highway'].filter(m => fs.existsSync(`${folder}/${m}.ride`)).map(m => [t, m])); if (jobs.length < 4) throw Error(`no maps in ${folder}: PORT.md says how to make them`);
  await Promise.all(jobs.map(async ([t, m]) => { let out; try { out = (await run(path.join(dir, t), t === 'Mixer' ? ['unreal/Import/Sounds'] : t === 'Hud' ? [`${folder}/forest.ride`] : [`${folder}/${m}.ride`, many])).stdout; } catch (e) { bad = true; out = (e.stdout ?? '') + 'FAILED\n'; } console.log(`${t}, ${m}: ${out.trim()}`); }));
} finally { fs.rmSync(dir, { recursive: true }); }
process.exit(bad ? 1 : 0);
