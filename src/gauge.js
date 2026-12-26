// The on-screen dash, after the player's own drawing: an arc of engine speed with its red end, the speed, the gear and the fuel.
// Drawn as vectors, so it stays sharp at any size; the numbers round the arc suit each car's limiter.
const X = 1026, Y = 668, FROM = -2, TO = 172, TANK = 22 * 60; // centre of the arc, its ends in degrees from the left, and seconds of full power in a tank
const at = (deg, r) => [X - Math.cos(deg * Math.PI / 180) * r, Y - Math.sin(deg * Math.PI / 180) * r].map(v => v.toFixed(1)).join(' ');
const band = (a, b, r0, r1) => `M${at(a, r1)}A${r1} ${r1} 0 0 1 ${at(b, r1)}L${at(b, r0)}A${r0} ${r0} 0 0 0 ${at(a, r0)}Z`;
const text = (x, y, size, s, more = '', wide = 1) => `<text transform="translate(${x} ${y}) skewX(-13)${wide === 1 ? '' : ` scale(${wide} 1)`}" font-size="${size}" ${more}>${s}</text>`;
const BARS = 10, clamp = (v, a, b) => Math.max(a, Math.min(b, v));

// Uses fuel by how hard the engine works. Nobody is left stranded: an empty tank is filled again.
export function burn(fuel, car, dt) { const left = fuel - dt / TANK * (.05 + .95 * clamp(car.throttle, 0, 1) * Math.min(1, car.rpm / car.spec.redline)); return left > 0 ? left : 1; }
export const scale = redline => Math.ceil(redline / 1000 - .05); // the last number on the arc

export class Gauge {
  constructor(el) { this.el = el; this.seen = {}; }

  fit({ id, redline }) {
    const top = this.top = scale(redline), deg = this.deg = k => FROM + (TO - FROM) * k / (top + .35), red = this.red = redline * .88 / 1000, end = top + .35, step = [];
    const cut = .5, edges = [0]; for (let k = 1; k <= top; k++) edges.push(k); edges.push(end);
    for (let i = 0; i < edges.length - 1; i++) for (const [a, b, c] of [[edges[i], Math.min(edges[i + 1], red), '#fff'], [Math.max(edges[i], red), edges[i + 1], '#ff1410']]) if (b > a) step.push(`<path d="${band(deg(a) + (a === edges[i] && a ? cut : 0), deg(b) - (b === edges[i + 1] && b < end ? cut : 0), 459, 493)}" fill="${c}"/>`);
    const marks = edges.slice(1, -1).map(k => `<path d="M${at(deg(k), 470)}L${at(deg(k), 436)}" stroke="${k > red ? '#ff1410' : '#fff'}" stroke-width="4"/>` + (([x, y]) => text(x, +y + 17, 46, k, `text-anchor="middle" class="bold" stroke-width="1.6" ${k > red ? 'style="fill:#ff2a22;stroke:#ff2a22"' : ''}`))(at(deg(k), 392).split(' '))).join('');
    const arc = step.join('');
    this.el.innerHTML = `<svg viewBox="130 135 1430 670" role="img" aria-label="Speed, gear, engine speed and fuel"><defs>
      <radialGradient id="g-in" gradientUnits="userSpaceOnUse" cx="${X}" cy="${Y - 60}" r="560"><stop offset="0" stop-color="#0b0d10" stop-opacity=".62"/><stop offset=".8" stop-color="#0b0d10" stop-opacity=".5"/><stop offset=".92" stop-color="#0b0d10" stop-opacity=".34"/><stop offset="1" stop-color="#0b0d10" stop-opacity="0"/></radialGradient>
      <linearGradient id="g-gear" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#0b0d10" stop-opacity=".8"/><stop offset="1" stop-color="#0b0d10" stop-opacity=".45"/></linearGradient>
      <linearGradient id="g-line" x1="0" x2="1"><stop offset="0" stop-color="#fff"/><stop offset=".85" stop-color="#fff"/><stop offset="1" stop-color="#fff" stop-opacity="0"/></linearGradient>
      <clipPath id="g-lit"><path/></clipPath></defs>
      <path d="${band(FROM, 180 - FROM, 0, 520)}" fill="url(#g-in)"/><path d="M517 700H1535V790H560Q525 760 517 700Z" fill="#0b0d10" fill-opacity=".45"/>
      <g opacity=".34">${arc}</g><g clip-path="url(#g-lit)">${arc}</g>
      <path d="M${at(FROM, 511)}A511 511 0 0 1 ${at(deg(red), 511)}" fill="none" stroke="#fff" stroke-width="4"/><path d="M${at(deg(red), 511)}A511 511 0 0 1 ${at(TO, 511)}" fill="none" stroke="#ff1410" stroke-width="6"/><path class="glow" d="M${at(deg(red), 502)}A502 502 0 0 1 ${at(TO, 502)}" fill="none" stroke="#ff1410" stroke-width="70" stroke-opacity="0"/>
      ${marks}${text(X + 8, 372, 27, 'RPM&#160;x1000', 'text-anchor="middle" class="bold" stroke-width=".8"')}
      <g class="speed"></g>${text(1284, 652, 44, 'MPH', 'class="bold" stroke-width="2"')}
      <rect x="517" y="693" width="1018" height="5" fill="url(#g-line)"/><path d="M517 698Q524 763 556 763H1003L1040 727Q1046 721 1056 721H1500" fill="none" stroke="#fff" stroke-width="4"/><path d="M1056 723H1503L1460 790H1090L1045 727Z" fill="#0b0d10" fill-opacity=".7"/>
      <g class="mode"></g>
      <g class="pump" transform="translate(1101 733)"><path fill-rule="evenodd" d="M4 4Q4 0 8 0H30Q34 0 34 4V45H38V50H0V45H4ZM9 6V20H29V6Z"/><path d="M35 24H39Q43 24 43 29V38Q43 43 47 43T51 38V15L41 5" fill="none" stroke="#fff" stroke-width="4"/></g>
      <g class="fuel">${Array.from({ length: BARS }, (_, i) => `<path d="M${1190 + i * 28.5} 739h20l-15 40h-20z"/>`).join('')}</g>
      <path d="M288 562H468Q492 562 486 584L418 778H148L268 576Q277 562 288 562Z" fill="url(#g-gear)"/><path d="M146 778L268 576Q277 562 290 562H466Q492 562 485 586L417 778" fill="none" stroke="#fff" stroke-width="5"/>${text(305, 613, 33, 'GEAR', 'class="bold" stroke-width="1.4"')}<g class="gear"></g>
      <path class="needle" d="M${X - 526} ${Y - 5}L${X - 436} ${Y - 9}Q${X - 428} ${Y} ${X - 436} ${Y + 9}L${X - 526} ${Y + 5}Q${X - 531} ${Y} ${X - 526} ${Y - 5}Z" stroke="#0008" stroke-width="2"/></svg>`;
    const q = s => this.el.querySelector(s); Object.assign(this, { id, seen: {}, needle: q('.needle'), lit: q('#g-lit path'), glow: q('.glow'), parts: { speed: q('.speed'), gear: q('.gear'), mode: q('.mode') }, bars: [...this.el.querySelectorAll('.fuel path')], pump: q('.pump'), angle: undefined });
  }

  // The needle and the lit part of the arc, every frame.
  turn(car) {
    if (car.spec.id !== this.id) this.fit(car.spec); if (this.el.hidden) return;
    const a = Math.round(this.deg(clamp(car.rpm / 1000, 0, this.top + .35)) * 5) / 5; if (a === this.angle) return; this.angle = a;
    this.needle.setAttribute('transform', `rotate(${a} ${X} ${Y})`); this.lit.setAttribute('d', band(FROM - 1, Math.max(a, FROM - .9), 440, 515)); this.glow.setAttribute('stroke-opacity', car.rpm / 1000 > this.red ? .28 : 0);
  }

  set(part, value, svg) { if (this.seen[part] === value) return; this.seen[part] = value; this.parts[part].innerHTML = svg; }
  draw(car, mph) {
    const gear = car.gear < 0 ? 'R' : String(car.gear || 'N'), mode = car.manual ? 'MANUAL' : 'AUTO', left = Math.ceil((car.fuel ?? 1) * BARS);
    this.set('speed', mph, text(1262, 643, 244, mph, 'text-anchor="end" class="bold" stroke-width="15"', .8)); this.set('gear', gear, text(318, 748, 142, gear, 'text-anchor="middle" class="bold" stroke-width="9"')); this.set('mode', mode, text(566, 742, 28, mode, 'class="bold" stroke-width=".8"'));
    if (this.seen.fuel !== left) { this.seen.fuel = left; this.bars.forEach((b, i) => { b.style.fill = i >= left ? '#ffffff45' : left < 2 ? '#ff2a22' : '#fff'; }); this.pump.style.fill = left < 2 ? '#ff2a22' : '#fff'; }
  }
}
