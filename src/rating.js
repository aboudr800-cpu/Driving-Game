// What the menu says about a car: a class and a number, and five bars to compare it by. Only numbers here.
import { horsepower } from './cars.js';

const clamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));
const pull = (c, rpm) => { const i = c.findIndex(p => p[0] >= rpm); if (i < 1) return c.at(i)[1]; const [a, b] = [c[i - 1], c[i]]; return a[1] + (b[1] - a[1]) * (rpm - a[0]) / (b[0] - a[0]); };
// mph: the fastest at which some gear still pushes harder than the air holds back.
export const topSpeed = s => {
  for (let v = 170; v > 20; v -= .25) { const held = .6 * s.dragArea * v * v + s.mass * .12, spin = v / s.wheelRadius * 1.03 * 30 / Math.PI; if (s.gears.some(g => { const rpm = spin * g * s.final; return rpm < s.redline && pull(s.curve, rpm) * s.torque * g * s.final * .9 / s.wheelRadius > held; })) return v * 2.237; } return 0;
};
export function rate(s) {
  const ton = horsepower(s) / (s.mass / 1000), hold = s.grip + (s.downforce + (s.rearDownforce ?? 0) * .4) * .06, pull = Math.min(1, s.frontDrive ? .9 : .72) * s.grip * (1 + (s.bite ?? 0));
  const score = Math.round(clamp(400 + 190 * Math.log(ton / 60) + (hold - 1.3) * 160, 100, 999)), name = score > 980 ? 'X' : score > 900 ? 'S2' : score > 800 ? 'S1' : score > 700 ? 'A' : score > 600 ? 'B' : 'C';
  return { score, name, top: Math.round(topSpeed(s)), hp: horsepower(s), bars: { Speed: clamp(topSpeed(s) / 330), Acceleration: clamp(Math.log(ton / 90) / 2.7), Launch: clamp((pull - .6) / 1.1), Handling: clamp((hold - 1) / .75), Braking: clamp((s.brake * s.grip - .9) / 1.1) } };
}
