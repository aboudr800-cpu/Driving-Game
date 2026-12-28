// The police car as it is seen, in one place: which car it is, what it wears, and the lights on its roof. THIS IS THE FILE TO CHANGE when the real police car arrives.
//
// For now it is the Mustang GTD in black and white with the light bar of lightbar.js. For a car of its own:
//   1. put the model through tools/build_cars.py like the other cars, which makes src/models/<id>.bin, and give its measures an entry in CARS (src/cars.js);
//   2. put that id in CAR below. If the model has a light bar of its own, name the materials or parts of its red and blue lenses in LENSES: it then flashes in the same patterns and
//      lights up its surroundings in the same way, and the bar made here is left out.
// How it drives does not depend on any of this except its size and weight: power and grip are matched to the car it chases (dispatch() in chase.js).
import * as T from 'three';
import { CARS, fit, LOOK, STOCK } from '../cars.js';
import { hasModel, loadModel, RealCar } from '../realCar.js';
import { CarModel } from '../carModel.js';
import { Lights } from './lightbar.js';

export const CAR = 'gtd', PAINT = 0x0b0c0f, WHITE = 0xe9eaec, LENSES = null; // LENSES: { red: ['name'], blue: ['name'] }
export const spec = () => { const base = CARS.find(c => c.id === CAR); return { ...fit(base, STOCK), paint: PAINT, look: { ...LOOK, paint: PAINT, second: WHITE, stripe: WHITE, stripes: 2, paintFin: 0, stripeFin: 0, under: false, leds: false, stars: false, tint: .5 } }; };

export async function makePoliceCar() {
  await loadModel(CAR).catch(() => null); const s = spec(), model = new (hasModel(CAR) ? RealCar : CarModel)(s); model.light?.removeFromParent(); model.setInside?.(false); model.setPaint(s.paint); model.setLook?.(s.look); model.driver?.show('out');
  // A bar that comes with the model gets the same flashes: its red and blue lenses light up with the two sides.
  const lens = [0x5a0806, 0x061a5e].map((c, k) => new T.MeshStandardMaterial({ color: c, roughness: .2, emissive: new T.Color(...[[1, .018, .012], [.018, .1, 1]][k]), emissiveIntensity: 0 })); let own = false; if (LENSES) model.group.traverse(o => { for (const [k, n] of [[0, LENSES.red], [1, LENSES.blue]]) if (o.isMesh && (n.includes(o.name) || n.includes(o.material?.name))) { o.material = lens[k]; own = true; } });
  model.lights = new Lights(model, s, { own }); if (own) model.lights.lens = lens; return model;
}
