// A steering wheel, its pedals, and any separate pedals, shifters or handbrake. Each is a game device of its own to the browser; every control in the game
// remembers which device, which axis or button, and where it rests and where it ends.
import { Rim } from './rim.js';
const clamp = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x)), smooth = x => { x = clamp(x); return x * x * (3 - 2 * x); };

// The player's settings and their usual values.
export const WHEEL_DEFAULTS = {
  wheelLock: 900, wheelSpan: 900, wheelDead: 0, wheelCurve: 1, wheelHelp: 0, wheelCatch: .5, wheelTc: 1, wheelAbs: 1, wheelDonuts: 'off',
  wheelNm: 8, wheelMost: 15, wheelAlign: 1, wheelRoad: 1, wheelSlip: 1, wheelKick: .8, wheelEngine: 0, wheelDamp: .15, wheelRub: .1, wheelSpring: 0, wheelMin: .04, wheelSmooth: .1, wheelFlip: 'off',
  gasDead: .02, gasFull: 1, gasCurve: 1, brakeDead: .02, brakeFull: 1, brakeCurve: 1, clutchBite: .5, handDead: .05, gateClutch: 'off', wheelLights: 'on', wheelMap: null,
};
export const WHEEL_FIELDS = [
  ['Steering'], ['wheelLock', 'Rotation used by the car, degrees', 180, 1080, 10], ['wheelSpan', 'Rotation set in the wheel’s own software, degrees', 180, 2520, 10], ['wheelDead', 'Dead zone in the middle', 0, .1, .005], ['wheelCurve', 'Softness near the middle (1 is true to life)', 1, 2.5, .05], ['wheelHelp', 'Less steering at speed', 0, 1, .05], ['wheelCatch', 'Help catching slides (0 is true to life)', 0, 1, .05], ['wheelTc', 'Traction control (0 is off)', 0, 1, .1], ['wheelAbs', 'Anti-lock brakes (0 is off)', 0, 1, .1],
  ['Force feedback'], ['wheelNm', 'Strongest force you want to feel, N·m', 0, 25, .5], ['wheelMost', 'Strongest force your wheel base can make, N·m', 2, 25, .5], ['wheelAlign', 'Tire force (weight of the steering)', 0, 2, .05], ['wheelRoad', 'Bumps and road surface', 0, 2, .05], ['wheelSlip', 'Tires sliding and ABS', 0, 2, .05], ['wheelKick', 'Crashes and gear changes', 0, 2, .05], ['wheelEngine', 'Engine vibration', 0, 2, .05],
  ['wheelDamp', 'Damping (slows quick turns)', 0, 1, .05], ['wheelRub', 'Friction (steady drag)', 0, 1, .05], ['wheelSpring', 'Centering spring', 0, 1, .05], ['wheelMin', 'Smallest force (raise it if the middle feels dead)', 0, .3, .01], ['wheelSmooth', 'Smoothing', 0, .9, .05],
  ['Pedals and handbrake'], ['gasDead', 'Gas dead zone', 0, .3, .01], ['gasFull', 'Gas travel for full power', .3, 1, .01], ['gasCurve', 'Gas curve (above 1 is gentler)', .5, 3, .05], ['brakeDead', 'Brake dead zone', 0, .3, .01], ['brakeFull', 'Brake travel for full force', .2, 1, .01], ['brakeCurve', 'Brake curve (above 1 is gentler)', .5, 3, .05], ['clutchBite', 'Clutch bite point', .15, .85, .05], ['handDead', 'Handbrake dead zone', 0, .4, .01],
];
// What suits a direct-drive base, whose motor turns the rim itself: it needs no push to get going and no smoothing to hide cogs.
export const DIRECT = { wheelMin: 0, wheelSmooth: .05, wheelDamp: .15, wheelRub: .1, wheelSpring: 0, wheelEngine: 0, wheelAlign: 1, wheelRoad: 1, wheelSlip: 1, wheelKick: .8, wheelCatch: .25 };
export const simagic = p => { const { vendor, product } = idOf(p?.id ?? ''); return vendor === '3670' || vendor === '0483' && product === '0522' || /simagic/i.test(p?.id ?? ''); };
// What can be put on the wheel. [name, label, kind]
export const CONTROLS = [
  ['steer', 'Steering', 'turn'], ['throttle', 'Gas', 'pedal'], ['brake', 'Brake', 'pedal'], ['clutch', 'Clutch', 'pedal'], ['handbrake', 'Handbrake', 'pedal'],
  ['up', 'Shift up'], ['down', 'Shift down'], ...[1, 2, 3, 4, 5, 6, 7].map(n => ['gear' + n, 'H-shifter ' + ['1st', '2nd', '3rd', '4th', '5th', '6th', '7th'][n - 1]]), ['gearR', 'H-shifter reverse'],
  ['camera', 'Change view'], ['back', 'Look back'], ['glance', 'Look at the dash screen'], ['reset', 'Back to road'], ['gearbox', 'Automatic or manual'], ['wipers', 'Wipers'], ['window', 'Driver’s window'], ['music', 'Play or pause music'], ['track', 'Next song'], ['trackBack', 'Previous song'], ['mute', 'Mute'], ['map', 'Map'], ['radio', 'Talk on the radio (hold)'], ['near', 'Talk to cars nearby (hold)'], ['menu', 'Pause'],
  ['dome', 'Dome light'], ['mapLight', 'Map light on your side'], ['leds', 'Ambient light'], ['ledColor', 'Next ambient color'], ['ledBright', 'Ambient brightness'], ['stars', 'Starlights'], ['hazard', 'Hazard lights'], ['lookUp', 'Look up at the lights'],
  ['ok', 'Menu: choose'], ['cancel', 'Menu: back'],
];
const HELD = new Set(['steer', 'throttle', 'brake', 'clutch', 'handbrake', 'back', 'radio', 'near', 'ok', 'cancel']), STAYS = new Set(['up', 'down', 'glance', 'menu']); // STAYS: what a button goes on doing while it also works the touchscreen

const MAKERS = { '046d': 'Logitech', '044f': 'Thrustmaster', '0eb7': 'Fanatec', '346e': 'Moza', '0f0d': 'Hori', '3416': 'Cammus', '3670': 'Simagic', '2433': 'Asetek', '1fc9': 'VRS' };
const LOGI = ['c24f', 'c262', 'c266', 'c267', 'c26e', 'c294', 'c298', 'c299', 'c29a', 'c29b', 'c295', 'c260', 'c261', 'c268', 'c26d'];
export function idOf(id) { const m = /vendor:\s*([0-9a-f]{4})\s*product:\s*([0-9a-f]{4})/i.exec(id) ?? /^([0-9a-f]{1,4})-([0-9a-f]{1,4})-/i.exec(id); return m ? { vendor: m[1].toLowerCase().padStart(4, '0'), product: m[2].toLowerCase().padStart(4, '0') } : { vendor: '', product: '' }; }
export function isWheel(p) {
  if (!p) return false; const { vendor, product } = idOf(p.id); if (vendor === '046d') return LOGI.includes(product); if (vendor === '0483' && product === '0522') return true; if (p.mapping === 'standard' && !/wheel|racing/i.test(p.id)) return false;
  return ['0eb7', '346e', '3416', '3670', '2433'].includes(vendor) || /wheel|racing|simucube|simagic|\bT(80|128|150|248|300|500|818)|\bTMX|\bTS-(PC|XW)|\bTX\b|driving force|pedals|shifter|handbrake|sim ?racing|VRS/i.test(p.id);
}
export const nameOf = id => { const { vendor } = idOf(id), plain = id.replace(/\(.*?\)/g, '').replace(/^[0-9a-f]{1,4}-[0-9a-f]{1,4}-/i, '').trim(); return plain || MAKERS[vendor] || 'Steering wheel'; };

const axis = (i, rest, full) => ({ kind: 'axis', i, rest, full }), button = i => ({ kind: 'button', i });
// How the wheels whose layout is known are wired. Everything can be changed by hand.
export function usual(id) {
  const { vendor, product } = idOf(id), on = o => Object.fromEntries(Object.entries(o).map(([k, v]) => [k, { dev: id, ...v }]));
  const g29 = { ok: button(0), cancel: button(2), back: button(1), camera: button(3), up: button(4), down: button(5), near: button(7), radio: button(6), reset: button(8), menu: button(9), map: button(10), glance: button(11), ...Object.fromEntries([1, 2, 3, 4, 5, 6].map(n => ['gear' + n, button(11 + n)])), gearR: button(18) };
  if (vendor === '046d' && ['c24f', 'c266', 'c267', 'c260', 'c29b', 'c299'].includes(product)) return on({ steer: axis(0, 0, 1), clutch: axis(1, 1, -1), throttle: axis(2, 1, -1), brake: axis(5, 1, -1), ...g29 });
  if (vendor === '046d' && ['c262', 'c26e', 'c261', 'c26d'].includes(product)) return on({ steer: axis(0, 0, 1), throttle: axis(1, 1, -1), brake: axis(2, 1, -1), clutch: axis(5, 1, -1), ok: button(0), cancel: button(1), back: button(2), camera: button(3), up: button(4), down: button(5), menu: button(6), reset: button(7), glance: button(8), map: button(9) });
  return on({ steer: axis(0, 0, 1) });
}

export class Wheel {
  constructor(get) { this.get = get; this.was = {}; this.first = new Map(); this.angle = 0; this.speed = 0; this.gate = null; this.list = []; this.live = { steer: 0, throttle: 0, brake: 0, clutch: 0, handbrake: 0 }; }
  // Which devices belong to the wheel: known wheels, and whatever the player has put a control on.
  owns(p) { const m = this.get('wheelMap'); return isWheel(p) || !!m && Object.values(m).some(b => b?.dev === p.id && p.mapping !== 'standard'); }
  scan(all) { this.list = all.filter(p => p?.connected && this.owns(p)); this.main = this.list.find(p => p.id === this.map().steer?.dev) ?? this.list.find(isWheel) ?? null; return this.list; }
  get name() { return this.main ? nameOf(this.main.id) : ''; }
  // The player's layout, or the usual one for the wheel that is plugged in.
  map() { const own = this.get('wheelMap'); if (own) return own; const w = this.list.find(isWheel); if (!w) return {}; if (this.auto?.id !== w.id) this.auto = { id: w.id, map: usual(w.id) }; return this.auto.map; }
  // Until it first moves, a pedal reports the middle of its travel, whatever it is really doing: that counts as at rest.
  woken(p, i) { const k = p.id + i, v = p.axes[i] ?? 0; if (!this.first.has(k)) this.first.set(k, v); if (this.first.get(k) !== v) this.first.set(k, NaN); return Number.isNaN(this.first.get(k)); }
  // How far a control is pressed, 0 to 1. Steering runs from -1 to 1.
  read(b) {
    const p = b && this.list.find(p => p.id === b.dev); if (!p) return 0; if (b.kind === 'button') return p.buttons[b.i]?.value ?? 0;
    const v = p.axes[b.i] ?? 0, awake = this.woken(p, b.i); if (b.rest !== 0 && v === 0 && !awake) return 0; return b.step ? Math.abs(v - b.full) < .08 ? 1 : 0 : (v - b.rest) / (b.full - b.rest || 1);
  }

  // How far round the wheel stands, in degrees, and how fast it is turning. Forces are worked out more often than pictures are drawn, so this is asked for on its own too.
  sense(now) {
    const dt = (now - (this.sensed ?? now)) / 1000; if (dt < .001 && this.sensed) return; this.sensed = now; const angle = clamp(this.read(this.map().steer), -1.2, 1.2) * (this.span ?? this.get('wheelSpan')) / 2;
    // the wheel reports less often than this is asked, so its speed is taken from one report to the next
    this.stale = (this.stale ?? 0) + dt; if (dt >= .1) { this.speed = this.stale = 0; } else if (angle !== this.angle) { this.speed += ((angle - this.angle) / Math.max(.004, this.stale) - this.speed) * Math.min(1, this.stale * 130); this.stale = 0; } else if (this.stale > .03) this.speed *= Math.exp(-dt * 60); this.angle = angle;
  }
  // The player holds the wheel a quarter turn to the right: that tells how far it turns in all. Null if it is not held there.
  quarter() { const x = this.read(this.map().steer); return x > .06 && x < 1.01 ? clamp(Math.round(180 / x / 10) * 10, 180, 2520) : null; }
  // How far the front wheels are asked to turn, from the angle the rim stands at now.
  steer() { const g = this.get, turn = this.angle / (g('wheelLock') / 2), m = Math.abs(turn), dead = g('wheelDead'); return m <= dead ? 0 : Math.sign(turn) * Math.min(1, (m - dead) / (1 - dead)) ** g('wheelCurve'); }
  // Everything the wheel asks for at this moment; `events` gets the buttons that were just pressed.
  // `leaning`: the player leans in to the touchscreen, and the buttons that work it (choose, back and the cross) leave their other jobs alone, until they have been let go of after sitting back.
  update(dt, events, quiet, leaning = false) {
    const map = this.map(), g = this.get, o = this.live; if (!this.main) { this.gate = null; return null; }
    this.sense(performance.now()); o.steer = this.steer();
    const pedal = (name, dead, full, curve) => clamp((clamp(this.read(map[name])) - dead) / Math.max(.05, full - dead)) ** curve;
    o.throttle = pedal('throttle', g('gasDead'), g('gasFull'), g('gasCurve')); o.brake = pedal('brake', g('brakeDead'), g('brakeFull'), g('brakeCurve')); o.handbrake = pedal('handbrake', g('handDead'), 1, 1);
    const c = clamp(this.read(map.clutch)), bite = g('clutchBite'); o.clutch = smooth((c - (bite - .15)) / .3); o.foot = c; // 0 gripping, 1 let go of the engine
    const busy = this.busy ??= new Set(), held = name => { const on = this.read(map[name]) > .5; if (!on) busy.delete(name); else if (leaning && this.works(map[name])) busy.add(name); return on && !busy.has(name); };
    o.back = held('back'); o.radio = held('radio'); o.near = held('near'); o.ok = this.read(map.ok) > .5; o.cancel = this.read(map.cancel) > .5;
    let gate = null; for (const [name, b] of Object.entries(map)) { if (!b || name === 'steer') continue; const on = this.read(b) > .5, just = on && !this.was[name]; this.was[name] = on; if (/^gear/.test(name)) { if (on) gate = name === 'gearR' ? -1 : +name.slice(4); } else if (just && !quiet && !HELD.has(name) && !(leaning && !STAYS.has(name) && this.works(b))) { if (name === 'up' || name === 'down') this.gated = false; events.push(name); } else if (just && quiet && name === 'menu' && !this.asking) events.push('menu'); }
    if (gate !== null) this.gated = true; o.gate = this.gated ? gate ?? 0 : null; return o; // null: no H-shifter; 0: between gears
  }
  // Whether this is one of the buttons that work the touchscreen: the one that chooses, the one that goes back, or the cross.
  works(b) { const { ok, cancel } = this.map(), same = o => o && o.dev === b.dev && o.kind === b.kind && o.i === b.i && (o.kind === 'button' || !o.step || Math.abs(o.full - b.full) < .08); return !!b && (same(ok) || same(cancel) || b.kind === 'axis' && !!b.step && (Math.abs(b.rest) > 1.1 || !!this.hats?.has(b.dev + '#' + b.i))); }
  // The steering wheel's cross of buttons for the menu, wherever the browser put it.
  cross() {
    const o = { x: 0, y: 0 }; for (const p of this.list) for (let i = 4; i < p.axes.length; i++) { const v = p.axes[i], k = p.id + '#' + i; if (Math.abs(v) > 1.1) (this.hats ??= new Set()).add(k); else if (this.hats?.has(k) && Math.abs((v + 1) * 3.5 - Math.round((v + 1) * 3.5)) < .05) { const a = Math.round((v + 1) * 3.5) * Math.PI / 4; o.x = Math.round(Math.sin(a) * 1.2); o.y = -Math.round(Math.cos(a) * 1.2); } } return o;
  }

  // Finding a control: remembers how everything stands, then waits for one thing to move. Pedals are followed down and back up again.
  ask(name, all) { this.asking = { name, kind: CONTROLS.find(c => c[0] === name)[2] ?? 'button', from: all.map(p => p && { id: p.id, axes: [...p.axes], buttons: p.buttons.map(b => b.value > .5) }), best: null }; }
  // Looks again; gives the control once it is certain.
  watch(all) {
    const q = this.asking; if (!q) return null; const done = b => { this.asking = null; return b; };
    for (const p of all) {
      if (!p?.connected || p.mapping === 'standard' && !isWheel(p)) continue; const from = q.from.find(f => f?.id === p.id); if (!from) { q.from.push({ id: p.id, axes: [...p.axes], buttons: p.buttons.map(b => b.value > .5) }); continue; }
      p.buttons.forEach((b, i) => { if (!(b.value > .5)) from.buttons[i] = false; }); const b = p.buttons.findIndex((b, i) => b.value > .5 && !from.buttons[i]); if (b >= 0 && q.kind !== 'turn') return done({ dev: p.id, kind: 'button', i: b });
      for (let i = 0; i < p.axes.length; i++) { const v = p.axes[i]; let rest = from.axes[i]; if (rest === 0 && q.kind !== 'turn' && !from.seen?.[i]) { if (v === 0) continue; (from.seen ??= {})[i] = true; rest = from.axes[i] = v; } const far = Math.abs(v - rest); // a pedal that had not moved yet: its first real value is about where it rests
        if (q.kind === 'button') { if (far > .25 && (Math.abs(rest) > 1.1 || Math.abs(rest) > .95 && far > 1.5)) return done({ dev: p.id, kind: 'axis', i, rest, full: v, step: true }); continue; }
        if (Math.abs(rest) > 1.1) continue; // the cross of buttons
        if (q.kind === 'turn') { if (far > .12 && Math.abs(v) > .12) return done({ dev: p.id, kind: 'axis', i, rest: 0, full: v < 0 ? -1 : 1 }); continue; }
        if (far > .25 && (!q.best || q.best.dev === p.id && q.best.i === i || far > q.best.far + .3)) { if (q.best?.dev !== p.id || q.best.i !== i) q.best = { dev: p.id, i, rest, full: v, far }; if (far > q.best.far) Object.assign(q.best, { far, full: v }); } } }
    // Done once it has come back to where it started and stays there: that is its real resting place.
    const b = q.best, p = b && all.find(p => p?.id === b.dev); if (p) { const v = p.axes[b.i]; q.still = Math.abs(v - (q.last ?? 9)) < .003 ? (q.still ?? 0) + 1 : 0; q.last = v; if (b.far > .5 && Math.abs(v - b.rest) < b.far * .3 && q.still > 6) return done({ dev: b.dev, kind: 'axis', i: b.i, rest: v, full: b.full }); }
    return null;
  }
}
export const describe = (b, main) => !b ? 'Not set' : (b.kind === 'button' ? 'Button ' + (b.i + 1) : 'Axis ' + (b.i + 1)) + (main && b.dev !== main ? ', ' + nameOf(b.dev) : '');

// Makes sure forces push the wheel the way the game means. Some wheels take them the other way round, and then the pull back to the middle becomes a push away
// from it: the wheel whips round by itself. So before the first real force, and again if the wheel ever spins up on its own, a few faint pulses go out and
// how the wheel answers decides. Hands on the wheel do not matter: they do not move in time with the pulses.
// They also tell how long a force takes to arrive, which sets how firmly the wheel can be steadied without shaking it.
// The pulses, to one side and the other in turn, in steps of .04 seconds. They are uneven on purpose: with even ones, a push that comes late feels just like a push the wrong way. A free wheel ends where it began.
const PULSES = [2, 4, 1, 2, 3, 3, 5, 1, 3, 5, 1], CHECK = PULSES.reduce((a, b) => a + b) * .04, pulse = t => { for (let i = 0; i < PULSES.length; i++) if ((t -= PULSES[i] * .04) < 0) return i % 2 ? -1 : 1; return 0; }, LOOK = .032, ENOUGH = 5; // ENOUGH: the seconds after which real forces come on, whatever the check has found
export class Guard {
  constructor() { this.lag = .05; this.fresh(); }
  fresh() { this.known = false; this.doubt = 0; this.stuck = 0; this.left = 4; this.t = 0; this.spent = 0; this.wild = 0; this.log = []; this.sums = []; this.push = 1; }
  // The force to send instead of the real one, or null once all is well. `turned` is called when forces must go the other way. `gap` is how long it really was since the last call.
  // `force` is what was sent last. A wheel that was checked before (`known`) is only doubted if it still speeds up while the game pushes against it: that is what forces the wrong way round look like, and
  // no flick of the hands does. Until then it gets nothing at all, not pulses, and the drive goes on.
  update(dt, speed, most, turned, gap = dt, force = 0, angle = null, end = 0) {
    // Forces the wrong way round speed the rim up while they mean to slow it, or leave it lying at the very end of what it can report (`end`), where its angle no longer changes. Nothing pushes from then on
    // until it has come to rest, and then the direction is checked again.
    if (!this.left) {
      const fast = Math.abs(speed), up = fast > (this.fast ?? 0) + 1 && (force * speed <= 0 || !this.known); this.wild = fast < 700 ? 0 : fast > 950 && up ? this.wild + dt : this.wild; this.fast = fast;
      const atEnd = angle !== null && end && Math.abs(angle) >= end * .995; this.stuck = atEnd && fast < 5 && force * angle < 0 ? (this.stuck ?? 0) + dt : 0; if (this.wild > .06 || this.stuck > .3) this.doubt = .3;
      if (this.doubt > 0) { this.wild = this.stuck = 0; if (atEnd || fast > 200) this.doubt = .3; else this.doubt -= dt; if (this.doubt > 0) return 0; this.fresh(); } else return null;
    }
    // A page hiccups now and then, on some computers all the time. Only the moments right around one are left out of the judging; the check itself goes on, and never holds the forces back for long.
    if ((this.spent += gap) > ENOUGH) { this.left = 0; this.sure = false; this.lag = .05; return null; }
    if (gap > .15) { this.t = 0; this.log = []; return 0; } // a real freeze, such as a car loading
    this.t += gap; this.far = (this.far ?? 0) + speed * gap; const beat = pulse(this.t); this.log.push([this.t, speed, angle ?? this.far, beat * Math.min(.3 * most, this.push) / this.push]); if (beat) return beat * Math.min(.3, this.push / most); // about 1 N·m, more only if nothing moved
    const { mean, sure, lag, seen } = this.judge(); if (seen && Math.abs(mean) < 60) this.push = Math.min(this.push * 1.35, Math.max(2, most * .12)); this.t = 0; this.log = []; this.sure = Math.abs(mean) >= 6 && sure; if (!this.sure) { if (seen) this.left--; return this.left ? 0 : null; } this.left = 0; this.known = true; this.lag = Math.max(.02, lag); if (mean < 0) turned(); return 0;
  }
  // Which way the forces push, and how late. The rim speeds up with the push, and hands pull it back the further it is moved (stiff) and the faster it goes (slow). All three are fitted together, at every
  // delay, once for forces the right way round and once for the wrong way: what hands do then cannot pass for a push. Looking only at how the speed bends does not work, because a firm grip throws the rim
  // back harder than the push moved it. It is certain when one way round explains what the rim did far better than the other.
  judge() {
    const log = this.log, n = log.length, sums = this.sums ??= []; if (n > 30) { const T = this.t, plain = [];
      // Where the hands are going meanwhile is slow, so what a slow curve through each column explains is taken out first.
      for (let k = 0; k < 8; k++) { const c = log.map(([t]) => (2 * t / T - 1) ** k); for (const q of plain) { const d = dot(c, q); for (let i = 0; i < n; i++) c[i] -= d * q[i]; } const m = Math.sqrt(dot(c, c)); if (m > 1e-6) plain.push(c.map(x => x / m)); }
      const clean = c => { c = c.slice(); for (const q of plain) { const d = dot(c, q); for (let i = 0; i < n; i++) c[i] -= d * q[i]; } return c; }, over = c => { let sum = 0; return c.map((x, i) => i ? sum += (x + c[i - 1]) / 2 * (log[i][0] - log[i - 1][0]) : 0); }; // over: what adds up over time
      const x = log.map(l => l[2] - log[0][2]), angle = clean(x), slow = over(x), stiff = clean(over(slow)), drag = clean(slow); let sum = 0; const total = log.map((l, i) => { const was = sum; if (i < n - 1) sum += l[3] * (log[i + 1][0] - l[0]); return was; });
      for (let k = 0; k <= 28; k++) { let a = 0; const late = k * .004, push = clean(over(log.map(([t]) => { const at = t - late; if (at <= 0) return 0; while (a < n - 2 && log[a + 1][0] <= at) a++; return total[a] + log[a][3] * (at - log[a][0]); }))), col = [push, stiff, drag, angle], m = sums[k] ??= Array.from({ length: 4 }, () => [0, 0, 0, 0]); for (let i = 0; i < 4; i++) for (let j = 0; j < 4; j++) m[i][j] += dot(col[i], col[j]); } }
    const best = { 1: null, [-1]: null }; sums.forEach((m, k) => { for (const use of [[0], [0, 1], [0, 2], [0, 1, 2]]) { const x = solve(use.map(i => use.map(j => m[i][j])), use.map(i => m[i][3])); if (!x || x.slice(1).some(v => v > 0)) continue; const left = m[3][3] - use.reduce((s, i, q) => s + x[q] * m[i][3], 0), w = x[0] < 0 ? -1 : 1; if (!best[w] || left < best[w].left) best[w] = { left, gain: x[0], lag: k * .004 }; } });
    const all = sums[0]?.[3][3] ?? 0, a = best[1], b = best[-1]; if (!all || !a && !b) return { mean: 0, sure: false, lag: .05, seen: n > 30 }; const top = !b || a && a.left < b.left ? a : b, other = top === a ? b : a, rest = Math.max(top.left, all * 1e-4);
    return { mean: top.gain * 2 * LOOK * this.push, sure: rest < all * .5 && (other ? other.left : all) > rest * 1.7, lag: top.lag, seen: true };
  }
}

const dot = (a, b) => { let s = 0; for (let i = 0; i < a.length; i++) s += a[i] * b[i]; return s; };
function solve(A, b) { const n = b.length, m = A.map((r, i) => [...r, b[i]]), big = Math.max(...A.map((r, i) => r[i])); for (let i = 0; i < n; i++) { if (!(m[i][i] > 0)) return null; for (let j = i + 1; j < n; j++) { const k = m[j][i] / m[i][i]; for (let c = i; c <= n; c++) m[j][c] -= k * m[i][c]; } } for (let i = n - 1; i >= 0; i--) { for (let c = i + 1; c < n; c++) m[i][n] -= m[i][c] * m[c][n]; m[i][n] /= m[i][i]; } return big > 0 ? m.map(r => r[n]) : null; }

// What the car does to the rim, from what the front tyres and the road are really doing. Positive pushes to the right. Everything is in newton metres, scaled so that the hardest corner
// a car can take comes close to the strength the player chose.
const ARM = .039; // metres: side force times this arm is what the front tyres can twist the steering with at most
export class Feel {
  constructor() { this.rim = new Rim(); this.t = 0; this.kick = 0; this.pull = 0; this.phase = 0; this.wind = 0; this.batch = []; }
  get lag() { return this.rim.lag; } set lag(x) { this.rim.lag = x; }
  get clipped() { return this.rim.clipped; }
  calm() { this.rim.calm(); this.kick = 0; this.pull = 0; }
  // Once for every step of the physics.
  road(dt, car, get) { const x = this.work(dt, car, get); if (this.batch.length < 40) this.batch.push(x); return x; }
  work(dt, car, get) {
    const s = car.spec, v = car.vel.length(), nm = get('wheelNm'), front = car.wheels.filter(w => w.front), on = front.filter(w => w.grounded), ground = on.length / 2; this.t += dt; const moving = clamp(v / 4, 0, 1);
    // The front tyres twist the steering back towards the way they are going. The harder a corner, the heavier; braking puts weight on them and makes it heavier still; and as they begin to slide the twist
    // fades, so the wheel goes light just before the front lets go. Wings press the tyres down more and more with speed: most of that is taken out again, or a fast car would always be at the limit of the motor.
    const still = (s.mass * 9.81 + .75 * (s.downforce ?? 0) * v * v) * s.frontWeight, twist = (car.column ?? on.reduce((a, w) => a - (w.side ?? 0) * .04, 0)) / still / ARM;
    let slide = 0, slip = 0, bump = 0, drag = 0; for (const w of on) { const k = clamp((Math.abs(w.skid ?? 0) - 1.05) * 1.2, 0, 1); if (k > slide) { slide = k; slip = Math.abs(w.sy ?? .2) * v; } if (!w.paved) drag += Math.sign(w.x); }
    // The road: one front wheel going over a bump turns the rim a little, and both together shake it.
    if (front.length > 1) { const [a, b] = front, way = a.x < 0 ? 1 : -1, l = a.jolt ?? 0, r = b.jolt ?? 0; bump = clamp((l - r) * way * .5, -1, 1) * .55 + clamp((l + r) * .06, -.2, .2) * Math.sin(this.t * 170) * .5; }
    if (car.shift > 0 && !this.shifting) this.kick += .18 * Math.sign(Math.sin(this.t * 91)); this.shifting = car.shift > 0;
    // A crash twists the steering when it is the front of the car that is hit; a knock on the tail hardly reaches it.
    if (car.hit > 1 && car.hit !== this.last) { const side = car.right.x * (car.vel.x - (this.vx ?? 0)) + car.right.z * (car.vel.z - (this.vz ?? 0)); this.kick = clamp(this.kick + (Math.sign(side) || 1) * Math.min(1.6, car.hit / 6) * clamp(.6 + .5 * (car.hitAt ?? .8), .2, 1), -2, 2); } this.last = car.hit; this.vx = car.vel.x; this.vz = car.vel.z; this.kick *= Math.exp(-dt * 9);
    // Tyres scrubbing sideways judder, faster and rougher the faster they slide; brakes that are about to lock pulse.
    this.phase += dt * 6.283 * clamp(8 + 5 * slip, 8, 38); this.wind += (Math.random() * 2 - 1 - this.wind) * Math.min(1, dt * 40); const judder = (Math.sin(this.phase) * .6 + this.wind) * slide * clamp(v / 8, 0, 1) * .06, pulse = car.abs ? Math.sin(this.t * 14 * 6.283) * .05 : 0;
    const rev = clamp(car.rpm / s.redline, 0, 1), hum = Math.sin(this.t * Math.min(48, 12 + car.rpm / 160) * 6.283);
    return this.pull = nm * (twist * moving * (1 - .15 * clamp((v - 22) / 40, 0, 1)) * get('wheelAlign') + (bump * clamp(v / 6, 0, 1) + drag * .07 * clamp(v / 12, 0, 1)) * get('wheelRoad') + (judder + pulse) * get('wheelSlip') * ground + clamp(this.kick, -.8, .8) * .6 * get('wheelKick')
      + hum * (.018 * moving + .05 * rev * (car.throttle ?? 0) + (car.limiter ? .08 : 0)) * (1 - clamp(v / 60, 0, 1) * .6) * get('wheelEngine'));
  }
  // What the rim needs to know to do its own part.
  hold(car, get) { const most = get('wheelMost'), v = car.vel.length(); return { limit: Math.min(get('wheelNm'), most), damp: get('wheelDamp'), rub: get('wheelRub'), smooth: get('wheelSmooth'), low: get('wheelMin') * 3, spring: get('wheelSpring'), lock: this.limits === false ? 0 : get('wheelLock') / 2, end: this.end ?? 0, v, stiff: 1.43 * get('wheelNm') * get('wheelAlign') * clamp(v / 4, 0, 1), jank: this.jank ?? 0 }; }
  // `gap` is how long it really was since the last force: after a stutter the page is slow to answer for a while, and steadying has to be softer.
  stutter(dt, gap) { if (gap > .15) this.rim.hitch(); this.jank = Math.max(gap > .02 ? Math.min(gap, .06) : 0, (this.jank ?? 0) * Math.exp(-dt * 1.2)); }
  // The force to send, where 1 is the most the wheel can do, from the latest pull.
  send(dt, car, wheel, get, gap = dt) { this.stutter(dt, gap); this.nm = this.rim.update(dt, this.pull, wheel.angle, wheel.speed, this.hold(car, get)); return this.nm / get('wheelMost'); }
  update(dt, car, wheel, get, gap = dt) { if (!(dt > 0)) return (this.nm ?? 0) / get('wheelMost'); this.road(dt, car, get); return this.send(dt, car, wheel, get, gap); }
}
