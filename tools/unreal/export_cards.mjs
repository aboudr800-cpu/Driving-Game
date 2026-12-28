// What the menu's cards say about each car: name, class, number, bars and factory paints, worked out by the browser game itself.  node tools/unreal/export_cards.mjs <src folder of the browser game>
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
const at = f => import(pathToFileURL(path.resolve(process.argv[2], f))), { CARS, fit, DEFAULT_MODS } = await at('cars.js'), { rate, toSixty } = await at('rating.js');
const rows = CARS.map(c => { const s = fit(c, DEFAULT_MODS[c.id]), r = rate(s), b = Object.values(r.bars); return `\t{${JSON.stringify(c.id)}, ${JSON.stringify(c.name)}, ${JSON.stringify(r.name)}, ${r.score}, ${r.hp}, ${Math.round(s.mass)}, ${(r.top / 2.23694).toFixed(1)}, ${toSixty(s).toFixed(2)}, {${b.map(v => v.toFixed(3)).join(', ')}}, {${c.paints.map(p => '0x' + p.toString(16).padStart(6, '0')).join(', ')}}},`; });
fs.writeFileSync('unreal/Source/ForARide/UI/Cards.inc', '// Written by tools/unreal/export_cards.mjs. Do not edit by hand.\n' + rows.join('\n') + '\n'); console.log(rows.join('\n'));
