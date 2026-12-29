// One chase from beginning to end, without a picture: a runaway of some kind against a level, on a map, with or without traffic. Used by police.test.js and tools/police.mjs.
import fs from 'node:fs';
import zlib from 'node:zlib';
import { Backroad } from '../../src/backroad.js';
import { Canyon, unpack } from '../../src/canyon.js';
import { CARS, DEFAULT_MODS, fit, STOCK } from '../../src/cars.js';
import { Chase } from '../../src/police/chase.js';
import { Traffic } from '../../src/traffic.js';
import { DEFAULT_TUNE, STEP, Vehicle } from '../../src/vehicle.js';
import { World } from '../../src/world.js';
import { Runaway } from './runaway.js';

export const random = seed => () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const maps = {}; export const map = name => maps[name] ??= name === 'highway' ? new World() : (() => { const f = zlib.gunzipSync(fs.readFileSync(new URL('../../src/scenery/canyon.bin', import.meta.url))); return new Canyon(unpack(f.buffer.slice(f.byteOffset, f.byteOffset + f.byteLength))); })();
export const STARTS = { highway: [400, 2500, 5200, 8000, 10600], canyon: [420, 3000, 6500, 9900, 11900] };
export function chase({ where = 'highway', level = 'hard', kind = 'quick', traffic = 1, seconds = 150, seed = 1, id = 'm4', stock = false, watch } = {}) {
  const world = map(where), rnd = random(seed * 977 + 13), base = CARS.find(c => c.id === id), car = new Vehicle(fit(base, stock ? STOCK : DEFAULT_MODS[id]), world, { ...DEFAULT_TUNE }), i = STARTS[where][seed % 5], cars = where === 'highway' ? new Traffic(world, rnd) : new Backroad(world, rnd); cars.amount = traffic;
  car.launch(world.spawn(i, world.lanes(i)[1] ?? world.lanes(i)[0]), 24); car.step({ steer: 0, throttle: 0, brake: 0, handbrake: false }); for (let k = 0; k < 30; k++) cars.step(.1, car); cars.clear(car.pos.x, car.pos.z, 25);
  const c = new Chase(world, cars, { level, rnd }), run = new Runaway(car, c.roads, kind, rnd, c), out = { end: 'going', time: seconds, seen: 0, miles: 0, off: 0, near: 0, slide: 0, gap: 0, mine: 0, boxed: 0, verge: 0, on: 0 }; let ms = 0, n = 0, still = 0, g = 0; c.begin(car);
  const others = []; for (; n < seconds * 240 && c.active; n++) {
    if (n % 4 === 0) { c.crowd(car); run.drive(1 / 60, c.people); if (n === 0) c.people.length = 0; } car.hit = 0; car.step(run.driver.state); others.length = 0; others.push(...c.cars); cars.step(STEP, car, others); const t = performance.now(); const h = c.step(STEP, car); ms += performance.now() - t; if (car.hit > 2 && !(still > n)) { out.mine++; still = n + 240; }
    if (n % 24 === 0) { if (c.state === 'seen') out.seen += .1; let near = 1e9; for (const u of c.units) { near = Math.min(near, u.near); const v = u.car.vel.length(); if (u.car.wheels.some(w => w.grounded && !w.paved)) out.off += .1; if (where === 'highway') { const q = Math.abs(world.road(u.car.pos.x, u.car.pos.z).lat); if (q > 12.6 || q < 1) out.verge += .1; } out.on += .1; if (Math.abs(u.car.beta) > .25 && v > 7) out.slide += .1; for (const o of cars.list) if (!o.loose && Math.hypot(o.x - u.car.pos.x, o.z - u.car.pos.z) < 4 && v > 20) out.near += .1; } out.gap += Math.min(near, 999); g++; } for (const u of c.units) out.miles += u.car.vel.length() * STEP / 1609;
    watch?.(n, car, c, run, cars, h);
  }
  out.time = n / 240; out.end = c.active ? 'going' : c.state; out.hits = c.log.hits; out.touches = c.log.touches; out.worst = c.log.worst; out.gap /= g; out.ms = ms / n; out.made = c.made; out.kinds = [...new Set(c.units.map(u => u.kind))]; out.wrecks = c.log.wrecks ?? 0; out.top = car.vel.length(); return out;
}
