// The police cars: one for each level, in the style of src/cars.js but not in the player's garage. Pure numbers.
//
// Power, torque, weight and size are those of the real cars, until the chase matches power and top speed to the player's (dispatch in chase.js); gears, grip and brakes are close to them. Which level drives what is `fleet` in levels.js.
//   id       its own model, in its own size. Its livery is a picture.
//   body     the player's car it takes everything from that is not said here. Without a model of its own that car also stands in for it on the screen, and lends its size and wheels, so that what is seen and what is hit is the same.
//   voice    whose engine it is heard with; its own if there is none
//   edge     what the police mechanics did, next to the player's car once the level has matched it: a Charger pulls harder and holds less, a Viper is good at both.
import { CARS, fit, STOCK } from '../cars.js';

export const POLICE = {
  explorer: { name: 'Ford Explorer Police Interceptor Utility', id: 'explorer', body: 'm4', wrap: true, column: 0, eye: [-.469, 1.453, -.219], sound: { bright: 1.05, whistle: 0, gain: 1, loud: 1, pops: 0 }, edge: { power: 1, tires: 1 },
    mass: 2130, wheelbase: 3.025, track: 1.69, frontWeight: .53, cgHeight: .62, length: 5.27, width: 2, height: 1.78, wheelRadius: .396, nose: .2,
    torque: 353, curve: [[700, .66], [1500, .82], [2500, .93], [4000, 1], [5000, .97], [6500, .88], [6600, .8]], idle: 700, redline: 6600, gears: [4.7, 2.99, 2.15, 1.77, 1.52, 1.28, 1, .85, .69, .64], reverse: 4.87, final: 3.73, shiftTime: .2,
    frontDrive: .35, diffLock: 200, dragArea: 1.12, downforce: .1, grip: 1.02, rearGrip: 1.06, ride: 1.4, brake: 1.02, steerLock: .62 },
  charger: { name: 'Dodge Charger SRT Hellcat', id: 'charger', body: 'gtd', voice: 'trackhawk', wrap: true, column: 0, eye: [-.387, 1.143, .268], sound: { bright: 1.1, whistle: 0, gain: 1.05, loud: 1.05, pops: .4 }, edge: { power: 1.08, tires: .97 },
    mass: 2075, wheelbase: 3.058, track: 1.62, frontWeight: .55, cgHeight: .54, length: 5.27, width: 2.03, height: 1.51, wheelRadius: .367, nose: .13,
    torque: 900, curve: [[700, .5], [2000, .78], [3500, .93], [4800, 1], [6000, .94], [6200, .88]], idle: 700, redline: 6200, gears: [4.71, 3.14, 2.1, 1.67, 1.29, 1, .84, .67], reverse: 3.3, final: 2.62, shiftTime: .14,
    frontDrive: 0, diffLock: 400, dragArea: .86, downforce: .3, grip: 1.2, rearGrip: 1.14, bite: .2, ride: 1.55, brake: 1.2, steerLock: .62 },
  viper: { name: 'SRT Viper GTS', id: 'viper', body: 'mclaren', wrap: true, column: 0, eye: [-.382, .99, .563], sound: { bright: 1.1, whistle: 0, gain: 1, loud: 1, pops: .6 }, edge: { power: 1, tires: 1 },
    mass: 1535, wheelbase: 2.51, track: 1.6, frontWeight: .5, cgHeight: .44, length: 4.44, width: 1.94, height: 1.3, wheelRadius: .346, nose: .12,
    torque: 814, curve: [[800, .62], [2000, .82], [3500, .93], [5000, 1], [6200, .91], [6500, .84]], idle: 800, redline: 6500, gears: [2.26, 1.58, 1.19, 1, .77, .63], reverse: 2.9, final: 3.55, shiftTime: .16,
    frontDrive: 0, diffLock: 480, dragArea: .8, downforce: 1.2, grip: 1.42, rearGrip: 1.13, ride: 1.95, brake: 1.42, steerLock: .6 },
};
const SIZE = ['id', 'wheelbase', 'track', 'length', 'width', 'height', 'wheelRadius', 'nose']; // what has to fit the body that is drawn
export function policeSpec(kind) { const c = POLICE[kind] ?? POLICE.charger, stand = fit(CARS.find(o => o.id === c.body), STOCK), s = { ...stand, ...c, kind, swap: undefined }; if (!c.id) for (const k of SIZE) s[k] = stand[k]; return s; }
