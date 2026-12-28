// The racing driver in every car (model credited in CREDITS.md; built by tools/driver). Hands hold the wheel at ten and two and turn with it, feet work the pedals.
// Bones are placed directly, in the car's own coordinates: x right, y up, z towards the back.
import * as T from 'three';
import SEATS from './seats.json' with { type: 'json' };

const V = (x, y, z) => new T.Vector3(x, y, z), Q = a => new T.Quaternion().fromArray(a), X = V(1, 0, 0), RAD = Math.PI / 180;
const STILL = ['pelvis', 'spine', 'chest', 'neck', 'head', 'clavL', 'clavR'], DIGITS = ['t', 'i', 'm', 'r', 'p'].flatMap(f => [1, 2, 3].map(k => f + k));
const HEAD = new Set(['helmet', 'visor', 'collar']);
const BALL = V(.004, -.105, -.15); // from the ankle to the ball of the foot, sole included
const wrap = a => Math.atan2(Math.sin(a), Math.cos(a)), clamp = (x, a, b) => Math.min(b, Math.max(a, x)), smooth = (a, b, x) => { x = clamp((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); };
export const hasSeat = id => id in SEATS;

// Where each hand is round the wheel. Angles are measured the way the wheel turns to the left, from the top; `at` is where the hand is in the car, `on` where it is on the rim.
// Hands never leave the rim. As in on-board films of track laps, both keep their place on it and the arms cross, one over the top and one below, up to more than a quarter turn. When one nears the end of its reach it eases its grip and slides back along the rim while the other keeps
// steering, then holds again and takes over: the way drivers feed a wheel through their hands. If both run out, the rim slips through their fingers.
export class Hands {
  constructor(spokes = [], home = 61) { this.spokes = spokes.map(a => a * RAD); this.wheel = 0; this.home = home * RAD; this.low = -28 * RAD; this.high = (home + 112) * RAD; this.pair = [1, -1].map(s => ({ s, at: s * this.home, on: s * this.home, lift: 0, hold: 1, vel: 0, to: null })); }
  // How far an angle on the rim is from the nearest spoke. The hand is about 9 cm wide, so it needs some room.
  clear(on) { let d = 9; for (const a of this.spokes) d = Math.min(d, Math.abs(wrap(on - a))); return d; }
  mate(h) { return this.pair[h.s > 0 ? 1 : 0]; }
  easy(h) { let best = h.s * this.home, cost = 9; for (let k = -6; k <= 6; k++) { const at = h.s * this.home + k * 4 * RAD, c = Math.abs(k) * .05 + Math.max(0, 15 * RAD - this.clear(at - this.wheel)) * 8; if (c < cost) { cost = c; best = at; } } return best; }
  // The free place on the rim nearest to the wanted one: within reach, a good way from the other hand, and not past it.
  free(h, want) {
    const m = this.mate(h).at, side = a => Math.floor((a - m) / (2 * Math.PI)), low = this.low + 16 * RAD, high = this.high - 16 * RAD;
    for (const least of [62, 48]) for (let k = 0; k < 40; k++) for (const w of [1, -1]) { const own = clamp(want, low, high) + w * k * 5 * RAD, to = h.s * own; if (own >= low && own <= high && Math.abs(wrap(to - m)) >= least * RAD && side(to) === side(h.at)) return to; }
    return null;
  }
  slide(h, want, back = false) { const to = this.free(h, want); if (to === null) return; h.to = to; h.want = want; h.back = back; h.vel *= .5; }
  update(wheel, dt) {
    const by = wheel - this.wheel, speed = by / Math.max(dt, 1e-3), straight = Math.abs(wheel) < .5 && Math.abs(speed) < 1.2; this.wheel = wheel;
    if (Math.abs(by) > 2.5) { for (const h of this.pair) Object.assign(h, { at: h.s * this.home, on: h.s * this.home - wheel, to: null, lift: 0, hold: 1, vel: 0 }); return; }
    this.calm = Math.abs(speed) < .25 ? (this.calm ?? 0) + dt : 0; const ease = (a, b, r) => a + (b - a) * (1 - Math.exp(-dt * r)), edge = 12 * RAD;
    for (const h of this.pair) {
      const other = this.mate(h); let slip = 0;
      if (h.to !== null) { // along the rim: off gently, across, and gently to a stop
        h.to = this.free(h, h.back ? this.home + h.s * clamp(wheel, -.5, .5) : h.want) ?? h.at; h.hold = 0; const w = h.back ? 8 : 10 + Math.min(8, Math.abs(speed) * 1.1), n = Math.max(1, Math.ceil(dt * 60)), t = dt / n;
        for (let i = 0; i < n; i++) { h.vel += ((h.to - h.at) * w * w - 2 * w * h.vel) * t; h.vel = clamp(h.vel, -10, 10); h.at += h.vel * t; } h.at = h.s * clamp(h.at * h.s, this.low - .1, this.high + .1);
        if (Math.abs(h.to - h.at) < 2.5 * RAD) { h.to = null; h.back = false; h.vel = 0; }
      } else {
        const own = h.at * h.s, out = by * h.s, room = out > 0 ? this.high - own : own - this.low, go = Math.abs(by) < 1e-7 ? 1 : clamp(room / edge, 0, 1); // slower and slower towards the end of its reach
        if (room < edge * .75 && Math.abs(by) > 1e-5 && other.to === null) this.slide(h, this.home + (out > 0 ? -35 : 35) * RAD);
        else if (straight && other.to === null && Math.abs(wrap(h.at - wheel - h.s * this.home)) > .06) this.slide(h, this.home, true);
        else if (!straight && this.calm > 1.5 && other.to === null && Math.abs(own - this.home) > 1.75) this.slide(h, this.easy(h) * h.s); // the wheel is held turned: back to where the arm is at rest
        h.hold = h.hold > .995 ? 1 : ease(h.hold, 1, 16); const k = Math.min(go, h.hold); h.at += by * k; slip = Math.abs(speed) * (1 - k);
      }
      h.on = h.at - wheel; const pass = 1 - smooth(9 * RAD, 17 * RAD, this.clear(h.on)); // fingers open to let a spoke through
      h.lift = ease(h.lift, h.to !== null ? Math.max(.34, pass) : slip > .4 ? Math.max(.26, pass) : 0, 15);
    }
  }
}

// Which foot is on what. Right foot: gas or brake. Left foot: the clutch while a gear goes in, the brake when both are held, else it rests. Stock car drivers always brake with the left (`lefty`).
// A foot comes off one pedal, swings across and then presses the other, which takes it about a third of a second. The car itself answers at once.
export class Feet {
  constructor(clutch, lefty) { this.clutch = clutch; this.lefty = lefty; this.press = { gas: 0, brake: 0, clutch: 0 }; this.right = 0; this.left = { clutch: 0, brake: 0 }; this.vel = {}; this.want = 0; }
  // Moves like a leg does: it gets going, then slows down before it is there.
  swing(k, now, to, w, dt) { const n = Math.max(1, Math.ceil(dt * 90)), t = dt / n; let v = this.vel[k] ?? 0; for (let i = 0; i < n; i++) { v += ((to - now) * w * w - 2 * w * v) * t; now += v * t; } this.vel[k] = v; return clamp(now, 0, 1); }
  update({ gas = 0, brake = 0, shifting = false }, dt) {
    const go = (a, b, r) => a + (b - a) * (1 - Math.exp(-dt * r)), both = this.lefty ? brake > .04 : gas > .08 && brake > .08, P = this.press, L = this.left;
    const want = brake > .04 && !both ? 1 : gas > .02 ? 0 : this.want; this.want = want; const off = want > .5 ? P.gas < .12 : P.brake < .12 || both; // first off the pedal it is on
    this.right = this.swing('right', this.right, off ? want : this.right > .5 ? 1 : 0, 13, dt); L.brake = this.swing('brake', L.brake, both ? 1 : 0, 13, dt); L.clutch = this.swing('clutch', L.clutch, this.clutch && shifting && !both ? 1 : 0, 24, dt);
    P.gas = go(P.gas, want > .5 ? 0 : gas * (1 - smooth(.08, .3, this.right)), 13); P.brake = go(P.brake, brake * Math.max(want > .5 ? smooth(.72, .95, this.right) : 0, smooth(.72, .95, L.brake)), 13); P.clutch = go(P.clutch, this.clutch && shifting ? smooth(.4, .95, L.clutch) : 0, 24);
  }
}

// Takes the triangles that lie whole inside a box out of the car's body, and hangs them on their own group.
function cut(shell, box, own) {
  const [a, b] = box, g = new T.Group(), v = V(0, 0, 0), inside = (p, i) => { v.fromBufferAttribute(p, i); return v.x > a[0] && v.y > a[1] && v.z > a[2] && v.x < b[0] && v.y < b[1] && v.z < b[2]; }, B = new T.Box3(V(...a), V(...b));
  for (const m of [...shell.children]) { if (!m.isMesh || !m.geometry.index || !m.geometry.boundingBox?.intersectsBox(B) || m.material.transparent) continue;
    const p = m.geometry.attributes.position, ix = m.geometry.index.array, into = [], stay = []; for (let i = 0; i < ix.length; i += 3) (inside(p, ix[i]) && inside(p, ix[i + 1]) && inside(p, ix[i + 2]) ? into : stay).push(ix[i], ix[i + 1], ix[i + 2]);
    if (!into.length) continue; const part = l => { const n = own(new T.BufferGeometry()); for (const k in m.geometry.attributes) n.setAttribute(k, m.geometry.attributes[k]); n.setIndex(l); n.boundingBox = m.geometry.boundingBox; n.boundingSphere = m.geometry.boundingSphere; return n; };
    const x = new T.Mesh(part(into), m.material); x.receiveShadow = true; m.geometry = part(stay); g.add(x); }
  return g;
}

const a = V(), b = V(), c = V(), d = V(), e = V(), f = V(), g = V(), q = new T.Quaternion(), r = new T.Quaternion(), m = new T.Matrix4(), n = new T.Matrix4(), one = V(1, 1, 1), size = V();
const basis = (out, dir, side) => { a.copy(dir).normalize(); b.copy(side).addScaledVector(a, -side.dot(a)).normalize(); c.crossVectors(a, b); return out.setFromRotationMatrix(n.makeBasis(a, b, c)); };

export class Driver {
  // model: what read() made of driver.bin. car: the RealCar it sits in.
  constructor(model, car, id, dress) {
    const s = this.seat = SEATS[id], shell = car.shell, B = model.bones; this.car = car; this.k = s.k; this.at = B.map(x => V(...x.at)); this.ix = Object.fromEntries(B.map((x, i) => [x.name, i])); this.up = B.map(x => x.parent);
    this.pos = B.map(() => V()); this.rot = B.map(() => new T.Quaternion()); this.bones = B.map(x => { const o = new T.Bone(); o.name = x.name; o.matrixAutoUpdate = o.matrixWorldAutoUpdate = false; return o; });
    const inverse = B.map(x => new T.Matrix4().compose(V(...x.p), Q(x.q), one).invert()); this.skeleton = new T.Skeleton(this.bones, inverse);
    this.still = STILL.map((k, i) => [this.ix[k], V(...s.still[i]), Q(s.still[i].slice(3))]); this.hold = s.hands.map(h => ({ at: V(...h), q: Q(h.slice(3)) })); this.curl = s.fingers.map(h => h.map(Q));
    this.rest = V(...s.rest); this.axis = car.axis; this.hub = car.steering.position; { const u = V(0, 1, 0); this.high = u.addScaledVector(this.axis, -u.dot(this.axis)).normalize(); this.side = V().crossVectors(this.axis, this.high); } // side: to the driver's left... seen the way the wheel turns
    this.hands = new Hands(s.spokes, s.home); this.touch = (s.reach ?? []).map(h => h.map(l => l.map(Q))); this.near = [0, 0]; this.feet = new Feet(!!s.pedals.clutch, id === 'nascar'); this.back = V(); this.look = 0; this.shown = true;
    this.group = new T.Group(); this.meshes = model.parts.map(p => { const x = new T.SkinnedMesh(p.geo, dress(p.mat)); x.bindMode = 'detached'; x.bind(this.skeleton, new T.Matrix4()); x.castShadow = x.receiveShadow = true; x.name = p.group; x.boundingSphere = new T.Sphere(V(...s.still[2]).add(V(0, -.1, -.35)), 1.25); this.group.add(x); return x; }); shell.add(this.group);
    this.pedals = {}; for (const [name, p] of Object.entries(s.pedals)) { const o = this.pedals[name] = { pad: V(...p.pad), hinge: V(p.pad[0], ...p.hinge), group: null }, arm = Math.hypot(o.pad.y - o.hinge.y, o.pad.z - o.hinge.z); o.far = (o.hinge.y > o.pad.y ? 1 : -1) * .042 / arm;
      o.group = p.box ? cut(shell, p.box, x => car.own(x)) : id === 'nascar' ? this.made(o, dress('steel'), name) : null; if (o.group) { o.inner = new T.Group(); o.inner.position.copy(o.hinge); for (const x of o.group.children) x.position.sub(o.hinge); o.inner.add(...o.group.children); shell.add(o.inner); } }
    this.pose({}, 0);
  }
  // The stock car's footwell is bare, so its pedals are made here: a plate on an arm.
  made(o, mat, name) {
    const g = new T.Group(), box = (w, h, d, x, y, z, tilt) => { const k = new T.Mesh(this.car.own(new T.BoxGeometry(w, h, d)), mat); k.position.set(x, y, z); k.rotation.x = tilt; k.receiveShadow = k.castShadow = true; g.add(k); }, dy = o.hinge.y - o.pad.y, dz = o.hinge.z - o.pad.z, w = name === 'gas' ? .052 : .072, tall = name === 'gas' ? .15 : .06;
    box(w, tall, .008, o.pad.x, o.pad.y, o.pad.z - .006, -.42); for (let i = -2; i <= 2; i++) box(w * .9, .004, .004, o.pad.x, o.pad.y + i * tall / 5.5, o.pad.z - .001 - i * tall / 5.5 * .42, -.42); box(.014, Math.hypot(dy, dz) * .96, .02, o.pad.x, o.pad.y + dy * .5, o.pad.z - .02 + dz * .5, Math.atan2(dz + .02, dy)); return g;
  }
  bone(name) { return this.ix[name]; }
  place(i, at, turn) { this.pos[i].copy(at); this.rot[i].copy(turn); }
  // A bone where its parent carries it.
  carried(i, out) { const p = this.up[i]; return out.copy(this.at[i]).sub(this.at[p]).multiplyScalar(this.k).applyQuaternion(this.rot[p]).add(this.pos[p]); }
  // Two bones that bend at the elbow or knee to reach `to`; `pole` is the way the joint points. If it is too far, the limb stretches a little.
  // apart: the knee stays at least this far to its own side (left is minus), swung outwards about the line from hip to ankle, so that the thighs never meet.
  limb(up, low, end, to, pole, leg, apart) {
    const [i, j, k] = [this.ix[up], this.ix[low], this.ix[end]]; this.carried(i, this.pos[i]); const [long, rise] = leg ? this.seat.legs : [1, 0]; this.pos[i].y += rise; let A = this.at[j].distanceTo(this.at[i]) * this.k * long, B = this.at[k].distanceTo(this.at[j]) * this.k * long; // `legs`: a little longer and higher at the hip, so that the knees clear the front of the seat
     d.copy(to).sub(this.pos[i]); const l = d.length(); if (l > (A + B) * .998) { const s = l / ((A + B) * .998); A *= s; B *= s; }
    d.divideScalar(l); const x = (A * A - B * B + l * l) / (2 * l), h = Math.sqrt(Math.max(0, A * A - x * x)); e.copy(pole).addScaledVector(d, -pole.dot(d)).normalize();
    if (apart && h > .02) { const way = Math.sign(apart), t = V().crossVectors(d, e); if (t.x * way < 0) t.negate(); const size = Math.hypot(e.x, t.x), need = (apart - this.pos[i].x + this.pos[this.ix.pelvis].x - d.x * x) * way / h; if (e.x * way < need) { const turn = clamp(Math.asin(clamp(need / size, -1, 1)) - Math.atan2(e.x * way, t.x * way), 0, 1.1); e.multiplyScalar(Math.cos(turn)).addScaledVector(t, Math.sin(turn)); } }
    f.copy(this.pos[i]).addScaledVector(d, x).addScaledVector(e, h); // the joint
    const u = V().copy(f).sub(this.pos[i]), w = V().copy(to).sub(f), across = V().crossVectors(u, w), side = V(leg ? -1 : 1, 0, 0), u0 = V().copy(this.at[j]).sub(this.at[i]), w0 = V().copy(this.at[k]).sub(this.at[j]); this.pos[j].copy(f);
    basis(this.rot[i], u, across).multiply(basis(q, u0, side).invert()); basis(this.rot[j], w, across).multiply(basis(q, w0, side).invert());
  }
  arm(n, h) {
    const s = n ? 'R' : 'L', { at, q: turn } = this.hold[n], home = h.s * this.hands.home, by = h.at - home, wrist = this.ix['hand' + s], tab = this.seat.rim, on = i => { const x = ((i / RAD % 360) + 360) % 360 / 5, k = Math.floor(x), t = x - k; return [0, 1].map(j => tab[k % 72][j] * (1 - t) + tab[(k + 1) % 72][j] * t); };
    // The hand turned about the wheel's middle, moved with the rim where that is not round.
    q.setFromAxisAngle(this.axis, by); const to = g.copy(at).applyQuaternion(q), [far, deep] = on(h.on), [far0, deep0] = on(home); a.copy(this.high).applyQuaternion(r.setFromAxisAngle(this.axis, h.at)); to.addScaledVector(a, far - far0 + h.lift * .003).addScaledVector(this.axis, deep - deep0 + h.lift * .004).add(this.hub); const grip = q.multiply(turn).clone(), goal = to.clone(), reach = clamp(-by * h.s / 1.3, -1, 1); // 1: the hand is up and across, -1: down by the leg
    { const j = this.ix['clav' + s]; this.rot[j].premultiply(r.setFromAxisAngle(b.set(0, 1, 0), h.s * -.13 * reach)); this.rot[j].premultiply(r.setFromAxisAngle(b.set(0, 0, 1), h.s * -.09 * reach)); }
    this.limb('uarm' + s, 'farm' + s, 'hand' + s, goal, V((n ? 1 : -1) * (.75 + .35 * reach), -1 + .25 * reach, .35), false); const fore = this.ix['farm' + s], tw = this.ix['twist' + s];
    // Most of the hand's roll goes to the lower half of the forearm, as the bones there do.
    const along = V().copy(this.at[wrist]).sub(this.at[fore]).normalize(); q.copy(this.rot[fore]).invert().multiply(grip); let roll = wrap(2 * Math.atan2(q.x * along.x + q.y * along.y + q.z * along.z, q.w)); this.rot[tw].copy(this.rot[fore]).multiply(q.setFromAxisAngle(along, roll * .9)); const part = this.at[tw].distanceTo(this.at[fore]) / this.at[wrist].distanceTo(this.at[fore]); this.pos[tw].lerpVectors(this.pos[fore], goal, part); this.place(wrist, goal, grip);
    DIGITS.forEach((k, i) => { const j = this.ix[k + s]; this.carried(j, this.pos[j]); q.identity().slerp(this.curl[n][i], 1 - h.lift * (i < 3 ? .3 : .62)); const near = this.near[n]; if (near > .002 && i > 5 && i < 12) q.slerp(r.copy(this.touch[n][0][i - 6]).slerp(this.touch[n][1][i - 6], this.pull[n]), near); if (near > .002 && (i === 6 || i === 9)) { const c = this.curl[n][i + 1]; q.multiply(r.setFromAxisAngle(b.set(c.x, c.y, c.z).normalize(), near * (.13 * this.pull[n] - .3 * this.open[n]))); } /* stretched out, then bent */ this.rot[j].copy(this.rot[this.up[j]]).multiply(q); });
  }
  // The place of a pedal's face when it is pressed so far.
  face(name, press, out) { const p = this.pedals[name]; return out.copy(p.pad).sub(p.hinge).applyAxisAngle(X, p.far * press).add(p.hinge); }
  // ball: where the ball of the foot goes. free: the same place with the pedal not pressed. The heel stays down and the ankle does the pressing; the leg only follows a little.
  foot(s, ball, free = ball) {
    const k = this.k, dir = s === 'L' ? -1 : 1, rise = Math.asin(clamp((free.y + .006 - this.seat.floor) / (.18 * k), 0, .85)), G = q.setFromAxisAngle(b.set(0, 1, 0), -dir * 5 * RAD).multiply(r.setFromAxisAngle(X, rise)).clone(), ankle = V().copy(BALL).multiplyScalar(-k).applyQuaternion(G).add(free); ankle.y += .006; ankle.z += .006;
    if (free !== ball) { const was = V().copy(free).sub(ankle).normalize(); ankle.addScaledVector(b.copy(ball).sub(free), .18); G.premultiply(r.setFromUnitVectors(was, b.copy(ball).sub(ankle).normalize())); }
    this.limb('thigh' + s, 'shin' + s, 'foot' + s, ankle, V(this.seat.knees[dir > 0 ? 1 : 0], 1, -.2), true, dir * .108 * k); this.place(this.ix['foot' + s], ankle, G);
  }
  // The middle and ring finger go from the rim to behind the shift paddle when it is pulled, stay there a moment for the next one, and go back.
  paddles(pull, open, since, dt) {
    this.pull = pull; this.open = open; if (this.touch.length) this.hands.pair.forEach((h, n) => { const there = since[n] < .5 && h.to === null && Math.abs(wrap(h.on - h.s * this.hands.home)) < .3; this.near[n] += ((there ? 1 : 0) - this.near[n]) * (1 - Math.exp(-dt * (there ? 38 : 14))); });
  }
  // state: gas, brake, shifting, pull, open and since (of the left and right paddle). eye: where the camera is when looking through the driver's eyes, else null.
  pose(state, dt, eye = null) {
    this.hands.update(-(this.car.turn ?? 0), dt); this.feet.update(state, dt); this.paddles(state.pull ?? [0, 0], state.open ?? [0, 0], state.since ?? [9, 9], dt);
    // Seen from inside, the shoulders stay behind and below the camera.
    a.set(0, 0, 0); if (eye) { const w = this.still[3][1]; a.set(0, Math.min(0, eye.y - .17 - w.y), Math.max(0, eye.z + .07 - w.z)); } this.back.copy(a);
    this.look += (clamp((this.car.turn ?? 0) * .16, -.3, .3) - this.look) * (1 - Math.exp(-dt * 5));
    for (const [i, at, turn] of this.still) this.place(i, V().copy(at).add(this.back), turn); { const h = this.ix.head; this.rot[h].premultiply(q.setFromAxisAngle(b.set(0, 1, 0), -this.look)); }
    this.hands.pair.forEach((h, i) => this.arm(i, h));
    const F = this.feet, P = F.press, move = (from, to, k) => { const o = V().lerpVectors(from, to, smooth(0, 1, k)); o.z += Math.sin(Math.PI * k) * .035; return o; }; for (const [k, p] of Object.entries(this.pedals)) if (p.inner) p.inner.rotation.x = p.far * P[k];
    const stop = this.face('brake', P.brake, V()), up = this.face('brake', 0, V()); this.foot('R', move(this.face('gas', P.gas, V()), stop, F.right), move(this.face('gas', 0, V()), up, F.right)); let left = this.rest, free = left; if (F.left.brake > .004) { const by = V(F.lefty ? 0 : -.028, 0, 0); left = move(this.rest, stop.add(by), F.left.brake); free = move(this.rest, up.add(by), F.left.brake); } else if (F.clutch && F.left.clutch > .004) { left = move(this.rest, this.face('clutch', P.clutch, V()), F.left.clutch); free = move(this.rest, this.face('clutch', 0, V()), F.left.clutch); } this.foot('L', left, free);
    size.setScalar(this.k); this.bones.forEach((o, i) => o.matrixWorld.compose(this.pos[i], this.rot[i], size));
  }
  // mode: 'out' for the whole driver, 'eyes' for the body without the head, 'off' for nobody.
  show(mode) { if (mode === this.mode) return; this.mode = mode; this.group.visible = mode !== 'off'; for (const x of this.meshes) { x.visible = mode !== 'eyes' || !HEAD.has(x.name); x.castShadow = mode === 'eyes'; } } // from outside nobody can see what the driver's own shadow falls on
  dispose() { this.skeleton.dispose(); }
}
