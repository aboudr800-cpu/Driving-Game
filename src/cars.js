import { kitOf } from './kits/list.js';
import { MODES, START } from './cabinState.js';

// Handling data in SI units (metres, kilograms, newton-metres).
// Figures approximate the real cars; grip here is the arcade end of the Realism setting.
// These are the standard cars; MODS below change them.
// curve: [rpm, fraction of peak torque]
// eye: 25 cm above and 42 cm behind the middle of the steering wheel in every car, so the same field of view looks the same in each.
// `swing` is how slowly the car turns about itself (1 when all its weight sits over the axles), and `loadSense` how much grip a tyre loses for every doubling of its load.
// `nose` is how far the lowest part of the front hangs above the road.
export const CARS = [
  {
    id: 'm4', name: '2026 BMW M4 Competition', note: 'Twin-turbo six, rear-wheel drive',
    mass: 1725, swing: 1.05, nose: .11, wheelbase: 2.857, track: 1.61, frontWeight: 0.52, cgHeight: 0.5,
    length: 4.8, width: 1.89, height: 1.39, wheelRadius: 0.345,
    torque: 650, curve: [[800, .45], [2200, .88], [2750, 1], [5500, 1], [6250, .882], [7300, .7]],
    idle: 905, redline: 7200, gears: [5, 3.2, 2.143, 1.72, 1.313, 1, .823, .64], reverse: 3.5, final: 3.154,
    shiftTime: .11, frontDrive: 0, diffLock: 450, dragArea: .8, downforce: .9,
    grip: 1.28, rearGrip: 1.12, ride: 1.6, brake: 1.25, steerLock: .62,
    eye: [-.375, 1.12, .23], hood: [0, 1.27, -1], tuning: [1, 1.35, 1.75, 2.25],
    // Big single turbo: little below 3000 rpm, then everything at once. A street car: it comes with all the race tune brings, on the same tyres.
    swap: { name: '2000+ HP', torque: 2110, redline: 7800, curve: [[800, .2], [2200, .27], [3000, .45], [3800, .74], [4500, .95], [5000, 1], [6400, 1], [7200, .95], [7900, .84]] },
    paints: [0x1746a2, 0x0f5132, 0xd8d9d6, 0x15171a, 0xc8a21b, 0x8f1414],
    sound: { bright: .8, whistle: .5, gain: .85 },
  },
  {
    id: 'svj', name: '2021 Lamborghini Aventador SVJ Roadster', note: 'V12, all-wheel drive',
    mass: 1690, nose: .05, wheelbase: 2.7, track: 1.7, frontWeight: 0.43, cgHeight: 0.42,
    length: 4.94, width: 2.09, height: 1.14, wheelRadius: 0.35,
    torque: 720, curve: [[1000, .55], [3000, .78], [5000, .93], [6750, 1], [8500, .883], [8800, .8]],
    idle: 805, redline: 8700, gears: [3.909, 2.438, 1.81, 1.458, 1.185, .967, .844], reverse: 3, final: 3.54,
    shiftTime: .08, frontDrive: .3, diffLock: 550, dragArea: .861, downforce: 2.4,
    grip: 1.4, rearGrip: 1.05, ride: 2.0, brake: 1.4, steerLock: .6,
    eye: [-.374, .93, -.24], hood: [0, 1.1, -1.5], tuning: [1, 1.25, 1.5, 1.85],
    paints: [0x5fae16, 0xe0580a, 0xe8b800, 0xe4e4e0, 0x17181b, 0x4a1a78],
    sound: { bright: 1.25, whistle: 0, gain: 1.15, airy: .6 },
  },
  {
    id: 'huracan', name: '2019 Lamborghini Huracan EVO', note: 'V10, all-wheel drive',
    mass: 1580, nose: .126, wheelbase: 2.62, track: 1.64, frontWeight: 0.43, cgHeight: 0.42,
    length: 4.52, width: 1.93, height: 1.17, wheelRadius: 0.348,
    torque: 600, curve: [[1000, .52], [3000, .74], [5000, .91], [6500, 1], [8000, .95], [8600, .85]],
    // The real gearbox has two final drives; here every gear carries its own.
    idle: 900, redline: 8500, gears: [3.89, 2.59, 1.96, 1.54, 1.22, .976, .841], reverse: 3.2, final: 3.94,
    shiftTime: .07, frontDrive: .3, diffLock: 500, dragArea: .93, downforce: 1.9,
    grip: 1.38, rearGrip: 1.08, ride: 2.0, brake: 1.4, steerLock: .6,
    eye: [-.36, .98, -.22], hood: [0, 1.12, -1.4], tuning: [1, 1.25, 1.5, 1.85],
    paints: [0xe94603, 0x5fae16, 0xe8b800, 0xe4e4e0, 0x17181b, 0x1d4fa3],
    sound: { bright: 1.2, whistle: 0, gain: 1.05 },
  },
  {
    id: 'trackhawk', name: '2018 Jeep Trackhawk', note: 'Supercharged V8, all-wheel drive',
    mass: 2433, swing: 1.05, loadSense: .12, nose: .125, wheelbase: 2.915, track: 1.63, frontWeight: 0.55, cgHeight: 0.66,
    length: 4.81, width: 1.95, height: 1.73, wheelRadius: 0.385,
    torque: 875, curve: [[700, .55], [2000, .85], [3500, .96], [4800, 1], [6000, .959], [6300, .85]],
    idle: 700, redline: 6200, gears: [4.71, 3.14, 2.1, 1.67, 1.29, 1, .84, .67], reverse: 3.3, final: 3.7,
    shiftTime: .16, frontDrive: .4, diffLock: 400, dragArea: 1.216, downforce: .2,
    grip: 1.14, rearGrip: 1.05, ride: 1.35, brake: 1.12, steerLock: .6,
    eye: [-.388, 1.39, .24], hood: [0, 1.5, -1.15], tuning: [1, 1.3, 1.65, 2.1],
    paints: [0x9c1518, 0x1a1b1d, 0xdcdcd8, 0x55595d, 0x1b3a63, 0x3e4a35],
    sound: { bright: 1.1, whistle: 0, gain: 1.05, sealed: .5, calmer: 6 },
  },
  {
    id: 'mclaren', name: '2021 McLaren 765LT', note: 'Twin-turbo V8, rear-wheel drive',
    mass: 1339, nose: .108, wheelbase: 2.67, track: 1.64, frontWeight: 0.42, cgHeight: 0.42,
    length: 4.6, width: 1.93, height: 1.19, wheelRadius: 0.348,
    torque: 800, curve: [[1000, .4], [2500, .72], [4000, .93], [5500, 1], [6500, .97], [7500, .896], [8300, .78]],
    idle: 950, redline: 8250, gears: [3.98, 2.61, 1.91, 1.48, 1.16, .91, .69], reverse: 3.2, final: 3.9,
    shiftTime: .07, frontDrive: 0, diffLock: 500, dragArea: 1.006, downforce: 1.9,
    grip: 1.42, rearGrip: 1.13, ride: 2.05, brake: 1.42, steerLock: .6,
    column: .035, eye: [-.32, .95, -.35], hood: [0, 1.18, -1.4], tuning: [1, 1.28, 1.6, 2],
    paints: [0xe04a06, 0x1f4fb8, 0xd9dad6, 0x141518, 0x2f6b3a, 0xf0b400],
    sound: { bright: 1.05, whistle: .55, gain: 1.55, pops: .7, clear: 14 },
  },
  {
    id: 'gt2rs', name: '2018 Porsche 911 GT2 RS', note: 'Twin-turbo flat six, rear-wheel drive',
    mass: 1470, nose: .085, wheelbase: 2.453, track: 1.57, frontWeight: 0.39, cgHeight: 0.44,
    length: 4.55, width: 1.88, height: 1.3, wheelRadius: 0.363,
    torque: 750, curve: [[850, .4], [1800, .75], [2500, 1], [4500, 1], [5500, .97], [6500, .97], [7000, .937], [7300, .85]],
    idle: 855, redline: 7200, gears: [3.91, 2.29, 1.58, 1.18, .94, .79, .62], reverse: 3.55, final: 3.96,
    shiftTime: .07, frontDrive: 0, diffLock: 500, dragArea: .794, downforce: 4.3,
    grip: 1.52, rearGrip: 1.16, ride: 2.35, brake: 1.6, steerLock: .62,
    column: .035, eye: [-.336, 1.047, -.087], hood: [0, 1.19, -1.3], tuning: [1, 1.3, 1.65, 2.1],
    paints: [0xb4b7ba, 0xb80f16, 0x0a9cba, 0xe3e3df, 0x15161a, 0xf0c000],
    sound: { bright: 1.1, whistle: .55, gain: .9, wind: .5 },
  },
  {
    id: 'nismo', name: '1997 Nissan Nismo 400R', note: 'Twin-turbo straight six, all-wheel drive, right-hand drive',
    mass: 1550, swing: 1.05, nose: .106, wheelbase: 2.72, track: 1.5, frontWeight: 0.55, cgHeight: 0.46,
    length: 4.69, width: 1.84, height: 1.33, wheelRadius: 0.304,
    torque: 469, curve: [[1000, .4], [2000, .56], [3000, .8], [4000, .98], [4400, 1], [6000, .97], [6800, .881], [7600, .76], [8300, .62]],
    idle: 1500, redline: 8200, gears: [3.214, 1.925, 1.302, 1, .752], reverse: 3.369, final: 4.111,
    shiftTime: .2, frontDrive: .3, diffLock: 420, dragArea: .72, downforce: 1.0,
    grip: 1.22, rearGrip: 1.03, ride: 1.85, brake: 1.25, steerLock: .62,
    column: .01, eye: [.325, 1.05, .166], hood: [0, 1.21, -.95], tuning: [1, 1.4, 1.95, 2.6],
    paints: [0xf0c000, 0xe8e8e4, 0xa9adb3, 0x15161a, 0x9c1016, 0x24306e],
    sound: { bright: 1.05, whistle: .5, turbo: 1.7, gain: .88 },
  },
  {
    id: 'rx7', name: '1997 Mazda RX-7 VeilSide Fortune', note: 'Turbo twin-rotor, rear-wheel drive, right-hand drive',
    mass: 1290, nose: .066, wheelbase: 2.425, track: 1.6, frontWeight: 0.5, cgHeight: 0.43,
    length: 4.4, width: 1.96, height: 1.15, wheelRadius: 0.315,
    torque: 400, curve: [[1000, .34], [2500, .5], [3500, .72], [4500, .9], [5500, 1], [6500, 1], [7500, .96], [8500, .87], [9300, .75]],
    idle: 1700, redline: 9000, gears: [3.483, 2.015, 1.391, 1, .719], reverse: 3.288, final: 4.1,
    shiftTime: .2, frontDrive: 0, diffLock: 480, dragArea: .74, downforce: 1.1,
    grip: 1.22, rearGrip: 1.04, ride: 1.95, brake: 1.3, steerLock: .64,
    column: .03, eye: [.362, .898, .352], hood: [0, 1.04, -.95], tuning: [1, 1.35, 1.85, 2.5],
    // The drift tune: a four-rotor with one big turbo, and a car set up to live sideways.
    swap: { name: 'Drift tune, 1,850 hp', drift: true, torque: 1690, curve: [[1000, .3], [2500, .55], [3500, .8], [4500, .95], [5500, 1], [7000, 1], [8000, .96], [9000, .87], [9800, .74]], redline: 9500 },
    paints: [0xe75900, 0x15161a, 0xe8e8e4, 0xb80f16, 0x24306e, 0xf0c000],
    sound: { bright: 1.1, whistle: .5, gain: .9 }, livery: true, // known for its first colour, so it starts in that one
  },
  {
    id: 'nascar', name: '2018 NASCAR Camaro ZL1', note: '900 hp pushrod V8, rear-wheel drive, six-speed',
    mass: 1480, nose: .107, wheelbase: 2.794, track: 1.6, frontWeight: 0.5, cgHeight: 0.42,
    length: 5.01, width: 1.95, height: 1.39, wheelRadius: 0.352,
    torque: 985, curve: [[900, .4], [2000, .62], [3500, .84], [5000, .98], [5800, 1], [6600, .98], [7000, .9295], [7300, .82]],
    idle: 900, redline: 7000, gears: [2.67, 2.05, 1.53, 1.195, .95, .75], reverse: 2.9, final: 3.3,
    shiftTime: .08, frontDrive: 0, diffLock: 620, dragArea: .84, downforce: 2.6,
    grip: 1.46, rearGrip: 1.2, ride: 2.05, brake: 1.36, steerLock: .6,
    eye: [-.42, 1.035, .27], hood: [0, 1.22, -1.05], tuning: [1, 1.3, 1.72, 2.25],
    paints: [0xf4f5f7, 0x15161a, 0xb80f16, 0x0b4fb3, 0xf0c000, 0xe75900],
    sound: { bright: 1.1, whistle: 0, gain: .95 }, livery: true, wrap: true, netted: true, // its first colour is the race livery; and there is a net where the driver's window would be
  },
  {
    id: 'gtd', name: '2025 Ford Mustang GTD', note: 'Supercharged V8, rear-wheel drive, eight-speed gearbox at the back',
    mass: 1970, nose: .103, wheelbase: 2.72, track: 1.71, frontWeight: 0.5, cgHeight: 0.44,
    length: 4.91, width: 2.04, height: 1.38, wheelRadius: 0.358,
    torque: 900, curve: [[700, .42], [1500, .68], [2500, .86], [3500, .95], [4800, 1], [6000, .97], [7000, .91], [7400, .8715], [7800, .78]],
    idle: 694, redline: 7650, gears: [3.4, 2.3, 1.7, 1.33, 1.08, .89, .74, .6], reverse: 3.2, final: 3.73,
    shiftTime: .07, frontDrive: 0, diffLock: 520, dragArea: 1.13, downforce: 3.0,
    grip: 1.46, rearGrip: 1.16, ride: 2.15, brake: 1.52, steerLock: .6,
    column: .01, eye: [-.37, 1.126, .278], hood: [0, 1.28, -1.05], tuning: [1, 1.28, 1.62, 2.1],
    paints: [0x0a4fc4, 0x15161a, 0xb7babd, 0x9c1518, 0xe8e8e4, 0x2f5d3a],
    sound: { bright: 1.1, whistle: 0, gain: 1.05 },
  },
];

export const MODS = [
  ['exhaust', 'Race exhaust', 'Louder, sharper, crackles off the gas; 3% more power'],
  ['wing', 'Carbon rear wing', 'More rear grip at speed, slightly lower top speed'],
  ['wide', 'Wide body', 'Wider stance and tires, more cornering grip'],
  ['lowered', 'Lowered suspension', 'Less body roll, sharper response, firmer ride'],
  ['wheels', 'Forged wheels', 'Lighter, so the car picks up speed quicker'],
  ['splitter', 'Carbon front splitter', 'A blade under the nose; more grip at speed'],
  ['skirts', 'Carbon side skirts', 'Blades along the sills; a little more grip at speed'],
  ['hood', 'Carbon hood', 'Lighter nose, in bare carbon weave'],
  ['roof', 'Carbon roof', 'Less weight up high, in bare carbon weave'],
];
// Parts made for one car alone.
export const OWN_MODS = { huracan: [['twin', 'Twin-turbo kit', 'Two big turbos out in the open in place of the rear bumper: 60% more power, and long flames when you let go of the gas above 6000 rpm']] };
export const NO_ROOF = ['svj', 'gtd']; // the first is open on top, and the other's is carbon as it comes
export const modsOf = id => [...(OWN_MODS[id] ?? []), ...MODS.filter(([k]) => k !== 'roof' || !NO_ROOF.includes(id))]; // what the Garage offers for a car
export const ENGINES = ['Standard', 'Street tune', 'Full build', 'Race tune'];
export const enginesOf = base => base.swap ? [...ENGINES, base.swap.name] : ENGINES;

// How a car looks beyond its parts. A colour of null is the one it left the factory with; FACTORY says which that is. A finish of 0 is as built, and 1 the first of FINISHES.
export const FINISHES = ['Gloss', 'Metallic', 'Pearlescent', 'Satin', 'Matte', 'Chrome', 'Carbon fiber', 'Forged carbon', 'Brushed metal', 'Candy', 'Color-shift', 'Metal flake'], STRIPES = ['None', 'Twin racing stripes', 'Single wide stripe', 'Lower side stripes'];
export const LOOK = { paint: null, second: null, rim: null, caliper: null, accent: null, stripe: 0xf2f2ee, glow: 0x2f6bff, paintFin: 1, secondFin: 0, rimFin: 0, caliperFin: 0, stripeFin: 1, stripes: 0, tint: .35, under: false, voice: 0, stars: true, starBright: .5, leds: true, led: 0xb026ff, ledBright: .5, mode: 'steady', twinkle: true, cabin: 2 };
// The same with the cabin lights this car starts with.
export const lookOf = id => ({ ...LOOK, ...START[id] });
// The Mustang's engine sound can be changed back to the one it had first.
export const VOICES = ['New', 'Original'];
// How much light the windows let through, for each place of the slider: from nearly clear down to 5 %. The glass is drawn this much less solid.
export const lightThrough = t => t < .35 ? .88 - t / .35 * .43 : .45 - (t - .35) / .65 * .4;
// `accent` is what the seats' coloured parts and stitching look like as built; without one they follow the paint.
export const FACTORY = {
  m4: { second: 0x0f0f0f, rim: 0x4f4f4f, caliper: 0xe73600, accent: 0xc6d438, part: 'kit, wing and grille' }, svj: { second: 0x101010, rim: 0x1c1816, caliper: 0xd49e00, part: 'wing, lip and diffuser' }, huracan: { second: 0x18181a, rim: 0x2a2a2c, caliper: 0x101010, part: 'lip, sills and trim' }, trackhawk: { second: 0x141414, rim: 0x141414, caliper: 0xffc400, accent: 0x4a1414, part: 'grille and lower trim' },
  mclaren: { second: 0x1c1c1d, rim: 0xcdced0, caliper: 0xed6626, part: 'roof and aero' }, gt2rs: { second: 0x1a1a1b, rim: 0x1c1c1d, caliper: 0xdd0000, part: 'hood, roof and wing' }, nismo: { second: 0xff0000, rim: 0xf4f4f4, caliper: 0xbc1c1c, accent: 0xad1919, part: 'side stripe' }, rx7: { second: 0x111112, rim: 0xe0e1e3, caliper: 0xc31719, accent: 0x2a2a2c, part: 'hood, roof, door panels and wing' }, nascar: { second: 0x1c1c1d, rim: 0x232325, caliper: 0x3f3f41, accent: 0x2c2c2e, part: 'spoiler and side skirts' }, gtd: { second: 0x111112, rim: 0x272729, caliper: 0x272729, accent: 0x242427, part: 'hood, roof, wing and splitter' },
};
// Only what a look may hold, whoever it came from: old settings or a friend's computer. Every look from before all cars had cabin lights says that they are on, though only two cars had any:
// the others (`id`) take what they start with instead. `cabin: 2` marks a look that knows them all.
export function cleanLook(l, id) {
  const hex = (v, d) => Number.isInteger(v) && v >= 0 && v <= 0xffffff ? v : d, pick = (v, list) => Number.isInteger(v) && v >= 0 && v < list.length ? v : 0; l ??= {}; if (START[id] && l.cabin !== 2 && !(['m4', 'trackhawk'].includes(id) && Number.isInteger(l.led))) l = { ...l, leds: undefined, stars: undefined, ...START[id] };
  return { ...Object.fromEntries(['paint', 'second', 'rim', 'caliper', 'accent'].map(k => [k, hex(l[k], null)])), stripe: hex(l.stripe, LOOK.stripe), glow: hex(l.glow, LOOK.glow), ...Object.fromEntries(['paintFin', 'secondFin', 'rimFin', 'caliperFin', 'stripeFin'].map(k => [k, Number.isInteger(l[k]) && l[k] >= 0 && l[k] <= FINISHES.length ? l[k] : LOOK[k]])), stripes: pick(l.stripes, STRIPES), tint: Number.isFinite(l.tint) ? Math.min(1, Math.max(0, l.tint)) : LOOK.tint, under: l.under === true, voice: pick(l.voice, VOICES), stars: l.stars !== false, leds: l.leds !== false, led: hex(l.led, LOOK.led), ...Object.fromEntries(['starBright', 'ledBright'].map(k => [k, Number.isFinite(l[k]) ? Math.min(1, Math.max(0, l[k])) : LOOK[k]])), mode: MODES.some(m => m[0] === l.mode) ? l.mode : LOOK.mode, twinkle: l.twinkle !== false, cabin: 2 };
}
export const STOCK = { engine: 0, exhaust: false, wing: false, wide: false, lowered: false, wheels: false, splitter: false, skirts: false, hood: false, roof: false };
export const DEFAULT_MODS = {
  m4: { engine: 2, exhaust: true, wing: true, wide: true, lowered: true, wheels: true },
  svj: { ...STOCK, exhaust: true },
  huracan: { ...STOCK, exhaust: true, twin: true },
  trackhawk: { ...STOCK },
  mclaren: { ...STOCK },
  gt2rs: { ...STOCK },
  nismo: { ...STOCK },
  rx7: { ...STOCK },
  nascar: { ...STOCK },
  gtd: { ...STOCK },
};

// Returns the car's handling data with its chosen parts fitted.
// The parts chosen for each car, with the usual ones for any car or part that a saved list lacks.
export const withDefaults = saved => Object.fromEntries(CARS.map(({ id }) => [id, { ...DEFAULT_MODS[id], ...saved?.[id] }]));

// `rims` are the wheels and tyres chosen for it (see wheelFit.js); without them it drives on what it came with. What they do is worked out in tires.js, which hands it over here as it loads (vehicle.js brings it along).
let wear = null; export const shoes = f => { wear = f; };
export function fit(base, mods, rims = null) {
  const s = { ...base, sound: { ...base.sound, loud: base.sound.gain ?? 1, pops: base.sound.pops ?? .4 }, wheelInertia: 1.6, rearDownforce: 0, drop: 0, mods };
  const big = mods.engine > 3 && base.swap; s.torque *= base.tuning[mods.engine] ?? base.tuning[3];
  if (big) { s.torque = big.torque; s.curve = big.curve; s.redline = big.redline; }
  if (mods.engine > 2) { s.mass -= 45; s.shiftTime *= .75; } // race tune: stripped out, and quicker gears
  // Power alone would only spin the tyres: each step also brings some that bite when pulling straight, and slide as before in a turn, a cleaner floor, and a top gear long enough for the new top speed.
  const step = Math.min(3, mods.engine); s.grip *= 1 + .02 * step; s.bite = .07 * step; s.dragArea *= 1 - .05 * step;
  s.sound.whistle *= 1 + Math.min(2, mods.engine) * .5; s.sound.loud += mods.engine * .06;
  if (mods.exhaust) {
    s.torque *= 1.03; s.sound.loud *= 1.35; s.sound.bright *= 1.4; s.sound.pops = 1;
  }
  // The Huracan's two turbos: they need revs to get going, and then push much harder than the engine breathes by itself. They weigh more than the bumper that makes way for them, and with so much power the gears can be longer.
  if (mods.twin && base.id === 'huracan') { s.torque *= 1.6; s.curve = [[1000, .33], [2500, .47], [3500, .76], [4500, .97], [5500, 1], [7000, 1], [8000, .95], [8600, .85]]; s.final *= .9; s.mass += 35; s.rearDownforce -= .1; s.sound.pops = 1; }
  if (mods.wing) { s.rearDownforce = 1.1; s.dragArea += .07; }
  if (mods.wide) { s.track += .06; s.width += .08; s.grip *= 1.05; s.dragArea += .02; s.mass += 10; }
  if (mods.lowered) { s.cgHeight -= .04; s.drop = .035; s.ride *= 1.2; }
  // Moved up or down from there by `ride` millimetres, at the same rate as the lowered suspension does it. A car set lower needs firmer springs, as they have less room to work in.
  if (mods.ride) { const down = -mods.ride / 35; s.cgHeight -= .04 * down; s.drop += .035 * down; if (down > 0) s.ride *= 1 + .2 * down; }
  if (mods.wheels) { s.wheelInertia = 1.05; s.mass -= 18; s.grip *= 1.01; }
  if (mods.splitter) { s.downforce += .22; s.dragArea += .012; }
  if (mods.skirts) { s.downforce += .12; s.dragArea += .006; }
  // A body kit has arches, wing, splitter and skirts of its own, in place of the car's. Without other rims the car's own wheels stand on spacers under it; with other rims, how far out they stand is part of their settings (tires.js).
  const kit = mods.kit && kitOf(base.id, mods.kit); if (kit) { s.width += kit.width; s.grip *= kit.grip; s.mass += kit.mass; s.dragArea += kit.dragArea; s.downforce += kit.downforce; s.rearDownforce = kit.rearDownforce; s.nose = kit.nose; if (!rims) s.track += kit.spacers[0] + kit.spacers[1]; }
  if (mods.hood) s.mass -= 8; if (mods.roof && !NO_ROOF.includes(base.id)) { s.mass -= 6; s.cgHeight -= .004; }
  // A drift car wants the opposite of a race car: wide sticky tyres to carry speed through the slide, much more steering lock, both rear wheels
  // turning together, and short gears so the engine stays on boost all through a long corner. `slide` is how much further the tail may hang out.
  if (big?.drift) Object.assign(s, { bite: .04, grip: s.grip * 1.03, rearGrip: s.rearGrip * 1.21, steerLock: .98, diffLock: 1400, slide: .22, mass: s.mass - 40, wheelInertia: s.wheelInertia * .9, cgHeight: s.cgHeight - .02, shiftTime: .09 });
  if (step) { const watts = horsepower(s) * 745.7, v = Math.min(big?.drift ? 92 : 999, Math.cbrt(watts * .94 / (.6 * s.dragArea))), longer = Math.min(1, s.redline * .97 * Math.PI / 30 * s.wheelRadius / (v * s.gears.at(-1) * s.final)), n = s.gears.length - 1; s.gears = s.gears.map((g, i) => g * longer ** (i / n)); }
  return rims ? wear(s, rims) : s;
}

export const horsepower = s => Math.round(Math.max(...s.curve.map(([rpm, t]) => rpm * t * s.torque * 2 * Math.PI / 60)) / 745.7);
