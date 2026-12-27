// Controller, keyboard and mouse. What each key and button does comes from binds.js.
import { HOLDS, layout, STEADY } from './binds.js';

export class Input {
  constructor(canvas) {
    this.down = new Set(); this.events = []; this.look = { x: 0, y: 0 }; this.mouse = { x: 0, y: 0, at: -1e9, held: false };
    this.keySteer = 0; this.pressed = {}; this.live = false; this.capture = null; this.bind(); this.padName = ''; this.talk = { near: false, radio: false }; this.pane = false;
    this.state = { steer: 0, throttle: 0, brake: 0, handbrake: false };
    addEventListener('keydown', e => {
      if (e.target.matches?.('input,select') || e.ctrlKey || e.metaKey) { if (e.code !== 'Escape') return; }
      if (this.capture?.kind === 'keys') { e.preventDefault(); if (e.repeat) return; const { done } = this.capture; this.capture = null; done(e.code === 'Escape' ? null : e.code); return; }
      if (this.capture && e.code === 'Escape') { const { done } = this.capture; this.capture = null; done(null); return; }
      if (['ArrowUp', 'ArrowDown', 'Space'].includes(e.code) && !e.target.matches?.('button,summary') || this.live && this.keyed[e.code]) e.preventDefault();
      if (!e.repeat) this.events.push(...e.code === 'Escape' ? ['menu'] : (this.keyed[e.code] ?? []).filter(a => !STEADY.has(a)));
      this.down.add(e.code);
    });
    addEventListener('keyup', e => this.down.delete(e.code));
    addEventListener('blur', () => { this.down.clear(); this.onBlur?.(); });
    let drag = false;
    canvas.addEventListener('pointerdown', e => { if (this.onPress?.(e)) return; drag = this.mouse.held = true; canvas.setPointerCapture(e.pointerId); });
    const drop = () => { if (drag) this.mouse.at = performance.now(); drag = this.mouse.held = false; }; for (const e of ['pointerup', 'pointercancel', 'lostpointercapture']) canvas.addEventListener(e, drop); addEventListener('blur', drop);
    canvas.addEventListener('pointermove', e => {
      if (!drag) { this.onHover?.(e); return; }
      this.mouse.x += e.movementX * .005; this.mouse.y += e.movementY * .004; this.mouse.at = performance.now();
    });
  }

  // Use this layout from now on.
  bind(binds) {
    const l = this.layout = layout(binds), turn = map => { const o = {}; for (const [a, list] of Object.entries(map)) for (const c of list) (o[c] ??= []).push(a); return o; }; this.keyed = turn(l.keys); this.buttons = turn(l.pad);
  }
  // Waits for the next key or button and hands it to `done`, or nothing if Esc is pressed.
  listen(kind, done) { this.capture?.done(null); this.capture = { kind, done, clear: false }; }

  pad() { try { return [...navigator.getGamepads()].find(p => p?.connected && p.buttons.length > 9); } catch { return null; } }

  update(dt, speed, options) {
    const k = a => !!this.layout.keys[a]?.some(c => this.down.has(c)), s = this.state, p = this.pad();
    // Keys are on/off, so ease the steering in, more slowly at speed.
    const want = (k('right') ? 1 : 0) - (k('left') ? 1 : 0);
    const rate = dt * (want === 0 || want * this.keySteer < 0 ? 6 : 3.4 - Math.min(1.6, speed / 40));
    this.keySteer += Math.max(-rate, Math.min(rate, want - this.keySteer));
    s.steer = this.keySteer;
    s.throttle = k('throttle') ? 1 : 0; s.brake = k('brake') ? 1 : 0;
    s.handbrake = k('handbrake'); this.back = k('back'); this.talk.radio = k('radio'); this.talk.near = k('near'); this.pane = k('window');
    this.look.x = this.look.y = 0;
    this.padName = p ? p.id : '';
    if (p) {
      const axis = (i, dead) => { const a = p.axes[i] || 0, m = Math.abs(a); return m < dead ? 0 : Math.sign(a) * (m - dead) / (1 - dead); };
      const b = i => p.buttons[i]?.value || 0, h = a => Math.max(0, ...(this.layout.pad[a] ?? []).map(b)), x = axis(0, options.deadzone);
      if (x) s.steer = Math.sign(x) * Math.abs(x) ** options.curve; // finer control near the centre
      const wait = this.capture; if (wait?.kind === 'pad') { // choosing a button: let go of everything first, then the next one pressed is it
        const i = p.buttons.findIndex(q => q.value > .5); if (i < 0) wait.clear = true; else if (wait.clear) { this.capture = null; p.buttons.forEach((q, n) => { this.pressed[n] = 1e9; }); wait.done(i); } return s;
      }
      s.throttle = Math.max(s.throttle, h('throttle')); s.brake = Math.max(s.brake, h('brake'));
      s.handbrake ||= h('handbrake') > .5; this.back ||= h('back') > .5; this.talk.radio ||= h('radio') > .5; this.talk.near ||= h('near') > .5;
      let start = false; this.look.x = axis(2, .15); this.look.y = axis(3, .15);
      // `pressed` counts how long each button has been down. Where a button also has something to do when held, its tap counts on letting go.
      for (let i = 0; i < p.buttons.length; i++) {
        const acts = this.buttons[i] ?? [], hold = acts.find(a => HOLDS[a]), taps = acts.filter(a => !HOLDS[a] && !STEADY.has(a)), was = this.pressed[i] ?? 0, long = HOLDS[hold];
        if (b(i) > .5) {
          const now = this.pressed[i] = was + dt + 1e-6; if (!was && i === 0) start = true;
          if (this.inMenu) { this.pressed[i] = 1e9; if (!was && taps.includes('menu')) this.events.push('menu'); continue; } // there the buttons move about in the menu, and letting go of one later counts for nothing either
          if (hold) { if (was <= long && now > long) this.events.push(hold); if (hold === 'window' && now > long) this.pane = true; } else if (!was) this.events.push(...taps);
        } else { if (hold && was > 0 && was <= long) this.events.push(...taps); this.pressed[i] = 0; }
      }
      if (start) this.events.push('go'); // the main button always starts the drive from the menu
    }
    return s;
  }

  rumble(strong, weak, ms = 60) {
    const m = this.pad()?.vibrationActuator;
    m?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: Math.min(1, strong), weakMagnitude: Math.min(1, weak) }).catch(() => {});
  }
}
