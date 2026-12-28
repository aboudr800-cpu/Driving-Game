// The five tyres of our own brand, SLIPSTREAM. Both the shape in the game (src/tireKit.js) and the pictures (tools/rims/tires.py) are made from this one table, so cuts in the metal and in the picture always lie on top of each other.
// Everything here is in millimetres. "Across" the tread runs from the outer shoulder (0) over the tread to the inner shoulder (D). "Up" the wall runs from where the rubber leaves the rim (0) to the shoulder (L).
//   shape: lean = how much further in the shoulder stands than the widest part, round = radius of the shoulder, crown = how much lower the tread is at its edge than in the middle, belly = where the wall is widest (0 rim, 1 shoulder), drop = where wall and tread pictures meet, below the top
//   tread: D across, S of it is the curved shoulder on each side, P pitches round the tyre, N of them in the picture, skew = how the pattern leans [across, pitches], grooves [middle, width, depth], slots cut into the shape [from, to, depth, fade at from, fade at to], cut = [start, width] of those slots as part of a pitch
//   wall: L, bulges of the rubber itself [from, to, height, softness], stretchy = blank strips that take up the difference on a taller tyre, size = where the size stands { u: middle, v: middle, h: height of the letters }
export const KINDS = {
  street: { id: 'street', name: 'TARMAC GT', note: 'Quiet, grips well, works in the rain',
    shape: { lean: 11, round: 17, crown: 5, belly: .47, drop: 15 },
    tread: { D: 290, S: 27, P: 66, N: 2, skew: [[0, .16], [27, .10], [80, -.16], [92, -.22], [137, -.36], [183, -.52], [226, -.66], [255, -.74], [290, -.78]], grooves: [[92, 9, 7], [137, 12.5, 7.4], [183, 12.5, 7.4], [225, 9, 7]], slots: [[3, 78, 5.6, 12, 3], [237, 287, 5.2, 3, 12]], cut: [.42, .125] },
    wall: { L: 68, bulge: [[3.5, 13, 3.2, 3], [57, 70, .5, 1.5]], stretchy: [[21, 24], [43, 46]], size: { u: .80, v: 33.5, h: 9.2 }, paint: null } },
  semi: { id: 'semi', name: 'LAPTIME RS', note: 'For the track, still allowed on the road',
    shape: { lean: 8, round: 13, crown: 3.5, belly: .5, drop: 13 },
    tread: { D: 290, S: 23, P: 34, N: 1, skew: [[0, .10], [23, .07], [60, -.05], [103, -.26], [150, -.40], [190, -.52], [230, -.66], [290, -.74]], grooves: [[110, 11, 6], [176, 11, 6]], slots: [[34, 92, 5, 5, 5], [196, 262, 5, 5, 5]], cut: [.40, .085] },
    wall: { L: 64, bulge: [[3.5, 12, 3, 3], [54, 66, .6, 1.2]], stretchy: [[20, 22.5], [41, 43.5]], size: { u: .80, v: 32, h: 8.6 }, paint: null } },
  track: { id: 'track', name: 'DOWNFORCE SL', note: 'Full slick: huge grip when dry, none when wet',
    shape: { lean: 13, round: 24, crown: 4, belly: .46, drop: 18 },
    tread: { D: 290, S: 32, P: 64, N: 8, skew: [[0, 0], [290, 0]], grooves: [], slots: [], cut: [.4, .1] },
    wall: { L: 66, bulge: [[3.5, 11, 2.2, 3]], stretchy: [[17, 19], [47, 50]], size: { u: .815, v: 33, h: 10.5 }, paint: 0xf2a516 } },
  drift: { id: 'drift', name: 'SIDEWAYS', note: 'Lets go softly and lasts for many slides',
    shape: { lean: 10, round: 15, crown: 4, belly: .48, drop: 14 },
    tread: { D: 290, S: 25, P: 52, N: 2, skew: [[0, -.62], [25, -.55], [70, -.33], [106, -.13], [145, 0], [184, -.13], [220, -.33], [265, -.55], [290, -.62]], grooves: [[105, 10.5, 7], [185, 10.5, 7]], slots: [[2, 100, 6.4, 11, 0], [190, 288, 6.4, 0, 11]], cut: [.40, .19] },
    wall: { L: 66, bulge: [[3.5, 13, 3.4, 3], [55, 68, .7, 1.2]], stretchy: [[20, 22.5], [43, 45.5]], size: { u: .80, v: 33, h: 9.2 }, paint: 0xd9dbdc } },
  drag: { id: 'drag', name: 'LAUNCH', note: 'Best off the line, nervous in corners',
    shape: { lean: 5, round: 11, crown: 1.2, belly: .52, drop: 11 },
    tread: { D: 290, S: 20, P: 64, N: 8, skew: [[0, 0], [290, 0]], grooves: [[72, 4, 4], [145, 4, 4], [218, 4, 4]], slots: [], cut: [.4, .1] },
    wall: { L: 100, bulge: [[3, 9, 1.4, 2.5]], stretchy: [[15, 20], [80, 86]], size: { u: .855, v: 52, h: 9.4 }, paint: 0xe9e8e2 } },
};
// A smooth line through the points of `skew` (each piece a cubic whose slope at a point is that of its neighbours).
export function lean(k, x) {
  const p = k.tread.skew; let i = 1; while (i < p.length - 1 && p[i][0] < x) i++; const s = j => { const a = p[Math.max(0, j - 1)], b = p[Math.min(p.length - 1, j + 1)]; return (b[1] - a[1]) / (b[0] - a[0]); };
  const [x0, y0] = p[i - 1], [x1, y1] = p[i], h = x1 - x0, t = Math.min(1, Math.max(0, (x - x0) / h)), q = 1 - t; return y0 * q * q * (1 + 2 * t) + y1 * t * t * (3 - 2 * t) + h * t * q * (s(i - 1) * q - s(i) * t);
}
// The blocks of a real tyre are not all of one length, so that it does not sing one note. Where each pitch starts, as a part of half a turn (the order repeats twice round).
export function pitches(k) { const n = k.tread.P / 2, w = [], S = [1, 1.13, 1, .89, .89, 1, 1.13, 1.13, .89]; let sum = 0; for (let i = 0; i < n; i++) sum += w[i] = k.tread.N > 2 ? 1 : S[(i * 7 + (i >> 2)) % 9]; const at = [0]; for (let i = 0; i < n; i++) at.push(at[i] + w[i] / sum); at[n] = 1; return at; }
// The letters of the size, side by side in glyphs.webp: a row 64 high, letters 46 high; `at`: where each starts and how wide it is (tires.py prints this line).
export const GLYPHS = { text: '0123456789/ZR().YXLWVx-', high: 64, cap: 46, at: [[2,49],[53,31],[86,45],[133,47],[182,50],[234,45],[281,47],[330,42],[374,47],[423,47],[472,29],[503,48],[553,49],[604,26],[632,26],[660,20],[682,52],[736,52],[790,42],[834,74],[910,53],[965,41],[1008,35]] };
// How a size is written on each kind.
export function sizeText(kind, { R, rimR, width }) {
  const w = Math.max(145, Math.round((width * 1000 - 5) / 10) * 10 + 5), rim = Math.round(rimR * 2 / .0254), aspect = Math.max(20, Math.round((R - rimR) * 1000 / w * 20) * 5), metric = `${w}/${aspect} ZR${rim}`;
  if (kind === 'track') return `${Math.round(w / 10) * 10}/${Math.round(R * 200) * 10}-${rim}`; if (kind === 'drag') return `${metric} ${(R * 2 / .0254).toFixed(1)}x${Math.round(width / .0254 * 2) / 2}`;
  // What it may carry: a formula laid through the tables of the tire makers (within one step of 18 real sizes), and what that means in kilos.
  return `${metric} (${loadIndex(w, aspect, rim)}Y) XL`;
}
export const loadIndex = (w, aspect, rim) => Math.round(137.548 * Math.log10(w) + 76.014 * Math.log10(aspect) + 61.13 * Math.log10(rim) - 430.631);
