// The shift paddles behind the wheel: right one up, left one down. They turn with the wheel, and each click swings one towards the driver and lets it spring back.
// Where they are in each model was measured by tools/driver/paddle.py. Boxes and hinges: to the driver's right, up along the wheel, towards the driver.
import * as T from 'three';
import SETS from './paddles.json' with { type: 'json' };

const smooth = (a, b, x) => { x = Math.min(1, Math.max(0, (x - a) / (b - a))); return x * x * (3 - 2 * x); };
export const hasPaddles = id => id in SETS;
// One click: the fingers get there, pull, and let go.
export const click = t => smooth(.05, .1, t) * (1 - smooth(.16, .26, t));

export class Paddles {
  // car: the RealCar whose wheel (car.rim) they are on; id: null for a car without them.
  constructor(car, id) {
    this.since = [9, 9]; this.pull = [0, 0]; this.sides = []; const set = SETS[id]; if (!set) return;
    const ax = car.axis, up = new T.Vector3(0, 1, 0).addScaledVector(ax, -ax.y).normalize(), side = new T.Vector3().crossVectors(up, ax), at = new T.Vector3(), M = new T.Matrix4().makeBasis(side, up, ax);
    for (const s of [-1, 1]) {
      const g = new T.Group(), swing = new T.Group(), hinge = new T.Vector3(...set.hinge[s > 0 ? 1 : 0]).applyMatrix4(M); g.position.copy(hinge); g.add(swing);
      for (const m of [...car.rim.children]) for (const [mat, b] of set.parts) { if (!m.isMesh || m.material !== car.mats[mat]) continue;
        const p = m.geometry.attributes.position, ix = m.geometry.index.array, here = new Uint8Array(p.count), take = [], stay = [];
        for (let i = 0; i < p.count; i++) { at.fromBufferAttribute(p, i); const x = at.dot(side) * s, y = at.dot(up), z = at.dot(ax); here[i] = x > b[0] && x < b[1] && y > b[2] && y < b[3] && z > b[4] && z < b[5]; }
        for (let i = 0; i < ix.length; i += 3) (here[ix[i]] && here[ix[i + 1]] && here[ix[i + 2]] ? take : stay).push(ix[i], ix[i + 1], ix[i + 2]); if (!take.length) continue;
        const part = l => { const n = car.own(new T.BufferGeometry()); for (const k in m.geometry.attributes) n.setAttribute(k, m.geometry.attributes[k]); n.setIndex(l); n.boundingBox = m.geometry.boundingBox; n.boundingSphere = m.geometry.boundingSphere; return n; };
        const x = new T.Mesh(part(take), m.material); x.castShadow = m.castShadow; x.receiveShadow = m.receiveShadow; x.position.copy(hinge).negate(); m.geometry = part(stay); swing.add(x); }
      car.rim.add(g); this.sides.push({ swing, up, turn: -s * set.far });
    }
  }
  tap(way) { if (this.sides.length) this.since[way > 0 ? 1 : 0] = 0; }
  update(dt) { this.sides.forEach((p, i) => { this.since[i] += dt; const k = this.pull[i] = click(this.since[i]); p.swing.quaternion.setFromAxisAngle(p.up, p.turn * k); }); }
}
