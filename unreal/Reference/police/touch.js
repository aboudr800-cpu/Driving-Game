// Two cars that are both really driven, a player's and a police car's, running into each other: both are moved, and both turn. Pure numbers.
import { carHull } from '../shapes.js';
import { overlap } from '../traffic.js';

const box = c => ({ x: c.pos.x, z: c.pos.z, yaw: Math.atan2(-c.fwd.x, -c.fwd.z), hw: c.spec.width / 2, hl: c.spec.length / 2, hull: carHull(c.spec) });
// Returns how hard they met, in metres per second, or 0.
export function touch(a, b) {
  const reach = (a.spec.length + b.spec.length) / 2 + .6, dx = b.pos.x - a.pos.x, dz = b.pos.z - a.pos.z; if (dx * dx + dz * dz > reach * reach || Math.abs(a.pos.y - b.pos.y) > 1.6) return 0; const h = overlap(box(a), box(b)); if (!h) return 0;
  const M = a.spec.mass, N = b.spec.mass, I = a.inertia.y, K = b.inertia.y, share = N / (M + N), give = Math.min(h.depth, .25); a.pos.x -= h.nx * give * share; a.pos.z -= h.nz * give * share; b.pos.x += h.nx * give * (1 - share); b.pos.z += h.nz * give * (1 - share);
  let ax = h.x - a.pos.x, az = h.z - a.pos.z, bx = h.x - b.pos.x, bz = h.z - b.pos.z; const vx = a.vel.x + a.ang.y * az - b.vel.x - b.ang.y * bz, vz = a.vel.z - a.ang.y * ax - b.vel.z + b.ang.y * bx, into = vx * h.nx + vz * h.nz; if (into <= 0) return 0;
  if (into < 1.5) { const k = .4 + .4 * into; ax *= k; az *= k; bx *= k; bz *= k; } // a light brush leans on the other car instead of spinning both
  const ra = az * h.nx - ax * h.nz, rb = bz * h.nx - bx * h.nz, inv = 1 / M + ra * ra / I + 1 / N + rb * rb / K, J = into * 1.12 / inv; let tx = vx - into * h.nx, tz = vz - into * h.nz; const l = Math.hypot(tx, tz), F = l > .01 ? Math.min(.2 * J, l * .3 / inv) / l : 0; tx = -tx * F - h.nx * J; tz = -tz * F - h.nz * J;
  a.vel.x += tx / M; a.vel.z += tz / M; a.ang.y += (az * tx - ax * tz) / I; b.vel.x -= tx / N; b.vel.z -= tz / N; b.ang.y -= (bz * tx - bx * tz) / K; a.hit = Math.max(a.hit, into); b.hit = Math.max(b.hit, into); return into;
}
