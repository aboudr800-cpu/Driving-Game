// What a car wears beyond its parts and its paint: rims with tires and stance, ride height, the colours of its cabin, and a body kit. Kept for every car in the settings (garage.js), told to friends (party.js), and put on the car by
// outfit3d.js, which is only fetched once a car wears something. Nothing here needs the 3D side, so the tests can run it. With nothing chosen a car is exactly the car it was.
//   { rims: { style, face, ..., front: {...}, rear: {...} } | null, ride: millimetres above (+) or below (-) where the car stands with its parts, interior: { zone: { color, material } } | null, kit: a name from kits/list.js | null }
import { CARS } from './cars.js';
import { cleanInterior } from './interiors/sets.js';
import { kitOf } from './kits/list.js';
import { RIDE, rideLimits } from './setups.js';
import { trouble } from './stock.js';
import { cleanRims, corner, RIM_LIMITS } from './wheelFit.js';

// The game in one single file comes without the rims, tires and kits: their files would make it a sixth bigger for everyone. There nothing of the sort can be chosen, and a friend's car shows its factory wheels. (vite.config.js decides.)
export const PARTS_HERE = typeof __PARTS__ === 'undefined' ? true : __PARTS__;
export const STOCK_OUTFIT = Object.freeze({ rims: null, ride: 0, interior: null, kit: null });
export const isStock = o => !o || !o.rims && !o.ride && !o.interior && !o.kit;
export const sameOutfit = (a, b) => JSON.stringify(a ?? STOCK_OUTFIT) === JSON.stringify(b ?? STOCK_OUTFIT);

// The parts as they count with this outfit: a kit takes the place of some of them and stands the arches further out, and the ride height goes with them. fit(), wheelFit.js, setups.js and realCar.js are all to be given these.
// Without a kit and at the height it had, they are the very same parts.
export function partsOf(mods, outfit, carId) {
  const kit = outfit?.kit ? KIT(carId, outfit.kit) : null, ride = outfit?.ride || 0; if (!kit && !ride) return mods;
  return { ...mods, ...(kit && { ...Object.fromEntries(kit.instead.map(k => [k, false])), kit: kit.id, flare: kit.flare, arch: kit.arch, room: kit.room }), ...(ride && { ride }) };
}
const KIT = (carId, id) => typeof id === 'string' ? kitOf(carId, id) : null, plain = v => v !== null && typeof v === 'object' && !Array.isArray(v);

// Only what this car can wear, whoever it came from: old settings, a friend's computer, or a slider. Always valid, whatever goes in. `mods`: the parts fitted to the car, which decide how much room there is.
// `asked`: leave the ride height as the player wants it, for when there is room for it again; without that it gives way to the rims, the arches and the road.
export function cleanOutfit(carId, raw, mods, { asked = false } = {}) {
  try {
    if (!CARS.some(c => c.id === carId) || !plain(raw)) return { ...STOCK_OUTFIT }; const kit = PARTS_HERE ? KIT(carId, raw.kit)?.id ?? null : null, parts = partsOf(plain(mods) ? mods : {}, { kit }, carId);
    const r = PARTS_HERE && plain(raw.rims) ? cleanRims(carId, raw.rims, parts) : null, rims = r?.style ? r : null; // a style this version does not know: the car's own wheels
    let ride = Number.isFinite(raw.ride) ? Math.round(raw.ride) : 0; const room = asked ? RIDE : rideLimits(carId, rims, parts); ride = Math.max(room.min, Math.min(room.max, ride)) + 0;
    return { rims, ride, interior: cleanInterior(carId, plain(raw.interior) ? raw.interior : null), kit };
  } catch { return { ...STOCK_OUTFIT }; }
}

// Where its tires meet the road, front and rear: metres from the middle of the car. The handling reckons with rounded figures for that; marks, smoke and shadow have to come from under the wheel that is seen. A tire that leans in stands further out at the bottom.
export const standsOf = (carId, outfit, parts) => outfit?.rims ? ['front', 'rear'].map(e => { const c = corner(carId, outfit.rims, e, parts); return c.x + c.R * Math.sin(Math.abs(c.camber)) * .8; }) : undefined;

// ---- The same in few words, for friends. Older games do not look at it and newer ones take what they know. A car as it came sends nothing at all.
const ENDS = ['front', 'rear'], TOLD = ['size', 'width', 'concave', 'spacing', 'camber', 'tire', 'stretch'], LOOKS = ['style', 'face', 'barrel', 'lip', 'caliper', 'bolts'];
export function packOutfit(o) {
  if (isStock(o)) return undefined; const out = {}; if (o.rims) out.r = [...LOOKS.map(k => o.rims[k]), ...ENDS.map(e => TOLD.map(k => o.rims[e][k])), ...(o.rims.letters == null ? [] : [o.rims.letters])]; if (o.ride) out.h = o.ride; if (o.interior) out.i = Object.fromEntries(Object.entries(o.interior).map(([k, v]) => [k, [v.color, v.material]])); if (o.kit) out.k = o.kit; return out;
}
// Gives what cleanOutfit() is to be given. What comes in can be anything.
export function openOutfit(p) {
  try {
    if (!plain(p)) return null; const { r, h, i, k } = p, list = Array.isArray(r);
    return { rims: list ? { ...Object.fromEntries(LOOKS.map((n, j) => [n, r[j]])), letters: r[LOOKS.length + ENDS.length], ...Object.fromEntries(ENDS.map((e, j) => { const v = r[LOOKS.length + j]; return [e, Array.isArray(v) ? Object.fromEntries(TOLD.map((n, q) => [n, v[q]])) : null]; })) } : null, ride: h, interior: plain(i) ? Object.fromEntries(Object.entries(i).slice(0, 20).map(([z, v]) => [z, Array.isArray(v) ? { color: v[0], material: v[1] } : null])) : null, kit: k };
  } catch { return null; }
}

// ---- What the garage's screens need besides: how far the ride height goes on this car as it is, with the reason where it stops. `outfit`: as it is worn.
export const rideRange = (carId, outfit, mods) => rideLimits(carId, outfit?.rims ?? null, partsOf(mods, { kit: outfit?.kit }, carId));
export { RIDE, RIM_LIMITS };

// Puts what `spec` says on a car that has just been made, before it is shown. The stand-in body wears nothing. Resolves once everything is on the car, or when it is certain that something could not be had: that part then stays as it came.
export async function dressCar(model, spec, gl) { if (!isStock(spec.outfit) && model.shell) await wearOutfit(model, spec.outfit, gl); return model; }
// Changes what a car wears. A car that never wore anything gets here what it takes to do so. `gl`: { renderer, scene, camera, target } while the car is on screen, so that whatever is new gets ready for the graphics card first (see ready.js).
export async function wearOutfit(model, outfit, gl) {
  if (!model.shell) return true; if (!model.outfit) { if (isStock(outfit)) return true; const { Outfit } = await tailor(); if (!Outfit || model.gone) return false; model.outfit ??= new Outfit(model); } return model.outfit.set(outfit, gl);
}
let shop = null; const tailor = () => shop ??= import('./outfit3d.js').catch(e => { shop = null; console.error('Could not load what cars wear', e); trouble.tell?.(); return {}; }); // the next one to ask tries anew
// Starts to fetch what an outfit needs, without waiting for the car it goes on.
export function sendFor(carId, outfit) { if (!isStock(outfit)) tailor().then(m => m.sendFor?.(carId, outfit)); }
