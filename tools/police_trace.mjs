// One police car alone on a road, step by step, to check the same driver written in another language: node tools/police_trace.mjs map level point seconds
import { CARS, fit, STOCK } from '../src/cars.js';
import { Driver } from '../src/police/driver.js';
import { LEVELS } from '../src/police/levels.js';
import { Roads } from '../src/police/roads.js';
import { DEFAULT_TUNE, Vehicle } from '../src/vehicle.js';
import { map, random } from '../test/police/run.js';

const [where = 'highway', level = 'hard', point = '900', seconds = '20'] = process.argv.slice(2), world = map(where), car = new Vehicle(fit(CARS.find(c => c.id === 'gtd'), STOCK), world, { ...DEFAULT_TUNE }), d = new Driver(car, new Roads(world), LEVELS[level], random(1)); d.goal.choose = () => 0;
car.launch(world.spawn(+point, world.lanes(+point).at(-1)), 18); const r = x => +x.toFixed(4);
for (let n = 0; n < +seconds * 240; n++) { if (n % 4 === 0) { const s = d.drive(1 / 60, []); console.log(JSON.stringify({ t: r(n / 240), steer: r(s.steer), throttle: r(s.throttle), brake: r(s.brake), hand: s.handbrake, x: r(car.pos.x), z: r(car.pos.z), v: r(car.vel.length()), want: r(d.want ?? 0), r: r(d.on.r) })); } car.step(d.state); }
