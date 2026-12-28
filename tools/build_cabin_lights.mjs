// Finds where the stars in the ceiling and the LED strips go, by feeling the real surfaces of each cabin with rays: node tools/build_cabin_lights.mjs
// Writes src/cabinLights.json: per car, stars [x, y, z, size, ...] and strips, each a list of points, in the model's own coordinates.
import { gunzipSync } from 'node:zlib'; import { readFileSync, writeFileSync } from 'node:fs';
const root = new URL('..', import.meta.url), sub = (a, b) => a.map((v, i) => v - b[i]), cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]], dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], norm = a => { const l = Math.hypot(...a) || 1; return a.map(v => v / l); };
// Each strip follows a seam of the car's own trim, drawn roughly here and then found exactly: [side it is looked for from, points, how far to look for the seam].
// 'door': points are [along the car, height], looked at from the middle, on both sides. 'dash': [across, height], looked at from the seats. 'console': like a door, from the seats inwards.
const CARS = {
  m4: { strips: {
      door: ['door', [[-.35, .8135], [-.25, .816], [-.12, .828], [0, .838], [.2, .853], [.41, .868]], .007], rear: ['door', [[.63, .885], [.8, .902], [1, .926], [1.12, .943]], .007], // under the silver trim round the handle, and on along the groove
      dash: ['dash', [[-.203, .797], [-.17, .7715], [-.145, .7535], [-.125, .7485], [0, .7475], [.115, .7485], [.145, .754], [.175, .769], [.2, .778], [.3, .79], [.4, .798], [.5, .807], [.6, .815], [.68, .822]], .007], // right under the silver line and the frame round the climate controls, up to its left corner
console: ['edge', 'Coloured_Material_004', [-.4, .03], [.095, .125], .664] }, // in the seam below the silver line, for as long as that runs
    feet: [.42, -.72, [-.55, -.31], [.25, .57]], // up under the dash, too deep to be seen from the seats: where to feel upwards from, how far forward, and across
    roof: [1.2, .57, -.02, 1.3], lamp: [.17, .1] },
  trackhawk: { strips: {
      door: ['door', [[-.5, 1.0565], [-.4, 1.061], [-.2, 1.072], [0, 1.0825], [.09, 1.089], [.16, 1.093]], .007], rear: ['door', [[.52, 1.0745], [.7, 1.084], [.9, 1.091], [1.08, 1.098]], .007], // under the upper trim
      dash: ['dash', [[.205, 1.034], [.25, 1.04], [.4, 1.0475], [.6, 1.054], [.69, 1.056]], .007],
      console: ['console', [[-.36, .817], [-.3, .817], [-.2, .821], [-.06, .834]], 0] },
    feet: [.56, -.78, [-.55, -.31], [.25, .57]],
    stars: 470, roof: [1.37, .66, -.42, 1.95], lamp: [.22, -.05] },
};
function load(id) {
  const b = gunzipSync(readFileSync(new URL(`src/models/${id}.bin`, root))), n = b.readUInt32LE(0), head = JSON.parse(b.subarray(4, 4 + n).toString()), buf = b.buffer.slice(b.byteOffset + 4 + n, b.byteOffset + b.length), out = [];
  for (const p of head.parts) { if (p.group !== 'body' || ['glass', 'lens'].includes(head.mats[p.mat].role)) continue; const raw = new Uint16Array(buf, p.pos, p.verts * 4), at = new (p.wide ? Uint32Array : Uint16Array)(buf, p.idx, p.tris * 3), v = i => [0, 1, 2].map(k => p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k]);
    for (let i = 0; i < at.length; i += 3) { const a = v(at[i]), c = v(at[i + 1]), d = v(at[i + 2]); out.push({ a, e: sub(c, a), f: sub(d, a), mat: p.mat, lo: [0, 1, 2].map(k => Math.min(a[k], c[k], d[k])), hi: [0, 1, 2].map(k => Math.max(a[k], c[k], d[k])) }); } }
  return out;
}
function cast(tris, o, d, max = 3) {
  const k = d.findIndex(v => v), [i, j] = [0, 1, 2].filter(n => n !== k); let t = max, hit = null; // rays run along one axis only
  for (const q of tris) { if (o[i] < q.lo[i] || o[i] > q.hi[i] || o[j] < q.lo[j] || o[j] > q.hi[j]) continue; const p = cross(d, q.f), det = dot(q.e, p); if (Math.abs(det) < 1e-9) continue; const s = sub(o, q.a), u = dot(s, p) / det; if (u < 0 || u > 1) continue; const r = cross(s, q.e), v = dot(d, r) / det; if (v < 0 || u + v > 1) continue; const w = dot(q.f, r) / det; if (w > 1e-4 && w < t) { t = w; hit = q; } }
  if (!hit) return null; let n = norm(cross(hit.e, hit.f)); if (dot(n, d) > 0) n = n.map(v => -v); return { t, n, mat: hit.mat };
}
// One strip. Rays feel the surface across the drawn line; where it steps back the seam is, and the strip lies in there, half sunk like the real ones.
const LOOK = { door: s => [0, 2, 1, s * .6, s], console: s => [0, 2, 1, s * .32, -s], dash: s => [2, 0, 1, -.14, -1] };
function strip(tris, [kind, line, reach, ...more], side) {
  if (kind === 'edge') return edge(tris, line, reach, ...more, side);
  const [deep, along, up, from, way] = LOOK[kind](side), flip = kind === 'dash' ? side : 1, pts = line.map(([a, b]) => [a * flip, b]), lo = Math.min(...pts.map(p => p[0])) - .03, hi = Math.max(...pts.map(p => p[0])) + .03, near = tris.filter(q => q.hi[along] > lo && q.lo[along] < hi && q.hi[up] > Math.min(...pts.map(p => p[1])) - .03 && q.lo[up] < Math.max(...pts.map(p => p[1])) + .03);
  const d = [0, 0, 0]; d[deep] = way; const feel = (a, b) => { const o = [0, 0, 0]; o[deep] = from; o[along] = a; o[up] = b; return cast(near, o, d, .6)?.t ?? null; }, path = [];
  for (let i = 1; i < pts.length; i++) { const [a, b] = [pts[i - 1], pts[i]], n = Math.round(Math.hypot(b[0] - a[0], b[1] - a[1]) / .01); for (let k = i > 1 ? 1 : 0; k <= n; k++) path.push([a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n]); }
  const blur = (v, r) => v.map((_, i) => { let s = 0, w = 0; for (let j = -3 * r; j <= 3 * r; j++) { const q = v[Math.min(v.length - 1, Math.max(0, i + j))], g = Math.exp(-j * j / (2 * r * r)); s += q * g; w += g; } return s / w; }), middle = (v, r) => v.map((_, i) => { const n = v.slice(Math.max(0, i - r), i + r + 1).filter(q => q !== null).sort((a, b) => a - b); return n[n.length >> 1]; });
  const smooth = blur(path.map(p => p[1]), 2), offs = reach ? path.map(([a], i) => { let best = null, most = .0003; const t = []; for (let o = -reach; o <= reach + 1e-9; o += .001) t.push(feel(a, smooth[i] + o)); for (let k = 1; k < t.length; k++) { if (t[k] === null || t[k - 1] === null) continue; const s = Math.abs(t[k] - t[k - 1]); if (s > most) { most = s; best = -reach + (t[k] > t[k - 1] ? k + 1.5 : k - 2.5) * .001; // clear of the edge that stands over it
      } } return best; }) : path.map(() => 0);
  const found = offs.filter(o => o !== null).length / offs.length, at = blur(middle(offs, 6).map(o => o ?? 0), 3).map((o, i) => smooth[i] + o), face = (a, b) => { const n = [-.003, -.0015, 0, .0015, .003].map(o => feel(a, b + o)).filter(q => q !== null).sort((p, q) => p - q); return n.length ? n[n.length >> 1] : null; }, depth = blur(middle(path.map(([a], i) => face(a, at[i])), 5), 2); // parts of the trim have thin gaps between them
  let off = 0;
  const out = path.map(([a], i) => { const t = face(a, at[i]) ?? depth[i], g = Math.min(depth[i], t) - .0016; off = Math.max(off, t - g); const p = [0, 0, 0]; p[deep] = from + way * g; p[along] = a; p[up] = at[i]; return p.map(v => +v.toFixed(4)); });
  console.log(' ', kind, side < 0 ? 'left ' : 'right', `seam found on ${Math.round(found * 100)} %, at most ${(off * 1000).toFixed(1)} mm off the surface`); return out;
}
// A strip along the outer edge of a piece of trim of its own material, felt from above: between `from` and `to` along the car, `a` to `b` out from the middle.
function edge(tris, mat, [from, to], [a, b], top, side) {
  const near = tris.filter(q => q.hi[2] > from - .02 && q.lo[2] < to + .02 && Math.max(Math.abs(q.lo[0]), Math.abs(q.hi[0])) > a - .02 && q.hi[1] > .4), pts = [];
  for (let z = from; z <= to; z += .01) { let last = null; for (let x = a; x <= b; x += .001) { const h = cast(near, [x * side, top, z], [0, -1, 0], .4); if (h?.mat === mat) last = [x, top - h.t]; else if (last && x > last[0] + .0035) break; } if (last) pts.push([...last, z]); }
  const soft = k => pts.map((_, i) => { let s = 0, w = 0; for (let j = -4; j <= 4; j++) { const q = pts[Math.min(pts.length - 1, Math.max(0, i + j))], g = Math.exp(-j * j / 5); s += q[k] * g; w += g; } return s / w; }), x = soft(0), y = soft(1);
  console.log('  edge', side < 0 ? 'left ' : 'right', `${pts.length} points, from ${pts[0][2].toFixed(2)} to ${pts.at(-1)[2].toFixed(2)}`); return pts.map((p, i) => [side * (x[i] + .0018), y[i] + .0004, p[2]].map(v => +v.toFixed(4)));
}
let seed = 5; const random = () => { seed = seed + 0x6d2b79f5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const out = {};
for (const [id, c] of Object.entries(CARS)) {
  const tris = load(id), strips = {};
  console.log(id); for (const [k, v] of Object.entries(c.strips)) for (const s of [-1, 1]) if (!(id === 'm4' && k === 'dash' && s < 0) && !(id === 'trackhawk' && k === 'dash' && s < 0)) strips[k + (s < 0 ? 'L' : 'R')] = strip(tris, v, s); // the driver's side of the dash is all wheel and dials
  for (const k of ['door', 'rear']) strips[k + 'L'] = strips[k + 'R'].map(([x, y, z]) => [-x, y, z]); // the doors are alike, and the driver's belt hangs in front of one
  { const [y, z, ...sides] = c.feet; sides.forEach(([a, b], k) => { let low = 9; for (let x = a; x <= b; x += .01) low = Math.min(low, cast(tris, [x, y, z], [0, 1, 0], .5)?.t ?? 9); const n = Math.round((b - a) / .012); strips[k ? 'feetR' : 'feetL'] = Array.from({ length: n + 1 }, (_, i) => [a + (b - a) * i / n, y + low - .004, z].map(v => +v.toFixed(4))); console.log('  feet at', (y + low).toFixed(3)); }); }
  const [y0, half, z0, z1] = c.roof, stars = []; for (let n = 0; n < 20000 && stars.length < (c.stars ?? 340); n++) { const x = (random() * 2 - 1) * half, z = z0 + random() * (z1 - z0); if (Math.abs(x) < c.lamp[0] && z < c.lamp[1]) continue; if (stars.some(p => Math.hypot(p[0] - x, p[2] - z) < .028)) continue;
    const h = cast(tris, [x, y0, z], [0, 1, 0], .6); if (!h || !/^Interior/.test(h.mat) || h.n[1] > -.8) continue; // no star where the cloth dips below it close by, at a seam or a grip
    if ([[.012, 0], [-.012, 0], [0, .012], [0, -.012]].some(([a, b]) => { const e = cast(tris, [x + a, y0, z + b], [0, 1, 0], .6); return !e || Math.abs(e.t - h.t) > .0025 + Math.hypot(h.n[0], h.n[2]) * .02; })) continue; const big = random(); stars.push([x, y0 + h.t - .003, z, big > .94 ? 1.9 : big > .7 ? 1.35 : .8 + .3 * random()]); }
  out[id] = { stars: stars.flat().map(v => +v.toFixed(4)), strips }; console.log('  stars', stars.length);
}
writeFileSync(new URL('src/cabinLights.json', root), JSON.stringify(out) + '\n');
