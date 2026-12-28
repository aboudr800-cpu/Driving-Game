// The rules of the workshop: every ready-made setup can be built on every car, both ends move together within both their limits, and a car never sinks into its tires or the road.
import test from 'node:test';
import assert from 'node:assert/strict';
import { CARS } from '../src/cars.js';
import { cleanRims, corner, limits, stockEnds } from '../src/wheelFit.js';
import { ENDS, RIDE, SETUPS, SLIDERS, between, both, flange, flush, fresh, gaps, rideLimits, setup, show, together } from '../src/setups.js';

const IDS = CARS.map(c => c.id), E = 1e-9;
test('every setup fits every car as it comes out, and looks like what it says', () => {
  for (const id of IDS) for (const s of SETUPS) {
    const { rims, ride } = setup(id, s.id), say = `${id} ${s.id}`; assert.deepEqual(cleanRims(id, rims), rims, say); assert.equal(rims.style, s.style); assert.ok(ride >= rideLimits(id, rims).min && ride <= RIDE.max, say);
    for (const e of ENDS) { const c = corner(id, rims, e); assert.ok(c.poke <= .001, `${say} pokes ${c.poke}`); assert.ok(c.clear.inner >= -E && c.clear.brake >= .004 - E, say); }
    const keep = { style: 'lace', face: 'gold', caliper: 'red' }, k = setup(id, s.id, keep).rims; assert.equal(k.style, 'lace'); assert.equal(k.face, 'gold'); assert.equal(k.rear.tire, rims.rear.tire);
  }
  for (const id of IDS) { const show = setup(id, 'show'), street = setup(id, 'street'); assert.ok(show.ride <= street.ride, id); assert.ok(show.rims.front.camber < street.rims.front.camber); assert.equal(setup(id, 'drag').rims.rear.tire, 'drag'); }
});
test('new rims fill the arches without standing out of them', () => { for (const id of IDS) { const r = fresh(id, 'halo'); for (const e of ENDS) { const c = corner(id, r, e), l = limits(id, r, e); assert.ok(c.poke <= .001 && (c.poke > -.0082 || r[e].spacing === l.spacing.max), `${id} ${e} ${c.poke}`); } } });
test('both ends together: the distance stays, and the first to stop stops both, with its reason', () => {
  for (const id of IDS) { const r = setup(id, 'street').rims, f = limits(id, r, 'front'), b = limits(id, r, 'rear'); for (const k of SLIDERS) { const apart = r.rear[k] - r.front[k], t = together(f[k], b[k], apart); assert.ok(t.min <= r.front[k] + E && t.max >= r.front[k] - E, `${id} ${k}`);
    for (const v of [t.min, t.max]) for (const [e, w, l] of [['front', v, f], ['rear', v + apart, b]]) assert.ok(w >= l[k].min - E && w <= l[k].max + E, `${id} ${k} ${e} ${w}`); } }
  assert.deepEqual(together({ min: 0, max: 9, whyMax: 'The tire would touch the arch' }, { min: 1, max: 9 }, 2), { min: 0, max: 7 }); assert.equal(together({ min: 0, max: 5, whyMax: 'The tire would touch the arch' }, { min: 0, max: 9 }, 0).whyMax, 'Front: the tire would touch the arch');
});
test('ride height: flush tires hold the arches up, tucked ones let the car down, and no nose touches the road', () => {
  for (const { id, nose } of CARS) { let r = cleanRims(id, { style: 'halo', ...stockEnds(id) }); for (const e of ENDS) r = flush(id, r, e, 5); const out = rideLimits(id, r).min; assert.ok(out <= 0 && out >= -60); for (const e of ENDS) if (corner(id, r, e).poke > 0) assert.ok(out >= -Math.max(0, corner(id, r, e).gap) * 1000 - 1, id); for (const e of ENDS) r = flush(id, r, e, -12); const l = rideLimits(id, r); assert.ok(l.min <= out && l.min >= -(nose - .028) * 1000 - 1e-6, id); if (l.min > RIDE.min) assert.match(l.why, /^The /); }
});
test('the metal of a rim never goes up through an arch: no setup, on no car, comes down further than its rims allow', () => {
  for (const id of IDS) for (const s of SETUPS) { const { rims, ride } = setup(id, s.id); for (const e of ENDS) { const c = corner(id, rims, e); assert.ok(-ride <= c.drop * 1000 + 1e-6, `${id} ${s.id} ${e}`); if (id === 'rx7' || id === 'mclaren' && e === 'front') assert.ok(flange(c) - ride / 1000 <= -.0029, `${id} ${s.id} ${e}: these arches are filled in behind their edge`); } }
  assert.ok(setup('rx7', 'show').ride <= -20, 'show stance is still low'); const r = flush('rx7', cleanRims('rx7', { style: 'halo', front: { size: 21, width: 10, camber: -4 }, rear: { size: 18, width: 11 } }), 'front', -12), l = rideLimits('rx7', r); assert.ok(l.min >= -corner('rx7', r, 'front').drop * 1000 - 1e-6 && l.why);
});
test('both ends together after any change: the handle stands between the limits, and an end at the end of its range says so', () => {
  for (const id of IDS) for (const rims of [...SETUPS.map(s => setup(id, s.id).rims), ...['halo', 'terrace', 'turbofan'].map(s => fresh(id, s))]) { const f = limits(id, rims, 'front'), b = limits(id, rims, 'rear'); for (const k of SLIDERS) { const apart = rims.rear[k] - rims.front[k], t = together(f[k], b[k], apart, k); assert.ok(t.min <= rims.front[k] + E && t.max >= rims.front[k] - E, `${id} ${k}`); if (t.max < f[k].max - E) assert.ok(t.whyMax, `${id} ${k} stops at ${t.max} without a word`); if (t.min > f[k].min + E) assert.ok(t.whyMin, `${id} ${k} stops at ${t.min} without a word`); } }
  assert.equal(together({ min: 7, max: 14 }, { min: 7, max: 14 }, 4, 'width').whyMax, 'Rear: already at the widest, 14 in. Set the ends apart to go further');
});
test('the row for the arch and the note below it say the same', () => {
  for (const id of IDS) for (const e of ENDS) for (let v = -10; v <= 60; v += 1) { const r = cleanRims(id, { style: 'halo', ...stockEnds(id), [e]: { ...stockEnds(id)[e], spacing: v } }), c = corner(id, r, e), [arch] = gaps(c, id, e), says = c.notes.join(); assert.equal(/flush/.test(says), arch.text === 'Flush', says + ' / ' + arch.text); assert.equal(/Show stance/.test(says), arch.state === 'show', says + ' / ' + arch.text); if (e === 'front') assert.equal(/rub at full lock/.test(says), gaps(c, id, e).at(-1).state === 'over'); }
});
test('what is written: signs, units and one text for two ends', () => {
  assert.equal(show.spacing(12), '+12 mm'); assert.equal(show.spacing(-3), '-3 mm'); assert.equal(show.camber(-3.2), '-3.2°'); assert.equal(show.camber(0), '0°'); assert.equal(show.width(10.5), '10.5 in'); assert.equal(both('20 in', '21 in'), '20 / 21 in'); assert.equal(both('-3.0°', '-2.0°'), '-3.0 / -2.0°'); assert.equal(both('20 in', '20 in'), '20 in');
  for (const id of IDS) for (const s of SETUPS) { const { rims } = setup(id, s.id); for (const e of ENDS) for (const g of gaps(corner(id, rims, e), id, e)) assert.ok(['ok', 'close', 'over', 'show'].includes(g.state) && !/undefined|NaN|—|–/.test(g.text), g.text); }
  const a = [{ value: 40, text: '1.20 g' }], b = [{ value: 50, text: '1.30 g' }]; assert.deepEqual(between(a, b, 0)[0], a[0]); assert.deepEqual(between(a, b, -35)[0], b[0]); assert.equal(between([{ value: 1, text: '0-60 in 3.6 s' }], [{ value: 1, text: '0-60 in 3.8 s' }], -17.5)[0].text, '0-60 in 3.7 s');
  for (const s of SETUPS) assert.ok(!/[—–]|tyre|colour/.test(s.note + s.name));
});
