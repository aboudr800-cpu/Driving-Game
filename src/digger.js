// Runs beside the game, on a processor core of its own: shapes the canyon's land piece by piece, says what grows where, and works out how far
// the mountains' shadows reach. The game never waits for it.
import { Canyon, LID } from './canyon.js';
import { noise, smooth } from './world.js';

const N = 64; let world, high, cut; // squares along each side of a piece of land; heights 4 m apart, with the roads cut into them
const random = seed => () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const fold = v => { const e = 6100, w = 4 * e; v = ((v + e) % w + w) % w; return v < 2 * e ? v - e : 3 * e - v; }; // past the edge of the map the land is mirrored

// The land beyond the map: the same mountains again, higher and higher, and open sea on the other side.
function beyond(x, z) {
  const d = Math.max(0, Math.abs(x) - 6100, Math.abs(z) - 6100), v = x * .447 + z * .894; if (!d) return world.raw(x, z); const h = world.raw(fold(x), fold(z)), sea = smooth(1500, 3400, v + (noise(x / 2600, z / 2600) - .5) * 1800);
  return h * (1 + smooth(400, 9000, d) * .5) * (1 - sea) - 40 * sea * smooth(0, 700, d);
}

const at = {}, near = {};
function piece({ x0, z0, size }) {
  const s = size / N, n = N + 3, H = new Float32Array(n * n), cx = x0 + size / 2, cz = z0 + size / 2, far = size > 1024; let lo = 1e9, hi = -1e9;
  for (let j = 0; j < n; j++) for (let i = 0; i < n; i++) {
    const x = x0 + (i - 1) * s, z = z0 + (j - 1) * s; let h = far ? world.raw(x, z) : world.terrain(x, z);
    { const q = world.road(x, z, at), a = Math.abs(q.lat); if (a < 40 && world.kind[q.i] !== 2 && !world.bored(q) && q.past < s) { const off = a - world.half[q.i]; if (off < Math.max(2, s * .9)) h = Math.min(h, q.y + Math.max(-8, Math.min(8, q.lat)) * q.bank - .1 - .16 * Math.max(0, s - 1)); } else if (a < 40 && world.kind[q.i] === 2) h = Math.min(h, q.y - 3); }
    if (s > 1) for (const p of world.pads) if (world.yard(p, x, z) < s) h = Math.min(h, p.y - .1 - .16 * (s - 1));
    H[j * n + i] = h;
  }
  const V = (N + 1) ** 2, rim = V + 4 * (N + 1); let pos = new Float32Array(rim * 3), nor = new Int8Array(rim * 4);
  for (let j = 0, k = 0; j <= N; j++) for (let i = 0; i <= N; i++, k++) {
    const c = (j + 1) * n + i + 1, y = H[c], nx = (H[c - 1] - H[c + 1]) / (2 * s), nz = (H[c - n] - H[c + n]) / (2 * s), l = 127 / Math.hypot(nx, 1, nz); if (y < lo) lo = y; if (y > hi) hi = y;
    pos[k * 3] = i * s - size / 2; pos[k * 3 + 1] = y; pos[k * 3 + 2] = j * s - size / 2; nor[k * 4] = nx * l; nor[k * 4 + 1] = l; nor[k * 4 + 2] = nz * l;
  }
  const mouths = s <= 16 ? world.mouths.filter(m => Math.abs(m.x - cx) < size / 2 + 24 && Math.abs(m.z - cz) < size / 2 + 24) : [];
  const open = (x, z) => { const q = world.road(x, z, at), a = Math.abs(q.lat); return a < 9 + s && world.bored(q) || mouths.some(m => Math.abs((x - m.x) * m.dx + (z - m.z) * m.dz) < s + 2 && Math.abs((x - m.x) * m.dz - (z - m.z) * m.dx) < 14 + s); }; // no skirt may hang into a tunnel
  // A skirt hangs from the rim, so no gap shows where a fine piece meets a coarse one.
  for (let e = 0, k = V; e < 4; e++) for (let i = 0; i <= N; i++, k++) { const o = e === 0 ? i : e === 1 ? N * (N + 1) + i : e === 2 ? i * (N + 1) : i * (N + 1) + N; pos[k * 3] = pos[o * 3]; pos[k * 3 + 1] = pos[o * 3 + 1] - (open(pos[o * 3] + cx, pos[o * 3 + 2] + cz) ? 0 : 1.2 * s + 1); pos[k * 3 + 2] = pos[o * 3 + 2]; nor.copyWithin(k * 4, o * 4, o * 4 + 4); }
  // At a tunnel's mouth the land is cut along the stone front: the ground in front runs up to it, the hill starts behind its coping, and the opening is left free.
  const holes = [], P = [], M = [], more = [], edge = 13.1;
  for (const m of mouths) for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) {
    const c = [0, 1, 2, 3].map(k => { const x = x0 + (i + (k & 1)) * s, z = z0 + (j + (k >> 1)) * s, ex = x - m.x, ez = z - m.z; return { x, z, y: H[(j + 1 + (k >> 1)) * n + i + 1 + (k & 1)], on: ex * m.dx + ez * m.dz, by: ez * m.dx - ex * m.dz }; });
    if (c.every(p => p.on > 0) || c.every(p => p.on <= 0) || Math.min(...c.map(p => p.by)) > edge || Math.max(...c.map(p => p.by)) < -edge || !c.some(p => p.y > m.y + 1 || p.on > 0) || Math.abs(c[0].on) > 3 * s + 1) continue; holes.push(j * N + i);
    const add = list => { const b = rim + P.length / 3, [p, q, r] = list, ux = q.x - p.x, uy = q.y - p.y, uz = q.z - p.z, vx = r.x - p.x, vy = r.y - p.y, vz = r.z - p.z; let nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx; const l = 127 / (Math.hypot(nx, ny, nz) || 1) * (ny < 0 ? -1 : 1); for (const o of list) { P.push(o.x - cx, o.y, o.z - cz); M.push(nx * l, ny * l, nz * l, 0); } more.push(b, b + 2, b + 1, b + 1, b + 2, b + 3); };
    const to = (p, y) => ({ x: p.x - m.dx * p.on, z: p.z - m.dz * p.on, y }), foot = p => { const x = p.x - m.dx * (p.on + .3), z = p.z - m.dz * (p.on + .3); const road = m.y + p.by * m.s * world.bank[m.i]; return Math.abs(p.by) < 8.4 ? Math.min(road - .12, p.on > 0 ? 1e9 : p.y) : world.terrain(x, z); };
    add(c.map(p => p.on > 0 ? to(p, foot(p)) : p)); add(c.map(p => p.on > 0 ? p : to(p, m.y + LID)));
    const side = c.map(p => p.by); if (Math.min(...side) > 8 || Math.max(...side) < -8) { const l = c.reduce((a, p) => p.by < a.by ? p : a), r = c.reduce((a, p) => p.by > a.by ? p : a), w = [to(l, foot(l)), to(r, foot(r)), to(l, m.y + LID), to(r, m.y + LID)]; add(w); add([w[1], w[0], w[3], w[2]]); }
  }
  if (P.length) { const a = new Float32Array(pos.length + P.length), b = new Int8Array(nor.length + M.length); a.set(pos); a.set(P, pos.length); b.set(nor); b.set(M, nor.length); pos = a; nor = b; }
  return [{ pos, nor, lo, hi, holes, more }, [pos.buffer, nor.buffer]];
}

// What stands in one square of ground, 64 m a side when fine and 256 m when not: [kind, x, y, z, turn, size] each.
const plain = (x, z) => { const s = world.sample(x, z, near); return s.h; };
function grove({ x0, z0, size, fine }) {
  const rnd = random(Math.imul(x0 | 0, 73856093) ^ Math.imul(z0 | 0, 19349663) ^ (fine ? 5 : 0)), out = [], c = {};
  const spot = (count, take) => { for (let k = 0; k < count; k++) { const x = x0 + rnd() * size, z = z0 + rnd() * size, q = world.road(x, z, at), a = Math.abs(q.lat), kind = a < Infinity ? world.kind[q.i] : 0, clear = kind === 1 && world.bored(q) ? 99 : a - (a < Infinity ? world.half[q.i] : 0); if (kind === 2 && a < 9 || world.yard(world.pads[0], x, z) < 1.5 || world.yard(world.pads[1], x, z) < 1.5) continue; if (world.mouths.some(m => Math.hypot(m.x - x, m.z - z) < 17)) continue; take(x, z, clear, q); } };
  const slope = (x, z, h) => Math.max(Math.abs(world.terrain(x + 1.5, z) - h), Math.abs(world.terrain(x, z + 1.5) - h)) / 1.5;
  const crest = (x, z, h) => Math.max(h - (world.terrain(x + 12, z) + world.terrain(x - 12, z)) / 2, h - (world.terrain(x, z + 12) + world.terrain(x, z - 12)) / 2); // sharp ridges are drawn a little lower from far off, which would leave a tree in the air
  if (!fine) spot(2600, (x, z, clear) => { // trees and the bigger bushes: 0 fir, 1 the other fir, 2 young, 3 round, 4 bush
    if (clear < 4.5) return; const town = world.urban(x, z); world.cover(x, z, c); const r = rnd();
    if (town > .3) { const gap = (v, w) => Math.abs(((v % w) + w * 1.5) % w - w / 2), sx = gap(x + 17.5, 230), sz = gap(z - 3142.5, 184), m = Math.min(sx, sz); if (!(m > 8.2 && m < 9.9 && Math.max(sx, sz) > 13) || rnd() > .8) return; const h = world.terrain(x, z); out.push(3, x, h - .15, z, rnd() * 6.3, 1.6 + rnd() * .9); return; }
    const tree = r < c.wood * .42, bush = !tree && rnd() < .06 + c.bush * .74 * (c.wood > .5 ? .5 : 1); if (!tree && !bush) return; const h = world.terrain(x, z); if (h < 2.5) return; const sl = slope(x, z, h); if (sl > (tree ? 1.05 : 1.5)) return; if (tree && (clear < 7 || crest(x, z, h) > 1.2)) return;
    if (tree) { const p = rnd(), k = h < 60 && p < .5 ? 3 : p < .4 ? 0 : p < .68 ? 1 : p < .9 ? 2 : 3; out.push(k, x, h - .3, z, rnd() * 6.3, k === 2 ? .7 + rnd() * .9 : k === 3 ? 1.2 + rnd() * 1.2 : .7 + rnd() * .65); }
    else out.push(4, x, h - .2, z, rnd() * 6.3, 1.1 + rnd() ** 2 * 2.4);
  });
  else spot(560, (x, z, clear) => { // small things, seen from close by: 0-5 shrubs, 6-8 grass, 9-11 stones, 12 dead trunks
    if (clear < 2.6) return; if (world.urban(x, z) > .3) return; const h = world.terrain(x, z); if (h < 1.2) return; world.cover(x, z, c); const sl = slope(x, z, h), r = rnd();
    if (sl > .5 && sl < .95 && r < .1 || r < .035 && sl < .95 || sl < .7 && clear > 2.8 && clear < 9 && r < .09) { const big = rnd() ** 4, k = 9 + Math.floor(rnd() * 3); out.push(k, x, h - .12 - big * .5, z, rnd() * 6.3, k === 11 ? .4 + big * 3 : .15 + rnd() * .35 + big * 1.8); return; }
    if (r > .9985 && clear > 12 && sl < .9) { out.push(12, x, h - .3, z, rnd() * 6.3, 1.5 + rnd() * 1.6); return; }
    if (sl > 1.3) return; if (rnd() < .22 + c.bush * .5) { const p = rnd(), k = p < .16 ? 0 : p < .3 ? 1 : p < .48 ? 2 : p < .62 ? 3 : p < .82 ? 4 : 5; out.push(k, x, h - .06, z, rnd() * 6.3, k < 2 ? .7 + rnd() * .8 : k < 4 ? 2 + rnd() * 2 : 1.4 + rnd() * 1.6); }
    else if (sl < 1) for (let a = 0; a < 5; a++) { const X = x + rnd() * 2.6 - 1.3, Z = z + rnd() * 2.6 - 1.3; out.push(6 + Math.floor(rnd() * 3), X, world.terrain(X, Z) - .03, Z, rnd() * 6.3, 1.1 + rnd() * 1.1); }
  });
  // Scanned rock faces let into whatever is too steep for soil: 28 a narrow one, 29 a broad one. How far each leans back is packed in with its turn (sevens), how red it is with its size (eights).
  if (fine) spot(420, (x, z, clear) => {
    if (rnd() < .25 || world.urban(x, z) > .3 || world.mouths.some(m => Math.hypot(m.x - x, m.z - z) < 34)) return; const h = world.terrain(x, z); if (h < 2) return; const s = 2.5, gx = (world.terrain(x + s, z) - world.terrain(x - s, z)) / (2 * s), gz = (world.terrain(x, z + s) - world.terrain(x, z - s)) / (2 * s), sl = Math.hypot(gx, gz); if (sl < .82) return;
    const broad = rnd() < .5 && clear > 16, size = Math.min((broad ? .55 : 1) * (.75 + rnd() ** 1.7 * 1.25), (clear - 1.2) / (broad ? 2.2 : 1.3)); if (size < .45) return; world.cover(x, z, c); const n = Math.hypot(sl, 1), lean = Math.max(0, Math.min(63, Math.round(Math.asin(1 / n) * 40))), up = (broad ? 3.2 : 2.1) * size, k = 1 / (sl * n);
    // It must lie against the slope all over: nothing that would hang in the air past a ledge or a corner, and nothing near the road.
    const w = (broad ? 10.1 : 4.1) * size, ux = gx / sl, uz = gz / sl; for (let a = -1; a <= 1; a += .5) for (let b = -1; b <= 1; b += .5) { const v = b * up / n, X = x + ux * v - uz * a * w, Z = z + uz * v + ux * a * w, off = world.terrain(X, Z) - h - sl * v; if (off < -.45 * size - .35 || off > 3 * size + 1) return; const e = world.road(X, Z, near); if (Math.abs(e.lat) < world.half[e.i] + 2.2 + 1.2 * size) return; }
    out.push(broad ? 29 : 28, x - gx * k * up + gx / n * size * .95, h - sl * sl * k * up - size * .95 / n, z - gz * k * up + gz / n * size * .95, (Math.atan2(-gx, -gz) + (rnd() - .5) * .7 + 12.566) % 6.283 + 7 * lean, size + 8 * Math.round(c.red * 15));
  });
  const list = Float32Array.from(out); return [{ list }, [list.buffer]];
}

// Pictures of the whole map for the ground's shader: which way every spot faces and how much sky it sees; and what grows there.
function maps() {
  const n = world.m, S = world.size, c = world.cell, face = new Uint8Array(n * n * 4), h = cut;
  // Open sky: how far a place lies below the average around it, near and further off.
  const q = n / 8, low = new Float32Array(q * q); for (let j = 0; j < q; j++) for (let i = 0; i < q; i++) { let s = 0; for (let b = 0; b < 8; b += 2) for (let a = 0; a < 8; a += 2) s += h[(j * 8 + b) * n + i * 8 + a]; low[j * q + i] = s / 16; }
  const blur = (src, r) => { let A = src; for (const [di, dj] of [[1, 0], [0, 1], [1, 0], [0, 1]]) { const B = new Float32Array(q * q); for (let j = 0; j < q; j++) { let s = 0; const g = k => { k = Math.max(0, Math.min(q - 1, k)); return di ? A[j * q + k] : A[k * q + j]; }; for (let k = -r; k <= r; k++) s += g(k); for (let k = 0; k < q; k++) { B[di ? j * q + k : k * q + j] = s / (2 * r + 1); s += g(k + r + 1) - g(k - r); } } A = B; } return A; };
  const w1 = blur(low, 2), w2 = blur(low, 6), soft = (A, x, y) => { const u = Math.max(0, Math.min(q - 1.001, x / 8 - .5)), v = Math.max(0, Math.min(q - 1.001, y / 8 - .5)), i = u | 0, j = v | 0, a = u - i, b = v - j, k = j * q + i; return (A[k] * (1 - a) + A[k + 1] * a) * (1 - b) + (A[k + q] * (1 - a) + A[k + q + 1] * a) * b; };
  for (let j = 0, k = 0; j < n; j++) for (let i = 0; i < n; i++, k++) {
    const l = h[i ? k - 1 : k], r = h[i < n - 1 ? k + 1 : k], u = h[j ? k - n : k], d = h[j < n - 1 ? k + n : k], nx = (l - r) / (2 * c), nz = (u - d) / (2 * c), len = 127 / Math.sqrt(nx * nx + 1 + nz * nz), y = h[k];
    const open = 1 - Math.max(0, Math.min(.42, (soft(w1, i, j) - y) / 110)) - Math.max(0, Math.min(.35, (soft(w2, i, j) - y) / 420)); face[k * 4] = 128 + nx * len; face[k * 4 + 1] = 128 + nz * len; face[k * 4 + 2] = Math.max(60, open * 255); face[k * 4 + 3] = 255;
  }
  const m = 1024, grow = new Uint8Array(m * m * 4), o = {}; for (let j = 0, k = 0; j < m; j++) for (let i = 0; i < m; i++, k += 4) { const x = (i + .5) / m * S - S / 2, z = (j + .5) / m * S - S / 2; world.cover(x, z, o); grow[k] = o.wood * 255; grow[k + 1] = o.bush * 255; grow[k + 2] = o.red * 255; grow[k + 3] = world.urban(x, z) * 255; }
  return [{ face, grow, n, m }, [face.buffer, grow.buffer]];
}

// The height below which the ridges keep the sun away, for every 8 m of the map. One pass over the map, walking away from the sun.
function shade({ sun: [sx, sy, sz] }) {
  const n = world.m / 2, c = world.cell * 2, out = new Float32Array(n * n); if (!high) { high = new Float32Array(n * n); for (let j = 0; j < n; j++) for (let i = 0; i < n; i++) high[j * n + i] = Math.max(cut[2 * j * 2 * n + 2 * i], cut[(2 * j + 1) * 2 * n + 2 * i + 1]); }
  const flat = Math.hypot(sx, sz) || 1e-6, rows = Math.abs(sz) > Math.abs(sx), a = rows ? sz : sx, b = rows ? sx : sz, dir = a > 0 ? -1 : 1, slip = b / Math.abs(a), fall = Math.max(sy, .01) / flat * c * Math.hypot(1, slip); // from row to row, starting on the sun's side
  for (let r = 0, j = dir > 0 ? 0 : n - 1; r < n; r++, j += dir) for (let i = 0; i < n; i++) { const k = rows ? j * n + i : i * n + j; let s = -1e3; if (r) { const f = i + slip, i0 = Math.floor(f), t = f - i0, g = x => { x = Math.max(0, Math.min(n - 1, x)); const p = rows ? (j - dir) * n + x : x * n + j - dir; return Math.max(out[p], high[p]); }; s = g(i0) * (1 - t) + g(i0 + 1) * t - fall; } out[k] = s; }
  return [{ ridge: out, n }, [out.buffer]];
}

// Everything past the map's edge, as one coarse mesh with a hole for the map itself.
function rim() {
  const S = 192, n = 224, O = -n * S / 2, P = new Float32Array((n + 1) ** 2 * 3), M = new Float32Array((n + 1) ** 2 * 3), I = []; const o = {};
  for (let j = 0, k = 0; j <= n; j++) for (let i = 0; i <= n; i++, k++) { const x = O + i * S, z = O + j * S, inside = Math.abs(x) < 6050 && Math.abs(z) < 6050; P.set([x, inside ? world.raw(x, z) - 60 : beyond(x, z) - (Math.max(Math.abs(x), Math.abs(z)) < 6400 ? 4 : 0), z], k * 3); if (!inside) { world.cover(fold(x), fold(z), o); M.set([o.wood, o.bush, o.red], k * 3); } if (i < n && j < n && !(Math.abs(x + S / 2) < 5800 && Math.abs(z + S / 2) < 5800)) I.push(k, k + n + 1, k + 1, k + 1, k + n + 1, k + n + 2); }
  const idx = Uint32Array.from(I); return [{ P, M, I: idx }, [P.buffer, M.buffer, idx.buffer]];
}

// Inside a tunnel's stone front, where the hill's edge runs over the road. Nothing grows there.
const atMouth = (x, z) => world.mouths.some(m => { const ex = x - m.x, ez = z - m.z, on = ex * m.dx + ez * m.dz; return on > -2.6 && on < 3.5 && Math.abs(ez * m.dx - ex * m.dz) < 13.6; });

// Where blades of grass stand in one square: x and z from its corner, height, turn. In no order, so that drawing fewer thins it evenly.
function grass({ x0, z0, size, count }) {
  const rnd = random(Math.imul(x0 | 0, 83492791) ^ Math.imul(z0 | 0, 19349663)), out = new Float32Array(count * 4); let n = 0, lo = 1e9, hi = -1e9;
  const none = world.pads.some(p => world.yard(p, x0 + size / 2, z0 + size / 2) < -size) || world.sea(x0 + size / 2, z0 + size / 2); if (!none) for (let k = 0; k < count; k++) {
    const x = x0 + rnd() * size, z = z0 + rnd() * size, turn = rnd() * 6.283, q = world.road(x, z, at), a = Math.abs(q.lat), kind = a < Infinity ? world.kind[q.i] : 0, clear = kind === 1 && world.bored(q) ? 99 : a - (a < Infinity ? world.half[q.i] : 0);
    if (clear < 1.5 + 1.1 * rnd() || kind === 2 && a < 9 || atMouth(x, z) || world.yard(world.pads[0], x, z) < 1 || world.yard(world.pads[1], x, z) < 1) continue; const h = world.terrain(x, z); if (h < 3.4) continue;
    const sl = Math.max(Math.abs(world.terrain(x + .8, z) - h), Math.abs(world.terrain(x, z + .8) - h)) / .8; if (sl > .62) continue; out.set([x - x0, h, z - z0, turn], n++ * 4); lo = Math.min(lo, h); hi = Math.max(hi, h);
  }
  const list = out.slice(0, n * 4); return [{ list, lo, hi }, [list.buffer]];
}

// Needles, twigs and small stones at the road's edge and under the trees: x and z from the square's corner, height, turn, the way the ground leans, and how much of it is needles.
function litter({ x0, z0, size, count }) {
  const rnd = random(Math.imul(x0 | 0, 51234931) ^ Math.imul(z0 | 0, 77349663)), out = new Float32Array(count * 7), o = {}; let n = 0, lo = 1e9, hi = -1e9; if (world.sea(x0 + size / 2, z0 + size / 2)) return [{ list: new Float32Array(0), lo, hi }, []];
  for (let k = 0; k < count; k++) {
    const x = x0 + rnd() * size, z = z0 + rnd() * size, turn = rnd() * 6.283, luck = rnd(), q = world.road(x, z, at), a = Math.abs(q.lat), kind = a < Infinity ? world.kind[q.i] : 0, half = a < Infinity ? world.half[q.i] : 0, clear = kind === 1 && world.bored(q) ? 99 : a - half;
    if (clear < -1.5 || kind === 2 && a < 9 || kind === 1 && a < 9 || atMouth(x, z) || world.yard(world.pads[0], x, z) < 1 || world.yard(world.pads[1], x, z) < 1 || world.urban(x, z) > .3) continue;
    world.cover(x, z, o); const near_ = clear < 0 ? .5 * (1 + clear / 1.5) ** 2 : clear < 2.6 ? 1 : Math.max(0, 1 - (clear - 2.6) / 5), wood = Math.min(1, o.wood * 1.7), drift = noise(x / 1.7, z / 1.7) * .6 + noise(x / 5.3 + 9, z / 5.3) * .4, p = Math.max(near_ * (.25 + .9 * wood) * Math.max(0, Math.min(1.3, drift * 3.2 - .75)), clear > 4 ? wood * .22 : 0); if (luck > p) continue; // blown together in drifts
    const e = .5, s = world.sample(x, z, near), h = s.h; if (h < 2.6) continue; const lx = (world.sample(x + e, z, near).h - h) / e, lz = (world.sample(x, z + e, near).h - h) / e; if (Math.abs(lx) > 1 || Math.abs(lz) > 1) continue; out.set([x - x0, h, z - z0, turn, lx, lz, wood], n++ * 7); lo = Math.min(lo, h); hi = Math.max(hi, h);
  }
  const list = out.slice(0, n * 7); return [{ list, lo, hi }, [list.buffer]];
}

const DO = { piece, grove, grass, litter, maps, shade, rim };
self.onmessage = ({ data }) => {
  if (data.land) { world = new Canyon(data.land); const n = world.m; cut = world.h.slice(); for (const p of world.pts) { const i0 = Math.floor((p.x + world.size / 2) / world.cell), j0 = Math.floor((p.z + world.size / 2) / world.cell); for (let b = -7; b <= 7; b++) for (let a = -7; a <= 7; a++) { const k = (j0 + b) * n + i0 + a; if (cut[k] === world.h[k]) cut[k] = world.terrain((i0 + a + .5) * world.cell - world.size / 2, (j0 + b + .5) * world.cell - world.size / 2) + 1e-5; } } return; }
  const [reply, move] = DO[data.do](data); self.postMessage({ id: data.id, ...reply }, move);
};
