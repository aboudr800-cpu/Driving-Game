// What the race driver wears: colours for each part, as plain numbers, so that saved settings, friends and other versions of the game can use them without the 3D side. One driver for all cars.
// null: as it was made, black and white. The pictures of suit and gloves hold only light and dark; realCar.js puts these colours in their place.
export const CREW = [
  ['helmet', 'Helmet', 0xd8d9db, 'The shell and its lines'], ['shell', 'Lower helmet', 0x0c0c0d, 'Around the chin and the back'], ['visor', 'Visor', 0x020203, 'Dark, or a mirrored color'],
  ['suit', 'Suit', 0x141416, 'Chest, back and sleeves'], ['trim', 'Suit trim', 0xdbdcde, 'Shoulders, legs and piping'], ['gloves', 'Gloves', 0x252629, 'Suede'], ['mark', 'Glove trim', 0xcecfd2, 'Fins and cuffs'],
];
const KEYS = CREW.map(p => p[0]), NONE = Object.fromEntries(KEYS.map(k => [k, null]));
export const LOOKS = [
  { id: 'mono', name: 'Black and white', ...NONE },
  { id: 'ember', name: 'Ember', helmet: 0xc4161c, shell: 0x101113, visor: 0x2a0d05, suit: 0x17181b, trim: 0xc4161c, gloves: 0x1d1e21, mark: 0xc4161c },
  { id: 'ice', name: 'Ice', helmet: 0xe9edf2, shell: 0x9fb4c8, visor: 0x0d3350, suit: 0xe6eaee, trim: 0x2f6da8, gloves: 0xd9dee3, mark: 0x2f6da8 },
  { id: 'papaya', name: 'Papaya', helmet: 0xf26a10, shell: 0x15161a, visor: 0x05080d, suit: 0xe8620c, trim: 0x15171c, gloves: 0x17181b, mark: 0xf26a10 },
  { id: 'midnight', name: 'Midnight', helmet: 0x142a63, shell: 0x0b1024, visor: 0x3a2a08, suit: 0x10204c, trim: 0xd9b45a, gloves: 0x10182f, mark: 0xd9b45a },
  { id: 'racing', name: 'Racing green', helmet: 0x0f4a30, shell: 0xe6dfc9, visor: 0x050706, suit: 0x0f4030, trim: 0xe6dfc9, gloves: 0x5a3b22, mark: 0xe6dfc9 },
  { id: 'violet', name: 'Violet', helmet: 0x5b2bb0, shell: 0x111115, visor: 0x2b0a4a, suit: 0x16161b, trim: 0x7a3fe0, gloves: 0x1b1b20, mark: 0x35d0c4 },
  { id: 'stealth', name: 'Stealth', helmet: 0x1a1b1d, shell: 0x101113, visor: 0x020203, suit: 0x18191b, trim: 0x34363a, gloves: 0x151618, mark: 0x45484d },
];
// Always whole, whatever goes in: old settings, or a friend's computer.
export function cleanCrew(v) { const o = v !== null && typeof v === 'object' && !Array.isArray(v) ? v : {}; return Object.fromEntries(KEYS.map(k => [k, Number.isInteger(o[k]) && o[k] >= 0 && o[k] <= 0xffffff ? o[k] : null])); }
export const plainCrew = v => !v || KEYS.every(k => (v[k] ?? null) === null);
export const wornLook = v => LOOKS.find(l => KEYS.every(k => (l[k] ?? null) === (v?.[k] ?? null)));
// The same in few words, for friends. Nothing at all for a driver in black and white.
export const packCrew = v => plainCrew(v) ? undefined : KEYS.map(k => v[k] ?? null);
export const openCrew = l => cleanCrew(Array.isArray(l) ? Object.fromEntries(KEYS.map((k, i) => [k, l[i]])) : null);
