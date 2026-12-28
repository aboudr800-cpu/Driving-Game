// The camera while the game is paused: it stands still until the player moves it. Drag or right stick turns round the car, wheel, pinch or triggers
// go nearer and further, and W A S D (or the left stick with the menu hidden) flies away from it.
// In the Garage it belongs to the car: it goes to whatever is being changed (`look`), keeps that in the part of the window the panels leave free, and can sit inside the cabin. As soon as the player moves it, it stays where they put it.
import { MathUtils, Quaternion, Vector3 } from 'three';
import { boom } from './camera.js';

const clamp = (v, a, b) => Math.max(a, Math.min(b, v)), at = new Vector3(), v = new Vector3(), q = new Quaternion(), FAR = 60, ease = (k, dt) => 1 - Math.exp(-k * dt), near = (a, b) => a + Math.atan2(Math.sin(b - a), Math.cos(b - a)); // near: the same angle as b, less than half a turn from a
const WIDE = 50, LONG = 34, SEAT = 74; // degrees from top to bottom: the menu, the Garage (a longer lens, so wheels look round) and the cabin

// Where the camera stands for each thing to look at, worked out from the car's own sizes. Left side; `side` -1 is the other one. Metres from the middle of the car, above the ground. yaw 0 is straight behind the car. box: half of what should be in the picture.
export function views(spec, wheels) {
  const { length: L, width: W, height: H, wheelbase: B, frontWeight: F, eye: e } = spec, zf = -B * (1 - F), zr = B * F, mid = (zf + zr) / 2, left = -Math.PI / 2, r = wheels?.map(w => w.userData.radius) ?? [.34, .34, .34, .34], x = wheels?.map(w => w.userData.x + .12) ?? [W * .47, 0, W * .47], span = a => [(L / 2 * Math.abs(Math.sin(a)) + W / 2 * Math.abs(Math.cos(a))) * 1.06, H * .66], d = Math.sign(e[0]);
  const out = (name, yaw, pitch, to, box) => ({ name, yaw, pitch, at: to, box }), cabin = (name, from, to, fov = SEAT) => ({ name, from, to, fov });
  return {
    three: out('Corner', left - .88, .13, [0, H * .44, mid], span(left - .88)), side: out('Side', left, .05, [0, H * .46, mid], [L * .54, H * .64]), front: out('Front', Math.PI, .08, [0, H * .42, mid - L / 2 + .3], [W * .66, H * .62]), tail: out('Rear', left + .92, .16, [0, H * .47, mid + L * .1], span(left + .92).map(v => v * 1.08)), // nearer to the tail and with room for a tall wing
   
    fwheel: out('Front wheel', left - .46, .075, [-x[0], r[0] * 1.04, zf], [.52, .47]), rwheel: out('Rear wheel', left + .42, .085, [-x[2], r[2] * 1.04, zr], [.54, .48]), high: out('Above', left - .7, .62, [0, H * .6, mid], span(left - .7)),
    driver: out('Driver', left - .62, .09, [e[0], e[1] - .17, e[2] - .02], [.42, .38]),
    seats: spec.id === 'nascar' ? cabin('Seat', [e[0] + .3, e[1] + .14, e[2] - .62], [e[0], e[1] - .36, e[2] + .2], 70) : cabin('Seats', [-e[0] * .95, e[1] + .06, e[2] - .55], [e[0] * .95, e[1] - .45, e[2] + .35], 78), // the race car has one seat, behind a cage
    dash: cabin('Dash', [e[0] * .55, e[1] + .03, e[2] - .02], [e[0] * .45, e[1] - .36, e[2] - 1], 68), floor: cabin('Floor', [-e[0] * .7, e[1] + .02, e[2] - .42], [e[0] * .75, e[1] - .95, e[2] - .32]), roof: cabin('Roof', [d * .02, e[1] - .22, e[2] - .4], [0, e[1] + .02, e[2] + .6]),
  };
}

export class Showcase {
  constructor(canvas, input) {
    this.input = input; this.pan = new Vector3(); this.clear = 0; this.open = true; this.bay = false; this.mix = 0; this.side = 1; this.frame = null; this.goal = null; this.name = null; this.base = 0; this.lens = WIDE; this.cabin = false; this.calm = matchMedia('(prefers-reduced-motion: reduce)'); this.reset(0); let slide = false; const down = new Map(); let gap = 0;
    canvas.addEventListener('contextmenu', e => e.preventDefault());
    canvas.addEventListener('pointerdown', e => { slide = e.button !== 0; down.set(e.pointerId, [e.clientX, e.clientY]); gap = 0; });
    for (const n of ['pointerup', 'pointercancel', 'lostpointercapture']) canvas.addEventListener(n, e => { down.delete(e.pointerId); gap = 0; });
    canvas.addEventListener('pointermove', e => {
      if (!this.open) return; if (down.has(e.pointerId)) down.set(e.pointerId, [e.clientX, e.clientY]);
      if (down.size > 1) { const [a, b] = [...down.values()], d = Math.max(20, Math.hypot(a[0] - b[0], a[1] - b[1])); input.mouse.x = input.mouse.y = 0; if (gap) this.zoom(gap / d); gap = d; return; } // two fingers go nearer or further instead of turning
      if (slide && e.buttons) { input.mouse.x = input.mouse.y = 0; this.move(-e.movementX * .0016 * this.far, 0, e.movementY * .0016 * this.far); }
    });
    canvas.addEventListener('wheel', e => { if (this.open) { e.preventDefault(); this.zoom(Math.exp(clamp(e.deltaY, -240, 240) * .0011)); } }, { passive: false });
  }
  // Back to the front corner of a car that points along `heading`.
  reset(heading) { this.goal = null; this.yaw = heading + Math.PI - .62; this.pitch = .15; this.far = 6.6; this.pan.set(0, 0, 0); }
  // The player's own hand on the camera: from now on it stays where they put it.
  hand() { this.goal = null; if (!this.bay) return; if (this.name) { this.name = null; this.onhand?.(); } }
  zoom(by) { if (by === 1) return; this.hand(); if (this.cabin) this.lens = clamp(this.lens * by, 28, 90); else this.far = clamp(this.far * by, this.bay ? .9 : 2, 40); }
  move(side, ahead, up) { if (!side && !ahead && !up) return; this.hand(); if (this.cabin) return; const s = Math.sin(this.yaw), c = Math.cos(this.yaw); this.pan.x += side * c - ahead * s; this.pan.z += -side * s - ahead * c; this.pan.y += up; const d = this.pan.length(), most = this.bay ? 12 : FAR; if (d > most) this.pan.multiplyScalar(most / d); }
  // Whether the picture is taken from inside the car.
  get inside() { return this.bay && this.cabin; }

  // Into the Garage and out of it. In there all that is kept here counts from the car (yaw 0 is straight behind it, `pan` a point of the car); outside it counts from the world.
  enter(on, heading) {
    if (on === this.bay) return; this.goal = this.name = null;
    if (on) { this.was = { yaw: this.yaw, pitch: this.pitch, far: this.far, pan: this.pan.clone() }; this.yaw -= heading; this.pan.applyAxisAngle(_y, -heading); this.bay = true; }
    else { const w = this.was, jump = this.cabin || this.calm.matches; this.bay = this.cabin = false; this.cut = jump; if (jump) Object.assign(this, w); else { this.yaw += heading; this.pan.applyAxisAngle(_y, heading).setY(this.pan.y - .5); this.goal = { yaw: w.yaw, pitch: w.pitch, at: w.pan, far: w.far }; } } // back to where the player had it
  }
  // Goes to one of the views(). `at_once` without the way there.
  look(name, view, at_once = this.calm.matches) {
    this.name = name; if (!view) return; const s = this.side;
    if (view.from) { const f = view.from, t = view.to, go = { from: new Vector3(...f), yaw: Math.atan2(f[0] - t[0], f[2] - t[2]), pitch: Math.atan2(f[1] - t[1], Math.hypot(f[0] - t[0], f[2] - t[2])), lens: view.fov }; if (!this.cabin || at_once) { this.cabin = true; this.spot = go.from.clone(); Object.assign(this, { yaw: go.yaw, pitch: go.pitch, lens: go.lens }); this.goal = null; this.cut = true; } else this.goal = go; return; }
    const go = { yaw: view.yaw * (view.yaw === Math.PI ? 1 : s), pitch: view.pitch, at: new Vector3(view.at[0] * s, view.at[1], view.at[2]), box: view.box }; if (this.cabin) { this.cabin = false; at_once = this.cut = true; } this.goal = go; this.jump = at_once;
  }
  // How far away a box of this half width and height just fills the free part of the window.
  fit([w, h]) { const f = this.frame, t = Math.tan(LONG * Math.PI / 360); return f ? clamp(Math.max(h / (f.h / innerHeight * t), w / (f.w / innerWidth * t * innerWidth / innerHeight)), 1.1, 16) : 6; }
  // On the way to where `look` sent it, or already there: then it only keeps up with the window.
  follow(dt) {
    const g = this.goal; if (!g) return; const k = this.jump ? 1 : ease(5.5, dt); this.jump = false; this.yaw += (near(this.yaw, g.yaw) - this.yaw) * k; this.pitch += (g.pitch - this.pitch) * k;
    if (g.from) { this.spot.lerp(g.from, k); this.lens += (g.lens - this.lens) * k; } else { this.pan.lerp(g.at, k); this.far += ((g.far ?? this.fit(g.box)) - this.far) * k; if (g.far && Math.abs(g.far - this.far) + this.pan.distanceTo(g.at) + Math.abs(near(this.yaw, g.yaw) - this.yaw) < .004) this.goal = null; }
  }

  // `body`: the car on screen. `low`: how far the picture looks down past it on the pages that have something along the bottom.
  update(dt, camera, body, world, pad, hidden, low, spec) {
    const { look, mouse, down } = this.input, car = body.position, k = c => down.has(c) ? 1 : 0, b = i => hidden || i > 5 ? pad?.buttons[i]?.value ?? 0 : 0, axis = i => { const a = pad?.axes[i] ?? 0; return Math.abs(a) < .18 ? 0 : a; };
    if ((this.goal || this.name) && (Math.abs(mouse.x) + Math.abs(mouse.y) > 1e-4 || look.x || look.y)) this.hand();
    this.clear += ((hidden ? 1 : 0) - this.clear) * (1 - Math.exp(-dt * 8)); this.yaw -= mouse.x + look.x * dt * 2.4; this.pitch = clamp(this.pitch + (mouse.y + look.y * dt * 1.6) * (this.cabin ? -.8 : 1), this.cabin ? -1.2 : -.25, this.cabin ? 1.2 : 1.5); mouse.x = mouse.y = 0;
    this.zoom(Math.exp((b(6) - b(7)) * dt * 1.6)); const pace = dt * (2.5 + this.far * .55) * (k('ShiftLeft') ? 3 : 1);
    this.move((k('KeyD') - k('KeyA') + (hidden ? axis(0) : 0)) * pace, (k('KeyW') - k('KeyS') - (hidden ? axis(1) : 0)) * pace, (k('KeyE') - k('KeyQ') + (hidden ? b(5) - b(4) : 0)) * pace);
    this.follow(dt); this.mix = this.calm.matches || this.cut ? +this.bay : this.mix + (+this.bay - this.mix) * ease(6, dt); this.cut = false; const m = this.mix, side = 1 - this.clear, p = camera.position; camera.up.set(0, 1, 0);
    const heading = this.bay ? Math.atan2(-v.set(0, 0, -1).applyQuaternion(body.quaternion).x, -v.z) : 0, up = spec?.cgHeight ?? .5, lens = this.cabin ? this.lens : MathUtils.lerp(WIDE, LONG, m); if (camera.fov !== lens) { camera.fov = lens; camera.updateProjectionMatrix(); } const t = Math.tan(lens * Math.PI / 360);
    const shift = share => { const f = this.frame; if (!f || share < .001) return; const x = (f.x + f.w / 2) / innerWidth * 2 - 1, y = 1 - (f.y + f.h / 2) / innerHeight * 2; camera.rotateY(Math.atan(x * share * t * camera.aspect)); camera.rotateX(-Math.atan(y * share * t)); }; // turns the camera until what it looks at stands in the middle of the free part
    if (this.inside) { p.copy(this.spot); p.y -= up + spec.drop; p.applyQuaternion(body.quaternion).add(car); at.set(-Math.sin(this.yaw) * Math.cos(this.pitch), -Math.sin(this.pitch), -Math.cos(this.yaw) * Math.cos(this.pitch)).applyQuaternion(body.quaternion).add(p); camera.up.set(0, 1, 0).applyQuaternion(body.quaternion); camera.lookAt(at); shift(side); return; }
    if (this.bay) { at.copy(this.pan); at.y = Math.max(.02, at.y) - up; at.applyQuaternion(body.quaternion).add(car); } else { const floor = world.sample(car.x + this.pan.x, car.z + this.pan.z).h; this.pan.y = Math.max(this.pan.y, floor - car.y - .1); at.copy(car).add(this.pan); at.y += .1; }
    boom(at, this.yaw + heading, this.pitch, this.far, at, world, p); p.y = Math.max(p.y, world.sample(p.x, p.z).h + (this.bay ? .14 : .3)); camera.lookAt(at.x, at.y - low * side * Math.min(1, this.far / 6) * (1 - m), at.z);
    camera.translateX(-1.3 * side * (1 - m) * (innerWidth > 800 ? 1 : 0) * Math.min(1, p.distanceTo(at) / 6)); shift(side * m);
  }

  // Lamps round the car, so that it can be seen well at any hour and in the shade of a building. They take the places of street lamps that are not near (G.gLamp in lights.js), so nothing has to be built anew for them.
  // `dark`: 0 by day, 1 at night; `covered`: in a tunnel. Two high ones on the side of the camera, lower ones on the other side for its edges. For the cabin they stand close in front of the windshield and beside the doors.
  shine(G, body, dark, covered) {
    if (this.mix < .02) return; const s = this.side, list = G.gLamp.value, free = [...list.keys()].filter(i => list[i].w <= 0), night = Math.max(dark, covered), power = this.mix * (this.inside ? .16 + .5 * night : .42 + .30 * night);
    (this.inside ? [[0, 2.8, -2.7, .95], [-2.3, 2.7, .5, .4], [2.3, 2.7, .5, .4]] : [[-4.2 * s, 3.4, -4.6, 1], [-4.8 * s, 3.2, 3.4, .8], [3.6 * s, 3.1, 4.8, .7], [3.8 * s, 3.1, -4.4, .5]]).forEach(([x, y, z, w], i) => { const n = free[i] ?? list.length - 1 - i; v.set(x, y, z).applyQuaternion(q.copy(body.quaternion)).add(body.position); list[n].set(v.x, v.y, v.z, power * w); });
    G.gAir.value.w = Math.max(G.gAir.value.w, .02);
  }
}
const _y = new Vector3(0, 1, 0);
