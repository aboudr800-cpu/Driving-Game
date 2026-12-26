// Handling data in SI units (metres, kilograms, newton-metres).
// Figures approximate the real cars; grip here is the arcade end of the Realism setting.
// These are the standard cars; MODS below change them.
// curve: [rpm, fraction of peak torque]
export const CARS = [
  {
    id: 'm4', name: '2026 BMW M4 Competition', note: 'Twin-turbo six, rear-wheel drive',
    mass: 1730, wheelbase: 2.857, track: 1.61, frontWeight: 0.52, cgHeight: 0.5,
    length: 4.8, width: 1.89, height: 1.39, wheelRadius: 0.345,
    torque: 650, curve: [[800, .45], [2200, .88], [2750, 1], [5500, 1], [6250, .88], [7300, .7]],
    idle: 800, redline: 7200, gears: [5, 3.2, 2.143, 1.72, 1.313, 1, .823, .64], reverse: 3.5, final: 3.154,
    shiftTime: .11, frontDrive: 0, diffLock: 450, dragArea: .8, downforce: .9,
    grip: 1.28, rearGrip: 1.12, ride: 1.6, brake: 1.25, steerLock: .62,
    eye: [-.37, 1.13, .12], tuning: [1, 1.18, 1.4],
    paints: [0x1746a2, 0x0f5132, 0xd8d9d6, 0x15171a, 0xc8a21b, 0x8f1414],
    sound: { cylinders: 6, uneven: .06, body: 130, bright: .8, whistle: .5 },
  },
  {
    id: 'svj', name: '2021 Lamborghini Aventador SVJ', note: 'V12, all-wheel drive',
    mass: 1690, wheelbase: 2.7, track: 1.7, frontWeight: 0.43, cgHeight: 0.42,
    length: 4.94, width: 2.09, height: 1.14, wheelRadius: 0.35,
    torque: 730, curve: [[1000, .55], [3000, .78], [5000, .93], [6750, 1], [8500, .871], [8800, .8]],
    idle: 1000, redline: 8700, gears: [3.909, 2.438, 1.81, 1.458, 1.185, .967, .844], reverse: 3, final: 3.54,
    shiftTime: .08, frontDrive: .3, diffLock: 550, dragArea: .84, downforce: 2.4,
    grip: 1.4, rearGrip: 1.05, ride: 2.0, brake: 1.4, steerLock: .6,
    eye: [-.38, .93, -.12], tuning: [1, 1.06, 1.15],
    paints: [0x5fae16, 0xe0580a, 0xe8b800, 0xe4e4e0, 0x17181b, 0x4a1a78],
    sound: { cylinders: 12, uneven: .03, body: 210, bright: 1.25, whistle: 0 },
  },
  {
    id: 'trackhawk', name: '2021 Jeep Trackhawk', note: 'Supercharged V8, all-wheel drive',
    mass: 2430, wheelbase: 2.915, track: 1.63, frontWeight: 0.55, cgHeight: 0.66,
    length: 4.81, width: 1.95, height: 1.73, wheelRadius: 0.385,
    torque: 875, curve: [[700, .55], [2000, .85], [3500, .96], [4800, 1], [6000, .959], [6300, .85]],
    idle: 700, redline: 6200, gears: [4.71, 3.14, 2.1, 1.67, 1.29, 1, .84, .67], reverse: 3.3, final: 3.7,
    shiftTime: .16, frontDrive: .4, diffLock: 400, dragArea: 1.15, downforce: .2,
    grip: 1.14, rearGrip: 1.05, ride: 1.35, brake: 1.12, steerLock: .6,
    eye: [-.4, 1.46, .1], tuning: [1, 1.12, 1.3],
    paints: [0x9c1518, 0x1a1b1d, 0xdcdcd8, 0x55595d, 0x1b3a63, 0x3e4a35],
    sound: { cylinders: 8, uneven: .3, body: 90, bright: .85, whistle: 1 },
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
};

// Returns the car's handling data with its chosen parts fitted.
export function fit(base, mods) {
  const s = { ...base, sound: { ...base.sound, loud: 1, pops: 0 }, wheelInertia: 1.6, rearDownforce: 0, drop: 0, mods };
  s.torque *= base.tuning[mods.engine] ?? 1;
  s.sound.whistle *= 1 + mods.engine * .5; s.sound.loud += mods.engine * .06;
  if (mods.exhaust) {
    s.torque *= 1.03; s.sound.loud *= 1.35; s.sound.bright *= 1.4; s.sound.pops = 1; s.sound.uneven *= 1.3;
    if (base.id === 'svj') s.sound.body *= 1.12; // higher, more like an F1 car
  }
  if (mods.wing) { s.rearDownforce = 1.1; s.dragArea += .07; }
  if (mods.wide) { s.track += .06; s.width += .08; s.grip *= 1.05; s.dragArea += .02; s.mass += 10; }
  if (mods.lowered) { s.cgHeight -= .04; s.drop = .035; s.ride *= 1.2; }
  if (mods.wheels) { s.wheelInertia = 1.05; s.mass -= 18; s.grip *= 1.01; }
  return s;
}

export const horsepower = s => Math.round(Math.max(...s.curve.map(([rpm, t]) => rpm * t * s.torque * 2 * Math.PI / 60)) / 745.7);
