import assert from 'node:assert/strict';
import fs from 'node:fs';
import test from 'node:test';
import zlib from 'node:zlib';
import { Backroad } from '../src/backroad.js';
import { CARS, fit, STOCK } from '../src/cars.js';
import { Canyon, PARAPET, STEEL, STONE, unpack } from '../src/canyon.js';
import { Autopilot } from '../src/autopilot.js';
import { answer, Ears, pick, RAYS, wall } from '../src/echo.js';
import { Vehicle } from '../src/vehicle.js';

const file = zlib.gunzipSync(fs.readFileSync(new URL('../src/scenery/canyon.bin', import.meta.url))), world = new Canyon(unpack(file.buffer.slice(file.byteOffset, file.byteOffset + file.byteLength)));
const random = seed => () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const car = at => { const c = new Vehicle(fit(CARS[0], STOCK), world); c.place(at); return c; };

test('the loop closes, the map is about 26 miles, and every road is smooth', () => {
  assert.ok(Math.abs(world.total / 1609 - 26) < 1.5); for (const r of world.roads) for (let i = r.from; i < r.from + (r.loop ? r.n : r.n - 1); i++) { const a = world.pts[i], b = world.pts[world.step(i, 1)], d = Math.hypot(a.x - b.x, a.z - b.z); assert.ok(d > 2 && d < 4, `point ${i}: ${d}`); assert.ok(Math.abs(b.y - a.y) / d < .15, `slope at ${i}`); }
});
test('there are tunnels, bridges and a station at each end', () => { assert.ok(world.tunnels.length >= 10); assert.ok(world.bridges.length >= 3); assert.equal(world.pads.length, 2); assert.ok(world.pads[0].z < 0 && world.pads[1].z > 0); });
test('the road is where the ground is, on every road', () => { for (let i = 0; i < world.n; i += 7) for (const l of [-.8, 0, .8]) { const p = world.pts[i], d = world.dir[i], s = world.sample(p.x - d.z * l * world.half[i], p.z + d.x * l * world.half[i]); assert.ok(s.paved, `paved at ${i}`); assert.ok(Math.abs(s.h - p.y) < .9, `height at ${i}: ${s.h - p.y}`); } });
test('the land never covers the road outside tunnels', () => { let bad = 0; for (let i = 0; i < world.n; i += 5) if (world.kind[i] !== 1) for (const l of [-1, 0, 1]) { const p = world.pts[i], d = world.dir[i], x = p.x - d.z * l * world.half[i], z = p.z + d.x * l * world.half[i]; if (world.terrain(x, z) > p.y + l * world.half[i] * world.bank[i] + .6) bad++; } assert.ok(bad < 25, `${bad} places`); });
test('every drop beside a road has a rail, a wall or a parapet', () => { let bare = 0, drops = 0; for (let i = 0; i < world.n; i += 3) for (const [k, s] of [[0, -1], [1, 1]]) { if (world.kind[i] || world.joins.some(j => Math.hypot(j.x - world.pts[i].x, j.z - world.pts[i].z) < 40)) continue; const p = world.pts[i], d = world.dir[i], l = (world.half[i] + 10) * s; if (world.terrain(p.x - d.z * l, p.z + d.x * l) < p.y - 7) { drops++; if (![STEEL, STONE, PARAPET].includes(world.guard[k][i])) bare++; } } assert.ok(drops > 100 && bare < drops * .06, `${bare} of ${drops}`); });

test('a car stands still at both stations', () => { for (const h of [0, 1]) { world.home = h; const c = car(world.spawn()), x = c.pos.x, z = c.pos.z; for (let i = 0; i < 480; i++) c.step({ throttle: 0, brake: 0, steer: 0, handbrake: true }); assert.ok(Math.hypot(c.pos.x - x, c.pos.z - z) < .4); assert.ok(world.inPad(c.pos.x, c.pos.z)); } world.home = 0; });
test('walls and rails hold a car that runs into them', () => {
  for (const kind of [1, 2, 3, 4, 5]) { const k = 1, i = world.guard[k].findIndex((g, j) => g === kind && [5, 10, 15, 20, 25].every(o => world.guard[k][world.step(j, o)] === kind)); assert.ok(i >= 0, `kind ${kind}`); const s = world.spawn(i, world.lane(i)); const c = car({ ...s, yaw: s.yaw - .22 }); c.launch({ ...s, yaw: s.yaw - .22 }, 22); let out = 0; for (let n = 0; n < 480; n++) { c.step({ throttle: .3, brake: 0, steer: 0, handbrake: false }); const q = world.road(c.pos.x, c.pos.z); out = Math.max(out, Math.abs(q.lat) - world.edge[k][q.i]); } assert.ok(out < 1.2, `kind ${kind}: ${out}`); }
});
test('the pumps and the shop are solid', () => { const p = world.pads[0], x = p.x - p.dz * p.side * 21, z = p.z + p.dx * p.side * 21, o = world.rail(x, z, {}); assert.ok(o.depth > 1); assert.ok(!world.rail(p.x, p.z, {}).depth); });
test('tunnels are covered, open road is not', () => { const t = world.tunnels[0], p = world.pts[(t.from + t.to) >> 1]; assert.equal(world.covered(p.x, p.z), 1); assert.equal(world.covered(world.pts[0].x, world.pts[0].z), 0); });

const drive = (i, seconds, seed, check) => { const c = car(world.spawn(i, world.lane(i))), t = new Backroad(world, random(seed)); t.amount = 1.5; for (let n = 0; n < seconds * 60; n++) { t.step(1 / 60, c); check?.(t, n, c); } return t; };
test('traffic fills the roads near a player, one lane each way', () => { const t = drive(1300, 12, 3); assert.ok(t.list.length > 8, `${t.list.length}`); assert.ok(new Set(t.list.map(c => world.way(c.s).k)).size > 1, 'more than one road'); for (const c of t.list) if (!c.bend) assert.ok(Math.abs(c.lat - t.mid(c)) < .9); });
test('drivers turn off where roads meet, without jumping', () => { let turns = 0, far = 0; const was = new Map(); for (const [i, seed] of [[1200, 5], [6080, 8], [10822, 2]]) { was.clear(); drive(i, 100, seed, t => { for (const c of t.list) { const w = was.get(c.id); if (w && !c.loose) { far = Math.max(far, Math.hypot(c.x - w.x, c.z - w.z)); if (world.way(c.s).k !== w.k) turns++; } was.set(c.id, { x: c.x, z: c.z, k: world.way(c.s).k }); } }); } assert.ok(turns > 6, `${turns} turns`); assert.ok(far < 1.2, `moved ${far} m in a step`); });
test('traffic rarely touches and never piles up at a junction', () => { let hits = 0, n = 0, still = 0; drive(1240, 90, 11, (t, k) => { if (k % 30) return; for (const a of t.list) { n++; if (a.v < .2) still++; for (const b of t.list) if (a.id < b.id && !a.loose && Math.hypot(a.x - b.x, a.z - b.z) < 2) hits++; } }); assert.ok(hits <= 6, `${hits} overlaps in ${n}`); assert.ok(still / n < .3, `${still / n} standing`); });
test('autopilot keeps to its lane through bends', () => { const c = car(world.spawn(400, world.lane(400))), t = new Backroad(world, random(1)), a = new Autopilot(world); t.amount = 0; c.launch(world.spawn(400, world.lane(400)), 20); a.begin(c); let worst = 0; for (let n = 0; n < 240 * 40; n++) { c.step(a.drive(c, t, [], 1 / 240)); if (n % 24 === 0) worst = Math.max(worst, Math.abs(world.road(c.pos.x, c.pos.z).lat - 2.15)); } assert.ok(worst < 1.6, `${worst}`); });
test('the canyon answers back: near walls soon and loud, open country hardly at all', () => {
  const flat = { terrain: () => 0 }, cliff = { terrain: x => x > 100 ? (x - 100) * 4 : 0 }, near = { terrain: x => x > 15 ? (x - 15) * 4 : 0 }, east = Math.PI / 2;
  assert.equal(wall(flat, 0, .5, 0, 1).back, 0); const w = wall(cliff, 0, .5, 0, east), n = wall(near, 0, .5, 0, east); assert.ok(Math.abs(w.far - 100) < 4 && w.back > .9); assert.equal(wall(cliff, 0, .5, 0, -east).back, 0);
  assert.ok(Math.abs(answer(w).delay - .12 - 200 / 343) < .03); assert.ok(answer(n).level > .08 && answer(w).level > .08); assert.ok(answer(n).tone > answer(w).tone); assert.ok(answer({ far: 8, back: 1 }).level < answer(n).level); const chosen = pick([{ far: 60, back: 1 }, { far: 61, back: .9 }, { far: 90, back: .8 }, { far: 130, back: .8 }, { far: 200, back: .9 }]); assert.deepEqual(chosen, [0, 2, 3]);
  const heard = i => { const p = world.pts[i], e = new Ears(world); e.look({ x: p.x, y: p.y + .5, z: p.z }, RAYS); return pick(e.walls).reduce((s, q) => s + answer(e.walls[q]).level, 0); }; let canyon = 0, plain = 1e9; for (let i = world.roads[1].from; i < world.n; i += 40) canyon = Math.max(canyon, heard(i)); for (let i = 0; i < world.roads[0].n; i += 80) plain = Math.min(plain, heard(i)); assert.ok(canyon > .3 && canyon < 1 && plain < .05, `${canyon} and ${plain}`);
});
test('the car goes back to the road from anywhere', () => { for (const [x, z] of [[900, 900], [-5200, 3000]]) { const c = car({ x, z, yaw: 0 }); c.reset(); assert.ok(Math.abs(world.road(c.pos.x, c.pos.z).lat) < 60, `${c.pos.x} ${c.pos.z}`); } });
test('no tree grows where a far-off ridge would leave it in the air', async () => {
  const src = fs.readFileSync(new URL('../src/digger.js', import.meta.url), 'utf8'), out = []; globalThis.self = { postMessage: m => out.push(m) }; await import('../src/digger.js'); assert.ok(src.includes('crest('));
  self.onmessage({ data: { land: unpack(file.buffer.slice(file.byteOffset, file.byteOffset + file.byteLength)) } }); let trees = 0; for (let k = 0; k < 40; k++) self.onmessage({ data: { do: 'grove', id: k, x0: -4096 + (k % 8) * 1024, z0: -3000 + Math.floor(k / 8) * 1024, size: 256, fine: false } });
  for (const { list } of out) for (let i = 0; i < list.length; i += 6) { if (list[i] > 3) continue; const [x, y, z] = [list[i + 1], list[i + 2], list[i + 3]]; if (world.urban(x, z) > .3) continue; trees++; const e = (a, b) => (world.terrain(x + a, z + b) + world.terrain(x - a, z - b)) / 2; assert.ok(y + .3 - e(12, 0) < 1.25 && y + .3 - e(0, 12) < 1.25); } assert.ok(trees > 300, `${trees}`);
});

test('no grass and no land in the way at any tunnel mouth', () => {
  const out = []; globalThis.self.postMessage = m => out.push(m); const seen = new Set(), q = {};
  for (const m of world.mouths) for (const [size, kind] of [[16, 'grass'], [128, 'piece']]) for (const a of [-1, 0, 1]) for (const b of [-1, 0, 1]) { const x0 = (Math.floor(m.x / size) + a) * size, z0 = (Math.floor(m.z / size) + b) * size, id = `${kind} ${x0} ${z0}`; if (seen.has(id) || kind === 'piece' && Math.hypot(x0 + 64 - m.x, z0 + 64 - m.z) > 95) continue; seen.add(id); self.onmessage({ data: { do: kind, id, x0, z0, size, count: 2000 } }); }
  let blades = 0, near = 0; for (const d of out) { const [kind, x0, z0] = String(d.id).split(' '); if (kind === 'grass') { for (let i = 0; i < d.list.length; i += 4) { const x = d.list[i] + +x0, z = d.list[i + 2] + +z0; world.road(x, z, q); blades++; assert.ok(!(Math.abs(q.lat) < world.half[q.i]) || world.kind[q.i] === 1 && d.list[i + 1] > q.y + 9, `a blade on the road at ${q.i}`); } continue; }
    for (let i = 0; i < d.pos.length; i += 3) { const x = d.pos[i] + +x0 + 64, y = d.pos[i + 1], z = d.pos[i + 2] + +z0 + 64; for (const m of world.mouths) { const ex = x - m.x, ez = z - m.z, on = ex * m.dx + ez * m.dz, by = ez * m.dx - ex * m.dz; if (on < -.02 || on > 4 || Math.abs(by) > 7.4) continue; near++; world.road(x, z, q); const up = y - q.y - q.lat * q.bank; assert.ok(up < .03 || up > 8, `land ${up} m above the road at mouth ${m.i}`); } } }
  assert.ok(blades > 5000 && near > 100, `${blades} ${near}`);
});

test('an invisible barrier follows every road, with ways out only into the stations and the town', () => {
  world.mx = undefined; const stop = (x, z) => world.rail(x, z, {}).depth > 0;
  for (let i = 0; i < world.n; i += 2) for (const l of [-1, -.5, 0, .5, 1]) { const p = world.pts[i], d = world.dir[i], q = l * (world.half[i] - .15); assert.ok(!stop(p.x - d.z * q, p.z + d.x * q), `the road is free at ${i}`); }
  let town = 0; const S = .5, key = (a, b) => (a + 32768) * 65536 + b + 32768, seen = new Set(), at = [], far = []; for (const j of [...world.pads.map(p => p.at), ...world.gates.map(g => g.at), ...world.joins.flatMap(j => [j.point, j.tip])]) for (let k = -60; k <= 60; k++) { const p = world.pts[world.step(j, k)]; at.push([Math.round(p.x / S), Math.round(p.z / S)]); }
  while (at.length) { const [a, b] = at.pop(), k = key(a, b); if (seen.has(k)) continue; seen.add(k); if (seen.size > 9e5) break; const x = a * S, z = b * S; if (stop(x, z)) continue; const q = world.road(x, z, {}), out = Math.abs(q.lat) - world.half[q.i], yard = Math.min(...world.pads.map(p => world.yard(p, x, z))); if (!(out < 6) && world.urban(x, z) > .2) { town++; continue; } if (!(out < 9) && yard > 2) { far.push(`${q.i}`); continue; } if (Math.abs(q.lat) < 1 && yard > 2 && ![...world.pads.map(p => p.at), ...world.gates.map(g => g.at), ...world.joins.flatMap(j => [j.point, j.tip])].some(j => Math.hypot(world.pts[j].x - x, world.pts[j].z - z) < 150)) continue; at.push([a + 1, b], [a - 1, b], [a, b + 1], [a, b - 1]); }
  assert.deepEqual([...new Set(far)], []); let bare = 0; for (const k of [0, 1]) for (let i = 0; i < world.n; i++) if (world.edge[k][i] > 1e8) bare++; assert.ok(bare > 90 && bare < 140, `${bare} open points`); assert.ok(town > 100);
  let rough = 0, all = 0; for (const [x, z0] of world.gates.map(g => [g.x, world.pts[g.at].z])) for (let z = z0; z > z0 - 400; z -= 2) { const h = d => world.sample(x + 3, z + d, {}).h; all++; if (Math.abs(h(3) - 2 * h(0) + h(-3)) / 9 > .02) rough++; } assert.ok(rough < all * .03, `${rough} rough spots in the streets`);
});

test('no car can drive into a pillar or a pump, wherever it meets it', () => {
  const p = world.pads[0], spot = (u, v) => ({ x: p.x + p.dx * u - p.dz * p.side * v, z: p.z + p.dz * u + p.dx * p.side * v });
  for (const { id } of CARS) for (const [u, v, a, b] of [[0, -16.4, .42, .42], [8.2, -5.6, .42, .42], [4.1, -16.4, 3.1, .7]]) for (const miss of [0, .35, -.6]) for (const turn of [0, .35]) {
    const c = new Vehicle(fit(CARS.find(o => o.id === id), STOCK), world), post = spot(u, v), yaw = Math.atan2(-p.dx, -p.dz) + turn + (v > -10 ? Math.PI : 0), f = { x: -Math.sin(yaw), z: -Math.cos(yaw) }; let worst = 0;
    c.place({ x: post.x - f.x * (6.5 + (a > 1 ? 3 : 0)) - f.z * miss, z: post.z - f.z * (6.5 + (a > 1 ? 3 : 0)) + f.x * miss, yaw }); for (let i = 0; i < 700; i++) { c.step({ steer: 0, throttle: .5, brake: 0, handbrake: false });
      const dx = post.x - c.pos.x, dz = post.z - c.pos.z, ahead = Math.abs(dx * c.fwd.x + dz * c.fwd.z), aside = Math.abs(dx * c.right.x + dz * c.right.z); if (a < 1) worst = Math.max(worst, Math.min(c.spec.length / 2 - ahead, c.spec.width / 2 - aside)); }
    assert.ok(worst < .12, `${id}, ${miss} off, turned ${turn}: the pillar's middle got ${worst.toFixed(2)} m into the car`); assert.ok(Math.abs(c.pos.y - p.y) < 1.5, id);
  }
});
test('barriers and bridge edges do not roll a car over', () => {
  let over = 0, all = 0; for (const { id } of CARS) for (const i of [4826, 9498, 8350, 1042, 2500, 6100]) for (const v of [20, 40]) for (const a of [-.9, -.3, .3, .9]) { const c = new Vehicle(fit(CARS.find(c => c.id === id), STOCK), world), p = world.spawn(i, 1.5); p.yaw += a; c.launch(p, v); let low = 1; for (let k = 0; k < 270; k++) { c.step({ steer: -Math.sign(a), throttle: 1, brake: 0, handbrake: false }); low = Math.min(low, c.up.y); } all++; if (low < .6) over++; }
  assert.ok(over <= all * .01, `${over} of ${all}`);
});

test('scanned rock lies against the slopes and never reaches over a road', async () => {
  let got; (globalThis.self ??= {}).postMessage = m => { got = m; }; await import('../src/digger.js'); self.onmessage({ data: { land: unpack(file.buffer.slice(file.byteOffset, file.byteOffset + file.byteLength)) } });
  // The rocks' own corners, as in read() of realCar.js.
  const b = zlib.gunzipSync(fs.readFileSync(new URL('../src/scenery/canyon/crags.bin', import.meta.url))), buf = b.buffer.slice(b.byteOffset, b.byteOffset + b.byteLength), n = new DataView(buf).getUint32(0, true), head = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 4, n)));
  const shape = ['crag0~far', 'crag1~far'].map(k => { const p = head.parts.find(q => q.group === k), raw = new Uint16Array(buf, 4 + n + p.pos, p.verts * 4); return Array.from({ length: p.verts }, (_, i) => [0, 1, 2].map(a => p.lo[a] + raw[i * 4 + a] / 65535 * p.size[a])); });
  const cells = new Set(); for (let i = 0; i < world.pts.length; i += 45) { const p = world.pts[i]; cells.add(Math.floor(p.x / 64) + ',' + Math.floor(p.z / 64)); } let rocks = 0, high = 0, q = {};
  for (const c of cells) {
    const [i, j] = c.split(',').map(Number); self.onmessage({ data: { do: 'grove', x0: i * 64, z0: j * 64, size: 64, fine: true, id: 1 } }); const l = got.list;
    for (let k = 0; k < l.length; k += 6) { if (l[k] < 28) continue; rocks++; const s = l[k + 5] % 8, back = Math.floor(l[k + 4] / 7), a = l[k + 4] % 7, t = .45 - back / 40, ct = Math.cos(t), st = Math.sin(t), ca = Math.cos(a), sa = Math.sin(a);
      for (const [x, y, z] of shape[l[k] - 28]) { const Y = (y * ct - z * st) * s, Z = (y * st + z * ct) * s, X = x * s, wx = l[k + 1] + X * ca + Z * sa, wy = l[k + 2] + Y, wz = l[k + 3] - X * sa + Z * ca; world.road(wx, wz, q); if (world.kind[q.i] !== 1 && Math.abs(q.lat) < world.half[q.i] + .6) { const road = q.y + q.lat * q.bank; assert.ok(wy < road + .05 || wy > road + 9, `rock over the road at ${wx.toFixed(0)}, ${wz.toFixed(0)}`); } if (wy > world.terrain(wx, wz) + 5) high++; } }
  }
  assert.ok(rocks > 150, `only ${rocks} rocks`); assert.ok(high / rocks < 6, `${(high / rocks).toFixed(1)} corners a rock stand far off the ground`); console.log(`# ${rocks} rocks beside ${cells.size} stretches of road, ${(high / rocks).toFixed(1)} high corners each`);
});
