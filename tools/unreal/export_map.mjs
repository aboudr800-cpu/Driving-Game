// Writes the canyon map for the Unreal version: node tools/unreal/export_map.mjs <out folder>     (about 60 MB; made afresh on each computer, not kept in the repository)
import fs from 'node:fs';
import zlib from 'node:zlib';
import { Canyon, unpack, YARD } from '../../unreal/Reference/canyon.js';
import { pack } from './ride_map.mjs';
const out = process.argv[2] ?? 'unreal/Data', f = zlib.gunzipSync(fs.readFileSync('src/scenery/canyon.bin')), world = new Canyon(unpack(f.buffer.slice(f.byteOffset, f.byteOffset + f.byteLength)));
const TILE = 64, SQUARES = 64, NEAR = 72, C = world.cell, N = world.m, q = {}; fs.mkdirSync(out, { recursive: true });
const points = world.pts.map((p, i) => ({ x: p.x, y: p.y, z: p.z, dx: world.dir[i].x, dz: world.dir[i].z, bank: world.bank[i], half: world.half[i], left: Math.min(world.edge[0][i], 1e6), right: Math.min(world.edge[1][i], 1e6), kind: world.kind[i], guardLeft: world.guard[0][i], guardRight: world.guard[1][i] }));
const roads = world.roads.map(r => ({ from: r.from, n: r.n, loop: r.loop, gap: r.gap })), want = new Set(); for (const p of world.pts) for (let a = -1; a <= 1; a++) for (let b = -1; b <= 1; b++) want.add(Math.floor((p.x + a * NEAR) / TILE) + ',' + Math.floor((p.z + b * NEAR) / TILE)); for (const p of world.pads) for (let a = -2; a <= 2; a++) for (let b = -2; b <= 2; b++) want.add(Math.floor(p.x / TILE + a) + ',' + Math.floor(p.z / TILE + b));
const tiles = [...want].map(k => { const [i, j] = k.split(',').map(Number), h = new Float32Array((SQUARES + 1) ** 2); for (let b = 0, n = 0; b <= SQUARES; b++) for (let a = 0; a <= SQUARES; a++) h[n++] = world.terrain(i * TILE + a, j * TILE + b); return { i, j, h }; });
const coarse = new Float32Array(N * N); for (let j = 0, k = 0; j < N; j++) for (let i = 0; i < N; i++, k++) { const x = (i + .5) * C - world.size / 2, z = (j + .5) * C - world.size / 2; coarse[k] = want.has(Math.floor(x / TILE) + ',' + Math.floor(z / TILE)) ? world.terrain(x, z) : world.natural(x, z); }
const solids = world.pads.flatMap(p => world.solids(p.x, p.z, 1e3)), pads = world.pads.map(p => ({ x: p.x, z: p.z, dx: p.dx, dz: p.dz, y: p.y, along: YARD.along, deep: YARD.deep / 2, side: p.side })), r = pack({ size: world.size, roads, points, solids, pads, coarse, coarseN: N, tiles, tile: TILE, squares: SQUARES });
fs.writeFileSync(out + '/canyon.ride', new Uint8Array(r.buf)); console.log('canyon.ride', (r.buf.byteLength / 1e6).toFixed(0), 'MB,', points.length, 'road points,', tiles.length, 'fine tiles');
