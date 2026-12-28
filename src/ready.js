// Gets a car ready to be drawn while the one before it is still on screen: its pictures go to the graphics card and its shaders are built a few at a time,
// so changing cars, or a friend changing theirs, never holds up the picture.
const rest = () => new Promise(r => setTimeout(r)), SLICE = 4; // ms of work between two breaths

// Shaders that have been built stay for the next car that needs them; without this they are thrown away with the last car that used them.
export function keep(renderer) { for (const p of renderer.info.programs ?? []) if (!p.kept) { p.kept = true; p.usedTimes++; } }

export async function ready(model, { renderer, scene, camera, target }) {
  try {
    const meshes = new Map(), pictures = new Set(); model.group.traverse(o => { for (const m of [o.material].flat()) if (m && !meshes.has(m)) { meshes.set(m, o); for (const v of Object.values(m)) if (v?.isTexture && v.image) pictures.add(v); } });
    for (const t of pictures) { renderer.initTexture(t); await rest(); }
    const built = []; let since = performance.now();
    for (const o of meshes.values()) { // for the picture the scene is drawn into, or the shaders would be the wrong ones
      const was = renderer.getRenderTarget(); renderer.setRenderTarget(target()); built.push(renderer.compileAsync(o, camera, scene)); renderer.setRenderTarget(was);
      if (performance.now() - since > SLICE) { await rest(); since = performance.now(); }
    }
    await Promise.race([Promise.all(built), new Promise(r => setTimeout(r, 15e3))]); keep(renderer);
    // Some pictures are known only to a shader of their own: leather, weaves, the writing on a tire. They go across now too, and not in the middle of the first frame.
    for (const m of meshes.keys()) for (const u of Object.values(renderer.properties.get(m).uniforms ?? {})) { const v = u?.value; if (v?.isTexture && !v.isRenderTargetTexture && (v.isDataTexture || v.isDataArrayTexture || v.image?.width) && v.version > 0 && !pictures.has(v) && renderer.properties.get(v).__version !== v.version) { pictures.add(v); renderer.initTexture(v); await rest(); } }
  } catch (e) { console.error('Could not prepare the car ahead of time', e); } // it is then prepared when first drawn
}
