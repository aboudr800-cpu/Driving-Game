// Handling data in SI units (metres, kilograms, newton-metres).
// Figures approximate the real cars; grip is raised on purpose for an arcade feel.
// curve: [rpm, fraction of peak torque]
export const CARS = [
  {
    id: 'm4', name: 'BMW M4', note: 'Modified, rear-wheel drive',
    mass: 1730, wheelbase: 2.857, track: 1.61, frontWeight: 0.52, cgHeight: 0.5,
    length: 4.8, width: 1.89, height: 1.39, wheelRadius: 0.345,
    torque: 800, curve: [[800, .45], [2200, .88], [3000, 1], [5600, 1], [6500, .9], [7300, .78]],
    idle: 800, redline: 7200, gears: [5, 3.2, 2.143, 1.72, 1.313, 1, .823, .64], reverse: 3.5, final: 3.154,
    shiftTime: .11, frontDrive: 0, diffLock: 450, dragArea: .8, downforce: .9,
    grip: 1.28, rearGrip: 1.12, ride: 1.6, brake: 1.25, steerLock: .62,
    eye: [-.37, 1.13, .12], paint: 0x1746a2,
    sound: { cylinders: 6, uneven: .06, body: 130, bright: .8, whistle: .5 },
  },
  {
    id: 'svj', name: 'Lamborghini SVJ', note: 'V12, all-wheel drive',
    mass: 1690, wheelbase: 2.7, track: 1.7, frontWeight: 0.43, cgHeight: 0.42,
    length: 4.94, width: 2.09, height: 1.14, wheelRadius: 0.35,
    torque: 730, curve: [[1000, .55], [3000, .78], [5000, .93], [6750, 1], [8500, .9], [8800, .8]],
    idle: 1000, redline: 8700, gears: [3.909, 2.438, 1.81, 1.458, 1.185, .967, .844], reverse: 3, final: 3.54,
    shiftTime: .08, frontDrive: .3, diffLock: 550, dragArea: .84, downforce: 2.4,
    grip: 1.4, rearGrip: 1.05, ride: 2.0, brake: 1.4, steerLock: .6,
    eye: [-.38, .93, -.12], paint: 0x6fbf1a,
    sound: { cylinders: 12, uneven: .03, body: 210, bright: 1.25, whistle: 0 },
  },
  {
    id: 'trackhawk', name: 'Jeep Trackhawk', note: 'Supercharged V8, all-wheel drive',
    mass: 2430, wheelbase: 2.915, track: 1.63, frontWeight: 0.55, cgHeight: 0.66,
    length: 4.81, width: 1.95, height: 1.73, wheelRadius: 0.385,
    torque: 875, curve: [[700, .55], [2000, .85], [3500, .96], [4800, 1], [6000, .97], [6300, .85]],
    idle: 700, redline: 6200, gears: [4.71, 3.14, 2.1, 1.67, 1.29, 1, .84, .67], reverse: 3.3, final: 3.7,
    shiftTime: .16, frontDrive: .4, diffLock: 400, dragArea: 1.15, downforce: .2,
    grip: 1.14, rearGrip: 1.05, ride: 1.35, brake: 1.12, steerLock: .6,
    eye: [-.4, 1.46, .1], paint: 0x9c1518,
    sound: { cylinders: 8, uneven: .3, body: 90, bright: .85, whistle: 1 },
  },
];
