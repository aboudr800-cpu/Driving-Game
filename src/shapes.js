// Where things sit on every vehicle: lamps, tail lights, exhaust pipes and the outline used for collisions.
// Measured on the models. Metres: x to the side (both sides are alike), y above the ground, z backwards from the middle.
import { OUTLINES } from './outlines.js';

export const SPOTS = {
  m4: { front: [[.577, .632, -2.07], [.739, .652, -1.95]], rear: [[.43, .853, 2.37], [.72, .845, 2.2]], tips: [[.479, .336, 2.53], [.571, .336, 2.53]] },
  svj: { front: [[.714, .534, -1.99]], rear: [[.583, .726, 2.1], [.694, .72, 2.04], [.794, .711, 1.98]], tips: [[.278, .568, 2.25]] },
  huracan: { front: [[.66, .585, -1.97]], rear: [[.57, .78, 1.93], [.77, .75, 1.79]], tips: [[.355, .55, 2.08]], twin: [.1, .527, 2.08] }, // twin: the mouth of either pipe of its turbo kit
  trackhawk: { front: [[.732, .892, -2.04]], rear: [[.53, 1.1, 2.36], [.77, 1.1, 2.24]], tips: [[.508, .379, 2.42], [.59, .383, 2.39]] },
  mclaren: { front: [[.74, .6, -1.93]], rear: [[.5, .75, 2.02], [.76, .75, 1.85]], tips: [[.048, .73, 2.05], [.143, .73, 2.05]] },
  gt2rs: { front: [[.69, .69, -1.76]], rear: [[.53, .78, 2.08], [.74, .78, 1.93]], tips: [[.545, .373, 2.24]] },
  nismo: { front: [[.6, .62, -2.1]], rear: [[.435, .77, 2.26], [.595, .77, 2.24]], tips: [[-.405, .265, 2.35]], single: true },
  rx7: { front: [[.615, .484, -1.76]], rear: [[.61, .697, 2.1], [.7, .693, 2.07]], tips: [[.533, .21, 2.22]], single: true },
  nascar: { front: [[.68, .65, -2.0]], rear: [[.4, .87, 2.52], [.68, .86, 2.47]], tips: [[.975, .165, .635], [.975, .165, .865]], single: true, way: [1, .02, .25] }, // its pipes come out on the right, ahead of the rear wheel
  gtd: { front: [[.68, .66, -2.04], [.8, .67, -1.9]], rear: [[.52, .84, 2.32], [.7, .835, 2.22]], tips: [[.383, .29, 2.43]] },
  charger: { front: [[.65, .69, -2.17]], rear: [[.53, .87, 2.5], [.76, .87, 2.38]], tips: [[.53, .23, 2.58]] },
  explorer: { front: [[.74, .99, -2.03]], rear: [[.74, 1.08, 2.5], [.84, 1.08, 2.3]], tips: [[.62, .453, 2.6]] },
  viper: { front: [[.71, .59, -1.82]], rear: [[.62, .75, 2.12], [.78, .75, 2.02]], tips: [[.95, .213, .6]], way: [1, .02, .25] }, // its pipes come out of the sills, ahead of the rear wheels
  sedan: { front: [[.64, .67, -2.32]], rear: [[.67, .75, 2.4]] },
  hatch: { front: [[.6, .78, -2.08]], rear: [[.62, .94, 2.13]] },
  compact: { front: [[.5, .67, -1.57]], rear: [[.63, .81, 1.73]] },
  coupe: { front: [[.64, .68, -2.19]], rear: [[.47, .78, 2.27]] },
  wagon: { front: [[.64, .67, -2.34]], rear: [[.74, .74, 2.41]] },
  minivan: { front: [[.78, .71, -2.5]], rear: [[.83, 1.01, 2.46]] },
  sport: { front: [[.52, .6, -1.85]], rear: [[.58, .56, 2.12]] },
  suv: { front: [[.74, .87, -2.46]], rear: [[.84, 1.05, 2.49]] },
  offroad: { front: [[.58, .95, -1.82]], rear: [[.68, .97, 1.87]] },
  pickup: { front: [[.72, .93, -2.78]], rear: [[.83, 1.05, 2.79]] },
  taxi: { front: [[.59, .63, -2.62]], rear: [[.68, .83, 2.54]] },
  van: { front: [[.71, 1.01, -2.59]], rear: [[.85, 1.32, 2.69]] },
  service: { front: [[.71, 1.1, -2.59]], rear: [[.81, 1.14, 2.53]] },
  ambulance: { front: [[.79, 1.02, -3.43]], rear: [[1.09, .47, 3.31]] },
  tow: { front: [[.71, .82, -3.59]], rear: [[.85, .63, 3.22]] },
  garbage: { front: [[.74, .89, -3.96]], rear: [[.81, .6, 3.98]] },
  bus: { front: [[.77, .97, -4.99]], rear: [[1, 1.04, 4.97]] },
  school: { front: [[.7, .87, -4.02]], rear: [[.75, 1.18, 4.15]] },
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
