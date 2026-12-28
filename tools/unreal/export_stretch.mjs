// Takes one stretch of the canyon map out of the game, as files that Blender and Unreal can open.
//   node tools/unreal/export_stretch.mjs <first point> <metres> <out folder>
// Writes land-near.glb, land-mid.glb, land-far.glb, road.glb, lines.glb, rails.glb, plants.json and stretch.json.
// Everything is in metres with y up, as the game has it, and measured from the road's middle point halfway along the stretch.
import fs from 'node:fs';
import zlib from 'node:zlib';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..'), [first = '10610', metres = '500', out = 'unreal-export'] = process.argv.slice(2);
let answer; globalThis.self = globalThis; globalThis.postMessage = m => { answer = m; }; // digger.js expects to run as a helper in the browser
const { Canyon, unpack } = await import(path.join(root, 'src/canyon.js')); await import(path.join(root, 'src/digger.js'));
let raw = fs.readFileSync(path.join(root, 'src/scenery/canyon.bin')); if (raw[0] === 0x1f) raw = zlib.gunzipSync(raw);
const land = unpack(raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length)), w = new Canyon(land); self.onmessage({ data: { land } });
const ask = q => { answer = null; self.onmessage({ data: { id: 1, ...q } }); return answer; };

const gap = w.roads[w.of[+first]].gap, from = +first, to = w.step(from, Math.round(+metres / gap)), mid = Math.round((from + to) / 2), O = w.pts[mid], half = w.half[mid]; fs.mkdirSync(out, { recursive: true });
const mix = (a, b, t) => a + (b - a) * t, STEEL = 1;

// A place on the road: `s` is in points along it, with a smooth curve between them.
function spot(s) {
  const i = Math.floor(s), t = s - i, a = w.pts[w.step(i, 0)], b = w.pts[w.step(i, 1)], p = w.pts[w.step(i, -1)], n = w.pts[w.step(i, 2)], c = k => { const m0 = (b[k] - p[k]) / 2, m1 = (n[k] - a[k]) / 2, t2 = t * t, t3 = t2 * t; return a[k] * (2 * t3 - 3 * t2 + 1) + m0 * (t3 - 2 * t2 + t) + b[k] * (3 * t2 - 2 * t3) + m1 * (t3 - t2); };
  const d0 = w.dir[w.step(i, 0)], d1 = w.dir[w.step(i, 1)], dx = mix(d0.x, d1.x, t), dz = mix(d0.z, d1.z, t), l = Math.hypot(dx, dz); return { x: c('x'), y: c('y'), z: c('z'), dx: dx / l, dz: dz / l, bank: mix(w.bank[w.step(i, 0)], w.bank[w.step(i, 1)], t) };
}
const on = (s, lat, up = 0) => { const p = spot(s); return [p.x - p.dz * lat - O.x, p.y + lat * p.bank + up - O.y, p.z + p.dx * lat - O.z]; };

// The smallest file that holds one mesh with several materials.
function glb(name, parts) {
  const bin = [], views = [], accessors = []; let at = 0;
  const put = (array, type, componentType, target, extra = {}) => { const b = Buffer.from(array.buffer, array.byteOffset, array.byteLength), pad = (4 - b.length % 4) % 4; views.push({ buffer: 0, byteOffset: at, byteLength: b.length, target }); bin.push(b, Buffer.alloc(pad)); at += b.length + pad; accessors.push({ bufferView: views.length - 1, componentType, count: array.length / { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4 }[type], type, ...extra }); return accessors.length - 1; };
  const primitives = parts.map((p, k) => { const lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9]; for (let i = 0; i < p.pos.length; i++) { lo[i % 3] = Math.min(lo[i % 3], p.pos[i]); hi[i % 3] = Math.max(hi[i % 3], p.pos[i]); }
    const attributes = { POSITION: put(Float32Array.from(p.pos), 'VEC3', 5126, 34962, { min: lo.map(Math.fround), max: hi.map(Math.fround) }), NORMAL: put(normals(p), 'VEC3', 5126, 34962) }; if (p.uv) attributes.TEXCOORD_0 = put(Float32Array.from(p.uv), 'VEC2', 5126, 34962); if (p.color) attributes.COLOR_0 = put(Uint8Array.from(p.color), 'VEC4', 5121, 34962, { normalized: true });
    return { attributes, indices: put(Uint32Array.from(p.ix), 'SCALAR', 5125, 34963), material: k }; });
  const json = JSON.stringify({ asset: { version: '2.0', generator: 'For a Ride' }, scene: 0, scenes: [{ nodes: [0] }], nodes: [{ mesh: 0, name }], meshes: [{ name, primitives }], materials: parts.map(p => ({ name: p.mat, pbrMetallicRoughness: { baseColorFactor: p.tint ?? [.5, .5, .5, 1], metallicFactor: 0, roughnessFactor: .9 }, doubleSided: true })), buffers: [{ byteLength: at }], bufferViews: views, accessors });
  const head = Buffer.from(json.padEnd(Math.ceil(json.length / 4) * 4)), u32 = (...v) => Buffer.from(Uint32Array.from(v).buffer); fs.writeFileSync(path.join(out, name + '.glb'), Buffer.concat([u32(0x46546c67, 2, 28 + head.length + at, head.length, 0x4e4f534a), head, u32(at, 0x004e4942), ...bin]));
  console.log(name, parts.reduce((s, p) => s + p.ix.length / 3, 0), 'triangles');
}
function normals({ pos, ix }) {
  const n = new Float32Array(pos.length); for (let i = 0; i < ix.length; i += 3) { const [a, b, c] = [ix[i] * 3, ix[i + 1] * 3, ix[i + 2] * 3], ux = pos[b] - pos[a], uy = pos[b + 1] - pos[a + 1], uz = pos[b + 2] - pos[a + 2], vx = pos[c] - pos[a], vy = pos[c + 1] - pos[a + 1], vz = pos[c + 2] - pos[a + 2], x = uy * vz - uz * vy, y = uz * vx - ux * vz, z = ux * vy - uy * vx; for (const k of [a, b, c]) { n[k] += x; n[k + 1] += y; n[k + 2] += z; } }
  for (let i = 0; i < n.length; i += 3) { const l = Math.hypot(n[i], n[i + 1], n[i + 2]) || 1; n[i] /= l; n[i + 1] /= l; n[i + 2] /= l; } return n;
}

// The land: fine near the stretch, coarser further off. Corner colours say what grows there: red for tall trees, green for bushes, blue for red rock;
// alpha is how close the road's edge is, from 1 on it to 0 at 12 m.
let x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9; for (let i = from; i <= to; i++) { const p = w.pts[i]; x0 = Math.min(x0, p.x); x1 = Math.max(x1, p.x); z0 = Math.min(z0, p.z); z1 = Math.max(z1, p.z); }
function ground(name, step, box, hole, sink) {
  const [ax, az, bx, bz] = box.map((v, i) => (i < 2 ? Math.floor : Math.ceil)(v / step) * step), nx = Math.round((bx - ax) / step), nz = Math.round((bz - az) / step), pos = [], uv = [], color = [], ix = [], c = {}, q = {};
  for (let j = 0; j <= nz; j++) for (let i = 0; i <= nx; i++) {
    const x = ax + i * step, z = az + j * step; let h = step > 8 ? w.raw(x, z) : w.terrain(x, z); w.road(x, z, q); const off = Math.abs(q.lat) - (Math.abs(q.lat) < 1e6 ? w.half[q.i] : 0);
    if (off < Math.max(.5, step * .9) && !w.bored(q)) h = Math.min(h, q.y + Math.max(-8, Math.min(8, q.lat)) * q.bank - .12 - .16 * Math.max(0, step - 1)); // never through the asphalt
    w.cover(x, z, c); pos.push(x - O.x, h - sink - O.y, z - O.z); uv.push(x - O.x, z - O.z); color.push(c.wood * 255, c.bush * 255, c.red * 255, 255 * Math.max(0, Math.min(1, 1 - off / 12)));
  }
  for (let j = 0; j < nz; j++) for (let i = 0; i < nx; i++) { const x = ax + i * step, z = az + j * step; if (hole && x >= hole[0] && x + step <= hole[2] && z >= hole[1] && z + step <= hole[3]) continue; const a = j * (nx + 1) + i; ix.push(a, a + nx + 1, a + 1, a + 1, a + nx + 1, a + nx + 2); }
  glb(name, [{ mat: 'land', tint: [.3, .28, .22, 1], pos, uv, color, ix }]); return [ax, az, bx, bz];
}
const E = Math.min(w.size / 2 - 30, 6000), keep = b => b.map(v => Math.max(-E, Math.min(E, v)));
const near = ground('land-near', .5, keep([x0 - 70, z0 - 70, x1 + 70, z1 + 70]), null, 0), inset = (b, d) => [b[0] + d, b[1] + d, b[2] - d, b[3] - d];
const middle = ground('land-mid', 4, keep([x0 - 700, z0 - 700, x1 + 700, z1 + 700]), inset(near, 4), .25); ground('land-far', 24, [-E, -E, E, E], inset(middle, 24), 3);

// The road goes on a while past both ends, so that its end is never in sight. Its place in a picture is in metres: across, then along.
const beyond = Math.round(260 / gap), A = Math.max(w.roads[w.of[from]].from + 1, from - beyond), B = Math.min(w.roads[w.of[from]].from + w.roads[w.of[from]].n - 3, to + beyond);
function ribbon(lats, up, a, b, step, mat, tint, cut) {
  const pos = [], uv = [], ix = [], n = lats.length; let r = 0; for (let s = a; s <= b + 1e-6; s += step, r++) { for (const l of lats) { const [lat, high] = Array.isArray(l) ? l : [l, 0]; pos.push(...on(s, lat, up + high)); uv.push(lat, s * gap); } if (r && !(cut && cut(s))) for (let k = 0; k < n - 1; k++) { const e = (r - 1) * n + k; ix.push(e, e + 1, e + n, e + 1, e + n + 1, e + n); } }
  return { mat, tint, pos, uv, ix };
}
const across = Array.from({ length: 21 }, (_, k) => mix(-half - .25, half + .25, k / 20)), fine = .5 / gap; glb('road', [ribbon(across, 0, A, B, fine, 'asphalt', [.08, .08, .08, 1])]);
const edge = half > 5.5 ? 4.2 : 3.65, line = (at, wide, mat, tint) => ribbon([at - wide / 2, at + wide / 2], .004, A, B, fine, mat, tint);
glb('lines', [line(-.13, .12, 'yellow', [.72, .42, .035, 1]), line(.13, .12, 'yellow', [.72, .42, .035, 1]), line(-edge, .13, 'white', [.72, .72, .69, 1]), line(edge, .13, 'white', [.72, .72, .69, 1])]);

// Steel barriers where the game has them, with a post every other point.
const beam = [[0, .42], [.02, .425], [.075, .48], [.075, .52], [.01, .56], [.01, .62], [.075, .66], [.075, .70], [.02, .755], [0, .76]], rails = [], posts = [];
for (const [k, s] of [[0, -1], [1, 1]]) { const has = i => w.guard[k][w.step(Math.floor(i), 0)] === STEEL && w.guard[k][w.step(Math.floor(i), 1)] === STEEL; let i = A; while (i < B) { if (!has(i)) { i++; continue; } let e = i; while (e < B && has(e)) e++; if (e > i + 1) rails.push(ribbon(beam.map(([o, h]) => [s * (half + 1 - o), h]), 0, i, e, 1 / 3, 'steel', [.55, .56, .57, 1])); for (let p = i; p <= e; p += 1) { const [x, y, z] = on(p, s * (half + 1.1)), d = spot(p); posts.push([x, y, z, Math.atan2(-d.dx, -d.dz)]); } i = e + 1; } }
if (rails.length) { const one = { mat: 'steel', tint: rails[0].tint, pos: [], uv: [], ix: [] }; for (const r of rails) { const n = one.pos.length / 3; for (const v of r.pos) one.pos.push(v); for (const v of r.uv) one.uv.push(v); for (const v of r.ix) one.ix.push(v + n); }
  for (const [x, y, z, a] of posts) { const c = Math.cos(a), t = Math.sin(a), n = one.pos.length / 3; for (const [u, v, h] of [[-.05, -.07, -.6], [.05, -.07, -.6], [.05, .07, -.6], [-.05, .07, -.6], [-.05, -.07, .74], [.05, -.07, .74], [.05, .07, .74], [-.05, .07, .74]]) { one.pos.push(x + u * c + v * t, y + h, z - u * t + v * c); one.uv.push(u, h); } for (const f of [[0, 4, 1, 1, 4, 5], [1, 5, 2, 2, 5, 6], [2, 6, 3, 3, 6, 7], [3, 7, 0, 0, 7, 4], [4, 7, 5, 5, 7, 6]]) one.ix.push(...f.map(v => v + n)); } glb('rails', [one]); }

// Low stone walls, as one long shape along the road: Blender and Unreal dress it with scanned stone.
{ const walls = { mat: 'stone', tint: [.4, .38, .35, 1], pos: [], uv: [], ix: [] }, box = [[-.24, -.6], [-.26, .3], [-.25, .72], [-.2, .8], [.2, .8], [.25, .72], [.26, .3], [.24, -.6]]; for (const [k, sd] of [[0, -1], [1, 1]]) for (let i = A; i < B; i++) if (w.guard[k][i] === 2) { let e = i; while (e < B && w.guard[k][e] === 2) e++; const r = ribbon(box.map(([o, h]) => [sd * (half + 1.04) + o, h]), 0, i, e, 1 / 12, 'stone'), n = walls.pos.length / 3, girth = box.map((p, j) => box.slice(1, j + 1).reduce((t, q, m) => t + Math.hypot(q[0] - box[m][0], q[1] - box[m][1]), 0)); for (const v of r.pos) walls.pos.push(v); for (let j = 0; j < r.uv.length; j += 2) walls.uv.push(girth[j / 2 % box.length], r.uv[j + 1]); for (const v of r.ix) walls.ix.push(v + n); i = e; }
  if (walls.ix.length) glb('walls', [walls]); }

// What stands where, in the game's own places. Each: x, y, z, turn, size.
const plants = {}, NAMES = ['fir_a', 'fir_b', 'fir_young', 'tree_round', 'bush'], SMALL = ['shrub0', 'shrub1', 'shrub2', 'shrub3', 'shrub4', 'shrub5', 'tuft0', 'tuft1', 'tuft2', 'stone0', 'stone1', 'stone2', 'snag'];
const gather = (size, fineOne, names, b) => { for (let x = Math.floor(b[0] / size) * size; x < b[2]; x += size) for (let z = Math.floor(b[1] / size) * size; z < b[3]; z += size) { const { list } = ask({ do: 'grove', x0: x, z0: z, size, fine: fineOne }); for (let i = 0; i < list.length; i += 6) (plants[names[list[i]]] ??= []).push([list[i + 1] - O.x, list[i + 2] - O.y, list[i + 3] - O.z, list[i + 4], list[i + 5]].map(v => +v.toFixed(3))); } };
gather(256, false, NAMES, [x0 - 600, z0 - 600, x1 + 600, z1 + 600]); gather(64, true, SMALL, near);
fs.writeFileSync(path.join(out, 'plants.json'), JSON.stringify(plants)); console.log(Object.fromEntries(Object.entries(plants).map(([k, v]) => [k, v.length])));
const track = []; for (let i = A; i <= B; i++) { const p = spot(i); track.push([p.x - O.x, p.y - O.y, p.z - O.z, p.dx, p.dz, p.bank].map(v => +v.toFixed(4))); }
fs.writeFileSync(path.join(out, 'stretch.json'), JSON.stringify({ first: from, last: to, middle: mid, origin: O, half, lane: w.lane(mid), gap, start: A, track }));
