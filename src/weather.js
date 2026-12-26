// The clock, the sun's path and the weather. No drawing here, only numbers, so it can be tested and later sent to friends.
const mix = (a, b, t) => a + (b - a) * t, clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x)), smooth = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };

// cloud: share of blue sky covered. gloom: how solid the grey above is. fog: density. rain, snow: how hard it falls. wind in m/s.
export const KINDS = {
  clear: { cloud: .34, gloom: 0, fog: .000105, rain: 0, snow: 0, wind: 2 },
  cloudy: { cloud: .8, gloom: .82, fog: .0002, rain: 0, snow: 0, wind: 4 },
  fog: { cloud: .7, gloom: .9, fog: .011, rain: 0, snow: 0, wind: 1 },
  rain: { cloud: .9, gloom: .95, fog: .0009, rain: .6, snow: 0, wind: 5 },
  storm: { cloud: 1, gloom: 1, fog: .0016, rain: 1, snow: 0, wind: 11 },
  snow: { cloud: .9, gloom: .93, fog: .0021, rain: 0, snow: 1, wind: 3 },
};
export const WEATHERS = [['auto', 'Changing'], ['clear', 'Clear'], ['cloudy', 'Cloudy'], ['fog', 'Fog'], ['rain', 'Rain'], ['storm', 'Thunderstorm'], ['snow', 'Snow']];
// What tends to follow what, so rain comes from clouds and not out of a blue sky.
const NEXT = { clear: ['clear', 'cloudy', 'cloudy', 'fog'], cloudy: ['clear', 'clear', 'rain', 'rain', 'snow'], fog: ['clear', 'cloudy'], rain: ['cloudy', 'cloudy', 'storm'], storm: ['rain', 'cloudy'], snow: ['cloudy', 'cloudy', 'snow'] };

const LAT = 36 * Math.PI / 180, DEC = 10 * Math.PI / 180;
// Which way the sun is: east is +x and south, where the sea is, is +z.
export function sunAt(hour, out = {}) {
  const h = (hour - 12) * Math.PI / 12, c = Math.cos(DEC); out.x = -c * Math.sin(h); out.y = Math.sin(LAT) * Math.sin(DEC) + Math.cos(LAT) * c * Math.cos(h); out.z = -(Math.cos(LAT) * Math.sin(DEC) - Math.sin(LAT) * c * Math.cos(h)); return out;
}
export const clock = hour => { const m = Math.floor(((hour % 24) + 24) % 24 * 60 + 1e-6), h = Math.floor(m / 60); return `${h % 12 || 12}:${String(m % 60).padStart(2, '0')} ${h < 12 ? 'AM' : 'PM'}`; };

export class Weather {
  constructor(random = Math.random) { Object.assign(this, { random, hour: 15, minutes: 0, choice: 'clear', kind: 'clear', left: 240, now: { ...KINDS.clear }, wet: 0, white: 0, flash: 0, next: 6, strikes: [], time: 0 }); }

  // Pick a kind of weather, or 'auto' to let it change by itself. `at once` skips the slow build-up.
  choose(kind, atOnce) {
    this.choice = kind in KINDS ? kind : 'auto'; if (kind in KINDS) this.kind = kind; else this.left = 60 + this.random() * 180;
    this.hurry = 1; if (atOnce) { Object.assign(this.now, KINDS[this.kind]); this.wet = this.now.rain > 0 ? 1 : 0; this.white = this.now.snow > 0 ? 1 : 0; }
  }

  step(dt) {
    this.time += dt; if (this.minutes > 0) this.hour = (this.hour + dt / 60 * 24 / this.minutes) % 24;
    if (this.choice === 'auto' && !this.led && (this.left -= dt) <= 0) { const n = NEXT[this.kind]; this.kind = n[Math.floor(this.random() * n.length)]; this.left = 150 + this.random() * 270; this.hurry = 0; }
    const to = KINDS[this.kind], n = this.now, k = 1 - Math.exp(-dt / (this.hurry ? 1.6 : 16)); for (const key in to) n[key] += (to[key] - n[key]) * k;
    // Roads get wet quickly and dry slowly. Snow settles, and rain washes it away.
    this.wet = clamp(this.wet + (n.rain > .08 ? n.rain * dt / 14 : -dt / (this.hurry ? 12 : 70))); this.white = clamp(this.white + (n.snow > .2 ? n.snow * dt / 28 : -dt * (1 + n.rain * 3) / (this.hurry ? 12 : 90)));
    // Lightning, and the thunder that arrives later the farther away it struck.
    this.flash *= Math.exp(-dt * 7); if (this.again > 0 && (this.again -= dt) <= 0) this.flash = .8;
    if (n.rain > .85 && !this.led && (this.next -= dt) <= 0) { this.next = 5 + this.random() * 16; const away = 300 + this.random() * 2600; this.strike(away); this.onStrike?.(away); }
  }
  strike(away) { this.flash = 1; this.again = .1 + this.random() * .12; this.strikes.push({ wait: away / 340, away }); }
  // Thunder that is due now, as a list of distances in metres.
  thunder(dt) { const out = []; this.strikes = this.strikes.filter(s => (s.wait -= dt) > 0 || (out.push(s.away), false)); return out; }

  get sun() { return sunAt(this.hour, this._sun ??= {}); }
  get dark() { return smooth(.1, -.09, this.sun.y); } // 0 by day, 1 at night
  get lampsOn() { return Math.max(smooth(.13, .02, this.sun.y), smooth(.75, 1, this.now.gloom) * smooth(.45, .2, this.sun.y)); }
  get beamsOn() { return Math.max(this.lampsOn, smooth(.1, .4, Math.max(this.now.rain, this.now.snow, this.now.fog * 120))); }
  // Grip compared with a dry road, and how much slower other drivers go.
  get slick() { return Math.min(mix(1, .8, this.wet), mix(1, .62, this.white)); }
  get pace() { return Math.min(mix(1, .88, this.wet), mix(1, .7, this.white), mix(1, .72, clamp((this.now.fog - .002) / .005))); }

  // Everything the lights and the sky need. Colours are linear red, green, blue.
  look() {
    const s = this.sun, g = this.now.gloom, y = s.y, deg = Math.asin(clamp(y, -1, 1)) * 57.2958, high = Math.max(deg, 0), air = 1 / (Math.sin(high / 57.2958) + .15 * (high + 3.885) ** -1.253);
    const up = smooth(-1.5, 3, deg), k = 4.5 * up * (1 - .985 * smooth(.2, .95, g)), sun = [.08, .165, .32].map(t => k * Math.exp(-t * Math.min(air, 14)));
    const day = smooth(-9, 16, deg), glow = smooth(-9, 1, deg) * smooth(20, 3, deg), mist = clamp((this.now.fog - .0005) / .005), white = Math.max(mist, this.now.snow);
    const blue = [.25, .37, .5], ember = [.62, .3, .17], night = [.0075, .011, .018], grey = [.36, .39, .42].map(v => v * mix(1, 1.25, white) * mix(1, .55, this.now.rain));
    const horizon = [0, 1, 2].map(i => { const clear = mix(blue[i], ember[i], glow * .75) * day, dull = mix(grey[i], ember[i], glow * .25) * day; return mix(clear, dull, g) + night[i] * mix(1, 1.8, g); });
    const moon = smooth(-5, -10, deg) * (1 - .9 * g);
    return { sun, moon, day, horizon, up, gloom: g };
  }
}
