// The canyon answering back: where the rock faces around the car are, and how each one returns the sound.
export const RAYS = 12, AIR = 343, FAR = 420; // directions looked in, speed of sound, the furthest wall worth hearing

// Looks from (x, y, z) in one direction along the ground until it meets a slope that stands above the ear.
// Returns how far off it is and how well it reflects, 0 to 1: tall and steep is best, a gentle hill gives next to nothing.
export function wall(world, x, y, z, angle) {
  const dx = Math.sin(angle), dz = -Math.cos(angle), at = d => world.terrain(x + dx * d, z + dz * d); let was = 5;
  for (let d = 5; d < FAR; d += Math.max(3, d * .09)) {
    if (at(d) > y + 1.2) { let a = was, b = d; for (let i = 0; i < 4; i++) { const m = (a + b) / 2; if (at(m) > y + 1.2) b = m; else a = m; }
      const run = 6 + b * .12, up = at(b + run) - y - 1.2, steep = Math.max(0, Math.min(1, (up / run - .35) / 1.1)), tall = Math.min(1, Math.max(0, at(b + run * 2.5) - y) / (6 + b * .22)); return { far: b, back: steep * tall }; }
    was = d;
  }
  return { far: FAR, back: 0 };
}

// Keeps looking around the car, a few directions each frame.
export class Ears {
  constructor(world) { this.world = world; this.next = 0; this.walls = Array.from({ length: RAYS }, (_, i) => ({ angle: i / RAYS * Math.PI * 2, far: FAR, back: 0 })); }
  look(pos, count = 2) { for (let k = 0; k < count; k++) { const w = this.walls[this.next]; this.next = (this.next + 5) % RAYS; Object.assign(w, wall(this.world, pos.x, pos.y, pos.z, w.angle)); } return this.walls; }
}
// How a wall sounds: delay in seconds, loudness, and how much of the brightness is left. An echo that comes back within about a tenth of a second is not
// heard as one: it only thickens and dulls the engine. So the nearest walls answer softly, and every answer waits a moment longer than the plain distance.
export const answer = w => ({ delay: .12 + 2 * w.far / AIR, level: .36 * w.back * Math.min(1, w.far / 28) / (1 + w.far / 110), tone: 9500 / (1 + w.far / 260) });
// The few walls that are heard: the strongest, and no two that answer at almost the same moment, which would blur into one another.
export const VOICES = 3, GAP = .06;
export function pick(walls) {
  const out = []; for (const [i, a] of walls.map((w, i) => [i, answer(w)]).sort((p, q) => q[1].level - p[1].level)) if (out.length < VOICES && a.level > .02 && out.every(j => Math.abs(answer(walls[j]).delay - a.delay) > GAP)) out.push(i); return out;
}

// The sound side: one delay for each direction, panned to where its wall is, each with a fainter second bounce, and a thin tail as it wanders on between the hills.
export class Valley {
  constructor(ctx, to) {
    const c = this.ctx = ctx; this.in = c.createGain(); this.out = c.createGain(); this.out.gain.value = 0; this.out.connect(to);
    const thin = c.createBiquadFilter(); thin.type = 'highpass'; thin.frequency.value = 320; this.in.connect(thin); // the low end stays with the car, so the echo never clouds it
    this.taps = Array.from({ length: RAYS }, () => { const delay = c.createDelay(3), low = c.createBiquadFilter(), gain = c.createGain(), pan = c.createStereoPanner(), again = c.createGain(); low.type = 'lowpass'; low.frequency.value = 8000; gain.gain.value = 0; again.gain.value = .3; thin.connect(delay).connect(low).connect(gain).connect(pan).connect(this.out); low.connect(again).connect(delay); return { delay, low, gain, pan, at: 0, wait: 0 }; });
    const n = Math.floor(c.sampleRate * 2.4), ir = c.createBuffer(2, n, c.sampleRate); for (let ch = 0; ch < 2; ch++) { const h = ir.getChannelData(ch); let soft = 0; for (let i = 0; i < n; i++) { const t = i / c.sampleRate, k = Math.min(.8, .2 + t * .3); soft += (Math.random() * 2 - 1 - soft) * (1 - k); h[i] = soft * Math.exp(-t * 2.4) * Math.min(1, Math.max(0, t - .22) * 5); } }
    const tail = c.createConvolver(); tail.buffer = ir; this.tail = c.createGain(); this.tail.gain.value = 0; thin.connect(this.tail).connect(tail).connect(this.out);
  }
  // `right` is the listener's right in the world; `open` how much of it gets through, 0 in a tunnel.
  update(walls, right, dt, open) {
    const t = this.ctx.currentTime, set = (p, v, k) => p.setTargetAtTime(v, t, k); set(this.out.gain, open, .1); let all = 0; this.heard = new Set((this.wait = (this.wait ?? 0) - dt) > 0 && this.heard ? this.heard : (this.wait = .5, pick(walls)));
    walls.forEach((w, i) => {
      const tap = this.taps[i], a = answer(w); all += w.back * Math.min(1, w.far / 40); tap.wait -= dt;
      // A wall that slides by moves its echo gently; a different wall is faded in at its own distance, never swept to it.
      if (tap.wait <= 0) { if (tap.swap) { tap.delay.delayTime.setValueAtTime(a.delay, t); tap.at = a.delay; tap.swap = false; } else if (Math.abs(a.delay - tap.at) > .035) { tap.swap = true; tap.wait = .16; } else if (a.level > .001) { set(tap.delay.delayTime, a.delay, .3); tap.at = a.delay; } }
      set(tap.gain.gain, tap.swap || !this.heard.has(i) ? 0 : a.level, tap.swap ? .035 : .12); set(tap.low.frequency, a.tone, .2); set(tap.pan.pan, Math.max(-.9, Math.min(.9, (Math.sin(w.angle) * right.x - Math.cos(w.angle) * right.z) * .9)), .1);
    });
    set(this.tail.gain, Math.min(1, all / RAYS) * .09, .4);
  }
}
