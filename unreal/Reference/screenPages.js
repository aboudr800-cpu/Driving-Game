// What stands where on the car's touchscreen: every page, for every shape of screen, seen from the seat or leaning in. Only places, sizes, words and what a press does; no drawing, no three.js, no page.
// screenDraw.js paints what comes out of here, dash.js carries out the presses.
//
// Everything is measured in points. From the seat one point is one pixel of a 1080p picture, so 16 points of text arrive as 16 pixels in every car, however small its screen: there is simply room
// for less. Leaning in, the same pages get far more points to stand on, and show more.
export const SCREENS = { // the size of each car's picture in drawing units, how much of it the frame covers at each side, and how many units make one pixel from the seat
  m4: [1280, 489, 0, 0, 3.3], svj: [1280, 725, 65, 48, 4.1], huracan: [800, 1182, 0, 0, 4.3], trackhawk: [1280, 965, 0, 0, 4.85], mclaren: [800, 1221, 20, 12, 4.3], gt2rs: [1280, 817, 0, 0, 5.2], nismo: [1280, 750, 0, 0, 4.6], rx7: [1280, 886, 0, 0, 4.7], nascar: [1280, 806, 0, 0, 5.6], gtd: [1280, 633, 0, 0, 3.1],
};
export const NEAR = 1.9; // units in a point when leaning in
export const TABS = [['radio', 'Radio'], ['mine', 'My music'], ['youtube', 'YouTube']], RAIL = [['home', 'home'], ['music', 'music'], ['lights', 'bulb'], ['sound', 'sliders'], ['car', 'car']];
export const TONES = ['bass', 'mids', 'treble', 'sub'], PRESETS = [['Flat', 0, 0, 0, 0], ['Boost', 5, 0, 0, 6], ['Rock', 4, -2, 4, 2], ['Vocal', -3, 4, 2, -3], ['Bright', 0, 0, 6, 0], ['Soft', 2, 0, -5, 0]];
const percent = v => Math.round(v * 100) + '%', signed = v => (v > 0 ? '+' : '') + v;
export const KNOBS = { volume: ['Volume', v => v], balance: ['Balance', v => v ? (v < 0 ? 'Left ' : 'Right ') + Math.round(Math.abs(v) * 100) : 'Center'], speakers: ['Speaker sound', percent], speedLoud: ['Louder with speed', v => v ? percent(v) : 'Off'], bass: ['Bass', signed], mids: ['Middle', signed], treble: ['Treble', signed], sub: ['Subwoofer', signed] };
export const HOLD = 4000; // how long the buttons under a video stay once nobody points at the screen, ms
const time = s => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, '0')}`, clamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));

// Collects what is on a page. `spots` are the places that can be pressed: { key, x, y, w, h, act: [what, ...with] }; the last one laid is on top.
class Sheet {
  constructor(env) { Object.assign(this, { env, items: [], spots: [], lean: env.lean, size: env.lean ? { big: 20, title: 17, body: 14, small: 12.5 } : { big: 18, title: 16, body: 13, small: 11 }, gap: env.lean ? 9 : 6 }); }
  box(x, y, w, h, col = 'card', r = 9, line = col === 'card' ? 'line' : null) { this.items.push({ t: 'box', x, y, w, h, col, r, line }); }
  text(s, x, y, px, col = 'ink', o = {}) { this.items.push({ t: 'text', s: String(s), x, y, px, col, ...o }); }
  icon(kind, x, y, r, col = 'ink') { this.items.push({ t: 'icon', kind, x, y, r, col }); }
  tap(key, x, y, w, h, act, o) { this.spots.push({ key, x, y, w, h, act, ...o }); return this.env.hover === key; }
  // A button gives a little while it is pressed: what is drawn inside belongs together.
  button(key, x, y, w, h, act, draw, o) { const hot = this.tap(key, x, y, w, h, act, o); this.items.push({ t: 'in', key, x, y, w, h }); draw(hot); this.items.push({ t: 'out' }); }
  round(key, kind, x, y, r, act, col = 'ink', back = null) { this.button(key, x - r, y - r, r * 2, r * 2, act, hot => { if (back || hot) this.box(x - r, y - r, r * 2, r * 2, back ? hot ? 'goBright' : back : 'field', r); this.icon(kind, x, y, r * .5, col); }); }
  pill(key, x, y, w, h, name, on, act, px = this.size.body) { this.button(key, x, y, w, h, act, hot => { this.box(x, y, w, h, on ? 'go' : hot ? 'over' : 'field', h / 2); this.text(name, x + w / 2, y + h / 2, px, on ? 'onGo' : 'ink', { w: 600, align: 'center', max: w - 6 }); }); }
  // A switch with its symbol: lit in the accent while it is on.
  tile(key, x, y, w, h, kind, name, on, act, sub) {
    this.button(key, x, y, w, h, act, hot => { this.items.push({ t: 'tile', x, y, w, h, on, hot }); const flat = h < 40, px = Math.min(this.size.body, Math.max(11.2, h * .28 + 1)), r = Math.min(w, h) * (sub !== undefined ? .17 : .2);
      if (flat) { this.icon(kind, x + h * .5, y + h / 2, h * .24, on ? 'ink' : 'dim'); this.text(name, x + h * .92, y + h / 2, px, on ? 'ink' : 'dim', { w: 600, max: w - h - 4 }); return; }
      this.icon(kind, x + w / 2, y + h * (sub !== undefined ? .27 : .37), r, on ? 'ink' : 'dim'); this.text(name, x + w / 2, y + h * (sub !== undefined ? .6 : .77), px, on || sub !== undefined ? 'ink' : 'dim', { w: 600, align: 'center', max: w - 6 }); if (sub !== undefined) this.text(sub, x + w / 2, y + h * .82, Math.min(this.size.small, px), on ? 'goBright' : 'dim', { align: 'center', max: w - 6 }); });
  }
  // Tiles in rows and columns. Where the last row is not full its tiles are wider, so that no hole is left.
  grid(list, x, y, w, h, cols, put, most = 1e9) { const g = this.gap, rows = Math.ceil(list.length / cols), ch = Math.min(most, (h - (rows - 1) * g) / rows); list.forEach((l, q) => { const row = Math.floor(q / cols), n = Math.min(cols, list.length - row * cols), cw = (w - (n - 1) * g) / n; put(l, x + (q - row * cols) * (cw + g), y + row * (ch + g), cw, ch); }); }
  // `to`: what gets the new value. The bar runs from the left, or from the middle where the value can go both ways.
  slider(key, x, y, w, h, name, says, v, [min, max, step], to, o = {}) {
    const k = clamp((v - min) / (max - min)), by = name ? y + h * .74 : y + h / 2, ty = y + h * .3, hot = this.tap(key, x - 6, y, w + 12, h, to, { slide: { x, w, min, max, step, v } });
    if (name) { this.text(name, x, ty, this.size.body, 'ink', { w: 600, max: w * .68 }); this.text(says, x + w, ty, this.size.body, o.plain ?? true ? 'dim' : 'go', { w: 600, align: 'right' }); }
    this.items.push({ t: 'slider', x, y: by, w, k, from: min < 0 && !o.hues ? -min / (max - min) : 0, hot, hues: o.hues, thin: h < 34 });
  }
  switch_(key, x, y, on, act) { this.button(key, x, y, 38, 21, act, () => this.items.push({ t: 'switch', x, y, on }), {}); }
}

// Everything on the screen now. `env` holds plain values: see `env` in dash.js.
export function layout(env) {
  const s = new Sheet(env), { W, H, page } = env, tall = H > W * 1.1, m = s.gap; s.rail = null;
  if (page === 'off') { s.tap('wake', 0, 0, W, H, ['wake']); s.items.push({ t: 'clock', x: W / 2, y: H / 2, px: Math.min(W * .16, H * .3), clock: env.clock, half: '', dim: true, align: 'center' }); return s; }
  if (page === 'music' && env.video && !env.listing) { video(s, W, H, tall); return s; }
  const marks = env.lean ? [...RAIL, ['off', 'off']] : RAIL, r = env.lean ? 46 : clamp(W * .1, 30, 36), n = marks.length, foot = r + 2;
  // The row of symbols keeps clear of the driver's arm: along the side away from the driver, and in the tall screen along the top.
  const right = !tall && env.right, edge = right ? W - r - 2 : 0;
  marks.forEach(([to, kind], i) => { const x = tall ? W * (i + .5) / n : edge + r / 2 + (right ? 0 : 2), y = tall ? foot / 2 + 1 : m / 2 + (H - m) * (i + .5) / n, q = Math.min(r - 4, (H - m) / n - 2), on = page === to; s.button('to-' + to, tall ? W * i / n : edge, tall ? 0 : m / 2 + (H - m) * i / n, tall ? W / n : r + 2, tall ? foot : (H - m) / n, ['page', to], hot => { if (on || hot) s.box(x - q / 2, y - q / 2, q, q, 'field', q * .28); s.icon(kind, x, y, q * .27, on ? 'go' : hot ? 'ink' : 'dim'); }); });
  s.rail = tall ? { x: 0, y: foot, w: W, h: H - foot } : { x: right ? 0 : r + 4, y: 0, w: W - r - 4, h: H }; s.mark = s.items.length; // what follows moves when the page changes, the row of symbols stays
  const x = tall || right ? m : r + 4 + m * .5, y = tall ? foot + m * .5 : m, w = tall ? W - 2 * m : W - r - 4 - m * 1.5, h = H - y - m; ({ home, music, lights, sound, car })[page in { home, music, lights, sound, car } ? page : 'home'](s, x, y, w, h, tall);
  if (env.say) s.items.push({ t: 'say', s: env.say, x: x + w / 2, y: y + h - 18, max: w - 20, px: s.size.body });
  return s;
}

const clockAt = (s, x, y, px, align = 'left') => s.items.push({ t: 'clock', x, y, px, clock: s.env.clock, half: s.env.half, align });
// The name of the page and the clock, where there is height to spare.
function head(s, name, x, y, w, h) { if (h < (s.lean ? 300 : 200)) return 0; const q = s.lean ? 32 : 24; if (name) { s.text(name, x + 8, y + q / 2 - 2, s.size.big, 'ink', { w: 600 }); clockAt(s, x + w - 8, y + q / 2 - 2, s.size.body, 'right'); } else clockAt(s, x + 8, y + q / 2 - 2, s.size.big + 2); return q; }

// What is playing: cover, title, how far along, and the buttons. Low ones keep only the title and the way to stop it.
function playing(s, x, y, w, h, full = false) {
  const { m } = s.env, p = s.lean ? 11 : 7, open = full ? ['view', 'video'] : ['page', 'music']; s.box(x, y, w, h); const btn = s.lean ? 23 : 20, room = !s.lean && w < 150 ? 17 : btn;
  if (h < 92) { // one line
    const c = h - 2 * p, two = w > 230, r = Math.min(btn, h / 2 - 3), right = x + w - p - r; if (!full || m.tube) s.tap('now', x, y, w, h, open); s.items.push({ t: 'cover', x: x + p, y: y + p, w: c, h: c }); s.items.push({ t: 'name', title: m.title, sub: m.artist, x: x + p * 2 + c, y: y + 2, w: right - (two ? r * 2 + 6 : 0) - r - (x + p * 2 + c) - 5, h: h - 4, px: s.size.title, small: s.size.small });
    if (two) { s.round('play', m.playing ? 'pause' : 'play', right - r * 2 - 6, y + h / 2, r, ['toggle'], 'onGo', 'go'); s.round('next', 'next', right, y + h / 2, r, ['go', 1]); } else s.round('play', m.playing ? 'pause' : 'play', right, y + h / 2, r, ['toggle'], 'onGo', 'go'); return;
  }
  const line = h >= (s.lean ? 180 : 128), foot = room * 2 + (line ? s.lean ? 34 : 24 : 4), tallest = h - 2 * p - foot, c = Math.min(tallest, (w - 2 * p) * (w < 150 ? .4 : .46)), big = tallest > c + 56, C = big ? Math.min(tallest - 52, w - 2 * p) : c, sink = big ? (tallest - C - 52) / 2 : 0; if (!full || m.tube) s.tap('now', x, y, w, h - foot, open);
  // Much height and little width: the cover on top and the name under it, instead of beside it.
  if (big) { s.items.push({ t: 'cover', x: x + (w - C) / 2, y: y + p + sink, w: C, h: C }); s.items.push({ t: 'name', title: m.title, sub: m.artist, x: x + p, y: y + p + sink + C + 4, w: w - 2 * p, h: 46, px: s.size.title, small: s.size.small, align: 'center', lines: 1 }); }
  else { s.items.push({ t: 'cover', x: x + p, y: y + p + (tallest - c) / 2, w: c, h: c }); s.items.push({ t: 'name', title: m.title, sub: m.artist, x: x + p * 2 + c, y: y + p, w: w - 3 * p - c, h: tallest, px: s.size.title, small: s.size.small }); }
  const cy = y + h - p - room, l = m.length; if (line) { const by = y + h - p - room * 2 - (s.lean ? 22 : 13), q = s.lean ? 34 : 28; s.text(time(m.time), x + p, by, s.size.small, 'dim', { even: true }); s.text(l ? time(l) : '', x + w - p, by, s.size.small, 'dim', { align: 'right', even: true }); progress(s, x + p + q, by, w - 2 * p - 2 * q); }
  const mix = s.lean && w > 6.8 * room + 2 * p, wide = w - 2 * p - (mix ? room * 1.7 + 6 : 0), step = Math.min((wide - room * 2) / 2, s.lean ? 64 : 54), mid = x + p + wide / 2; s.round('prev', 'prev', mid - step, cy, room, ['go', -1]); s.round('play', m.playing ? 'pause' : 'play', mid, cy, room, ['toggle'], 'onGo', 'go'); s.round('next', 'next', mid + step, cy, room, ['go', 1]); if (mix) s.round('mix', 'shuffle', x + w - p - room * .85, cy, room * .85, ['shuffle'], m.shuffle ? 'go' : 'dim');
}
function progress(s, x, y, w) { const { m } = s.env, k = m.length ? clamp(m.time / m.length) : 0; s.tap('seek', x - 4, y - 9, w + 8, 18, ['seek'], { slide: { x, w, min: 0, max: 1, step: 0, v: k, by: .03 } }); s.items.push({ t: 'slider', x, y, w, k, from: 0, thin: true, hot: s.env.hover === 'seek' }); }

function home(s, x, y, w, h, tall) {
  const { env } = s, L = env.lights, g = s.gap, all = [['ambient', 'bulb', 'Ambient'], ['stars', 'star', 'Stars'], ['dome', 'dome', 'Dome'], ['mapL', 'mapL', 'Lamp']].filter(([k]) => L.has(k)).filter(([k], _, a) => k !== 'mapL' || !a.some(b => b[0] === 'dome')).map(([k, i, n]) => [k, i, n, L.get(k), ['light', k]]);
  if (!env.window.fixed) all.push(['window', 'window', 'Window', env.window.at > .02, ['window']]); if (L.has('hazard')) all.push(['hazard', 'hazard', 'Hazard', L.get('hazard'), ['light', 'hazard']]); all.push(['wipers', 'wiper', 'Wipers', !/Off|Auto/.test(env.car.wipers), ['do', 'wipers']]);
  const put = (list, tx, ty, tw, th, cols) => s.grid(list, tx, ty, tw, th, cols, ([k, i, n, on, act], ...at) => s.tile('t-' + k, ...at, i, n, on, act));
  if (!tall && w / h > 1.85) { const cw = Math.round(w * (w / h > 2.3 ? .58 : .56)), rx = x + cw + g, rw = w - cw - g, t = Math.min(s.lean ? 56 : 38, h * .27); playing(s, x, y, cw, h); clockAt(s, rx + 2, y + t / 2 - 2, t * .74); put(all.slice(0, 4), rx, y + t, rw, h - t, 2); return; }
  const q = head(s, '', x, y, w, h); y += q; h -= q; const cols = tall ? 2 : w > 225 && all.length > 3 ? 4 : 3, rows = tall ? 2 : h > 330 && all.length > cols ? 2 : 1, th = tall ? h * .44 : rows === 2 ? h * .46 : clamp(h * .46, 58, 110); playing(s, x, y, w, h - th - g); put(all.slice(0, Math.min(cols * rows, tall ? 4 : 8)), x, y + h - th, w, th, Math.min(cols, all.length));
}

// Radio, own songs and YouTube. The list scrolls; what is playing stands beside it, over it or under it.
function music(s, x, y, w, h, tall) {
  const { env } = s, { m } = env, g = s.gap, side = !tall && w > 330, mini = !tall && !side && h > 175; let lx = x, lw = w, ly = y, lh = h;
  if (side) { const cw = Math.round(clamp(w * .4, 140, 300)); playing(s, x, y, cw, h, true); lx = x + cw + g; lw = w - cw - g; } else if (tall) { const ch = Math.round(h * (s.lean ? .42 : .45)); playing(s, x, y, w, ch, true); ly += ch + g; lh -= ch + g; } else if (mini) { const ch = Math.min(46, h * .3); playing(s, x, y + h - ch, w, ch, true); lh -= ch + g; }
  const th = s.lean ? 32 : 27; let tw = lw; if (s.lean && lw > 340) { tw = lw - 118; const cy = ly + th / 2, rx = lx + lw; s.round('vol-', 'minus', rx - 96, cy, 16, ['volume', -5]); s.text(m.volume, rx - 55, cy, s.size.body, 'ink', { w: 600, align: 'center' }); s.round('vol+', 'plus', rx - 16, cy, 16, ['volume', 5]); }
  const pw = (tw - 2 * 5) / 3; TABS.forEach(([id, name], i) => { const on = m.tab === id, px = lx + i * (pw + 5); s.button('tab-' + id, px, ly, pw, th, ['tab', id], hot => { s.box(px, ly, pw, th, on ? 'ink' : hot ? 'over' : 'field', th / 2); s.text(name, px + pw / 2, ly + th / 2, s.size.body, on ? 'dark' : 'ink', { w: 600, align: 'center', max: pw - 8 }); }); }); ly += th + g * .8; lh -= th + g * .8;
  if (m.inside) { const q = s.lean ? 38 : 26; s.round('close', 'back', lx + q / 2, ly + q / 2, q / 2, ['close']); s.items.push({ t: 'name', title: m.inside.title, sub: s.lean ? m.inside.artist : '', x: lx + q + 5, y: ly, w: lw - 2 * q - 12, h: q, px: s.size.body, small: s.size.small, lines: 1 }); s.round('reload', 'reload', lx + lw - q / 2, ly + q / 2, q / 2, ['reload'], 'dim'); ly += q + 4; lh -= q + 4; }
  if (m.note) { const q = s.lean ? 38 : 30; s.items.push({ t: 'words', s: m.note, x: lx + 4, y: ly, w: lw - 8, h: q, px: s.size.small }); ly += q + 4; lh -= q + 4; }
  // Rows, the first of them for adding something where that is possible.
  const rh = s.lean ? 47 : 34, add = m.tab !== 'radio' && !m.inside, list = add ? [null, ...m.list] : m.list, full = list.length * rh - 4, max = Math.max(0, full - lh), at = clamp(env.scroll, 0, max); s.list = { x: lx, y: ly, w: lw, h: lh, max, row: rh, skip: add ? 1 : 0, n: m.list.length };
  s.items.push({ t: 'clip', x: lx - 1, y: ly, w: lw + 2, h: lh });
  for (let i = Math.floor(at / rh); i < list.length && i * rh - at < lh; i++) { const l = list[i], ry = ly + i * rh - at, a = Math.max(ry, ly), b = Math.min(ry + rh - 4, ly + lh); if (b - a < 4) continue; const key = l ? 'row' + (i - (add ? 1 : 0)) : 'add';
    s.button(key, lx, a, lw, b - a, l ? ['row', i - (add ? 1 : 0)] : ['add', m.tab], hot => {
      if (!l) { s.box(lx, ry, lw, rh - 4, hot ? 'over' : 'field', 8); s.icon('plus', lx + rh * .42, ry + rh / 2 - 2, 6, 'go'); s.text(m.tab === 'mine' ? 'Add your own songs' : 'Add a YouTube link', lx + rh * .8, ry + rh / 2 - 2, s.size.body, 'ink', { w: 600, max: lw - rh - 6 }); return; }
      s.items.push({ t: 'row', x: lx, y: ry, w: lw, h: rh - 4, on: l.on, hot }); const pic = m.tab === 'youtube' && (s.lean || lw > 190), pw = pic ? (rh - 12) * 16 / 9 : 0, tx = lx + (pic ? pw + 13 : 10), end = l.on || l.group ? 26 : 8; if (pic) s.items.push({ t: 'cover', x: lx + 5, y: ry + 4, w: pw, h: rh - 12, art: l.art, seed: l.title, r: 4 });
      s.items.push({ t: 'name', title: l.title, sub: s.lean ? l.artist : '', x: tx, y: ry, w: lx + lw - end - tx, h: rh - 4, px: s.lean ? 15 : 14, small: s.size.small, lines: 1, col: l.bad ? 'dim' : 'ink' }); if (l.on) s.items.push({ t: 'beat', x: lx + lw - 20, y: ry + rh / 2 - 2, on: m.playing }); else if (l.group) s.icon('into', lx + lw - 15, ry + rh / 2 - 2, 7, 'dim'); }, { row: true });
  }
  s.items.push({ t: 'end', x: lx - 1, y: ly, w: lw + 2, h: lh, up: at > 1, down: at < max - 1 }); if (max > 0) s.items.push({ t: 'bar', x: lx + lw - 2, y: ly, h: lh, k: lh / full, at: at / max });
}

// The video as large as the screen allows, never cropped and never covered. The buttons stand beside it where the shape leaves room, else under it; where there is none they go away while nobody points at the screen.
function video(s, W, H, tall) {
  const { env } = s, { m } = env, q = s.lean ? 46 : 40, bare = W - H * 16 / 9; s.box(0, 0, W, H, 'black', 0, null); const at = (x, y, w, h) => { s.video = { x, y, w, h }; if (!m.live) { s.items.push({ t: 'cover', x, y, w, h, r: 0, dim: true }); s.items.push({ t: 'name', title: m.title, sub: 'Starting the video', x: x + 12, y, w: w - 24, h, px: s.size.title, small: s.size.small, align: 'center' }); } };
  const list = (x, y, r) => s.round('list', 'list', x, y, r, ['view', 'list'], 'dim'), play = (x, y, r) => s.round('play', m.playing ? 'pause' : 'play', x, y, r, ['toggle'], 'onGo', 'go'), prev = (x, y, r) => s.round('prev', 'prev', x, y, r, ['go', -1]), next = (x, y, r) => s.round('next', 'next', x, y, r, ['go', 1]), out = (x, y, r) => s.round('to-home', 'home', x, y, r, ['page', 'home'], 'dim');
  if (!tall && bare >= q * 2.4) { const c = bare / 2, r = Math.min(q / 2 + 2, H / 7, c * .36); at(c, 0, W - 2 * c, H); out(c / 2, H * .22, r); list(c / 2, H * .5, r); s.round('to-lights', 'bulb', c / 2, H * .78, r, ['page', 'lights'], 'dim'); prev(W - c / 2, H * .22, r); play(W - c / 2, H * .5, r); next(W - c / 2, H * .78, r); return; }
  if (!tall && bare >= q) { const r = Math.min(H / 10 - 1, bare / 2 - 3, 28), c = W - bare / 2; at(0, 0, W - bare, H); [out, list, prev, play, next].forEach((f, i) => f(c, H * (i + .5) / 5, r)); return; }
  const vh = W * 9 / 16; if (tall) { at(0, 0, W, vh); const r = Math.min(q / 2, W / 10.6), y = vh + 8, lh = s.lean ? 62 : 50; s.items.push({ t: 'name', title: m.title, sub: m.artist, x: 12, y, w: W - 24, h: lh, px: s.size.title, small: s.size.small, align: 'center' }); progress(s, 12, y + lh + 12, W - 24); const cy = y + lh + 24 + r + 6, d = Math.min(64, (W - 2 * r - 4) / 4); out(W / 2 - 2 * d, cy, r * .9); prev(W / 2 - d, cy, r); play(W / 2, cy, r); next(W / 2 + d, cy, r); list(W / 2 + 2 * d, cy, r * .9); return; }
  const left = H - vh, fits = left >= 34, foot = fits ? left : env.idle ? 0 : 36, h = Math.min(vh, H - foot), w = h * 16 / 9, y = env.idle && !fits ? (H - h) / 2 : 0; at((W - w) / 2, y, w, h); if (!foot) return;
  const cy = H - foot / 2, r = Math.min(foot / 2 - 2, s.lean ? 24 : 18), d = r * 2 + (s.lean ? 14 : 5), right = W - r - 6; out(r + 6, cy, r); list(r + 6 + d, cy, r); next(right, cy, r); play(right - d, cy, r); prev(right - 2 * d, cy, r); const tx = r * 2 + d + 12, tw = right - 2 * d - r - 8 - tx; if (tw > 70) s.items.push({ t: 'name', title: m.title, sub: foot > 50 ? m.artist : '', x: tx, y: H - foot + 2, w: tw, h: foot - 4, px: s.size.title, small: s.size.small, lines: 1 });
}

// Dome and map lights, stars, the strips with their colour, and how they move.
function lights(s, x, y, w, h, tall) {
  const { env } = s, L = env.lights, g = s.gap, lamps = [['dome', 'dome', 'Dome'], ['mapL', 'mapL', L.has('mapR') ? 'Left' : 'Lamp'], ['mapR', 'mapR', 'Right'], ['stars', 'star', 'Stars'], ['hazard', 'hazard', 'Hazard']].filter(([k]) => L.has(k)), strips = L.has('ambient');
  const tiles = (tx, ty, tw, th, cols, list = lamps) => s.grid(list, tx, ty, tw, th, cols, ([k, i, n], ...at) => s.tile('l-' + k, ...at, i, n, L.get(k), ['light', k]));
  const strip = (tx, ty, tw, th) => { s.box(tx, ty, tw, th); const p = s.lean ? 14 : 9, v = L.get('ledBright'), on = L.get('ambient'); if (th >= 48) { s.text('Ambient', tx + p, ty + th * .27, s.size.title, 'ink', { w: 600 }); s.text(percent(v), tx + tw - p - 46, ty + th * .27, s.size.body, 'dim', { align: 'right' }); s.switch_('l-ambient', tx + tw - p - 38, ty + th * .27 - 10.5, on, ['light', 'ambient']); s.slider('l-bright', tx + p + 6, ty + th * .5, tw - 2 * p - 12, th * .46, '', '', v, [.05, 1, .05], ['set', 'ledBright']); } else { s.switch_('l-ambient', tx + tw - p - 38, ty + th / 2 - 10.5, on, ['light', 'ambient']); const q = tw > 230 ? 74 : 0; if (q) s.text('Ambient', tx + p, ty + th / 2, s.size.body, 'ink', { w: 600 }); s.slider('l-bright', tx + p + 6 + q, ty, tw - 2 * p - 62 - q, th, '', '', v, [.05, 1, .05], ['set', 'ledBright']); } };
  const color = (tx, ty, tw, th) => { // nine colours and one of your own, and what the light does
    s.box(tx, ty, tw, th); const p = s.lean ? 12 : 6, mc = (tw - 2 * p - 15) / 4 < 38 ? 2 : 4, mh = mc === 2 ? 23 : clamp(th * .32, 24, s.lean ? 36 : 30), note = s.lean && L.get('mode') === 'music' && env.m.source === 'youtube' ? 20 : 0, all4 = mc === 2 ? mh * 2 + 4 : mh, dh = th - all4 - 3 * p - note, led = L.get('led'), n = env.colors.length + 1, two = dh > 36 && (tw < 290 && dh > 46 || tw / n < 22), cols = two ? Math.ceil(n / 2) : n, rows = two ? 2 : 1, cw = (tw - 2 * p) / cols, ch = dh / rows, r = Math.min(cw * .36, ch * .38, s.lean ? 19 : 15);
    if (env.picker) { const { hue, sat } = env.picker, side = dh < 38, bh = side ? dh : dh / 2, all = tw - 2 * p - 60, bw = side ? all / 2 - 12 : all; s.slider('hue', tx + p + 8, ty + p, bw, bh, '', '', hue, [0, 1, .005], ['hue'], { hues: 'hue' }); s.slider('sat', tx + p + 8 + (side ? bw + 24 : 0), ty + p + (side ? 0 : bh), bw, bh, '', '', sat, [0, 1, .02], ['sat'], { hues: 'sat' }); s.round('picked', 'check', tx + tw - p - 22, ty + p + dh / 2, Math.min(18, dh / 2), ['picker'], 'onGo', 'go'); }
    else for (let i = 0; i < n; i++) { const cx = tx + p + cw * (i % cols + .5), cy = ty + p + ch * (Math.floor(i / cols) + .5), own = i === n - 1, on = own ? !env.colors.some(c => c[0] === led) : env.colors[i][0] === led; s.button('c' + i, cx - cw / 2, cy - ch / 2, cw, ch, own ? ['picker'] : ['set', 'led', env.colors[i][0]], hot => s.items.push({ t: 'dot', x: cx, y: cy, r: hot ? r * 1.08 : r, rgb: own ? null : env.colors[i][0], mine: own && on ? led : null, on })); }
    const my = ty + th - p - all4 - note, mw = (tw - 2 * p - (mc - 1) * 5) / mc; env.modes.forEach(([id, name], i) => s.pill('m-' + id, tx + p + i % mc * (mw + 5), my + Math.floor(i / mc) * (mh + 4), mw, mh, name, L.get('mode') === id, ['set', 'mode', id], tw < 215 ? 12 : s.size.body)); if (note) s.text('YouTube cannot be heard by the lights, so they keep their own beat.', tx + tw / 2, ty + th - p - 5, s.size.small, 'dim', { align: 'center', max: tw - 20 });
  };
  if (!strips) { const q = head(s, 'Lights', x, y, w, h); tiles(x, y + q, w, Math.min(h - q, 150), Math.min(3, lamps.length)); return; }
  if (!tall && h < 175 && lamps.length < 2) { tiles(x, y, 62, 46, 1); strip(x + 62 + g, y, w - 62 - g, 46); color(x, y + 46 + g, w, h - 46 - g); return; }
  if (!tall && h < 175 && w < 330) { // the smallest: one half at a time
    const side = env.half2 ? 1 : 0, th = 26, pw = (w - 5) / 2; ['Lamps', 'Ambient'].forEach((name, i) => { const px = x + i * (pw + 5), on = side === i; s.button('half' + i, px, y, pw, th, ['half', i], hot => { s.box(px, y, pw, th, on ? 'ink' : hot ? 'over' : 'field', th / 2); s.text(name, px + pw / 2, y + th / 2, s.size.body, on ? 'dark' : 'ink', { w: 600, align: 'center' }); }); }); y += th + 5; h -= th + 5;
    if (side) { strip(x, y, w, 31); color(x, y + 35, w, h - 35); } else tiles(x, y, w, h, lamps.length === 4 ? 2 : Math.min(3, lamps.length)); return;
  }
  if (!tall && w / h > 1.95) { const list = w > 520 ? lamps : lamps.slice(0, 4), a = Math.round(clamp(h * .37, 50, 110)), tw = Math.min(w * .6, list.length * (s.lean ? 84 : 54)); tiles(x, y, tw, a, list.length, list); strip(x + tw + g, y, w - tw - g, a); color(x, y + a + g, w, h - a - g); return; }
  const q = head(s, 'Lights', x, y, w, h); y += q; h -= q; const stars = L.has('stars') && h > 330, cols = w < 260 ? Math.min(4, lamps.length) : lamps.length, list = cols === 4 ? lamps.slice(0, 4) : lamps, rows = Math.ceil(list.length / cols), a = Math.min(rows * (s.lean ? 84 : 52) + (rows - 1) * g, h * .36), b = s.lean ? 74 : 38; tiles(x, y, w, a, cols, list); y += a + g; strip(x, y, w, b); y += b + g; h -= a + b + 2 * g;
  if (stars) { const c = 46, tx = x + w - 92; s.box(x, y, w, c); s.text('Stars', x + 14, y + c / 2, s.size.title, 'ink', { w: 600 }); s.slider('l-starBright', x + 86, y, tx - x - 108, c, '', '', L.get('starBright'), [.1, 1, .05], ['set', 'starBright']); s.pill('l-twinkle', tx, y + 8, 80, c - 16, 'Twinkle', L.get('twinkle'), ['light', 'twinkle']); y += c + g; h -= c + g; }
  color(x, y, w, Math.min(h, s.lean ? 230 : 150));
}

function sound(s, x, y, w, h, tall) {
  const { env } = s, K = env.knobs, g = s.gap; if (tall) { const q = head(s, 'Sound', x, y, w, h); y += q; h -= q; } const cols = tall && w < 300 ? 3 : w < 230 ? 4 : 6, ph = s.lean ? 34 : 27, pw = (w - (cols - 1) * 5) / cols;
  PRESETS.slice(0, w < 230 && !tall ? 4 : 6).forEach(([name, ...v], i) => s.pill('p' + i, x + i % cols * (pw + 5), y + Math.floor(i / cols) * (ph + 5), pw, ph, name, TONES.every((k, j) => K[k].v === v[j]), ['preset', i], w < 260 && cols > 3 ? 12 : s.size.body)); const top = (tall && w < 300 ? 2 : 1) * (ph + 5) + g - 5; y += top; h -= top;
  const note = s.lean && env.m.source === 'youtube' ? 20 : 0; if (note) { s.text('YouTube only follows Volume. The rest is for the radio and your own songs.', x + w / 2, y + h - 7, s.size.small, 'dim', { align: 'center', max: w }); h -= note; }
  const sides = s.lean ? [['volume', 'balance', 'speakers', 'speedLoud'], ['bass', 'mids', 'treble', 'sub']] : tall ? [['volume', 'bass', 'mids', 'treble', 'sub']] : [['volume', 'mids'], ['bass', 'treble']], c = tall ? 1 : 2, r = tall ? sides.length : 1, cw = (w - (c - 1) * g) / c, ch = Math.min((h - (r - 1) * g) / r, sides[0].length * 84), p = s.lean ? 16 : 10;
  sides.forEach((list, i) => { const cx = x + (tall ? 0 : i * (cw + g)), cy = y + (tall ? i * (ch + g) : 0), rh = (ch - 8) / list.length; s.box(cx, cy, cw, ch); list.forEach((id, j) => { const k = K[id], [name, says] = KNOBS[id]; s.slider('k-' + id, cx + p, cy + 4 + j * rh, cw - 2 * p, rh, name, says(k.v), k.v, [k.min, k.max, k.step], id === 'volume' ? ['volumeTo'] : ['knob', id], { plain: id === 'volume' || k.v === k.base }); }); });
}

// The driver's window, the wipers and lamps, and a few figures.
function car(s, x, y, w, h, tall) {
  const { env } = s, c = env.car, L = env.lights, g = s.gap, v = env.window, shut = v.at < .02 ? 'Shut' : v.at > .98 ? 'Open' : percent(v.at), tiles = [['wipers', 'wiper', 'Wipers', !/Off|Auto/.test(c.wipers), ['do', 'wipers'], c.wipers], ['beams', 'beams', 'Headlights', c.headlights === 'On', ['do', 'headlights'], c.headlights], ['gearbox', 'gears', 'Gearbox', false, ['do', 'gearbox'], c.gearbox]];
  if (L.has('hazard')) tiles.unshift(['hazard', 'hazard', 'Hazard', L.get('hazard'), ['light', 'hazard'], L.get('hazard') ? 'On' : 'Off']); const big = s.lean && !v.fixed; if (!big && !v.fixed) tiles.unshift(['window', 'window', 'Window', v.at > .02, ['window'], shut]);
  const q = head(s, 'Car', x, y, w, h); y += q; h -= q; const put = (tx, ty, tw, th, cols) => s.grid(tiles, tx, ty, tw, th, cols, ([k, i, n, on, act, sub], ...at) => s.tile('v-' + k, ...at, i, n, on, act, at[3] >= 50 ? sub : undefined), 130);
  if (s.lean) { const f = 50, all = [['Fuel', percent(c.fuel)], ['This drive', `${c.miles.toFixed(1)} mi`], ['Top speed', `${Math.round(c.top)} mph`]], cw = w / 3; s.box(x, y + h - f, w, f); all.forEach(([n, t], i) => { s.text(n, x + cw * i + 16, y + h - f * .7, s.size.small, 'dim'); s.text(t, x + cw * i + 16, y + h - f * .31, s.size.title, 'ink', { w: 600 }); }); h -= f + g; }
  if (!big) { put(x, y, w, h, tall ? 2 : tiles.length > 4 ? 3 : w > 320 ? 4 : 2); return; }
  const ww = tall ? w : Math.round(w * .5), wh = tall ? h * .52 : Math.min(h, 300), bh = 34, bw = (ww - 24 - 2 * 6) / 3; s.box(x, y, ww, wh); s.items.push({ t: 'pane', x: x + 12, y: y + 12, w: ww - 24, h: wh - bh - 32, at: v.at, says: `Window ${shut.toLowerCase()}` }); [['Open', 1], ['Half', .5], ['Shut', 0]].forEach(([n, to], i) => s.pill('w' + i, x + 12 + i * (bw + 6), y + wh - bh - 10, bw, bh, n, Math.abs(v.at - to) < .02, ['windowTo', to]));
  if (tall) put(x, y + wh + g, w, h - wh - g, 2); else put(x + ww + g, y, w - ww - g, wh, 2);
}

// The next button in a direction, for a controller's or a steering wheel's cross of buttons: the nearest one, where straight ahead counts more than off to the side.
export function nextSpot(spots, from, dx, dy) {
  const mid = s => [s.x + s.w / 2, s.y + s.h / 2]; if (!from) return spots.find(s => s.key === 'play') ?? spots[0] ?? null; const [a, b] = mid(from); let best = null, far = 1e9;
  for (const s of spots) { if (s.key === from.key || s.key === 'now') continue; const [x, y] = mid(s), along = dx ? (dx > 0 ? s.x - (from.x + from.w) : from.x - (s.x + s.w)) : dy > 0 ? s.y - (from.y + from.h) : from.y - (s.y + s.h), way = (x - a) * dx + (y - b) * dy; if (way <= 1 || along < -Math.min(dx ? from.w : from.h, dx ? s.w : s.h) * .4) continue;
    const off = dx ? Math.max(0, s.y - (from.y + from.h), from.y - (s.y + s.h)) + Math.abs(y - b) * .15 : Math.max(0, s.x - (from.x + from.w), from.x - (s.x + s.w)) + Math.abs(x - a) * .15, d = Math.max(0, along) + 2 * off + way * .02; if (d < far) { far = d; best = s; } }
  return best;
}

// A colour as the picker sees it: hue and how much of it, always at full strength (how bright the strips are is a setting of its own).
export function toRgb({ hue, sat }) { const f = n => { const k = (n + hue * 6) % 6; return Math.round(255 * (1 - sat * Math.max(0, Math.min(k, 4 - k, 1)))); }; return f(5) << 16 | f(3) << 8 | f(1); }
export function fromRgb(rgb) { const c = [rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255], M = Math.max(...c), d = M - Math.min(...c), [r, g, b] = c; return { hue: !d ? 0 : ((M === r ? (g - b) / d : M === g ? 2 + (b - r) / d : 4 + (r - g) / d) / 6 + 1) % 1, sat: M ? d / M : 0 }; }
