// Holds the Unreal version's workshop against the browser game's: random settings on every car, and every ready-made setup.
//   node tools/unreal/match_wheels.mjs <checkout with src/wheelFit.js> [tries] [seed]
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
const src = path.resolve(process.argv[2] ?? 'unreal/Import/ride-cars', 'src'), use = f => import(pathToFileURL(path.join(src, f))), F = await use('wheelFit.js'), U = await use('setups.js'), { describe } = await use('tires.js'), { CARS } = await use('cars.js'), { KITS } = await use('kits/list.js'), list = JSON.parse(fs.readFileSync(path.join(src, 'rims/index.json'))), kinds = F.TIRES.map(t => t.id);
let seed = +(process.argv[4] ?? 5); const rnd = () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }, sum = t => { let n = 0; for (const c of t ?? '') n = (n * 31 + c.charCodeAt(0)) % 1000003; return n; };
const tries = +(process.argv[3] ?? 400), lines = [], want = [], ends = r => ['front', 'rear'].flatMap(e => [r[e].size, r[e].width, r[e].concave, r[e].spacing, r[e].camber, r[e].stretch, kinds.indexOf(r[e].tire)]);
for (let k = 0; k < tries; k++) {
  const car = k % 9, id = CARS[car].id, style = rnd() < .1 ? -1 : Math.floor(rnd() * list.length), kit = rnd() < .4 ? KITS.filter(q => q.car === id)[Math.floor(rnd() * 2)] : null, mods = { wide: rnd() < .3, lowered: rnd() < .4, ...(kit && { kit: kit.id, flare: kit.flare, arch: kit.arch, room: kit.room }) }, wild = rnd() < .5, own = F.stockEnds(id), end = o => ({ size: wild ? 15 + Math.floor(rnd() * 9) : o.size, width: wild ? 7 + Math.floor(rnd() * 15) / 2 : o.width + Math.floor(rnd() * 3) / 2, concave: rnd(), spacing: Math.floor(rnd() * 70) - 10, camber: -rnd() * (wild ? 14 : 4), stretch: rnd() < .5 ? 0 : rnd(), tire: kinds[Math.floor(rnd() * 5)] });
  const r = { style: style < 0 ? null : list[style].id, front: end(own.front), rear: end(own.rear) }; lines.push([car, style, +mods.wide, +mods.lowered, kit ? KITS.indexOf(kit) : -1, ...ends(r)].join(' ')); const c = F.cleanRims(id, r, mods), out = [...ends(c)];
  for (const e of ['front', 'rear']) for (const of of [r, null]) { const o = F.corner(id, of, e, mods); out.push(o.R, o.tireWidth, o.tireWall, ...o.well, o.rimR, o.size, o.rimWidth, o.lip, o.face, o.depth, o.hub, o.x, o.camber, o.brake.scale, o.brake.z, o.clear.arch, o.clear.inner, o.clear.brake, o.clear.steer ?? 0, o.poke, o.gap, o.drop, o.lock ?? 0, o.notes.reduce((a, t) => a + sum(t), 0)); }
  for (const e of ['front', 'rear']) { const l = F.limits(id, r, e, mods); for (const q of ['size', 'width', 'concave', 'spacing', 'camber', 'stretch']) out.push(l[q].min, l[q].max, sum(l[q].whyMin), sum(l[q].whyMax ?? (q === 'concave' ? l[q].why : ''))); }
  const ride = U.rideLimits(id, c, mods); out.push(ride.min, sum(ride.why)); if (style >= 0) { out.push(...ends(U.fresh(id, r.style, mods))); U.SETUPS.forEach((s, i) => { const q = U.setup(id, s.id, i % 2 ? c : null, mods); out.push(list.findIndex(x => x.id === q.rims.style), ...ends(q.rims), q.ride); }); }
  const bars = describe(id, c, { ...mods, engine: 0 }); out.push(...bars.map(b => b.now), ...bars.map(b => b.value)); want.push(out);
}
const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'ride-')), code = 'unreal/Source/ForARide/'; execFileSync('g++', ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-I' + code, 'unreal/Tests/Wheels.cpp', ...['Wheels/WheelFit', 'Wheels/Handling', 'Driving/CarSpec', 'Driving/RideMath'].map(f => `${code}${f}.cpp`), '-o', dir + '/wheels'], { stdio: 'inherit' });
const got = execFileSync(dir + '/wheels', { input: lines.join('\n') + '\n', maxBuffer: 1 << 28 }).toString().trim().split('\n').map(l => l.trim().split(' ').map(Number)); fs.rmSync(dir, { recursive: true }); let bad = 0;
want.forEach((w, k) => { const g = got[k] ?? [], at = w.findIndex((x, i) => !(Math.abs(x - g[i]) < 1e-9)); if (at < 0 && g.length === w.length) return; if (bad++ < 5) console.log(`not the same: line "${lines[k]}", value ${at} of ${w.length}: ${w[at]} there, ${g[at]} here`); });
console.log(`${tries} sets of wheels on ${CARS.length} cars: ${tries - bad} the same, ${bad} not`); process.exit(bad ? 1 : 0);
