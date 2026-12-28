// Many copies of one thing, drawn in one go.
import * as T from 'three';

// For shadows three.js has one plain material that everything shares, and each change from a single object to many copies, some 40 a frame, made it look the
// shader up again. So the copies have one of their own. What has holes cut in it keeps three's: a leaf would otherwise throw the shadow of a whole card.
export const SOLID = new T.MeshDepthMaterial(), holed = m => m.alphaTest > 0 || m.alphaToCoverage || !!m.alphaMap || !!m.displacementMap;
export const depthFor = m => { if (m.isInstancedMesh && !m.customDepthMaterial && !holed(m.material)) m.customDepthMaterial = SOLID; return m; };
export const many = (geo, mat, most) => depthFor(new T.InstancedMesh(geo, mat, most));

// Sends the first `n` entries of a list to the graphics card, not the empty rest of it. None at all must stay none: a length of 0 would mean everything.
export function send(list, n) { list.clearUpdateRanges(); if (!n) return; list.addUpdateRange(0, n * list.itemSize); list.needsUpdate = true; }

// Writes where one copy stands into place `i`: turned by `a` about the upright, `size` across and `tall` high. To the last bit what Matrix4.compose makes of such a turn.
export function upright(out, i, x, y, z, a, size, tall = size) {
  const s = Math.sin(a / 2), c = Math.cos(a / 2), d = s + s, k = i * 16, on = (1 - s * d) * size, off = c * d * size;
  out[k] = out[k + 10] = on; out[k + 2] = -off; out[k + 8] = off; out[k + 5] = tall; out[k + 12] = x; out[k + 13] = y; out[k + 14] = z; out[k + 15] = 1;
  out[k + 1] = out[k + 3] = out[k + 4] = out[k + 6] = out[k + 7] = out[k + 9] = out[k + 11] = 0;
}
