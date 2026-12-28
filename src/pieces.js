// A part of a car's model cut in two, so that one piece can move: the shift paddles, the pedals. The colours of the cabin are written down triangle by triangle (interior.js),
// so each piece remembers which triangles of which whole part it has, even when it is cut a second time.
import { BufferGeometry } from 'three';

export const remember = (geo, tris) => { const was = geo.userData.cut; return { of: was?.of ?? geo, tris: Uint32Array.from(tris, t => was ? was.tris[t] : t) }; };
// `tris`: the numbers of the triangles of `geo` that go into this piece. The corners are shared, not copied.
export function piece(geo, tris) {
  const n = new BufferGeometry(), ix = geo.index.array, own = []; for (const t of tris) own.push(ix[t * 3], ix[t * 3 + 1], ix[t * 3 + 2]);
  for (const k in geo.attributes) n.setAttribute(k, geo.attributes[k]); n.setIndex(own); n.boundingBox = geo.boundingBox; n.boundingSphere = geo.boundingSphere; n.userData.cut = remember(geo, tris); return n;
}
