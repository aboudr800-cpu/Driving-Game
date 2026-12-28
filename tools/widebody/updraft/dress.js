// What the car wears in the pictures besides the kit: rims from the game's own rim kit, and a plate without a maker's or a player's name on it.
import * as T from 'three';
import { corner } from '/src/wheelFit.js';
import { dress } from '/src/rimKit.js';

// 20 inch in front, 21 in the rear, set out until the tire stands `tuck` metres inside the new lip. edge: how far out that lip is, front and rear.
export async function wheels(car, { style = 'talon', look = { face: 'satin-black', barrel: 'satin-black', caliper: 0xb3141b }, edge = [.997, 1.012], tuck = [.007, .008], camber = [-1.5, -1.3], width = [10, 13], size = [20, 21], tire = 'semi', concave = .9, steer = 0 } = {}) {
  const mods = { ...car.spec.mods, lowered: true, flare: [.055, .060] }, end = i => ({ size: size[i], width: width[i], concave, camber: camber[i], spacing: 0, tire, stretch: 0 }), rims = { style, ...look, front: end(0), rear: end(1) };
  for (const [i, e] of ['front', 'rear'].entries()) { const c = corner('mclaren', rims, e, mods), half = c.tireWidth / 2 * Math.cos(c.camber) + c.R * 0; rims[e].spacing = Math.round((edge[i] - tuck[i] - half - c.x) * 1000); }
  const k = await dress(car, rims, 'mclaren', mods); if (car.kitAbout) for (const [i, a] of ['archF', 'archR'].entries()) { const o = car.arch[a].value, k = car.kitAbout; o.x = k.middle[i] - car.spec.cgHeight - car.spec.drop; o.z = k.house[i] - .002; } // no tire is drawn beyond the kit's own wheel houses, however far the springs give
  car.fitted = ['front', 'rear'].map(e => { const c = corner('mclaren', rims, e, mods); return { spacing: rims[e].spacing, x: c.x, R: c.R, tireWidth: c.tireWidth, clear: c.clear, notes: c.notes, depth: c.depth, rimWidth: c.rimWidth }; });
  car.wheels.forEach((g, i) => { g.position.x = (i % 2 ? 1 : -1) * g.userData.x; if (i < 2) g.rotation.y = steer; }); car.group.updateMatrixWorld(true); return car; }

// The car's cut-out and screen materials are drawn a little nearer than they are; edge on, that shows bits of the cabin and the engine through the panels as specks. Not here.
export const quiet = car => { car.group.traverse(o => { if (o.isMesh && o.material.polygonOffset) { o.material.polygonOffsetFactor = 0; o.material.polygonOffsetUnits = Math.max(-2, o.material.polygonOffsetUnits); } }); return car; };

// A plate of our own in place of the ones that came with the model.
export function plate(car) { const c = document.createElement('canvas'), x = c.getContext('2d'); c.width = 1024; c.height = 512; x.fillStyle = '#15161a'; x.fillRect(0, 0, 1024, 512); x.fillStyle = '#e4e5e8'; x.textAlign = 'center'; x.textBaseline = 'middle'; x.font = 'italic 800 148px "DejaVu Sans", Arial, sans-serif'; x.fillText('UPDRAFT', 512, 262); const map = new T.CanvasTexture(c); map.colorSpace = T.SRGBColorSpace; map.anisotropy = 8;
  car.group.traverse(o => { if (!o.isMesh || o.userData.mat !== 'ext_black_41') return; const g = o.geometry = o.geometry.clone(), p = g.attributes.position, uv = new Float32Array(p.count * 2); let back = [9, 9, -9, -9], front = [9, 9, -9, -9]; for (let i = 0; i < p.count; i++) { const b = p.getZ(i) > 0 ? back : front, X = p.getX(i), Y = p.getY(i); b[0] = Math.min(b[0], X); b[1] = Math.min(b[1], Y); b[2] = Math.max(b[2], X); b[3] = Math.max(b[3], Y); }
    for (let i = 0; i < p.count; i++) { const r = p.getZ(i) > 0, b = r ? back : front, u = (p.getX(i) - b[0]) / (b[2] - b[0]); uv[i * 2] = r ? u : 1 - u; uv[i * 2 + 1] = (p.getY(i) - b[1]) / (b[3] - b[1]); } g.setAttribute('uv', new T.BufferAttribute(uv, 2)); const m = o.material = new T.MeshStandardMaterial({ map, metalness: 0, roughness: .4 }); }); }
