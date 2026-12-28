// What the menu says about a car: a class and a number, and five bars to compare it by. Only numbers here.
import { horsepower } from './cars.js';
import { DEFAULT_TUNE, STEP, Vehicle } from './vehicle.js';

const clamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));
const pull = (c, rpm) => { const i = c.findIndex(p => p[0] >= rpm); if (i < 1) return c.at(i)[1]; const [a, b] = [c[i - 1], c[i]]; return a[1] + (b[1] - a[1]) * (rpm - a[0]) / (b[0] - a[0]); };
// mph: the fastest at which some gear still pushes harder than the air holds back.
export const topSpeed = s => {
  for (let v = 170; v > 20; v -= .25) { const held = .6 * s.dragArea * v * v + s.mass * .12, spin = v / s.wheelRadius * 1.03 * 30 / Math.PI; if (s.gears.some(g => { const rpm = spin * g * s.final; return rpm < s.redline && pull(s.curve, rpm) * s.torque * g * s.final * .9 / s.wheelRadius > held; })) return v * 2.237; } return 0;
};
// Seconds from a standstill to 60 mph, timed by driving the car itself down a flat, dry road at full throttle.
const FLAT = { spawn: () => ({ x: 0, z: 0, yaw: 0 }), sample: (x, z, o = {}) => Object.assign(o, { h: 0, paved: true }), normal: (x, z, o) => o.set(0, 1, 0), rail: (x, z, o) => { o.depth = 0; return o; } }, times = new Map();
export function toSixty(s, tune = DEFAULT_TUNE) {
  const key = JSON.stringify([s.id, s.mods, tune.power, tune.grip, tune.stiffness, tune.realism, s.tires, s.tracks]); if (times.size > 300) times.clear(); if (times.has(key)) return times.get(key);
  const c = new Vehicle(s, FLAT, { ...DEFAULT_TUNE, ...tune }); let n = 0; while (c.vel.length() < 26.82 && n < 15 / STEP) { c.step({ steer: 0, throttle: 1, brake: 0, handbrake: false }); n++; } times.set(key, n * STEP); return n * STEP;
}
// The car with the player's own power and grip settings worked in.
export const tuned = (s, tune) => ({ ...s, torque: s.torque * (tune.power ?? 1), grip: s.grip * (tune.grip ?? 1) });
// Next to the tires it came with: how much better the car's present ones hold it sideways, pull it away and stop it. All 1 without other tires.
const rubber = ({ tires: t, frontDrive: d }) => { if (!t) return { side: 1, away: 1, stop: 1 }; const [f, r] = t, turn = t => t.lat * t.even * (.82 * t.outer + .18 * t.inner), away = t => t.long * t.pull; return { side: Math.min(turn(f), turn(r)), away: d * away(f) + (1 - d) * away(r), stop: .65 * f.long + .35 * r.long }; };
export function rate(s) {
  const { side, away, stop } = rubber(s);
  const ton = horsepower(s) / (s.mass / 1000), hold = s.grip * side + (s.downforce + (s.rearDownforce ?? 0) * .4) * .06 + (s.drop ?? 0) * 1.2, pull = Math.min(1, s.frontDrive ? .9 : .72) * s.grip * away * (1 + (s.bite ?? 0));
  const raw = 400 + 190 * Math.log(ton / 60) + (hold - 1.3) * 160, score = Math.round(Math.max(100, raw > 940 ? 940 + 59 * (1 - Math.exp((940 - raw) / 59)) : raw)), name = raw > 980 ? 'X' : score > 900 ? 'S2' : score > 800 ? 'S1' : score > 700 ? 'A' : score > 600 ? 'B' : 'C';
  return { score, name, top: Math.round(topSpeed(s)), pounds: Math.round(s.mass * 2.2046), hp: horsepower(s), bars: { Speed: clamp(topSpeed(s) / 330), Acceleration: clamp(Math.log(ton / 90) / 2.7), Launch: clamp((pull - .6) / 1.1), Handling: clamp((hold - 1) / .75), Braking: clamp((s.brake * s.grip * stop - .9) / 1.1) } };
}
