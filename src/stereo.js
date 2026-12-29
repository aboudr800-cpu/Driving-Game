// The stereo of somebody else's car, heard from the street or from another car: one place in the world and not a pair of headphones.
// Both channels become one; bass comes through the metal and makes the trunk boom, the rest only gets out through the windows; the sound needs its time to arrive, which bends its pitch as the car goes by;
// each ear hears it as a head would; and the road and whatever stands around hand a little of it back. What cannot come through here is YouTube: its player keeps its sound to itself.
const clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x)); export const SOUND = 343; // metres a second

// What gets out of a car `d` metres away. `open`: its windows, 0 shut to 1. `side`: 1 seen from the side, where the windows are, 0 from right in front or behind.
export function leak(d, open, side) { return { metal: 1, glass: (.07 + .93 * open) * (.45 + .55 * side), door: 260 + 260 * open, top: 1500 + 6500 * open, air: Math.max(700, 15000 * Math.exp(-d / 45)), around: .10 + .38 * clamp(d / 60) }; }
// Where it is for the listener: metres to the right and ahead, from `x`, `z` in the world and the way the right ear points.
export const place = (x, z, right) => ({ right: x * right.x + z * right.z, ahead: x * right.z - z * right.x });

export class CarStereo {
  // `to`: what is out on the road, so that one's own shut windows muffle it as they do everything else there. `echo`: the tunnel's.
  constructor(c, to, echo) {
    const eq = (type, f, q, g) => { const b = c.createBiquadFilter(); b.type = type; b.frequency.value = f; if (q) b.Q.value = q; if (g) b.gain.value = g; return b; }, gain = v => { const g = c.createGain(); g.gain.value = v; return g; };
    this.ctx = c; this.f = this.in = gain(1); this.in.channelCount = 1; this.in.channelCountMode = 'explicit'; const floor = eq('highpass', 42, .7), boom = eq('peaking', 88, 1.3, 7), box = eq('peaking', 420, 1.1, -3.5); this.in.connect(floor).connect(boom).connect(box);
    this.door = eq('lowpass', 260, .6); this.metal = gain(1); this.low = eq('highpass', 230, .5); this.top = eq('lowpass', 1500, .5); this.ring = eq('peaking', 1150, 1.4, 4); this.glass = gain(.05); box.connect(this.door).connect(this.metal); box.connect(this.low).connect(this.ring).connect(this.top).connect(this.glass);
    this.lag = c.createDelay(1); this.air = eq('lowpass', 9000, .4); this.g = gain(0); this.metal.connect(this.lag); this.glass.connect(this.lag); this.lag.connect(this.air).connect(this.g);
    this.pan = c.createPanner(); this.pan.panningModel = 'HRTF'; this.pan.rolloffFactor = 0; this.pan.refDistance = 1; this.out = gain(1); this.g.connect(this.pan).connect(this.out); this.out.connect(to); if (echo) this.out.connect(echo);
    // Handed back by the road, the car beside it and what stands around: later, duller, and from other sides than the car itself.
    this.around = gain(.2); const dull = eq('lowpass', 2100, .4); this.g.connect(this.around).connect(dull); for (const [ms, a, side] of [[9, .5, .35], [17, .42, -.7], [29, .34, .8], [43, .27, -.45], [61, .2, .6]]) { const t = c.createDelay(.1), g = gain(a), p = c.createStereoPanner(); t.delayTime.value = ms / 1000; p.pan.value = side; dull.connect(t).connect(g).connect(p).connect(this.out); }
  }
  // Once a picture. `at`: from place(); `loud`: how loud altogether.
  set({ right, ahead }, d, open, side, loud) {
    const t = this.ctx.currentTime, v = leak(d, open, side), to = (p, x, k = .05) => p.setTargetAtTime(x, t, k), l = Math.max(1, Math.hypot(right, ahead)); to(this.g.gain, loud); to(this.glass.gain, v.glass); to(this.door.frequency, v.door); to(this.top.frequency, v.top); to(this.air.frequency, v.air); to(this.around.gain, v.around);
    // Within arm's length there is no direction any more; the picture moves in steps, so the way there is smoothed.
    const near = Math.hypot(right, ahead) < 1 ? Math.hypot(right, ahead) : 1; to(this.pan.positionX, right / l * near); to(this.pan.positionY, -.12); to(this.pan.positionZ, -ahead / l * near - (1 - near) * .5);
    const late = Math.min(.95, d / SOUND); if (this.was === undefined || Math.abs(late - this.was) > .06) this.lag.delayTime.setValueAtTime(late, t); else to(this.lag.delayTime, late, .06); this.was = late;
  }
  disconnect() { this.out.disconnect(); this.lag.disconnect(); this.in.disconnect(); }
}
