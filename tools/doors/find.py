"""Finds one's way in a car's model, for writing its doors down:
  find.py pieces <car>                                  the loose pieces near both doors (over 13 triangles): D already goes with a door, S with the check strap, . stays; and whether the other side has the same one
  find.py edges <car> <L|R> <part> <door|body> x0 x1 y0 y1 z0 z1    open edges of a part in a box, as lines of points: what a new panel has to reach
  find.py wire <car> <part> <zy|xy|zx> x0 x1 y0 y1 z0 z1 out.png    its triangles in a box, flat, with a scale: where to cut
(python with numpy, scipy, pillow)"""
import os, sys, json, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import build as B
what, car = sys.argv[1:3]; a = sys.argv[3:]; h, parts, _ = B.model(car); path = f'{B.HERE}/{car}.json'; d = json.load(open(path)) if os.path.exists(path) else {'sides': []}
f = lambda v: ' '.join('%.3f' % x for x in v)
if what == 'pieces':
    sel = {i: s for i, _, s, _ in B.choose(d, parts)[0]}
    for p in parts:
        if p['group'].startswith(('wheel', 'caliper', 'steering')): continue
        L, lo, hi, cnt = B.pieces(p['V'], p['F']); near = lambda s: [k for k in np.where(cnt > 13)[0] if (hi[k][0] < -.45 if s < 0 else lo[k][0] > .45) and lo[k][2] < 1.1 and hi[k][2] > -1.1]; l, r = near(-1), near(1)
        if not l and not r: continue
        print('##', p['i'], p['group'], p['mat'], h['mats'][p['mat']].get('role', ''))
        for side, mine, others in (('L', l, r), ('R', r, l)):
            for k in sorted(mine, key=lambda k: -cnt[k]):
                m = L == k; w = sel.get(p['i'], {}); to = 'D' if any(w[s][m].mean() > .5 for s in B.SIDES if s in w) else 'S' if any(w[s][m].any() for s in ('strapL', 'strapR') if s in w) else '.'; off = min((abs(lo[j] - lo[k])[1:].max() + abs(hi[j] - hi[k])[1:].max() + abs(lo[j][0] + hi[k][0]) + abs(hi[j][0] + lo[k][0]) for j in others), default=9)
                if side == 'L' or off > .01: print(side, to, cnt[k], '|', f(lo[k]), '|', f(hi[k]), '' if off < .01 else '| no such piece on the other side')
elif what == 'edges':
    side, i, who = a[0], int(a[1]), a[2]; lim = np.array(a[3:9], float).reshape(3, 2); p = parts[i]; s = next((x for x in B.choose(d, parts)[0] if x[0] == i), None); n = len(p['F']); mine = s[2].get(side, np.zeros(n, bool)) if s else np.zeros(n, bool); m = mine if who == 'door' else ~np.any([*s[2].values(), s[3]], 0) if s else ~mine
    _, w = np.unique(np.round(p['V'] * 2e3).astype(int), axis=0, return_inverse=True); w = w.ravel(); F = w[p['F'][m]]; F = F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]; u, c = np.unique(np.sort(np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]), 1), axis=0, return_counts=True); Q = np.zeros((w.max() + 1, 3)); Q[w] = p['V']; ok = lambda P: ((P >= lim[:, 0]) & (P <= lim[:, 1])).all(1); u = u[c == 1]; u = u[ok(Q[u[:, 0]]) & ok(Q[u[:, 1]])]; to = {}; seen = set()
    for x, y in u: to.setdefault(x, []).append(y); to.setdefault(y, []).append(x)
    for st in sorted(to, key=lambda k: len(to[k]) != 1):
        if st in seen: continue
        c = [st]; seen.add(st)
        while (x := [k for k in to[c[-1]] if k not in seen]): c.append(x[0]); seen.add(x[0])
        P = Q[c]; long = np.linalg.norm(np.diff(P, axis=0), axis=1).sum()
        if long > .02: print(len(P), '%.3f m' % long, ' '.join('/'.join('%.3f' % k for k in v) for v in (P if len(P) < 30 else P[::len(P) // 24])))
else:
    from PIL import Image, ImageDraw
    i, ax = int(a[0]), a[1]; lim = np.array(a[2:8], float).reshape(3, 2); p = parts[i]; T = p['V'][p['F']]; C = T.mean(1); s = ((C >= lim[:, 0]) & (C <= lim[:, 1])).all(1); u, v = 'xyz'.index(ax[0]), 'xyz'.index(ax[1]); w = 3 - u - v; k = 1200 / (lim[u, 1] - lim[u, 0]); im = Image.new('RGB', (1200, int((lim[v, 1] - lim[v, 0]) * k)), 'white'); D = ImageDraw.Draw(im); n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    for t in sorted(np.where(s)[0], key=lambda t: -C[t, w]): c = int(255 * (.35 + .6 * abs(n[t, w]))); D.polygon([((q[u] - lim[u, 0]) * k, (lim[v, 1] - q[v]) * k) for q in T[t]], fill=(c, c, int(c * (C[t, w] - lim[w, 0]) / (lim[w, 1] - lim[w, 0]))), outline=(0, 0, 0))
    for q, (lo, hi) in enumerate((lim[u], lim[v])):
        g = 10 ** np.floor(np.log10((hi - lo) / 3))
        for x in np.arange(np.ceil(lo / g) * g, hi, g): at = (x - lo) * k if q == 0 else (hi - x) * k; D.line([(at, 0), (at, 12)] if q == 0 else [(0, at), (12, at)], fill='red'); D.text((at + 2, 12) if q == 0 else (14, at - 5), '%.3g' % x, fill='red')
    im.save(a[8])
