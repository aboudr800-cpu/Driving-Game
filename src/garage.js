// Each player's own garage: the parts, the look, the outfit and the tuning of every car, kept apart for every name used on this computer.
import { CARS, cleanLook, withDefaults } from './cars.js';
import { cleanOutfit } from './outfit.js';
import { cleanCrew } from './driverLook.js';
import { DEFAULT_TUNE } from './vehicle.js';

export const TUNING = Object.keys(DEFAULT_TUNE);
const slot = name => '@' + (String(name ?? '').trim().toLowerCase() || 'driver'), dice = c => c.paints[Math.floor(Math.random() * c.paints.length)];

// Fills in what is missing from saved settings. Settings from before cars had their own tuning hold one for all of them, so every car starts with that.
export function settle(set) {
  const saved = set.tunes ?? {}; set.mods = withDefaults(set.mods); set.owner ??= set.name ?? ''; set.crew = cleanCrew(set.crew);
  set.looks = Object.fromEntries(CARS.map(c => { const l = cleanLook(set.looks?.[c.id], c.id); if (l.paint === null && !c.livery) l.paint = dice(c); return [c.id, l]; })); // a first colour is drawn at random, and then stays
  set.tunes = Object.fromEntries(CARS.map(c => [c.id, Object.fromEntries(TUNING.map(k => [k, [saved[c.id]?.[k], set[k], DEFAULT_TUNE[k]].find(Number.isFinite)]))]));
  set.outfits = Object.fromEntries(CARS.map(({ id }) => [id, cleanOutfit(id, set.outfits?.[id], set.mods[id], { asked: true })])); // rims, stance, cabin and kit; settings from before there were any get none
  return set;
}
// The sliders always show the car being driven: `wear` takes them from it, `keep` writes them back to it.
export const wear = (set, id) => Object.assign(set, set.tunes[id]);
export const keep = (set, id) => { for (const k of TUNING) set.tunes[id][k] = set[k]; };
// Another name at the wheel: puts this garage away under the old name and brings out the new one's. Says whether there was one; someone new starts from what stands here.
export function changeOwner(set, name) {
  if (slot(name) === slot(set.owner)) return false;
  const { mods, looks, tunes, outfits } = set; set.garages = { ...set.garages, [slot(set.owner)]: structuredClone({ mods, looks, tunes, outfits }) }; set.owner = name;
  const mine = set.garages[slot(name)]; if (mine) settle(Object.assign(set, { outfits: null }, structuredClone(mine))); return !!mine;
}
