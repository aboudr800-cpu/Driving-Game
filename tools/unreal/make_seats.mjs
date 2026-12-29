// Writes unreal/Source/ForARide/People/Seats.inc: how the browser game's driver sits in each car, for People/AtWheel. From src/seats.json and the driver's own model.
//   node tools/unreal/make_seats.mjs <folder of the browser game>
import fs from 'node:fs'; import path from 'node:path'; import zlib from 'node:zlib'; import { fileURLToPath } from 'node:url';
const from = process.argv[2], to = path.join(path.dirname(fileURLToPath(import.meta.url)), '../../unreal/Source/ForARide/People/Seats.inc'), seats = JSON.parse(fs.readFileSync(path.join(from, 'src/seats.json')));
let raw = fs.readFileSync(path.join(from, 'src/models/driver.bin')); if (raw[0] !== 0x1f) raw = Buffer.from(raw.toString(), 'base64'); raw = zlib.gunzipSync(raw); const head = JSON.parse(raw.subarray(4, 4 + raw.readUInt32LE(0))), at = Object.fromEntries(head.bones.map(b => [b.name, b.at]));
const sub = (a, b) => a.map((x, i) => x - b[i]), dot = (a, b) => a.reduce((s, x, i) => s + x * b[i], 0), unit = a => { const l = Math.hypot(...a); return a.map(x => x / l); }, cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]], mean = (...p) => p[0].map((_, i) => p.reduce((s, x) => s + x[i], 0) / p.length);
const turn = ([x, y, z, w], v) => { const q = [x, y, z], t = cross(q, v).map(k => k * 2), u = cross(q, t); return v.map((k, i) => k + w * t[i] + u[i]); }, n = x => String(+(+x).toFixed(4)), V = a => `{${a.map(n).join(', ')}}`;
// The palm as People/Rig measures it: X from the wrist to the fingers, Z to the thumb, Y out of the palm.
const palm = s => { const b = k => at[k + s], X = unit(sub(mean(b('i1'), b('m1'), b('r1'), b('p1')), b('hand'))); let Z = sub(b('i1'), b('p1')); const d = dot(X, Z); Z = unit(Z.map((z, i) => z - X[i] * d)); return { X, Y: cross(Z, X).map(y => y * (s === 'R' ? 1 : -1)), Z }; };
const rows = Object.entries(seats).map(([id, s]) => {
  const grips = s.hands.map((h, k) => { const p = palm(k ? 'R' : 'L'), q = h.slice(3); return `{${V(h.slice(0, 3))}, ${V(turn(q, p.X))}, ${V(turn(q, p.Y))}, ${V(turn(q, p.Z))}}`; });
  const curl = Array.from({ length: 5 }, (_, f) => V([0, 1, 2].map(k => mean(...s.fingers.map(h => [2 * Math.acos(Math.min(1, Math.abs(h[f * 3 + k][3])))]))[0])));
  const pedal = k => { const p = s.pedals[k]; return p ? `{true, ${V(p.pad)}, ${n(p.hinge[0])}, ${n(p.hinge[1])}}` : '{}'; };
  return `\t{"${id}", ${n(s.k)}, ${n(s.floor)}, ${n(s.home)}, {{${s.still.map(b => V(b.slice(0, 3))).join(', ')}}}, {{${s.still.slice(0, 5).map(b => V(b.slice(3))).join(', ')}}}, {{${grips.join(', ')}}}, {{${curl.map(c => '{' + c + '}').join(', ')}}}, ${V(s.rest)}, ${pedal('gas')}, ${pedal('brake')}, ${pedal('clutch')}, {${s.knees.map(n).join(', ')}}, {${s.legs.map(n).join(', ')}},\n\t\t{${s.spokes.join(', ')}}, {{${s.rim.map(r => '{' + V(r) + '}').join(', ')}}}},`;
});
fs.writeFileSync(to, '// Written by tools/unreal/make_seats.mjs from the browser game\'s src/seats.json: how the driver sits in each car. Do not edit.\n' + rows.join('\n') + '\n'); console.log(rows.length, 'seats');
