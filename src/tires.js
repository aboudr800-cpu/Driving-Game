// What tyres, rims and fitment do to the way a car drives. Pure numbers, no drawing, so it also runs in the tests.
// handling() compares what is fitted with what the car came with and says how much of everything there is now: 1 is "as before", 0 is "nothing extra".
// So a car as it came gets exactly 1s and 0s, and drives exactly as it always has.
import { CARS, fit, horsepower, shoes, STOCK } from './cars.js';
import { cleanRims, corner, stockEnds } from './wheelFit.js';

const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), D = Math.PI / 180;

// Fraction of peak grip for a normalised slip (1 = peak). Falls off gently, so slides are catchable. `slide` is what is left of it far into a slide, and `sharp` how soon it gets there: a slick lets go at once, a drift tyre gently.
export const tyreCurve = (r, slide = .84, sharp = 1) => r < 1 ? 1.5 * r - .5 * r ** 3 : slide + (1 - slide) / (1 + (.45 * sharp * (r - 1)) ** 2);

// The five kinds of tyre, next to a good summer road tyre (treadwear about 300, 1 g on a skidpad, best at about 7 degrees of slip).
//   lat, long   hold sideways, and forwards and backwards: a 200-treadwear tyre is worth about 1.1 g, a warm slick 1.3 to 1.4
//   pull        what comes on top of that when it is driving the car, in a straight line: a drag tyre wraps itself around the road, as long as that is dry and paved
//   slip, grab  the slip angle, and the wheelspin, at which it holds best. Stiff and sticky: small. Soft walls: large
//   slide       what is left of its hold once it really slides, and `sharp` how soon it gets there. What makes a slick hard to drift is that it still holds so much then: with little power to spare the car digs in and throws itself straight.
//               With less left it would be easier to hold, not harder: test/tires.test.js has drivers who try
//   sense       how much it minds being loaded unevenly; `relax` how far it rolls before it answers; `trail` how strongly it turns the steering back, and `late` how far into a slide it goes on doing so
//   wet, dirt   what rain takes on top of what it takes from a road tyre (no grooves, no way out for the water), and what is left on grass
//   best, gain  the camber it corners best with, in degrees, and how much there is to win; `tram` how readily it follows the grooves of the road
//   harsh, mass how much of a bump it passes on, and what it weighs
export const COMPOUNDS = {
  street: { lat: 1, long: 1, pull: 1, slip: 1, grab: 1, slide: .84, sharp: 1, sense: 1, relax: 1, trail: 1, late: 1, wet: 0, dirt: 1, best: 2.8, gain: .045, tram: 0, harsh: 1, mass: 1 },
  semi: { lat: 1.1, long: 1.1, pull: 1, slip: .87, grab: .92, slide: .83, sharp: 1.35, sense: .95, relax: .82, trail: 1.04, late: .96, wet: .12, dirt: .88, best: 3.2, gain: .052, tram: .12, harsh: 1.12, mass: 1 },
  track: { lat: 1.23, long: 1.2, pull: 1, slip: .74, grab: .84, slide: .83, sharp: 2, sense: .92, relax: .7, trail: 1.02, late: .9, wet: .42, dirt: .62, best: 3.4, gain: .06, tram: .25, harsh: 1.25, mass: .86 },
  drift: { lat: .89, long: .8, pull: 1, slip: 1.05, grab: .95, slide: .93, sharp: .7, sense: .92, relax: .86, trail: 1.12, late: 1.3, wet: .05, dirt: .95, best: 3.6, gain: .042, tram: .06, harsh: 1.08, mass: 1.04 },
  drag: { lat: .88, long: 1.05, pull: 1.42, slip: 1.2, grab: 1.7, slide: .8, sharp: 1.1, sense: 1.15, relax: 1.6, trail: 1.1, late: 1.05, wet: .38, dirt: .62, best: 1.2, gain: .012, tram: -.05, harsh: .75, mass: .9 },
};
// What every number is on a car as it came. vehicle.js multiplies by these, so they have to be exact.
export const PLAIN = Object.freeze({ lat: 1, long: 1, pull: 1, slip: 1, grab: 1, slide: .84, sharp: 1, sense: 1, relax: 1, lag: 0, trail: 1, late: 1, wet: 0, dirt: 1, outer: 1, inner: 1, even: 1, thrust: 0, tram: 0, harsh: 1, size: 1, broad: 1, inertia: 1, mass: 0, wide: 0 });

// Camber. In a corner the body leans and takes the outside tyre with it onto its shoulder; leaning the top in beforehand lays it flat again, up to an angle of a few degrees.
// The inside tyre only loses by it. And going straight, a leaning tyre stands on one edge: that costs grip when pulling away and braking, slowly at first and then faster and faster.
const lean = (c, k, wide) => { const x = Math.max(0, c - k.best) / 2.9; return { outer: 1 + k.gain * (1 - Math.max(0, 1 - c / k.best) ** 2) - .029 * (x < 2 ? x * x : 4 * x - 4) * wide, inner: Math.max(.5, 1 - (.008 * c + .0013 * c * c) * wide), flat: Math.max(.5, 1 - .0034 * c ** 1.72 * wide), thrust: .05 * c * D, tram: .02 * c ** 1.4 * wide }; };
// Kilograms, and kilograms times metres squared about the axle, of a forged rim and its tyre: tread on the outside, walls in between.
const weigh = (c, k) => { const size = c.rimR / .0254 * 2, rim = 10.8 * (size / 20) ** 1.9 * (c.rimWidth / .254) ** .7, tread = 8.3 * c.tireWidth / .285 * c.R / .345, walls = 4 * (c.R ** 2 - c.rimR ** 2) / .0545;
  return { mass: rim + (tread + walls) * k.mass, inertia: rim * (.8 * c.rimR) ** 2 + (tread * (.97 * c.R) ** 2 + walls * ((c.R + c.rimR) / 2) ** 2) * k.mass }; };

// One axle: `c` is its corner() from wheelFit.js and `e` its settings, `c0` and `e0` the same for the car as it came.
function axle(c, e, c0, e0) {
  const k = COMPOUNDS[e.tire] ?? COMPOUNDS.street, stretch = e.stretch ?? 0, s = stretch - (e0.stretch ?? 0);
  // A wider tyre has more rubber on the road, though far less than twice as much hold for twice the width. A lower wall, and a rim that spreads it, hold the tread firmer: sharper and quicker, and rougher.
  const wide = c.tireWidth / c0.tireWidth, firm = clamp((c.rimWidth / c.tireWidth / (c0.rimWidth / c0.tireWidth)) ** .5 * (Math.max(.03, c0.tireWall) / Math.max(.03, c.tireWall)) ** .6, .5, 2.2), edge = Math.sqrt(c.tireWidth / .275);
  const deg = Math.abs(c.camber) / D, deg0 = Math.abs(c0.camber) / D, a = lean(deg, k, edge), b = lean(deg0, COMPOUNDS.street, Math.sqrt(c0.tireWidth / .275)), w = weigh(c, k), w0 = weigh(c0, COMPOUNDS.street), relax = k.relax * firm ** -.6 * wide ** .1 * (1 - .12 * s);
  const slip = k.slip * wide ** -.12 * firm ** -.2;
  return {
    lat: k.lat * wide ** .16 * firm ** .04 * (1 - .035 * Math.max(0, s)), long: k.long * wide ** .13 * firm ** -.04 * (1 - .02 * Math.max(0, s)) * a.flat / b.flat, pull: 1 + (k.pull - 1) * a.flat,
    slip, grab: k.grab * firm ** -.15, slide: k.slide, sharp: k.sharp * firm ** .3 * (1 + .3 * s) * (1 + .02 * deg) / (1 + .02 * deg0),
    sense: k.sense * wide ** -.6, relax, lag: Math.max(0, relax - 1), trail: k.trail * wide ** -.2 * Math.min(1, slip) ** .5, // a stiff tyre stands on a shorter patch, so it pulls the steering straight on a shorter lever
    late: k.late, // a wide tyre rides up on the water sooner
    wet: clamp(k.wet + .3 * (wide - 1), 0, .7), dirt: k.dirt,
    outer: a.outer / b.outer, inner: a.inner / b.inner, thrust: a.thrust - b.thrust, tram: Math.max(0, k.tram + a.tram - b.tram + .9 * (wide - 1) + .2 * (firm - 1)), harsh: clamp(k.harsh * firm ** .6 * (1 + .1 * s), .6, 1.8),
    size: c.R / c0.R, broad: wide, inertia: w.inertia / w0.inertia, mass: 2 * (w.mass - w0.mass), wide: 2 * (c.x - c0.x + .35 * (c.R * Math.sin(Math.abs(c.camber)) - c0.R * Math.sin(Math.abs(c0.camber)))),
  };
}

const plain = x => Object.keys(PLAIN).every(k => k === 'even' || x[k] === PLAIN[k]);
// Everything fit() needs to know. `trackF` and `trackR` are metres of extra track, `mass` kilograms, and `scrub` how much further beside its steering axis a front tyre stands.
export function handling(carId, rims, mods) {
  const none = { neutral: true, front: PLAIN, rear: PLAIN, trackF: 0, trackR: 0, scrub: 0, mass: 0 }; if (!rims) return none; // `mods`: a wide body moves the wheels out
  const r = cleanRims(carId, rims, mods), was = stockEnds(carId); if (!r) return none;
  const [front, rear] = ['front', 'rear'].map(end => axle(corner(carId, r, end, mods), r[end], corner(carId, null, end, mods), was[end])); if (plain(front) && plain(rear)) return none;
  return { neutral: false, front, rear, trackF: front.wide, trackR: rear.wide, scrub: front.wide / 2, mass: front.mass + rear.mass };
}

// Puts it into the car's data, after its other parts. A wider stance moves less weight from side to side, and a controller's cars do not feel that by themselves: `even` tells them.
shoes((s, rims) => {
  const h = handling(s.id, rims, s.mods); if (h.neutral) return s; const track = [s.track + h.trackF, s.track + h.trackR], sense = s.loadSense ?? .1, moved = (t, k) => 1 - sense * k * Math.min(1, 2 * 1.1 * s.cgHeight / t) ** 2;
  const [f, r] = s.tires = ['front', 'rear'].map((end, i) => ({ ...h[end], even: moved(track[i], h[end].sense) / moved(s.track, 1) })); s.tracks = track; s.scrub = h.scrub; s.mass += h.mass; s.dragArea *= 1 + .1 * (h.front.broad + h.rear.broad - 2); // wide tyres stand in the wind and roll harder
  // With front tyres that hold much better, or answer much sooner, than the rear ones, no car would run straight at speed. Whoever fits such a set has the car set up for it (toe, pressures, anti-roll bars) until the tail follows again, and gives away some of what the front could do.
  // What wide rear tyres are worth on top (rearGrip) does not count here, as they lose that once they slide. And the further the rear ones are from a road tyre, stickier or softer, the more the front has to give: a swerve at speed ends worse on those.
  const hold = t => t.lat * t.outer * t.even, most = hold(r) * (1.015 - .175 * Math.min(.2, Math.abs(hold(r) - 1))); if (hold(f) > most) f.lat *= most / hold(f); const calm = hold(r) / r.slip * s.rearGrip / (hold(f) / f.slip); if (calm < .98) f.slip *= .98 / calm;
  f.slip += .42 * Math.max(0, hold(f) - 1); f.relax = Math.max(f.relax, r.relax * .8); f.lag = Math.max(f.lag, r.lag * .4); // and the more the front tyres hold, the more the steering and its rubber bushes give under them
  return s;
});

// Five bars for the menu, each from 0 to 100 on a scale that is the same for every car, with `stock` as the mark of the car as it came, and `text` as a figure to print. All of it is worked out from what
// drives the car (its data after fit()) by the same rules as in vehicle.js, on a dry road at the usual settings; test/tires.test.js holds the figures against cars that really drive.
function figures(s) {
  const G = 9.81, [f, r] = s.tires ?? [PLAIN, PLAIN], mu = s.grip * .91, turn = t => t.lat * t.even * (.82 * t.outer + .18 * t.inner), long = 1.05 * mu, F = s.frontWeight, tall = s.cgHeight / s.wheelbase;
  const corner = mu * .97 * Math.min(turn(f), turn(r) * s.rearGrip);
  let stop = 1; for (let i = 0; i < 6; i++) { const front = Math.min(.95, F + stop * tall); stop = long * (front * f.long + (1 - front) * r.long * s.rearGrip); }
  // To 60 mph: as much as the driven tyres hold, and at most what the engine gives, through the gears.
  const bite = 1 + (s.bite ?? 0), turning = [f, r].reduce((a, t) => a + 2 * s.wheelInertia * t.inertia / s.wheelRadius ** 2, 0) + s.mass * .045, pull = rpm => { const c = s.curve, i = c.findIndex(p => p[0] >= rpm); if (i < 1) return s.torque * c.at(i)[1]; const [x, y] = [c[i - 1], c[i]]; return s.torque * (x[1] + (y[1] - x[1]) * (rpm - x[0]) / (y[0] - x[0])); };
  let time = .25, v = .1, a = .4, gear = 0; for (; v < 26.82 && time < 20; time += .02) { let rpm = v / s.wheelRadius * s.gears[gear] * s.final * 30 / Math.PI; if (rpm > s.redline * .97 && gear < s.gears.length - 1) { gear++; time += s.shiftTime; continue; } rpm = Math.max(rpm, s.redline * .42);
    const back = F - a * tall, tail = (1 - back) * r.long * r.pull * s.rearGrip, hold = long * bite * (s.frontDrive ? Math.min(back * f.long * f.pull / s.frontDrive, tail / (1 - s.frontDrive)) : tail), push = (pull(rpm) * s.gears[gear] * s.final * .9 / s.wheelRadius - .6 * s.dragArea * v * v) / (s.mass + turning) / G; a += (Math.min(hold, push) - a) * .2; v += Math.max(.05, a) * G * .02; }
  const answer = t => t.lat * t.outer / t.slip, sharp = answer(f) ** .7 * answer(r) ** .3 / (.45 + .55 * (.7 * f.relax + .3 * r.relax)) ** .8 * s.grip ** .5 / Math.max(1, s.mass / 1700) ** .3;
  // How long of the time a driver holds a slide, 0 to 1. This one is no theory: 54 drivers with other habits and speeds each tried it on 270 cars and sets, and this is the curve through what they managed.
  // Power and weight over the front wheels help, tail tyres that still hold while they slide make the car fall back in line.
  const left = [2, 3, 4].reduce((a, x) => a + tyreCurve(x / r.slip, r.slide, r.sharp) / 3, 0), at = SLIDE[0] + SLIDE[1] * Math.log(horsepower(s) / s.mass) + SLIDE[2] * Math.log(turn(r) * left) + SLIDE[3] * Math.log(turn(f)) + SLIDE[4] * Math.log(r.long * r.pull) + SLIDE[5] * Math.log(s.grip) + SLIDE[6] * F + SLIDE[7] * Math.log(s.steerLock), slide = 1 / (1 + Math.exp(-at));
  return { corner, launch: time, stop: 26.82 ** 2 / 2 / (stop * G) * 3.281, sharp, slide };
}
const SLIDE = [-1.95, 1.72, -9.04, 4.57, -1.94, -7.1, 6.99, -3.89];
const scale = (x, a, b) => Math.round(100 * clamp((x - a) / (b - a), 0, 1)), BARS = [
  ['corner', 'Cornering', x => scale(x, .55, 1.85), x => `${x.toFixed(2)} g`], ['launch', 'Launch', x => scale(1 / x, 1 / 8, 1 / 2), x => `0-60 in ${x.toFixed(1)} s`], ['stop', 'Braking', x => scale(1 / x, 1 / 170, 1 / 62), x => `60-0 in ${Math.round(x)} ft`],
  ['sharp', 'Sharpness', x => scale(x, .4, 2.4), () => ''], ['slide', 'Slide control', x => scale(x, 0, 1), () => '']];
export function describe(carId, rims, mods = STOCK) {
  const base = CARS.find(c => c.id === carId); if (!base) return []; const was = fit(base, mods); return compare(rims ? fit(base, mods, rims) : was, was);
}
// The same for any two cars as fit() gives them; `now` and `was` are the bare figures, for whoever prints them another way.
export function compare(spec, stock) { const a = figures(spec), b = spec === stock ? a : figures(stock); return BARS.map(([id, name, bar, text]) => ({ id, name, value: bar(a[id]), stock: bar(b[id]), text: text(a[id]), now: a[id], was: b[id] })); }
