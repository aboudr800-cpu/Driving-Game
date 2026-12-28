// The rules of the workshop that are plain numbers, so that the tests can run them: how low a car can sit, moving both ends together, the ready-made setups, and how it all reads.
// Settings are those of wheelFit.js (inches, millimetres, degrees); `ride` is how many millimetres the body stands above (+) or below (-) where the factory put it.
import { CARS } from './cars.js';
import { kitOf } from './kits/list.js';
import { RIM_LIMITS, cleanRims, corner, limits, stockEnds } from './wheelFit.js';

export const ENDS = ['front', 'rear'], SLIDERS = ['size', 'width', 'concave', 'spacing', 'camber', 'stretch'], RIDE = { min: -60, max: 40, step: 1 };
const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), tidy = (x, step) => Math.round(Math.round(x / step) * step * 1000) / 1000 + 0;

// How far the body can come down. A tire that stands inside the arch goes up into it; one that is flush carries the arch on its shoulder. The metal of the rim gives way to nothing: how far it may go up behind the edge of the arch, corner() knows (`drop`).
// FILLED_IN: cars whose arches are filled in right behind their edge, front and rear. There the highest point of the flange has to stay under the edge itself, by this much.
const TUCK = -.006, ROOM = .075, GROUND = .028, FILLED_IN = { rx7: [.004, .004], mclaren: [.004, null] };
// How far the highest point of the rim's flange lies above the edge of the arch while the body stands at its factory height (below 0: under it).
export const flange = c => (c.rimR + .0118) * Math.cos(c.camber) + (c.rimWidth / 2 + .0075) * Math.abs(Math.sin(c.camber)) - c.R - c.gap;
const low = (carId, c, e) => { const under = FILLED_IN[carId]?.[ENDS.indexOf(e)]; return Math.max(-Math.floor(c.drop * 1000 + 1e-6), under == null ? -99 : (flange(c) + under) * 1000); }; // the lowest the metal lets the body come, mm
// `mods`, here and below: the parts fitted, as in wheelFit.js. The height then counts from where the car stands with them.
export function rideLimits(carId, rims, mods) {
  const down = mods?.lowered === true ? .035 : 0, nose = (kitOf(carId, mods?.kit) ?? CARS.find(c => c.id === carId)).nose - down, out = { min: RIDE.min + down * 1000, max: RIDE.max }, stop = (mm, why) => { if (Math.ceil(mm - 1e-9) > out.min) { out.min = Math.min(0, Math.ceil(mm - 1e-9)) + 0; out.why = why; } };
  stop(-(nose - GROUND) * 1000, 'The nose would touch the road'); for (const e of ENDS) { const c = corner(carId, rims, e, mods); stop(-(c.gap + (c.poke < TUCK ? ROOM : 0)) * 1000, `The ${e} arches would sit on the tires`); if (rims?.style) stop(low(carId, c, e), `The ${e} rims would touch the arches`); } return out;
}

// One slider for both ends: it shows the front, and the rear keeps its distance `apart` from it. It stops as soon as either end has to.
// `k`: which slider it is, so that an end that has simply come to the end of its own range can say so.
const MOST = { size: ['smallest', 'largest'], width: ['narrowest', 'widest'], concave: ['flattest', 'deepest'], spacing: ['furthest in', 'furthest out'], camber: ['most it can lean', 'most upright'], stretch: ['least stretch', 'most stretch'] };
export function together(front, rear, apart, k) {
  const out = { min: Math.max(front.min, rear.min - apart), max: Math.min(front.max, rear.max - apart) }; const why = (m, better) => { const f = front[m], r = rear[m] - apart, e = better(f, r) ? ['Front', front] : ['Rear', rear], w = e[1][m === 'min' ? 'whyMin' : 'whyMax']; if (w) return `${e[0]}: ${w[0].toLowerCase()}${w.slice(1)}`; if (k && e[1] === rear && Math.abs(f - r) > 1e-9) return `Rear: already at the ${MOST[k][+(m === 'max')]}, ${show[k](rear[m])}. Set the ends apart to go further`; };
  const a = why('min', (f, r) => f >= r), b = why('max', (f, r) => f <= r); if (a) out.whyMin = a; if (b) out.whyMax = b; if (out.min > out.max) out.min = out.max; return out;
}

// Moves the wheels of one end out or in until the tire stands `poke` mm past the arch, or as near to that as fits.
export function flush(carId, rims, end, poke, mods) { const c = corner(carId, rims, end, mods), l = limits(carId, rims, end, mods).spacing, s = clamp(tidy(rims[end].spacing + poke - c.poke * 1000, 1), l.min, l.max); return { ...rims, [end]: { ...rims[end], spacing: s } }; }

export const SETUPS = [
  { id: 'street', name: 'Street', note: 'Filled arches, a little lower, easy to live with', style: 'duo-ten', look: { face: 'brushed' }, ride: -15, poke: [-7, -7], end: (o, i) => ({ size: o.size, width: o.width, concave: .85, camber: i ? -1 : -1.2, tire: 'street', stretch: 0 }) },
  { id: 'track', name: 'Track', note: 'Slicks on wide, light rims, and camber for the corners', style: 'track-six', look: { face: 'bronze', bolts: 'red' }, ride: -22, poke: [-7, -7], end: (o, i) => ({ size: Math.max(18, o.size - 1), width: o.width + .5, concave: .6, camber: i ? -2.2 : -3.2, tire: 'track', stretch: 0 }) },
  { id: 'drift', name: 'Drift', note: 'Lots of front camber and tires that let go gently', style: 'split-seven', look: { lip: 'polished' }, ride: -18, poke: [-7, -7], end: (o, i) => ({ size: 18, width: i ? o.width : Math.max(9.5, o.width), concave: .9, camber: i ? -1.5 : -5.5, tire: 'drift', stretch: i ? .1 : .35 }) },
  { id: 'drag', name: 'Drag', note: 'Skinny fronts, and tall soft rears that bite off the line', style: 'beadlock', look: {}, ride: 0, poke: [-12, -5], end: (o, i) => i ? { size: 17, width: Math.max(10, o.width), concave: .6, camber: 0, tire: 'drag', stretch: 0 } : { size: 18, width: 7, concave: .4, camber: 0, tire: 'street', stretch: 0 } },
  { id: 'show', name: 'Show stance', note: 'Big, deep, stretched, leaning in and as low as it goes', style: 'terrace', look: { face: 'polished', lip: 'chrome', barrel: 'polished' }, ride: -60, low: 26, poke: [-7, -7], end: (o, i) => ({ size: 22, width: o.width + (i ? 1 : .5), concave: 1, camber: i ? -7 : -8, tire: 'street', stretch: .9 }) },
];
// The settings of a ready-made setup on this car. `keep`: the rims and colours the player has; then only sizes, stance and tires change.
export function setup(carId, id, keep = null, mods) {
  const s = SETUPS.find(s => s.id === id), own = stockEnds(carId), down = mods?.lowered === true ? 35 : 0, look = keep?.style ? { style: keep.style, face: keep.face, lip: keep.lip, barrel: keep.barrel, bolts: keep.bolts, caliper: keep.caliper, letters: keep.letters ?? null } : { style: s.style, ...s.look, caliper: keep?.caliper ?? null, letters: keep?.letters ?? null };
  const ends = Object.fromEntries(ENDS.map((e, i) => { const x = s.end(own[e], i); return [e, { ...x, spacing: 0, size: clamp(x.size, 15, 23), width: clamp(x.width, RIM_LIMITS.width.min, RIM_LIMITS.width.max) }]; }));
  let rims = cleanRims(carId, { ...look, ...ends }, mods); const sit = () => { ENDS.forEach((e, i) => { rims = flush(carId, rims, e, s.poke[i], mods); }); rims = cleanRims(carId, rims, mods); }; sit();
  // Under the arches of a kit the usual width can end far inside them, with the spacers at their longest: then a wider rim fills them, as whoever fits such a kit would do. The skinny fronts for the drag strip stay skinny.
  if (mods?.flare) ENDS.forEach((e, i) => { if (id === 'drag' && !i) return; for (let n = 0; n < 6 && rims[e].width < 13.5 && corner(carId, rims, e, mods).poke * 1000 < s.poke[i] - 4; n++) { rims = cleanRims(carId, { ...rims, [e]: { ...rims[e], width: rims[e].width + .5 } }, mods); sit(); } });
  if (s.low) for (const e of ENDS) while (rims[e].size > 18 && low(carId, corner(carId, rims, e, mods), e) > down - s.low) { rims = cleanRims(carId, { ...rims, [e]: { ...rims[e], size: rims[e].size - 1 } }, mods); sit(); } // a rim too big for the arch would hold the car up: rather a smaller one, and low
  return { rims, ride: Math.max(s.ride + down, rideLimits(carId, rims, mods).min) };
}
// How new rims go on a car: its own sizes, moved out until they fill the arches, with just enough room to lower the car over them.
export function fresh(carId, style, mods) { let r = cleanRims(carId, { style, ...stockEnds(carId) }, mods); for (const e of ENDS) r = flush(carId, { ...r, [e]: { ...r[e], concave: .85 } }, e, -7, mods); return cleanRims(carId, r, mods); }

// ---- How it reads.
const sign = v => v > 0 ? '+' + v : v < 0 ? '-' + -v : '0', trim = v => String(tidy(v, .1));
export const show = { size: v => `${v} in`, width: v => `${trim(v)} in`, spacing: v => `${sign(v)} mm`, camber: v => `${v ? '-' + (-v).toFixed(1) : '0'}°`, stretch: v => v ? `${Math.round(v * 100)}%` : 'None', concave: v => `${Math.round(v * 100)}%`, ride: v => v ? `${sign(v)} mm` : 'Factory' };
// Both ends in one short text, or only one when they are the same.
export const both = (a, b) => a === b ? a : a.replace(/ ?(in|mm|%|°)$/, '') + ' / ' + b;
export const sizes = e => `${e.size} x ${trim(e.width)}`;
// The four gaps of one corner, with how much of each is comfortable: ok, close, touching (over), or outside the arch on purpose (show). `id` and `end` say which car it is: some models have their own tire standing in
// the inner fender already, and none of them has a wheel well that a steered tire could be measured against. There a figure in millimetres would promise something that is not so, and words say what is known.
const FILLED = { svj: ['rear'], gt2rs: ['rear'], mclaren: ['front'] };
export function gaps(c, id, end) {
  const mm = v => Math.round(v * 1000), row = (id, name, v, near, text) => ({ id, name, mm: mm(v), state: v < -.0005 ? 'over' : v < near ? 'close' : 'ok', text: text ?? `${mm(v)} mm` }), arch = row('arch', 'Arch', c.clear.arch, -9, c.poke > .0005 ? `${mm(c.poke)} mm outside` : c.poke > -.006 ? 'Flush' : `${mm(-c.poke)} mm inside`); arch.state = c.poke > .0005 ? 'show' : 'ok';
  const own = FILLED[id]?.includes(end) ? corner(id, null, end).clear.inner - c.clear.inner : null, out = [arch, row('inner', 'Inner fender', c.clear.inner, .008, own === null ? undefined : own < .003 ? 'As stock or better' : c.clear.inner < .004 ? 'As close as it can be' : 'Closer than stock'), row('brake', 'Brake', c.clear.brake, .005)];
  if (c.clear.steer !== undefined) { const v = c.clear.steer, state = v < -.006 ? 'over' : v < .003 ? 'close' : 'ok'; out.push({ ...row('steer', 'Full lock', v, 0, { over: 'Rubs', close: 'Close', ok: 'Free' }[state]), state }); } return out;
}
// The bars of the car at this ride height: tires.js knows only the factory height and one that is 35 mm lower.
export function between(high, low, ride) { const t = clamp(-ride / 35, 0, 1.4), num = /\d+(\.\d+)?/g; return high.map((a, i) => { const b = low[i], mix = (x, y) => x + (y - x) * t, was = b.text.match(num) ?? []; let k = 0; return { ...a, value: clamp(Math.round(mix(a.value, b.value)), 0, 100), text: a.text.replace(num, n => { const m = +was[k++]; return Number.isFinite(m) ? mix(+n, m).toFixed(n.split('.')[1]?.length ?? 0) : n; }) }; }); }
