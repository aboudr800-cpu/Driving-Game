// Handling data in SI units (metres, kilograms, newton-metres).
// Figures approximate the real cars; grip here is the arcade end of the Realism setting.
// These are the standard cars; MODS below change them.
// curve: [rpm, fraction of peak torque]
// eye: 25 cm above and 42 cm behind the middle of the steering wheel in every car, so the same field of view looks the same in each.
export const CARS = [
  {
    id: 'm4', name: '2026 BMW M4 Competition', note: 'Twin-turbo six, rear-wheel drive',
    mass: 1730, wheelbase: 2.857, track: 1.61, frontWeight: 0.52, cgHeight: 0.5,
    length: 4.8, width: 1.89, height: 1.39, wheelRadius: 0.345,
    torque: 650, curve: [[800, .45], [2200, .88], [2750, 1], [5500, 1], [6250, .88], [7300, .7]],
    idle: 905, redline: 7200, gears: [5, 3.2, 2.143, 1.72, 1.313, 1, .823, .64], reverse: 3.5, final: 3.154,
    shiftTime: .11, frontDrive: 0, diffLock: 450, dragArea: .8, downforce: .9,
    grip: 1.28, rearGrip: 1.12, ride: 1.6, brake: 1.25, steerLock: .62,
    eye: [-.375, 1.12, .23], tuning: [1, 1.18, 1.4],
    paints: [0x1746a2, 0x0f5132, 0xd8d9d6, 0x15171a, 0xc8a21b, 0x8f1414],
    sound: { bright: .8, whistle: .5, gain: .85 },
  },
  {
    id: 'svj', name: '2021 Lamborghini Aventador SVJ Roadster', note: 'V12, all-wheel drive',
    mass: 1690, wheelbase: 2.7, track: 1.7, frontWeight: 0.43, cgHeight: 0.42,
    length: 4.94, width: 2.09, height: 1.14, wheelRadius: 0.35,
    torque: 730, curve: [[1000, .55], [3000, .78], [5000, .93], [6750, 1], [8500, .871], [8800, .8]],
    idle: 805, redline: 8700, gears: [3.909, 2.438, 1.81, 1.458, 1.185, .967, .844], reverse: 3, final: 3.54,
    shiftTime: .08, frontDrive: .3, diffLock: 550, dragArea: .84, downforce: 2.4,
    grip: 1.4, rearGrip: 1.05, ride: 2.0, brake: 1.4, steerLock: .6,
    eye: [-.374, .93, -.24], hood: [0, 1.0, -1.5], tuning: [1, 1.06, 1.15],
    paints: [0x5fae16, 0xe0580a, 0xe8b800, 0xe4e4e0, 0x17181b, 0x4a1a78],
    sound: { bright: 1.25, whistle: 0, gain: 1.15 },
  },
  {
    id: 'trackhawk', name: '2018 Jeep Trackhawk', note: 'Supercharged V8, all-wheel drive',
    mass: 2430, wheelbase: 2.915, track: 1.63, frontWeight: 0.55, cgHeight: 0.66,
    length: 4.81, width: 1.95, height: 1.73, wheelRadius: 0.385,
    torque: 875, curve: [[700, .55], [2000, .85], [3500, .96], [4800, 1], [6000, .959], [6300, .85]],
    idle: 700, redline: 6200, gears: [4.71, 3.14, 2.1, 1.67, 1.29, 1, .84, .67], reverse: 3.3, final: 3.7,
    shiftTime: .16, frontDrive: .4, diffLock: 400, dragArea: 1.15, downforce: .2,
    grip: 1.14, rearGrip: 1.05, ride: 1.35, brake: 1.12, steerLock: .6,
    eye: [-.388, 1.39, .24], hood: [0, 1.45, -1.0], tuning: [1, 1.12, 1.3],
    paints: [0x9c1518, 0x1a1b1d, 0xdcdcd8, 0x55595d, 0x1b3a63, 0x3e4a35],
    sound: { bright: 1.3, whistle: 1, gain: 1.95, clear: 7.5, cabin: 13, blower: [1.7, 9] },
  },
  {
    id: 'mclaren', name: '2021 McLaren 765LT', note: 'Twin-turbo V8, rear-wheel drive',
    mass: 1415, wheelbase: 2.67, track: 1.64, frontWeight: 0.42, cgHeight: 0.42,
    length: 4.6, width: 1.93, height: 1.19, wheelRadius: 0.348,
    torque: 800, curve: [[1000, .4], [2500, .72], [4000, .93], [5500, 1], [6500, .97], [7500, .895], [8300, .78]],
    idle: 950, redline: 8250, gears: [3.98, 2.61, 1.91, 1.48, 1.16, .91, .69], reverse: 3.2, final: 3.9,
    shiftTime: .07, frontDrive: 0, diffLock: 500, dragArea: .78, downforce: 1.9,
    grip: 1.42, rearGrip: 1.13, ride: 2.05, brake: 1.42, steerLock: .6,
    eye: [-.32, .95, -.35], hood: [0, .98, -1.35], tuning: [1, 1.1, 1.25],
    paints: [0xe04a06, 0x1f4fb8, 0xd9dad6, 0x141518, 0x2f6b3a, 0xf0b400],
    sound: { bright: 1.05, whistle: .55, gain: 1.55, pops: .7, clear: 14 },
  },
  {
    id: 'gt2rs', name: '2018 Porsche 911 GT2 RS', note: 'Twin-turbo flat six, rear-wheel drive',
    mass: 1545, wheelbase: 2.453, track: 1.57, frontWeight: 0.39, cgHeight: 0.44,
    length: 4.55, width: 1.88, height: 1.3, wheelRadius: 0.363,
    torque: 750, curve: [[850, .4], [1800, .75], [2500, 1], [4500, 1], [5500, .97], [6500, .97], [7000, .93], [7300, .85]],
    idle: 855, redline: 7200, gears: [3.91, 2.29, 1.58, 1.18, .94, .79, .62], reverse: 3.55, final: 3.96,
    shiftTime: .07, frontDrive: 0, diffLock: 500, dragArea: .92, downforce: 2.2,
    grip: 1.42, rearGrip: 1.16, ride: 2.0, brake: 1.42, steerLock: .62,
    eye: [-.336, 1.047, -.087], hood: [0, 1.03, -1.25], tuning: [1, 1.1, 1.25],
    paints: [0xb4b7ba, 0xb80f16, 0x0a9cba, 0xe3e3df, 0x15161a, 0xf0c000],
    sound: { bright: 1.1, whistle: .55, gain: .9 },
  },
  {
    id: 'nismo', name: '1997 Nissan Nismo 400R', note: 'Twin-turbo straight six, all-wheel drive, right-hand drive',
    mass: 1550, wheelbase: 2.72, track: 1.5, frontWeight: 0.55, cgHeight: 0.46,
    length: 4.69, width: 1.84, height: 1.33, wheelRadius: 0.304,
    torque: 480, curve: [[1000, .4], [2000, .56], [3000, .8], [4000, .98], [4400, 1], [6000, .97], [6800, .87], [7600, .76], [8300, .62]],
    idle: 1500, redline: 8200, gears: [3.214, 1.925, 1.302, 1, .752], reverse: 3.369, final: 4.111,
    shiftTime: .2, frontDrive: .3, diffLock: 420, dragArea: .72, downforce: 1.0,
    grip: 1.22, rearGrip: 1.03, ride: 1.85, brake: 1.25, steerLock: .62,
    eye: [.325, 1.05, .166], hood: [0, 1.1, -.55], tuning: [1, 1.3, 1.75],
    paints: [0xf0c000, 0xe8e8e4, 0xa9adb3, 0x15161a, 0x9c1016, 0x24306e],
    sound: { bright: 1.05, whistle: .5, turbo: 2.3, gain: .88 },
  },
];

export const MODS = [
  ['exhaust', 'Race exhaust', 'Louder, sharper, crackles off the gas; 3% more power'],
  ['wing', 'Carbon rear wing', 'More rear grip at speed, slightly lower top speed'],
  ['wide', 'Wide body', 'Wider stance and tires, more cornering grip'],
  ['lowered', 'Lowered suspension', 'Less body roll, sharper response, firmer ride'],
  ['wheels', 'Forged wheels', 'Lighter, so the car picks up speed quicker'],
];
export const ENGINES = ['Standard', 'Street tune', 'Full build'];
export const STOCK = { engine: 0, exhaust: false, wing: false, wide: false, lowered: false, wheels: false };
export const DEFAULT_MODS = {
  m4: { engine: 2, exhaust: true, wing: true, wide: true, lowered: true, wheels: true },
  svj: { ...STOCK, exhaust: true },
  trackhawk: { ...STOCK },
  mclaren: { ...STOCK },
  gt2rs: { ...STOCK },
  nismo: { ...STOCK },
};

// Returns the car's handling data with its chosen parts fitted.
// The parts chosen for each car, with the usual ones for any car or part that a saved list lacks.
export const withDefaults = saved => Object.fromEntries(CARS.map(({ id }) => [id, { ...DEFAULT_MODS[id], ...saved?.[id] }]));

export function fit(base, mods) {
  const s = { ...base, sound: { ...base.sound, loud: base.sound.gain ?? 1, pops: base.sound.pops ?? .4 }, wheelInertia: 1.6, rearDownforce: 0, drop: 0, mods };
  s.torque *= base.tuning[mods.engine] ?? 1;
  s.sound.whistle *= 1 + mods.engine * .5; if (s.sound.turbo) s.sound.turbo *= 1 + mods.engine * .12; s.sound.loud += mods.engine * .06;
  if (mods.exhaust) {
    s.torque *= 1.03; s.sound.loud *= 1.35; s.sound.bright *= 1.4; s.sound.pops = 1;
  }
  if (mods.wing) { s.rearDownforce = 1.1; s.dragArea += .07; }
  if (mods.wide) { s.track += .06; s.width += .08; s.grip *= 1.05; s.dragArea += .02; s.mass += 10; }
  if (mods.lowered) { s.cgHeight -= .04; s.drop = .035; s.ride *= 1.2; }
  if (mods.wheels) { s.wheelInertia = 1.05; s.mass -= 18; s.grip *= 1.01; }
  return s;
}

export const horsepower = s => Math.round(Math.max(...s.curve.map(([rpm, t]) => rpm * t * s.torque * 2 * Math.PI / 60)) / 745.7);
