// Steering wheels: finding and reading them, the messages that push the rim, and a car driven with three pedals and a shifter.
import test from 'node:test';
import assert from 'node:assert/strict';
import { CONTROLS, describe, Feel, Guard, isWheel, usual, Wheel, WHEEL_DEFAULTS, WHEEL_FIELDS } from '../src/wheel.js';
import { driver, fields, Force, pack } from '../src/force.js';
import { Input } from '../src/input.js';
import { CARS, fit, STOCK } from '../src/cars.js';
import { DEFAULT_TUNE, STEP, Vehicle } from '../src/vehicle.js';
import { World } from '../src/world.js';

const G29 = 'G29 Driving Force Racing Wheel (Vendor: 046d Product: c24f)', XBOX = 'Xbox 360 Controller (XInput STANDARD GAMEPAD)', PEDALS = 'Sim Pedals (Vendor: 30b7 Product: 1001)';
const pad = (id, axes, n = 24, mapping = '') => ({ id, connected: true, mapping, axes, buttons: Array.from({ length: n }, () => ({ value: 0 })) });
const rest = () => pad(G29, [0, 0, 0, 0, 0, 0, 0, 0, 0, 9 / 7]), settings = more => { const s = { ...WHEEL_DEFAULTS, ...more }; return k => s[k]; };
const read = (w, all) => { w.scan(all); w.sensed = undefined; const events = [], o = w.update(.01, events); return { ...o, events }; };

test('a wheel is told from a controller, and never taken for one', () => {
  assert.ok(isWheel(rest())); assert.ok(!isWheel(pad(XBOX, [0, 0, 0, 0], 17, 'standard'))); assert.ok(isWheel(pad('0eb7-0020-FANATEC CSL DD', [0]))); assert.ok(isWheel(pad('Thrustmaster T300RS Racing wheel (Vendor: 044f Product: b66e)', [0]))); assert.ok(!isWheel(pad('Wireless Controller (Vendor: 054c Product: 0ce6)', [0], 18, 'standard'))); assert.ok(!isWheel(pad('Logitech Cordless RumblePad 2 (Vendor: 046d Product: c219)', [0])));
});
test('pedals count as let go until they first move, then follow the foot', () => {
  const w = new Wheel(settings()), p = rest(); let o = read(w, [p]); assert.equal(o.throttle, 0); assert.equal(o.brake, 0); assert.equal(o.steer, 0);
  p.axes[2] = 1; assert.equal(read(w, [p]).throttle, 0); p.axes[2] = -1; assert.equal(read(w, [p]).throttle, 1); p.axes[2] = 0; o = read(w, [p]); assert.ok(o.throttle > .45 && o.throttle < .55); p.axes[0] = .5; o = read(w, [p]); assert.ok(Math.abs(o.steer - .5) < 1e-6 && Math.abs(w.angle - 225) < 1e-6);
});
test('every slider does something to what the car or the driver gets', () => {
  const ids = WHEEL_FIELDS.filter(f => f[1]); for (const [id, , min, max] of ids) assert.ok(id in WHEEL_DEFAULTS && WHEEL_DEFAULTS[id] >= min && WHEEL_DEFAULTS[id] <= max, id);
  const run = more => { const get = settings(more), w = new Wheel(get), p = rest(); read(w, [p]); p.axes[0] = .3; p.axes[1] = .1; p.axes[2] = -.2; p.axes[5] = -.3; w.map().handbrake = { dev: G29, kind: 'axis', i: 3, rest: -1, full: 1 }; p.axes[3] = .2; const o = read(w, [p]); w.speed = 90;
    const car = { spec: CARS[0].spec ?? CARS[0], vel: { length: () => 30, x: 0, z: 30 }, right: { x: 1, z: 0 }, wheels: [-1, 1].map(x => ({ front: true, grounded: true, paved: false, x, side: 2500, skid: 1.2, jolt: x * .3 })), shift: 0, hit: 0, rpm: 5000, throttle: 1 }, f = new Feel(), r = Math.random; let s = 7; Math.random = () => (s = s * 16807 % 2147483647) / 2147483647; const out = []; car.shift = 0; for (let i = 0; i < 400; i++) { car.shift = i > 300 ? .1 : 0; out.push(f.update(.004, car, w, get)); } Math.random = r;
    return JSON.stringify([o.steer, o.throttle, o.brake, o.clutch, o.handbrake, get('wheelHelp'), get('wheelCatch'), out]); }, plain = run({});
  for (const [id, , min, max] of ids) assert.notEqual(run({ [id]: WHEEL_DEFAULTS[id] === max ? min : max }), plain, id);
});
test('buttons, paddles and the H-shifter', () => {
  const w = new Wheel(settings()), p = rest(); read(w, [p]); p.buttons[4].value = 1; assert.deepEqual(read(w, [p]).events, ['up']); assert.deepEqual(read(w, [p]).events, []); p.buttons[4].value = 0; assert.equal(read(w, [p]).gate, null);
  p.buttons[14].value = 1; assert.equal(read(w, [p]).gate, 3); p.buttons[14].value = 0; assert.equal(read(w, [p]).gate, 0); p.buttons[18].value = 1; assert.equal(read(w, [p]).gate, -1);
});
test('any control can be put on any device', () => {
  const w = new Wheel(settings()), p = rest(), q = pad(PEDALS, [0, 0, 0], 0), all = [p, q]; w.scan(all);
  w.ask('brake', all); q.axes = [0, -1, 0]; assert.equal(w.watch(all), null); for (const v of [-.5, .2, .9, .4, -.4]) { q.axes = [0, v, 0]; assert.equal(w.watch(all), null); } let b = null; q.axes = [0, -1, 0]; for (let i = 0; i < 30 && !b; i++) b = w.watch(all); assert.equal(b.dev, PEDALS); assert.equal(b.i, 1); assert.equal(b.rest, -1); assert.ok(b.full > .85);
  w.ask('up', all); assert.equal(w.watch(all), null); p.buttons[7].value = 1; assert.deepEqual(w.watch(all), { dev: G29, kind: 'button', i: 7 }); assert.equal(w.asking, null); assert.match(describe(b, G29), /^Axis 2, Sim Pedals/);
  w.ask('steer', all); p.axes[0] = -.3; const s = w.watch(all); assert.equal(s.full, -1); // a wheel that counts the other way round
});
test('the wheel and a controller can both be plugged in', () => {
  globalThis.addEventListener ??= () => {}; const all = [pad(XBOX, [0, 0, 0, 0], 17, 'standard'), rest()], was = Object.getOwnPropertyDescriptor(globalThis, 'navigator'); Object.defineProperty(globalThis, 'navigator', { value: { getGamepads: () => all }, configurable: true });
  try {
    const i = new Input({ addEventListener() {} }), o = { deadzone: .1, curve: 1 }; i.live = true; let s = i.update(.01, 0, o); assert.equal(i.pad().id, XBOX); assert.equal(i.hands, 'pad'); all[1].axes[0] = .2; i.wheel.sensed = undefined; s = i.update(.01, 0, o); assert.equal(i.hands, 'wheel'); assert.ok(s.steer > .19 && s.wheel);
    all[0].axes[0] = -1; s = i.update(.01, 0, o); assert.equal(i.hands, 'pad'); assert.ok(s.steer < -.9 && !s.wheel); all.shift(); assert.equal(i.pad(), null); all[0].buttons[0].value = 1; assert.equal(i.menuPad().buttons[0].value, 1);
  } finally { if (was) Object.defineProperty(globalThis, 'navigator', was); else delete globalThis.navigator; }
});

// Devices that write down what they are sent.
const item = (use, size, count = 1, lo = 0, hi = 2 ** size - 1, more = {}) => ({ usages: [].concat(use), reportSize: size, reportCount: count, logicalMinimum: lo, logicalMaximum: hi, isConstant: false, isArray: false, isRange: false, ...more });
const device = (vendorId, productId, collections, answer) => { const heard = new Set(), d = { vendorId, productId, collections, sent: [], opened: false, async open() { d.opened = true; }, async close() { d.opened = false; }, async sendReport(id, data) { d.sent.push([id, ...data]); const r = answer?.(id, data); if (r) setTimeout(() => { for (const f of heard) f({ reportId: r[0], data: new DataView(new Uint8Array(r[1]).buffer) }); }, 1); }, async sendFeatureReport(id, data) { d.sent.push(['f' + id, ...data]); }, async receiveFeatureReport() { return new DataView(new Uint8Array([3, 1, 0, 0]).buffer); }, addEventListener: (_, f) => heard.add(f), removeEventListener: (_, f) => heard.delete(f) }; return d; };
const plain = (id, bytes) => [{ usagePage: 1, usage: 4, children: [], outputReports: [{ reportId: id, items: [item(0xff000001, 8, bytes)] }], featureReports: [] }];

test('Logitech, Fanatec and Thrustmaster wheels get their own messages', async () => {
  const g = device(0x046d, 0xc24f, plain(0, 7)), l = driver(g); await l.open(); await l.push(0); assert.deepEqual(g.sent.at(-1), [0, 0x11, 8, 0x80, 0x80, 0, 0, 0]); await l.push(1); assert.equal(g.sent.at(-1)[3], 1); await l.push(-1); assert.equal(g.sent.at(-1)[3], 255); assert.equal(await l.range(900), 900); assert.deepEqual(g.sent.at(-1), [0, 0xf8, 0x81, 0x84, 3, 0, 0, 0]);
  const f = device(0x0eb7, 0x0020, plain(0, 7)), k = driver(f); await k.push(0); assert.deepEqual(f.sent.at(-1), [0, 1, 8, 0, 0x80, 0, 0, 1]);
  const t = device(0x044f, 0xb66e, plain(0x60, 63)), h = driver(t); await h.open(); await h.push(.5); assert.equal(t.sent.at(-1).length, 64); assert.deepEqual(t.sent.at(-1).slice(0, 6), [0x60, 0, 1, 0x6a, ...[(-8190 & 255), (-8190 >> 8) & 255]].slice(0, 6)); await h.range(900); assert.deepEqual(t.sent.at(-1).slice(0, 5), [0x60, 8, 0x11, 900 * 60 & 255, 900 * 60 >> 8]);
});
test('Logitech wheels that answer back', async () => {
  const d = device(0x046d, 0xc262, plain(0x11, 19), (id, b) => [0x11, [0xff, b[1], b[2], b[1] === 0 ? 9 : b[2] === 0x21 ? 2 : 0, ...Array(15).fill(0)]]), p = driver(d); await p.open(); await p.push(-1); assert.deepEqual(d.sent.at(-1).slice(0, 14), [0x11, 0xff, 9, 0x21, 0, 0x80, 0, 0, 0, 0, 0x7f, 0xff, 0, 0]); await p.push(0); assert.equal(d.sent.at(-1)[4], 2); assert.equal(await p.range(900), 900); assert.deepEqual(d.sent.at(-1).slice(1, 6), [0xff, 9, 0x61, 3, 0x84]);
  const mute = driver(device(0x046d, 0xc262, plain(0x11, 19))); await assert.rejects(mute.open());
});
const pid = n => 0x000f0000 | n, standard = () => { const c = (usage, out, feature) => ({ usagePage: 0x0f, usage, children: [], outputReports: out ? [out] : [], featureReports: feature ? [feature] : [] }); return [{ usagePage: 1, usage: 4, outputReports: [], featureReports: [], children: [
  c(0x21, { reportId: 1, items: [item(pid(0x22), 8, 1, 1, 40), item([pid(0x26), pid(0x27)], 8, 1, 1, 2, { isArray: true }), item(pid(0x50), 16, 1, 0, 32767), item(pid(0x52), 8), item(pid(0x53), 8), item([0x10030, 0x10031], 1, 2), item(pid(0x56), 1), item(0, 5, 1, 0, 0, { isConstant: true }), item([0xa0001, 0xa0002], 8, 2)] }),
  c(0x73, { reportId: 5, items: [item(pid(0x22), 8, 1, 1, 40), item(pid(0x70), 16, 1, -10000, 10000)] }), c(0x77, { reportId: 10, items: [item(pid(0x22), 8, 1, 1, 40), item([pid(0x79), pid(0x7a), pid(0x7b)], 8, 1, 1, 3, { isArray: true }), item(pid(0x7c), 8)] }),
  c(0x96, { reportId: 12, items: [item([pid(0x97), pid(0x98), pid(0x99), pid(0x9a)], 8, 1, 1, 4, { isArray: true })] }), c(0x7d, { reportId: 13, items: [item(pid(0x7e), 8)] }),
  c(0xab, null, { reportId: 5, items: [item([pid(0x26), pid(0x27)], 8, 1, 1, 2, { isArray: true })] }), c(0x89, null, { reportId: 6, items: [item(pid(0x22), 8, 1, 1, 40), item([pid(0x8c), pid(0x8d)], 8, 1, 1, 2, { isArray: true }), item(pid(0xac), 16)] })] }]; };
test('wheels that follow the USB standard', async () => {
  const d = device(0x346e, 4, standard()), p = driver(d); await p.open(); const kinds = d.sent.map(s => s[0]); assert.deepEqual(kinds, [12, 12, 13, 'f5', 1, 5, 10]); assert.deepEqual(d.sent[0], [12, 4]); assert.deepEqual(d.sent[1], [12, 1]); assert.equal(d.sent[2][1], 255); assert.deepEqual(d.sent[4].slice(0, 7), [1, 3, 1, 255, 127, 255, 255]); assert.equal(d.sent[4][7], 0b101); assert.deepEqual(d.sent.at(-1), [10, 3, 1, 1]);
  await p.push(1); assert.deepEqual(d.sent.at(-1), [5, 3, -10000 & 255, -10000 >> 8 & 255]); await p.push(-.5); assert.deepEqual(d.sent.at(-1), [5, 3, 5000 & 255, 5000 >> 8]);
  assert.deepEqual([...pack(fields({ reportId: 1, items: [item(1, 4, 1, -8, 7), item(2, 12, 1, 0, 4095)] }), { 1: -3, 2: 0xabc })], [0xcd, 0xab]); assert.equal(driver(device(0x1234, 1, plain(3, 8))), null);
});
test('a wheel whose messages are listed without their place in the standard works just the same', async () => {
  const [top] = standard(), flat = [{ ...top, children: [], outputReports: top.children.flatMap(c => c.outputReports), featureReports: top.children.flatMap(c => c.featureReports) }]; const go = async list => { const d = device(0x346e, 4, list), p = driver(d); assert.ok(p); await p.open(); await p.push(.7); return d.sent; }; assert.deepEqual(await go(flat), await go(standard()));
});
test('connecting tells apart no pick, no way to send forces and no answer, and tries every part of the wheel', async () => {
  const was = Object.getOwnPropertyDescriptor(globalThis, 'navigator'), hid = { addEventListener() {}, getDevices: async () => hid.known, requestDevice: async () => hid.pick, known: [], pick: [] }; Object.defineProperty(globalThis, 'navigator', { value: { hid }, configurable: true });
  try {
    const f = new Force(); assert.equal(await f.choose(), false); assert.equal(f.state, 'missed'); const plainOne = device(0x346e, 4, plain(3, 8)), good = device(0x346e, 4, standard()); hid.pick = [plainOne]; assert.equal(await f.choose(), false); assert.equal(f.state, 'unknown');
    hid.known = [plainOne, good]; assert.equal(await f.choose(), true); assert.equal(f.state, 'on'); await f.drop(); const dead = device(0x346e, 4, standard()); dead.open = async () => { throw new Error('in use'); }; hid.pick = [dead, plainOne]; hid.known = []; assert.equal(await f.choose(), false); assert.equal(f.state, 'failed'); assert.equal(f.why, 'in use');
  } finally { if (was) Object.defineProperty(globalThis, 'navigator', was); else delete globalThis.navigator; }
});
test('the force goes out one message at a time, stops when let go, and the test finds which way the wheel pushes', async () => {
  const was = Object.getOwnPropertyDescriptor(globalThis, 'navigator'); Object.defineProperty(globalThis, 'navigator', { value: { hid: { addEventListener() {} } }, configurable: true });
  try {
    const f = new Force(), d = device(0x046d, 0xc24f, plain(0, 7)); assert.ok(await f.take(d)); const n = d.sent.length; for (let i = 0; i < 100; i++) { f.push(i / 100, i * .1 + 100); await null; } assert.ok(d.sent.length - n <= 5, `${d.sent.length - n} sent in ten milliseconds`);
    let a = 0; const s = d.sendReport; d.sendReport = async (id, b) => { if (b[0] === 0x11) a += (b[2] - 0x80) * .5; return s(id, b); }; await f.test(() => a); assert.equal(f.flip, -1); await f.drop(); assert.equal(f.state, 'none'); assert.ok(!d.opened); assert.equal(d.sent.filter(x => x[1] === 0x11).at(-1)[3], 0x80);
  } finally { if (was) Object.defineProperty(globalThis, 'navigator', was); else delete globalThis.navigator; }
});

const world = new World(), make = () => { const c = new Vehicle(fit(CARS.find(c => c.id === 'm4'), STOCK), world, { ...DEFAULT_TUNE }); c.manual = true; return c; }, hands = { help: 0, catch: .5, strict: false };
const step = (c, i, t) => { for (let k = 0; k < t / STEP; k++) c.step({ steer: 0, throttle: 0, brake: 0, handbrake: false, clutch: 0, gate: null, wheel: hands, ...i }); };
test('the clutch lets the engine rev on its own, and letting it up drives off', () => {
  const c = make(); step(c, {}, .5); step(c, { throttle: 1, clutch: 1 }, 1.5); assert.ok(c.speed < 1, `${c.speed}`); assert.ok(c.rpm > c.spec.redline * .7, `${c.rpm}`); step(c, { throttle: 1 }, 2); assert.ok(c.speed > 8, `${c.speed}`);
  step(c, { gate: 0, throttle: 0 }, .3); const v = c.speed; step(c, { gate: 0, throttle: 1 }, 1); assert.ok(c.speed < v + .2, 'nothing is driven between two gears'); step(c, { gate: 3 }, .1); assert.equal(c.gear, 3); step(c, { gate: 2, wheel: { ...hands, strict: true } }, .2); assert.equal(c.gear, 3); step(c, { gate: 2, clutch: 1, wheel: { ...hands, strict: true } }, .3); assert.equal(c.gear, 2);
});
test('in a corner the wheel pulls back to the middle, harder with speed, and goes light when the front slides', () => {
  const get = settings({ wheelEngine: 0, wheelRoad: 0, wheelSlip: 0, wheelRub: 0, wheelMin: 0 }), pull = (speed, steer) => { const c = make(), f = new Feel(), w = { angle: steer * 450, speed: 0 }; step(c, {}, .5); c.gear = 3; c.vel.copy(c.fwd).multiplyScalar(speed); for (const q of c.wheels) q.omega = speed / c.spec.wheelRadius; let sum = 0, n = 0; for (let k = 0; k < .9 / STEP; k++) { c.step({ steer, throttle: .2, brake: 0, handbrake: false, wheel: hands }); const x = f.update(STEP, c, w, get); if (k * STEP > .6) { sum += x; n++; } } return sum / n; };
  const slow = pull(6, .12), fast = pull(28, .06), other = pull(28, -.06), slide = pull(28, .6); assert.ok(fast < -.08, `${fast}`); assert.ok(Math.abs(other + fast) < .1); assert.ok(Math.abs(fast) > Math.abs(slow), `${slow} ${fast}`); assert.ok(Math.abs(slide) < Math.abs(fast) * 1.6 && slide < 0, `${slide} against ${fast}`);
  const f = new Feel(), c = make(); step(c, {}, .5); let end; for (let i = 0; i < 600; i++) end = f.update(.004, c, { angle: 470, speed: 0 }, get); assert.ok(end < -.5, `past the end of the steering it pushes back: ${end}`);
});
test('a real wheel turns the front wheels as far at speed as standing', () => {
  const c = make(); step(c, {}, .5); c.gear = 4; c.vel.copy(c.fwd).multiplyScalar(40); for (const q of c.wheels) q.omega = 40 / c.spec.wheelRadius; step(c, { steer: .1, wheel: { ...hands, catch: 0 } }, .15); assert.ok(Math.abs(c.steer - .1 * c.spec.steerLock) < .01, `${c.steer}`);
});
test('names and controls', () => { assert.equal(new Set(CONTROLS.map(c => c[0])).size, CONTROLS.length); for (const id of [G29, G29.replace('c24f', 'c262')]) for (const k of Object.keys(usual(id))) assert.ok(CONTROLS.some(c => c[0] === k), k); });
test('strength is in newton metres: never more than was asked for, nothing at 0, all of it at 15', () => {
  const peak = (nm, more = {}, steer = .13) => { const get = settings({ wheelNm: nm, ...more }), c = make(), f = new Feel(); step(c, {}, .5); c.gear = 3; c.vel.copy(c.fwd).multiplyScalar(28); for (const q of c.wheels) q.omega = 28 / c.spec.wheelRadius; let top = 0; for (let k = 0; k < 2 / STEP; k++) { c.step({ steer, throttle: .3, brake: 0, handbrake: false, wheel: hands }); top = Math.max(top, Math.abs(f.update(STEP, c, { angle: steer * 450, speed: 0 }, get))); } return top * get('wheelMost'); };
  assert.equal(peak(0), 0); const full = peak(15), half = peak(7.5); assert.ok(full > 6 && full <= 15, `${full} N·m`); assert.ok(half <= 7.5 && half > 2.5, `${half} N·m`); assert.ok(full > peak(11) && peak(11) > peak(8), 'more is always more'); assert.ok(peak(15, {}, .08) > 4.5); assert.ok(peak(2) <= 2); assert.ok(peak(15, { wheelMost: 5 }) <= 5);
  const get = settings({ wheelNm: 15 }), f = new Feel(), c = make(); step(c, {}, .5); let end = 0; for (let i = 0; i < 800; i++) end = f.update(.004, c, { angle: 500, speed: 0 }, get); assert.ok(end < -.98, `all of it at the end of the steering: ${end}`);
});
test('Simagic wheels are recognised, and a quarter turn tells how far any wheel turns', () => {
  assert.ok(isWheel(pad('Alpha (Vendor: 0483 Product: 0522)', [0]))); assert.ok(isWheel(pad('GT Neo (Vendor: 3670 Product: 0500)', [0]))); assert.ok(!isWheel(pad('Gadget (Vendor: 0483 Product: 5750)', [0])));
  const w = new Wheel(settings()), p = rest(); p.axes[0] = 1 / 3; read(w, [p]); assert.equal(w.quarter(), 540); p.axes[0] = 0; read(w, [p]); assert.equal(w.quarter(), null); p.axes[0] = -.3; read(w, [p]); assert.equal(w.quarter(), null);
});
test('the helper program: connects, keeps talking, says what is wrong, and lets go when closed', async () => {
  let line; const Line = answer => class { constructor(at) { assert.equal(at, 'ws://127.0.0.1:47615'); line = this; this.sent = []; this.readyState = 1; setTimeout(() => answer ? this.onmessage({ data: answer }) : this.onerror({}), 1); } send(x) { this.sent.push(x); } close() { this.readyState = 3; } };
  const f = new Force(); assert.equal(await f.helper(Line(null)), false); assert.equal(f.state, 'nohelper'); assert.equal(await f.helper(Line('none No wheel found.')), false); assert.equal(f.state, 'refused'); assert.equal(f.why, 'No wheel found.');
  assert.equal(await f.helper(Line('wheel Simagic Alpha')), true); assert.equal(f.state, 'on'); assert.equal(f.name, 'Simagic Alpha'); for (let t = 1000; t < 1500; t += 4) { f.push(.5, t); await null; await null; await null; } assert.equal(line.sent[0], 'f -5000'); assert.ok(line.sent.length >= 7 && line.sent.length <= 11, `the same force again now and then: ${line.sent.length}`);
  line.onclose(); assert.equal(f.state, 'nohelper'); assert.equal(f.drive, null); await f.helper(Line('wheel A')); await f.drop(); assert.equal(line.sent.at(-1), 'f 0'); assert.equal(line.readyState, 3);
});
test('in a slide the front tyres and the wheel in the car are seen turned the way the player steers', () => {
  const flat = { slick: 1, sample: (x, z, o = {}) => Object.assign(o, { h: 0, paved: true }), normal: (x, z, o) => o.set(0, 1, 0), rail: (x, z, o = {}) => Object.assign(o, { depth: 0 }), spawn: () => ({ x: 0, z: 0, yaw: 0 }), road: () => ({ lat: 0, i: 0 }) };
  for (const { id } of CARS) for (const dir of [-1, 1]) for (const wheel of [null, hands]) { const c = new Vehicle(fit(CARS.find(o => o.id === id), STOCK), flat); c.launch({ x: 0, z: 0, yaw: 0 }, 24); let slid = 0, against = 0, jump = 0, last;
    for (let k = 0; k < 3.5 / STEP; k++) { const t = k * STEP, steer = dir * (t < 1.6 ? 1 : t < 2.6 ? .4 : .7); c.step({ steer, throttle: t < .6 ? 0 : .8, brake: 0, handbrake: t < .6, wheel }); if (Math.abs(c.beta) > .15 && t > .3) { slid++; if (c.facing * steer <= 0) against++; } if (last !== undefined && !wheel) jump = Math.max(jump, Math.abs(c.facing - last)); last = c.facing; if (wheel) assert.ok(Math.abs(c.facing - steer * c.spec.steerLock) < 1e-9); }
    assert.ok(slid > 50, `${id} slides`); assert.equal(against, 0, `${id} ${dir}`); assert.ok(jump < .12, `${id} jumps ${jump}`); }
});
test('forces that push the wrong way are found out before they can whip the wheel round, whatever the hands do', () => {
  let s = 11; const rnd = () => (s = s * 16807 % 2147483647) / 2147483647; let wrong = 0, unsure = 0, runs = 0, top = 0;
  for (const most of [15, 5]) for (const sign of [1, -1]) for (const hold of [0, .5, 1.5]) for (let r = 0; r < 25; r++) { // a rim on a motor, with the delays of a real one
    const J = .03 + rnd() * .04, g = new Guard(), w = new Wheel(settings({ wheelMost: most })), p = pad(G29, [0, 0, 0, 0, 0, 0]), out = [], into = [], amp = hold ? 70 * rnd() : 0, hz = .3 + rnd() * 1.2, ph = rnd() * 6; w.scan([p]); let a = 0, v = 0, tq = 0, flip = 1, done = 0;
    for (let ms = 0; ms < 6000; ms++) { if (ms % 8 === 0) into.push([ms + 8 + rnd() * 6, a]); while (into[0]?.[0] <= ms) p.axes[0] = into.shift()[1] / 450; if (ms % 4 === 0) { w.sense(ms + 1); const f = g.update(.004, w.speed, most, () => { flip = -flip; }); if (f === null) { done = ms; break; } out.push([ms + 6, f * sign * flip]); } while (out[0]?.[0] <= ms) tq = out.shift()[1] * most;
      const want = amp * Math.sin(ms / 1000 * hz * 6.283 + ph) - amp * Math.sin(ph); v += (tq - hold * 4 * (a - want) / 57.3 - hold * .25 * v - Math.tanh(v * 8) * .12) / J * .001; a += v * .0573; if (!hold) top = Math.max(top, Math.abs(v * 57.3)); }
    runs++; assert.ok(done > 1000 && done < 5000, `${done} ms`); if (g.sure === false) unsure++; else if (sign * flip !== 1) wrong++; else assert.ok(g.lag >= .016, `taking the delay for shorter than it is would shake the wheel: ${g.lag}`); }
  assert.ok(unsure <= runs * .08, `${unsure} of ${runs} not settled`); assert.ok(wrong <= runs * .01, `${wrong} of ${runs} the wrong way`); assert.ok(top < 450, `a loose wheel is spun to ${top} degrees a second`);
});
test('the connection test changes nothing when the wheel is held or turned by hand', async () => {
  const f = new Force(); f.drive = { push: async () => {} }; f.flip = -1; let a = 0; assert.ok(Math.abs(await f.test(() => a += .4)) <= 3); assert.equal(f.flip, -1);
});
test('late forces do not shake a parked wheel, held or loose, light or heavy', () => {
  const swing = ({ delay, J, hold, nm, kick = 4 }) => { const w = new Wheel(settings({ wheelNm: nm })), get = w.get, g = new Guard(), f = new Feel(), c = make(), p = pad(G29, [0, 0, 0, 0, 0, 0]); w.scan([p]); step(c, {}, .5); let a = kick, v = 0, tq = 0, lo = 1e9, hi = -1e9; const into = [], out = [];
    for (let ms = 0; ms < 5000; ms++) { if (ms % 16 === 0) into.push([ms + delay / 2, a]); while (into[0]?.[0] <= ms) p.axes[0] = into.shift()[1] / 450; if (ms % 4 === 0) { w.sense(ms + 1); let x = g.update(.004, w.speed, 15, () => assert.fail('it was the right way')); if (x === null) x = f.update(.004, c, w, get); else { f.calm(); f.lag = g.lag; } out.push([ms + delay / 2, x]); } while (out[0]?.[0] <= ms) tq = out.shift()[1] * 15;
      v += (tq - hold * 4 * a / 57.3 - hold * .25 * v - Math.tanh(v * 8) * .12) / J * .001; a += v * .0573; if (ms > 3500) { lo = Math.min(lo, a); hi = Math.max(hi, a); } } return hi - lo; };
  for (const delay of [10, 30, 46]) for (const J of [.03, .065]) for (const hold of [0, .3, 1]) for (const nm of [4, 8, 15]) { const s = swing({ delay, J, hold, nm }); assert.ok(s < 5, `${delay} ms, ${J}, held ${hold}, ${nm} N·m: ${s} degrees`); }
});
test('nothing shakes or buzzes: a wheel already known gets no pulses, even while the page freezes as a car loads', () => {
  const go = ({ freeze, nm, J, v = 0, hold }) => { const w = new Wheel(settings({ wheelNm: nm })), g = new Guard(), f = new Feel(), c = make(), p = pad(G29, [0, 0, 0, 0, 0, 0]); w.scan([p]); g.left = 0; step(c, {}, .5); if (v) { c.gear = 3; c.vel.copy(c.fwd).multiplyScalar(v); for (const q of c.wheels) q.omega = v / c.spec.wheelRadius; } let a = 3, r = 0, tq = 0, was = -4, lo = 1e9, hi = -1e9, slow = 0, buzz = 0, n = 0; const into = [], out = [];
    for (let ms = 0; ms < 4000; ms++) { if (ms % 16 === 0) into.push([ms + 16, a]); while (into[0]?.[0] <= ms) p.axes[0] = into.shift()[1] / 450; if (ms % 4 === 0 && !(ms % 300 < freeze)) { const gap = (ms - was) / 1000, dt = Math.min(.03, gap); was = ms; w.sense(ms + 1); assert.equal(g.update(dt, w.speed, 15, () => assert.fail(), gap), null); out.push([ms + 16, f.update(dt, c, w, w.get, gap)]); } while (out[0]?.[0] <= ms) tq = out.shift()[1] * 15; if (v && ms % 8 === 0) step(c, { steer: 0, throttle: .2 }, .008);
      r += (tq - hold * 4 * a / 57.3 - hold * .25 * r - Math.tanh(r * 8) * .12) / J * .001; a += r * .0573; slow += (tq - slow) * .02; if (ms > 2500) { lo = Math.min(lo, a); hi = Math.max(hi, a); } if (ms > 1500 && ms < 3000) { buzz += (tq - slow) ** 2; n++; } } return { swing: hi - lo, buzz: Math.sqrt(buzz / n) }; };
  for (const freeze of [0, 60, 130]) for (const nm of [4, 8, 15]) for (const J of [.015, .03, .06]) for (const hold of [0, .3, 1]) { const { swing } = go({ freeze, nm, J, hold }); assert.ok(swing < 3, `freeze ${freeze}, ${nm} N·m, ${J}, held ${hold}: ${swing} degrees`); }
  for (const v of [0, 20]) { const { buzz } = go({ freeze: 0, nm: 8, J: .03, v, hold: 1 }); assert.ok(buzz < .03, `buzz of ${buzz} N·m at ${v} m/s`); }
});
test('forces always come on, however badly the page stutters, and are never sent the wrong way for sure', () => {
  let late = 0; for (const every of [.1, .25, .5, 1, 2]) for (const long of [.035, .06, .12, .3]) for (const sign of [1, -1]) for (let s = 0; s < 4; s++) { const g = new Guard(); let flip = 1, v = 0, a = 5, tq = 0, t = 0, on = 0, next = every * (.2 + .2 * s); const q = [];
    while (t < 8 && !on) { let gap = .004; if (t > next) { gap = long; next = t + every * (.7 + .15 * s); } for (let i = 0; i < gap * 1000; i++) { t += .001; while (q[0]?.[0] <= t) tq = q.shift()[1]; v += (tq * 15 * sign - .4 * a / 57.3 - .15 * v - Math.tanh(v * 8) * .12) / .045 * .001; a += v * .0573; } const x = g.update(Math.min(.03, gap), v * 57.3, 15, () => { flip = -flip; }, gap); if (x === null) on = t; else q.push([t + .02, x * flip]); }
    assert.ok(on && on < 5.6, `a ${long * 1000} ms stutter every ${every} s: forces after ${on || 'never'}`); if (g.sure) assert.equal(sign * flip, 1); else late++; if (every >= .5 && long < .1) assert.ok(on < 4, `${on}`); }
  // and once on, what comes through is a real force, stutters or not
  const get = settings({ wheelNm: 8 }), f = new Feel(), c = make(); step(c, {}, .5); c.gear = 3; c.vel.copy(c.fwd).multiplyScalar(25); for (const w of c.wheels) w.omega = 25 / c.spec.wheelRadius; let top = 0; for (let t = 0, n = 0; t < 3; n++) { const gap = n % 40 ? .004 : .06; t += gap; step(c, { steer: .12, throttle: .3 }, gap); top = Math.max(top, Math.abs(f.update(Math.min(.03, gap), c, { angle: 54, speed: 0 }, get, gap))); } assert.ok(top * 15 > 2.5, `${top * 15} N·m in a corner`);
});
