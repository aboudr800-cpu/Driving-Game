// What the lights inside a car are doing, in one place for everything that works them: the car's own buttons, its screen, the keys, the steering wheel and the Garage.
// No three.js and no page in here. What a player chooses for good (colours, brightness, mode) lives in the car's look (cars.js LOOK) and is saved and sent to friends with it; the lamps that
// are only on for a while (dome, map lights, hazard lights) are kept here, start off, and travel to friends as one small number.
export const COLORS = [[0xff3a28, 'Red'], [0xff7a1a, 'Orange'], [0xffe2bd, 'Warm white'], [0x8cff2a, 'Lime'], [0x19e0c8, 'Aqua'], [0x2f7bff, 'Blue'], [0x6a5cff, 'Indigo'], [0xb026ff, 'Violet'], [0xff3ca0, 'Pink']];
export const MODES = [['steady', 'Steady'], ['breathe', 'Breathe'], ['flow', 'Flow'], ['music', 'Music']], STEPS = [.25, .5, .75, 1];
export const NAMES = { dome: 'Dome light', mapL: 'Left map light', mapR: 'Right map light', ambient: 'Ambient light', led: 'Ambient color', ledBright: 'Ambient brightness', mode: 'Light mode', stars: 'Starlights', starBright: 'Star brightness', twinkle: 'Twinkle', hazard: 'Hazard lights' };
// What each car has, and how its lights stand until the player changes something. `map`: which map lights there are.
const FULL = { dome: true, mapL: true, mapR: true, ambient: true, stars: true, hazard: true };
export const FITTED = { m4: FULL, trackhawk: FULL, gtd: FULL, rx7: { ...FULL }, mclaren: FULL, gt2rs: FULL, svj: { ...FULL, stars: false }, huracan: FULL, nismo: { ...FULL, mapL: false, mapR: false }, nascar: { mapL: true, ambient: true } };
export const START = { m4: { led: 0x6a5cff }, trackhawk: { led: 0xff2a1a }, gtd: { led: 0x2f7bff }, rx7: { led: 0xb026ff }, mclaren: { led: 0xff7a1a }, svj: { led: 0x8cff2a }, huracan: { led: 0xff7a1a, stars: false }, gt2rs: { led: 0xffe2bd, stars: false }, nismo: { led: 0xff3048, stars: false, leds: false }, nascar: { led: 0xff1408, leds: false } };
const KEYS = { ambient: 'leds' }, LAMPS = ['dome', 'mapL', 'mapR', 'hazard'], KEPT = ['ambient', 'led', 'ledBright', 'mode', 'stars', 'starBright', 'twinkle'];
const clean = (k, v, was) => k === 'led' ? Number.isInteger(v) && v >= 0 && v <= 0xffffff ? v : was : k === 'mode' ? MODES.some(m => m[0] === v) ? v : was : k === 'ledBright' || k === 'starBright' ? Number.isFinite(v) ? Math.min(1, Math.max(0, v)) : was : !!v;
export const packLamps = o => LAMPS.reduce((n, k, i) => n | (o[k] ? 1 << i : 0), 0), openLamps = n => Object.fromEntries(LAMPS.map((k, i) => [k, !!(Number.isInteger(n) && n >> i & 1)]));

export class CabinState {
  // `id`: which car it is about now; `look`: that car's look, which is written to directly; `changed(key, value, id)`: called first of all, to save it and to put it on the car.
  constructor({ id, look, changed }) { Object.assign(this, { id, look, first: changed, lit: {}, ears: new Set(), version: 0 }); }
  get lamps() { return this.lit[this.id()] ??= openLamps(0); }
  // Whether this car has such a light at all. Colour, brightness and mode go with the strips.
  has(k) { const f = FITTED[this.id()] ?? {}; return !!(k === 'led' || k === 'ledBright' || k === 'mode' ? f.ambient : k === 'starBright' || k === 'twinkle' ? f.stars : f[k]); }
  get(k) { return LAMPS.includes(k) ? this.has(k) && this.lamps[k] : this.look()[KEYS[k] ?? k]; }
  // Everything as one plain object, for whoever draws it.
  all() { return Object.fromEntries([...LAMPS, ...KEPT].map(k => [k, this.get(k)])); }
  set(k, v) {
    if (!this.has(k)) return false; const at = KEYS[k] ?? k, box = LAMPS.includes(k) ? this.lamps : this.look(), n = clean(k, v, box[at]); if (n === box[at]) return true; box[at] = n; this.tell(k, n);
    if ((k === 'led' || k === 'ledBright' || k === 'mode') && !this.get('ambient') && this.get('ledBright') > 0) { this.look().leds = true; this.tell('ambient', true); } return true; // choosing a colour with the lights off means they are wanted
  }
  // What one press of a button does: a switch turns over, a colour, brightness or mode goes on to the next.
  next(k) {
    const v = this.get(k); if (k === 'led') { const i = COLORS.findIndex(c => c[0] === v); return this.set(k, COLORS[(i + 1) % COLORS.length][0]); }
    if (k === 'ledBright' || k === 'starBright') return this.set(k, STEPS.find(s => s > v + .01) ?? STEPS[0]); if (k === 'mode') return this.set(k, MODES[(MODES.findIndex(m => m[0] === v) + 1) % MODES.length][0]);
    return this.set(k, !v);
  }
  // How it reads beside a button: "On", "50%", "Violet".
  say(k) { const v = this.get(k); return k === 'led' ? COLORS.find(c => c[0] === v)?.[1] ?? 'My color' : k === 'mode' ? MODES.find(m => m[0] === v)?.[1] ?? '' : k === 'ledBright' || k === 'starBright' ? Math.round(v * 100) + '%' : v ? 'On' : 'Off'; }
  // Calls f(key, value, car id) after every change; what comes back stops it.
  subscribe(f) { this.ears.add(f); return () => this.ears.delete(f); }
  tell(k, v) { this.version++; this.first?.(k, v, this.id()); for (const f of this.ears) f(k, v, this.id()); }
}
