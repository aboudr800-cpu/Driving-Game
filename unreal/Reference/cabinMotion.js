// How the lights inside a car come on, go out, breathe and follow the music, and how its hazard lights flash: plain numbers and nothing else, so that they can be tested, and written again elsewhere.
const smooth = (a, b, x) => { x = Math.min(1, Math.max(0, (x - a) / (b - a))); return x * x * (3 - 2 * x); };
// Seconds for each light to come up and to go out: a dome light glows on and dies away slowly, a map light snaps.
export const FADES = { dome: [.35, .9], mapL: [.15, .15], mapR: [.15, .15], ambient: [.5, .5], stars: [1.2, .8], key: [.08, .16] };
export const fade = (k, now, want, dt) => { const [up, down] = FADES[k]; return want > now ? Math.min(want, now + dt / up) : Math.max(want, now - dt / down); };

// Ambient modes. `t` in seconds, `n` the strip's number from the feet up, `beat` 0 to 1: how bright the strip is and how far round the circle of colours it has moved.
export const BREATH = 5.2, ROUND = 40;
export function mode(kind, t, n = 0, beat = 0) {
  if (kind === 'breathe') return { level: .45 + .55 * (.5 - .5 * Math.cos(t / BREATH * Math.PI * 2)) ** 1.3, hue: 0 };
  if (kind === 'flow') return { level: 1, hue: ((t / ROUND + n / 14) % 1 + 1) % 1 };
  if (kind === 'music') return { level: .55 + .45 * beat, hue: Math.max(0, beat - .6) / .4 * 24 / 360 };
  return { level: 1, hue: 0 };
}
// The beat, from how strong the bass is at this moment: up within 50 ms, down within half a second, measured against the loudest of the last few seconds so that quiet songs count too.
// Never more than three pulses a second, and mode() never lets the light go below .55, so it is no strobe. `s` is kept from one call to the next.
export function follow(s, bass, dt) {
  s.most = Math.max(bass, (s.most ?? 0) * Math.exp(-dt / 6), .02); s.mean = (s.mean ?? bass) + (bass - (s.mean ?? bass)) * (1 - Math.exp(-dt / .9)); s.since = (s.since ?? 9) + dt;
  const hit = Math.min(1, Math.max(0, (bass - s.mean * .85) / Math.max(.02, s.most - s.mean * .85))), now = s.beat ?? 0; if (hit > now + .15 && s.since > 1 / 3) { s.since = 0; s.aim = hit; }
  s.beat = s.since < .05 ? now + ((s.aim ?? 0) - now) * Math.min(1, dt / Math.max(.004, .05 - s.since)) : now * Math.exp(-dt / .2); return s.beat;
}
// A video that a page may not listen to: a calm pulse of 96 a minute in place of the beat.
export const calm = t => { const x = t * 96 / 60 % 1; return .7 * smooth(0, .08, x) * Math.exp(-Math.max(0, x - .08) * 3.2); };

// Hazard lights, as fast as the traffic's turn signals: on for half of the time, with the soft rise and fall of a bulb. `t` in seconds.
export const FLASH = 1.45;
export const flash = t => { const x = (t * FLASH % 1 + 1) % 1, s = x / FLASH, half = .5 / FLASH; return x < .5 ? smooth(0, .06, s) : 1 - smooth(0, .12, s - half); };
export const relay = t => Math.floor(t * FLASH * 2); // each new number is a click of the relay

// Above walking pace the lamps go down so that they do not light up the windscreen, and come back at a stop: from 1 to .45 within three seconds.
export const hush = (now, speed, dt) => { const want = Math.abs(speed) > 2.2 ? .45 : 1; return now + Math.sign(want - now) * Math.min(Math.abs(want - now), dt * .55 / 3); };
// Getting in after dark: the feet and doors come up first, then the dash, with a little of the dome light, and all of it settles to what is switched on. `t` seconds after getting in; null once it is over.
export function welcome(t) { if (!(t >= 0 && t < 4.6)) return null; return { low: smooth(0, .5, t), high: smooth(.3, .9, t), dome: .6 * smooth(.1, .6, t) * (1 - smooth(2.1, 4.6, t)) }; }
// How a button moves under a finger: in within 45 ms, out within 90. `t` seconds since it was pressed, `up` since it was let go, or null while it is held; a quick tap still goes all the way in.
export const push = (t, up) => Math.min(smooth(0, .045, t), up === null ? 1 : 1 - smooth(0, .09, Math.min(up, t - .06)));
// The symbols are lit from behind once the lamps outside are on.
export const backlight = dark => .55 * smooth(.15, .5, dark);
// Red, green and blue (0 to 1, linear) moved round the circle of colours by `by`, 0 to 1. A colour close to white has no hue to move, so flowing starts from a full one.
export function turned([r, g, b], by, full = false) {
  if (!by && !full) return [r, g, b]; const top = Math.max(r, g, b), low = Math.min(r, g, b), d = top - low; let h = d < 1e-6 ? 0 : top === r ? ((g - b) / d + 6) % 6 : top === g ? (b - r) / d + 2 : (r - g) / d + 4, s = top ? d / top : 0; if (full) s = Math.max(s, .92); h = (h / 6 + by) % 1 * 6;
  const f = n => { const k = (n + h) % 6; return top * (1 - s * Math.max(0, Math.min(k, 4 - k, 1))); }; return [f(5), f(3), f(1)];
}
