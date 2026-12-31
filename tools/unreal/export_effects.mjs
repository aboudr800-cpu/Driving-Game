// Writes unreal/Source/ForARide/Effects/Spots.inc: where the browser game's cars have their lamps, exhaust pipes and hazard lights.   node tools/unreal/export_effects.mjs [the browser game's folder, or unreal/Import/ride-cars]
import fs from 'node:fs'; import path from 'node:path'; import { pathToFileURL } from 'node:url';
const at = path.resolve(process.argv[2] ?? 'unreal/Import/ride-cars', 'src'), { SPOTS } = await import(pathToFileURL(path.join(at, 'shapes.js'))), corners = fs.readFileSync(path.join(at, 'hazards.js'), 'utf8').match(/CORNERS = (\{.*\});/)[1], CORNERS = new Function(`return ${corners}`)(), HOT = new Function(`return ${fs.readFileSync(path.join(at, 'flames.js'), 'utf8').match(/HOT = (\{.*?\});/)[1]}`)();
const WILD = { svj: 1, huracan: .6, huracan_twin: 1, nascar: 1, rx7: .8, viper: .5, gtd: .4, nismo: .35 }; // which ones throw sparks: ours, the browser game has none
const v = p => `{${p.join(', ')}}`, l = a => `{${(a ?? []).map(v).join(', ')}}`; let out = '// Written by tools/unreal/export_effects.mjs. Do not edit by hand.\n';
SPOTS.huracan_twin = { ...SPOTS.huracan, tips: [SPOTS.huracan.twin] }; CORNERS.huracan_twin = CORNERS.huracan; // with its turbos it breathes out elsewhere
for (const [id, s] of Object.entries(SPOTS)) out += `{"${id}", ${l(s.front)}, ${l(s.rear)}, ${l(s.tips)}, ${l(CORNERS[id])}, ${v(s.way ?? [0, .06, 1])}, ${!!s.single}, ${!!HOT[id]}, ${WILD[id] ?? 0}},\n`;
fs.writeFileSync('unreal/Source/ForARide/Effects/Spots.inc', out); console.log(Object.keys(SPOTS).length, 'cars');
