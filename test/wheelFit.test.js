// What fits under each car: every combination of settings that is let through can be built, and the sliders stop where something would touch.
import test from 'node:test';
import assert from 'node:assert/strict';
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { CARS } from '../src/cars.js';
import { RIM_LIMITS, SHOW, TIRES, cleanRims, corner, limits, stockEnds } from '../src/wheelFit.js';

const IDS = CARS.map(c => c.id), ENDS = ['front', 'rear'], SLIDERS = ['size', 'width', 'concave', 'spacing', 'camber', 'stretch'], E = 1e-9, near = (a, b, d, say) => assert.ok(Math.abs(a - b) <= d, `${say ?? ''} ${a} is not within ${d} of ${b}`);
const dir = new URL('../src/', import.meta.url), unpack = f => { const b = gunzipSync(readFileSync(new URL(f, dir))), buf = b.buffer.slice(b.byteOffset, b.byteOffset + b.byteLength), n = new DataView(buf).getUint32(0, true); return { buf, base: 4 + n, head: JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 4, n))) }; };
const FILES = existsSync(new URL('rims/', dir)) ? readdirSync(new URL('rims/', dir)).filter(f => f.endsWith('.bin') && f !== 'caliper.bin') : [], NAMES = FILES.length ? FILES.map(f => f.slice(0, -4)) : ['duo-ten'];
let seed = 7; const rnd = () => (seed = seed * 16807 % 2147483647) / 2147483647, pick = l => l[Math.floor(rnd() * l.length)], within = ({ min, max }, over = 0) => min + (max - min) * (rnd() * (1 + 2 * over) - over);
const some = over => ({ style: rnd() < .1 ? null : pick(NAMES), ...Object.fromEntries(ENDS.map(e => [e, Object.fromEntries([...SLIDERS.map(k => [k, within(RIM_LIMITS[k], over)]), ['tire', pick(TIRES).id]].filter(() => rnd() < .9))])) });
const parts = () => rnd() < .5 ? undefined : { wide: rnd() < .5, lowered: rnd() < .5 };
const numbers = (o, at = '') => { for (const [k, v] of Object.entries(o)) if (typeof v === 'number') assert.ok(Number.isFinite(v), `${at}${k} is ${v}`); else if (v && typeof v === 'object') numbers(v, `${at}${k}.`); };

test('every car is known, with the size of its own tires', () => {
  for (const { id, wheelRadius } of CARS) { const { head } = unpack(`models/${id}.bin`), k = wheelRadius / head.rear.radius; for (const [e, w] of [['front', head.front], ['rear', head.rear]]) near(corner(id, null, e).R, w.radius * k, .0002, `${id} ${e}`); }
});

test('the car as it came is inside its own limits and touches nothing', () => {
  for (const id of IDS) { const own = stockEnds(id), all = cleanRims(id, {}); assert.equal(all.style, null); for (const e of ENDS) {
    assert.deepEqual(all[e], own[e]); assert.deepEqual(cleanRims(id, { style: 'duo-ten' })[e], own[e]); const c = corner(id, null, e), l = limits(id, null, e); assert.deepEqual(corner(id, {}, e), c); assert.deepEqual(corner(id, { front: own.front, rear: own.rear }, e), c);
    for (const k of SLIDERS) assert.ok(l[k].min <= own[e][k] && own[e][k] <= l[k].max, `${id} ${e} ${k}: ${own[e][k]} is not in ${l[k].min}..${l[k].max}`);
    assert.ok(c.poke <= 0 && c.poke > -.04, `${id} ${e} pokes ${c.poke}`); assert.ok(c.clear.inner >= 0 && c.clear.brake >= .004 - E); assert.ok(c.spacing === undefined && c.x > .7 && c.x < .9); if (e === 'front') assert.ok(c.clear.steer >= 0 && c.lock >= .6 - E);
  } }
});

test('thousands of random settings come out buildable, unchanged by a second cleaning, and inside the limits shown', () => {
  for (let i = 0; i < 4000; i++) {
    const id = pick(IDS), raw = some(i % 3 ? .1 : 2), mods = parts(), r = cleanRims(id, raw, mods); assert.deepEqual(cleanRims(id, r, mods), r); assert.deepEqual(cleanRims(id, JSON.parse(JSON.stringify(r)), mods), r);
    for (const e of ENDS) {
      const c = corner(id, r, e, mods), say = `${id} ${e} ${JSON.stringify(r)} ${JSON.stringify(mods)}`; numbers(c); assert.deepEqual(corner(id, raw, e, mods), c);
      assert.ok(c.clear.arch >= -SHOW - E, 'arch ' + say); assert.ok(c.clear.inner >= -E, 'inner ' + say); assert.ok(c.clear.brake >= .004 - E, `brake ${c.clear.brake} ` + say); assert.ok(c.brake.scale > .7 && c.brake.scale < 1.1); assert.equal(c.poke, -c.clear.arch);
      assert.equal(c.R, corner(id, null, e).R); near(c.R - c.tireWall, c.rimR, E); assert.ok(c.tireWall >= .0357, 'wall ' + say); near(c.face - c.depth, c.hub, E); assert.ok(c.hub < c.face + .005 && c.face < c.lip); for (const n of c.notes) { assert.ok(n.length < 70 && !/[—–]|tyre|colour/.test(n), n); }
      if (i % 8 === 0) { const l = limits(id, r, e, mods); numbers(l); for (const k of SLIDERS) {
        assert.ok(l[k].min <= r[e][k] + E && r[e][k] <= l[k].max + E, `${k} ${JSON.stringify(l[k])} ` + say);
        for (const v of [l[k].min, l[k].max]) { const t = { ...r, [e]: { ...r[e], [k]: v } }; assert.deepEqual(cleanRims(id, t, mods), t, k + ' ' + say); }
        for (const [v, why] of [[l[k].min - RIM_LIMITS[k].step, l[k].whyMin], [l[k].max + RIM_LIMITS[k].step, l[k].whyMax]]) { const t = { ...r, [e]: { ...r[e], [k]: v } }; assert.notDeepEqual(cleanRims(id, t, mods), t); if (why) assert.match(why, /^The .* would [a-z ]+$/); else assert.ok(k === 'size' || v < RIM_LIMITS[k].min || v > RIM_LIMITS[k].max, `${k} stops at ${v} without a reason, ` + say); }
      } }
    }
  }
});

test('more spacing stands out further, a wider rim reaches both ways, and a leaning wheel takes its top in', () => {
  for (const id of IDS) for (const e of ENDS) {
    const at = o => corner(id, { style: 'duo-ten', [e]: { ...stockEnds(id)[e], concave: 1, ...o } }, e), run = (k, step, f) => { const l = limits(id, { style: 'duo-ten' }, e)[k]; let was; for (let v = l.min; v <= l.max + E; v += step) { const c = at({ [k]: v }); if (was) f(was, c, `${id} ${e} ${k} ${v}`); was = c; } };
    run('spacing', 1, (a, b, s) => { near(b.poke - a.poke, .001, 1e-6, s); near(b.clear.inner - a.clear.inner, .001, 1e-6, s); assert.ok(b.depth >= a.depth - E, s); });
    run('width', .5, (a, b, s) => { assert.ok(b.poke > a.poke + .006 && b.clear.inner < a.clear.inner - .006, s); near(b.x, a.x, E); assert.ok(b.depth >= a.depth - E, s); });
    run('camber', .1, (a, b, s) => { assert.ok(b.poke > a.poke && b.clear.inner > a.clear.inner, s); });
    run('stretch', .05, (a, b, s) => { assert.ok(b.tireWidth < a.tireWidth && b.poke <= a.poke + E, s); });
    run('size', 1, (a, b, s) => { assert.ok(b.tireWall < a.tireWall && b.brake.scale >= a.brake.scale && b.R === a.R, s); });
    let was = -1; for (let v = 0; v <= 1.001; v += .05) { const c = at({ concave: v }); assert.ok(c.depth > was, `${id} ${e}: not deeper at ${v}`); was = c.depth; } assert.ok(at({ concave: 0 }).depth < .0061); assert.ok(was > .028, `${id} ${e} ends at ${was}`);
  }
});

test('the body parts a player can fit count: a wide body stands further out, a lowered one leaves less air, a kit makes room', () => {
  for (const id of IDS) for (const e of ENDS) { const a = corner(id, null, e), w = corner(id, null, e, { wide: true }), l = corner(id, null, e, { lowered: true }), k = corner(id, null, e, { flare: [.05, .06] }); assert.ok(w.x >= a.x - .002 && w.poke <= SHOW); near(a.gap - l.gap, .035, E); near(a.poke - k.poke, e === 'front' ? .05 : .06, E); }
  assert.ok(limits('rx7', null, 'rear', { flare: [.05, .05] }).spacing.max >= limits('rx7', null, 'rear').spacing.max + 40);
});

test('the metal of a rim stays behind the bodywork, and off the road', () => {
  // Two settings that once cut through the RX-7's painted fenders without a word, and how the limits say so.
  for (const [end, bad] of [['front', { size: 21, width: 12, spacing: 37, camber: -10.8, stretch: .3 }], ['rear', { size: 21, width: 12.5, spacing: 52, camber: -13.2, stretch: .3 }]]) { const r = cleanRims('rx7', { style: 'lace', [end]: bad }); assert.ok(r[end].spacing < bad.spacing - 8, JSON.stringify(r[end])); assert.match(JSON.stringify(limits('rx7', r, end)), /The rim would touch the arch/); }
  const big = { style: 'halo', front: { ...stockEnds('rx7').front, size: 18, width: 11, camber: -9, spacing: 34 } }; assert.deepEqual(cleanRims('rx7', big).front, { ...big.front, concave: .7 }); assert.match(JSON.stringify(limits('rx7', big, 'front').size), /"max":(18|19|20),.*The rim would touch the arch/);
  let near = 0; for (let i = 0; i < 3000; i++) { const id = pick(IDS), r = cleanRims(id, { style: 'halo', front: { size: 23, width: within(RIM_LIMITS.width), spacing: within(RIM_LIMITS.spacing), camber: within(RIM_LIMITS.camber), stretch: rnd() } }), c = corner(id, r, 'front'), f = c.rimR + .0118, z = c.rimWidth / 2 + .0075, a = -c.camber;
    const low = c.R - f * Math.cos(a) - z * Math.sin(a); assert.ok(low >= .008 - E, `${id} scrapes the road: ${low} ${JSON.stringify(r.front)}`); if (low < .011) near++;
    const over = f * Math.cos(a) + z * Math.sin(a) - c.R - c.gap; if (over > .008) { const plain = corner(id, null, 'front'), lip = plain.x + plain.clear.arch + plain.tireWidth / 2, out = c.x + z * Math.cos(a) - f * Math.sin(a); assert.ok(out < lip + .004, `${id}: the rim is ${over} above the edge of the arch and ${out - lip} outside it`); } }
  assert.ok(near > 20, 'some do come as low as they may'); const l = limits('nismo', cleanRims('nismo', { style: 'halo', rear: { size: 21, width: 13, camber: -7, spacing: 10 } }), 'rear'); assert.equal(l.camber.whyMin, 'The rim would touch the road');
  for (const id of IDS) for (const e of ENDS) { const c = corner(id, null, e); assert.ok(c.drop > .05, `${id} ${e}`); } assert.ok(corner('rx7', { style: 'halo', front: { ...stockEnds('rx7').front, size: 21, width: 10, camber: -8, spacing: 26 } }, 'front').drop < .04, 'big rims hold the RX-7 up');
});

test('nothing that comes from outside breaks it', () => {
  const bad = [undefined, null, 0, 1, NaN, 'x', '20', true, [], [1, 2], () => 1, Symbol('x'), 10n, new Date(NaN)];
  for (const id of [undefined, null, 'nope', '__proto__', 'constructor', 7, {}]) { assert.equal(cleanRims(id, { style: 'duo-ten' }), null); assert.equal(corner(id, null, 'front'), null); assert.equal(limits(id, null, 'front'), null); assert.equal(stockEnds(id), null); }
  for (const v of bad) if (v === null || typeof v !== 'object' || Array.isArray(v)) { assert.equal(cleanRims('m4', v), null); assert.ok(corner('m4', v, 'rear').R > .3); assert.ok(limits('m4', v, v).width.max > 9); }
  const own = stockEnds('svj'); for (const v of bad) { const r = cleanRims('svj', { style: v, face: v, barrel: v, lip: v, caliper: v, bolts: v, letters: v, front: v, rear: { size: v, width: v, concave: v, spacing: v, camber: v, tire: v, stretch: v }, more: v }, v); numbers(r); assert.deepEqual(r.front, own.front); assert.equal(r.style, null); assert.deepEqual(Object.keys(r), ['style', 'face', 'barrel', 'lip', 'caliper', 'bolts', 'letters', 'front', 'rear']); assert.deepEqual(Object.keys(r.rear), Object.keys(own.rear)); }
  for (const v of [1e308, -1e308, Infinity, -Infinity, 5e-324, -0]) for (const id of IDS) { const all = Object.fromEntries(SLIDERS.map(k => [k, v])), r = cleanRims(id, { style: 'lace', front: all, rear: all }); for (const e of ENDS) { numbers(r[e]); assert.ok(corner(id, r, e).clear.arch >= -SHOW - E); for (const k of SLIDERS) assert.ok(!Object.is(r[e][k], -0), k); } assert.deepEqual(cleanRims(id, r), r); }
  for (const s of ['__proto__', 'constructor', 'toString', '../x', 'nope']) { const r = cleanRims('m4', { style: s, face: s }); assert.equal(r.style, null); assert.equal(r.face, s === 'nope' ? 'nope' : null); }
  const r = cleanRims('m4', { style: 'atlas', face: 'satin-black', lip: 0xff00aa, caliper: '#d01020', bolts: 0x1000000, barrel: 'a b' }); assert.deepEqual([r.face, r.lip, r.caliper, r.bolts, r.barrel], ['satin-black', 0xff00aa, '#d01020', null, null]);
});

// The real metal: every face as it was forged, bent as the kit bends it, against the real calipers. Both are looked at in rings of 2 mm, which takes up to 2 mm off the true air of 4.
test('no style of rim touches the brake, on any car', { skip: !FILES.length || !existsSync(new URL('rims/caliper.bin', dir)) }, () => {
  const xyz = ({ buf, base }, p) => { const raw = new Uint16Array(buf, base + p.pos, p.verts * 4), out = new Float32Array(p.verts * 3); for (let i = 0; i < p.verts; i++) for (let k = 0; k < 3; k++) out[i * 3 + k] = p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k]; return out; };
  const cal = unpack('rims/caliper.bin'), front = {}; for (const e of ENDS) { const pos = xyz(cal, cal.head[e]), top = front[e] = new Map(); for (let i = 0; i < pos.length; i += 3) { const k = Math.round(Math.hypot(pos[i], pos[i + 1]) / .002); top.set(k, Math.max(top.get(k) ?? -9, pos[i + 2])); } }
  for (const f of FILES) {
    const file = unpack('rims/' + f), h = file.head; assert.equal(cleanRims('m4', { style: h.id }).style, h.id, `${h.id} is missing from STYLES in wheelFit.js`); const pos = xyz(file, h.parts.face), low = new Float32Array(200).fill(9); // the innermost metal at every 2 mm of the drawing, as what is left of it when the curve is taken away
    const curve = r => (1 - Math.min(1, Math.max(0, (r - h.r0) / (h.r1 - h.r0)))) ** h.p; for (let i = 0; i < pos.length; i += 3) { const r = Math.hypot(pos[i], pos[i + 1]), k = Math.round(r / .002); low[k] = Math.min(low[k], pos[i + 2] + h.depth * curve(r)); }
    for (const id of IDS) for (const e of ENDS) for (const [size, spacing, concave] of [[17, 0, 1], [20, -10, 1], [20, 0, .5], [23, 30, 1]]) {
      const c = corner(id, { style: h.id, [e]: { ...stockEnds(id)[e], size, spacing, concave } }, e), g = (.2625 - .07 + c.rimR - .254) / (.2625 - .07); if (!h.multi) near(c.lip - c.face, h.inset, .0001, h.id);
      for (const [k, z] of front[e]) { const r = .07 + (k * .002 * c.brake.scale - .07) / g; for (const q of [Math.floor(r / .002), Math.ceil(r / .002)]) if (low[q] < 9) { const air = c.face + low[q] - c.depth * curve(r) - (c.brake.z + z); assert.ok(air > .002, `${h.id} on ${id} ${e}, ${size} in, spacing ${spacing}: ${(air * 1000).toFixed(1)} mm at ${k * 2} mm`); } }
      assert.ok(.2146 * c.brake.scale < .07 + (.224 - .07) * g - .0035, 'the caliper would touch the barrel');
    }
    // And where the panel says that the brake sets the depth, it does: at full concave the drawn metal ends 4 to 8 mm (up to 12 for one that is full of holes) in front of the drawn caliper, of the bolts on its disc or, at the roots of the spokes, of the hat between them.
    for (const id of IDS) for (const e of ENDS) { const c = corner(id, { style: h.id, [e]: { ...stockEnds(id)[e], concave: 1 } }, e), g = (.2625 - .07 + c.rimR - .254) / (.2625 - .07); let air = 9, by = 0; const see = (at, z) => { const r = .07 + (at * c.brake.scale - .07) / g, q = Math.round(r / .002); if (low[q] < 9) { const a = c.face + low[q] - c.depth * curve(r) - c.brake.z - z; if (a < air) { air = a; by = at; } } };
      for (const [k, z] of front[e]) see(k * .002, z); for (let r = .106; r < .12; r += .002) see(r, .0262); for (let r = .072; r < .086; r += .002) see(r, .012); assert.ok(air > (by < .1 ? -.001 : .002), `${h.id} on ${id} ${e}: ${(air * 1000).toFixed(1)} mm at ${by}`); if (c.notes.some(n => /^The brake sets/.test(n))) assert.ok(air < .013, `${h.id} on ${id} ${e}: ${(air * 1000).toFixed(1)} mm at ${by} are left, so it could be deeper`); }
  }
});
test('the tire goes up behind the fender: the bodywork above each opening is known, with and without a kit', () => {
  for (const id of IDS) for (const e of ENDS) { const { well } = corner(id, null, e); assert.equal(well.length, 4); assert.ok(well[0] > .82 && well[0] < 1.05 && well[1] <= well[0] + .012 && well[1] > .8, `${id} ${e} ${well}`); assert.deepEqual(well.slice(2), [0, 0]); }
  const k = corner('m4', null, 'front', { flare: [.043, .050], arch: [[.035, .3655], [.035, .3655]] }).well; assert.ok(k[0] > 1.03); assert.deepEqual(k.slice(2), [.035, .3655]);
});
