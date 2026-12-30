import test from 'node:test';
import assert from 'node:assert/strict';
import { HOLDS, label, layout, NAMES, PRESETS, rebind } from '../src/binds.js';
import { CARS, fit, STOCK } from '../src/cars.js';
import { STEP, Vehicle } from '../src/vehicle.js';

const on = {}; globalThis.addEventListener = (k, f) => { on[k] = f; };
const { Input } = await import('../src/input.js');
const buttons = Array.from({ length: 17 }, () => ({ value: 0 })), pad = { connected: true, id: 'pad', axes: [0, 0, 0, 0], buttons };
Object.defineProperty(globalThis, 'navigator', { value: { getGamepads: () => [pad] }, configurable: true });
const make = () => new Input({ addEventListener() {} }), opts = { deadzone: .1, curve: 1.6 };
const key = (code, type = 'keydown') => on[type]({ code, target: {}, preventDefault() {} });
const tick = (i, n = 1) => { for (; n--;) i.update(1 / 60, 0, opts); return i.events.splice(0); };

test('no layout uses a key twice, or a button twice except for a tap and a hold', () => {
  for (const [name, p] of Object.entries(PRESETS)) {
    const k = Object.values(p.keys).flat(); assert.equal(new Set(k).size, k.length, name);
    for (const held of [true, false]) { const b = Object.entries(p.pad).filter(([a]) => !!HOLDS[a] === held).flatMap(([, v]) => v); assert.equal(new Set(b).size, b.length, name); }
    for (const a of Object.keys(p.pad)) assert.ok(NAMES[a], a);
    for (const a in NAMES) assert.ok(p.keys[a]?.length, `${name} has no key for ${a}`);
  }
});
test('the default layout works as before', () => {
  const i = make(); key('KeyW'); key('Space'); key('KeyE'); assert.deepEqual(tick(i), ['up']); assert.ok(i.state.throttle === 1 && i.state.handbrake); key('KeyW', 'keyup'); key('Space', 'keyup'); key('KeyE', 'keyup');
  key('Escape'); assert.deepEqual(tick(i), ['menu']);
  buttons[8].value = 1; assert.deepEqual(tick(i, 5), []); buttons[8].value = 0; assert.deepEqual(tick(i), ['reset']);
  buttons[8].value = 1; assert.deepEqual(tick(i, 60), ['home']); buttons[8].value = 0; assert.deepEqual(tick(i), []);
  buttons[13].value = 1; assert.deepEqual(tick(i, 40), ['window']); assert.ok(i.pane); buttons[13].value = 0; tick(i); assert.ok(!i.pane);
});
test('the Forza layout has A for the handbrake and X and B for the gears', () => {
  const i = make(); i.bind({ preset: 'forza' }); buttons[0].value = 1; assert.deepEqual(tick(i), ['go']); assert.ok(i.state.handbrake); buttons[0].value = 0; tick(i);
  buttons[1].value = 1; assert.deepEqual(tick(i, 9), ['up']); buttons[1].value = 0; tick(i); buttons[2].value = 1; assert.deepEqual(tick(i), ['down']); buttons[2].value = 0; tick(i); buttons[8].value = 1; assert.deepEqual(tick(i, 60), ['home']); buttons[8].value = 0; tick(i);
});
test('a key can be moved, and leaves what it did before', () => {
  const b = rebind({ preset: 'standard' }, 'keys', 'up', 'KeyC'); assert.equal(b.preset, 'custom'); assert.deepEqual(b.keys.up, ['KeyC']); assert.deepEqual(b.keys.camera, []); assert.deepEqual(PRESETS.standard.keys.camera, ['KeyC']);
  const l = layout(JSON.parse(JSON.stringify(b))); assert.equal(label(l, 'keys', 'throttle'), 'W or ↑'); assert.equal(label(l, 'pad', 'home'), 'View / Create (hold)');
  const i = make(); i.bind(b); key('KeyC'); key('KeyC', 'keyup'); assert.deepEqual(tick(i), ['up']);
  assert.equal(layout({ preset: 'nonsense' }), PRESETS.standard); assert.equal(layout(undefined), PRESETS.standard);
});
test('choosing a new key or button takes the next one pressed and does nothing else with it', () => {
  const i = make(); let got; i.listen('keys', c => { got = c; }); key('KeyG'); assert.equal(got, 'KeyG'); assert.deepEqual(tick(i), []);
  buttons[3].value = 1; tick(i); i.listen('pad', c => { got = c; }); tick(i, 3); assert.equal(got, 'KeyG', 'waits for the held button to be let go'); buttons[3].value = 0; tick(i); buttons[4].value = 1; assert.deepEqual(tick(i, 40), []); assert.equal(got, 4); buttons[4].value = 0; assert.deepEqual(tick(i), []);
  i.listen('pad', c => { got = c; }); key('Escape'); assert.equal(got, null); assert.deepEqual(tick(i), []);
});

const flat = { sample: (x, z, o = {}) => Object.assign(o, { h: 0, paved: true }), normal: (x, z, o) => o.set(0, 1, 0), rail: (x, z, o) => Object.assign(o, { depth: 0 }), spawn: () => ({ x: 0, z: 0, yaw: 0 }), road: () => ({ lat: Infinity }) };
for (const base of CARS) test(`${base.name}: in manual every change goes through, and the revs swing with it`, t => {
  const spec = fit(base, STOCK), go = (c, sec, o, each) => { for (let s = 0; s < sec; s += STEP) { c.step({ steer: 0, throttle: 0, brake: 0, handbrake: false, ...o }); each?.(); } };
  const c = new Vehicle(spec, flat); go(c, 14, { throttle: 1 }); c.manual = true; const fast = c.speed;
  const top = spec.gears.length; while (c.gear < top) { const g = c.gear; c.shiftBy(1); assert.equal(c.gear, g + 1); } go(c, .6, { throttle: 1 });
  let before = c.rpm, most = 0; c.shiftBy(-1); go(c, .42, {}, () => { most = Math.max(most, c.rpm); }); go(c, .5, {}); assert.ok(most > before * 1.12 && most > c.rpm * 1.03, `down: ${before} to ${most}, then ${c.rpm}`);
  before = c.rpm; let least = 1e9; c.shiftBy(1); go(c, .42, { throttle: 1 }, () => { least = Math.min(least, c.rpm); }); go(c, .5, { throttle: 1 }); assert.ok(least < before * .9 && least < c.rpm * .98, `up: ${before} to ${least}, then ${c.rpm}`);
  while (c.gear > 1) { const g = c.gear; c.shiftBy(-1); assert.equal(c.gear, g - 1); } c.shiftBy(-1); assert.equal(c.gear, 1, 'no reverse at speed');
  most = 0; let skew = 0; go(c, 3, { throttle: 1 }, () => { most = Math.max(most, c.rpm); skew = Math.max(skew, Math.abs(c.beta)); }); t.diagnostic(`first at ${(fast * 2.237).toFixed(0)} mph: ${(most / spec.redline).toFixed(2)} of redline, ${(c.speed * 2.237).toFixed(0)} mph 3 s later, ${skew.toFixed(3)} rad`);
  assert.ok(most > spec.redline * 1.1, 'past the redline'); assert.ok(c.speed < fast && c.speed > 5 && skew < .1);
  const d = new Vehicle(spec, flat); d.manual = true; go(d, 2, { throttle: .3 }); while (d.gear < top) d.shiftBy(1); assert.equal(d.gear, top); go(d, 1, { throttle: 1 }); assert.ok(d.rpm >= spec.idle * .95 && Number.isFinite(d.speed));
});
test('buttons that move about in the menu do nothing else, there or on letting go afterwards', () => {
  const i = make(); buttons[15].value = 1; assert.deepEqual(tick(i, 5), []); buttons[15].value = 0; assert.deepEqual(tick(i), ['car'], 'on the road it changes the car');
  i.inMenu = true; for (const b of [12, 13, 14, 15]) for (const n of [3, 60]) { buttons[b].value = 1; assert.deepEqual(tick(i, n), []); buttons[b].value = 0; assert.deepEqual(tick(i), []); } buttons[9].value = 1; assert.deepEqual(tick(i, 3), ['menu']); buttons[9].value = 0; tick(i);
  buttons[15].value = 1; tick(i, 3); i.inMenu = false; assert.deepEqual(tick(i, 60), []); buttons[15].value = 0; assert.deepEqual(tick(i), []);
  buttons[15].value = 1; tick(i, 3); i.inMenu = true; tick(i); buttons[15].value = 0; assert.deepEqual(tick(i), []);
});
for (const base of CARS) test(`${base.name}: a paddle in an automatic takes the gear, keeps it a while, then the gearbox chooses again`, () => {
  const spec = fit(base, STOCK), c = new Vehicle(spec, flat), go = (sec, throttle, each) => { for (let s = 0; s < sec; s += STEP) { c.step({ steer: 0, throttle, brake: 0, handbrake: false }); each?.(); } };
  go(8, .45); go(6, .12); const own = c.gear, way = own > 2 ? -1 : 1; c.shiftBy(way); assert.equal(c.gear, own + way); assert.equal(c.taps, 1); go(3, .12); assert.equal(c.gear, own + way, 'kept'); go(5, .12); assert.equal(c.chosen, 0);
  while (c.gear > 1 && c.shift === 0 && c.wheelRpm(c.gear - 1) < spec.redline) { const g = c.gear; c.shiftBy(-1); if (c.gear === g) break; go(.4, .12); } const g = c.gear; go(4, 1); assert.ok(c.gear > g || c.rpm <= spec.redline * 1.03, 'never held on the limiter');
});
test('one button asks for a race: held on a controller, so that its tap still changes the view', () => {
  const i = make(); assert.deepEqual(key('Enter') ?? tick(i), ['race']); buttons[3].value = 1; assert.deepEqual(tick(i, 60), ['race']); buttons[3].value = 0; assert.deepEqual(tick(i), []); buttons[3].value = 1; tick(i, 2); buttons[3].value = 0; assert.deepEqual(tick(i), ['camera']);
  const mine = layout({ preset: 'custom', keys: { ...PRESETS.standard.keys, race: undefined, dome: ['Enter'] }, pad: { ...PRESETS.standard.pad, race: undefined } }); assert.deepEqual(mine.keys.race, [], 'a key somebody uses stays theirs'); assert.deepEqual(mine.pad.race, [3]);
});
