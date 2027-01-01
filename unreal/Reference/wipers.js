// The windscreen wipers and how wet the glass is. Only numbers here; cabin.js draws them.
export const WIPERS = [['auto', 'Automatic'], ['off', 'Off'], ['slow', 'Slow'], ['fast', 'Fast']];
const clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));

export class Wipers {
  // drops: a clock that only runs while something falls on the glass, so drops can be dated. start, last, ended: its value when this sweep and the one before began, and when that one ended.
  constructor() { Object.assign(this, { mode: 'auto', water: 0, snow: 0, drops: 100, at: 0, length: 1.25, moving: false, wait: 0, need: 0, start: -1e6, last: -1e6, ended: -1e6, strokes: 0 }); }

  // falling: 0 to 1, how hard it rains or snows on the car right now; speed in m/s.
  update(dt, falling, snowing, speed) {
    this.drops += dt * (.35 * falling + .5 * falling * falling); this.water = clamp(this.water + (falling > .02 ? falling * dt / 5 : -dt * (1 + speed / 15) / 30)); this.snow += ((snowing ? 1 : 0) - this.snow) * (1 - Math.exp(-dt));
    this.need += ((falling > .03 ? 1 : 0) - this.need) * (1 - Math.exp(-dt / 1.2)); const auto = this.mode === 'auto', on = this.mode === 'off' ? false : auto ? this.need > .35 : true;
    if (!this.moving) {
      this.wait -= dt; if (!on || this.wait > 0) return; this.moving = true; this.at = 0; this.last = this.start; this.start = this.drops; this.strokes++;
      this.length = this.mode === 'fast' || auto && falling > .8 && !snowing ? .95 : 1.3; return;
    }
    const half = this.at < this.length / 2; this.at += dt; if (half && this.at >= this.length / 2) this.strokes++;
    if (this.at >= this.length) { this.moving = false; this.at = 0; this.ended = this.drops; this.wait = this.mode === 'slow' ? 2 : auto ? snowing ? 1.6 : clamp(.75 - falling) * 2 : 0; }
  }
  // 0 parked, 1 at the far end.
  get reach() { return this.moving ? (1 - Math.cos(this.at / this.length * Math.PI * 2)) / 2 : 0; }

  // The drop clock when the blade last passed a place that lies the share `a` along the sweep. The glass shader does the same sum.
  wiped(a) {
    const up = Math.acos(1 - 2 * a) / (2 * Math.PI), down = 1 - up; if (!this.moving) return this.start + (this.ended - this.start) * down;
    const k = this.at / this.length, now = t => this.start + (this.drops - this.start) * t / Math.max(k, 1e-6); return k > down ? now(down) : k > up ? now(up) : this.last + (this.ended - this.last) * down;
  }
}
