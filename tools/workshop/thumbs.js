// Runs inside the workshop page (thumbs.mjs asks for it): small pictures of every rim, finish and tire, made with the real kit in the workshop's own light.
import * as T from 'three';
import { FINISHES, RimCorner, STYLES, loadStyle } from '../../src/rimKit.js';
import { tireReady } from '../../src/tireKit.js';
import { TIRES, corner } from '../../src/wheelFit.js';

const { studio } = globalThis.shop, r = new T.WebGLRenderer({ antialias: true, alpha: true, preserveDrawingBuffer: true }); r.toneMapping = T.ACESFilmicToneMapping; const pm = new T.PMREMGenerator(r);
let table, card; const scene = new T.Scene(), cam = new T.PerspectiveCamera(18, 1, .1, 10), hold = new T.Group(); scene.add(hold);
{ // the soft boxes of a table for small things: brighter from the front than the studio, so that black rims show their shape
  const q = new T.Scene(), box = (w, h, x, y, z, k) => { const m = new T.Mesh(new T.PlaneGeometry(w, h), new T.MeshBasicMaterial({ color: new T.Color(k, k, k * 1.03), side: T.DoubleSide })); m.position.set(x, y, z); m.lookAt(0, 0, 0); q.add(m); }; q.background = new T.Color(.05, .053, .06);
  box(5, 2.2, 0, 5, 1.5, 7); box(1.3, 5, -4.2, 1.0, 3.2, 5.5); box(1.0, 4, 4.6, .4, 2.2, 3.4); box(3, .7, .8, -3.6, 3.5, 1.0); box(1.6, 1.6, 1.6, 2.2, 5, 1.8); table = pm.fromScene(q, .01).texture;
  box(9, 9, -2.5, 1.2, 8.5, .42); box(2.6, 3.4, 1.6, 1.0, 6, 1.1); card = pm.fromScene(q, .02).texture; } // and for the finishes a wide pale card behind the camera, for flat metal to mirror
const sun = new T.DirectionalLight(0xffffff, 1.5); sun.position.set(-1.5, 2.6, 3); sun.castShadow = true; sun.shadow.mapSize.set(2048, 2048); Object.assign(sun.shadow.camera, { left: -.4, right: .4, top: .4, bottom: -.4, near: 1, far: 7 }); sun.shadow.bias = -.0004; sun.shadow.normalBias = .001; r.shadowMap.enabled = true; scene.add(sun);
const wheel = new RimCorner('front', 'left'); hold.add(wheel.group);
const put = async (style, look, end, hide) => { const st = await loadStyle(style), info = corner('m4', { style, front: { size: 20, width: 11, spacing: 20, concave: .8, ...end } }, 'front'); if (hide.includes('disc')) info.brake = { scale: .1, z: -.1 }; if (end?.tire) await tireReady(end.tire); wheel.set(st, info, { ...look, tire: end?.tire, stretch: 0 }); for (const n of hide) wheel.parts[n].visible = false; return info; };
const RUBBER = ['side', 'tread', 'back', 'rubber'], BRAKE = ['disc', 'caliper'];
function snap(w, h) { // four times as large, then made small: smoother than any edge the graphics card draws
  const k = 3; r.setPixelRatio(1); r.setSize(w * k, h * k); cam.aspect = w / h; cam.updateProjectionMatrix(); r.render(scene, cam); const c = document.createElement('canvas'); c.width = w; c.height = h; const x = c.getContext('2d'); x.imageSmoothingQuality = 'high'; x.drawImage(r.domElement, 0, 0, w, h); return c.toDataURL('image/webp', .84); }
const from = (yaw, pitch, far, at) => { const a = new T.Vector3(...at); cam.position.set(Math.sin(yaw) * Math.cos(pitch), Math.sin(pitch), Math.cos(yaw) * Math.cos(pitch)).multiplyScalar(far).add(a); cam.lookAt(a); };
export const names = () => [...STYLES.map(s => s.id), ...Object.keys(FINISHES).map(f => 'finish-' + f), ...TIRES.map(t => 'tire-' + t.id)];
export async function one(name) {
  hold.rotation.set(0, 0, 0); r.toneMappingExposure = 1.15; scene.environment = name.startsWith('finish-') ? card : table;
  if (name.startsWith('finish-')) { if (/black|carbon|forged|graphite|gunmetal|smoked|hyper/.test(name) && !/machined/.test(name)) r.toneMappingExposure = 2.3; await put('strada', { face: name.slice(7) }, {}, [...RUBBER, ...BRAKE, 'bits']); from(-.34, .10, .60, [.004, .158, .055]); return snap(176, 138); }
  if (name.startsWith('tire-')) { r.toneMappingExposure = 1.9; await put('strada', { face: 'satin-black' }, { size: 19, width: 11, tire: name.slice(5) }, []); from(.72, .16, 1.72, [.045, .165, .03]); return snap(224, 224); }
  const dark = { black: 2.5, 'satin-black': 2.9, graphite: 1.9, gunmetal: 1.9, smoked: 1.7 }[STYLES.find(s => s.id === name).finish]; if (dark) r.toneMappingExposure = dark; // a black rim is photographed with more light, or its shape is lost
  const info = await put(name, {}, {}, [...RUBBER, ...BRAKE]); from(-.30, .10, 1.93, [-.012, 0, info.lip - .06]); return snap(224, 224);
}
