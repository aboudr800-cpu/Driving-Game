// The shift paddles behind the wheel: left one up, right one down. They turn with the wheel, and each click swings one towards the driver and lets it spring back.
// Where they are in each model was measured by tools/driver/paddle.py. Boxes and hinges: to the driver's right, up along the wheel, towards the driver.
import * as T from 'three';
import { piece, remember } from './pieces.js';
import SETS from './paddles.json' with { type: 'json' };

const smooth = (a, b, x) => { x = Math.min(1, Math.max(0, (x - a) / (b - a))); return x * x * (3 - 2 * x); };
export const hasPaddles = id => id in SETS;
// One click: two fingers stretch out behind the paddle, pull it, hold it a moment and let go.
export const click = t => smooth(.09, .17, t) * (1 - smooth(.27, .4, t));
export const stretch = t => smooth(0, .08, t) * (1 - smooth(.09, .16, t));
const TRAVEL = 1.6; // the paddles swing this much further than paddles.json says, so that a click can be seen; a car with its own `travel` there goes by that. The fingers in seats.json are fitted to the whole swing (tools/driver/paddlefit.py)
// `nearer` (out, towards the driver, from, to): the outer end of the paddle is that much closer to the hand, so that the fingers reach it; between the two places its arms are bent. The Huracan's broad blades are drawn in instead (`out` below nought), so that the fingers get round their outer edge.

// These models came with - on the left and + on the right. Left shifts up here, so the marks trade places: each side is mirrored onto the other's spot. Done once, when the model is loaded.
// A box (as above) picks out a mark; without one the marks are part of the paddles, and those trade places whole.
// The SVJ's hang loose in the body and stayed behind when the wheel turned: they first move over to the wheel. So do the Huracan's whole paddles, which its model has on the steering column (`loose`: the group they are in).
export function swapMarks(model, id) {
  const [mat, box, loose] = SETS[id]?.marks ?? [], whole = SETS[id]?.loose; if (!mat && !whole) return model;
  const ax = new T.Vector3().fromArray(model.steering.axis).normalize(), up = new T.Vector3(0, 1, 0).addScaledVector(ax, -ax.y).normalize(), side = new T.Vector3().crossVectors(up, ax), v = new T.Vector3();
  for (const [from, mat_, box_] of whole ? SETS[id].parts.map(([m, b]) => [whole, m, b]) : loose ? [[loose, mat, box]] : []) hang(model, from, mat_, box_, { side, up, ax });
  if (!mat) return model;
  for (const part of model.parts) { if (part.group !== 'steering' || part.mat !== mat) continue;
    const { position: p, normal: n } = part.geo.attributes, ix = part.geo.index, on = new Int8Array(p.count), at = i => { v.fromBufferAttribute(p, i); return [v.dot(side), v.dot(up), v.dot(ax)]; };
    for (let i = 0; i < p.count; i++) { const [x, y, z] = at(i); on[i] = !box || [Math.abs(x), y, z].every((k, j) => k > box[j * 2] && k < box[j * 2 + 1]) ? x > 0 ? 2 : 1 : 0; }
    for (let more = true; more;) { more = false; for (let i = 0; i < ix.count; i += 3) { const t = [0, 1, 2].map(k => ix.getX(i + k)); if (t.some(k => on[k]) && !t.every(k => on[k])) { for (const k of t) on[k] = 0; more = true; } } } // a piece that reaches out of the box is not the mark
    const lo = [[9, 9, 9], [9, 9, 9]], hi = [[-9, -9, -9], [-9, -9, -9]]; for (let i = 0; i < p.count; i++) if (on[i]) { const s = on[i] - 1, q = at(i); q[0] = Math.abs(q[0]); q.forEach((k, j) => { lo[s][j] = Math.min(lo[s][j], k); hi[s][j] = Math.max(hi[s][j], k); }); }
    const mid = lo.map((l, s) => l.map((k, j) => (k + hi[s][j]) / 2)), to = [0, 1].map(s => new T.Vector3().addScaledVector(side, (mid[1 - s][0] - mid[s][0]) * (s ? -1 : 1)).addScaledVector(up, mid[1 - s][1] - mid[s][1]).addScaledVector(ax, mid[1 - s][2] - mid[s][2]));
    for (let i = 0; i < p.count; i++) if (on[i]) { v.fromBufferAttribute(p, i).addScaledVector(side, -2 * v.dot(side)).add(to[on[i] - 1]); p.setXYZ(i, v.x, v.y, v.z); v.fromBufferAttribute(n, i).addScaledVector(side, -2 * v.dot(side)); n.setXYZ(i, v.x, v.y, v.z); }
    for (let i = 0; i < ix.count; i += 3) if (on[ix.getX(i)] && on[ix.getX(i + 1)] && on[ix.getX(i + 2)]) { const a = ix.getX(i + 1); ix.setX(i + 1, ix.getX(i + 2)); ix.setX(i + 2, a); } // a mirrored triangle faces the other way
  }
  return model;
}

// Takes what lies in the box out of another group of the model and hangs it on the wheel.
function hang(model, from, mat, box, { side, up, ax }) {
  for (const part of model.parts.filter(p => p.group === from && p.mat === mat)) {
    const v = new T.Vector3(), all = part.geo, geo = new T.BufferGeometry(), keep = [], take = [], kept = [], took = [], hub = new T.Vector3().fromArray(model.steering.at); for (const k in all.attributes) geo.setAttribute(k, k === 'position' ? all.attributes[k].clone() : all.attributes[k]);
    const p = geo.attributes.position; for (let i = 0; i < p.count; i++) { v.fromBufferAttribute(p, i).sub(hub); p.setXYZ(i, v.x, v.y, v.z); }
    const ix = all.index.array; for (let i = 0; i < ix.length; i += 3) { const t = [ix[i], ix[i + 1], ix[i + 2]], in_ = t.every(j => { v.fromBufferAttribute(p, j); return [Math.abs(v.dot(side)), v.dot(up), v.dot(ax)].every((k, j) => k > box[j * 2] && k < box[j * 2 + 1]); }); (in_ ? take : keep).push(...t); (in_ ? took : kept).push(i / 3); }
    if (!take.length) continue; geo.setIndex(take); geo.userData.cut = remember(all, took); all.userData.cut = remember(all, kept); all.setIndex(keep); geo.computeBoundingBox(); geo.computeBoundingSphere(); model.parts.push({ group: 'steering', mat, geo });
  }
}

export class Paddles {
  // car: the RealCar whose wheel (car.rim) they are on; id: null for a car without them.
  constructor(car, id) {
    this.since = [9, 9]; this.pull = [0, 0]; this.open = [0, 0]; this.sides = []; this.clicked = false; const set = SETS[id]; if (!set) return; const travel = set.travel ?? TRAVEL, wide = set.nearer;
   
    const ax = car.axis, up = new T.Vector3(0, 1, 0).addScaledVector(ax, -ax.y).normalize(), side = new T.Vector3().crossVectors(up, ax), at = new T.Vector3(), M = new T.Matrix4().makeBasis(side, up, ax);
    for (const s of [-1, 1]) {
      const g = new T.Group(), swing = new T.Group(), hinge = new T.Vector3(...set.hinge[s > 0 ? 1 : 0]).applyMatrix4(M); g.position.copy(hinge); g.add(swing);
      for (const m of [...car.rim.children]) for (const [mat, b] of set.parts) { if (!m.isMesh || m.material !== car.mats[mat]) continue;
        const p = m.geometry.attributes.position, ix = m.geometry.index.array, here = new Uint8Array(p.count), take = [], stay = [];
        for (let i = 0; i < p.count; i++) { at.fromBufferAttribute(p, i); const x = at.dot(side) * s, y = at.dot(up), z = at.dot(ax); here[i] = x > b[0] && x < b[1] && y > b[2] && y < b[3] && z > b[4] && z < b[5]; }
        for (let i = 0; i < ix.length; i += 3) (here[ix[i]] && here[ix[i + 1]] && here[ix[i + 2]] ? take : stay).push(i / 3); if (!take.length) continue;
        const part = l => { const n = car.own(piece(m.geometry, l)); if (wide && l === take) { const q = p.clone(); for (const i of new Set(n.index.array)) { at.fromBufferAttribute(p, i); const k = Math.min(1, Math.max(0, (at.dot(side) * s - wide[2]) / (wide[3] - wide[2]))); at.addScaledVector(side, s * wide[0] * k).addScaledVector(ax, wide[1] * k); q.setXYZ(i, at.x, at.y, at.z); } n.setAttribute('position', q); } return n; };
        const x = new T.Mesh(part(take), m.material); x.castShadow = m.castShadow; x.receiveShadow = m.receiveShadow; x.position.copy(hinge).negate(); m.geometry = part(stay); swing.add(x); }
      car.rim.add(g); this.sides.push({ swing, up, turn: -s * set.far * travel });
    }
  }
  // Only the paddle of that way moves: the left one for a higher gear, the right one for a lower one.
  tap(way) { if (this.sides.length) { this.since[way > 0 ? 0 : 1] = 0; this.clicked = true; } }
  // Every change of gear is a click, whether the player or the automatic chose it, and so is a pull that the gearbox refuses.
  watch(car) {
    const { gear, taps } = car, was = this.seen; this.seen = { gear, taps }; if (!was) return;
    if (taps !== was.taps) this.tap(car.tapWay); else if (gear !== was.gear && gear > 0 && was.gear > 0) this.tap(gear - was.gear);
  }
  update(dt) {
    this.sides.forEach((p, i) => {
      const t = this.since[i] += dt, to = click(t); this.pull[i] += Math.max(-dt * 14, Math.min(dt * 18, to - this.pull[i])); this.open[i] = stretch(t); // a quick second click starts from where the first one is
      p.swing.quaternion.setFromAxisAngle(p.up, p.turn * this.pull[i]);
    });
  }
}
