// The body kits: what one is called, which car it is for, and what it does to that car. Only numbers and words, so that handling, saved settings and tests can use them without the 3D side (src/kits.js).
// flare: how much further out the arches stand than the car's own, front and rear, metres; it is what makes room for wider rims. nose: the lowest thing at the front, metres above the ground at the factory's height.
// arch: its openings, front and rear: how much higher their centre stands than the wheel's at the factory's height, and their radius.
// room: how much further ahead its own wheel houses reach than the car's, for steered wheels; left out: as far as the car's.
// spacers: how far the car's own wheels are moved out to stand under those arches, for as long as no other rims are on. What it weighs, how wide it makes the car and what the air does with it goes into fit() in cars.js.
// A kit takes the place of the parts in `instead`: they are not drawn while it is on, and do nothing.
export const KITS = [
  { id: 'apex', car: 'm4', name: 'Apex widebody', note: 'Riveted carbon arches, a deep splitter and a tall wing. Makes room for much wider wheels', instead: ['wide', 'wing', 'skirts', 'splitter'],
    flare: [.043, .050], arch: [[.035, .3655], [.035, .3655]], spacers: [.034, .040], nose: .086, mass: 18, width: .10, grip: 1.05, dragArea: .115, downforce: .38, rearDownforce: 1.3 },
  { id: 'updraft', car: 'mclaren', name: 'Updraft widebody', note: 'No bolts: arches that grow out of the body, a deep carbon nose and a low, full-width wing', instead: ['wide', 'wing', 'skirts', 'splitter'],
    flare: [.050, .057], arch: [[.035, .351], [.035, .371]], room: .012, spacers: [.045, .050], nose: .096, mass: 16, width: .11, grip: 1.05, dragArea: .09, downforce: .34, rearDownforce: 1.15 },
  { id: 'afterburner', car: 'mclaren', name: 'Afterburner widebody', note: 'Bolted arches, a race splitter on struts, vented fenders and a tall wing', instead: ['wide', 'wing', 'skirts', 'splitter'],
    flare: [.048, .047], arch: [[.032, .353], [.032, .368]], room: .012, spacers: [.017, .0245], nose: .084, mass: 20, width: .095, grip: 1.05, dragArea: .11, downforce: .36, rearDownforce: 1.3 },
];
export const kitOf = (carId, id) => KITS.find(k => k.car === carId && k.id === id) ?? null;
