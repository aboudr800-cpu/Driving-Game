// The lights of a police car: a light bar of 26 LED modules with six lenses each, lamps in the grille and at the back, headlights that flash in turn, and the light all of it throws on the
// road, the traffic, tunnel walls and paint. The patterns and the light around the car also work with a model that brings a light bar of its own (see policeCar.js).
import * as T from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { G } from '../lights.js';
import { SPOTS } from '../shapes.js';

const RED = [1, .018, .012], BLUE = [.018, .1, 1], WHITE = [1, .95, .86], SPACE = .104, ROW = 10, LONG = 3.6; // colours as LEDs make them; metres between modules; modules in a row; seconds each pattern lasts
const calm = globalThis.matchMedia?.('(prefers-reduced-motion: reduce)');

// ---- Patterns. An LED is at full strength at once and dies away within a few hundredths of a second.
const blink = (u, at, long) => u < at ? 0 : u < at + long ? 1 : Math.exp(-(u - at - long) / .016);
const burst = (u, n, gap, long) => { let s = 0; for (let k = 0; k < n; k++) s = Math.max(s, blink(u, k * gap, long)); return s; };
// How bright the module at x (-1 at the left end to 1 at the right) is at a moment, and whether it shows white. `k` counts along its row.
export function pattern(t, x, k, front, out) {
  out.white = 0; if (calm?.matches) { const p = (t * .9 % 1) < .5; out.level = (x < 0) === p ? 1 : 0; return out; } // for those who asked their computer for less movement: slowly from side to side
  const which = Math.floor(t / LONG) % 4, side = x < 0 ? 0 : 1; let a = 0;
  if (which === 0 || which === 3) { const u = t % .42, turn = Math.floor(t / .42) % 2; a = turn === side ? burst(u, 4, .086, .04) : 0; if (which === 3 && front && Math.abs(x) < .25) { a = burst((t + .21) % .42, 2, .07, .028); out.white = 1; } } // four quick flashes on the left, four on the right; and with white from the middle in between
  else if (which === 1) { const u = t % .56, d = Math.abs(x) * .23; a = Math.max(blink(u, d, .09), blink(u, .28 + .23 - d, .07) * .85); } // from the middle out to both ends and back
  else { const u = t % .3, turn = Math.floor(t / .3) % 2; a = (k + side) % 2 === turn ? burst(u, 2, .1, .055) : 0; } // every other module, in turn
  out.level = a; return out;
}

// ---- The parts.
const box = (w, h, d, x, y, z, turn = 0) => new T.BoxGeometry(w, h, d).applyMatrix4(new T.Matrix4().makeRotationZ(turn).setPosition(x, y, z));
// Seen from above the bar is a long shape with its ends swept back and its corners rounded.
function plan(w, d, round) { const s = new T.Shape(), a = w / 2, b = d / 2, c = a * .84; s.moveTo(-c, -b); s.lineTo(c, -b); s.bezierCurveTo(c + round, -b, a, -b * .75, a, -b * .1); s.lineTo(a, b * .4); s.bezierCurveTo(a, b, a - round * .5, b, a - round, b); s.lineTo(-a + round, b); s.bezierCurveTo(-a + round * .5, b, -a, b, -a, b * .4); s.lineTo(-a, -b * .1); s.bezierCurveTo(-a, -b * .75, -c - round, -b, -c, -b); return s; }
const slab = (w, d, h, y, bevel) => new T.ExtrudeGeometry(plan(w - bevel * 2, d - bevel * 2, .1), { depth: Math.max(.001, h - bevel * 2), bevelEnabled: bevel > 0, bevelSize: bevel, bevelThickness: bevel, bevelSegments: 4, curveSegments: 10 }).rotateX(Math.PI / 2).translate(0, y + h - bevel, 0);

const _m = new T.Matrix4(), _q = new T.Quaternion(), _p = new T.Vector3(), _n = new T.Vector3(), _e = new T.Vector3(), _s = new T.Vector3(1, 1, 1), _c = new T.Color(), _o = {}, Z = new T.Vector3(0, 0, 1);
let shared = null; const parts = () => shared ??= {
  dark: mergeGeometries([slab(1.22, .3, .022, 0, .006), box(1.02, .05, .016, 0, .046, 0), ...[-1, 1].map(e => box(.016, .046, .19, e * .535, .044, 0)), slab(1.08, .075, .01, .078, .003), ...Array.from({ length: ROW + 1 }, (_, k) => box(.006, .044, .2, (k - ROW / 2) * SPACE, .044, 0))].map(g => { const n = g.index ? g.toNonIndexed() : g; n.deleteAttribute('uv'); return n; })), // tray, wall in the middle with the ribs that carry the heat away, and the spine on top
  shell: slab(1.215, .295, .066, .02, .016), feet: mergeGeometries([-1, 1].flatMap(e => [box(.05, .012, .2, e * .47, -.006, 0), box(.035, .06, .03, e * .5, -.03, -.07, e * -.25), box(.035, .06, .03, e * .5, -.03, .07, e * -.25), box(.07, .012, .19, e * .515, -.055, 0, e * -.12)])),
  tray: new T.PlaneGeometry(.094, .046), lens: new T.CircleGeometry(.0128, 14),
  darkMat: new T.MeshStandardMaterial({ color: 0x0b0c0e, roughness: .55, metalness: .3 }), feetMat: new T.MeshStandardMaterial({ color: 0x16181b, roughness: .4, metalness: .7 }), shellMat: new T.MeshPhysicalMaterial({ color: 0xe8eef5, roughness: .06, metalness: 0, transparent: true, opacity: .16, clearcoat: 1, clearcoatRoughness: .03, depthWrite: false, side: T.DoubleSide }),
};

export class Lights {
  // `model` is the car as drawn. Its surface is felt for with straight lines, so that the lamps sit on it whatever its shape.
  constructor(model, spec, { own = false, leds = null } = {}) {
    Object.assign(this, { model, spec, own, wash: [0, 0], was: false, left: new T.Vector3(), right: new T.Vector3() }); const root = model.group; root.updateMatrixWorld(true); const mid = this.mid = spec.wheelbase * (spec.frontWeight - .5), low = -spec.cgHeight - spec.drop, ray = new T.Raycaster(), inv = root.matrixWorld.clone().invert();
    const feel = (from, way) => { ray.set(_p.set(...from).applyMatrix4(root.matrixWorld), _n.set(...way).transformDirection(root.matrixWorld)); const h = ray.intersectObject(root, true).find(h => h.object.visible && h.object.isMesh && !h.object.isInstancedMesh); return h ? h.point.clone().applyMatrix4(inv) : null; };
    const z = mid + .16, top = feel([0, 3, z], [0, -1, 0])?.y ?? low + spec.height, side = feel([.5, 3, z], [0, -1, 0])?.y ?? top - .03; this.at = new T.Vector3(0, Math.max(top + .028, side + .05), z);
    // Every module: where it is, which way it shines, and its place in the pattern.
    const M = this.modules = [], add = (x, y, z, nx, nz, px, k, front, white = 0, small = 0) => M.push({ at: new T.Vector3(x, y, z), n: new T.Vector3(nx, 0, nz).normalize(), px, k, front, white, small, level: 0, color: white ? WHITE : px < 0 ? RED : BLUE });
    if (!own) { const { x, y, z } = this.at; for (const e of [-1, 1]) for (let k = 0; k < ROW; k++) { const u = (k - (ROW - 1) / 2) * SPACE; add(x + u, y + .045, z + e * .1, 0, e, u / (SPACE * ROW / 2), k, e < 0); } for (const a of [-1, 1]) for (const e of [-1, 1]) add(x + a * .565, y + .045, z + e * .068, a, e, a, a < 0 ? 0 : 9, e < 0); for (const a of [-1, 1]) add(x + a * .588, y + .045, z, a, 0, a, 4, true, 1); }
    // A car with a bar of its own says where the modules of it are, and those in its grille (LEDS in policeCar.js), measured from the ground and midway between the axles.
    if (leds) { for (const [x, y, z, nx, nz, px, k, front, w, h] of leds) { add(x, y + low, z + mid, nx, nz, px, k, !!front); M.at(-1).size = [w, h]; } const roof = leds.map(l => l[1]).filter(y => y > spec.height * .75); this.at.set(0, low + Math.max(...roof), mid + leds.filter(l => l[1] > spec.height * .75).reduce((a, l) => a + l[2], 0) / roof.length); }
    else for (const a of [-1, 1]) { const f = feel([a * .27, low + .5, mid - 4], [0, 0, 1]); if (f && f.z < mid - spec.length * .3) add(f.x, f.y, f.z - .012, 0, -1, a * .7, 3, true, 0, 1); const r = feel([a * .4, low + spec.height * .7, mid + 4], [0, 0, -1]); if (r && r.z > mid + spec.length * .2) add(r.x, r.y, r.z + .014, 0, 1, -a * .7, 6, false, 0, 1); }
    const P = parts(), bar = this.group = new T.Group(); if (!own) { const put = (g, m, shadow) => { const o = new T.Mesh(g, m); o.position.copy(this.at); o.castShadow = shadow; bar.add(o); return o; }; put(P.dark, P.darkMat, true); put(P.feet, P.feetMat, false); put(P.shell, P.shellMat, false).renderOrder = 3; }
    const glow = () => new T.MeshBasicMaterial({ color: 0xffffff, fog: false }); this.trays = new T.InstancedMesh(P.tray, glow(), M.length); this.lenses = new T.InstancedMesh(P.lens, glow(), M.length * 6);
    M.forEach((o, i) => { _q.setFromUnitVectors(Z, o.n); this.trays.setMatrixAt(i, _m.compose(o.at, _q, _s.set(...(o.size ?? [1, 1]), 1))); this.trays.setColorAt(i, _c.setRGB(0, 0, 0)); for (let j = 0; j < 6; j++) { _p.set((j % 3 - 1) * .029, (j < 3 ? .5 : -.5) * .0215, .0015).multiply(_s).applyQuaternion(_q).add(o.at); this.lenses.setMatrixAt(i * 6 + j, _m.compose(_p, _q, _s)); this.lenses.setColorAt(i * 6 + j, _c); } });
    for (const o of [this.trays, this.lenses]) { o.frustumCulled = false; o.castShadow = o.receiveShadow = false; bar.add(o); } root.add(bar); this.paint(1);
  }
  // Switched off, a module is dark chrome with a hint of its colour behind clear plastic.
  paint(day) {
    this.modules.forEach((o, i) => { const c = o.shows ?? o.color, a = o.level, dim = .02 + .05 * day, hot = 9 + 26 * day; this.trays.setColorAt(i, _c.setRGB(dim * .6 + c[0] * a * hot * .16, dim * .6 + c[1] * a * hot * .16, dim * .65 + c[2] * a * hot * .16));
      _c.setRGB(dim * (1.2 + c[0]) + (c[0] + .1) * a * hot, dim * (1.2 + c[1]) + (c[1] + .1) * a * hot, dim * (1.2 + c[2]) + (c[2] + .1) * a * hot); for (let j = 0; j < 6; j++) this.lenses.setColorAt(i * 6 + j, _c); }); this.trays.instanceColor.needsUpdate = this.lenses.instanceColor.needsUpdate = true;
  }
  // Once for every picture. `day` is 1 in full daylight and 0 at night; `glows` draws the shine round a lamp (lights.js).
  update(t, dt, on, day, glows, eye) {
    if (!on && !this.was) { this.wash[0] = this.wash[1] = 0; return; } this.was = on; const root = this.model.group, near = root.position.distanceToSquared(eye) < 8100; let red = 0, blue = 0, nr = 0, nb = 0;
    for (const o of this.modules) { if (on) pattern(t, o.px, o.k, o.front, _o); else _o.level = _o.white = 0; o.level = o.white ? (_o.level > 0 && Math.floor(t / LONG) % 4 === 3 ? _o.level * .7 : 0) : _o.level; o.shows = _o.white || o.white ? WHITE : o.color; if (o.white) continue; if (o.px < 0) { red += o.level * (1 - _o.white); nr++; } else { blue += o.level * (1 - _o.white); nb++; } }
    // What the light does to the world around does not flicker with every flash: it swells and fades from side to side, as it looks to the eye.
    const now = [Math.min(1, red / nr * 1.6), Math.min(1, blue / nb * 1.6)]; for (const k of [0, 1]) this.wash[k] = Math.max(now[k], this.wash[k] * Math.exp(-dt / .085)); this.paint(day); this.lens?.forEach((m, k) => { m.emissiveIntensity = this.wash[k] * (6 + 14 * day); }); if (!on) return;
    // The shine: each module sends its light forwards, so it dazzles only those it points at. Far off, a whole side melts into one star.
    const strong = 1.5 + 3.2 * day; const sides = [[RED, 0, 0, 0, 0], [BLUE, 0, 0, 0, 0]];
    for (const o of this.modules) { if (o.level < .03) continue; _p.copy(o.at).applyMatrix4(root.matrixWorld); _n.copy(o.n).transformDirection(root.matrixWorld); const see = Math.max(0, _e.copy(eye).sub(_p).normalize().dot(_n)) ** .7, a = o.level * see, c = o.shows; if (a < .02) continue; if (near) glows.add(_p.x, _p.y, _p.z, c[0] * a * strong * 1.3, c[1] * a * strong * 1.3, c[2] * a * strong * 1.3, o.small ? .55 : .42); if (c !== WHITE) { const s = sides[c === RED ? 0 : 1]; s[1] += a; s[2] += _p.x * a; s[3] += _p.y * a; s[4] += _p.z * a; } }
    for (const [c, a, x, y, z] of sides) if (a > .05) { const k = Math.min(1, a / 4) * strong; glows.add(x / a, y / a, z / a, c[0] * k * 1.5, c[1] * k * 1.5, c[2] * k * 1.5, 1.6); glows.add(x / a, y / a, z / a, c[0] * k * .3, c[1] * k * .3, c[2] * k * .3, 4.4); }
    // The headlights flash in turn, and so do the lamps at the back.
    const S = SPOTS[this.spec.id], turn = calm?.matches ? -1 : Math.floor(t / .21) % 2; if (S && turn >= 0) for (const [list, c, way, from] of [[S.front, WHITE, -1, 1], [S.rear, RED, 1, .6]]) for (const [x, y, z] of list) { const e = turn ? 1 : -1; _p.set(x * e, y - this.spec.cgHeight - this.spec.drop, z + this.mid + way * .03).applyMatrix4(root.matrixWorld); _n.set(0, 0, way).transformDirection(root.matrixWorld); const a = Math.max(0, _e.copy(eye).sub(_p).normalize().dot(_n)) * from * (1 + 1.6 * day); if (a > .02) glows.add(_p.x, _p.y, _p.z, c[0] * a * 1.5, c[1] * a * 1.5, c[2] * a * 1.5, .7); }
  }
}

// The light on everything around: the red and the blue half of each bar are two short tubes of light for the shader that also does the neon of the gas stations. They colour road, cars, rails and
// tunnel walls (there the most, as nothing gets away: `inside`) up to some 50 m away, and show as reflections in paint, glass and wet asphalt. Called once the station had its turn; what it left free is used here.
export function shine(list, eye, dark, most, station, inside = 0, boost = 2) {
  let n = station ? G.gNeonN.value : 0; const full = G.gNeonA.value.length, near = dark > .04 ? list.map(l => [l, l.model.group.position.distanceToSquared(eye)]).filter(a => a[1] < 11000 && a[0].model.group.visible).sort((a, b) => a[1] - b[1]).slice(0, most) : []; if (!n) G.gNeonAt.value.copy(eye);
  for (const [l] of near) for (const k of [0, 1]) { const a = l.wash[k]; if (a < .02 || n >= full) continue; const m = l.model.group.matrixWorld, c = k ? BLUE : RED, e = k ? 1 : -1, y = l.at.y + .3; // a little above the bar, or the car's own roof would be all there is to see
    _p.set(e * .08, y, l.at.z).applyMatrix4(m); _n.set(e * .56, y, l.at.z).applyMatrix4(m); G.gNeonA.value[n].set(_p.x, _p.y, _p.z, a * 5.5 * dark * (1 + inside * boost)); G.gNeonB.value[n].set(_n.x, _n.y, _n.z, a * 5 * dark * (1 + inside * boost * .4)); G.gNeonC.value[n].set(c[0], c[1], c[2], 0); n++; }
  G.gNeonN.value = n;
}
