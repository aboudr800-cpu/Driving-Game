// Writes the canyon and the highway for the Unreal version: node tools/unreal/export_map.mjs <out folder>     (about 50 MB each; made afresh on each computer, not kept in the repository)
import fs from 'node:fs';
import zlib from 'node:zlib';
import { Canyon, unpack, YARD } from '../../unreal/Reference/canyon.js';
import { HALF_ROAD, LANES, MEDIAN, RAIL, STEP_M, World } from '../../unreal/Reference/world.js';
import { pack } from './ride_map.mjs';
const out = process.argv[2] ?? 'unreal/Data', f = zlib.gunzipSync(fs.readFileSync('src/scenery/canyon.bin')), world = new Canyon(unpack(f.buffer.slice(f.byteOffset, f.byteOffset + f.byteLength)));
const TILE = 64, SQUARES = 64; fs.mkdirSync(out, { recursive: true });
// The fine tiles lie `near` metres to every side of the road and two tiles around a pad: `cut` is the land there, with the road cut into it, and `wild` the land everywhere else.
function write(name, { size, cell, n, near, cut, wild, ...map }) {
  const want = new Set(), add = (x, z) => want.add(Math.floor(x / TILE) + ',' + Math.floor(z / TILE)), reach = Math.ceil(near / TILE); for (const p of map.points) for (let a = -reach; a <= reach; a++) for (let b = -reach; b <= reach; b++) add(p.x + a * near / reach, p.z + b * near / reach); for (const p of map.pads) for (let a = -2; a <= 2; a++) for (let b = -2; b <= 2; b++) add(p.x + a * TILE, p.z + b * TILE);
  const tiles = [...want].map(k => { const [i, j] = k.split(',').map(Number), h = new Float32Array((SQUARES + 1) ** 2); for (let b = 0, n = 0; b <= SQUARES; b++) for (let a = 0; a <= SQUARES; a++) h[n++] = cut(i * TILE + a, j * TILE + b); return { i, j, h }; });
  const coarse = new Float32Array(n * n); for (let j = 0, k = 0; j < n; j++) for (let i = 0; i < n; i++, k++) { const x = (i + .5) * cell - size / 2, z = (j + .5) * cell - size / 2; coarse[k] = (want.has(Math.floor(x / TILE) + ',' + Math.floor(z / TILE)) ? cut : wild)(x, z); }
  const { buf } = pack({ size, ...map, coarse, coarseN: n, tiles, tile: TILE, squares: SQUARES }); fs.writeFileSync(`${out}/${name}.ride`, new Uint8Array(buf)); console.log(name + '.ride', (buf.byteLength / 1e6).toFixed(0), 'MB,', map.points.length, 'road points,', tiles.length, 'fine tiles');
}

// The canyon.
const points = world.pts.map((p, i) => ({ x: p.x, y: p.y, z: p.z, dx: world.dir[i].x, dz: world.dir[i].z, bank: world.bank[i], half: world.half[i], left: Math.min(world.edge[0][i], 1e6), right: Math.min(world.edge[1][i], 1e6), kind: world.kind[i], guardLeft: world.guard[0][i], guardRight: world.guard[1][i] }));
const roads = world.roads.map(r => ({ from: r.from, n: r.n, loop: r.loop, gap: r.gap, lanes: [world.lane(r.from)] }));
const solids = world.pads.flatMap(p => world.solids(p.x, p.z, 1e3)), pads = world.pads.map(p => ({ x: p.x, z: p.z, dx: p.dx, dz: p.dz, y: p.y, along: YARD.along, deep: YARD.deep / 2, side: p.side }));
write('canyon', { size: world.size, cell: world.cell, n: world.m, near: 72, cut: (x, z) => world.terrain(x, z), wild: (x, z) => world.natural(x, z), roads, points, solids, pads });
// The highway. Below the road itself the land lies a little lower than the asphalt; what stands beside it goes by where it runs: a steel rail, a tunnel's wall or a bridge's edge.
const way = new World(), q = {}, stands = [1, 4, 5];
const land = (x, z) => { way.road(x, z, q); const k = way.kind[q.i]; return q.lat === Infinity ? way.terrain(x, z) : !k && Math.abs(q.lat) < HALF_ROAD ? q.y + q.lat * q.bank - .25 : way.beside(x, z, q.lat, q.y, q.bank, k); };
write('highway', { size: 24576, cell: 8, n: 3072, near: 100, cut: land, wild: (x, z) => way.terrain(x, z), median: MEDIAN, solids: [], roads: [{ from: 0, n: way.n, loop: true, gap: STEP_M, lanes: LANES }],
  points: way.pts.map((p, i) => ({ x: p.x, y: p.y, z: p.z, dx: way.dir[i].x, dz: way.dir[i].z, bank: way.bank[i], half: HALF_ROAD, left: RAIL, right: RAIL, kind: way.kind[i], guardLeft: stands[way.kind[i]], guardRight: stands[way.kind[i]], open: way.open[i] })),
  pads: [{ x: way.pad.x, z: way.pad.z, dx: way.dir[way.start].x, dz: way.dir[way.start].z, y: way.pad.y, along: way.pad.r, deep: way.pad.r, side: 1, round: 1 }] });
