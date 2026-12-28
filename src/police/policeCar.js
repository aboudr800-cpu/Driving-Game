// The police car as it is seen, in one place: which car it is, what it wears, and the lights on its roof. THIS IS THE FILE TO CHANGE when the real police car arrives.
//
// For now it is the Mustang GTD in black and white with a plain light bar. For a car of its own:
//   1. put the model through tools/build_cars.py like the other cars, which makes src/models/<id>.bin, and give its measures an entry in CARS (src/cars.js);
//   2. put that id in CAR below. If the model has a light bar of its own, name the materials or parts of its red and blue lenses in LENSES, and the plain bar is left out.
// How it drives does not depend on any of this except its size and weight: power and grip are matched to the car it chases (dispatch() in chase.js).
import * as T from 'three';
import { CARS, fit, LOOK, STOCK } from '../cars.js';
import { hasModel, loadModel, RealCar } from '../realCar.js';
import { CarModel } from '../carModel.js';

export const CAR = 'gtd', PAINT = 0x0b0c0f, WHITE = 0xe9eaec, LENSES = null; // LENSES: { red: ['name'], blue: ['name'] }
export const spec = () => { const base = CARS.find(c => c.id === CAR); return { ...fit(base, STOCK), paint: PAINT, look: { ...LOOK, paint: PAINT, second: WHITE, stripe: WHITE, stripes: 2, paintFin: 0, stripeFin: 0, under: false, leds: false, stars: false, tint: .5 } }; };

const RED = new T.Color(1, .03, .02), BLUE = new T.Color(.03, .16, 1);
// Which side is lit at a moment: quick double flashes, left and right in turn. Returns 0 to 1 for each side.
export const flash = t => { const p = t * 2.3 % 1, q = p * 2 % 1, on = q < .16 || q > .26 && q < .42 || q > .52 && q < .68 ? 1 : 0; return p < .5 ? [on, 0] : [0, on]; };

export async function makePoliceCar() {
  await loadModel(CAR).catch(() => null); const s = spec(), model = new (hasModel(CAR) ? RealCar : CarModel)(s); model.light?.removeFromParent(); model.setInside?.(false); model.setPaint(s.paint); model.setLook?.(s.look); model.driver?.show('out');
  const mid = s.wheelbase * (s.frontWeight - .5), roof = s.height - s.cgHeight, bar = new T.Group(), lens = c => new T.MeshStandardMaterial({ color: c.clone().multiplyScalar(.25), roughness: .25, emissive: c, emissiveIntensity: 0 }), mats = [lens(BLUE), lens(RED)];
  const found = [[], []]; if (LENSES) model.group.traverse(o => { for (const [k, n] of [[0, LENSES.blue], [1, LENSES.red]]) if (o.isMesh && (n.includes(o.name) || n.includes(o.material?.name))) { o.material = mats[k]; found[k].push(o); } });
  if (!found[0].length) { // the plain bar: a dark foot and two lenses with a gap between them
    const foot = new T.Mesh(new T.BoxGeometry(1.12, .035, .2), new T.MeshStandardMaterial({ color: 0x0c0d0f, roughness: .6 })); foot.castShadow = true; bar.add(foot);
    for (const k of [0, 1]) { const m = new T.Mesh(new T.CapsuleGeometry(.05, .4, 6, 12), mats[k]); m.rotation.z = Math.PI / 2; m.scale.set(1, 1, 1.5); m.position.set(k ? .29 : -.29, .055, 0); bar.add(m); }
    bar.position.set(0, roof + .01, mid + .18); model.group.add(bar);
  }
  const at = [-.3, .3].map(x => new T.Vector3(x, roof + .09, mid + .18)), grille = [-.35, .35].map(x => new T.Vector3(x, .55 - s.cgHeight, mid - s.length / 2 - .02)), p = new T.Vector3();
  model.beacon = (t, on, glows, day) => { // `day`: how bright it is outside, so that the lamps are seen in the sun as well
    const f = on ? flash(t) : [0, 0]; for (const k of [0, 1]) { mats[k].emissiveIntensity = f[k] * 9; if (!f[k]) continue; const c = k ? RED : BLUE, a = 5 + 7 * day; for (const [v, s] of [[at[k], 1], [grille[k], .35]]) { p.copy(v).applyMatrix4(model.group.matrixWorld); glows.add(p.x, p.y, p.z, c.r * a * s, c.g * a * s, c.b * a * s, 3.2 * (s < 1 ? .5 : 1)); } } };
  return model;
}
