// Before the first picture, everything that is only seen later (tunnels, rain, fire from the exhaust, mirrors, the finest trees) is made ready and drawn
// once where nobody looks. Otherwise the game stands still for a moment, and the wheel with it, the first time each of them comes into view.
// Anything that is missing here still works: it is then made ready when first seen.
import * as T from 'three';
import { keep } from './ready.js';
const rest = () => new Promise(r => setTimeout(r)), SLICE = 8, LIMIT = 15e3; // ms of work between two breaths; ms for all of it, after which the game starts regardless
const BORES = ['fan', 'light', 'phone', 'exit'], ROADSIDE = ['column', 'lamp']; // pieces that stand in tunnels, and those both maps have along the road

// One small copy of `o`, sharing its shape and material, so nothing of the real scene is touched.
function double(o, geometry = o.geometry, material = o.material, many = o.isInstancedMesh) {
  if (o.isSkinnedMesh) { const d = new T.SkinnedMesh(geometry, material); d.bindMode = o.bindMode; d.bind(o.skeleton, new T.Matrix4()); d.castShadow = d.receiveShadow = true; d.frustumCulled = false; return d; } // the driver
  const d = many ? new T.InstancedMesh(geometry, material, 1) : o.isPoints ? new T.Points(geometry, material) : o.isLine ? new T.LineSegments(geometry, material) : o.isSprite ? new T.Sprite(material) : new T.Mesh(geometry, material);
  if (many) { d.setMatrixAt(0, new T.Matrix4()); if (o.instanceColor) d.setColorAt(0, new T.Color(1, 1, 1)); }
  d.castShadow = !!o.castShadow; d.receiveShadow = !!o.receiveShadow; d.frustumCulled = false; if (o.customDepthMaterial) d.customDepthMaterial = o.customDepthMaterial; return d;
}
// One of everything: each material in the scene, seen or hidden, in each way it is used; and the pieces that are only built when the road gets there.
// `own` marks what the car does not reflect: itself, and what is too fine for it.
function everything(scene, highway, car, more, box) {
  const cast = new T.Group(), had = new Set(), put = (o, ...as) => { const d = double(o, ...as); cast.add(d); return d; }, fine = new Set(highway.fine ?? []); let own = false;
  const take = o => { if (!(o.isMesh || o.isPoints || o.isLine || o.isSprite)) return; const key = [[o.material].flat().map(m => m.uuid), o.isInstancedMesh, o.isSkinnedMesh, !!o.instanceColor, o.castShadow].join(); if (!had.has(key)) { had.add(key); put(o).userData.own = own; } }; for (const o of scene.children) { own = o === car || fine.has(o); o.traverse(take); }
  const solid = { castShadow: true, receiveShadow: true }, dark = { receiveShadow: true };
  for (const m of [highway.lining, highway.concrete, highway.dry, highway.steel]) put(solid, box, m); put({}, box, highway.panel);
  for (const t of highway.trees) { put(solid, t.near, t.matNear, true); put({}, t.far, t.matFar, true); } // the woods, for those who start in town
  const special = highway.propParts, pieces = (parts, mats, names, how) => { for (const n of names) for (const [geo, mat] of parts?.[n] ?? []) put(how, geo, mats[mat], true); }; // the canyon has pieces of its own for most things
  pieces(highway.kitParts, highway.tunnelMats, BORES, dark); pieces(highway.kitParts, highway.kitMats, special ? ROADSIDE : Object.keys(highway.kitParts).filter(n => !BORES.includes(n)), solid); if (special) pieces(special, highway.mats, Object.keys(special), solid);
  for (const [geo, m] of more) put({}, geo, m).userData.own = true; return cast;
}

// `more`: [shape, material] of things that take turns with others on the same object. `alone`: materials and objects that are drawn by themselves, not as part of the scene.
export async function rehearse({ renderer, scene, camera, target, highway, model, more = [], alone = [] }) {
  const until = performance.now() + LIMIT, late = () => performance.now() > until, was = renderer.getRenderTarget(); const box = new T.BoxGeometry(), flat = new T.PlaneGeometry(2, 2); let cast, small, cube, since = performance.now();
  const breathe = async () => { if (performance.now() - since > SLICE) { await rest(); since = performance.now(); } }, into = (t, run, face) => { renderer.setRenderTarget(t, face); try { run(); } finally { renderer.setRenderTarget(was); } };
  try {
    const car = model.group, solo = alone.map(o => o.isMaterial ? double({}, flat, o) : o); cast = everything(scene, highway, car, more, box);
    // The shaders, which the browser builds side by side. The car is left out of what it reflects, so the lamps that shine there can be one fewer.
    for (const bare of [false, true]) for (const d of cast.children) { if (late()) return; if (bare && d.userData.own) continue; const seen = car.visible; if (bare) car.visible = false; into(target(), () => renderer.compile(d, camera, scene)); car.visible = seen; await breathe(); }
    for (const o of solo) { into(target(), () => renderer.compile(o, camera)); await breathe(); }
    // The pictures, one after the other. Those that a shader was given by name are only known now.
    const pictures = new Set(), look = v => { for (const t of [v].flat()) if (t?.isTexture && !t.isRenderTargetTexture && t.version && t.image && t.image.complete !== false) pictures.add(t); };
    for (const { material } of [...cast.children, ...solo]) for (const m of [material].flat()) { Object.values(m).forEach(look); for (const { value } of Object.values(renderer.properties.get(m).uniforms ?? {})) look(value); }
    for (const t of pictures) { if (late()) return; if (renderer.properties.get(t).__version !== t.version) { renderer.initTexture(t); await rest(); } }
    while (!renderer.info.programs.every(p => p.isReady())) { if (late()) return; await rest(); }
    // Some graphics drivers only finish a shader when it is first used, so all of it is drawn: into a picture like the real one, and into a side of a cube like the one the car reflects.
    const eye = new T.PerspectiveCamera(60, 1, 1, 2000), { samples } = target(); small = new T.WebGLRenderTarget(16, 16, { type: T.HalfFloatType, samples }); cube = new T.WebGLCubeRenderTarget(16, { type: T.HalfFloatType });
    cast.position.copy(car.position); eye.position.copy(car.position).add(new T.Vector3(0, 60, 90)); eye.lookAt(car.position); eye.updateMatrixWorld(); // well away from where the game starts, so none of the shadows drawn here are taken over
    const others = scene.children.filter(o => !o.isLight), shown = others.map(o => o.visible), auto = renderer.shadowMap.autoUpdate, sky = scene.background; scene.add(cast); scene.background = null;
    try {
      others.forEach(o => { o.visible = o === car; }); for (let k = 0; k < 2; k++) into(small, () => renderer.render(scene, eye)); // twice, as shadows are drawn with the lamps of the picture before
      car.visible = false; for (const d of cast.children) d.visible = !d.userData.own; renderer.shadowMap.autoUpdate = false; into(cube, () => renderer.render(scene, eye), 0);
      into(small, () => { for (const o of solo) { const v = o.visible; o.visible = true; renderer.render(o, eye); o.visible = v; } });
    } finally { others.forEach((o, i) => { o.visible = shown[i]; }); scene.background = sky; renderer.shadowMap.autoUpdate = auto; scene.remove(cast); }
    keep(renderer);
  } catch (e) { console.error('Could not make everything ready ahead of time', e); } finally { renderer.setRenderTarget(was); cast?.traverse(o => { if (o.isInstancedMesh) o.dispose(); }); for (const o of [box, flat, small, cube]) o?.dispose(); }
}
