// Writes every engine loop, backfire and turbo of the nine cars and of the police as 16-bit WAV, sounds.json that says what each is for, and Sound/Sounds.inc for the C++.
//   node tools/unreal/export_sounds.mjs [unreal/Import/Sounds]
// The recordings are read from the browser game's own commits, so those must have been fetched.
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { buildLoop } from '../../unreal/Reference/engineLoops.js';
import { CARS as OWN } from '../../unreal/Reference/cars.js';
import { POLICE } from '../../unreal/Reference/police/cars.js';

const MAIN = 'cfbb123a9acdf6a76dc9dd8fdb2214ee2de96933', FROM = { gtd: '0e67212b2bab46c9e781a56dcc72e26acd9deeb8', trackhawk: '10159678192f719ffdd2c8f4403814adbd3c296a', viper: '329448f9b719c479cdc23cf804e29d8631a66b7f', explorer: '329448f9b719c479cdc23cf804e29d8631a66b7f', huracan: '69f2b95b160dceba0059155d5be8ef74e1809da0' }; // the newest sounds of these have commits of their own
const CARS = [...OWN, POLICE.viper, POLICE.explorer]; // two of the police cars have engines that no car of the player's has
export const commit = id => FROM[id] ?? MAIN;
const git = (...a) => execFileSync('git', a, { maxBuffer: 1 << 28, stdio: ['ignore', 'pipe', 'inherit'] });
export const read = (id, file) => git('show', `${commit(id)}:src/${file}`), files = (id, folder) => git('ls-tree', '-r', '--name-only', commit(id), `src/${folder}`).toString().trim().split('\n').map(f => f.slice(4)).sort();
export const RATE = 32000, MADE = ['mclaren'], SCALE = { gtd: [694, 855, 7450, 6900], trackhawk: [700, 799, 6200, 6100], viper: [800, 697, 6500, 6500], explorer: [700, 900, 6600, 6600] }; // SCALE: the car's idle, the recording's, a speed near the top, the recording's

function wav(whole, rate) {
  const b = Buffer.alloc(44 + whole.length * 2); b.write('RIFF', 0, 'latin1'); b.writeUInt32LE(b.length - 8, 4); b.write('WAVEfmt ', 8, 'latin1'); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22);
  b.writeUInt32LE(rate, 24); b.writeUInt32LE(rate * 2, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36, 'latin1'); b.writeUInt32LE(whole.length * 2, 40); whole.forEach((v, i) => b.writeInt16LE(v, 44 + i * 2)); return b;
}
function samples(b, file) {
  if (b.toString('latin1', 0, 4) !== 'RIFF' || b.toString('latin1', 36, 40) !== 'data' || b.readUInt16LE(22) !== 1 || b.readUInt16LE(34) !== 16) throw new Error(`${file} is not a plain 16-bit mono WAV`);
  return { whole: Int16Array.from({ length: (b.length - 44) >> 1 }, (_, i) => b.readInt16LE(44 + i * 2)), rate: b.readUInt32LE(24) };
}

function main(to) {
  fs.rmSync(to, { recursive: true, force: true }); fs.mkdirSync(to, { recursive: true });
  const round = (v, n = 4) => +v.toFixed(n), checks = {}, cars = {}; let count = 0, now;
  // Every sound passes through here: written once, measured once.
  const put = (name, { whole, rate }, loops) => {
    fs.writeFileSync(path.join(to, name + '.wav'), wav(whole, rate)); count++;
    let peak = 0, sum = 0, flat = 0, run = 0, step = 0; for (let i = 0; i < whole.length; i++) { const a = Math.abs(whole[i]); peak = Math.max(peak, a); sum += a * a; run = a >= 32760 ? run + 1 : 0; flat = Math.max(flat, run); if (i) step = Math.max(step, Math.abs(whole[i] - whole[i - 1])); }
    const seam = loops ? Math.abs(whole[0] - whole.at(-1)) / step : 0; now.files++; now.peak = Math.max(now.peak, peak / 32768); if (flat > 2) now.clipped.push(name); if (loops) { now.loops++; now.seam = Math.max(now.seam, seam); if (seam > 1) now.bad.push(name); }
    return { seconds: round(whole.length / rate), rms: round(10 * Math.log10(sum / whole.length / 32768 ** 2), 1) };
  };
  const begin = id => now = checks[id] = { files: 0, loops: 0, peak: 0, seam: 0, clipped: [], bad: [] }, wavOf = (id, f) => samples(read(id, f), f), pops = (id, as) => files(id, 'pops').filter(f => f.startsWith(`pops/${as}`) && /-?\d+\.wav$/.test(f) && f.slice(5 + as.length).match(/^\d+\.wav$/));
  begin('common'); const common = { pops: pops('', '').map(f => { const clip = `common_pop_${path.posix.basename(f, '.wav')}`; return { clip, ...put(clip, wavOf('', f)) }; }), booms: pops('', 'boom-').map(f => { const clip = `common_${path.posix.basename(f, '.wav').replace('-', '_')}`; return { clip, ...put(clip, wavOf('', f)) }; }) };
  for (const { id, sound } of CARS) {
    begin(id); const loud = sound.gain ?? 1, made = MADE.includes(id), views = { outside: [], inside: [] }, add = (view, clip, rpm, gas, more, extra) => views[view].push({ clip, rpm, gas, gain: round((made ? 2.1 : 2.3) * loud * (extra?.loud ?? 1)), ...more, ...extra });
    if (made) for (const [view, m] of Object.entries(JSON.parse(read(id, `engines/${id}.json`)))) m.loops.forEach((l, i) => {
      const { data, rpm } = buildLoop(l, m.phase, i + 1), clip = `${id}_${view}_${l.off ? 'off' : 'on'}_${l.rpm}`; add(view, clip, rpm, !l.off, put(clip, { whole: Int16Array.from(data, v => Math.round(Math.max(-1, Math.min(1, v)) * 32767)), rate: RATE }, true));
    }); else for (const f of files(id, `engines/${id}/`)) {
      const [, kind, rpm] = f.match(/(\w+)-(\d+)\.wav$/), s = wavOf(id, f), clip = `${id}_${kind}_${rpm}`; if (s.rate !== RATE) throw new Error(`${f}: ${s.rate} a second`);
      const more = put(clip, s, true); for (const view of ['outside', 'inside']) for (const gas of kind === 'idle' ? [true, false] : [kind === 'on']) add(view, clip, +rpm, gas, more);
    }
    for (const l of Object.values(views)) l.sort((a, b) => b.gas - a.gas || a.rpm - b.rpm);
    // Fixed filters each view plays through, in this order. Sharpness 0.7 where none is given.
    const { clear, cabin } = sound, shelf = (kind, hz, gain, q) => ({ kind, hz, gain, q }), eq = { outside: clear ? [shelf('highshelf', 1300, clear), shelf('peak', 900, 3, .7), shelf('highshelf', 2800, clear / 2)] : [], inside: [...(cabin ? [shelf('highshelf', 520, cabin), shelf('peak', 1100, cabin / 2, .6), shelf('highshelf', 2000, cabin / 2)] : []), ...(made ? [] : [shelf('lowshelf', 280, 5)])] };
    const last = JSON.parse(read(id, 'pops/real.json'))[id], own = pops(id, `${id}-`); if (own.length !== (last?.length ?? 0)) throw new Error(`${id}: ${own.length} backfires, ${last?.length} lengths`);
    const car = cars[id] = { loud, scale: SCALE[id], ...views, eq, backfires: last ? own.map((f, i) => { const clip = `${id}_pop_${f.match(/(\d+)\.wav$/)[1]}`; return { clip, bang: last[i], ...put(clip, wavOf(id, f)) }; }) : 'common' };
    if (sound.turbo) car.turbo = { gain: sound.turbo, spool: { clip: `${id}_spool`, ...put(`${id}_spool`, wavOf(id, `turbo/${id}-spool.wav`), true) }, flutter: { clip: `${id}_flutter`, ...put(`${id}_flutter`, wavOf(id, `turbo/${id}.wav`)) } };
  }
  for (const f of fs.readdirSync('tools/unreal/thunder')) { fs.copyFileSync(path.join('tools/unreal/thunder', f), path.join(to, 'thunder_' + f)); count++; } // the browser game's own, src/ambience, as plain WAV
  fs.writeFileSync(path.join(to, 'sounds.json'), JSON.stringify({ common, cars }, null, 1));

  const str = v => JSON.stringify(v), list = (l, f) => `{${l.map(f).join(', ')}}`; let out = '// Written by tools/unreal/export_sounds.mjs. Do not edit by hand.\n';
  for (const { id, sound } of CARS) {
    const c = cars[id], loops = (view, gas) => list(c[view].filter(l => l.gas === gas), l => `{${str(l.clip)}, ${l.rpm}}`), own = c.backfires !== 'common';
    out += `{\n\tCarClips C; C.Id = ${str(id)}; C.bRecorded = ${!MADE.includes(id)}; C.BangLoud = ${id === 'mclaren' ? 4 : 3}; C.Clear = ${sound.clear ?? 0}; C.Turbo = ${sound.turbo ?? 0};${sound.airy ? ` C.Airy = ${sound.airy};` : ''}${sound.sealed ? ` C.Sealed = ${sound.sealed};` : ''}${sound.calmer ? ` C.Calmer = ${sound.calmer};` : ''}${c.scale ? ` C.Scale = ${list(c.scale, String)};` : ''}\n`;
    ['outside', 'inside'].forEach((view, i) => { if (c.eq[view].length) out += `\tC.Eq[${i}] = ${list(c.eq[view], e => `{Tilt::${{ lowshelf: 'Low', highshelf: 'High', peak: 'Peak' }[e.kind]}, ${e.hz}, ${e.gain}, ${e.q ?? .7}}`)};\n`; for (const off of [0, 1]) out += `\tC.Loops[${i}][${off}] = ${loops(view, !off)};\n`; });
    out += `\tC.Bangs = ${list(own ? c.backfires : common.pops, b => `{${str(b.clip)}, ${b.bang ?? 0}}`)};${own ? '' : ` C.Booms = ${list(common.booms, b => str(b.clip))};`}${c.turbo ? ` C.Spool = ${str(c.turbo.spool.clip)}; C.Flutter = ${str(c.turbo.flutter.clip)};` : ''}\n\tL.push_back(C);\n}\n`;
  }
  fs.writeFileSync('unreal/Source/ForARide/Sound/Sounds.inc', out);
  for (const [id, c] of Object.entries(checks)) console.log(`${id}: ${c.files} files, ${c.loops} loops, ${cars[id] ? `${cars[id].outside.length} outside + ${cars[id].inside.length} inside, ` : ''}peak ${c.peak.toFixed(3)}, clipped ${c.clipped.length ? c.clipped.join(' ') : 0}, worst seam ${c.seam.toFixed(2)} of the loop's own steepest step${c.bad.length ? `, BAD: ${c.bad.join(' ')}` : ''}`);
  console.log(`${CARS.length} cars, ${count} WAV files in ${to}`);
}
if (path.resolve(process.argv[1] ?? '') === import.meta.filename) main(process.argv[2] ?? 'unreal/Import/Sounds');
