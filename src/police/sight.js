// What a police driver can see: how far, which way they are looking, and whether a hill, a bend in a cutting or a tunnel's wall is in the way. Pure numbers.
const _s = {};
// Whether nothing solid stands between two places a little above the ground.
export function clearLine(world, ax, ay, az, bx, by, bz) {
  const d = Math.hypot(bx - ax, bz - az), n = Math.min(26, Math.ceil(d / 13)); for (let k = 1; k < n; k++) { const t = k / n; if (world.sample(ax + (bx - ax) * t, az + (bz - az) * t, _s).h > ay + (by - ay) * t) return false; } return true;
}
// `side` is how far to each side the driver looks, in radians. Very close by, everything is noticed. `reach` is less at night and in fog.
export function sees(world, car, skill, x, y, z, reach = 1) {
  const dx = x - car.pos.x, dz = z - car.pos.z, d = Math.hypot(dx, dz); if (d < 18) return true; if (d > skill.sight * reach) return false;
  if ((dx * car.fwd.x + dz * car.fwd.z) / d < Math.cos(Math.min(3.14, skill.side)) && d > 45) return false; return clearLine(world, car.pos.x, car.pos.y + .75, car.pos.z, x, y + .6, z);
}
