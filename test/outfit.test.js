import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { CARS, DEFAULT_MODS, fit, STOCK } from '../src/cars.js';
import { changeOwner, settle } from '../src/garage.js';
import { cleanOutfit, isStock, openOutfit, packOutfit, partsOf, rideRange, STOCK_OUTFIT } from '../src/outfit.js';
import { kitOf, KITS } from '../src/kits/list.js';
import { rate, toSixty } from '../src/rating.js';
import { flush, fresh, setup, SETUPS } from '../src/setups.js';
import { STEP, Vehicle } from '../src/vehicle.js';
import { cleanRims, corner, stockEnds } from '../src/wheelFit.js';
import { files, head } from '../tools/kits.mjs';

const copy = o => JSON.parse(JSON.stringify(o)), base = id => CARS.find(c => c.id === id);
const spec = (id, mods, raw) => { const o = cleanOutfit(id, raw, mods); return { ...fit(base(id), partsOf(mods, o, id), o.rims), outfit: o }; };
const FULL = { rims: { style: 'duo-ten', face: 'brushed', caliper: 'red', front: { size: 20, width: 11, concave: .8, spacing: 40, camber: -2, tire: 'semi', stretch: .2 }, rear: { size: 20, width: 12, concave: 1, spacing: 40, camber: -1.5, tire: 'track', stretch: 0 } }, ride: -20, interior: { main: { color: 0x8f1414, material: 'leather' }, trim: { color: 0x222222, material: 'carbon' } }, kit: 'apex' };
const flat = { sample: (x, z, o = {}) => Object.assign(o, { h: 0, paved: true }), normal: (x, z, o) => o.set(0, 1, 0), rail: (x, z, o) => Object.assign(o, { depth: 0 }), spawn: () => ({ x: 0, z: 0, yaw: 0 }), road: () => ({ lat: Infinity }) };

test('whatever comes in, what comes out can be worn', () => {
  const nasty = { get rims() { throw new Error('no'); } }, loop = {}; loop.rims = loop; loop.front = loop; loop.interior = loop; let deep = {}; for (let i = 0; i < 500; i++) deep = { rims: deep, interior: deep, front: deep };
  const junk = [undefined, null, 0, NaN, '', 'apex', [], [1], {}, () => 1, Symbol('x'), 1n, true, nasty, loop, deep, new Proxy({}, { get() { throw new Error('no'); } }), { rims: [], ride: '5', interior: [], kit: {} }, { rims: { style: '__proto__' }, kit: '__proto__', interior: { __proto__: { main: { color: 1 } } } }, { rims: { style: 'constructor' }, kit: 'toString' },
    { rims: { style: 'duo-ten', front: null, rear: 7, face: '<img src=x onerror=alert(1)>', lip: {}, barrel: -1, bolts: 1e99, caliper: 'constructor' }, ride: Infinity, interior: { main: { color: 'red', material: 'gold' }, nothere: { color: 1 } }, kit: 'apex' }, { rims: { style: 'duo-ten', front: { size: 1e9, width: -1, camber: NaN, spacing: '9', tire: 'x', stretch: {} } }, ride: -1e9 }, { ride: 1e300 }];
  for (const c of [...CARS.map(c => c.id), 'nocar', '__proto__', null, 3]) for (const mods of [undefined, null, 'x', STOCK, { ...STOCK, lowered: true, wide: true }]) for (const raw of junk) for (const asked of [false, true]) {
    const o = cleanOutfit(c, raw, mods, { asked }); assert.deepEqual(Object.keys(o), ['rims', 'ride', 'interior', 'kit']); assert.ok(Number.isInteger(o.ride) && Math.abs(o.ride) <= 60, `${o.ride}`); assert.ok(o.kit === null || c === 'm4' && o.kit === 'apex'); assert.doesNotMatch(JSON.stringify(o), /<|NaN|onerror/); assert.deepEqual(cleanOutfit(c, copy(o), mods, { asked }), o, 'clean twice is clean once'); if (o.rims) { assert.equal(o.rims.style, 'duo-ten'); for (const e of ['front', 'rear']) assert.ok(corner(c, o.rims, e, partsOf(mods ?? {}, o, c)).R > .2); }
  }
  assert.deepEqual(cleanOutfit('m4', { rims: { style: 'from-a-newer-game', front: { size: 22 } } }).rims, null);
  assert.equal(cleanOutfit('svj', FULL).kit, null); assert.ok(isStock(cleanOutfit('m4', {}))); assert.ok(Object.isFrozen(STOCK_OUTFIT));
});

test('a car that wears nothing drives and rates exactly as it always has', () => {
  for (const c of CARS) for (const mods of [STOCK, DEFAULT_MODS[c.id], { ...STOCK, engine: 3, wide: true, wing: true, lowered: true, wheels: true, skirts: true, splitter: true }]) {
    const o = cleanOutfit(c.id, undefined, mods), now = fit(c, partsOf(mods, o, c.id), o.rims), was = fit(c, mods); assert.equal(partsOf(mods, o, c.id), mods); assert.deepEqual(now, was); assert.deepEqual(rate(now), rate(was)); assert.equal(now.mods, mods);
  }
});

test('saves: kept for every car, in the garage of whoever chose them, and old ones load as they were', () => {
  const old = settle({ name: 'Ann', mods: { m4: { engine: 3 } } }); for (const c of CARS) assert.deepEqual(old.outfits[c.id], { ...STOCK_OUTFIT });
  const again = o => settle(copy(o)), set = again(old); set.outfits.m4 = FULL; set.outfits.rx7 = { ride: -15 }; const back = again(set); assert.equal(back.outfits.m4.rims.style, 'duo-ten'); assert.equal(back.outfits.m4.kit, 'apex'); assert.equal(back.outfits.m4.ride, -20); assert.equal(back.outfits.rx7.ride, -15); assert.deepEqual(again(back).outfits, back.outfits);
  for (const bad of [null, 5, 'x', [], { m4: 5 }, { m4: { rims: 'x' } }]) assert.ok(isStock(settle({ outfits: bad }).outfits.m4));
  assert.equal(changeOwner(back, 'Bob'), false); assert.equal(back.outfits.m4.kit, 'apex', 'someone new starts from what stands here'); back.outfits.m4 = { ...STOCK_OUTFIT, ride: 10 };
  const later = again(back); assert.equal(changeOwner(later, 'Ann'), true); assert.equal(later.outfits.m4.kit, 'apex'); assert.equal(changeOwner(later, 'bob'), true); assert.equal(later.outfits.m4.kit, null); assert.equal(later.outfits.m4.ride, 10);
  // A garage put away by a version that knew no outfits comes back without one, and not with the one of whoever drove last.
  const g = again(later); delete g.garages['@ann'].outfits; assert.equal(changeOwner(g, 'Ann'), true); assert.ok(isStock(g.outfits.m4));
});

test('the ride height wanted is kept, and gives way for as long as there is no room for it', () => {
  const mods = { ...STOCK, lowered: true }, raw = { ...FULL, ride: -60 }, worn = cleanOutfit('m4', raw, mods), kept = cleanOutfit('m4', raw, mods, { asked: true }), room = rideRange('m4', worn, mods); assert.equal(kept.ride, -60); assert.equal(worn.ride, room.min); assert.ok(room.min > -60 && room.min <= 0 && room.why, JSON.stringify(room));
  for (const c of CARS) for (const m of [STOCK, mods]) for (const s of SETUPS) { const { rims, ride } = setup(c.id, s.id, null, m), o = cleanOutfit(c.id, { rims, ride }, m); assert.equal(o.ride, ride, `${c.id} ${s.id}`); assert.deepEqual(o.rims, rims, `${c.id} ${s.id}`); assert.ok(ride >= 0 || (c.nose - (m.lowered ? .035 : 0)) * 1000 + ride >= 27.9, /* a car whose own lowered suspension is lower than that already goes no further */ `${c.id} ${s.id}`); }
  assert.deepEqual(setup('m4', 'show'), setup('m4', 'show', null, STOCK));
});

test('ride height moves the body and its weight, at the rate the lowered suspension does', () => {
  for (const c of CARS) { const a = fit(c, { ...STOCK, lowered: true }), b = fit(c, { ...STOCK, ride: -35 }), up = fit(c, { ...STOCK, ride: 35 }), s = fit(c, STOCK); for (const k of ['drop', 'cgHeight', 'ride']) assert.ok(Math.abs(a[k] - b[k]) < 1e-9, k); assert.ok(up.cgHeight > s.cgHeight && up.drop < 0 && up.ride === s.ride); }
});

test('the kit stands in for the wing, the wide body, the skirts and the splitter, and makes room under the arches', () => {
  const mods = { ...STOCK, wide: true, wing: true, skirts: true, splitter: true, hood: true }, plain = spec('m4', STOCK), own = spec('m4', mods), kit = spec('m4', mods, { kit: 'apex' }); for (const k of kitOf('m4', 'apex').instead) assert.equal(kit.mods[k], false); assert.equal(kit.mods.hood, true); assert.equal(mods.wide, true, 'what was bought stays bought');
  assert.deepEqual({ ...spec('m4', STOCK, { kit: 'apex' }), mods: 0, mass: 0 }, { ...spec('m4', { ...mods, hood: false }, { kit: 'apex' }), mods: 0, mass: 0 }, 'the parts it replaces do nothing');
  assert.ok(kit.dragArea > plain.dragArea && kit.downforce > plain.downforce && kit.mass > plain.mass - 9 && kit.width > plain.width && Math.abs(kit.downforce - own.downforce) < .1); assert.ok(rate(kit).top < rate(plain).top);
  const wide = { style: 'duo-ten', ...stockEnds('m4') }; wide.front.width = 11.5; wide.rear.width = 12.5; const bare = flush('m4', cleanRims('m4', wide), 'rear', 0), kitted = flush('m4', cleanRims('m4', wide, kit.mods), 'rear', 0, kit.mods), out = r => r.rear.spacing + r.rear.width * 12.7; assert.ok(out(kitted) > out(bare) + 30, `${out(bare)} ${out(kitted)}`);
  const s = spec('m4', mods, { kit: 'apex', rims: fresh('m4', 'halo', kit.mods) }); assert.ok(s.tracks[0] > plain.track + .05); assert.ok(corner('m4', s.outfit.rims, 'front', s.mods).poke > -.012);
});

test('handling, class and sprint follow the tires', () => {
  const mods = STOCK, on = tire => spec('gt2rs', mods, { rims: { style: 'halo', front: { ...stockEnds('gt2rs').front, tire }, rear: { ...stockEnds('gt2rs').rear, tire } } }), street = on('street'), track = on('track'), drag = on('drag'), stock = spec('gt2rs', mods);
  assert.ok(Math.abs(rate(street).score - rate(stock).score) <= 3, `${rate(street).score} ${rate(stock).score}`); assert.ok(rate(track).score > rate(stock).score + 15); assert.ok(toSixty(drag) < toSixty(stock) - .05, `${toSixty(drag)} ${toSixty(stock)}`); assert.notEqual(toSixty(track), toSixty(stock));
});

test('new wheels go on without stopping or moving the car', () => {
  const mods = DEFAULT_MODS.m4, a = spec('m4', mods), b = spec('m4', mods, FULL), car = new Vehicle(a, flat), gas = { steer: .02, throttle: .6, brake: 0, handbrake: false }; for (let i = 0; i < 4 / STEP; i++) car.step(gas);
  const was = { v: car.vel.length(), gear: car.gear, rpm: car.rpm, x: car.pos.x, z: car.pos.z, low: car.pos.y - a.cgHeight, spin: car.wheels.map(w => w.spin) }; car.refit(b); assert.equal(car.vel.length(), was.v); assert.equal(car.gear, was.gear); assert.equal(car.rpm, was.rpm); assert.ok(Math.hypot(car.pos.x - was.x, car.pos.z - was.z) < .002); assert.ok(Math.abs(car.pos.y - b.cgHeight - was.low) < .002); assert.deepEqual(car.wheels.map(w => w.spin), was.spin); assert.ok(car.wheels.every((w, i) => w.tire === b.tires[i >> 1]));
  let top = 0, low = 9; for (let i = 0; i < 1 / STEP; i++) { car.step(gas); top = Math.max(top, Math.abs(car.vel.y)); low = Math.min(low, car.up.y); } assert.ok(top < .12 && low > .995, `hops at ${top} m/s, leans ${low}`); assert.ok(car.vel.length() > was.v);
  // Back again: the same car as one that never wore anything.
  car.refit(a); const fresh_ = new Vehicle(a, flat); for (const k of ['inertia', 'bias', 'dive', 'driven', 'loose', 'scrub', 'lazy', 'keen']) assert.deepEqual(car[k], fresh_[k], k);
});

test('friends: an outfit travels in few words and comes out the same', () => {
  assert.equal(packOutfit(STOCK_OUTFIT), undefined); assert.equal(packOutfit(undefined), undefined); assert.ok(isStock(cleanOutfit('m4', openOutfit(undefined)))); // an older game says nothing: the factory car
  for (const c of CARS) for (const mods of [STOCK, DEFAULT_MODS[c.id]]) { const o = cleanOutfit(c.id, { ...FULL, interior: Object.fromEntries(['main', 'insert', 'dash', 'wheel', 'carpet', 'roof', 'trim', 'belts', 'stitch'].map(z => [z, { color: 0xabcdef, material: 'leather' }])) }, mods), wire = JSON.stringify(packOutfit(o)); assert.ok(wire.length < 640, `${wire.length} characters`); assert.deepEqual(cleanOutfit(c.id, openOutfit(JSON.parse(wire)), mods), o); }
  for (const bad of [null, 3, 'x', [], { r: 5, h: 'x', i: 7, k: [] }, { r: [null, null, null, null, null, null, 3, 'x'] }, { r: Array(1e4).fill({}) }, { i: Object.fromEntries(Array.from({ length: 5000 }, (_, i) => [i, i])) }]) cleanOutfit('m4', openOutfit(bad), STOCK);
});

test('the kits of the game are the ones that were built', () => {
  for (const k of KITS) { for (const [from, to] of files(k.id)) assert.ok(readFileSync(from).equals(readFileSync(to)), `${to} is not what tools/widebody made: npm run kits`);
    const h = head(files(k.id)[0][1]), far = head(files(k.id)[1][1]); assert.equal(h.id, k.id); assert.equal(h.car, k.car); assert.ok(Math.abs(Math.min(...h.parts.map(p => p.lo[1])) - k.nose) < .004, 'nose in kits/list.js'); assert.deepEqual(far.cut.map(c => [c.part, c.tris, c.set]), h.cut.map(c => [c.part, c.tris, c.set])); }
});
test('the color of the tire letters is kept, cleaned and told to friends', () => {
  const as = v => cleanOutfit('m4', { rims: { style: 'duo-ten', letters: v } }); assert.equal(as(0x00ff88).rims.letters, 0x00ff88); assert.equal(as(0).rims.letters, 0); assert.equal(as('off').rims.letters, 'off');
  for (const v of [undefined, null, -1, 0x1000000, 1.5, 'red', {}, [], NaN, true]) assert.equal(as(v).rims.letters, null); for (const v of [0x00ff88, 'off', null]) assert.deepEqual(cleanOutfit('m4', openOutfit(JSON.parse(JSON.stringify(packOutfit(as(v)))))), as(v));
});
