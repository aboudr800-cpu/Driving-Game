const clamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));

// Unburnt fuel popping in a hot exhaust, after pulling hard. It goes off in a burst when the gas is let go and on every
// change down, then crackles on while the car slows, fading out over `e.long` seconds (the player's choice; 4 unless told).
// A race exhaust makes it louder and more frequent, and so does `e.hard`, how aggressive the player likes it: 0 silent, 1 normal, 2 wild.
export function overrun(e, car, r, v, t) {
  const step = 1 / 120, pedal = car.pedal ?? car.throttle, off = pedal < .06, race = e.spec.sound.pops, long = e.long ?? 4, hard = e.hard ?? 1, pop = level => e.pop(t + e.random() * step, clamp(level * (.5 + .5 * hard), 0, 1.15)), gap = 1 / (.4 + .6 * hard);
  // A race exhaust also cracks on a change up under power, as the spark is cut for an instant.
  const shifting = (car.shift ?? 0) > 0; if (shifting && !e.lastShift && race === 1 && hard > 0 && pedal > .6 && r > .5 && !(car.blip > .5) && e.random() < .25 + .5 * hard) pop(.45 + .4 * e.random()); e.lastShift = shifting;
  const slowing = clamp((e.lastV ?? v) - v, 0, .5) / step; e.lastV = v;
  e.slow += (slowing - e.slow) * .06; // m/s2, smoothed over about 0.15 s
  if (pedal > .5 && r > .35) e.heat = Math.min(1, e.heat + step * 1.3); else e.heat = Math.max(0, e.heat - step * (off ? .68 / long : .1)); e.since = off ? (e.since ?? 0) + step : 0;
  const lifted = off && e.press > .45; e.press = off ? 0 : Math.max(pedal, (e.press ?? 0) - step * 3);
  const shiftedDown = (car.blip ?? 0) > .9 && !(e.lastBlip > .9); e.lastBlip = car.blip ?? 0;
  if (!off || r < (long > 5 ? .2 : .26) || e.heat < .04 || e.since > long || hard <= 0) { e.wait = .07 + e.random() * .06; e.burst = 0; return; }
  if (lifted && r > .4) { e.burst = Math.round((1 + e.random() * 3 * r) * (.4 + .6 * race) * clamp(.6 + long / 10, .6, 1.8) * hard); e.wait = .05 + e.random() * .06; }
  if (shiftedDown) { e.burst = Math.max(e.burst, 1 + Math.floor(e.random() * 2.6 * race * hard)); e.wait = Math.min(e.wait, .02); e.since = Math.min(e.since, long * .4); }
  if ((e.wait -= step) > 0) return; const big = e.random();
  if (e.burst > 0) { e.burst--; pop((.5 + .5 * big) * (.55 + .45 * e.heat) * (.35 + .65 * race)); e.wait = (.035 + e.random() * .08) * Math.sqrt(gap); return; }
  const force = Math.sqrt(1 - e.since / long) * e.heat * clamp(.06 + e.slow / 6) * clamp((r - .2) * 1.7) * race * (.5 + .5 * hard);
  pop((.22 + .78 * big ** 2.2) * (.25 + .75 * force) * (.4 + .6 * race));
  // Pops come in loose clusters with gaps between them, like a real overrun.
  e.wait = e.random() < .2 + .6 * force ? .035 + e.random() * .075 : (.12 + e.random() * .3) / (.15 + 1.6 * force) * gap;
}
