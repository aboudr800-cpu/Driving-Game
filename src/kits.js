// The body kits in three.js: fetches a kit when a car first wears it, and hangs it on a RealCar. What a kit is called and does to the car is in kits/list.js, its files are kits/<id>.bin and kits/<id>-far.bin and its materials kits/<id>.js.
// All three are made in tools/widebody/<id>; `npm run kits` copies them here once they are finished.
import * as T from 'three';
import { bytes } from './bytes.js';
import { once } from './stock.js';
import { mats as afterburner } from './kits/afterburner.js';
import { mats as apex } from './kits/apex.js';
import { kitOf } from './kits/list.js';
import { mats as updraft } from './kits/updraft.js';

const FILES = import.meta.glob('./kits/*.bin', { query: '?inline', import: 'default', eager: true }), MATS = { afterburner, apex, updraft }, kits = {}, SLICE = 4;
const rest = () => new Promise(r => setTimeout(r));

// Its meshes, and which triangles of the car's own make way for them. Opened a little at a time, as it can happen while driving.
const open = once('kit', async key => {
  const b = await new Response(new Blob([await bytes(FILES[`./kits/${key}.bin`])]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer(), n = new DataView(b).getUint32(0, true), h = JSON.parse(new TextDecoder().decode(new Uint8Array(b, 4, n))), o = 4 + n; let since = performance.now();
  for (const p of h.parts) {
    const g = p.geo = new T.BufferGeometry(), raw = new Uint16Array(b, o + p.pos, p.verts * 4), oct = new Int16Array(b, o + p.nor, p.verts * 2), at = new Float32Array(p.verts * 3), nor = new Int16Array(p.verts * 4), shade = new Float32Array(p.verts);
    for (let i = 0; i < p.verts; i++) {
      if (!(i & 4095) && performance.now() - since > SLICE) { await rest(); since = performance.now(); }
      for (let k = 0; k < 3; k++) at[i * 3 + k] = p.lo[k] + raw[i * 4 + k] / 65535 * p.size[k]; shade[i] = raw[i * 4 + 3] / 65535;
      let x = oct[i * 2] / 32767, y = oct[i * 2 + 1] / 32767; const z = 1 - Math.abs(x) - Math.abs(y); if (z < 0) { const u = x; x = (1 - Math.abs(y)) * (x < 0 ? -1 : 1); y = (1 - Math.abs(u)) * (y < 0 ? -1 : 1); } const l = 32767 / Math.sqrt(x * x + y * y + z * z); nor[i * 4] = x * l; nor[i * 4 + 1] = y * l; nor[i * 4 + 2] = z * l;
    }
    g.setAttribute('position', new T.BufferAttribute(at, 3)); g.setAttribute('normal', new T.InterleavedBufferAttribute(new T.InterleavedBuffer(nor, 4), 3, 0, true)); g.setAttribute('shade', new T.BufferAttribute(shade, 1)); g.setIndex(new T.BufferAttribute(new (p.wide ? Uint32Array : Uint16Array)(b, o + p.idx, p.tris * 3), 1));
    if (p.uv !== undefined) { const u = new Uint16Array(b, o + p.uv, p.verts * 2), v = new Float32Array(p.verts * 2); for (let i = 0; i < v.length; i++) v[i] = p.uvLo[i & 1] + u[i] / 65535 * p.uvSize[i & 1]; g.setAttribute('uv', new T.BufferAttribute(v, 2)); }
    g.computeBoundingSphere();
  }
  h.gone = new Map(); for (const c of h.cut) if (!c.set) { const bits = new Uint8Array(b, o + c.at, Math.ceil(c.tris / 8)), was = h.gone.get(c.part); h.gone.set(c.part, was ? was.map((v, i) => v | bits[i]) : bits); } kits[key] = h;
});
const named = (id, near) => near ? id : id + '-far';
export const loadBodyKit = (id, near = true) => open(named(id, near));

// What is left of one of the car's own meshes. Made once and kept with the kit, so that a car can be built anew without another copy. interior.js reads `from`: which triangles of which part these are.
function left(kit, part, src) {
  const all = kit.left ??= new Map(); let g = all.get(src); if (g) return g; const bits = kit.gone.get(part), at = src.index.array, keep = [], from = []; for (let t = 0; t < at.length / 3; t++) if (!(bits[t >> 3] >> (t & 7) & 1)) { keep.push(at[t * 3], at[t * 3 + 1], at[t * 3 + 2]); from.push(t); }
  g = new T.BufferGeometry(); for (const k in src.attributes) g.setAttribute(k, src.attributes[k]); g.setIndex(new T.BufferAttribute(src.index.array instanceof Uint32Array ? new Uint32Array(keep) : new Uint16Array(keep), 1)); g.boundingBox = src.boundingBox; g.boundingSphere = src.boundingSphere; g.userData.from = { part, tris: new Uint32Array(from) }; all.set(src, g); return g;
}

// One kit on one car. It stays for as long as that car is there: without it the car is made anew, as its own arches and wing come back.
export class BodyKit {
  // Its file has to be here already, in full or in the light version.
  constructor(car, id, near) {
    this.car = car; this.id = id; const kit = kits[named(id, near)], look = MATS[id](car, kit), own = new Set(Object.values(car.mats)); this.mats = look; this.group = new T.Group(); this.near = this.far = null;
    this.made = Object.values(look).filter(m => !own.has(m)); for (const m of this.made) m.userData.outside = true; // see hollow() in main.js: a grille is no wall
    for (const [part] of kit.gone) { const src = car.model.parts[part].geo; for (const x of car.shell.children) if (x.isMesh && x.geometry === src) { const g = left(kit, part, src); if (g.index.count) x.geometry = g; else x.visible = false; } }
    const out = kitOf(car.spec.id, id)?.spacers; if (out) car.wheels.forEach((g, i) => { g.userData.x += out[i >> 1]; }); // its own wheels, that is: rims from rimKit.js know their place
    car.shell.add(this.group); this.detail(near);
  }
  level(near) {
    const side = near ? 'near' : 'far'; if (this[side]) return this[side]; const kit = kits[named(this.id, near)]; if (!kit) return null; const g = this[side] = new T.Group(); this.group.add(g);
    for (const [i, p] of kit.parts.entries()) if (!p.set || p.set === 'wing') { const x = new T.Mesh(p.geo, this.mats[p.mat] ?? this.car.mats[p.mat.replace(/^car:/, '')]); x.castShadow = x.receiveShadow = p.mat !== 'contact'; x.name = 'kit ' + p.mat; x.userData.kit = [named(this.id, near), i]; g.add(x); } return g;
  }
  // The version for close by, or the light one. Whichever is here is shown until the right one is.
  detail(near) { this.want = near; const g = this.level(near) ?? this.level(!near); for (const x of this.group.children) x.visible = x === g; return g === this[near ? 'near' : 'far']; }
  dispose() { for (const m of this.made) m.dispose(); this.group.removeFromParent(); }
}
