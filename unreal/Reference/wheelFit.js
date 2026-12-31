// What fits under each car: rims and tyres of any size, how far out they sit, how far they lean, and what they would touch. Plain numbers only, so that the tests can run it.
// Rim space: z = 0 is the middle of the rim and +z points out of the car. Car space: x out from the middle of the car. Metres and radians, but the settings are in inches, millimetres and degrees.
// The numbers in CARS were measured on the models as realCar.js places them; the shapes of rim, brake and tyre are those of rimShape.js and tireKit.js.
import { CARS as SPECS } from './cars.js';

const IN = .0254, STEPS = { size: 1, width: .5, concave: .05, spacing: 1, camber: .1, stretch: .05 };
// The widest range any car has; what one car takes with its other settings is in limits(). Only the stock car, which comes on 15s, goes below 17.
export const RIM_LIMITS = { size: { min: 15, max: 23, step: 1 }, width: { min: 7, max: 14, step: .5 }, concave: { min: 0, max: 1, step: .05 }, spacing: { min: -10, max: 60, step: 1 }, camber: { min: -14, max: 0, step: .1 }, stretch: { min: 0, max: 1, step: .05 } };
export const TIRES = [
  { id: 'street', name: 'Street', note: 'Quiet and predictable, wet or dry' },
  { id: 'semi', name: 'Semi-slick', note: 'More grip once warm, less in the rain' },
  { id: 'track', name: 'Slick', note: 'The most grip on a dry road, poor in the wet' },
  { id: 'drift', name: 'Drift', note: 'Lets go gently and is easy to hold in a slide' },
  { id: 'drag', name: 'Drag', note: 'Bites hard off the line, soft in the corners' },
];
export const SHOW = .015; // how far a tyre may stand outside the arch, for those who like it that way

// Each end: R: tyre radius as drawn. size, width: the rim, in inches, from the picture. lean: degrees. out: how far out the tyre's side reaches, as it came and with the wide body.
// hub: where the wheel turns when steered. lip: how far out the edge of the arch lies, from 40 degrees ahead of the top to 40 behind, every 10. gap: the least air above the tyre at rest (below 0 the arch covers it).
// wall: the inner fender. disc: the middle of the brake disc; back: how far the brake may move in to make room; big: the largest brake, against the kit's 392 mm disc. fore: from hub to the nearest end of the wheel well.
const end = (R, size, width, lean, out, hub, lip, gap, wall, disc, back, big, fore) => ({ R, size, width, lean, out, hub, lip, gap, wall, disc, back, big, fore });
const CARS = {
  m4: [end(.345, 20, 10.5, 0, [1.002, 1.008], .822, [1.023, 1.023, 1.023, 1.023, 1.023, 1.023, 1.023, 1.023, 1.023], -.003, .526, .810, .008, 1, .351), end(.345, 20, 10.5, 0, [1.002, 1.012], .822, [1.026, 1.026, 1.026, 1.026, 1.026, 1.026, 1.026, 1.026, 1.026], 0, .526, .810, .008, .96)],
  svj: [end(.323, 20, 9, -1.9, [.968, .967], .840, [.984, .985, .986, .986, .986, .986, .985, .984, .982], -.001, .633, .840, .016, 1, .334), end(.350, 21, 13, -2.6, [.983, .982], .800, [1.010, 1.010, 1.009, 1.009, 1.008, 1.007, 1.006, 1.005, 1.004], -.005, .639, .805, .012, 1.02)],
  huracan: [end(.348, 20, 9, 0, [.950, .950], .811, [.952, .953, .953, .954, .955, .955, .955, .955, .955], .012, .590, .814, .012, 1, .355), end(.348, 20, 11, 0, [.957, .957], .803, [.960, .960, .960, .960, .960, .960, .959, .959, .958], .030, .464, .818, .012, .94)],
  trackhawk: [end(.3866, 20, 11, -1.5, [.954, .957], .797, [.964, .969, .971, .973, .975, .976, .977, .977, .976], .031, .507, .807, .012, 1, .417), end(.385, 20, 11, -1, [.954, .960], .797, [.972, .972, .970, .969, .967, .965, .962, .959, .954], .052, .489, .805, .012, .92)],
  mclaren: [end(.3296, 20, 9, -2.4, [.938, .938], .809, [.953, .954, .955, .955, .956, .957, .957, .957, .951], .023, .568, .804, .012, 1.04, .353), end(.348, 21, 11, -2, [.948, .947], .791, [.965, .965, .965, .965, .965, .965, .965, .964, .961], .014, .583, .780, .012, 1)],
  gt2rs: [end(.3481, 20, 9.5, 0, [.918, .918], .779, [.923, .924, .924, .924, .924, .924, .923, .922, .921], .013, .480, .7975, .018, 1.06, .361), end(.363, 21, 12, 0, [.939, .939], .769, [.944, .944, .944, .944, .944, .943, .943, .942, .941], .019, .592, .792, .014, 1.02)],
  nismo: [end(.304, 18, 10.5, -2, [.896, .911], .747, [.900, .907, .912, .914, .916, .916, .915, .913, .908], .047, .504, .7545, .010, .92, .333), end(.304, 18, 10.5, -2, [.896, .911], .747, [.901, .907, .911, .913, .915, .915, .913, .909, .902], .051, .517, .7545, .010, .9)],
  rx7: [end(.315, 20, 9.5, 0, [.907, .907], .772, [.910, .911, .912, .913, .913, .913, .912, .912, .912], -.029, .572, .737, .010, .92, .304), end(.315, 20, 11, 0, [.968, .967], .810, [.978, .975, .973, .972, .971, .971, .971, .971, .970], -.019, .620, .762, .010, .9)],
  nascar: [end(.352, 15, 12, 0, [.964, .982], .797, [.978, .979, .979, .978, .978, .978, .977, .976, .973], .035, .421, .7845, .008, .91, .371), end(.352, 15, 12, -1, [.964, .982], .797, [.978, .978, .977, .976, .975, .973, .970, .968, .964], .030, .586, .7845, .008, .88)],
  gtd: [end(.3528, 20, 12, 0, [1.018, 1.017], .849, [1.027, 1.028, 1.029, 1.030, 1.030, 1.031, 1.031, 1.031, 1.031], .013, .531, .863, .016, 1.06, .383), end(.358, 20, 13, 0, [1.025, 1.025], .846, [1.034, 1.036, 1.038, 1.038, 1.038, 1.038, 1.037, 1.036, 1.034], .005, .607, .880, .026, .97)],
};
// The bodywork around each wheel, front and rear, every 20 degrees from 80 ahead of the top to 80 behind, in millimetres as measured on the models: how far from the hub the edge of the arch lies at the factory's ride height,
// and how far out from the middle of the car the bodywork stands 8, 36 and 64 above that edge. A tyre is drawn only inside its arch, but metal that comes up past the edge has to stay behind this.
const SKIN = {
  m4: [[[343, 343, 341, 341, 341, 339, 339, 343, 345], [1020, 1020, 1020, 1020, 1020, 1020, 1020, 1020, 1021], [1011, 1013, 1010, 1006, 1006, 1010, 1011, 1013, 1015], [999, 1000, 976, 951, 940, 965, 991, 996, 1002]], [[343, 345, 343, 341, 341, 341, 345, 343, 345], [1025, 1025, 1025, 1025, 1025, 1025, 1025, 1003, 974], [1022, 1022, 1022, 1022, 1021, 1022, 1022, 1006, 973], [1012, 1011, 1007, 998, 990, 1000, 1010, 1004, 972]]],
  svj: [[[349, 339, 325, 321, 321, 327, 337, 341, 341], [974, 980, 982, 983, 984, 982, 980, 977, 967], [972, 975, 975, 971, 972, 974, 976, 974, 966], [963, 964, 958, 946, 942, 952, 964, 970, 963]], [[389, 381, 363, 347, 343, 351, 371, 363, 367], [1011, 1012, 1009, 1008, 1007, 1005, 1002, 996, 982], [997, 1016, 1009, 1006, 1002, 1000, 997, 991, 975], [994, 1018, 1005, 997, 990, 989, 989, 983, 965]]],
  huracan: [[[368, 370, 366, 362, 360, 364, 368, 368, 366], [942, 948, 952, 953, 955, 955, 955, 953, 950], [937, 942, 945, 941, 942, 945, 948, 949, 947], [929, 932, 924, 895, 892, 908, 928, 941, 944]], [[390, 386, 384, 380, 378, 380, 382, 386, 394], [956, 959, 960, 960, 960, 959, 958, 953, 938], [955, 959, 959, 958, 956, 955, 952, 946, 925], [951, 952, 948, 939, 929, 935, 940, 933, 908]]],
  trackhawk: [[[431, 431, 451, 427, 417, 437, 461, 435, 433], [922, 941, 959, 967, 972, 973, 970, 959, 942], [919, 943, 962, 971, 974, 976, 975, 965, 945], [912, 939, 960, 969, 971, 976, 974, 966, 944]], [[437, 439, 469, 449, 437, 455, 461, 437, 439], [941, 957, 967, 967, 965, 959, 946, 930, 907], [944, 963, 971, 970, 967, 961, 952, 935, 907], [944, 963, 972, 971, 965, 960, 951, 933, 903]]],
  mclaren: [[[365, 361, 359, 353, 351, 351, 355, 363, 367], [945, 950, 952, 954, 955, 957, 944, 963, 962], [927, 934, 948, 950, 952, 955, 951, 965, 964], [872, 933, 935, 918, 927, 948, 956, 965, 964]], [[377, 371, 365, 361, 361, 363, 365, 369, 371], [965, 964, 964, 964, 964, 964, 961, 958, 955], [963, 963, 963, 963, 963, 962, 959, 959, 952], [961, 961, 960, 955, 945, 944, 950, 956, 949]]],
  gt2rs: [[[377, 377, 369, 361, 359, 359, 365, 371, 379], [915, 919, 923, 923, 924, 922, 920, 913, 901], [889, 912, 916, 918, 917, 920, 918, 911, 898], [913, 893, 893, 884, 884, 883, 892, 887, 886]], [[381, 381, 381, 381, 381, 385, 387, 389, 393], [940, 942, 942, 943, 942, 943, 940, 938, 930], [937, 940, 941, 941, 941, 941, 940, 936, 929], [926, 929, 931, 930, 929, 926, 926, 931, 925]]],
  nismo: [[[383, 387, 375, 357, 351, 359, 367, 375, 381], [879, 887, 898, 910, 915, 914, 907, 894, 883], [871, 883, 890, 902, 904, 903, 898, 886, 882], [828, 876, 872, 884, 883, 886, 883, 872, 870]], [[367, 371, 365, 357, 355, 363, 375, 385, 387], [881, 888, 899, 909, 912, 910, 899, 881, 878], [885, 881, 891, 899, 898, 900, 892, 875, 874], [882, 872, 877, 881, 874, 877, 875, 860, 868]]],
  rx7: [[[335, 315, 301, 291, 283, 293, 293, 305, 323], [900, 905, 909, 911, 911, 911, 910, 910, 906], [900, 905, 908, 907, 910, 912, 912, 911, 907], [883, 892, 889, 878, 885, 900, 912, 912, 907]], [[333, 319, 303, 297, 295, 299, 309, 323, 343], [989, 983, 977, 973, 971, 970, 970, 969, 967], [990, 984, 977, 973, 971, 970, 968, 968, 965], [973, 966, 961, 964, 970, 968, 966, 965, 962]]],
  nascar: [[[387, 389, 389, 389, 389, 385, 387, 389, 391], [969, 974, 976, 976, 976, 975, 970, 959, 947], [964, 968, 969, 967, 964, 971, 967, 959, 946], [948, 949, 943, 930, 930, 951, 956, 955, 943]], [[389, 389, 389, 389, 387, 385, 381, 379, 375], [965, 973, 975, 974, 972, 967, 962, 953, 945], [965, 973, 975, 973, 970, 965, 959, 950, 940], [965, 973, 972, 964, 955, 950, 947, 940, 933]]],
  gtd: [[[385, 377, 371, 365, 363, 365, 369, 377, 385], [1020, 1023, 1026, 1028, 1030, 1031, 1030, 1026, 1016], [1017, 1021, 1024, 1026, 1027, 1030, 1029, 1025, 1015], [1002, 1005, 1004, 1000, 995, 1016, 1021, 1016, 1005]], [[387, 379, 369, 363, 361, 363, 371, 379, 387], [1012, 1025, 1033, 1037, 1038, 1037, 1033, 1025, 1011], [1012, 1025, 1032, 1036, 1037, 1035, 1030, 1022, 1008], [999, 1011, 1018, 1018, 1012, 1017, 1016, 1010, 998]]],
};
const LOCK = Object.fromEntries(SPECS.map(s => [s.id, s.steerLock])), DROP = .035; // `lowered` lets the body down by this much (cars.js)
const TWENTY = Math.PI / 9, ROUND = Array.from({ length: 17 }, (_, k) => [Math.sin((k - 8) * TWENTY / 2), Math.cos((k - 8) * TWENTY / 2)]); // every 10 degrees round the top of a wheel, from 80 ahead to 80 behind
const AHEAD = [-40, -30, -20, -10, 0, 10, 20, 30, 40].map(a => Math.cos(a * Math.PI / 180));

// The next two tables are written by `node tools/rims/fit.mjs --write` from the forged parts in src/rims, and test/wheelFit.test.js holds them against the metal.
// How thick the spokes of a style are behind its face, in mm, at each centimetre from the hub (r = .07) to the edge, and a straight line in between, never thinner than the metal. Styles that are alike share a row; `any` is good for all.
const THICK = {
  any: [55.1, 55.2, 55.2, 54.3, 52.5, 50.3, 48.6, 47.9, 47.3, 46.7, 46.2, 45.8, 45.5, 45.2, 45.2, 45.2, 45.2, 45.2],
  'apex-fork': [49.2, 49.2, 49.1, 48.3, 46.5, 44.5, 42.3, 40.2, 37.9, 35.8, 34.3, 32.8, 31.6, 30.7, 30.4, 30.4, 30.4, 30.4],
  blade: [51.2, 51.2, 51, 49.9, 48.1, 46.2, 44.1, 41.6, 39.2, 36.9, 35, 33.5, 32.5, 31.6, 31.5, 31.5, 31.5, 31.5],
  'double-five': [33.2, 33.5, 33.5, 32.8, 31.5, 29.9, 28.3, 26.6, 24.9, 23.3, 21.9, 20.7, 19.8, 19.3, 19.2, 18.4, 0.3, 0.3],
  'aero-five': [39.2, 40.6, 40.8, 40.6, 39.4, 38, 36.6, 35.1, 33.6, 32.3, 31, 29.9, 29.2, 28.8, 28.7, 28.7, 28.7, 28.7],
  meridian: [54.4, 55.2, 55.2, 54.3, 52.5, 50.3, 48.1, 45.8, 43.6, 41.6, 39.8, 38.4, 37.5, 36.7, 36.4, 36.4, 36.4, 36.4],
  beadlock: [30.3, 50.3, 50.4, 50.3, 49.8, 49.2, 48.6, 47.9, 47.3, 46.7, 46.2, 45.8, 45.5, 45.2, 45.2, 45.2, 45.2, 45.2],
  dial: [30.4, 0.4, 3, 3, 0.4, 1.1, 35, 35, 34.1, 33.2, 32.3, 31.6, 31.1, 30.7, 6.1, 0.7, 0.3, 0.3],
  filigree: [30.4, 39.2, 39.2, 38.4, 37.1, 35.7, 34.1, 32.4, 30.5, 29.1, 27.7, 26.5, 25.5, 24.9, 24.9, 25, 24.9, 24.9],
  honeycomb: [30.3, 0.4, 33.6, 33.5, 32.9, 32.2, 31.4, 30.6, 29.5, 28.8, 28.2, 27.5, 27.1, 26.9, 26.8, 26.8, 26.8, 26.8],
  razor: [48.7, 51.1, 51.4, 51, 49.2, 47.1, 45, 42.7, 40.5, 38.5, 36.6, 35.1, 34.1, 33.3, 33.3, 33.4, 33.4, 33.4],
  'star-three': [33.3, 34.4, 34.6, 34.3, 32.9, 31.4, 29.7, 28, 26.4, 24.8, 23.4, 22.2, 21.3, 20.8, 20.7, 18.4, 0.3, 0.3],
  terrace: [35.2, 35.4, 35.4, 34.7, 33.3, 31.8, 30.2, 28.5, 26.7, 25.1, 23.7, 22.6, 21.7, 0.3, 0.4, 18.4, 0.3, 0.3],
  'track-six': [55.1, 55.1, 54.4, 52.7, 50.7, 48.3, 45.9, 43.3, 40.8, 38.5, 36.3, 34.6, 33.4, 32.5, 32.4, 32.4, 32.4, 32.4],
  turbofan: [4.9, 0.4, 0.4, 21.4, 21.7, 22.5, 23.4, 23.8, 23.8, 23.6, 23.3, 23, 22.8, 22.4, 21.1, 19.6, 18.5, 18.4],
};
// The styles of src/rims: how its face curves (p, from r0 to r1), the deepest it still looks right, and its spokes; how far it lies inside the flange when that is not 12 mm; and whether it is bolted together from several pieces.
const S = (p, deep, thick, o) => ({ p, deep, thick, r0: .071, r1: .243, inset: .012, multi: false, ...o });
const STYLES = {
  'aero-five': S(1.45, .085, 'aero-five'),
  'apex-fork': S(1.9, .1, 'apex-fork'),
  atlas: S(1.7, .109, 'apex-fork'),
  beadlock: S(1.3, .06, 'beadlock'),
  blade: S(1.7, .109, 'blade'),
  cascade: S(1.7, .109, 'apex-fork'),
  crosswind: S(1.8, .103, 'apex-fork'),
  cyclone: S(1.7, .109, 'apex-fork'),
  dial: S(1.5, .076, 'dial', { inset: .022 }),
  'double-five': S(1.7, .06, 'double-five', { r1: .212, inset: .046, multi: true }),
  'duo-ten': S(1.7, .109, 'apex-fork'),
  endurance: S(1.5, .114, 'apex-fork', { r0: .066 }),
  esses: S(1.8, .103, 'apex-fork'),
  'fan-three': S(1.7, .06, 'double-five', { r1: .212, inset: .046, multi: true }),
  fang: S(1.9, .098, 'apex-fork'),
  filigree: S(1.8, .103, 'filigree'),
  'grid-twenty': S(1.7, .109, 'apex-fork'),
  hairpin: S(1.8, .103, 'apex-fork'),
  halo: S(1.7, .109, 'apex-fork'),
  honeycomb: S(1.7, .095, 'honeycomb'),
  impeller: S(1.6, .095, 'blade'),
  kerb: S(1.7, .109, 'apex-fork'),
  lace: S(1.7, .06, 'double-five', { r1: .212, inset: .046, multi: true }),
  lattice: S(1.7, .109, 'apex-fork'),
  meridian: S(1.8, .103, 'meridian'),
  monarch: S(1.7, .109, 'blade'),
  needle: S(1.9, .1, 'apex-fork'),
  paddock: S(1.7, .109, 'apex-fork'),
  petal: S(1.4, .084, 'aero-five'),
  'pit-lane': S(1.8, .103, 'apex-fork'),
  razor: S(1.7, .109, 'razor'),
  snowflake: S(1.7, .109, 'apex-fork'),
  'split-seven': S(1.7, .06, 'double-five', { r1: .212, inset: .046, multi: true }),
  sprint: S(1.7, .112, 'blade', { r0: .066 }),
  'star-three': S(1.7, .06, 'star-three', { r1: .212, inset: .046, multi: true }),
  strada: S(1.7, .106, 'blade'),
  talon: S(1.7, .109, 'apex-fork'),
  terrace: S(1.7, .064, 'terrace', { r1: .212, inset: .046, multi: true }),
  'track-six': S(1.7, .112, 'track-six', { r0: .066 }),
  trident: S(1.7, .109, 'apex-fork'),
  turbofan: S(1, .045, 'turbofan', { r0: .066 }),
  'twin-five': S(1.4, .114, 'apex-fork'),
  undertow: S(2.1, .108, 'meridian', { inset: .02 }),
  vanta: S(1.5, .114, 'apex-fork'),
  vortex: S(1.7, .109, 'apex-fork'),
};
const ANY = S(1.7, .109, 'any'), has = Object.hasOwn, clamp = (x, a, b) => Math.max(a, Math.min(b, x)), mix = (a, b, t) => a + (b - a) * t, tidy = (x, step) => Math.round(Math.round(x / step) * step * 1000) / 1000 + 0;
const styleOf = id => typeof id === 'string' && has(STYLES, id) ? STYLES[id] : ANY;

// The kit's brake at its own size: where its front lies at each radius, from the middle of the disc. First the bolts of the hat, then the caliper; the rear one is slimmer. A bigger brake is only wider, not deeper.
const HAT = [[.106, .0262], [.116, .0262], [.1245, .0262]], BRAKE = [[.1325, .0416], [.135, .0444], [.138, .0464], [.147, .0514], [.155, .0545], [.162, .0557], [.1635, .0567], [.176, .0567], [.1775, .0558], [.185, .0539], [.190, .0515], [.195, .0481], [.205, .0409], [.2148, .0343]], AIR = .004, SLIM = .004, OUTER = .2148;
const SEAT = .254, BORE = .07, EDGE = .2625, FLANGE = .0118, LIP = .0075; // as in rimShape.js
const seat = size => size * IN / 2, grow = size => (seat(size) + EDGE - SEAT - BORE) / (EDGE - BORE), barrel = size => BORE + (.224 - BORE) * grow(size); // the barrel's narrowest place
const section = (width, stretch) => width * IN + mix(.033, -.004, stretch), brakeOf = (e, size) => Math.min(e.big, (barrel(size) - AIR) / OUTER);
const thinnest = .024, tallest = e => Math.min(RIM_LIMITS.size.max, Math.floor((e.R - thinnest - FLANGE) / (IN / 2) + 1e-9)), smallest = e => Math.min(17, e.size);

// What a car's end is like with its parts: where the middle of the rim sits before any spacing, the arch, and how far in a tyre may reach. Some of these models have their inner fender where the stock tyre is: then a real one's room is allowed.
function place(id, i, mods) {
  const e = CARS[id][i], half = section(e.width, 0) / 2, was = e.out[0] - half, x = e.out[mods?.wide === true ? 1 : 0] - half, flare = Number(mods?.flare?.[i]), more = Number.isFinite(flare) ? clamp(flare, 0, .15) : 0;
  return { e: more && mods?.room > 0 && e.fore ? { ...e, fore: e.fore + clamp(mods.room, 0, .04) } : e, i, id, x, more, down: mods?.lowered === true ? DROP : 0, lip: more ? e.lip.map(v => v + more) : e.lip, gap: e.gap - (mods?.lowered === true ? DROP : 0), room: was - half - clamp(was - half - e.wall - .012, .025, .09) };
}

// The outline of the tyre and the rim's flange, as [radius, half width].
const outline = (e, s) => { const b = section(s.width, s.stretch) / 2, f = seat(s.size) + FLANGE; return [[f, s.width * IN / 2 + LIP], [(f + e.R) / 2, b], [e.R - .012, b - mix(.006, .014, s.stretch)]]; };
// How far the outside stands past the arch, and how much room is left inside, both with the rim's middle at x. A leaning wheel turns about its hub: the top goes in, the bottom out.
function reach(p, s, x = p.x + s.spacing / 1000) {
  const a = s.camber * Math.PI / 180, C = Math.cos(a), N = Math.sin(a); let poke = -9, inner = 9;
  for (const [r, z] of outline(p.e, s)) { for (let k = 0; k < 9; k++) poke = Math.max(poke, x + z * C + r * AHEAD[k] * N - p.lip[k]); inner = Math.min(inner, x - z * C + r * N - p.room); }
  return { poke, inner };
}

const FOLD = .012; // the edge of an arch is folded inwards by about a centimetre
// Whether the rim itself comes up past the edge of the arch, and if so how far its outer edge then stands out of the bodywork there (above 0: it would cut through the paint). -9: it stays below the edge. `down`: how much lower the body sits than the factory has it.
function metal(p, s, x, down = p.down) {
  const a = s.camber * Math.PI / 180, C = Math.cos(a), N = Math.sin(a), f = seat(s.size) + FLANGE, z = s.width * IN / 2 + LIP, [edge, ...skin] = SKIN[p.id][p.i]; let out = -9;
  for (let k = 0; k < 17; k++) {
    const [across, up] = ROUND[k], y = f * up * C - z * N + down, b = f * across, r = Math.hypot(y, b) * 1000, q = clamp(Math.atan2(b, y) / TWENTY + 4, 0, 7.999), n = Math.floor(q), at = l => l[n] + (l[n + 1] - l[n]) * (q - n), over = r - at(edge); if (over < -5) continue;
    const i = over < 36 ? 0 : 1, t = Math.max(0, (over - (i ? 36 : 8)) / 28); out = Math.max(out, x + z * C + f * up * N - p.more - mix(at(skin[i]), at(skin[i + 1]), t) / 1000 + FOLD);
  }
  return out;
}

// How deep the face can go in front of the brake. Gives the air left at each radius if the face were flat (`free`) and how much of the depth is felt there (`w`).
function behind(p, s, style, x) {
  const k = brakeOf(p.e, s.size), g = grow(s.size), face = s.width * IN / 2 + LIP - (style.multi ? .028 : style.inset), thick = THICK[style.thick], out = [];
  const at = (rho, front, air) => { const r = rho <= BORE ? rho : BORE + (rho - BORE) / g, t = clamp((r - style.r0) / (style.r1 - style.r0), 0, 1), q = clamp((r - .07) * 100, 0, 16.999), n = Math.floor(q); out.push({ w: (1 - t) ** style.p, need: mix(thick[n], thick[n + 1], q - n) / 1000 + front + air }); };
  at(BORE, .012, 0); for (const [r, z] of HAT) at(r * k, z, AIR + .0005); for (const [r, z] of BRAKE) at(r * k, p.i ? z - SLIM : z, AIR + .0005);
  const own = p.e.disc - x; return { k, face, out, own, in: own - p.e.back }; // own: the disc's place, in: the furthest it may be moved in
}
const shallow = style => style.multi ? .030 : .006, deepest = style => style.multi ? .110 : style.deep;
const roomFor = b => { let d = 9; for (const { w, need } of b.out) { const free = b.face - b.in - need; d = Math.min(d, w > 1e-6 ? free / w : free < 0 ? -9 : 9); } return d; };
// For a bolted rim the depth is fixed and the lip in front of the centre takes the room.
const lipRoom = b => { let d = 9; for (const { w, need } of b.out) d = Math.min(d, b.face + .028 - b.in - need - .030 * w); return d; };

// The spacings that fit with the other settings, and what sets each end of the range.
const TOUCH = { arch: 'The tire would stick out too far', rim: 'The rim would touch the arch', road: 'The rim would touch the road', inner: 'The tire would touch the inner fender', brake: 'The spokes would touch the brake', wall: 'The sidewall would get too thin' };
function spacings(p, s, style) {
  const lean = Math.abs(s.camber) * Math.PI / 180; if (p.e.R - (seat(s.size) + FLANGE) * Math.cos(lean) - (s.width * IN / 2 + LIP) * Math.sin(lean) < .008) return { lo: 99, hi: -99, whyLo: 'road', whyHi: 'road' }; // the lower edge of a rim that leans a lot
  const { poke, inner } = reach(p, s, p.x), b = behind(p, s, style, p.x); let brake = -9; for (const { w, need } of b.out) brake = Math.max(brake, style.multi ? need + b.in + .030 * w + .028 - (b.face + .028) : need + b.in + shallow(style) * w - b.face);
  const cut = -metal(p, s, p.x), low = Math.max(-inner, brake) * 1000, high = Math.min(SHOW - poke, cut) * 1000, { min, max } = RIM_LIMITS.spacing;
  return { lo: Math.max(min, Math.ceil(low - 1e-6)) + 0, hi: Math.min(max, Math.floor(high + 1e-6)) + 0, whyLo: low > min ? -inner > brake ? 'inner' : 'brake' : null, whyHi: high < max ? cut < SHOW - poke ? 'rim' : 'arch' : null };
}
// What is wrong with these settings, or null.
function wrong(p, s, style) { if (s.size > tallest(p.e)) return 'wall'; const q = spacings(p, s, style); return s.spacing < q.lo ? q.whyLo ?? 'inner' : s.spacing > q.hi ? q.whyHi ?? (q.whyLo || 'arch') : null; }

const own = e => ({ size: e.size, width: e.width, concave: .7, spacing: 0, camber: e.lean, tire: 'street', stretch: 0 });
// The settings of one end that can be built, as close as possible to those asked for. What already fits comes back as it was.
function fitEnd(p, asked, style) {
  const e = p.e, stock = own(e), raw = asked !== null && typeof asked === 'object' ? asked : {}, get = k => typeof raw[k] === 'number' && Number.isFinite(raw[k]) ? raw[k] : stock[k], s = {};
  for (const k in STEPS) s[k] = tidy(clamp(get(k), RIM_LIMITS[k].min, RIM_LIMITS[k].max), STEPS[k]); s.size = clamp(s.size, smallest(e), tallest(e)); s.tire = TIRES.some(t => t.id === raw.tire) ? raw.tire : 'street';
  let q = spacings(p, s, style);
  if (q.lo > q.hi) { // no spacing helps: lean it as little more or less as will do, and only then change the width
    const C = RIM_LIMITS.camber, W = RIM_LIMITS.width, lean = s.camber, wide = s.width; let ok = false;
    for (let w = 0; w <= (W.max - W.min) / W.step && !ok; w++) for (const width of w ? [wide - w * W.step, wide + w * W.step] : [wide]) { if (ok || width < W.min || width > W.max) continue; s.width = width;
      for (let c = 0; c <= 140 && !ok; c++) for (const camber of c ? [lean + c * .1, lean - c * .1] : [lean]) { if (camber > C.max + .01 || camber < C.min - .01) continue; s.camber = tidy(camber, .1); q = spacings(p, s, style); if (q.lo <= q.hi) { ok = true; break; } } }
    if (!ok) { Object.assign(s, stock, { concave: s.concave, tire: s.tire }); q = spacings(p, s, style); } // never so far: the car's own always fits
  }
  s.spacing = clamp(s.spacing, q.lo, q.hi) + 0; return { size: s.size, width: s.width, concave: s.concave, spacing: s.spacing, camber: s.camber, tire: s.tire, stretch: s.stretch };
}

const color = v => Number.isInteger(v) && v >= 0 && v <= 0xffffff ? v : typeof v === 'string' && (/^#[0-9a-f]{6}$/i.test(v) || /^[a-z][a-z0-9]*(-[a-z0-9]+)*$/i.test(v) && v.length < 25 && !(v in {})) ? v : null; // a finish's name or a colour
const known = id => typeof id === 'string' && has(CARS, id), at = which => which === 'rear' ? 1 : 0;

// The car's own ends in the terms of the settings.
export function stockEnds(carId) { return known(carId) ? { front: own(CARS[carId][0]), rear: own(CARS[carId][1]) } : null; }
// Only what can be built, whoever it came from: old settings or a friend's computer. null stays null: the car as it came.
// `mods`, here and below, may hold what the player fitted: { wide, lowered } as in cars.js, and flare: [front, rear], metres that a kit adds to the arches.
const letters = v => v === 'off' || Number.isInteger(v) && v >= 0 && v <= 0xffffff ? v : null; // painted letters on the tyres: a colour, 'off' for plain black, null for what the tyre comes with
export function cleanRims(carId, rims, mods) {
  if (!known(carId) || rims === null || typeof rims !== 'object' || Array.isArray(rims)) return null; const id = typeof rims.style === 'string' && has(STYLES, rims.style) ? rims.style : null, style = styleOf(id);
  return { style: id, face: color(rims.face), barrel: color(rims.barrel), lip: color(rims.lip), caliper: color(rims.caliper), bolts: color(rims.bolts), letters: letters(rims.letters), front: fitEnd(place(carId, 0, mods), rims.front, style), rear: fitEnd(place(carId, 1, mods), rims.rear, style) };
}
const only = (carId, rims, i, mods) => { const o = rims !== null && typeof rims === 'object' ? rims : {}, style = styleOf(o.style), p = place(carId, i, mods); return { p, style, s: fitEnd(p, o[i ? 'rear' : 'front'], style) }; };

// Where a steered front tyre first meets the wheel well, and how much air it has at full lock (below 0: it rubs). Where the model's own tyre already goes through the well, that much is allowed.
function steering(p, s, x) {
  const { hub, wall, fore, R } = p.e, lock = LOCK[p.id], r = R - .012, sweep = (o, b, a) => [hub + (o - b) * Math.cos(a) - r * Math.sin(a), r * Math.cos(a) + (o + b) * Math.sin(a)], b0 = section(p.e.width, 0) / 2 - .006, [i0, f0] = sweep(p.e.out[0] - b0 - .006 - hub, b0, lock), wi = Math.min(wall, i0 - .004), wf = Math.max(fore, f0 + .004), b = section(s.width, s.stretch) / 2 - mix(.006, .014, s.stretch);
  const air = a => { const [i, f] = sweep(x - hub, b, a); return Math.min(i - wi, wf - f); }; let free = lock; if (air(lock) < 0) for (free = 0; free < lock && air(free) >= 0; ) free += .01; return { air: air(lock), free: Math.min(free, lock) };
}

// Everything the rim kit and the handling need to know about one corner. Settings that cannot be built are first brought to the nearest that can.
// x: the middle of the rim from the middle of the car. lip, face, hub: planes of the outer flange, of the outer end of the spokes and of the front of the hub. brake.z: the middle of the disc; brake.scale: how much its radius shrinks or grows.
// well: what rimKit.js needs to put the tyre behind the fender: how far out that stands 8 and 64 mm above the edge of the opening, and a kit's own opening (how much higher, radius; 0: the car's own).
// clear: air to the arch (sideways), to the inner fender, to the brake, and at full lock (front only). poke: how far the tyre stands past the arch. gap: air above the tyre at rest. drop: how far the body can still come down before its arch would meet the metal of the rim (looked for up to .07). lock: how far the wheel can be steered before it rubs.
export function corner(carId, rims, which, mods) {
  if (!known(carId)) return null; const { p, style, s } = only(carId, rims, at(which), mods), { e } = p, x = p.x + s.spacing / 1000, rimR = seat(s.size), lip = s.width * IN / 2 + LIP, b = behind(p, s, style, x), { poke, inner } = reach(p, s);
  let depth, inset = style.inset; if (style.multi) { const max = clamp(lipRoom(b), .028, .110); depth = mix(.014, .030, s.concave); inset = mix(.028, max, s.concave); } else depth = mix(shallow(style), Math.max(shallow(style), Math.min(deepest(style), roomFor(b))), s.concave);
  const face = lip - inset; let z = b.own, air = 9; for (const { w, need } of b.out) z = Math.min(z, face - depth * w - need); z = Math.max(z, b.in); b.out.forEach(({ w, need }, i) => { if (i) air = Math.min(air, face - depth * w - need - z + AIR); });
  let drop = 0; while (drop < .07 && metal(p, s, x, p.down + drop + .002) <= FOLD - .001) drop += .002; // low cars do rest the fold on a rim now and then, but never the paint
  const turn = p.i ? null : steering(p, s, x), wall = e.R - rimR, notes = [], mm = v => Math.round(Math.abs(v) * 1000), say = t => notes.push(t), end = p.i ? 'rear' : 'front';
  if (mm(poke) && poke > 0) say(`Show stance: the ${end} tires sit ${mm(poke)} mm outside the arches`); else if (poke > -.006) say(`The ${end} tires sit flush with the arches`); else if (poke < -.03) say(`The ${end} tires sit ${mm(poke)} mm inside the arches`);
  if (turn && turn.air < -.006) say('The front tires rub at full lock'); if (wall - FLANGE < .034) say('Very thin sidewall: a harsh ride and easy to damage a rim'); if (s.tire === 'drag' && wall < .09) say('Drag tires work best with a taller sidewall');
  if (b.k < e.big - .02) say('Smaller brakes, to fit inside these rims'); if (s.concave > .5 && (style.multi ? lipRoom(b) < .110 : roomFor(b) < style.deep * .9)) say(style.multi ? 'The brake sets how deep the lip can be' : 'The brake sets how deep the face can go'); if (s.stretch >= .7) say('Stretched tires grip less and lose air more easily'); if (s.camber <= -6) say('This much camber wears the inside of the tire');
  const [, near, , far] = SKIN[p.id][p.i], least = l => Math.min(...l.slice(1, 8)) / 1000 - .010, open = mods?.arch?.[p.i]; // a kit's flare has come back to the car's own body 64 mm above its edge
  return { R: e.R, tireWidth: section(s.width, s.stretch), tireWall: wall, well: [least(near) + p.more, least(far) + (p.more ? .012 : 0), open ? open[0] : 0, open ? open[1] : 0], rimR, size: s.size, rimWidth: s.width * IN, rimScale: rimR / SEAT, lip, face, depth, hub: face - depth, x, camber: s.camber * Math.PI / 180, brake: { scale: b.k, z }, clear: { arch: -poke, inner, brake: Math.min(air, barrel(s.size) - OUTER * b.k), ...(turn && { steer: turn.air }) }, poke, gap: p.gap, drop: Math.min(.07, drop), ...(turn && { lock: turn.free }), notes };
}

// For each slider of one end: how far it goes while the others stay where they are, and what stops it (whyMin, whyMax; `why` is the one to show).
export function limits(carId, rims, which, mods) {
  if (!known(carId)) return null; const { p, style, s } = only(carId, rims, at(which), mods), out = {}, give = (min, max, a, b) => { const o = { min, max }, x = a && TOUCH[a], y = b && TOUCH[b]; if (x) o.whyMin = x; if (y) o.whyMax = y; if (x || y) o.why = y || x; return o; };
  const walk = (k, min, max) => { const go = (dir, stop) => { let v = s[k], why = null; for (;;) { const next = tidy(v + dir * STEPS[k], STEPS[k]); if (dir * (next - stop) > 1e-9) return [v, why]; why = wrong(p, { ...s, [k]: next }, style); if (why) return [v, why]; v = next; } }, [lo, a] = go(-1, min), [hi, b] = go(1, max); return give(lo, hi, a, b); }, R = RIM_LIMITS;
  out.size = walk('size', smallest(p.e), tallest(p.e)); if (!out.size.whyMax && out.size.max < R.size.max) out.size.why = out.size.whyMax = TOUCH.wall;
  out.width = walk('width', R.width.min, R.width.max); const q = spacings(p, s, style); out.spacing = give(q.lo, q.hi, q.whyLo, q.whyHi); out.camber = walk('camber', R.camber.min, R.camber.max); out.stretch = walk('stretch', 0, 1);
  const b = behind(p, s, style, p.x + s.spacing / 1000), held = style.multi ? lipRoom(b) < .110 : roomFor(b) < deepest(style); out.concave = { min: 0, max: 1, ...(held && { why: style.multi ? 'The brake sets how deep the lip can be' : 'The brake sets how deep the face can go' }) }; return out;
}
