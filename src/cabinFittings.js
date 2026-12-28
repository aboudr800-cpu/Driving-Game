// What had to be added to the cabins to work their lights: flat keys with a printed symbol, thin plates over blank ones, glasses for lamps that had none, the Skyline's roof lamp with the stem of its mirror,
// and the race car's lamp on a bent arm. All of it is one mesh, solid shapes with rounded edges; where things are comes from cabinButtons.json and cabinLights.json.
import * as T from 'three';
import BUTTONS from './cabinButtons.json' with { type: 'json' };
import PLACES from './cabinLights.json' with { type: 'json' };

// The symbols, all on one picture: cells of 3 to 2, drawn white on the dark grey of the keys.
const SYMBOLS = ['blank', 'mapL', 'mapR', 'dome', 'strip', 'star', 'color', 'bright', 'hazard', 'window', 'MAP', 'DIM', 'GLOW', 'COLOR', 'WIPER', 'RADIO', 'glass', 'body'], COLS = 6, ROWS = 3, W = 192, H = 128, INK = '#e9e6de', KEY = '#17181a';
const cell = name => { const i = Math.max(0, SYMBOLS.indexOf(name)); return [i % COLS, Math.floor(i / COLS)]; };
export function drawSymbols(x) {
  x.fillStyle = KEY; x.fillRect(0, 0, COLS * W, ROWS * H);
  SYMBOLS.forEach((name, i) => { x.save(); x.translate(i % COLS * W, Math.floor(i / COLS) * H); if (name === 'glass' || name === 'body') { x.fillStyle = name === 'glass' ? '#ece9e2' : '#0e0f10'; x.fillRect(0, 0, W, H); x.restore(); return; }
    x.translate(W / 2, H / 2); x.strokeStyle = x.fillStyle = INK; x.lineWidth = 7; x.lineCap = x.lineJoin = 'round'; const line = (...p) => { x.beginPath(); p.forEach(([a, b], j) => j ? x.lineTo(a, b) : x.moveTo(a, b)); x.stroke(); }, ring = (a, b, r, from = 0, to = 7) => { x.beginPath(); x.arc(a, b, r, from, to); x.stroke(); };
    if (name === 'mapL' || name === 'mapR') { if (name === 'mapL') x.scale(-1, 1); line([-40, -24], [40, -24]); ring(-6, -24, 24, 0, Math.PI); for (const k of [0, 1, 2]) line([12 + k * 14, 4 - k * 7], [26 + k * 14, 34 - k * 7]); }
    else if (name === 'dome') { line([-44, -24], [44, -24]); ring(0, -24, 25, 0, Math.PI); for (const a of [.18, .5, .82]) { const c = Math.cos(a * Math.PI), s = Math.sin(a * Math.PI); line([c * 38, -24 + s * 38], [c * 58, -24 + s * 58]); } }
    else if (name === 'strip') { x.lineWidth = 9; x.beginPath(); x.moveTo(-54, 14); x.bezierCurveTo(-24, -26, 24, 26, 54, -14); x.stroke(); x.lineWidth = 5; for (const [a, b] of [[-34, -34], [0, -36], [34, -44]]) line([a, b], [a, b + 13]); for (const [a, b] of [[-34, 40], [0, 34], [34, 32]]) line([a, b - 9], [a, b + 4]); }
    else if (name === 'star') { x.beginPath(); for (let k = 0; k < 10; k++) { const r = k % 2 ? 17 : 41, a = -Math.PI / 2 + k * Math.PI / 5; x.lineTo(Math.cos(a) * r, 3 + Math.sin(a) * r); } x.closePath(); x.stroke(); }
    else if (name === 'color') { x.beginPath(); x.moveTo(0, -42); x.bezierCurveTo(16, -14, 29, 0, 29, 16); x.arc(0, 16, 29, 0, Math.PI); x.bezierCurveTo(-29, 0, -16, -14, 0, -42); x.stroke(); x.beginPath(); x.arc(0, 16, 14, 0, 7); x.fill(); }
    else if (name === 'bright') { ring(0, 0, 17); for (let k = 0; k < 8; k++) { const a = k * Math.PI / 4; line([Math.cos(a) * 31, Math.sin(a) * 31], [Math.cos(a) * 44, Math.sin(a) * 44]); } }
    else if (name === 'hazard') { x.strokeStyle = '#ff3a26'; line([0, -42], [46, 36], [-46, 36], [0, -42]); line([0, -10], [18, 21], [-18, 21], [0, -10]); }
    else if (name === 'window') { line([-46, 38], [-46, -2], [-12, -40], [46, -40], [46, 38], [-46, 38]); line([-46, 6], [46, 6]); line([0, -26], [0, -6], [-9, -14]); line([0, -6], [9, -14]); }
    else if (name !== 'blank') { x.font = '600 50px Barlow, "Arial Narrow", sans-serif'; x.textAlign = 'center'; x.textBaseline = 'middle'; x.fillText(name, 0, 3, W - 14); } x.restore(); });
}
let picture; // shared by every car
export function symbols() { if (picture) return picture; const c = document.createElement('canvas'), draw = () => drawSymbols(c.getContext('2d')); c.width = COLS * W; c.height = ROWS * H; draw(); picture = new T.CanvasTexture(c); picture.colorSpace = T.SRGBColorSpace; picture.anisotropy = 8; document.fonts?.load?.('600 50px Barlow').then(() => { draw(); picture.needsUpdate = true; }).catch(() => {}); return picture; }

const v = a => new T.Vector3(...a);
// The three directions of a surface that faces `n`: to the right and up as someone in front of it (or below it, looking up and forward) sees it.
export const facing = n => { const out = v(n).normalize(), right = new T.Vector3(0, 1, .15).cross(out).normalize(); return { out, right, up: new T.Vector3().crossVectors(out, right) }; };
class Shape {
  pos = []; nor = []; uv = []; idx = [];
  add(p, n, u) { this.pos.push(p.x, p.y, p.z); this.nor.push(n.x, n.y, n.z); this.uv.push(...u); return this.pos.length / 3 - 1; }
  // A flat key: a wall that goes `deep` mm into the surface, a softened edge and the top with its symbol, right way up. Returns the corners it has, so that it can move, and the triangles of its top, so that they can be lit.
  key({ at, n, size: [wide, high, thick], icon, round, deep = 1 }) {
    const { out, right, up } = facing(n), [w, h, t] = [wide, high, thick].map(k => k / 2000), first = this.pos.length / 3, r = round ? Math.min(w, h) : Math.min(w, h) * .3, soft = Math.min(t * .9, .0005), S = round ? 10 : 5, edge = [], [cx, cy] = cell(icon), k = w / h / (W / H), su = Math.min(1, k) * .5, sv = Math.min(1, 1 / k) * .5, plain = [(cx + .03) / COLS, 1 - (cy + .04) / ROWS];
    for (let q = 0; q < 4; q++) for (let i = 0; i <= S; i++) { const a = (q + i / S) * Math.PI / 2, sx = q === 0 || q === 3 ? 1 : -1, sy = q < 2 ? 1 : -1; edge.push([sx * (w - r) + Math.cos(a) * r, sy * (h - r) + Math.sin(a) * r, Math.cos(a), Math.sin(a)]); }
    const c = v(at), put = (x, y, z, nx, ny, nz, u) => this.add(new T.Vector3().copy(c).addScaledVector(right, x).addScaledVector(up, y).addScaledVector(out, z), new T.Vector3().addScaledVector(right, nx).addScaledVector(up, ny).addScaledVector(out, nz).normalize(), u), N = edge.length;
    const rows = [[0, -deep / 1000, 1, 0], [0, 2 * t - soft, 1, 0], [soft * .6, 2 * t - soft * .25, .6, .8], [soft * 1.6, 2 * t, 0, 1]].map(([inwards, z, side, face]) => edge.map(([x, y, nx, ny]) => put(x - nx * inwards, y - ny * inwards, z, nx * side, ny * side, face, plain)));
    for (let j = 1; j < rows.length; j++) for (let i = 0; i < N; i++) { const a = rows[j - 1][i], b = rows[j - 1][(i + 1) % N], d = rows[j][i], e = rows[j][(i + 1) % N]; this.idx.push(a, b, e, a, e, d); }
    const tint = (x, y) => [(cx + .5 + x / w * su) / COLS, 1 - (cy + .5 - y / h * sv) / ROWS], mid = put(0, 0, 2 * t, 0, 0, 1, tint(0, 0)), top = edge.map(([x, y, nx, ny]) => put(x - nx * soft * 1.6, y - ny * soft * 1.6, 2 * t, 0, 0, 1, tint(x - nx * soft * 1.6, y - ny * soft * 1.6))), start = this.idx.length; for (let i = 0; i < N; i++) this.idx.push(mid, top[i], top[(i + 1) % N]);
    return { corners: [first, this.pos.length / 3], top: this.idx.slice(start) };
  }
  // A round bar along a line of points, `r` in metres; `fat` can make it wider along the way.
  bar(points, r, icon = 'body', fat = null, sides = 12) {
    const curve = points.length > 2 ? new T.CatmullRomCurve3(points.map(v)) : new T.LineCurve3(...points.map(v)), n = points.length > 2 ? 28 : fat ? fat.length - 1 : 1, f = curve.computeFrenetFrames(n), [cx, cy] = cell(icon), u = [(cx + .5) / COLS, 1 - (cy + .5) / ROWS], rows = [];
    for (let i = 0; i <= n; i++) { const p = curve.getPointAt(i / n), k = r * (fat?.[i] ?? 1); rows.push(Array.from({ length: sides }, (_, j) => { const a = j / sides * Math.PI * 2, d = new T.Vector3().addScaledVector(f.normals[i], Math.cos(a)).addScaledVector(f.binormals[i], Math.sin(a)); return this.add(p.clone().addScaledVector(d, k), d, u); })); }
    for (let i = 1; i <= n; i++) for (let j = 0; j < sides; j++) { const a = rows[i - 1][j], b = rows[i - 1][(j + 1) % sides], c = rows[i][j], d = rows[i][(j + 1) % sides]; this.idx.push(a, b, d, a, d, c); }
    for (const [row, s] of [[rows[0], -1], [rows[n], 1]]) { const p = curve.getPointAt(s < 0 ? 0 : 1), d = f.tangents[s < 0 ? 0 : n].clone().multiplyScalar(s), m = this.add(p, d, u), o = row.map(k => this.add(v(this.pos.slice(k * 3, k * 3 + 3)), d, u)); for (let j = 0; j < sides; j++) this.idx.push(...s < 0 ? [m, o[(j + 1) % sides], o[j]] : [m, o[j], o[(j + 1) % sides]]); }
  }
}
// Everything added to car `id`, or null where nothing is. `keys`: for each button that got one, its corners and the triangles of its top.
const made = {};
export function fittings(id) {
  if (id in made) return made[id]; const s = new Shape(), keys = {}; for (const [i, b] of (BUTTONS[id] ?? []).entries()) if (b.cap) keys[i] = s.key({ n: b.n, ...b.cap });
  for (const [at, n, w, h, t, round] of PLACES[id]?.lens ?? []) s.key({ at, n, size: [w, h, t], icon: 'glass', round });
  if (id === 'nismo') { // a small lamp in the middle of the roof, with a frame and a milky glass, and what holds the mirror up
    s.key({ at: [0, 1.238, -.02], n: [0, -1, .03], size: [118, 62, 12], icon: 'body' }); s.key({ at: [0, 1.2262, -.02], n: [0, -1, .03], size: [100, 46, 5], icon: 'glass' }); s.bar([[0, 1.184, -.345], [0, 1.206, -.334], [0, 1.24, -.3]], .0062); s.key({ at: [0, 1.2375, -.3], n: [0, -1, .1], size: [30, 24, 4], icon: 'body' }); }
  if (id === 'nascar') { // clamped to the cage: a bent arm with a small lamp that points at the dash
    s.bar([[-.3, 1.292, .03], [-.3, 1.262, .03], [-.296, 1.246, .02], [-.303, 1.248, .006]], .0045); s.bar([[-.3, 1.302, .03], [-.3, 1.276, .03]], .011); const to = v([-.12, -.47, -.31]).normalize(), a = v([-.303, 1.25, .004]), b = a.clone().addScaledVector(to, .032); s.bar([a.toArray(), b.toArray()], .013, 'body', [.62, .9, 1, 1, 1.05]); s.key({ at: b.toArray(), n: to.clone().toArray(), size: [22, 22, 1.2], icon: 'glass', round: true }); }
  if (!s.idx.length) return made[id] = null; const g = new T.BufferGeometry(), f = (a, n) => new T.Float32BufferAttribute(a, n); g.setAttribute('position', f(s.pos, 3)); g.setAttribute('normal', f(s.nor, 3)); g.setAttribute('uv', f(s.uv, 2)); g.setAttribute('shade', f(new Array(s.pos.length / 3).fill(.8), 1)); g.setIndex(s.idx); g.computeBoundingSphere(); g.computeBoundingBox(); return made[id] = { geo: g, keys };
}
