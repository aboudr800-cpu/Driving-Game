// When the Huracan's turbo kit throws its long flame, and for how long: once the engine has reached 6000 rpm on the gas and the driver lets go of it. Every 1000 rpm above that keep it burning half a second longer.
// A gear change with the gas down, letting go at lower revs, or what still pops once the long flame is out, gives the ordinary flame.
import { SPOTS } from './shapes.js';

export const TORCH_RPM = 6000, LONGER = .5, torchOf = spec => spec.mods?.twin ? SPOTS[spec.id]?.twin : null;
const high = new WeakMap(); // how fast each car's engine ran when the gas was last down, until that has been burnt
// Asked in every frame: the revs a long flame would come from now, or 0. It goes by the driver's foot: the engine also cuts its throttle by itself, in a gear change and at the limiter.
export function torched(car) { if (!torchOf(car.spec)) return 0; if ((car.pedal ?? car.throttle) > .1) { high.set(car, car.rpm >= TORCH_RPM ? car.rpm : 0); return 0; } return high.get(car) ?? 0; }
export const burnt = car => { high.set(car, 0); }, extra = rpm => Math.max(0, rpm - TORCH_RPM) / 1000 * LONGER;

// The film of the flame is 54 pictures long. To burn longer, its steady middle is shown again and again, never from quite the same picture, each time melting into the next.
// `t`: pictures since it was lit, `more`: how many it has to last longer. Returns the picture, another that is still melting away, and how much of that is left.
export const FILM = 54; const HOLD = 30, PASS = 12, MELT = 5, from = (k, seed) => 17 + (k * 3 + seed) % 4;
export function film(t, more, seed = 0) {
  if (t < HOLD || more <= 0) return [t, 0, 0]; const passes = Math.max(1, Math.round(more / PASS)), long = more / passes, k = Math.min(passes, Math.floor((t - HOLD) / long)), v = t - HOLD - k * long, now = k < passes ? from(k, seed) + v : HOLD + v, old = (k ? from(k - 1, seed) + long : HOLD) + v;
  return [now, old, Math.max(0, 1 - v / MELT)];
}
