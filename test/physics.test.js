import test from 'node:test';
import assert from 'node:assert/strict';
import { CARS as BASE, DEFAULT_MODS, fit, horsepower, STOCK } from '../src/cars.js';
import { Vehicle, STEP } from '../src/vehicle.js';
import { World } from '../src/world.js';

const full = { engine: 2, exhaust: true, wing: true, wide: true, lowered: true, wheels: true };
const CARS = BASE.flatMap(c => [{ ...fit(c, STOCK), name: c.name + ' standard' }, { ...fit(c, full), name: c.name + ' modified' }]);
const MPH = 2.23694, idle = { steer: 0, throttle: 0, brake: 0, handbrake: false };
// Endless flat tarmac, so figures do not depend on the track.
const flat = () => ({
  sample: (x, z, o = {}) => Object.assign(o, { h: 0, paved: true }), normal: (x, z, o) => o.set(0, 1, 0),
  rail: (x, z, o) => Object.assign(o, { depth: 0 }), spawn: () => ({ x: 0, z: 0, yaw: 0 }), road: () => ({ lat: Infinity }),
});
const run = (car, sec, input, each) => { for (let t = 0; t < sec; t += STEP) { car.step({ ...idle, ...(typeof input === 'function' ? input(t) : input) }); if (each?.(t)) return t; } return Infinity; };
const deg = r => r * 180 / Math.PI;

for (const spec of CARS) test(spec.name, async t => {
  await t.test('sits still when parked', () => {
    const c = new Vehicle(spec, flat()); run(c, 5, {});
    assert.ok(c.vel.length() < .02, `drifting at ${c.vel.length()}`);
    assert.ok(Math.abs(c.pos.x) + Math.abs(c.pos.z) < .1 && c.up.y > .999);
  });
  await t.test('accelerates, tops out and stops like a fast car', () => {
    const c = new Vehicle(spec, flat());
    const t60 = run(c, 15, { throttle: 1 }, () => c.speed * MPH > 60);
    run(c, 70, { throttle: 1 }); const top = c.speed * MPH, gear = c.gear;
    const b = new Vehicle(spec, flat()); run(b, 30, { throttle: 1 }, () => b.speed * MPH > 70);
    const z = b.pos.z; run(b, 10, { brake: 1 }, () => b.speed < .7);
    const stop = Math.abs(b.pos.z - z) * 3.281;
    t.diagnostic(`0-60 ${t60.toFixed(2)}s, top ${top.toFixed(0)} mph in gear ${gear}, 70-0 ${stop.toFixed(0)} ft, sideways ${c.pos.x.toFixed(2)} m`);
    assert.ok(t60 > 1.6 && t60 < 4.7); assert.ok(top > 165 && top < 290); assert.ok(stop < 180 && stop > 90);
    assert.ok(Math.abs(c.pos.x) < 1);
  });
  await t.test('full steering at speed corners without spinning', () => {
    for (const mph of [40, 80, 130]) {
      const c = new Vehicle(spec, flat()); run(c, 40, { throttle: 1 }, () => c.speed * MPH > mph);
      let max = 0, minUp = 1, yaw = 0;
      run(c, 3, () => ({ steer: 1, throttle: c.speed * MPH < mph ? .6 : 0 }), t => { max = Math.max(max, Math.abs(c.beta)); minUp = Math.min(minUp, c.up.y); yaw = c.ang.y; });
      t.diagnostic(`${mph} mph: ${(Math.abs(yaw) * c.vel.length() / 9.81).toFixed(2)} g, body slip ${deg(max).toFixed(0)} deg, roll ${deg(Math.acos(minUp)).toFixed(1)} deg`);
      assert.ok(yaw < -.1, 'turns right'); assert.ok(deg(max) < 22, `slip ${deg(max)}`); assert.ok(minUp > .97);
    }
  });
  await t.test('handbrake starts a drift that holds and then recovers', () => {
    const c = new Vehicle(spec, flat()); run(c, 40, { throttle: 1 }, () => c.speed * MPH > 55);
    run(c, .7, { steer: 1, handbrake: true, throttle: .3 });
    const angles = []; run(c, 3, { steer: .6, throttle: 1 }, () => { angles.push(deg(Math.abs(c.beta))); });
    const speed = c.speed * MPH;
    const held = angles.filter(a => a > 10).length / angles.length, max = Math.max(...angles);
    run(c, 2.5, { throttle: .3 });
    t.diagnostic(`max ${max.toFixed(0)} deg, sliding ${(held * 100).toFixed(0)}% of 3 s, ${speed.toFixed(0)} mph, after release ${deg(Math.abs(c.beta)).toFixed(1)} deg`);
    assert.ok(max > 15 && max < 75); assert.ok(held > .5); assert.ok(deg(Math.abs(c.beta)) < 6); assert.ok(c.speed > 5);
  });
  await t.test('a drift goes to the angle asked for and stays there, and the gas does not end it', () => {
    const slide = (steer, throttle) => { const c = new Vehicle(spec, flat()); c.launch({ x: 0, z: 0, yaw: 0 }, 60 / MPH); run(c, .6, { steer: 1, handbrake: true, throttle: .5 }); const a = []; run(c, 4, { steer, throttle }, at => { if (at > 2.5) a.push(-deg(c.beta)); }); return [Math.min(...a), Math.max(...a)]; };
    const [full, most, little, eased] = [slide(1, 1), slide(.6, 1), slide(.3, 1), slide(.6, .6)]; t.diagnostic(`full lock ${full[0].toFixed(0)}, 60% ${most[0].toFixed(0)}, 30% ${little[0].toFixed(0)}, on less gas ${eased[0].toFixed(0)} deg`);
    for (const [lo, hi] of [full, most, little, eased]) assert.ok(hi - lo < 5 && lo > 15 && hi < 50, `${lo} to ${hi}`); assert.ok(full[0] > most[0] + 4 && most[0] > little[0] + 3);
    const s = new Vehicle(spec, flat()); s.launch({ x: 0, z: 0, yaw: 0 }, 60 / MPH); run(s, .6, { steer: 1, handbrake: true, throttle: .5 }); run(s, 1.2, { steer: .7, throttle: 1 }); let far = 0; run(s, 3, { steer: -.8, throttle: 1 }, () => { far = Math.max(far, deg(s.beta)); }); assert.ok(far > 25 && far < 46, `across to ${far}`);
  });
  await t.test('a flick starts a drift, a quick lane change does not', () => {
    const go = lift => { const c = new Vehicle(spec, flat()); c.launch({ x: 0, z: 0, yaw: 0 }, 70 / MPH); run(c, .45, { steer: -1, throttle: .6 }); run(c, .35, { steer: 1, throttle: lift ? 0 : .6 }); let far = 0; run(c, 1.5, { steer: lift ? 1 : 0, throttle: lift ? 1 : .6 }, () => { far = Math.max(far, Math.abs(deg(c.beta))); }); return far; };
    assert.ok(go(true) > 25, `flick ${go(true)}`); assert.ok(go(false) < 16, `lane change ${go(false)}`);
    const c = new Vehicle(spec, flat()); c.launch({ x: 0, z: 0, yaw: 0 }, 70 / MPH); for (let k = 0; k < 6; k++) { const s = k % 2 ? .8 : -.8; run(c, .3, { steer: s, throttle: .9 }); run(c, .15, { steer: s }); run(c, .3, { steer: -s }); run(c, .2, { steer: -s, throttle: 1 }); assert.ok(!c.thrown, 'swerving through traffic is no flick'); }
  });
  await t.test('a slide that ends against the barrier straightens out along it instead of grinding to a stop', () => {
    const w = new World(), c = new Vehicle(spec, w); c.launch(w.spawn(400, 6.8), 65 / MPH); run(c, .5, { steer: 1, handbrake: true, throttle: .5 }); run(c, 6, { steer: .6, throttle: 1 });
    t.diagnostic(`${(c.vel.length() * MPH).toFixed(0)} mph at ${deg(c.beta).toFixed(0)} deg`); assert.ok(c.vel.length() * MPH > 40 && Math.abs(deg(c.beta)) < 12, `${c.vel.length() * MPH} mph at ${deg(c.beta)} deg`);
  });
  await t.test('brake becomes reverse, and manual gears work', () => {
    const c = new Vehicle(spec, flat()); run(c, 3, { brake: 1 });
    assert.ok(c.speed < -3 && c.gear === -1);
    const m = new Vehicle(spec, flat()); m.manual = true; run(m, 6, { throttle: 1 });
    assert.equal(m.gear, 1); assert.ok(m.wheelRpm() < spec.redline * 1.05);
    m.shiftBy(1); assert.equal(m.gear, 2);
  });
  await t.test('stays between the barriers', () => {
    const w = new World();
    for (const steer of [.5, -.5]) for (const lane of [6.8, -6.8]) {
      const c = new Vehicle(spec, w); c.place(w.spawn(400, lane));
      run(c, 10, { throttle: 1, steer }, () => { const at = w.road(c.pos.x, c.pos.z).lat * Math.sign(lane); assert.ok(at > .3 && at < 15.6, `through the barrier: ${at}`); });
      assert.ok(c.up.y > .8);
    }
  });
});

// A simple driver follows the road. Four of them share the loop, so together they prove all of it is drivable.
for (const part of [0, 1, 2, 3]) test(`drives quarter ${part + 1} of the loop`, t => {
  const w = new World(), c = new Vehicle(CARS[0], w), from = part * w.n / 4, goal = w.n / 4 + 20, lane = part % 2 ? -6.8 : 6.8, way = Math.sign(lane); let worst = 0, gone = 0, last = from;
  c.place(w.spawn(from, lane));
  const time = run(c, 400, () => {
    const q = w.road(c.pos.x, c.pos.z), i = w.at(q.i + way * 14), a = w.pts[i], d = w.dir[i];
    const dx = a.x - d.z * lane - c.pos.x, dz = a.z + d.x * lane - c.pos.z;
    return { steer: Math.max(-1, Math.min(1, Math.atan2(dx * c.right.x + dz * c.right.z, dx * c.fwd.x + dz * c.fwd.z) * 4)), throttle: c.speed < 55 ? .8 : 0 };
  }, () => { const q = w.road(c.pos.x, c.pos.z); let step = q.i - last; if (step > w.n / 2) step -= w.n; if (step < -w.n / 2) step += w.n; gone += step * way; last = q.i; worst = Math.max(worst, Math.abs(q.lat - lane)); return gone > goal; });
  t.diagnostic(`${(goal * 4 / 1609).toFixed(1)} miles in ${time.toFixed(0)} s, at most ${worst.toFixed(1)} m from the middle of the lane`);
  assert.ok(time < 400); assert.ok(worst < 1.7); assert.ok(c.up.y > .95);
});

test('the highway is one smooth loop of about half an hour', t => {
  const w = new World(); let radius = Infinity, grade = 0;
  for (let i = 0; i < w.n; i++) { const a = w.dir[i], b = w.dir[w.at(i + 5)]; radius = Math.min(radius, 20 / Math.max(1e-9, Math.abs(a.x * b.z - a.z * b.x))); grade = Math.max(grade, Math.abs(w.pts[i].y - w.pts[w.at(i + 1)].y) / 4); }
  t.diagnostic(`${(w.length / 1609).toFixed(1)} miles, tightest bend ${radius.toFixed(0)} m, steepest ${(grade * 100).toFixed(1)}%, ${w.tunnels.length} tunnels`);
  assert.ok(w.length / 1609 > 28 && w.length / 1609 < 36); assert.ok(radius > 800); assert.ok(grade < .055); assert.ok(w.tunnels.length >= 5);
  for (const { from, to } of w.tunnels) { const p = w.pts[w.at((from + to) >> 1)]; assert.equal(w.covered(p.x + .1, p.z), 1); }
  assert.equal(w.covered(w.pts[0].x, w.pts[0].z), 0);
});

test('parts change how each car drives', t => {
  const corner = (c, realism = .5) => { const v = new Vehicle(c, flat()); v.tune.realism = realism; run(v, 40, { throttle: 1 }, () => v.speed * MPH > 80); let g = 0, roll = 0, n = 0; run(v, 5, () => ({ steer: 1, throttle: v.speed * MPH < 80 ? .6 : 0 }), t => { if (t > 3) { n++; g += (Math.abs(v.ang.y) * v.vel.length() / 9.81 - g) / n; } // steady grip, not the turn-in spike
    roll = Math.max(roll, Math.acos(v.up.y)); }); return { g, roll }; };
  const quick = c => { const v = new Vehicle(c, flat()); return run(v, 30, { throttle: 1 }, () => v.speed * MPH > 120); };
  for (const base of BASE) {
    const stock = fit(base, STOCK), built = fit(base, full), a = corner(stock), b = corner(built);
    t.diagnostic(`${base.id}: ${horsepower(stock)} to ${horsepower(built)} hp, 0-120 ${quick(stock).toFixed(1)} to ${quick(built).toFixed(1)} s, ${a.g.toFixed(2)} to ${b.g.toFixed(2)} g, roll ${deg(a.roll).toFixed(1)} to ${deg(b.roll).toFixed(1)} deg`);
    assert.ok(quick(built) < quick(stock)); assert.ok(b.g > a.g); assert.ok(b.roll < a.roll);
    assert.ok(corner(stock, 0).g > corner(stock, 1).g, 'realism lowers grip');
    for (const id of ['exhaust', 'wing', 'wide', 'lowered', 'wheels']) assert.notDeepEqual({ ...fit(base, { ...STOCK, [id]: true }), mods: 0 }, { ...stock, mods: 0 });
  }
  assert.ok(DEFAULT_MODS.m4.wing);
});

test('automatic goes straight to the right gear', t => {
  for (const spec of CARS) for (const mph of [30, 45, 60, 75, 90, 110]) {
    const c = new Vehicle(spec, flat()), hold = () => { const v = c.speed * MPH; return { throttle: v < mph ? (c.speed < 1 || v < mph - 5 ? .6 : .22) : 0, brake: v > mph + 4 ? .3 : 0 }; };
    run(c, 25, hold);
    const cruise = c.gear, log = [c.gear]; let shifted = 0, best;
    run(c, 1.2, s => ({ throttle: Math.min(1, s / .15) }), s => { if (c.gear !== log.at(-1)) { log.push(c.gear); shifted ||= s; best ??= c.wheelRpm() / spec.redline; } });
    const downs = log.filter((g, i) => i && g < log[i - 1]).length;
    assert.ok(downs <= 1, `${spec.name} at ${mph}: ${log.join('>')}`);
    if (downs) { assert.ok(shifted < .35, `slow kickdown ${shifted}`); }
    assert.ok(c.gear === 1 || c.wheelRpm(c.gear - 1) > spec.redline * .7, `${spec.name} at ${mph} left too high a gear: ${log.join('>')}`);
    // Lifting off briefly must not cause gear hunting.
    const g = c.gear; run(c, .3, { throttle: 0 }); assert.ok(Math.abs(c.gear - g) <= 1);
    if (mph === 60) t.diagnostic(`${spec.name}: cruising at 60 in gear ${cruise}, floored ${log.join(' to ')} after ${shifted.toFixed(2)} s`);
  }
});

test('automatic works down through the gears when slowing', t => {
  for (const spec of CARS) for (const [name, brake] of [['coasting', 0], ['light braking', .25], ['hard braking', 1]]) {
    const c = new Vehicle(spec, flat()); run(c, 40, { throttle: 1 }, () => c.speed * MPH > 100);
    while (c.speed * MPH < 95) c.step({ steer: 0, throttle: 1, brake: 0, handbrake: false });
    const log = [`${c.gear}`]; let last = c.gear;
    run(c, 120, { throttle: 0, brake }, () => {
      if (c.speed * MPH < 6) return;
      if (c.gear !== last) { assert.equal(c.gear, last - 1, `${spec.name} ${name}: ${last} to ${c.gear}`); last = c.gear; log.push(`${last} at ${(c.speed * MPH).toFixed(0)}`); }
      if (c.speed * MPH > 25 && c.sinceShift > .6) assert.ok(c.wheelRpm() > spec.redline * .24, `${spec.name} ${name} lugging in ${c.gear}`);
      assert.ok(c.wheelRpm() < spec.redline * 1.03);
    });
    if (!spec.mods || spec.name.includes('standard')) t.diagnostic(`${spec.name}, ${name}: ${log.join(', ')} mph`);
  }
});

test('the steering eases in and out, and what is seen keeps up with it', () => {
  const c = new Vehicle(CARS[0], flat()); run(c, 20, { throttle: 1 }, () => c.speed > 15); let was = c.steer, speed = 0, kick = 0;
  const watch = () => { const v = (c.steer - was) / STEP; kick = Math.max(kick, Math.abs(v - speed) / STEP); speed = v; was = c.steer; }; watch(); kick = 0;
  let half = 0; run(c, .5, { steer: 1, throttle: .3 }, t => { watch(); if (!half && c.steer > .15) half = t; }); const full = c.steer; run(c, .5, { throttle: .3 }, () => { watch(); });
  assert.ok(full > .25 && half < .12, `half way after ${half} s`); assert.ok(kick < 350, `sets off at ${kick}`); assert.ok(Math.abs(c.steer) < .03 && Math.abs(c.facing) < .03);
});

test('no car lifts its front wheels at launch, whatever is fitted', () => {
  for (const base of BASE) for (const engine of base.swap ? [0, 1, 2, 3, 4] : [0, 1, 2, 3]) for (const mods of [{ ...STOCK, engine }, { ...full, lowered: false, splitter: true, skirts: true, hood: true, roof: true, engine }]) {
    const c = new Vehicle(fit(base, mods), flat()); run(c, .5, {}); const z = c.fwd.y; let up = 0, nose = 0; run(c, 3, { throttle: 1 }, () => { up += !c.wheels[0].grounded && !c.wheels[1].grounded; nose = Math.max(nose, deg(Math.asin(c.fwd.y) - Math.asin(z))); }); assert.equal(up, 0, `${base.id} ${engine}`); assert.ok(nose < 4, `${base.id} ${engine}: ${nose}`); }
});
