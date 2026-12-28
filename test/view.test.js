import test from 'node:test'; import assert from 'node:assert/strict'; import * as T from 'three';
globalThis.document ??= { createElement: () => ({ getContext: () => new Proxy({}, { get: () => () => {}, set: () => true }) }) };
const { CameraRig } = await import('../src/camera.js'), { buttonsOf } = await import('../src/cabinButtons.js'), { CARS } = await import('../src/cars.js');
let now = 1e6; performance.now = () => now;
// A driver in the seat with a hand on the mouse, who has turned the view by (x, y) and let go.
function seat(spec, x, y) {
  const cam = new T.PerspectiveCamera(66, 16 / 9), rig = new CameraRig(cam), input = { mouse: { x, y, at: now, moved: now, held: false }, look: { x: 0, y: 0 }, state: { steer: 0 } }, car = { vel: new T.Vector3(), speed: 0, beta: 0, spec }, body = { position: new T.Vector3(), quaternion: new T.Quaternion() }; rig.view = 1;
  const go = (s, each) => { for (let i = 0; i < s * 60; i++) { now += 1000 / 60; each?.(); rig.update(1 / 60, car, body, input, { cockpitFov: 66, seatHeight: 0, seatBack: 0, shake: 0 }, {}); } cam.updateMatrixWorld(true); return input.mouse.x / x; }; go(1 / 60); return { cam, rig, input, car, go };
}
const spec = { ...CARS[0], drop: 0 };
test('the view waits for a button that is pointed at, and for a moment longer than before', () => {
  let s = seat(spec, .8, .3); assert.ok(s.go(2.3) > .99); assert.ok(s.go(1.2) < .1, 'nothing pointed at: back to the road');
  s = seat(spec, .8, .3); s.rig.aim = true; assert.ok(s.go(12) > .99, 'as long as a button is under the pointer'); s.rig.aim = false; assert.ok(s.go(1) < .1);
  s = seat(spec, .8, .3); for (let i = 0; i < 6; i++) { s.go(1); s.input.mouse.moved = now; } assert.ok(s.go(.1) > .99, 'on the way to the button with the mouse');
  s = seat(spec, .8, .3); s.go(3); s.input.mouse.moved = now; const x = s.go(.05); assert.ok(x > .01 && Math.abs(s.go(1) - x) < .01, 'the mouse stops it on its way back');
});
test('driving goes first: the view comes back sooner on the move, and at once when the car is steered', () => {
  let s = seat(spec, .8, .3); s.car.vel.x = 20; assert.ok(s.go(.5) > .99); assert.ok(s.go(.6) < .15); s = seat(spec, .8, .3); s.car.vel.x = 20; s.rig.aim = true; assert.ok(s.go(1) > .99); assert.ok(s.go(1) < .1, 'even with a button under the pointer');
  s = seat(spec, .8, .3); s.rig.aim = true; s.go(1); s.input.state.steer = .6; assert.ok(s.go(.6) < .1); s.rig.busy = true; s.input.mouse.x = .8; assert.ok(s.go(2) > .99, 'a knob that is held stays under the hand');
  s = seat(spec, .8, .3); s.input.state.steer = .8; s.input.mouse.held = true; s.go(1); s.input.mouse.held = false; s.input.mouse.at = now; assert.ok(s.go(2) > .99, 'standing with the wheel turned is not steering');
  s = seat(spec, .8, .3); s.rig.view = 0; assert.ok(Math.abs(s.input.mouse.x - .8) < .01); assert.ok(s.rig.stays(now + 700, 0, s.input) === false, 'from behind the car as ever');
});
test('every button of every car can be brought into the picture with the mouse, and stays there to be clicked', () => {
  for (const raw of CARS) { const c = { ...raw, drop: 0 }; for (const b of buttonsOf(c.id)) { const p = new T.Vector3(b.at[0], b.at[1] - c.cgHeight - c.drop, b.at[2] + c.wheelbase * (c.frontWeight - .5)), d = p.clone().sub(new T.Vector3(c.eye[0], c.eye[1] - c.cgHeight - c.drop, c.eye[2])), s = seat(c, Math.atan2(d.x, -d.z) || 1e-6, -Math.atan2(d.y, Math.hypot(d.x, d.z)) - .1); s.rig.aim = true; s.go(5); p.project(s.cam); assert.ok(Math.abs(p.x) < .9 && Math.abs(p.y) < .9 && p.z < 1, `${c.id} ${b.do} stands at ${p.x.toFixed(2)}, ${p.y.toFixed(2)}`); } }
});
