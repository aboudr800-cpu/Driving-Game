import test from 'node:test';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import * as S from '../src/rimShape.js';

const list = JSON.parse(await readFile(new URL('../src/rims/index.json', import.meta.url), 'utf8')), open = async id => S.openStyle(await S.unzip(await readFile(new URL(`../src/rims/${id}.bin`, import.meta.url))));
const near = (a, b, e, why) => assert.ok(Math.abs(a - b) <= e, `${why}: ${a} and ${b}`), dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], unit = v => { const l = Math.hypot(...v); return v.map(x => x / l); }, cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const point = (a, i) => [a[i * 3], a[i * 3 + 1], a[i * 3 + 2]], area = (pos, idx, t) => { const [a, b, c] = [0, 1, 2].map(k => point(pos, idx[t + k])); return cross(b.map((v, k) => v - a[k]), c.map((v, k) => v - a[k])); };
// The share of the surface whose faces are turned the way their light says, leaving out slivers too thin to say.
const turned = (pos, nor, idx, faces) => { let good = 0, all = 0; for (let t = 0; t < faces * 3; t += 3) { const n = area(pos, idx, t), l = Math.hypot(...n); if (l < 1e-11) continue; const m = [0, 1, 2].reduce((s, k) => { const p = point(nor, idx[t + k]); return s.map((v, j) => v + p[j]); }, [0, 0, 0]); all += l; if (dot(n, m) > 0) good += l; } return good / all; };

test('sizes: a rim of 20 inches is left as drawn, others stretch smoothly and keep their hub and their flange', () => {
  for (let r = .03; r < .275; r += .004) near(S.sized(r, 0), r, 1e-12, 'as drawn');
  for (const inch of [17, 18, 19, 21, 22, 23]) { const d = inch * .0127 - S.SEAT; near(S.sized(.06, d), .06, 1e-12, 'hub'); near(S.sized(.2674, d) - S.sized(.254, d), .0134, 1e-9, 'flange'); near(S.sized(.254, d), inch * .0127, 1e-9, 'seat'); let was = .0295; for (let r = .03; r < .275; r += .0005) { const q = S.sized(r, d); assert.ok(q > was && q - was < .0025, 'no fold and no jump'); was = q; } }
});

test('directions packed in two numbers come back as they were', () => {
  const v = [[0, 0, 1], [0, 0, -1], [1, 0, 0], [0, -1, 0], unit([1, 2, 3]), unit([-1, 2, -3]), unit([.3, -.2, -.9]), unit([-4, -5, -.01])], raw = new Int16Array(v.length * 2);
  v.forEach((n, i) => { const s = Math.abs(n[0]) + Math.abs(n[1]) + Math.abs(n[2]); let x = n[0] / s, y = n[1] / s; if (n[2] < 0) [x, y] = [(1 - Math.abs(y)) * (x >= 0 ? 1 : -1), (1 - Math.abs(x)) * (y >= 0 ? 1 : -1)]; raw[i * 2] = Math.round(x * 32767); raw[i * 2 + 1] = Math.round(y * 32767); });
  const out = S.unoct(raw, v.length); v.forEach((n, i) => assert.ok(dot(n, point(out, i)) > .99999, String(n)));
});

test('every style opens, lies where its header says, and has all its faces outside out', async () => {
  for (const { id } of list) {
    const s = await open(id), { head } = s; assert.equal(s.pos.length, head.parts.face.verts * 3); assert.ok(s.idx.every(i => i < s.n), id); assert.ok(turned(s.pos, s.nor, s.idx, s.idx.length / 3) > .998, id + ' faces');
    let front = 0; for (let i = 0; i < s.n; i++) { if (Math.abs(s.cut[i * 2]) < 2e-4) front++; assert.ok(s.cut[i * 2 + 1] > .1 && s.cut[i * 2 + 1] <= 1.001); } assert.ok(front > s.n * .05, `${id}: ${front} of ${s.n} points on the front`);
    for (const r of [.10, .15, .20]) { let low = 9; for (let i = 0; i < s.n; i++) if (Math.abs(s.r[i] - r) < .0012) low = Math.min(low, s.pos[i * 3 + 2]); if (low < 9) near(S.backAt(head, r), low, .004, `${id} lowest at ${r}`); }
  }
});

test('bending: nothing asked changes nothing, and the light stays square to the surface at any depth and size', async () => {
  for (const id of ['duo-ten', 'cyclone', 'lace', 'turbofan']) {
    const s = await open(id), P = new Float32Array(s.n * 3), N = new Float32Array(s.n * 3), t = { r0: s.head.r0, r1: s.head.r1 }; S.reshape(s, {}, P, N); for (let i = 0; i < s.n * 3; i += 97) { near(P[i], s.pos[i], 1e-7, id); near(N[i], s.nor[i], 2e-4, id); }
    for (const [depth, inch, face] of [[.004, 17, .1], [.11, 23, .13], [.06, 21, -.02]]) {
      const d = inch * .0127 - S.SEAT; S.reshape(s, { depth, d, face }, P, N); let hub = 0, off = 0, n = 0; assert.ok(P.every(Number.isFinite) && N.every(Number.isFinite), id);
      for (let i = 0; i < s.n; i++) { near(Math.hypot(P[i * 3], P[i * 3 + 1]), S.sized(Math.min(s.r[i], .245), d), .0008, id); if (s.r[i] < t.r0 && Math.abs(s.cut[i * 2]) < 2e-4) { near(P[i * 3 + 2], face - depth, 3e-4, id + ' hub'); hub++; } if (s.r[i] > t.r1 && Math.abs(s.cut[i * 2]) < 2e-4) near(P[i * 3 + 2], face, 3e-4, id + ' edge'); } assert.ok(hub > 3);
      // Against the surface itself: a corner bent by hand a hair to each side, in the plane its light stands on.
      const w = r => (1 - Math.min(1, Math.max(0, (r - t.r0) / (t.r1 - t.r0)))) ** s.head.p, D = s.head.depth - depth, map = ([x, y, z]) => { const r = Math.hypot(x, y), k = S.sized(Math.min(r, .245), d) / r; return [x * k, y * k, z + D * w(r) + face]; };
      for (let i = 0; i < s.n; i += 41) { const r = s.r[i]; if (r > .243 || r < .031 || Math.abs(r - .07) < .001 || Math.abs(r - t.r0) < .001 || r > t.r1 - .004) continue; const n0 = point(s.nor, i), a = unit(cross(n0, Math.abs(n0[2]) < .9 ? [0, 0, 1] : [1, 0, 0])), b = cross(n0, a), p = point(s.pos, i), e = 1e-5, go = v => { const q = map(p.map((x, k) => x + v[k] * e)), o = map(p.map((x, k) => x - v[k] * e)); return q.map((x, k) => (x - o[k]) / 2 / e); }; const m = unit(cross(go(a), go(b))); n++; off = Math.max(off, 1 - dot(m, point(N, i))); }
      assert.ok(n > 60 && off < 1e-4, `${id} ${depth} ${inch}: ${off} over ${n}`); assert.ok(turned(P, N, s.idx, s.idx.length / 3) > .997, id + ' faces after bending');
    }
  }
});

test('a mirrored wheel: turned about and with its faces the other way round, its light is right too', async () => {
  const s = await open('cyclone'), P = s.pos.slice(), N = s.nor.slice(), I = s.idx.slice(); for (let i = 0; i < s.n; i++) { P[i * 3] *= -1; N[i * 3] *= -1; } assert.ok(turned(P, N, I, I.length / 3) < .002, 'inside out until the faces are turned, which three.js does for a scale below 0'); for (let t = 0; t < I.length; t += 3) [I[t], I[t + 1]] = [I[t + 1], I[t]]; assert.ok(turned(P, N, I, I.length / 3) > .998);
});

test('what is turned on the lathe faces outwards, and keeps its number of points whatever the sliders say', () => {
  for (const multi of [false, true]) { let count = 0; for (const W of [.178, .24, .33]) for (const dish of multi ? [.028, .06, .11] : [.012]) for (const d of [-.0381, 0, .0381]) for (const seg of [4, 1]) {
    const zl = W / 2 + .0075, zo = zl - dish, p = S.drum({ zl, zo, back: zo - .03, d, seat: W / 2, multi, seg }), h = new S.Heap(64); h.turn(p.lip, 48); h.turn(p.barrel, 48); if (seg === 4) { count ||= h.n; assert.equal(h.n, count); } assert.ok(h.pos.subarray(0, h.n * 3).every(Number.isFinite)); assert.ok(turned(h.pos, h.nor, h.idx, h.t) > .9999, `${multi} ${W} ${dish} ${d}`);
    for (const q of [...p.lip, ...p.barrel]) { near(Math.hypot(q[2], q[3]), 1, 1e-6, 'light'); assert.ok(q[0] > .15 && q[0] < S.sized(.2676, d) + 1e-9 && Math.abs(q[1]) < zl + 1e-9 && q[4] > .1 && q[4] <= 1, String(q)); }
    near(p.lip.at(-1)[1], p.barrel[0][1], 1e-9, 'lip and barrel meet'); near(p.lip.at(-1)[0], p.barrel[0][0], 1e-9, 'lip and barrel meet'); } }
  for (const f of ['bolt', 'lug', 'cap', 'lock', 'valve']) { const h = S[f](); assert.ok(turned(h.pos, h.nor, h.idx, h.t) > .999, f); } const h = S.hat(new S.Heap(64), { z: -.05, top: .02 }); assert.ok(turned(h.pos, h.nor, h.idx, h.t) > .99, 'hat'); const g = new S.Heap(64).turn(S.round(S.discRing(.196, .112, 0, .0095)), 60); assert.ok(turned(g.pos, g.nor, g.idx, g.t) > .9999, 'disc'); const t = new S.Heap(64).turn(S.plainTire({ R: .345, rimR: .254, width: .3, zl: .13 }), 36); assert.ok(turned(t.pos, t.nor, t.idx, t.t) > .999, 'tire'); for (let i = 0; i < t.n; i++) { const [x, y] = point(t.pos, i), n = point(t.nor, i); if (Math.hypot(x, y) > .344) assert.ok(x * n[0] + y * n[1] > 0, 'the tread faces the road'); } const c = new S.Heap(64).turn(S.clampRing(.13, 0), 60); assert.ok(turned(c.pos, c.nor, c.idx, c.t) > .999, 'clamp ring');
});

test('the valve stands in a gap between the spokes', async () => {
  for (const { id, multi } of list) { const s = await open(id), a = S.gap(s); assert.ok(Number.isFinite(a), id); if (['turbofan', 'dial', 'aero-five', 'honeycomb', 'terrace'].includes(id)) continue; const r = multi ? .197 : .226, x = r * Math.cos(a), y = r * Math.sin(a); let close = 9; for (let i = 0; i < s.n; i++) if (s.cut[i * 2] < .01) close = Math.min(close, Math.hypot(s.pos[i * 3] - x, s.pos[i * 3 + 1] - y)); assert.ok(close > .005, `${id}: ${close}`); }
});

test('the calipers: faces outside out, never deeper or further out than the fitment counts on', async () => {
  const buf = await S.unzip(await readFile(new URL('../src/rims/caliper.bin', import.meta.url))), { head, base } = S.header(buf); for (const [end, deep] of [['front', .0585], ['rear', .055]]) { const p = head[end], { pos, nor } = S.points(buf, base, p), idx = new Uint16Array(buf, base + p.idx, p.tris * 3), far = new Uint16Array(buf, base + p.far, p.farTris * 3); assert.ok(turned(pos, nor, idx, p.tris) > .995, end); assert.ok(turned(pos, nor, far, p.farTris) > .98, end + ' far'); for (let i = 0; i < p.verts; i++) { assert.ok(Math.hypot(pos[i * 3], pos[i * 3 + 1]) < .2148 && Math.abs(pos[i * 3 + 2]) <= deep, end); } }
});

test('a closed face has a hole for its valve, and nothing of the face stands in it', async () => {
  const s = await open('turbofan'), [r] = s.head.valve, a = S.gap(s), x = r * Math.cos(a), y = r * Math.sin(a); let close = 9, ring = 0; for (let i = 0; i < s.n; i++) { const d = Math.hypot(s.pos[i * 3] - x, s.pos[i * 3 + 1] - y); if (s.cut[i * 2] < .015) close = Math.min(close, d); if (d < .009) ring++; } assert.ok(close > .0054 && close < .0075, `${close}`); assert.ok(ring > 40, 'its edge is round');
});
test('the hollow in the sides of the spokes never ends in a step', async () => { for (const { id } of list) { const { head } = await open(id); assert.ok(head.jump <= .35, `${id}: ${head.jump} mm from one point to the next`); } });
test('marks read the same on both sides of a car, though the right side is a mirror image', async () => {
  const lean = (pos, from, to) => { let a = 0, b = 0; for (let i = from; i < to; i++) { const x = pos[i * 3], y = pos[i * 3 + 1]; a += x * y; b += Math.abs(x * y); } return a / b; };
  const L = S.cap(), R = S.cap(true), pick = h => { const at = []; for (let i = 0; i < h.n; i++) if (Math.abs(h.pos[i * 3 + 2] - .004) < 1e-6 && Math.hypot(h.pos[i * 3], h.pos[i * 3 + 1]) < .015) at.push(h.pos[i * 3], h.pos[i * 3 + 1], 0); return at; }, l = pick(L), r = pick(R); assert.ok(l.length > 20 && l.length === r.length); assert.ok(lean(l, 0, l.length / 3) * lean(r, 0, r.length / 3) < 0, 'mirrored once more, the right one leans like the left'); assert.ok(turned(R.pos, R.nor, R.idx, R.t) > .999, 'its faces are outside out');
  const buf = await S.unzip(await readFile(new URL('../src/rims/caliper.bin', import.meta.url))), { head, base } = S.header(buf); for (const end of ['front', 'rear']) { const p = head[end], { pos, nor } = S.points(buf, base, p), all = new Uint16Array(buf, base + p.idx, p.tris * 3), turned_ = new Uint16Array(buf, base + p.flipped, p.flippedTris * 3), mark = all.slice(p.mark[0] * 3); assert.equal(p.mark[0] + p.mark[1], p.tris); assert.ok(p.flippedTris === p.mark[1], `${end}: ${p.flippedTris} faces for ${p.mark[1]}`); assert.ok(turned(pos, nor, turned_, p.flippedTris) > .99);
    const slope = idx => { let xy = 0, xx = 0, mx = 0, my = 0; const P = [...idx].map(i => [pos[i * 3], pos[i * 3 + 1]]).filter(q => Math.abs(q[0]) < .0052); for (const q of P) { mx += q[0]; my += q[1]; } mx /= P.length; my /= P.length; for (const q of P) { xy += (q[0] - mx) * (q[1] - my); xx += (q[0] - mx) ** 2; } return xy / xx; }; assert.ok(slope(mark) * slope(turned_) < 0, end); }
});
