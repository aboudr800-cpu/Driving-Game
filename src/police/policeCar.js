// The police cars as they are seen, in one place: which model each has, its paint and the lights on its roof. THIS IS THE FILE TO CHANGE when a real police car model arrives.
//
// Until then each is drawn as one of the player's cars (`body` in cars.js) with the light bar of lightbar.js. For a model of its own:
//   1. put it through tools/build_cars.py like the other cars, which makes src/models/<id>.bin;
//   2. in cars.js set `body` to that id and take the size from the car itself instead of from the stand-in (see policeSpec);
//   3. here, name the materials or parts of the red and blue lenses of its own light bar in LENSES: it then flashes in the same patterns and lights up its surroundings in the same way,
//      and the bar made here is left out;
//   4. credit whoever made the model in CREDITS.md.
import * as T from 'three';
import { LOOK } from '../cars.js';
import { hasModel, loadModel, RealCar } from '../realCar.js';
import { CarModel } from '../carModel.js';
import { policeSpec } from './cars.js';
import { Lights } from './lightbar.js';

const BLACK = 0x0b0c0f, WHITE = 0xe9eaec; export const PAINT = { crownvic: [WHITE, BLACK], charger: [BLACK, WHITE], viper: [BLACK, BLACK] }, LENSES = {}; // PAINT: body, then the second colour. LENSES: { charger: { red: ['name'], blue: ['name'] } }
export const spec = kind => { const s = policeSpec(kind), [paint, second] = PAINT[kind]; return { ...s, paint, look: { ...LOOK, paint, second, stripe: second, stripes: kind === 'charger' ? 2 : 0, paintFin: 0, stripeFin: 0, under: false, leds: false, stars: false, tint: .5 } }; };

export async function makePoliceCar(kind) {
  const s = spec(kind), names = LENSES[kind]; await loadModel(s.id).catch(() => null); const model = new (hasModel(s.id) ? RealCar : CarModel)(s); model.light?.removeFromParent(); model.setInside?.(false); model.setPaint(s.paint); model.setLook?.(s.look); model.driver?.show('out');
  // A bar that comes with the model gets the same flashes: its red and blue lenses light up with the two sides.
  const lens = [0x5a0806, 0x061a5e].map((c, k) => new T.MeshStandardMaterial({ color: c, roughness: .2, emissive: new T.Color(...[[1, .018, .012], [.018, .1, 1]][k]), emissiveIntensity: 0 })); let own = false; if (names) model.group.traverse(o => { for (const [k, n] of [[0, names.red], [1, names.blue]]) if (o.isMesh && (n.includes(o.name) || n.includes(o.material?.name))) { o.material = lens[k]; own = true; } });
  model.lights = new Lights(model, s, { own }); if (own) model.lights.lens = lens; model.kind = kind; return model;
}
