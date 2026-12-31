// What a cabin can be trimmed in: the parts that take a colour, the materials for each, and sets that go together. Nothing here needs the 3D side, so saved settings can be checked anywhere.

// The parts, in the order of the numbers in the .bin files (0 is everything that stays as it is). See tools/interiors/zones.py.
export const ZONES = [
  { id: 'main', name: 'Main leather', note: 'Seats and door cards' },
  { id: 'insert', name: 'Inserts', note: 'Seat centers and accents' },
  { id: 'dash', name: 'Dash', note: 'Dashboard and door tops' },
  { id: 'wheel', name: 'Steering wheel', note: 'The rim you hold' },
  { id: 'carpet', name: 'Carpet', note: 'Floor and mats' },
  { id: 'roof', name: 'Headliner', note: 'Roof lining and pillars' },
  { id: 'trim', name: 'Trim', note: 'Inlays on the dash, doors and console' },
  { id: 'belts', name: 'Seat belts', note: 'The webbing' },
  { id: 'stitch', name: 'Stitching', note: 'Thread and piping' },
];
// weave: its row in weaves.webp (-1: none), tile: metres to one tile of it, bump: how deep it feels, tone: how much of its light and dark shows, sheen: how much it lightens when seen along its surface.
export const MATERIALS = [
  { id: 'leather', name: 'Smooth leather', zones: ['main', 'insert', 'dash', 'wheel'], weave: 0, tile: .11, bump: .62, rough: .5, metal: 0, tone: 1, sheen: 0 },
  { id: 'perforated', name: 'Perforated leather', zones: ['main', 'insert', 'wheel'], weave: 1, tile: .042, bump: .4, rough: .52, metal: 0, tone: 1, sheen: 0 },
  { id: 'suede', name: 'Suede', zones: ['main', 'insert', 'dash', 'wheel', 'roof'], weave: 2, tile: .17, bump: .3, rough: .97, metal: 0, tone: 1.6, sheen: .7 },
  { id: 'cloth', name: 'Cloth', zones: ['main', 'insert', 'roof'], weave: 3, tile: .052, bump: .7, rough: .92, metal: 0, tone: 1, sheen: .25 },
  { id: 'carbon', name: 'Carbon fiber', zones: ['trim'], weave: 4, tile: .02, bump: .06, rough: .34, metal: .3, tone: 1.25, sheen: 0, color: 0x2e2e30 },
  { id: 'aluminum', name: 'Brushed aluminum', zones: ['trim'], weave: 6, tile: .13, bump: .1, rough: .34, metal: .95, tone: 1, sheen: 0, color: 0xb9bbbd },
  { id: 'piano', name: 'Piano black', zones: ['trim'], weave: -1, tile: 1, bump: 0, rough: .07, metal: 0, tone: 0, sheen: 0, color: 0x08080a },
  { id: 'wood', name: 'Wood', zones: ['trim'], weave: 5, tile: .3, bump: .1, rough: .3, metal: 0, tone: 1, sheen: 0, color: 0x6b4226 },
  { id: 'carpet', name: 'Carpet', zones: ['carpet'], weave: 7, tile: .085, bump: .9, rough: 1, metal: 0, tone: 1, sheen: .3 },
  { id: 'webbing', name: 'Webbing', zones: ['belts'], weave: 8, tile: .045, bump: .6, rough: .62, metal: 0, tone: 1, sheen: .1 },
  { id: 'thread', name: 'Thread', zones: ['stitch'], weave: 0, tile: .05, bump: .2, rough: .6, metal: 0, tone: 1, sheen: 0 },
];
// What each car has. The others came with less: no belts in the Lamborghinis' models, no inlays in the race car.
const NONE = { svj: ['belts'], huracan: ['belts'], rx7: ['trim'], nascar: ['trim', 'stitch'] };
// Some parts are something else in some cars.
const NAMES = { nascar: { main: ['Seat', 'Cloth on the race seat'], insert: ['Steering column', 'The pad under the wheel'], dash: ['Dash', 'The panel around the screens'], roof: ['Cage and panels', 'Roll cage, roof and sides'], carpet: ['Floor', 'Bare floor of the car'], belts: ['Nets', 'The net beside the seat'] }, svj: { insert: ['Accents', 'Stripes on the seats and dash'], roof: ['Upper trim', 'Pillars, header and rear wall'] }, trackhawk: { insert: ['Inserts', 'Seat and door centers'] }, nismo: { main: ['Main leather', 'Headrests, doors and rear seats'] } };
// Bare metal in the race car is painted, not carpeted.
const PAINTED = { nascar: ['roof', 'carpet', 'dash'] };

const of = Object.fromEntries(MATERIALS.map(m => [m.id, m]));
export const zonesOf = carId => ZONES.filter(z => !NONE[carId]?.includes(z.id)).map(z => { const n = NAMES[carId]?.[z.id]; return n ? { id: z.id, name: n[0], note: n[1] } : z; });
export const materialsOf = zone => MATERIALS.filter(m => m.zones.includes(zone));
export const painted = (carId, zone) => !!PAINTED[carId]?.includes(zone);

const set = (id, name, note, main, insert, dash, wheel, carpet, roof, trim, belts, stitch) => ({ id, name, note, zones: { main, insert, dash, wheel, carpet: [carpet], roof, trim, belts: [belts], stitch: [stitch] } });
const L = 'leather', P = 'perforated', S = 'suede', C = 'cloth';
export const SETS = [
  set('blackout', 'Blackout', 'Black on black, down to the thread', [0x1b1b1d, L], [0x161617, P], [0x18181a, L], [0x161617, L], 0x121213, [0x1d1d1f, S], [0x08080a, 'piano'], 0x141415, 0x2b2b2e),
  set('ember', 'Ember', 'Black with hot red centers', [0x1a1a1c, L], [0x861d1b, P], [0x19191b, L], [0x17171a, S], 0x141415, [0x1b1b1d, S], [0x2e2e30, 'carbon'], 0x8f1715, 0xb8201c),
  set('cognac', 'Cognac', 'Warm brown hides under a black dash', [0x6b452f, L], [0x634029, P], [0x1d1a19, L], [0x1c1a19, L], 0x1f1a17, [0x24201e, S], [0xb9bbbd, 'aluminum'], 0x1a1817, 0xbb9a76),
  set('cream', 'Vanilla', 'Cream leather, brown thread', [0xcfc5b2, L], [0xc9bfab, P], [0x3a2f28, L], [0x322823, L], 0x4a3f35, [0xc9c0b0, S], [0x6b4226, 'wood'], 0x2f251e, 0x7a5535),
  set('saddle', 'Saddle Club', 'Tan like a well-used saddle', [0x967558, L], [0x86664a, P], [0x2a2320, L], [0x2a2320, L], 0x3a2c22, [0x2c2724, S], [0x5a3620, 'wood'], 0x241f1c, 0xe6d3b3),
  set('merlot', 'Merlot', 'Deep red from edge to edge', [0x46181c, L], [0x3e1519, P], [0x1c1415, L], [0x1a1314, L], 0x2b0f12, [0x1c1718, S], [0x08080a, 'piano'], 0x1b1314, 0x7c3c40),
  set('harbor', 'Harbor', 'Navy with white thread', [0x26314a, L], [0xc9c6bd, P], [0x1b2438, L], [0x1a2234, L], 0x151d31, [0x1b2130, S], [0xb9bbbd, 'aluminum'], 0x182238, 0xe4e2da),
  set('pine', 'Pine Ridge', 'Forest green and tan', [0x24382c, L], [0x8d6c4e, P], [0x1a2a20, L], [0x1a221d, L], 0x17231b, [0x20261f, S], [0x5a3a22, 'wood'], 0x1a251e, 0xa88a66),
  set('domino', 'Domino', 'White leather around black centers', [0xdcdad4, L], [0x1a1a1c, P], [0x18181a, L], [0x18181a, L], 0x151516, [0x1c1c1e, S], [0x08080a, 'piano'], 0x161617, 0x2a2a2c),
  set('nightshift', 'Night Shift', 'Black suede, yellow stitch and belts', [0x202022, S], [0x1a1a1c, S], [0x1b1b1d, S], [0x18181a, S], 0x131314, [0x1d1d1f, S], [0x2e2e30, 'carbon'], 0xb89a14, 0xe8c81e),
  set('pitlane', 'Pit Lane', 'Silver race cloth in black suede, red belts', [0x232326, S], [0x8b8d90, C], [0x1a1a1c, S], [0x18181a, S], 0x111112, [0x1a1a1c, C], [0x2e2e30, 'carbon'], 0xb41713, 0xb8201c),
  set('qualifier', 'Qualifier', 'Blue race cloth, orange belts', [0x27406e, S], [0x16181d, C], [0x17191e, S], [0x15161a, S], 0x101115, [0x1a1c21, S], [0x2e2e30, 'carbon'], 0xd9600f, 0xe8701a),
  set('slate', 'Slate', 'Cool grays, light over dark', [0x8b8d90, L], [0x55575b, P], [0x2a2b2e, L], [0x232427, L], 0x2a2b2e, [0x77797c, S], [0xb9bbbd, 'aluminum'], 0x2c2d30, 0xb9bbbd),
  set('tangerine', 'Tangerine', 'Bright orange on charcoal', [0x9a4a24, L], [0x1c1c1e, S], [0x1b1b1d, L], [0x18181a, S], 0x151516, [0x1e1e20, S], [0x2e2e30, 'carbon'], 0x18181a, 0xc4622e),
  set('mocha', 'Mocha', 'Chocolate and milk', [0x45322a, L], [0xa8947d, P], [0x2c1e18, L], [0x2a1d17, L], 0x2b1f19, [0xa8927a, S], [0x4a2a18, 'wood'], 0x2a1f1a, 0xcbb092),
  set('arctic', 'Arctic', 'White suede and ice blue', [0xc4c8cc, S], [0xe0e1df, L], [0x24272b, S], [0x1e2023, S], 0x33373c, [0xb3b7bb, S], [0xb9bbbd, 'aluminum'], 0x27405e, 0x5da2cf),
].map(s => ({ ...s, zones: Object.fromEntries(Object.entries(s.zones).map(([k, [color, material]]) => [k, { color, material: material ?? materialsOf(k)[0].id }])) }));

// Only what this car can wear, whoever it came from: old settings or a friend's computer. Null when nothing is chosen, which means the cabin as the car came with it.
export function cleanInterior(carId, v) {
  if (!v || typeof v !== 'object') return null; const out = {};
  for (const { id } of zonesOf(carId)) { const w = v[id]; if (!w || typeof w !== 'object') continue; const list = materialsOf(id), m = list.find(m => m.id === w.material) ?? list[0], color = Number.isInteger(w.color) && w.color >= 0 && w.color <= 0xffffff ? w.color : m.color; if (color === undefined) continue; out[id] = { color, material: m.id }; }
  return Object.keys(out).length ? out : null;
}
// A set as this car wears it, and the set that is worn now, if it is one.
export const setFor = (carId, id) => cleanInterior(carId, SETS.find(s => s.id === id)?.zones);
export const wornSet = (carId, v) => { const now = JSON.stringify(cleanInterior(carId, v)); return now === 'null' ? null : SETS.find(s => JSON.stringify(setFor(carId, s.id)) === now)?.id ?? null; };
export const material = id => of[id];
