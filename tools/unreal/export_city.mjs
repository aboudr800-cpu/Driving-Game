// Writes where the canyon's town and the highway's city stand, lot by lot, by the browser game's own rules (src/city.js): node tools/unreal/export_city.mjs <out folder>
import fs from 'node:fs';
import zlib from 'node:zlib';
import { Canyon, unpack } from '../../unreal/Reference/canyon.js';
import { World, noise, smooth } from '../../unreal/Reference/world.js';
const out = process.argv[2] ?? 'unreal/Import/City', GRID = 46, f = zlib.gunzipSync(fs.readFileSync('src/scenery/canyon.bin')); fs.mkdirSync(out, { recursive: true });
const canyon = new Canyon(unpack(f.buffer.slice(f.byteOffset, f.byteOffset + f.byteLength))), way = new World();
const plain = (x, z) => smooth(3500, 3900, z + 500 * (noise(x / 900, z / 900) - .5)) * smooth(6930, 6890, z);
function write(name, world, urban, inland) {
  const from = inland ? -6936 : 3000, until = inland ? 2000 : 6900, edge = inland ? 6100 : 11200, lots = [], q = {};
  const centre = inland ? (x, z) => .75 * smooth(1500, 250, Math.hypot(x + 900, z + 3400)) : (x, z) => Math.max(smooth(2600, 300, Math.hypot(x + 900, (z - 5600) * 1.4)), .8 * smooth(1700, 200, Math.hypot(x - 4300, (z - 5500) * 1.3)), .7 * smooth(1500, 200, Math.hypot(x + 5400, (z - 5000) * 1.3)));
  const pts = world.pts.filter((p, i) => i % 8 === 0 && (inland || p.z > 2300)), far = (x, z) => { let m = 1e12; for (const p of pts) { const v = (p.x - x) ** 2 + (p.z - z) ** 2; if (v < m) m = v; } return Math.sqrt(m); };
  for (let gx = -11200; gx < edge; gx += GRID) for (let gz = from; gz < until; gz += GRID) {
    const a = Math.round(gx / GRID) % 5, b = Math.round(gz / GRID) % 4, x = gx + 4.5, z = gz + 4.5, town = urban(x, z); if (town < .3) continue;
    const road = Math.abs(world.road(x, z, q).lat); lots.push([x, z, a, b, +town.toFixed(3), +centre(x, z).toFixed(3), Math.round(Math.min(road, 9999)), Math.round(far(x, z)), +world.terrain(x, z).toFixed(2), world.inPad?.(x, z, 200) ? 1 : 0]);
  }
  fs.writeFileSync(`${out}/${name}_lots.json`, JSON.stringify({ grid: GRID, keys: ['x', 'z', 'a', 'b', 'town', 'tall', 'road', 'far', 'y', 'pad'], gates: (world.gates ?? []).map(g => [g.at, g.k, g.x]), lots })); console.log(name, lots.length, 'lots,', lots.filter(l => l[2] && l[3]).length, 'to build on,', lots.filter(l => l[7] < 400).length, 'within 400 m');
}
write('canyon', canyon, (x, z) => canyon.urban(x, z), true); write('highway', way, plain, false);
