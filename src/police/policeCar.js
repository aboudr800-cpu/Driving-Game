// The police cars as they are seen, in one place: which model each has, its paint and the lights on its roof. THIS IS THE FILE TO CHANGE for another police car model.
//
// The Charger and the Viper have models of their own, with their liveries and light bars. The Crown Victoria is still drawn as one of the player's cars (`body` in cars.js) with the light bar of
// lightbar.js. For a model of its own:
//   1. put it through tools/build_cars.py like the other cars, which makes src/models/<id>.bin, and tools/outlines.py;
//   2. in cars.js give it an `id`: it then keeps its own size instead of the stand-in's; and here, in realCar.js and shapes.js, its wheel arches (ARCH) and lamps (SPOTS), and a driver's place in seats.json;
//   3. here, name the materials or parts of the red and blue lenses of its own light bar in LENSES and the places of its modules in LEDS: it then flashes in the same patterns and lights up its
//      surroundings in the same way, and the bar made here is left out;
//   4. credit whoever made the model in CREDITS.md.
import * as T from 'three';
import { LOOK } from '../cars.js';
import { hasModel, loadModel, RealCar } from '../realCar.js';
import { CarModel } from '../carModel.js';
import { policeSpec } from './cars.js';
import { Lights } from './lightbar.js';

const BLACK = 0x0b0c0f, WHITE = 0xe9eaec; export const PAINT = { crownvic: [WHITE, BLACK], charger: [BLACK, WHITE], viper: [BLACK, BLACK] }, LENSES = { charger: { red: ['CopRed'], blue: ['CopBlue'] }, viper: { red: ['CopRed'], blue: ['CopBlue'] } }; // PAINT: body, then the second colour; a car with a livery wears that instead
// The LED modules of the cars' own bars, from the left: x, y, z, the way each shines (x, z), its place along the bar from -1 to 1, its number in the row, 1 if it is at the front, and its size next to those of our bar.
const LEDS = {
  viper: [[-.458, 1.266, .441, -.3, -.95, -.88, 0, 1, 1.2, .68], [-.329, 1.264, .404, -.3, -.95, -.63, 1, 1, 1.2, .68], [-.199, 1.261, .366, -.3, -.95, -.38, 2, 1, 1.2, .68], [-.07, 1.261, .329, -.3, -.95, -.13, 3, 1, 1.2, .68], [-.396, 1.276, .62, .3, .95, -.76, 0, 0, 1.08, .68], [-.284, 1.274, .59, .3, .95, -.55, 1, 0, 1.08, .68], [-.172, 1.271, .555, .3, .95, -.33, 2, 0, 1.08, .68], [-.062, 1.271, .525, .3, .95, -.12, 3, 0, 1.08, .68], [-.545, 1.212, .581, -1, 0, -1, 0, 1, .9, .6], [-.142, .266, -2.015, 0, -1, -.36, 3, 1, .75, .6], [-.249, .266, -2.005, 0, -1, -.62, 3, 1, .75, .6], [.458, 1.266, .441, .3, -.95, .88, 7, 1, 1.2, .68], [.329, 1.264, .404, .3, -.95, .63, 6, 1, 1.2, .68], [.199, 1.261, .366, .3, -.95, .38, 5, 1, 1.2, .68], [.07, 1.261, .329, .3, -.95, .13, 4, 1, 1.2, .68], [.396, 1.276, .62, -.3, .95, .76, 7, 0, 1.08, .68], [.284, 1.274, .59, -.3, .95, .55, 6, 0, 1.08, .68], [.172, 1.271, .555, -.3, .95, .33, 5, 0, 1.08, .68], [.062, 1.271, .525, -.3, .95, .12, 4, 0, 1.08, .68], [.545, 1.212, .581, 1, 0, 1, 9, 1, .9, .6], [.142, .266, -2.015, 0, -1, .36, 6, 1, .75, .6], [.249, .266, -2.005, 0, -1, .62, 6, 1, .75, .6]],
  charger: [[-.493, 1.485, .214, -.5, -.86, -.85, 0, 1, 1.25, .78], [-.344, 1.485, .168, 0, -1, -.59, 1, 1, 1.25, .78], [-.219, 1.485, .168, 0, -1, -.38, 2, 1, 1.25, .78], [-.08, 1.485, .178, 0, -1, -.14, 3, 1, 1.25, .78], [-.493, 1.485, .402, -.5, .86, -.85, 0, 0, 1.25, .78], [-.344, 1.485, .447, 0, 1, -.59, 1, 0, 1.25, .78], [-.219, 1.485, .447, 0, 1, -.38, 2, 0, 1.25, .78], [-.268, .734, -2.448, 0, -1, -.46, 3, 1, .95, .55], [.493, 1.485, .214, .5, -.86, .85, 7, 1, 1.25, .78], [.344, 1.485, .168, 0, -1, .59, 6, 1, 1.25, .78], [.219, 1.485, .168, 0, -1, .38, 5, 1, 1.25, .78], [.08, 1.485, .178, 0, -1, .14, 4, 1, 1.25, .78], [.493, 1.485, .402, .5, .86, .85, 7, 0, 1.25, .78], [.344, 1.485, .447, 0, 1, .59, 6, 0, 1.25, .78], [.219, 1.485, .447, 0, 1, .38, 5, 0, 1.25, .78], [.268, .734, -2.448, 0, -1, .46, 6, 1, .95, .55]] };
export const spec = kind => { const s = policeSpec(kind), [paint, second] = PAINT[kind]; return { ...s, paint, paints: s.id === kind ? [paint] : s.paints, look: { ...LOOK, paint, second, stripe: second, stripes: 0, paintFin: 0, stripeFin: 0, under: false, leds: false, stars: false, tint: .5 } }; };

export async function makePoliceCar(kind) {
  const s = spec(kind), names = LENSES[kind]; await loadModel(s.id).catch(() => null); const model = new (hasModel(s.id) ? RealCar : CarModel)(s); model.light?.removeFromParent(); model.setInside?.(false); model.setPaint(s.paint); model.setLook?.(s.look); model.driver?.show('out');
  // A bar that comes with the model gets the same flashes: its red and blue lenses light up with the two sides.
  const lens = [0x5a0806, 0x061a5e].map((c, k) => new T.MeshStandardMaterial({ color: c, roughness: .2, emissive: new T.Color(...[[1, .018, .012], [.018, .1, 1]][k]), emissiveIntensity: 0 })); let own = false; if (names) model.group.traverse(o => { for (const [k, n] of [[0, names.red], [1, names.blue]]) if (o.isMesh && (n.includes(o.name) || n.some(x => o.material === model.mats?.[x]))) { o.material = lens[k]; own = true; } });
  model.lights = new Lights(model, s, { own, leds: own ? LEDS[kind] : null }); if (own) model.lights.lens = lens; model.kind = kind; return model;
}
