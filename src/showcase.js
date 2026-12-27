// The camera while the game is paused: it stands still until the player moves it. Drag or right stick turns round the car, wheel or triggers
// go nearer and further, and W A S D (or the left stick with the menu hidden) flies away from it.
import { Vector3 } from 'three';
import { boom } from './camera.js';

const clamp = (v, a, b) => Math.max(a, Math.min(b, v)), at = new Vector3(), FAR = 60;
export class Showcase {
  constructor(canvas, input) {
    this.input = input; this.pan = new Vector3(); this.clear = 0; this.open = true; this.reset(0); let slide = false;
    canvas.addEventListener('contextmenu', e => e.preventDefault());
    canvas.addEventListener('pointerdown', e => { slide = e.button !== 0; });
    canvas.addEventListener('pointermove', e => { if (slide && e.buttons && this.open) { input.mouse.x = input.mouse.y = 0; this.move(-e.movementX * .0016 * this.far, 0, e.movementY * .0016 * this.far); } });
    canvas.addEventListener('wheel', e => { if (this.open) { e.preventDefault(); this.zoom(Math.exp(clamp(e.deltaY, -240, 240) * .0011)); } }, { passive: false });
  }
  // Back to the front corner of a car that points along `heading`.
  reset(heading) { this.yaw = heading + Math.PI - .62; this.pitch = .15; this.far = 6.6; this.pan.set(0, 0, 0); }
  zoom(by) { this.far = clamp(this.far * by, 2, 40); }
  move(side, ahead, up) { const s = Math.sin(this.yaw), c = Math.cos(this.yaw); this.pan.x += side * c - ahead * s; this.pan.z += -side * s - ahead * c; this.pan.y += up; const d = this.pan.length(); if (d > FAR) this.pan.multiplyScalar(FAR / d); }

  update(dt, camera, car, world, pad, hidden, low) {
    const { look, mouse, down } = this.input, k = c => down.has(c) ? 1 : 0, b = i => hidden || i > 5 ? pad?.buttons[i]?.value ?? 0 : 0, axis = i => { const a = pad?.axes[i] ?? 0; return Math.abs(a) < .18 ? 0 : a; };
    this.clear += ((hidden ? 1 : 0) - this.clear) * (1 - Math.exp(-dt * 8)); this.yaw -= mouse.x + look.x * dt * 2.4; this.pitch = clamp(this.pitch + mouse.y + look.y * dt * 1.6, -.25, 1.5); mouse.x = mouse.y = 0;
    this.zoom(Math.exp((b(6) - b(7)) * dt * 1.6)); const pace = dt * (2.5 + this.far * .55) * (k('ShiftLeft') ? 3 : 1);
    this.move((k('KeyD') - k('KeyA') + (hidden ? axis(0) : 0)) * pace, (k('KeyW') - k('KeyS') - (hidden ? axis(1) : 0)) * pace, (k('KeyE') - k('KeyQ') + (hidden ? b(5) - b(4) : 0)) * pace);
    const p = camera.position, floor = world.sample(car.x + this.pan.x, car.z + this.pan.z).h; this.pan.y = Math.max(this.pan.y, floor - car.y - .1); at.copy(car).add(this.pan); at.y += .1;
    boom(at, this.yaw, this.pitch, this.far, at, world, p); p.y = Math.max(p.y, world.sample(p.x, p.z).h + .3); camera.up.set(0, 1, 0); const side = 1 - this.clear; camera.lookAt(at.x, at.y - low * side * Math.min(1, this.far / 6), at.z);
    camera.translateX(-1.3 * side * (innerWidth > 800 ? 1 : 0) * Math.min(1, p.distanceTo(at) / 6));
  }
}
