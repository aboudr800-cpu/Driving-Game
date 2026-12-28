// Shadows that cost less. The sharp ones close by are drawn afresh every frame. The wide map for 45 to 700 m costs as much again and hardly changes, so it is redone every
// second frame, or as often as 80 times a second on a fast screen; at once when the view jumps. Between times it stays exactly as it was, together with
// the matrix it was drawn with, so its shadows do not move.
import * as T from 'three';
import { SHADE, STAND } from './thrift.js';

// The maps are cut to fit what the camera sees, and the camera widens with speed. Cut to the exact angle, their grid would be another one in every frame of speeding up or braking: shadow edges would
// crawl, and the wide map could never be kept. So they are cut for the next even number of degrees up (`wide`: the last answer), which changes a handful of times between a standstill and top speed.
// It gives way late, half a degree after it could, so that no speed stands on the edge between two.
export const roomy = (fov, wide = 0) => fov <= wide && fov > wide - 2.5 ? wide : Math.ceil(fov / 2 - 1e-6) * 2;

export function thrifty(renderer, shadow) {
  const maps = renderer.shadowMap, draw = maps.render, count = shadow.getViewportCount.bind(shadow), update = shadow.updateMatrices.bind(shadow), kept = new T.Matrix4(), at = new T.Vector3(1e9, 0, 0), way = new T.Vector3(), sun = new T.Vector3(), p = new T.Vector3(), d = new T.Vector3(), l = new T.Vector3(), eye = new T.PerspectiveCamera(); let near = false, busy = false, frames = 0, last = 0, fov = 0, wide = 0;
  const fit = ({ aspect, near, far, matrixWorld }) => { Object.assign(eye, { fov: wide, aspect, near, far }); eye.updateProjectionMatrix(); eye.matrixWorld.copy(matrixWorld); return eye; };
  shadow.getViewportCount = () => busy && near ? 1 : count();
  shadow.updateMatrices = (light, camera) => { if (near) kept.copy(shadow._matrices[1]); update(light, fit(camera)); if (near) shadow._matrices[1].copy(kept); };
  maps.render = (lights, scene, camera) => {
    const light = lights.find(o => o.shadow === shadow); if (!light || !maps.autoUpdate && !maps.needsUpdate) return draw.call(maps, lights, scene, camera);
    const now = performance.now(), size = shadow.mapSize, map = shadow.map; wide = roomy(camera.fov, wide); p.setFromMatrixPosition(camera.matrixWorld); d.set(0, 0, -1).transformDirection(camera.matrixWorld); l.setFromMatrixPosition(light.matrixWorld).normalize();
    near = !!map && map.width === size.x * 2 && map.height === size.y && frames < 3 && (frames < 1 || now - last < 12) && wide === fov && p.distanceToSquared(at) < 36 && d.dot(way) > .9986 && l.dot(sun) > .9999995;
    if (near) { frames++; map.scissorTest = true; map.scissor.set(0, 0, size.x, size.y); } else { frames = 0; last = now; fov = wide; at.copy(p); way.copy(d); sun.copy(l); if (map) { map.scissorTest = false; map.scissor.set(0, 0, map.width, map.height); } }
    busy = true; const seen = camera.layers.mask; camera.layers.enable(SHADE); camera.layers.enable(STAND); // the simple stand-ins count here, and only here
    try { draw.call(maps, lights, scene, camera); } finally { busy = false; camera.layers.mask = seen; }
  };
}
