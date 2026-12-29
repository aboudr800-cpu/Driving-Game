"""Turns the game's lettering into shapes for UI/Sheet.cpp: Michroma for the dash, Barlow Condensed for the menu (both SIL Open Font License).
    pip install fonttools brotli mapbox_earcut numpy && python tools/unreal/make_glyphs.py <folder with the .woff2 files, src/fonts of the browser game>"""
import sys, numpy as np, mapbox_earcut as earcut
from fontTools.ttLib import TTFont
from fontTools.pens.recordingPen import DecomposingRecordingPen
FACES = [('michroma', 'Dash'), ('barlow-600', 'Plain'), ('barlow-700i', 'Strong'), ('barlow-500', 'Medium')]; TEXT = [chr(c) for c in range(32, 127)] + ['·', '–', '°', '’', '…'] + [chr(c) for c in range(0xC0, 0x100)]; pts, tris, rings, glyphs = [], [], [], []
def curve(a, ctrl, e, em):  # quadratic or cubic, in as many pieces as it takes to be right to a thousandth of the letters' size
    q = [np.array(k, 'f8') / em * 1000 for k in (a, *ctrl, e)]; bend = max(np.linalg.norm(q[k] - 2 * q[k + 1] + q[k + 2]) for k in range(len(q) - 2)); n = max(1, int(np.ceil(np.sqrt(bend * (1 if len(ctrl) == 1 else 3) / 4)))); t = np.linspace(0, 1, n + 1)[1:, None]; a, e = np.array(a, 'f8'), np.array(e, 'f8'); c = [np.array(k, 'f8') for k in ctrl]
    return (1 - t) ** 2 * a + 2 * t * (1 - t) * c[0] + t * t * e if len(c) == 1 else (1 - t) ** 3 * a + 3 * t * (1 - t) ** 2 * c[0] + 3 * t * t * (1 - t) * c[1] + t ** 3 * e
area = lambda p: float(np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1])) / 2
def inside(q, p): x, y = q; a, b = p, np.roll(p, -1, 0); c = (a[:, 1] > y) != (b[:, 1] > y); return int(np.sum(c & (x < (b[:, 0] - a[:, 0]) * (y - a[:, 1]) / np.where(b[:, 1] == a[:, 1], 1, b[:, 1] - a[:, 1]) + a[:, 0]))) % 2
def add(loops, wide):
    depth = [sum(inside(p[0], q) for j, q in enumerate(loops) if j != i) for i, p in enumerate(loops)]; first = (len(pts), len(tris), len(rings)); base = {}
    for i, p in enumerate(loops):
        if (area(p) < 0) != (depth[i] % 2 == 0): p = p[::-1]  # the outside runs one way round, holes the other
        loops[i] = p; base[i] = len(pts) - first[0]; pts.extend((round(x), round(y)) for x, y in p); rings.append(len(p))
    for i, p in enumerate(loops):
        if depth[i] % 2: continue
        holes = [j for j in range(len(loops)) if depth[j] == depth[i] + 1 and inside(loops[j][0], p)]; group = [i, *holes]; v = np.concatenate([loops[j] for j in group]); ends = np.cumsum([len(loops[j]) for j in group]).astype('u4'); idx = np.concatenate([base[j] + np.arange(len(loops[j])) for j in group]); tris.extend(int(idx[k]) for k in earcut.triangulate_float64(v, ends))
    glyphs.append((*first, len(pts) - first[0], len(tris) - first[1], len(rings) - first[2], round(wide)))
for file, _ in FACES:
    f = TTFont(f'{sys.argv[1]}/{file}.woff2'); gs, cmap, em = f.getGlyphSet(), f.getBestCmap(), f['head'].unitsPerEm
    for ch in TEXT:
        name = cmap.get(ord(ch)); loops = []; cur = []
        if name:
            pen = DecomposingRecordingPen(gs); gs[name].draw(pen)
            for op, a in pen.value:
                if op == 'moveTo': cur = [a[0]]
                elif op == 'lineTo': cur.append(a[0])
                elif op == 'qCurveTo':
                    ctrl, end = list(a[:-1]), a[-1]
                    if end is None: end = tuple((np.array(ctrl[0]) + ctrl[-1]) / 2); cur = [end]
                    for k, c in enumerate(ctrl): to = end if k == len(ctrl) - 1 else tuple((np.array(c) + ctrl[k + 1]) / 2); cur += [tuple(v) for v in curve(cur[-1], [c], to, em)]
                elif op == 'curveTo': cur += [tuple(v) for v in curve(cur[-1], a[:2], a[2], em)]
                elif op in ('closePath', 'endPath') and cur:
                    p = np.array(cur, 'f8') / em * 1000; p = p[np.linalg.norm(p - np.roll(p, 1, 0), axis=1) > .8]
                    if len(p) > 2: loops.append(p)
        add(loops, (gs[name].width if name else 500) / em * 1000)

join = lambda v: ',\n'.join(','.join(map(str, v[i:i + 60])) for i in range(0, len(v), 60)); flat = [k for p in pts for k in p]
open('unreal/Source/ForARide/UI/Glyphs.inc', 'w').write(f'// Written by tools/unreal/make_glyphs.py from Michroma and Barlow Condensed (SIL Open Font License 1.1). Do not edit by hand.\nstatic const int16_t GlyphPoints[] = {{{join(flat)}}};\nstatic const uint16_t GlyphCorners[] = {{{join(tris)}}};\nstatic const uint16_t GlyphRings[] = {{{join(rings)}}};\nstatic const Glyph Glyphs[] = {{{", ".join("{" + ",".join(map(str, g)) + "}" for g in glyphs)}}};\n'); print(len(glyphs), 'letters,', len(pts), 'points')
