// What the wheel setup page knows, without the page itself (that is wheelPage.js): its steps and what counts as done, what each wheel base can do, and the two moments at which the game moves a wheel while
// the menu is open. Those are counted and judged here, step by step on the clock of the forces, never on that of the picture.
const clamp = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x)), half = x => Math.round(x * 2) / 2;

// [id, name, the strongest force it can make in N·m]
export const BASES = [['alpha', 'Simagic Alpha', 15], ['mini', 'Simagic Alpha Mini', 10], ['ultimate', 'Simagic Alpha Ultimate', 23], ['sport', 'Simagic Alpha EVO Sport', 9], ['evo', 'Simagic Alpha EVO', 12], ['evopro', 'Simagic Alpha EVO Pro', 18], ['other', 'Another wheel', null]];
// Which of them this is, from the name it gives itself. All four older Simagic bases share one USB number, so only the name can tell. Null if it is not known.
export function baseOf(name = '', simagic = false) {
  if (!simagic && !/simagic|\balpha\b/i.test(name)) return name ? 'other' : null; const has = r => r.test(name);
  return has(/evo/i) ? has(/sport/i) ? 'sport' : has(/pro/i) ? 'evopro' : has(/ultra/i) ? null : 'evo' : has(/ultimate/i) ? 'ultimate' : has(/mini/i) ? 'mini' : has(/alpha/i) ? 'alpha' : null;
}
export const simpro = id => !!id && id !== 'other';
// What to set in the wheel's own software: [name, what else it is called there, value, how far along its own slider that is]. For Simagic these are a starting point for this game, not Simagic's own advice.
export const software = id => simpro(id) ? [
  ['Overall force', 'or Max torque', '100%', 1], ['Rotation', 'or Angle', '900°', 810 / 2430], ['Damping', 'or Mechanical damper', '12', .12], ['Friction', 'or Mechanical friction', '5', .05], ['Inertia', 'or Mechanical inertia', '0', 0], ['Wheel rotation speed', 'or Wheel return speed', '50 or more', .5],
  /^(sport|evo)/.test(id) ? ['Filter level', '', '5', .25] : ['Smoothness', '', '1 to 2', .15], ['Centering spring', 'or Mechanical spring', '0', 0],
] : [['Overall force', '', '100%', 1], ['Rotation', '', '900°', .8], ['Damping and friction', '', 'Low', .1], ['Centering spring', '', 'Off', 0]];

export const STEPS = [['base', 'Your base'], ['connect', 'Connect'], ['turn', 'Rotation'], ['pedals', 'Pedals'], ['force', 'Strength'], ['drive', 'Drive']];
// What the player confirmed by hand, kept with the settings. Anything odd in there counts as not confirmed.
export const kept = x => { const o = x && typeof x === 'object' ? x : {}; return { base: o.base === true, turn: o.turn === true, force: o.force === true, drive: o.drive === true, check: typeof o.check === 'string' ? o.check : '' }; };
// Where every step stands. `s`: saved (see kept), id (of BASES), most and nm (N·m), on (forces can be sent), helper (through the helper), sure (the way it pushes was checked), span (degrees), sets (the game itself sets
// how far the wheel turns), and what the pedals are put on: gas, brake, clutch.
export function progress(s) {
  const { saved } = s, out = {
    base: [saved.base, `${s.most} N·m${simpro(s.id) ? ', set in SimPro' : ''}`], connect: [!!s.on && !!s.sure, s.helper ? 'Helper found your wheel' : 'Connected'], turn: [saved.turn || !!s.sets, `${s.span}°, matched`],
    pedals: [!!s.gas && !!s.brake, s.clutch ? 'Gas, brake and clutch' : 'Gas and brake'], force: [saved.force, `${s.nm} N·m`],
  };
  const left = Object.keys(out).filter(k => !out[k][0]); out.drive = [saved.drive && !left.length, 'Ready']; return { steps: STEPS.map(([id, name]) => ({ id, name, done: out[id][0], note: out[id][1] })), left, next: left[0] ?? 'drive' };
}

// Three strengths to begin with. A base that can do less gets the same three, smaller.
export function levels(most) {
  const k = Math.min(1, most / 15); return [['Light', 5, 'Easy on the arms, for long drives'], ['Normal', 8, 'Like a sporty road car'], ['Strong', 12, 'Like a race car. Hold on']].map(([name, nm, note]) => ({ name, note, nm: Math.max(.5, k < 1 ? half(nm * k) : nm) })).filter((l, i, all) => !i || l.nm > all[i - 1].nm);
}

// What became of the steering when it was put somewhere else: 'same', 'turned' (the same axis, but counted the other way round) or 'other'.
export function steering(was, is) {
  if (!was && !is) return 'same'; if (!was || !is || was.dev !== is.dev || was.kind !== is.kind || was.i !== is.i) return 'other'; const way = b => Math.sign(b.full - (b.rest || 0)); return way(was) === way(is) ? 'same' : 'turned';
}

// The buttons page: what belongs together stands together.
export const SORTS = [['Steering and pedals', ['steer', 'throttle', 'brake', 'clutch', 'handbrake']], ['Gears', ['up', 'down', 'gearbox', 'gear1', 'gear2', 'gear3', 'gear4', 'gear5', 'gear6', 'gear7', 'gearR']], ['Driving', ['camera', 'back', 'glance', 'reset', 'map', 'wipers', 'window', 'menu']], ['Lights in the cabin', ['dome', 'mapLight', 'leds', 'ledColor', 'ledBright', 'stars', 'hazard', 'lookUp']], ['Music and friends', ['music', 'track', 'trackBack', 'mute', 'radio', 'near']], ['In the menu', ['ok', 'cancel']]];

// Hands are never exact: a rotation close to one that people really set is that one.
const USUAL = [270, 360, 450, 540, 720, 900, 1080, 1440, 1800, 2160, 2520]; export const usual = q => q === null ? null : USUAL.find(u => Math.abs(q - u) <= u * .035) ?? q;
// The rotation the player showed (`q` degrees, not yet rounded to a usual one) next to the one the game has (`span`): { span } if they are the same, or else { ask }, what to ask about, the likeliest first. Nothing
// is changed without asking, and a number hardly any wheel is set to is only ever the second choice: far more often the wheel was not quite on its side.
export function settle(q, span) {
  if (Math.abs(q - span) <= span * .035) return { span }; const u = usual(q); if (USUAL.includes(u)) return u === span ? { span } : { ask: [u] };
  const near = USUAL.reduce((a, b) => Math.abs(Math.log(b / q)) < Math.abs(Math.log(a / q)) ? b : a); return { ask: [Math.abs(q / span - 1) < .15 ? span : near, q] };
}
// What to say while the wheel is turned to the quarter.
export function hint(angle) {
  const a = Math.round(angle), off = a - 90; if (a <= -25) return { text: 'The other way, to the right', way: true }; if (Math.abs(off) <= 1) return { text: 'That is it. Hold it there', good: true }; return { text: Math.abs(off) + (off < 0 ? '° to go' : '° too far') };
}

// One moment in which the game moves the wheel. First a wait, with no force at all, so that hands can be where they should be. Then
//   check: small pushes to either side with the hands off, which tell which way the wheel pushes and how late (see Guard in wheel.js), or
//   nudge: the same for wheels too weak to answer to those; the page has Force.test do it, or
//   feel: the wheel pulls back to the middle, harder the further it is turned, up to the strength the player chose. It comes up from nothing.
// `result` is null while it goes on, then sure, unsure, done (time was up), away (it was pushed away from the middle and the force was cut), fast (cut too, but it looks like a quick hand), or whatever stop() was told.
export const WAIT = 3, RISE = 2, LAST = 30, WIDE = 60; // seconds before, seconds to full strength, seconds in all, and the degrees at which the pull is at its hardest
const LOOK = .05, KICK = 4000, QUICK = 280, SOON = 220, WHIRL = 600; // over how many seconds it is judged how a wheel speeds up; degrees a second gained each second that only a motor gives; the speeds outwards that count as quick, while the pull still comes up and later; and the speed at which it stops whatever the reason
// Speed and gain in speed at the last of these moments, [seconds, degrees], by the curve that fits them best.
function curve(list) {
  const [end] = list.at(-1), n = list.length; let a = 0, b = 0, c = 0, d = 0, p = 0, q = 0, w = 0; for (const [t, y] of list) { const x = t - end, z = y - list[0][1]; a += x; b += x * x; c += x ** 3; d += x ** 4; p += z; q += z * x; w += z * x * x; }
  const m = a / n, k = b / n, xx = b - a * m, xz = c - a * k, zz = d - b * k, xy = q - a * p / n, zy = w - b * p / n, det = xx * zz - xz * xz; if (!(det > 1e-12)) return [0, 0]; return [(xy * zz - zy * xz) / det, 2 * (zy * xx - xy * xz) / det];
}
export class Motion {
  constructor(kind, { guard, most = 15, nm = 8, turned = () => {} } = {}) { Object.assign(this, { kind, guard, most, want: nm, turned }); this.left = WAIT; this.phase = 'wait'; this.result = null; this.level = 0; this.now = nm; this.t = 0; this.still = 0; this.past = []; this.held = 0; this.bank = 0; this.pull = 0; }
  stop(why = 'stopped') { this.phase = 'over'; this.result ??= why; this.level = this.pull = 0; }
  // `gap` is how long it really was since the last call, `dt` the same but never long. Gives { force } (a part of the most the wheel can do) or { pulls, pull } (N·m, one for each step of `step` seconds).
  tick(dt, gap, angle, speed, pushed = 0, step = 1 / 240) {
    if (this.phase === 'over') return { force: 0 };
    if (this.phase === 'wait') { if ((this.left -= gap) > 0) return { force: 0 }; this.phase = 'still'; this.left = 0; }
    if (this.phase === 'still') { // nothing begins while the wheel is still being turned, and the pull to the middle only near the middle
      const ready = this.kind === 'feel' ? Math.abs(angle) < WIDE / 2 && Math.abs(speed) < 60 : Math.abs(speed) < 30; this.still = ready ? this.still + gap : 0; this.held += gap; if (this.still < .25) { if (this.held > 20) this.stop('unsure'); return { force: 0 }; }
      this.phase = 'run'; if (this.kind === 'check') this.guard.fresh(); return { force: 0, begin: true };
    }
    if (this.kind === 'nudge') return {};
    if (this.kind === 'check') { const f = this.guard.update(dt, speed, this.most, this.turned, gap, pushed, angle); if (!this.guard.left) this.stop(this.guard.sure ? 'sure' : 'unsure'); return { force: this.phase === 'over' ? 0 : f ?? 0 }; }
    // The pull to the middle. A wheel pushed the wrong way does not just turn away from the middle, it speeds up all the while, the harder the more the game means to hold it back; a hand gets to its speed and
    // keeps it. So it is the speeding up that counts, never the speed of a brisk turn alone, and all force goes at once.
    this.t += gap; const out = angle * speed > 0; if (gap > .15) this.past = []; if (this.runs(angle)) return { force: 0 };
    if (gap > .15) this.level = 0; const end = this.t > LAST; this.level = clamp(this.level + (end ? -dt / .6 : dt / RISE)); if (end && !this.level) { this.stop('done'); return { force: 0 }; }
    this.now = this.want < this.now ? this.want : Math.min(this.want, this.now + dt * 4); // a slider moved up while holding on makes it heavier bit by bit
    const back = out ? 1 : 1 - clamp((Math.abs(speed) - 80) / 140, 0, .95); this.pull = -this.now * this.level * clamp(angle / WIDE, -1, 1) * back; // let go, the wheel swings back gently
    this.bank += gap; const pulls = []; while (this.bank >= step && pulls.length < 40) { pulls.push(this.pull); this.bank -= step; } if (pulls.length === 40) this.bank = 0; return { pulls, pull: this.pull };
  }
  // Looks whether the wheel runs away from the middle, and stops if it does. Its speed is worked out from where it was over the last moment, all of it together (a curve drawn through every angle): news of the wheel
  // comes unevenly on a busy computer, and from one piece of news to the next a calm wheel can look like a wild one. Right around a hitch only the way it went in all that time counts.
  runs(angle) {
    const { past, t } = this, held = Math.abs(this.pull), motor = held * 1146, out = Math.sign(angle); past.push([t, angle]); while (past.length > 2 && past[1][0] <= t - LOOK) past.shift(); if (t - past[0][0] < LOOK * .9 || past.length < 5) return false; // `motor`: what a rim of ordinary weight gains by that force each second, 1 N·m on .05 kg m²
    const rough = past.some(([at], i) => i && at - past[i - 1][0] > .018), [speed, gain] = rough ? [(angle - past[0][1]) / (t - past[0][0]), 0] : curve(past), fast = speed * out, more = gain * out; // outwards is positive
    if (Math.abs(angle) > 10 && (fast > (rough ? 350 : WHIRL) || more > KICK && more < motor * 2.5 && fast > 120 && held > 1.2 || more > 300 && fast > (t < RISE + 1 ? SOON : QUICK))) this.stop(more > motor * .3 && held > .4 ? 'away' : 'fast'); return this.phase === 'over';
  }
  // What the rim needs to know (see Rim.update).
  hold(get, jank = 0) { return { limit: Math.min(this.now, this.most), damp: Math.max(.15, get('wheelDamp')), rub: get('wheelRub'), smooth: get('wheelSmooth'), low: 0, spring: 0, lock: 0, end: 0, v: 6, stiff: this.now * this.level / (WIDE * Math.PI / 180), jank }; }
}
