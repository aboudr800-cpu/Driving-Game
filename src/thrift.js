// Ways to draw the same picture with less work: simple stand-ins for things that are only seen as a shadow or in a reflection.
import * as T from 'three';

export const SHADE = 1, STAND = 2; // layers: only ever a shadow; a shadow and a reflection. Neither is in the camera's own view.

// One shape out of many, with every corner moved onto a grid of `grid` metres: a shadow map cannot show anything finer, and whatever collapses or lies on top of another is left out.
export function clump(geos, grid = .02) {
  const ids = new Map(), had = new Set(), sum = [], ix = [], k = 1 / grid; let n = 0;
  for (const g of geos) {
    const p = g.attributes.position, at = new Uint32Array(p.count), I = g.index;
    for (let i = 0; i < p.count; i++) { const x = p.getX(i), y = p.getY(i), z = p.getZ(i), key = (Math.round(x * k) + 4096) * 67108864 + (Math.round(y * k) + 4096) * 8192 + Math.round(z * k) + 4096; let id = ids.get(key); if (id === undefined) { ids.set(key, id = n++); sum.push(0, 0, 0, 0); } const o = id * 4; sum[o] += x; sum[o + 1] += y; sum[o + 2] += z; sum[o + 3]++; at[i] = id; }
    for (let i = 0, m = I ? I.count : p.count; i < m; i += 3) { const a = at[I ? I.getX(i) : i], b = at[I ? I.getX(i + 1) : i + 1], c = at[I ? I.getX(i + 2) : i + 2]; if (a === b || b === c || a === c) continue; const lo = Math.min(a, b, c), hi = Math.max(a, b, c), one = (lo * 262144 + a + b + c - lo - hi) * 262144 + hi; if (!had.has(one)) { had.add(one); ix.push(a, b, c); } }
  }
  const pos = new Float32Array(n * 3); for (let i = 0; i < n; i++) for (let j = 0; j < 3; j++) pos[i * 3 + j] = sum[i * 4 + j] / sum[i * 4 + 3];
  const out = new T.BufferGeometry(); out.setAttribute('position', new T.BufferAttribute(pos, 3)); out.setIndex(new T.BufferAttribute(n > 65535 ? new Uint32Array(ix) : new Uint16Array(ix), 1)); out.computeBoundingSphere(); return out;
}

// Something that throws a shadow and is never seen itself.
const unseen = new T.MeshBasicMaterial({ side: T.DoubleSide });
export function shadeOnly(geo) { const m = new T.Mesh(geo, unseen); m.layers.set(SHADE); m.castShadow = true; m.name = 'shade'; return m; }

// Single and repeated things would otherwise take turns with one shadow material, which has the renderer look its shader up again at every change.
export const repeatedDepth = new T.MeshDepthMaterial();
export const depthFor = m => { if (m.isInstancedMesh && !m.customDepthMaterial && !m.material.alphaTest) m.customDepthMaterial = repeatedDepth; return m; };

// The same corners in squares of the map, so that only what is in view is drawn; and once more in big steps, for reflections. `n` cells a side, `S` metres each.
export function patches(geo, n, across, coarse) {
  const list = [], P = geo.attributes.position, share = () => { const g = new T.BufferGeometry(); for (const k in geo.attributes) g.setAttribute(k, geo.attributes[k]); return g; }, cut = (i0, i1, j0, j1, s) => { const I = []; for (let j = j0; j < j1; j += s) for (let i = i0; i < i1; i += s) { const a = j * (n + 1) + i, b = a + s, c = a + s * (n + 1), d = c + s; I.push(a, c, b, b, c, d); } return new T.BufferAttribute(new Uint32Array(I), 1); };
  const w = n / across, box = new T.Box3(), v = new T.Vector3(); for (let j = 0; j < across; j++) for (let i = 0; i < across; i++) { const g = share(); g.setIndex(cut(i * w, (i + 1) * w, j * w, (j + 1) * w, 1)); box.makeEmpty(); for (let k = 0; k < g.index.count; k += 3) box.expandByPoint(v.fromBufferAttribute(P, g.index.getX(k))); g.boundingSphere = box.getBoundingSphere(new T.Sphere()); list.push(g); }
  const far = share(); far.setIndex(cut(0, n, 0, n, coarse)); far.computeBoundingSphere(); return { list, far };
}
