// Where the LED modules of the police cars' light bars are, out of the browser game's src/police/policeCar.js, as numbers for Police/Lights.cpp.
//   node tools/unreal/make_leds.mjs <folder of the browser game with the police>        writes unreal/Source/ForARide/Police/Leds.inc
import fs from 'node:fs';
const text = fs.readFileSync(process.argv[2] + '/src/police/policeCar.js', 'utf8'), LEDS = Function('return ' + text.match(/const LEDS = (\{[\s\S]*?\n?\s*\]\] ?\});/)[1])();
const row = l => '{' + [l[0], l[1], l[2], l[3], l[4], l[5]].join(', ') + `, ${l[6]}, ${l[7] ? 'true' : 'false'}, ${l[8]}, ${l[9]}}`;
fs.writeFileSync(new URL('../../unreal/Source/ForARide/Police/Leds.inc', import.meta.url), '// Made by tools/unreal/make_leds.mjs from the browser game.\n' + ['explorer', 'charger', 'viper'].map(k => `const std::vector<Led> ${k[0].toUpperCase() + k.slice(1)}Leds = {\n${LEDS[k].map(l => '\t' + row(l)).join(',\n')}};`).join('\n') + '\n'); console.log(Object.entries(LEDS).map(([k, l]) => `${k} ${l.length}`).join(', '));
