// Writes every car's figures for the Unreal version. node tools/unreal/export_cars.mjs [folder of cars.js and outlines.js]
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
const from = path.resolve(process.argv[2] ?? 'unreal/Reference'), at = f => pathToFileURL(path.join(from, f)).href, { CARS, DEFAULT_MODS } = await import(at('cars.js')), { OUTLINES } = await import(at('outlines.js'));
const num = v => { const s = String(v); return s.startsWith('.') ? '0' + s : s; }, str = v => JSON.stringify(v), pairs = l => `{${l.map(p => `{${p.map(num).join(', ')}}`).join(', ')}}`, list = l => `{${l.map(num).join(', ')}}`;
const plain = { mass: 'Mass', wheelbase: 'Wheelbase', track: 'Track', frontWeight: 'FrontWeight', cgHeight: 'CgHeight', length: 'Length', width: 'Width', height: 'Height', wheelRadius: 'WheelRadius', torque: 'Torque', idle: 'Idle', redline: 'Redline', reverse: 'Reverse', final: 'Final', shiftTime: 'ShiftTime', frontDrive: 'FrontDrive', diffLock: 'DiffLock', dragArea: 'DragArea', downforce: 'Downforce', grip: 'Grip', rearGrip: 'RearGrip', ride: 'Ride', brake: 'Brake', steerLock: 'SteerLock', nose: 'Nose', swing: 'Swing', loadSense: 'LoadSense', slide: 'Slide', column: 'Column' };
const known = new Set([...Object.keys(plain), 'id', 'name', 'note', 'curve', 'gears', 'tuning', 'swap', 'paints', 'eye', 'sound', 'hood', 'livery', 'wrap', 'netted']); // the last three only change how a car looks
let out = '// Written by tools/unreal/export_cars.mjs from the browser game\'s cars.js. Do not edit by hand.\n';
for (const c of CARS) {
  for (const k in c) if (!known.has(k)) throw new Error(`${c.id}: nobody has said what "${k}" is in Unreal`);
  const m = DEFAULT_MODS[c.id], set = ['exhaust', 'wing', 'wide', 'lowered', 'wheels', 'splitter', 'skirts', 'hood', 'roof'].filter(k => m[k]).map(k => ` C.Usual.b${k[0].toUpperCase() + k.slice(1)} = true;`).join('');
  out += `{\n\tCarSpec C; C.Id = ${str(c.id)}; C.Name = ${str(c.name)}; C.Note = ${str(c.note)};\n\t${Object.entries(plain).filter(([k]) => c[k] !== undefined).map(([k, n]) => `C.${n} = ${num(c[k])};`).join(' ')}\n\tC.Pull.Points = ${pairs(c.curve)}; C.Gears = ${list(c.gears)}; C.Tuning = ${list(c.tuning)}; C.Paints = {${c.paints.map(p => '0x' + p.toString(16).padStart(6, '0')).join(', ')}}; C.Eye = {{${c.eye.map(num).join(', ')}}}; C.Hood = {{${(c.hood ?? [0, +(c.height * .86).toFixed(4), -.75]).map(num).join(', ')}}};\n`;
  if (c.swap) out += `\tC.Big = Swap{${str(c.swap.name)}, ${num(c.swap.torque)}, ${num(c.swap.redline)}, Curve{${pairs(c.swap.curve)}}, ${!!c.swap.drift}};\n`;
  out += `\tC.Usual.Engine = ${m.engine};${set}\n\tC.SoundBright = ${num(c.sound.bright)}; C.SoundWhistle = ${num(c.sound.whistle)}; C.SoundGain = ${num(c.sound.gain ?? 1)}; C.SoundPops = ${num(c.sound.pops ?? .4)};\n\tC.HalfOutline = ${pairs(OUTLINES[c.id])};\n\tL.push_back(C);\n}\n`;
}
fs.writeFileSync('unreal/Source/ForARide/Driving/Cars.inc', out); console.log(CARS.length, 'cars', out.length, 'bytes');
