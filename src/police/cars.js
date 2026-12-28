// The police cars: one for each level, in the style of src/cars.js but not in the player's garage. Pure numbers.
//
// Power, torque, weight and size are those of the real cars; gears, grip and brakes are close to them. Which level drives what is `fleet` in levels.js.
//   body     the player's car that stands in for it on the screen until its own model is here. Its size and wheels are taken from there meanwhile, so that what is seen and what is hit is the same.
//   edge     what the police mechanics did, next to the player's car once the level has matched it: a Charger pulls harder and holds less, a Viper is good at both. `stock`: never more than the real car has
import { CARS, fit, STOCK } from '../cars.js';

export const POLICE = {
  crownvic: { name: 'Ford Crown Victoria Police Interceptor', body: 'm4', edge: { power: 1, tires: 1, stock: true },
    mass: 1880, wheelbase: 2.911, track: 1.62, frontWeight: .55, cgHeight: .56, length: 5.39, width: 1.99, height: 1.48, wheelRadius: .345,
    torque: 403, curve: [[700, .6], [1500, .8], [2500, .92], [4000, 1], [4900, .9], [5400, .74]], idle: 700, redline: 5400, gears: [2.84, 1.55, 1, .7], reverse: 2.23, final: 3.27, shiftTime: .3,
    frontDrive: 0, diffLock: 200, dragArea: 1.13, downforce: .1, grip: 1.02, rearGrip: 1.06, ride: 1.3, brake: 1.02, steerLock: .62 },
  charger: { name: 'Dodge Charger SRT Hellcat', body: 'gtd', edge: { power: 1.08, tires: .94 },
    mass: 2075, wheelbase: 3.058, track: 1.62, frontWeight: .55, cgHeight: .54, length: 5.1, width: 1.91, height: 1.48, wheelRadius: .364,
    torque: 900, curve: [[700, .5], [2000, .78], [3500, .93], [4800, 1], [6000, .94], [6200, .88]], idle: 700, redline: 6200, gears: [4.71, 3.14, 2.1, 1.67, 1.29, 1, .84, .67], reverse: 3.3, final: 2.62, shiftTime: .14,
    frontDrive: 0, diffLock: 400, dragArea: .86, downforce: .3, grip: 1.2, rearGrip: 1.14, bite: .2, ride: 1.55, brake: 1.2, steerLock: .62 },
  viper: { name: 'SRT Viper GTS', body: 'mclaren', edge: { power: 1, tires: 1 },
    mass: 1535, wheelbase: 2.51, track: 1.6, frontWeight: .5, cgHeight: .44, length: 4.46, width: 1.94, height: 1.25, wheelRadius: .35,
    torque: 814, curve: [[800, .62], [2000, .82], [3500, .93], [5000, 1], [6200, .91], [6500, .84]], idle: 800, redline: 6500, gears: [2.26, 1.58, 1.19, 1, .77, .63], reverse: 2.9, final: 3.55, shiftTime: .16,
    frontDrive: 0, diffLock: 480, dragArea: .8, downforce: 1.2, grip: 1.42, rearGrip: 1.13, ride: 1.95, brake: 1.42, steerLock: .6 },
};
const SIZE = ['id', 'wheelbase', 'track', 'length', 'width', 'height', 'wheelRadius', 'nose']; // what has to fit the body that is drawn
export function policeSpec(kind) { const c = POLICE[kind] ?? POLICE.charger, stand = fit(CARS.find(o => o.id === c.body), STOCK), s = { ...stand, ...c, kind, swap: undefined }; for (const k of SIZE) s[k] = stand[k]; return s; }
