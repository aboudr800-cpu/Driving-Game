// Writes what the C++ traffic needs to know of every vehicle: size, weight, share of the road, colours, outline and lamps. The browser game's files stay the only place where that is decided.
//   node tools/unreal/export_traffic.mjs
import fs from 'node:fs';
import { KINDS } from '../../src/traffic.js';
import { OUTLINES } from '../../src/outlines.js';
import { SEMI, SPOTS } from '../../src/shapes.js';
const text = fs.readFileSync('src/traffic.js', 'utf8'), table = n => Function(`return ${text.match(new RegExp(`\\b${n} = (\\[\\[.*?\\]\\])`))[1]}`)(), pairs = l => l.map(p => `{${p[0]}, ${p[1]}}`).join(', '), hex = l => l.map(([c, w]) => `{0x${c.toString(16).padStart(6, '0')}, ${w}}`).join(', '), spots = l => l.map(p => `{${p.join(', ')}}`).join(', ');
const names = Object.keys(KINDS), shape = [...names, 'trailer'], out = [
  '// Made by tools/unreal/export_traffic.mjs from the browser game. Do not change it by hand.', 'static const std::vector<TrafficKind> Kinds = {',
  ...names.map(n => { const k = KINDS[n]; return `\t{"${n}", ${k.share}, ${k.length}, ${k.width}, ${k.height}, ${k.mass}, ${k.pull}, ${!!k.slow}, ${!!k.heavy}, ${!!k.own}, ${!!k.rig}},`; }), '};',
  `static const Weighted Paints = {${hex(table('PAINTS'))}};`, `static const Weighted Loads = {${hex(table('LOADS'))}};`,
  '// the right half of each, front to back, and where its lamps are: metres to the side, above the ground and behind the middle', 'static const std::vector<TrafficShape> Shapes = {',
  ...shape.map(n => `\t{"${n}", {${pairs(OUTLINES[n])}}, {${spots(SPOTS[n].front)}}, {${spots(SPOTS[n].rear)}}},`), '};', `constexpr double CabAhead = ${SEMI[0][1]}, TrailerAhead = ${SEMI[1][1]}; // of the middle of a whole rig`, ''];
fs.writeFileSync('unreal/Source/ForARide/Driving/Traffic.inc', out.join('\n')); console.log(names.length, 'kinds,', shape.length, 'shapes');
