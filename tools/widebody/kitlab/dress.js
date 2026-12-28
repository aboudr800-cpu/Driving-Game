// What a car wears in the pictures besides its kit: rims from the game's own rim kit, and a plate without a maker's or a player's name on it.
import * as T from 'three';
import { corner } from '/src/wheelFit.js';
import { dress } from '/src/rimKit.js';

// Set out until the tire stands `tuck` metres inside the new lip; all numbers come from the kit's file (`wear` in its recipe), edge: how far out its lips are.
export async function wheels(car, kit, { style, look = { face: 'satin-black', barrel: 'satin-black', caliper: 0xb3141b }, steer = 0, ...o } = {}) {
  const w = { size: [20, 20], width: [10, 12], tuck: [.008, .009], camber: [-1.5, -1.3], tire: 'semi', concave: .85, style: 'apex-fork', ...kit.wear, ...o }; if (!w.edge) return car; const id = kit.car, mods = { ...car.spec.mods, lowered: true, flare: w.flare ?? [.05, .055] }, end = i => ({ size: w.size[i], width: w.width[i], concave: w.concave, camber: w.camber[i], spacing: 0, tire: w.tire, stretch: 0 }), rims = { style: style ?? w.style, ...look, front: end(0), rear: end(1) };
  for (const [i, e] of ['front', 'rear'].entries()) { const c = corner(id, rims, e, mods); rims[e].spacing = Math.round((w.edge[i] - w.tuck[i] - c.tireWidth / 2 * Math.cos(c.camber) - c.x) * 1000); }
  await dress(car, rims, id, mods); for (const a of ['archF', 'archR']) car.arch[a].value.z = .46; // the kit's own openings are not the car's
  car.fitted = ['front', 'rear'].map(e => { const c = corner(id, rims, e, mods); return { spacing: rims[e].spacing, x: c.x, R: c.R, tireWidth: c.tireWidth, notes: c.notes }; }); car.wheels.forEach((g, i) => { g.position.x = (i % 2 ? 1 : -1) * g.userData.x; if (i < 2) g.rotation.y = steer; }); car.group.updateMatrixWorld(true); return car; }

// The car's cut-out and screen materials are drawn a little nearer than they are; edge on, that shows bits of the cabin and the engine through the panels as specks. Not here.
export const quiet = car => { car.group.traverse(o => { if (o.isMesh && o.material.polygonOffset) { o.material.polygonOffsetFactor = 0; o.material.polygonOffsetUnits = Math.max(-2, o.material.polygonOffsetUnits); } }); return car; };

// A plate of our own in place of the one that came with the model.
export function plate(car, kit) { if (!kit.plate?.length) return; const c = document.createElement('canvas'), x = c.getContext('2d'); c.width = 1024; c.height = 512; x.fillStyle = '#e9eaec'; x.fillRect(0, 0, 1024, 512); x.fillStyle = '#17181b'; x.textAlign = 'center'; x.textBaseline = 'middle'; x.font = 'italic 800 210px "DejaVu Sans", Arial, sans-serif'; x.fillText(kit.name.toUpperCase(), 512, 262, 900); x.fillRect(96, 420, 832, 10); const map = new T.CanvasTexture(c); map.colorSpace = T.SRGBColorSpace; map.anisotropy = 8;
  car.group.traverse(o => { if (!o.isMesh || !kit.plate.includes(o.userData.mat)) return; const g = o.geometry = o.geometry.clone(), p = g.attributes.position, uv = new Float32Array(p.count * 2), box = [[9, 9, -9, -9], [9, 9, -9, -9]], end = i => +(p.getZ(i) > 0); for (let i = 0; i < p.count; i++) { const b = box[end(i)], X = p.getX(i), Y = p.getY(i); b[0] = Math.min(b[0], X); b[1] = Math.min(b[1], Y); b[2] = Math.max(b[2], X); b[3] = Math.max(b[3], Y); }
    for (let i = 0; i < p.count; i++) { const b = box[end(i)], u = (p.getX(i) - b[0]) / (b[2] - b[0]); uv[i * 2] = end(i) ? u : 1 - u; uv[i * 2 + 1] = (p.getY(i) - b[1]) / (b[3] - b[1]); } g.setAttribute('uv', new T.BufferAttribute(uv, 2)); const m = o.material = o.material.clone(); m.onBeforeCompile = () => {}; m.customProgramCacheKey = () => 'plate'; m.map = map; m.normalMap = null; m.metalness = 0; m.roughness = .4; m.color.set(0xffffff); }); }
