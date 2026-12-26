// Where things sit on every vehicle: lamps, tail lights, exhaust pipes and the outline used for collisions.
// Measured on the models. Metres: x to the side (both sides are alike), y above the ground, z backwards from the middle.
import { OUTLINES } from './outlines.js';

export const SPOTS = {
  m4: { front: [[.577, .632, -2.07], [.739, .652, -1.95]], rear: [[.43, .853, 2.37], [.72, .845, 2.2]], tips: [[.479, .336, 2.53], [.571, .336, 2.53]] },
  svj: { front: [[.714, .534, -1.99]], rear: [[.583, .726, 2.1], [.694, .72, 2.04], [.794, .711, 1.98]], tips: [[.278, .568, 2.25]] },
  trackhawk: { front: [[.732, .892, -2.04]], rear: [[.53, 1.1, 2.36], [.77, 1.1, 2.24]], tips: [[.508, .379, 2.42], [.59, .383, 2.39]] },
  mclaren: { front: [[.74, .6, -1.93]], rear: [[.5, .75, 2.02], [.76, .75, 1.85]], tips: [[.048, .73, 2.05], [.143, .73, 2.05]] },
  sedan: { front: [[.59, .74, -2.1]], rear: [[.84, .98, 2.17]] },
  hatch: { front: [[.68, .75, -1.82]], rear: [[.72, 1.1, 1.8]] },
  suv: { front: [[.68, 1.13, -2.3]], rear: [[.87, 1.3, 2.27]] },
  pickup: { front: [[.84, .98, -2.66]], rear: [[.9, 1.02, 2.76]] },
  van: { front: [[.85, .92, -3.35]], rear: [[.93, .97, 3.46]] },
  semi: { front: [[.905, .87, -3.56]], rear: [] },
  trailer: { front: [], rear: [[.92, .65, 6.6]] },
};
// A semi is drawn, and hit, as a cab and a trailer: how far ahead of the middle of the whole rig each one is.
export const SEMI = [['semi', 6.71], ['trailer', -3.19]];

// The whole outline, front to back on the right and round again on the left. `back` moves it backwards.
const made = new Map();
export function hull(name, back = 0) {
  const key = name + back.toFixed(4); let h = made.get(key); if (h || !OUTLINES[name]) return h;
  const half = OUTLINES[name].map(([x, z]) => [x, z + back]); h = [...half, ...half.filter(p => p[0] > .001).reverse().map(([x, z]) => [-x, z])]; made.set(key, h); return h;
}
// A car's model is centred between the axles; its physics are centred on its weight. This is the distance between the two.
export const shift = s => s.wheelbase * (s.frontWeight - .5);
export const carHull = s => hull(s.id, shift(s));
// Puts a spot of a car's model into the world. `group` is the car as drawn, `side` 1 or -1.
export const onCar = (spec, group, [x, y, z], side, out) => out.set(x * side, y - spec.cgHeight - spec.drop, z + shift(spec)).applyQuaternion(group.quaternion).add(group.position);
