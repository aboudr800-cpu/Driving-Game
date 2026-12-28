// The buttons of the cabin under the player's hand: which one the mouse points at, how it moves, and the light behind its symbol. Where they are comes from cabinButtons.json (tools/build_cabin_buttons.mjs);
// what a press does is main.js's business. Only the car the player sits in has one of these.
import * as T from 'three';
import BUTTONS from './cabinButtons.json' with { type: 'json' };
import { COLORS } from './cabinState.js';
import { backlight, fade, flash, push } from './cabinMotion.js';
import { fittings, symbols } from './cabinFittings.js';
import DOORS from './doors/list.json' with { type: 'json' };

export const buttonsOf = id => BUTTONS[id] ?? [];
const WORDS = { dome: 'Dome light', mapL: 'Left map light', mapR: 'Right map light', ambient: 'Ambient light', led: 'Next color', ledBright: 'Ambient brightness', stars: 'Starlights', hazard: 'Hazard lights', window: 'Driver’s window', volume: 'Volume', mute: 'Mute', screen: 'Screen off', home: 'Screen home', music: 'Music', wipers: 'Wipers', doorL: 'Left door', doorR: 'Right door' }, RACE = { mapL: 'Map light', ambient: 'Glow under the dash', ledBright: 'Glow brightness', music: 'Radio' };
export const nameOf = (id, act) => act.startsWith('color') ? COLORS[act.slice(5) - 1][1] : id === 'nascar' && RACE[act] || WORDS[act];
// Toggles that stay where they are put, and how far things move: degrees, or metres.
const STAYS = { nascar: ['mapL', 'ambient'], rx7: ['mapL', 'mapR'] }, TILT = { nascar: 34 }, SINK = .0012, SLIDE = .005, WARM = [1, .81, .62], AMBER = [1, .32, .03], NEAR = 24;
const spread = runs => { const o = []; for (let i = 0; i < runs.length; i += 2) for (let k = 0; k < runs[i + 1]; k++) o.push(runs[i] + k); return o; };

export class CabinButtons {
  constructor(car) {
    this.car = car; car.buttons = this; this.id = car.spec.id; this.time = 0; this.shining = false; this.over = null; this.held = null;
    const doors = DOORS[this.id] ?? {}, on = b => ['L', 'R'].find(s => doors[s]?.keys?.includes(b.do)) ?? null; // which door a button sits on, if any; the handles inside the doors are worked like buttons too
    this.keys = [...buttonsOf(this.id).map(b => ({ ...b, door: on(b) })), ...['L', 'R'].filter(s => doors[s]).map(s => ({ do: 'door' + s, door: s, at: doors[s].handle.at, n: doors[s].handle.n, wide: doors[s].handle.wide ?? .035 }))].map((b, i) => ({ ...b, i, at: new T.Vector3(...b.at), n: new T.Vector3(...b.n), glow: 0, hover: 0, stay: 0, t: 9, up: 0, was: 0 }));
    const m = this.mat = new T.ShaderMaterial({ transparent: true, depthWrite: false, blending: T.AdditiveBlending, side: T.DoubleSide, uniforms: { pic: { value: null }, own: { value: null }, glow: { value: this.keys.map(() => new T.Vector3()).concat(new T.Vector3()).slice(0, NEAR) } },
      vertexShader: `attribute float key, mine; uniform vec3 glow[${NEAR}]; varying vec3 vGlow; varying vec2 vAt; varying float vMine; void main() { vGlow = glow[int(key + .5)]; vAt = uv; vMine = mine; vec4 p = modelViewMatrix * vec4(position, 1.); gl_Position = projectionMatrix * p; vec4 q = projectionMatrix * vec4(p.xyz * (1. - .0012 / max(length(p.xyz), .01)), 1.); gl_Position.z = q.z / q.w * gl_Position.w; }`,
      fragmentShader: 'uniform sampler2D pic, own; varying vec3 vGlow; varying vec2 vAt; varying float vMine; void main() { vec4 a = texture2D(pic, vAt), b = texture2D(own, vAt), t = vMine > .5 ? b : a; float top = max(t.r, max(t.g, t.b)); gl_FragColor = vec4(t.rgb / max(top, .02) * smoothstep(.035, .3, top) * t.a * vGlow, 1.); }' });
    while (m.uniforms.glow.value.length < NEAR) m.uniforms.glow.value.push(new T.Vector3()); this.mesh = null; this.build();
  }
  // Finds each piece in the meshes as they are now. The interior's colours put other meshes in their place (interior.js), with the same triangles in the same order.
  build() {
    this.rest(); const { car, id } = this, parts = car.model.parts, on = new Map(car.cabinWear?.on?.map(([x, g]) => [x, g]) ?? []), meshes = []; car.shell.traverse(x => { if (x.isMesh && x.geometry.index) meshes.push(x); });
    const where = (part, tris) => { // the mesh with these triangles, and their corners in it
      const geo = parts[part].geo; for (const x of meshes) { const g = on.get(x) ?? x.geometry, { from } = g.userData, cut = g.userData.cut ?? (from?.tris && { of: parts[from.part]?.geo, tris: from.tris }); if (g !== geo && cut?.of !== geo) continue; let list = tris; if (cut) { const back = this.back(cut); list = tris.map(t => back.get(t)); if (list.some(t => t === undefined)) continue; } const I = x.geometry.index.array; return { mesh: x, corners: list.flatMap(t => [I[t * 3], I[t * 3 + 1], I[t * 3 + 2]]) }; } return null; };
    const own = fittings(id), pos = [], uv = [], key = [], mine = []; let pic = null; this.worn = car.cabinWear?.on ?? null;
    for (const k of this.keys) {
      k.moves = []; for (const [part, ...runs] of k.move?.parts ?? []) { const w = where(part, spread(runs)); if (w) k.moves.push(this.grab(w.mesh.geometry, w.corners)); }
      if (own?.keys[k.i] && car.fittings && k.move && !k.cap.still) { const [a, b] = own.keys[k.i].corners; k.moves.push(this.grab(car.fittings.geometry, Array.from({ length: b - a }, (_, i) => a + i))); }
      const light = (g, corners, my) => { const P = g.attributes.position, U = g.attributes.uv; for (const c of corners) { pos.push(P.getX(c) + k.n.x * .0003, P.getY(c) + k.n.y * .0003, P.getZ(c) + k.n.z * .0003); uv.push(U.getX(c), U.getY(c)); key.push(k.i); mine.push(my); } };
      const first = pos.length / 3; if (own?.keys[k.i]) light(own.geo, own.keys[k.i].top, 1); else if (k.symbol) { const [part, ...runs] = k.symbol, w = where(part, spread(runs)); if (w && w.mesh.geometry.attributes.uv) { light(w.mesh.geometry, w.corners, 0); pic ??= w.mesh.material.map; } } k.print = [first, pos.length / 3];
    }
    this.mesh?.removeFromParent(); this.mesh?.geometry.dispose(); for (const x of this.apart ?? []) x.removeFromParent(); this.apart = []; this.cut = car.doors?.version ?? 0; if (!pos.length) return; const g = new T.BufferGeometry(), f = (a, n) => new T.Float32BufferAttribute(a, n); g.setAttribute('position', f(pos, 3)); g.setAttribute('uv', f(uv, 2)); g.setAttribute('key', f(key, 1)); g.setAttribute('mine', f(mine, 1));
    this.mat.uniforms.pic.value = pic ?? symbols(); this.mat.uniforms.own.value = symbols(); this.mesh = new T.Mesh(g, this.mat); this.mesh.renderOrder = 4; this.mesh.visible = false; this.car.shell.add(this.mesh);
    // The light of a button on an open door hangs on that door.
    for (const s of ['L', 'R']) { const to = car.doors?.groups?.[s], ix = to ? key.flatMap((k, i) => this.keys[k].door === s ? [i] : []) : []; if (!ix.length) continue; const own = new T.BufferGeometry(); for (const k in g.attributes) own.setAttribute(k, g.attributes[k]); own.setIndex(ix); g.setIndex(key.flatMap((k, i) => car.doors.groups[this.keys[k].door] ? [] : [i])); const x = new T.Mesh(own, this.mat); x.renderOrder = 4; x.visible = false; x.position.copy(to.home).negate(); to.add(x); this.apart.push(x); }
    for (const k of this.keys) { k.was = 0; const [a, b] = k.print; if (k.move && b > a && !k.cap?.still) k.moves.push(this.grab(g, Array.from({ length: b - a }, (_, i) => a + i))); } // the light goes along with the piece; a label printed beside its switch stays where it is
  }
  back(cut) { this.maps ??= new WeakMap(); let m = this.maps.get(cut.tris); if (!m) { this.maps.set(cut.tris, m = new Map()); cut.tris.forEach((t, i) => m.set(t, i)); } return m; }
  // The corners of a piece, each once, with where they stand at rest.
  grab(geo, corners) { const list = [...new Set(corners)], P = geo.attributes.position; return { P, list, home: list.flatMap(c => [P.getX(c), P.getY(c), P.getZ(c)]) }; }
  place(m, f) { const { P, list, home } = m; let lo = Infinity, hi = 0; list.forEach((c, i) => { _v.set(home[i * 3], home[i * 3 + 1], home[i * 3 + 2]); f?.(_v); P.setXYZ(c, _v.x, _v.y, _v.z); lo = Math.min(lo, c); hi = Math.max(hi, c); }); if (!list.length) return; P.addUpdateRange?.(lo * 3, (hi - lo + 1) * 3); P.needsUpdate = true; }
  // Everything back where the model has it: the meshes are shared by every car of this kind.
  rest() { for (const k of this.keys) { if (k.was) for (const m of k.moves ?? []) this.place(m, null); k.was = 0; } }

  // The button under the mouse, or null. `ray` is in the world; `reach`: how far off a button may be and still count, as a share of its distance (some sixteen pixels).
  at(ray, reach) {
    const { car } = this, inv = _m.copy(car.shell.matrixWorld).invert(), o = _o.copy(ray.origin).applyMatrix4(inv), d = _d.copy(ray.direction).transformDirection(inv); let best = null, least = 1;
    for (const k of this.keys) { const at = this.spot(k); if (this.faces(k).dot(d) > -.05) continue; const along = _v.copy(at).sub(o).dot(d); if (along < .05 || along > 1.6) continue; const off = _v.addScaledVector(d, -along).length() / Math.max(k.wide ?? (k.do === 'volume' ? .014 : k.do.startsWith('color') ? .008 : .009), Math.min(.02, along * reach)); if (off < least && !this.hidden(o, at)) { least = off; best = k; } }
    return best;
  }
  // Where a button is now, and which way it faces, in the car's coordinates: one on an open door has gone along with it.
  spot(k) { const m = k.door && this.car.doors?.matrix(k.door); return m ? _s.copy(k.at).applyMatrix4(m) : k.at; }
  faces(k) { const m = k.door && this.car.doors?.matrix(k.door); return m ? _t.copy(k.n).transformDirection(m) : k.n; }
  // Behind the rim, the spokes or the middle of the steering wheel.
  hidden(eye, at) { const { car } = this; if (!car.steering?.visible) return false; const ax = car.axis, c = car.steering.position, a = ax.dot(_p.copy(eye).sub(c)), b = ax.dot(_p.copy(at).sub(c)); if (a * b >= 0) return false; const r = _p.copy(eye).lerp(at, a / (a - b)).distanceTo(c); return Math.abs(r - car.grip) < .014 || r < .085; }
  press(k) { k.t = 0; k.up = null; this.held = k; }
  release() { if (this.held) { this.held.up = this.held.t; this.held = null; } }
  // Turns a knob by so many steps.
  spin(k, by) { k.want = (k.want ?? 0) + by; }

  // `state`: cabinState.js; `dark`: how dark it is outside, 0 to 1; `dim`: how bright a light has to be to look bright; `accent`: the colour of what is on.
  update(dt, state, dark, dim, accent, now) {
    const { keys, mat, car } = this; if ((car.cabinWear?.on ?? null) !== this.worn || (car.doors?.version ?? 0) !== this.cut) this.build(); const back = backlight(dark), eye = .3 + .7 * dim, print = car.spec.id === 'nascar' ? AMBER : WARM; let any = false, moved = false; this.time += dt;
    for (const k of keys) {
      const { do: act } = k, preset = act.startsWith('color'), on = preset ? state.get('ambient') && state.get('led') === COLORS[act.slice(5) - 1][0] : ['dome', 'mapL', 'mapR', 'ambient', 'stars', 'hazard'].includes(act) && state.get(act), stays = STAYS[this.id]?.includes(act);
      k.hover = fade('key', k.hover, this.over === k ? 1 : 0, dt); k.t += dt; const lit = act === 'hazard' && on ? .25 + 1.15 * flash(now) : on ? 1 : 0, g = Math.max(back, lit * .95, k.hover * (.35 + .65 * back + .25 * dark)) + (k.up === null || k.t - k.up < .1 ? .5 : 0); // while the hazard lights flash, so does their button
      const col = act === 'hazard' ? OWN : lit && (preset || act === 'led') ? _k.set(state.get('led')).toArray() : act === 'led' && dark > .15 && state.get('ambient') ? _k.set(state.get('led')).toArray() : lit ? accent : print, v = mat.uniforms.glow.value[k.i]; v?.set(col[0] * g * eye, col[1] * g * eye, col[2] * g * eye); if (g > .004) any = true;
      if (!k.move) continue; const { how } = k.move, press = push(k.t, k.up === null ? null : k.t - k.up); if (stays) k.stay += Math.sign(+on - k.stay) * Math.min(Math.abs(+on - k.stay), dt / .05); if (how === 'turn') k.turned = (k.turned ?? 0) + ((k.want ?? 0) - (k.turned ?? 0)) * (1 - Math.exp(-dt * 20)); const s = how === 'turn' ? Math.round((k.turned ?? 0) * 200) / 200 : stays ? k.stay : press; if (s === k.was) continue; k.was = s; moved = true;
      const axis = _a.fromArray(k.move.axis), pivot = _b.fromArray(k.move.pivot), tilt = (TILT[this.id] ?? 9) * Math.PI / 180;
      for (const m of k.moves) this.place(m, !s ? null : how === 'press' ? p => p.addScaledVector(k.n, -SINK * s) : how === 'slide' ? p => p.addScaledVector(axis, SLIDE * s) : p => p.sub(pivot).applyAxisAngle(axis, how === 'turn' ? -s * .42 : tilt * s).add(pivot));
    }
    if (this.mesh) this.mesh.visible = any; for (const x of this.apart ?? []) x.visible = any; this.shining = any; return moved;
  }
  // Where the lamps are, for looking up at them: as dash.panel() has it for the screen.
  overhead() { const list = this.keys.filter(k => ['dome', 'mapL', 'mapR', 'stars'].includes(k.do) && k.n.y < -.3), p = this.look ??= { at: new T.Vector3(), out: new T.Vector3(), up: new T.Vector3(), wide: .34, high: .2 }; if (!list.length) return null; p.at.set(0, 0, 0); p.out.set(0, 0, 0); for (const k of list) { p.at.addScaledVector(k.at, 1 / list.length); p.out.add(k.n); } p.out.normalize(); p.up.set(0, 1, .15).addScaledVector(p.out, -p.out.y - .15 * p.out.z).normalize(); const w = this.car.shell.matrixWorld; p.at.applyMatrix4(w); p.out.transformDirection(w); p.up.transformDirection(w); return p; }
  dispose() { this.rest(); if (this.car.buttons === this) this.car.buttons = null; this.mesh?.removeFromParent(); for (const x of this.apart ?? []) x.removeFromParent(); this.mesh?.geometry.dispose(); this.mat.dispose(); this.keys.length = 0; }
}
const OWN = [1, 1, 1], _v = new T.Vector3(), _s = new T.Vector3(), _t = new T.Vector3(), _o = new T.Vector3(), _d = new T.Vector3(), _p = new T.Vector3(), _a = new T.Vector3(), _b = new T.Vector3(), _m = new T.Matrix4(), _k = new T.Color();
