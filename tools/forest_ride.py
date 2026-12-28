"""The forest map as a file to drive on, the same kind the canyon has (tools/unreal/ride_map.mjs says what is in it). Needs land.npz and roads.npz.
    python tools/forest_ride.py <work folder> <out folder>"""
import sys, os, struct, numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
import forest_ground as fg
WORK, OUT = sys.argv[1:3]; fg.load(WORK); SIZE, N, TILE, SQ, NEAR = 12288., 3072, 64., 64, 72.
HALF, SHOULDER, LANE = 3.6, 1.8, 1.85; GROUND, BRIDGE = 0, 2; BARE, STEEL, PARAPET, JOIN = 0, 1, 5, 7  # as in canyon.js
points, lines, first = [], [], 0; names = list(fg.roads); every = np.concatenate([fg.roads[k][:, :2] for k in names]); of = np.concatenate([np.full(len(fg.roads[k]), i) for i, k in enumerate(names)]); tree = cKDTree(every)
for k, name in enumerate(names):
    r = fg.roads[name]; n = len(r); loop = name == 'Timber Loop'; mode = 'wrap' if loop else 'nearest'; p, y, over = r[:, :2], r[:, 2], r[:, 3] > 0
    d = np.stack([(np.roll(p[:, i], -1) - np.roll(p[:, i], 1)) if loop else np.gradient(p[:, i]) for i in (0, 1)], 1); d /= np.maximum(np.hypot(*d.T), 1e-6)[:, None]; e = np.roll(d, -1, 0); turn = d[:, 1] * e[:, 0] - d[:, 0] * e[:, 1]
    if not loop: turn[-1] = 0
    meet = np.full(n, 1e9)  # how far the nearest other road is; roads lie flat where they meet
    dist, i = tree.query(p, k=60, distance_upper_bound=40); other = np.where(np.isfinite(dist) & (of[np.minimum(i, len(of) - 1)] != k), dist, 1e9).min(1); meet = np.minimum(meet, nd.minimum_filter1d(other, 25, mode=mode))
    bank = np.clip(nd.gaussian_filter1d(turn, 6, mode=mode) * (4.5 if loop else 2.6), -.065, .065) * np.clip((meet - 8) / 25, 0, 1); bank = nd.gaussian_filter1d(bank, 8, mode=mode)
    side = {}
    for s in (-1, 1):  # a rail wherever the land falls away, as on the canyon map, and none where roads meet
        at = lambda l: fg.ground(p[:, 0] - d[:, 1] * l * s, p[:, 1] + d[:, 0] * l * s, np.zeros(n))[0] - y
        drop = np.minimum(np.minimum(at(HALF + 7), at(HALF + 12) * .7), at(HALF + 19) * .45) < -2.6; drop = nd.binary_closing(np.pad(drop, 20, mode='edge'), iterations=9)[20:-20]; drop = nd.binary_opening(np.pad(drop, 20, mode='edge'), iterations=6)[20:-20]
        g = np.where(over, PARAPET, np.where(meet < 16, JOIN, np.where(drop, STEEL, BARE))); edge = np.select([g == PARAPET, g == JOIN, g == STEEL], [HALF + .55, HALF + SHOULDER + 1.6, HALF + .95], HALF + SHOULDER)
        for way in (1, -1):  # it narrows gently to where a rail or wall begins, so nothing catches a car's nose
            for c in range(2 * n):
                j = c % n if way > 0 else n - 1 - c % n; q = j - way
                if g[j] in (BARE, JOIN) and (loop or 0 <= q < n): edge[j] = min(edge[j], edge[q % n] + .2)
        side[s] = (edge, g)
    lines.append((first, n, int(loop), float(np.hypot(*np.diff(p, axis=0).T).mean()))); first += n
    a = np.zeros(n, dtype=[('f', '<f4', 9), ('b', 'u1', 4)]); a['f'] = np.column_stack([p[:, 0], y, p[:, 1], d, bank, np.full(n, HALF), side[-1][0], side[1][0]]); a['b'] = np.column_stack([np.where(over, BRIDGE, GROUND), side[-1][1], side[1][1], np.zeros(n)]); points.append(a); print(name, n, 'points, rails', int(((side[-1][1] == STEEL).sum() + (side[1][1] == STEEL).sum()) * 2), 'm, bridges', int(over.sum() * 2), 'm, lean to', round(float(np.abs(bank).max()), 3))
want = {(int(np.floor((x + a * NEAR) / TILE)), int(np.floor((z + b * NEAR) / TILE))) for x, z in every[::4] for a in (-1, 0, 1) for b in (-1, 0, 1)}; want = sorted(want); g = np.arange(SQ + 1.); u, v = np.meshgrid(g, g); tiles = []
for s in range(0, len(want), 400):
    part = np.array(want[s:s + 400]); X = (part[:, 0, None, None] * TILE + u[None]).ravel(); Z = (part[:, 1, None, None] * TILE + v[None]).ravel(); tiles.append(fg.ground(X, Z, np.zeros(len(X)))[0].reshape(len(part), -1))
tiles = np.concatenate(tiles); c = (np.arange(N) + .5) * SIZE / N - SIZE / 2; coarse = np.concatenate([fg.ground(*(w.ravel() for w in np.meshgrid(c, c[j:j + 256])), np.full(N * len(c[j:j + 256]), 1200.))[0] for j in range(0, N, 256)]).astype('f')
low = float(np.floor(coarse.min())); step = max(.002, (float(coarse.max()) - low + 1) / 65535); base = (tiles.min(1) - .01).astype('<f4'); os.makedirs(OUT, exist_ok=True)
with open(OUT + '/forest.ride', 'wb') as f:
    f.write(struct.pack('<16i', 0x45444952, 2, first, len(lines), N, len(want), SQ, 0, 0, *[0] * 7)); f.write(struct.pack('<8f', SIZE, low, step, TILE, 0, 0, 0, 0)); [f.write(struct.pack('<3i5f', *l, LANE, 0, 0, 0)) for l in lines]; [f.write(a.tobytes()) for a in points]; f.write(np.round((coarse - low) / step).astype('<u2').tobytes())
    head = np.zeros(len(want), dtype=[('k', '<i4', 2), ('l', '<f4')]); head['k'] = want; head['l'] = base; f.write(head.tobytes()); f.write(np.clip(np.round((tiles - base[:, None]) * 100), 0, 65535).astype('<u2').tobytes())
print('forest.ride', os.path.getsize(OUT + '/forest.ride') // 1000000, 'MB,', first, 'road points,', len(want), 'fine tiles')
