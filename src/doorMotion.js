// How a car's doors move, as plain numbers: no three.js in here, so that tests, friends' cars and the Unreal version can use the same. A door is where it is between shut (0) and wide open (1), how fast it moves, and what is
// wanted of it. Its line of hinges can stand any way, so doors that swing up are the same thing with another line, and may slide along a little as they turn. Where the lines are is in doors/list.json.
export const SIDES = ['L', 'R'], SLOW = .6, AWAY = 1.2; // m/s: up to here a door opens at all, and from here on an open one shuts by itself
export const packDoors = d => (d?.L ? 1 : 0) | (d?.R ? 2 : 0), openDoors = n => ({ L: !!(Number.isInteger(n) && n & 1), R: !!(Number.isInteger(n) && n & 2) });
export const shut = () => ({ at: 0, v: 0, want: 0, t: 9 });
export const ask = (s, want) => +want === s.want ? s : { ...s, want: +want, t: 0 };

const POP = .013, SEAL = .035, CLAW = .012, H = 1 / 240, clamp = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x)), soft = x => { x = clamp(x); return x * x * (3 - 2 * x); };
// The next state after `dt` seconds. `heard`: what there was to hear meanwhile: 'latch' as the handle lets go, 'swing' as it starts to turn, 'stop' as the strap catches it, 'thud' as it falls into the lock. `time`: how much longer a
// heavier door takes, or one that is lifted.
export function moved(s, dt, time = 1) {
  let { at, v, want, t } = s; const heard = [], n = Math.max(1, Math.ceil(dt / time / H - 1e-6)), h = dt / time / n; if (at === want && v === 0 && (want === 0 || t > 1)) return { at, v, want, t: t + dt, heard };
  for (let i = 0; i < n; i++) {
    const was = t; t += h; const crossed = x => was <= x && t > x, before = at;
    if (want) {
      if (at < POP && was === 0) heard.push('latch');
      if (at < POP) { if (t > .1) { v = POP / .07; at = Math.min(POP, at + v * h); } else v = 0; if (at === POP) { v = .1; heard.push('swing'); } continue; } // the hand pulls the handle, and the seals push the door out by a finger's breadth
      const left = 1 - at; if (left > .1) v += (.98 * soft(.18 + (t - .1) / .5) * Math.min(1, .16 + (left / .3) ** .8) - v) * (1 - Math.exp(-h * 8)); else v += (left * 90 - v * 12.5) * h; // it weighs something, and the strap brakes it well before the end
      at += v * h; if (before < .985 && at >= .985) heard.push('stop'); if (Math.abs(1 - at) < 2e-4 && Math.abs(v) < .004) { at = 1; v = 0; }
    } else if (at > 0) {
      if (at > CLAW) { const air = at < .16 ? .55 + .45 * at / .16 : 1, seal = at < SEAL ? .72 : 1; v += (-1.32 * soft(.12 + t / .42) * air * seal - v) * (1 - Math.exp(-h * 9)); if (v > 0 && at > 1.01) v = 0; at += v * h; if (at <= CLAW) { heard.push('thud'); v = -.16; } } // the air in the cabin has to get out: the last bit goes slower
      else { v = -.16; at = Math.max(0, at + v * h); if (at === 0) v = 0; } // and the lock pulls it home
    } else v = 0;
  }
  return { at, v, want, t, heard };
}

const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], unit = a => { const l = Math.hypot(...a) || 1; return a.map(x => x / l); }, cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
export function turned(p, axis, angle) { const c = Math.cos(angle), s = Math.sin(angle), k = dot(axis, p) * (1 - c), x = cross(axis, p); return p.map((v, i) => v * c + x[i] * s + axis[i] * k); }
// How a door of list.json stands at `at`: what it turns about, by how much, and how far it has slid.
export const pose = (q, at) => ({ axis: unit(q.axis), angle: q.open * Math.PI / 180 * at, slide: (q.slide ?? [0, 0, 0]).map(x => x * at) });
// Where a spot of the shut door, in the car's own coordinates, has gone; `n` for a direction instead of a spot.
export function carried(q, at, p, n = false) { const { axis, angle, slide } = pose(q, at); return n ? turned(p, axis, angle) : turned(p.map((v, i) => v - q.hinge[i]), axis, angle).map((v, i) => v + q.hinge[i] + slide[i]); }
// The check strap turns on its pin at the pillar so that it always points at the hole in the door it runs through. Its angle about its own axis.
export function strapAngle(q, at) { const { pin, hole, axis } = q.strap, a = unit(axis), flat = v => v.map((x, i) => x - a[i] * dot(v, a)), u = flat(hole.map((x, i) => x - pin[i])), w = flat(carried(q, at, hole).map((x, i) => x - pin[i])); return Math.atan2(dot(cross(u, w), a), dot(u, w)); }
