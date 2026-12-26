// Controller, keyboard and mouse. Buttons use the browser's standard gamepad layout.
const KEYS = {
  KeyC: 'camera', KeyR: 'reset', KeyE: 'up', KeyQ: 'down', KeyT: 'gearbox', Escape: 'menu', KeyP: 'menu', KeyN: 'car', KeyM: 'mute', KeyK: 'music', KeyL: 'track', KeyJ: 'trackBack', KeyV: 'glance', KeyI: 'wipers', Digit1: 'channel1', Digit2: 'channel2', Digit3: 'channel3', Digit4: 'channel4', Digit5: 'channel5',
};
const PAD = { 3: 'camera', 8: 'reset', 0: 'up', 2: 'down', 9: 'menu', 12: 'gearbox', 15: 'car', 13: 'music', 14: 'track', 11: 'glance' };

export const CONTROL_LIST = [
  ['Accelerate', 'RT / R2', 'W or ↑'], ['Brake, reverse', 'LT / L2', 'S or ↓'], ['Steer', 'Left stick', 'A, D or ←, →'],
  ['Handbrake', 'RB / R1', 'Space'], ['Shift up, down', 'A, X / ✕, □', 'E, Q'], ['Auto or manual', 'D-pad up', 'T'],
  ['Look around', 'Right stick', 'Drag the mouse'], ['Look back', 'B / ○', 'B'], ['Change view', 'Y / △', 'C'],
  ['Back to road', 'View / Create', 'R'], ['Next car', 'D-pad right', 'N'], ['Pause', 'Menu / Options', 'Esc or P'], ['Mute', '', 'M'],
  ['Play or pause music', 'D-pad down', 'K'], ['Next, previous song', 'D-pad left', 'L, J'], ['Wipers: automatic, off, slow, fast', 'In Settings', 'I'], ['Look at the dash screen', 'Press right stick', 'V'], ['Use the dash screen', '', 'Click it from the driver’s seat'],
  ['With friends: talk on the headset radio', 'Hold LB / L1', 'Hold F'], ['With friends: talk to cars nearby', 'Hold left stick in', 'X, or just speak'], ['With friends: radio channel', '', '1 to 5'],
];

export class Input {
  constructor(canvas) {
    this.down = new Set(); this.events = []; this.look = { x: 0, y: 0 }; this.mouse = { x: 0, y: 0, at: -1e9 };
    this.keySteer = 0; this.pressed = {}; this.padName = ''; this.talk = { near: false, radio: false };
    this.state = { steer: 0, throttle: 0, brake: 0, handbrake: false };
    addEventListener('keydown', e => {
      if (e.target.matches?.('input,select') || e.ctrlKey || e.metaKey) { if (e.code !== 'Escape') return; }
      if (['ArrowUp', 'ArrowDown', 'Space'].includes(e.code) && !e.target.matches?.('button,summary')) e.preventDefault();
      if (!e.repeat && KEYS[e.code]) this.events.push(KEYS[e.code]);
      this.down.add(e.code);
    });
    addEventListener('keyup', e => this.down.delete(e.code));
    addEventListener('blur', () => { this.down.clear(); this.onBlur?.(); });
    let drag = false;
    canvas.addEventListener('pointerdown', e => { if (this.onPress?.(e)) return; drag = true; canvas.setPointerCapture(e.pointerId); });
    canvas.addEventListener('pointerup', () => { drag = false; });
    canvas.addEventListener('pointermove', e => {
      if (!drag) { this.onHover?.(e); return; }
      this.mouse.x += e.movementX * .005; this.mouse.y += e.movementY * .004; this.mouse.at = performance.now();
    });
  }

  pad() { try { return [...navigator.getGamepads()].find(p => p?.connected && p.buttons.length > 9); } catch { return null; } }

  update(dt, speed, options) {
    const k = c => this.down.has(c), s = this.state, p = this.pad();
    // Keys are on/off, so ease the steering in, more slowly at speed.
    const want = (k('KeyD') || k('ArrowRight') ? 1 : 0) - (k('KeyA') || k('ArrowLeft') ? 1 : 0);
    const rate = dt * (want === 0 || want * this.keySteer < 0 ? 6 : 3.4 - Math.min(1.6, speed / 40));
    this.keySteer += Math.max(-rate, Math.min(rate, want - this.keySteer));
    s.steer = this.keySteer;
    s.throttle = k('KeyW') || k('ArrowUp') ? 1 : 0; s.brake = k('KeyS') || k('ArrowDown') ? 1 : 0;
    s.handbrake = k('Space'); this.back = k('KeyB'); this.talk.radio = k('KeyF'); this.talk.near = k('KeyX');
    this.look.x = this.look.y = 0;
    this.padName = p ? p.id : '';
    if (p) {
      const axis = (i, dead) => { const a = p.axes[i] || 0, m = Math.abs(a); return m < dead ? 0 : Math.sign(a) * (m - dead) / (1 - dead); };
      const b = i => p.buttons[i]?.value || 0, x = axis(0, options.deadzone);
      if (x) s.steer = Math.sign(x) * Math.abs(x) ** options.curve; // finer control near the centre
      s.throttle = Math.max(s.throttle, b(7)); s.brake = Math.max(s.brake, b(6));
      s.handbrake ||= b(5) > .5; this.back ||= b(1) > .5; this.talk.radio ||= b(4) > .5; this.talk.near ||= b(10) > .5;
      this.look.x = axis(2, .15); this.look.y = axis(3, .15);
      for (const i in PAD) { const on = b(i) > .5; if (on && !this.pressed[i]) this.events.push(PAD[i]); this.pressed[i] = on; }
    }
    return s;
  }

  rumble(strong, weak, ms = 60) {
    const m = this.pad()?.vibrationActuator;
    m?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: Math.min(1, strong), weakMagnitude: Math.min(1, weak) }).catch(() => {});
  }
}
