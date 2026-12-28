// The Garage: what its card says, and where its camera stands. The page itself is looked at in a browser.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { CARS, DEFAULT_MODS, fit, STOCK } from '../src/cars.js';
import { card } from '../src/garagePage.js';
import { SETUPS, setup } from '../src/setups.js';
import { views } from '../src/showcase.js';
import { compare, describe } from '../src/tires.js';
import { DEFAULT_TUNE } from '../src/vehicle.js';
import { corner } from '../src/wheelFit.js';
import { KITS } from '../src/kits/list.js';
import { partsOf } from '../src/outfit.js';

const base = id => CARS.find(c => c.id === id), text = s => s.replace(/<[^>]+>/g, ' ').replace(/\s+/g, ' ');

test('the card of a stock car shows no gains and no losses, and says that it is stock', () => {
  for (const c of CARS) { const t = card(fit(c, STOCK), DEFAULT_TUNE); assert.ok(!/class="(gain|loss)"/.test(t), c.id); assert.match(text(t), /Stock Top speed/); assert.ok(!/NaN|undefined/.test(t), c.id); }
});
test('the card follows parts, rims and tuning, and its quick reckoning is close to the timed run', () => {
  const m4 = base('m4'), was = text(card(fit(m4, DEFAULT_MODS.m4), DEFAULT_TUNE)), time = t => +t.match(/0–60 mph (?:[+−][\d.]+ )?([\d.]+) s/)[1];
  assert.notEqual(was, text(card(fit(m4, DEFAULT_MODS.m4), { ...DEFAULT_TUNE, grip: 1.4 })));
  for (const s of SETUPS) { const spec = fit(m4, DEFAULT_MODS.m4, setup('m4', s.id, null, DEFAULT_MODS.m4).rims); card(fit(m4, DEFAULT_MODS.m4), DEFAULT_TUNE); const quick = time(text(card(spec, DEFAULT_TUNE, true))), full = time(text(card(spec, DEFAULT_TUNE))); assert.ok(Math.abs(quick - full) < .35, `${s.id}: ${quick} reckoned, ${full} timed`); }
});
test('the bars of the card are those of the tires', () => {
  const r = setup('gt2rs', 'track', null, STOCK).rims, a = describe('gt2rs', r, STOCK), b = compare(fit(base('gt2rs'), STOCK, r), fit(base('gt2rs'), STOCK)); a.forEach((x, i) => { assert.equal(x.value, b[i].value); assert.equal(x.stock, b[i].stock); assert.equal(x.text, b[i].text); });
});
test('every view stands where it should: outside the body, or in the cabin near the driver', () => {
  for (const c of CARS) { const s = fit(c, STOCK), all = views(s); for (const [k, v] of Object.entries(all)) {
    if (v.from) { assert.ok(Math.abs(v.from[0]) < s.width / 2 - .3 && v.from[1] < s.height && v.from[1] > .5, `${c.id} ${k}`); assert.ok(v.fov > 40 && v.fov < 90); }
    else { assert.ok(v.box[0] > .4 && v.box[1] > .3 && v.at[1] > .2 && v.at[1] < s.height, `${c.id} ${k}`); assert.ok(v.pitch > 0 && v.pitch < .8); } } }
});
test('the page of the menu has every place the Garage fills in', () => {
  const html = readFileSync(new URL('../index.html', import.meta.url), 'utf8'); for (const id of ['workshop', 'bay', 'garage', 'tuning', 'stage', 'bay-note', 'sightbar', 'sights', 'strip', 'card']) assert.equal(html.split(`id="${id}"`).length, 2, id);
});
test('the ready setups fill the arches of a kit too', () => {
  for (const k of KITS) { const mods = partsOf(DEFAULT_MODS[k.car], { kit: k.id }, k.car); for (const s of SETUPS) { const { rims } = setup(k.car, s.id, null, mods); for (const e of ['front', 'rear']) if (s.id !== 'drag' || e === 'rear') { const { poke } = corner(k.car, rims, e, mods); assert.ok(poke > -.018 && poke < .001, `${k.id} ${s.id} ${e}: ${(poke * 1000).toFixed(0)} mm`); } } }
});
