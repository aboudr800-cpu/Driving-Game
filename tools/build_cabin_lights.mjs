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
    stars: 470, roof: [1.37, .6, -.2, 1.95], lamp: [.22, -.05] },
  // The others. The driver's side of the dash is all wheel and dials, so the line runs along the passenger's; `dash` is on the left in the two cars from Japan.
  svj: { strips: { door: ['door', [[-.665, .592], [-.556, .626], [-.432, .654], [-.198, .667], [.03, .679]], .007], dash: ['dash', [[-.14, .68], [.055, .688], [.255, .693], [.48, .698], [.63, .697]], .007] }, feet: [.4, -.69, [-.52, -.28], [.28, .52]] },
  huracan: { strips: { door: ['door', [[-.33, .556], [-.27, .556], [-.18, .556], [-.09, .556], [0, .556]], .007], dash: ['dash', [[.15, .755], [.27, .755], [.4, .755], [.5, .755], [.56, .755]], .007] }, feet: [.33, -.8, [-.5, -.28], [.28, .5]], stars: 320, roof: [1, .52, -.24, .34], lamp: [.1, -.2] },
  mclaren: { strips: { door: ['door', [[-.618, .774], [-.491, .743], [-.286, .723], [-.085, .729], [-.01, .743]], .007], dash: ['dash', [[.159, .635], [.256, .636], [.366, .645], [.498, .655], [.614, .661]], .007] }, feet: [.33, -.774, [-.52, -.28], [.28, .52]], stars: 65, apart: .034, roof: [1, .13, -.36, .24], lamp: [.12, -.3] },
  gt2rs: { strips: { door: ['door', [[-.401, .854], [-.226, .86], [-.019, .867], [.222, .875], [.42, .881]], .007], dash: ['dash', [[.135, .733], [.274, .724], [.402, .716], [.535, .707], [.644, .699]], .007] }, feet: [.427, -.457, [-.52, -.28], [.28, .52], -.577], stars: 300, roof: [1.09, .5, .03, .9], lamp: [.12, .05] },
  nismo: { strips: { door: ['door', [[-.388, .844], [-.2, .844], [.042, .844], [.255, .844], [.417, .844]], .007], dash: ['dash', [[.137, .81], [.253, .807], [.382, .803], [.498, .8], [.6, .798]], .007, -1] }, feet: [.43, -.61, [-.52, -.28], [.28, .52]], stars: 320, roof: [1.09, .52, -.12, .95], lamp: [.09, .05] },
  rx7: { strips: { door: ['door', [[-.096, .628], [.036, .668], [.203, .683], [.389, .688], [.518, .68]], .007], dash: ['dash', [[.188, .568], [.308, .569], [.429, .573], [.513, .579], [.566, .594]], .007, -1] }, feet: [.32, -.448, [-.52, -.28], [.28, .52], -.288], stars: 300, roof: [.94, .5, .16, .8], lamp: [.12, .16] },
  gtd: { strips: { door: ['door', [[-.294, .71], [-.151, .715], [.009, .72], [.169, .729], [.264, .742]], .007], dash: ['dash', [[.198, .803], [.3, .801], [.419, .8], [.56, .8], [.698, .799]], .007] }, feet: [.5, -.362, [-.52, -.28], [.28, .52], -.522], stars: 320, roof: [1.17, .5, .1, 1.2], lamp: [.17, .12] },
  nascar: { strips: {}, feet: [.45, -.3, [-.6, -.26], [.3, .52], -.48] }, // the race car only has a glow under the dash
};
// Which piece of the part a triangle hangs together with; corners at the same place count as one.
function pieces(p, raw, at) {
  const id = new Map(), W = Array.from({ length: p.verts }, (_, i) => { const k = [0, 1, 2].map(c => Math.round((p.lo[c] + raw[i * 4 + c] / 65535 * p.size[c]) * 1e4)).join(); if (!id.has(k)) id.set(k, id.size); return id.get(k); }), up = [...Array(id.size).keys()], find = a => { while (up[a] !== a) a = up[a] = up[up[a]]; return a; };
  for (let i = 0; i < at.length; i += 3) { const a = find(W[at[i]]); up[find(W[at[i + 1]])] = a; up[find(W[at[i + 2]])] = a; } return i => p.mat + p.idx + '#' + find(W[at[i]]);
}
function load(id) {
  const b = gunzipSync(readFileSync(new URL(`src/models/${id}.bin`, root))), n = b.readUInt32LE(0), head = JSON.parse(b.subarray(4, 4 + n).toString()), buf = b.buffer.slice(b.byteOffset + 4 + n, b.byteOffset + b.length), out = [];
  for (const p of head.parts) { if (p.group !== 'body' || ['glass', 'lens'].includes(head.mats[p.mat].role)) continue; const raw = new Uint16Array(buf, p.pos, p.verts * 4), at = new (p.wide ? Uint32Array : Uint16Array)(buf, p.idx, p.tris * 3), v = i => [0, 1, 2].map(k => p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k]), hangs = pieces(p, raw, at);
    for (let i = 0; i < at.length; i += 3) { const a = v(at[i]), c = v(at[i + 1]), d = v(at[i + 2]); out.push({ a, e: sub(c, a), f: sub(d, a), mat: p.mat, of: hangs(i), lo: [0, 1, 2].map(k => Math.min(a[k], c[k], d[k])), hi: [0, 1, 2].map(k => Math.max(a[k], c[k], d[k])) }); } }
  return out;
}
function cast(tris, o, d, max = 3) {
  const k = d.findIndex(v => v), [i, j] = [0, 1, 2].filter(n => n !== k); let t = max, hit = null; // rays run along one axis only
  for (const q of tris) { if (o[i] < q.lo[i] || o[i] > q.hi[i] || o[j] < q.lo[j] || o[j] > q.hi[j]) continue; const p = cross(d, q.f), det = dot(q.e, p); if (Math.abs(det) < 1e-9) continue; const s = sub(o, q.a), u = dot(s, p) / det; if (u < 0 || u > 1) continue; const r = cross(s, q.e), v = dot(d, r) / det; if (v < 0 || u + v > 1) continue; const w = dot(q.f, r) / det; if (w > 1e-4 && w < t) { t = w; hit = q; } }
  if (!hit) return null; let n = norm(cross(hit.e, hit.f)); if (dot(n, d) > 0) n = n.map(v => -v); return { t, n, mat: hit.mat, of: hit.of };
}
// One strip. Rays feel the surface across the drawn line; where it steps back the seam is, and the strip lies in there, half sunk like the real ones.
const LOOK = { door: s => [0, 2, 1, s * .6, s], console: s => [0, 2, 1, s * .32, -s], dash: s => [2, 0, 1, -.14, -1] };
function strip(tris, [kind, line, reach, ...more], side) {
  if (kind === 'edge') return edge(tris, line, reach, ...more, side);
  const [deep, along, up, from, way] = LOOK[kind](side), flip = kind === 'dash' ? side : 1, pts = line.map(([a, b]) => [a * flip, b]), lo = Math.min(...pts.map(p => p[0])) - .03, hi = Math.max(...pts.map(p => p[0])) + .03, near = tris.filter(q => q.hi[along] > lo && q.lo[along] < hi && q.hi[up] > Math.min(...pts.map(p => p[1])) - .03 && q.lo[up] < Math.max(...pts.map(p => p[1])) + .03);
  const d = [0, 0, 0]; d[deep] = way; const feel = (a, b) => { const o = [0, 0, 0]; o[deep] = from; o[along] = a; o[up] = b; return cast(near, o, d, .95)?.t ?? null; }, path = [];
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
// The lamps: where each stands (just below its glass), whether the glass is the car's own, how wide it lights and how far its glass reaches. `lens` are the glasses that had to be added: [place, way it faces, wide, high, thick in mm, round].
// `lit` at the end is how strongly the strips light this cabin: the 911's pale ceiling throws back a lot, and in the open SVJ the strips lie close to everything.
const SEAT = { m4: .375, svj: .374, huracan: .36, trackhawk: .388, mclaren: .32, gt2rs: .336, nismo: .325, rx7: .362, gtd: .37 }, map = (id, x, y, z, glass) => ({ mapL: { at: [-x, y, z], to: [x - SEAT[id], -.75, .12], edge: .78, glass }, mapR: { at: [x, y, z], to: [SEAT[id] - x, -.75, .12], edge: .78, glass } }), dome = (y, z, glass) => ({ dome: { at: [0, y, z], to: [0, -1, .15], edge: -.35, glass } });
const LAMPS = {
  m4: { ...dome(1.21, -.11, .1), ...map('m4', .069, 1.212, -.125, .035) }, svj: { ...dome(.982, -.45, .13), ...map('svj', .078, .973, -.473, .03) }, huracan: { ...dome(1.07, -.41, .1), ...map('huracan', .07, 1.068, -.43, .04) }, trackhawk: { ...dome(1.506, -.252, .045), ...map('trackhawk', .078, 1.506, -.262, .022) }, mclaren: { ...dome(1.066, -.425, .1), ...map('mclaren', .056, 1.066, -.433, .045) },
  gt2rs: { ...dome(1.182, -.132, .03), ...map('gt2rs', .072, 1.178, -.148, .022) }, nismo: dome(1.208, -.02, .07), rx7: { ...dome(1.047, .092, .1), ...map('rx7', .055, 1.047, .095, .045) }, nascar: { mapL: { at: [-.309, 1.236, -.01], to: [-.12, -.47, -.31], edge: .42, glass: .026, power: 1.7 } }, gtd: { ...dome(1.245, .055, .022), ...map('gtd', .066, 1.244, .034, .024) },
}, LENS = { trackhawk: [[[-.078, 1.5175, -.262], [-.04, -.98, .2], 20, 20, 1.6, 1], [[.078, 1.5175, -.262], [.04, -.98, .2], 20, 20, 1.6, 1]], gt2rs: [[[0, 1.194, -.134], [0, -.98, .21], 46, 12, 1.6], [[-.072, 1.19, -.146], [-.11, -.94, .33], 18, 18, 1.6, 1], [[.072, 1.19, -.146], [.11, -.94, .33], 18, 18, 1.6, 1]], gtd: [[[0, 1.2577, .057], [0, -1, .04], 30, 9, 1], [[-.066, 1.2565, .036], [0, -1, .04], 34, 11, 1], [[.066, 1.2565, .036], [0, -1, .04], 34, 11, 1]] }, POWER = { gt2rs: .8, svj: .8 }, UNSEEN = { svj: ['feetL', 'feetR'], huracan: ['feetL', 'feetR'], mclaren: ['feetL', 'feetR'], gt2rs: ['feetL', 'feetR'], rx7: ['feetR'], gtd: ['feetL'] }; // no place under these dashes is out of the driver's sight, so there is only the light, without the strip
let seed = 5; const random = () => { seed = seed + 0x6d2b79f5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const out = {};
for (const [id, c] of Object.entries(CARS)) {
  const tris = load(id), strips = {};
  console.log(id); for (const [k, v] of Object.entries(c.strips)) for (const s of [-1, 1]) if (k !== 'dash' || s === (v[3] ?? 1)) strips[k + (s < 0 ? 'L' : 'R')] = strip(tris, v.slice(0, v[0] === 'edge' ? 9 : 3), s); // the driver's side of the dash is all wheel and dials
  for (const k of ['door', 'rear']) if (strips[k + 'R']) strips[k + 'L'] = strips[k + 'R'].map(([x, y, z]) => [-x, y, z]); // the doors are alike, and the driver's belt hangs in front of one
  { const [y, zL, L, R, zR = zL] = c.feet; [L, R].forEach(([a, b], k) => { const z = k ? zR : zL; let low = 9; for (let x = a; x <= b; x += .01) low = Math.min(low, cast(tris, [x, y, z], [0, 1, 0], .5)?.t ?? 9); const n = Math.round((b - a) / .012); strips[k ? 'feetR' : 'feetL'] = Array.from({ length: n + 1 }, (_, i) => [a + (b - a) * i / n, y + low - .004, z].map(v => +v.toFixed(4))); console.log('  feet at', (y + low).toFixed(3)); }); }
  const [y0, half, z0, z1] = c.roof ?? [0, 0, 0, 0], stars = [], share = new Map(), over = tris.filter(q => q.hi[1] > y0 && q.lo[2] < z1 + .1 && q.hi[2] > z0 - .1); let felt = 0; // stars belong in the lining itself, not on the sun visors, the handles or the trim of the pillars: only in the large pieces overhead
  if (c.roof) for (let i = 0; i < 24; i++) for (let j = 0; j < 24; j++) { const h = cast(over, [((i + .5) / 12 - 1) * half, y0, z0 + (j + .5) / 24 * (z1 - z0)], [0, 1, 0], .6); if (h) { felt++; share.set(h.of, (share.get(h.of) ?? 0) + 1); } }
  if (c.roof) console.log('  overhead:', [...share].sort((a, b) => b[1] - a[1]).slice(0, 5).map(([k, n]) => `${k} ${Math.round(n / felt * 100)} %`).join(', '));
  if (c.roof) for (let n = 0; n < 20000 && stars.length < (c.stars ?? 340); n++) { const x = (random() * 2 - 1) * half, z = z0 + random() * (z1 - z0); if (Math.abs(x) < c.lamp[0] && z < c.lamp[1]) continue; if (stars.some(p => Math.hypot(p[0] - x, p[2] - z) < (c.apart ?? .028))) continue;
    const h = cast(over, [x, y0, z], [0, 1, 0], .6); if (!h || share.get(h.of) < felt * .12 || !share.has(h.of) || h.n[1] > -.9) continue; // no star where the cloth dips below it close by, at a seam or a grip
    if ([[.012, 0], [-.012, 0], [0, .012], [0, -.012]].some(([a, b]) => { const e = cast(over, [x + a, y0, z + b], [0, 1, 0], .6); return !e || Math.abs(e.t - h.t) > .0025 + Math.hypot(h.n[0], h.n[2]) * .02; })) continue; const big = random(); stars.push([x, y0 + h.t - .003, z, big > .94 ? 1.9 : big > .7 ? 1.35 : .8 + .3 * random()]); }
  const line = strips.dashR ?? strips.dashL, top = line ? [Math.max(...line.map(p => p[1])) + .02, line[line.length >> 1][2]].map(v => +v.toFixed(3)) : [9, 9]; // above this and further forward is the top of the dash
  const near = tris.filter(q => q.hi[1] > .9); for (const l of LENS[id] ?? []) { const h = cast(near, [l[0][0], l[0][1] - .05, l[0][2]], [0, 1, 0], .1); if (h) l[0] = [l[0][0], +(l[0][1] - .05 + h.t).toFixed(4), l[0][2]]; }
  out[id] = { stars: stars.flat().map(v => +v.toFixed(4)), strips, top, lamps: LAMPS[id], ...LENS[id] && { lens: LENS[id] }, ...POWER[id] && { power: POWER[id] }, ...UNSEEN[id] && { unseen: UNSEEN[id] } }; console.log('  stars', stars.length);
}
writeFileSync(new URL('src/cabinLights.json', root), JSON.stringify(out) + '\n');
