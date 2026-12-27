import assert from 'node:assert/strict';
import fs from 'node:fs';
import test from 'node:test';
import zlib from 'node:zlib';
import { Backroad } from '../src/backroad.js';
import { CARS, fit, STOCK } from '../src/cars.js';
import { Canyon, PARAPET, STEEL, STONE, unpack } from '../src/canyon.js';
import { Autopilot } from '../src/autopilot.js';
import { answer, Ears, RAYS, wall } from '../src/echo.js';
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
  assert.ok(Math.abs(answer(w).delay - 200 / 343) < .03); assert.ok(answer(n).level > answer(w).level * 1.5 && answer(w).level > .08); assert.ok(answer(n).tone > answer(w).tone);
  const heard = i => { const p = world.pts[i], e = new Ears(world); e.look({ x: p.x, y: p.y + .5, z: p.z }, RAYS); return e.walls.reduce((s, q) => s + answer(q).level, 0); }; let canyon = 0, plain = 1e9; for (let i = world.roads[1].from; i < world.n; i += 40) canyon = Math.max(canyon, heard(i)); for (let i = 0; i < world.roads[0].n; i += 80) plain = Math.min(plain, heard(i)); assert.ok(canyon > .47 && plain < .05, `${canyon} and ${plain}`);
});
test('the car goes back to the road from anywhere', () => { for (const [x, z] of [[900, 900], [-5200, 3000]]) { const c = car({ x, z, yaw: 0 }); c.reset(); assert.ok(Math.abs(world.road(c.pos.x, c.pos.z).lat) < 60, `${c.pos.x} ${c.pos.z}`); } });
