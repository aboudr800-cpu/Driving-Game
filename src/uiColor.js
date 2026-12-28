// The accent colour of the menus and the screen in the car: the player picks one, and lighter and darker partners are worked out so that everything stays readable.
export const UI_COLOR = '#ff5a2b';
const parts = h => [1, 3, 5].map(i => parseInt(h.slice(i, i + 2), 16)), hex = p => '#' + p.map(v => Math.round(v).toString(16).padStart(2, '0')).join('');
export const lightOf = h => { const [r, g, b] = parts(h).map(v => (v /= 255) <= .04045 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4); return .2126 * r + .7152 * g + .0722 * b; };
export const blend = (a, b, k) => { const p = parts(a), q = parts(b); return hex(p.map((v, i) => v + (q[i] - v) * k)); };
export const contrast = (a, b) => { const [x, y] = [lightOf(a), lightOf(b)].sort((p, q) => q - p); return (x + .05) / (y + .05); };
const lift = (h, need) => { let k = 0; while (contrast(blend(h, '#ffffff', k), '#101215') < need && k < 1) k += .04; return blend(h, '#ffffff', k); }; // nearly black picks are lightened until they show on the dark panels
export function shades(pick) {
  const go = lift(/^#[0-9a-f]{6}$/i.test(pick) ? pick.toLowerCase() : UI_COLOR, 3.2), on = blend(go, '#000000', .92);
  return { go, bright: blend(go, '#ffffff', .2), soft: lift(blend(go, '#ffffff', .55), 7), on: contrast(on, go) > contrast('#ffffff', go) ? on : '#ffffff' };
}
