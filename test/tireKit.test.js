import test from 'node:test'; import assert from 'node:assert/strict'; import { statSync, readdirSync } from 'node:fs'; import * as T from 'three';
import { LETTERS, ownWall, KINDS, tireGeometry, tireMaterials, disposeTire, loadTire, sizeText, layText } from '../src/tireKit.js'; import { GLYPHS, loadIndex } from '../src/tires/kinds.js';

const IN = .0254, SIZES = []; for (const [size, width, R, tire, stretch] of [[20, 9.5, .345, .267, 0], [17, 7, .30, .195, 0], [23, 13, .37, .335, 0], [18, 14, .33, .265, 1], [19, 12, .34, .285, .6], [17, 10, .36, .33, 0], [22, 9, .345, .255, .2], [21, 7, .33, .245, 0]]) SIZES.push({ R, rimR: size * IN / 2, width: tire, rimWidth: width * IN, stretch });
const each = (g, f) => { const p = g.attributes.position; for (let i = 0; i < p.count; i++) f(Math.hypot(p.getX(i), p.getY(i)), p.getZ(i), i); };

test('every kind fits every size: outside radius, width and the seat on the rim are what was asked for', () => {
  for (const id in KINDS) for (const d of SIZES) for (const far of [false, true]) { const t = tireGeometry(id, d, { far }), what = `${id} ${JSON.stringify(d)}`; let top = 0, wide = 0, least = 9;
    for (const g of [t.side, t.tread, t.back]) each(g, (r, z, i) => { assert.ok(Number.isFinite(r + z), what); top = Math.max(top, r); wide = Math.max(wide, Math.abs(z)); if (g !== t.tread) least = Math.min(least, r); });
    assert.ok(Math.abs(top - d.R) < 6e-4, `${what}: radius ${top}`); const widest = Math.max(d.width, d.rimWidth + .024) / 2; assert.ok(wide <= widest + .0035, `${what}: half width ${wide}`); assert.ok(least >= d.rimR, what);
    // Below the top of the flange the rubber stays inside of it.
    each(t.side, (r, z) => { if (r < d.rimR + .0115) assert.ok(z <= d.rimWidth / 2, `${what}: rubber in the flange at ${r} ${z}`); }); disposeTire(t); }
});
test('faces look outwards and the outlines have no folds', () => {
  for (const id in KINDS) for (const d of SIZES) { const t = tireGeometry(id, d); for (const [name, g] of Object.entries(t)) { const p = g.attributes.position, n = g.attributes.normal, I = g.index.array, a = new T.Vector3(), b = new T.Vector3(), c = new T.Vector3(), m = new T.Vector3(); let bad = 0, all = 0; for (let i = 0; i < I.length; i += 3) { a.fromBufferAttribute(p, I[i]); b.fromBufferAttribute(p, I[i + 1]); c.fromBufferAttribute(p, I[i + 2]); b.sub(a); c.sub(a); b.cross(c); const area = b.length(); if (area < 1e-10) continue; m.fromBufferAttribute(n, I[i]); all += area; if (b.dot(m) < -1e-3 * area) bad += area; } assert.ok(bad / all < .012, `${id} ${name} ${JSON.stringify(d)}: ${(bad / all * 100).toFixed(2)} % of it faces inwards`); } disposeTire(t); }
});
test('a stretched tire leans in towards the tread, a tall one bulges', () => {
  const reach = d => { const t = tireGeometry('drift', d); let low = 0, high = 0, belly = 0; each(t.side, (r, z) => { if (r < d.rimR + .014) low = Math.max(low, z); if (r > d.R - .02) high = Math.max(high, z); belly = Math.max(belly, z); }); disposeTire(t); return { low, high, belly }; };
  const s = reach({ R: .325, rimR: .2286, width: .225, rimWidth: .2667, stretch: 1 }); assert.ok(s.high < s.low - .012, JSON.stringify(s)); const b = reach({ R: .36, rimR: .2159, width: .31, rimWidth: .254, stretch: 0 }); assert.ok(b.belly > b.low + .018 && b.belly > b.high + .004, JSON.stringify(b));
});
test('the grooves are real: as deep as the table says, and the shoulder is notched', () => {
  for (const id of ['street', 'semi', 'drift']) { const k = KINDS[id], d = SIZES[0], t = tireGeometry(id, d), p = t.tread.attributes.position; let deepest = 0; each(t.tread, (r, z) => { if (Math.abs(z) < .06) deepest = Math.max(deepest, d.R - r); }); assert.ok(deepest > Math.max(...k.tread.grooves.map(g => g[2])) / 1000 - 1e-4 && deepest < .0095, `${id} ${deepest}`); disposeTire(t); assert.ok(p.count > 4000); }
});
test('a slider changes the same tire in place, quickly', () => {
  for (const id in KINDS) { const t = tireGeometry(id, SIZES[0]), one = t.tread; for (let i = 0; i < 30; i++) tireGeometry(id, SIZES[i % 8], { into: t }); const took = []; for (let i = 0; i < 40; i++) { const t0 = performance.now(); assert.equal(tireGeometry(id, { ...SIZES[0], width: .24 + i * .001 }, { into: t }), t); took.push(performance.now() - t0); } const ms = took.sort((a, b) => a - b)[20]; /* the middle one: a computer busy with something else must not decide it */ assert.equal(t.tread, one); assert.ok(ms < 5, `${id} ${ms} ms`); disposeTire(t); }
});
test('the size on the wall is that of the tire', () => {
  assert.equal(sizeText('street', { R: 19 * IN / 2 + .265 * .35, rimR: 19 * IN / 2, width: .267 }), '265/35 ZR19 (98Y) XL'); assert.equal(sizeText('semi', { R: 21 * IN / 2 + .325 * .3, rimR: 21 * IN / 2, width: .325 }), '325/30 ZR21 (108Y) XL');
  for (const [w, a, r, li] of [[225, 40, 18, 92], [245, 35, 19, 93], [275, 35, 20, 102], [305, 30, 20, 103], [355, 25, 21, 107], [205, 45, 17, 88]]) assert.ok(Math.abs(loadIndex(w, a, r) - li) <= 1);
  for (const id in KINDS) for (const d of SIZES) for (const c of sizeText(id, d)) assert.ok(c === ' ' || GLYPHS.text.includes(c), c);
});
test('letters are laid side by side in the middle of a strip and never run over it', () => {
  const width = 1050, glyphs = { data: new Uint8Array(width * 64).fill(255), width, at: GLYPHS.at }; for (const id in KINDS) for (const d of SIZES) { const to = new Uint8Array(1024 * 64), w = layText(sizeText(id, d), glyphs, to); assert.ok(w < 1010, `${sizeText(id, d)} ${w}`); assert.equal(to[0], 0); assert.equal(to[1023], 0); assert.equal(to[512 - (w >> 1) + 2], 255); }
});
test('many sizes at once share the strips, and give them back', () => {
  const made = []; for (let i = 0; i < 60; i++) made.push(tireGeometry('street', { ...SIZES[0], width: .2 + (i % 20) * .01 })); assert.equal(new Set(made.map(t => t.text)).size, 20); assert.equal(new Set(made.map(t => t.row)).size, 20); made.forEach(disposeTire); const t = tireGeometry('drag', SIZES[2]); assert.ok(t.row >= 0 && t.row < 32); loadTire(t, .01); assert.equal(t.side.attributes.tireLoad.getW(0), Math.fround(.01));
});
test('the materials of a kind are shared, with letters in any color', () => { const a = tireMaterials('track'); assert.equal(tireMaterials('track'), a); assert.notEqual(tireMaterials('track', { letters: null }), a); assert.equal(Object.keys(a).join(), 'side,tread,back'); });
test('all pictures together stay under 700 KB', () => { const dir = new URL('../src/tires/', import.meta.url); let sum = 0; for (const f of readdirSync(dir)) if (f.endsWith('.webp')) sum += statSync(new URL(f, dir)).size; assert.ok(sum < 700 * 1024, `${sum}`); });
test('the letters take a color of their own without touching the tires of others', () => { assert.deepEqual(Object.keys(LETTERS).sort(), ['drag', 'drift', 'track']); const a = ownWall('drag'), b = ownWall('drag'), seen = m => { const s = { uniforms: {}, vertexShader: '', fragmentShader: '' }; m.onBeforeCompile(s); return s.uniforms.tPaint.value.toArray(); }; const was = seen(b); a.paintLetters(0xff0000); assert.deepEqual(seen(a), [1, 0, 0, 1]); assert.deepEqual(seen(b), was); a.paintLetters(null); assert.equal(seen(a)[3], 0); assert.equal(seen(tireMaterials('drag').side)[3], 1); });
