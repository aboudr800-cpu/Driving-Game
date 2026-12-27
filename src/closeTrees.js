// The trees right beside the road, close enough to see their twigs: real trunks, branches and tufts of needles or leaves (made by tools/grow_trees.py).
import * as T from 'three';
import { bytes } from './bytes.js';
const FILES = import.meta.glob('./scenery/trees/close/*.{bin,webp}', { eager: true, import: 'default', query: '?url' });

// The mesh file: a head that says what is in it, then for each part its corners, the way they face, their place in the picture, and the triangles.
export function unpackTree(buf) {
  const size = new DataView(buf).getUint32(0, true), head = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 4, size))); let at = 4 + size; const parts = {};
  for (const [name, p] of Object.entries(head.parts)) {
    const pos = new Int16Array(buf, at, p.verts * 4), nor = new Int8Array(buf, at += p.verts * 8, p.verts * 4), uv = new Uint16Array(buf, at += p.verts * 4, p.verts * 2), ix = new Uint16Array(buf, at += p.verts * 4, p.tris * 3); at += p.tris * 6 + p.tris % 2 * 2;
    parts[name] = { pos: Float32Array.from({ length: p.verts * 3 }, (_, i) => pos[(i / 3 | 0) * 4 + i % 3] / 32767 * p.scale), deep: Float32Array.from({ length: p.verts }, (_, i) => pos[i * 4 + 3] / 32767), nor: Float32Array.from({ length: p.verts * 3 }, (_, i) => nor[(i / 3 | 0) * 4 + i % 3] / 127), uv: Float32Array.from({ length: p.verts * 2 }, (_, i) => p.uv[i % 2] + uv[i] / 65535 * p.uv[2 + i % 2]), ix };
  }
  return { tall: head.tall, parts };
}
export async function loadClose() {
  const pics = {}, trees = {}; await Promise.all(Object.entries(FILES).map(async ([k, from]) => {
    const [, name, kind] = k.match(/(\w+)\.(bin|webp)$/), b = await bytes(from);
    if (kind === 'webp') { const t = pics[name] = new T.Texture(await createImageBitmap(new Blob([b], { type: 'image/webp' }), { premultiplyAlpha: 'none', colorSpaceConversion: 'none' })); t.flipY = false; t.wrapS = t.wrapT = T.RepeatWrapping; t.anisotropy = 8; if (!name.endsWith('_n')) t.colorSpace = T.SRGBColorSpace; t.needsUpdate = true; return; }
    const { tall, parts } = unpackTree(await new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer());
    trees[name] = { tall, ...Object.fromEntries(Object.entries(parts).map(([p, d]) => { const g = new T.BufferGeometry(); for (const [a, v, n] of [['position', d.pos, 3], ['normal', d.nor, 3], ['uv', d.uv, 2], ['deep', d.deep, 1]]) g.setAttribute(a, new T.BufferAttribute(v, n)); g.setIndex(new T.BufferAttribute(d.ix, 1)); return [p, g]; })) };
  })); return { pics, trees };
}
