"""Where the big map's city stands: on both sides of the bay, with a downtown on each, and twelve neighborhoods outside it. Square by square, for tools/unreal/city_layout.py, which lays the streets and houses.
    python tools/world/city.py <world.ride> <lines.pkl> <canyon_lots.json of export_city.mjs> <world_lots.json to write>
The squares are the canyon town's own, 46 m, carried on over the whole map, so that the town keeps its streets. ways: where a street comes out onto a road: [road point, 0 for a street that runs north and south or 1, its x or z]."""
import json, pickle, struct, sys, numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
from level import HOMES, city_edge
b = open(sys.argv[1], 'rb').read(); H = struct.unpack('<16i', b[:64]); F = struct.unpack('<8f', b[64:96]); n, L, N = H[2:5]; o = 96 + 32 * L; P = np.frombuffer(b, dtype=[('f', '<f4', 9), ('b', 'u1', 4)], count=n, offset=o); f = P['f'].astype(float); C = np.frombuffer(b, '<u2', N * N, o + 40 * n + 24 * H[7] + 36 * H[8]).reshape(N, N) * float(F[2]) + F[1]; pads = np.frombuffer(b, '<f4', 9 * H[8], o + 40 * n + 24 * H[7]).reshape(-1, 9)
lines, _ = pickle.load(open(sys.argv[2], 'rb')); MID = np.array([18048., 10496.]); G = 46.; SHIFT = np.array([5824., 15232.]) - MID; D = json.load(open(sys.argv[3])); old = np.array(D['lots']); starts = np.cumsum([0] + [len(l['p']) for l in lines]); canyon = next(int(starts[k]) for k, l in enumerate(lines) if l['old'] == 'canyon')
TALL = [(19.75, 13.7, 1.5, 1.), (25.3, 12.6, 1.25, .85), (18.6, 10.6, .9, .3), (27.2, 14.4, .9, .35)]  # where houses grow tall: middle, how far, how much
x0, z0 = old[0, :2] + SHIFT; i0, j0 = int(-((x0 + F[0] / 2) // G)), int(-((z0 + 10496) // G)); W, Z_ = int(F[0] // G) - 1, int(20900 // G); X, Z = x0 + (np.arange(W) + i0) * G, z0 + (np.arange(Z_) + j0) * G; a, c = (int(old[0, 2]) + i0 + np.arange(W)) % 5, (int(old[0, 3]) + j0 + np.arange(Z_)) % 4; GX, GZ = np.meshgrid(X, Z, indexing='ij'); KX, KZ = (GX + MID[0]) / 1000, (GZ + MID[1]) / 1000
rng = np.random.default_rng(12); rough = nd.zoom(nd.gaussian_filter(rng.normal(size=(W // 8 + 2, Z_ // 8 + 2)), 1.2), 8, order=1)[:W, :Z_] * 1.1
soft = lambda lo, hi, v: (lambda t: t * t * (3 - 2 * t))(np.clip((v - lo) / (hi - lo), 0, 1))
city = soft(-.25, .25, city_edge(KX, KZ) + rough * .25); home = np.max([soft(1.25, .75, np.hypot(KX - x, KZ - z) / r + rough * .2) for x, z, r in HOMES.values()], 0); town = np.maximum(city, home); tall = np.max([k * soft(r, .15 * r, np.hypot(KX - x, KZ - z)) for x, z, r, k in TALL], 0) * (city > .45)
g = lambda x, z: nd.map_coordinates(C, [(z + F[0] / 2) / (F[0] / N) - .5, (x + F[0] / 2) / (F[0] / N) - .5], order=1); wet = np.min([g(GX + p, GZ + q) for p in (-46, 0, 46) for q in (-46, 0, 46)], 0) < 1.6; town[wet] = 0
own = np.repeat(np.arange(len(lines)), np.diff(starts)); near = lambda some, d: np.isfinite(cKDTree(some[:, [0, 2]]).query(np.stack([GX, GZ], -1), distance_upper_bound=d)[0]); ramp = np.isin(own, [k for k, l in enumerate(lines) if l['oneway']]); park = np.isin(own, [k for k, l in enumerate(lines) if l['old'] == 'racepark']); town[near(f[ramp][::4], 62.) | near(f[park][::4], 420.) | near(f[own == 0][::4], 52.)] = 0  # the highway keeps to itself, its ramps too
was = np.round((old[:, :2] + SHIFT - [X[0], Z[0]]) / G).astype(int); town[was[:, 0], was[:, 1]] = np.where(old[:, 9] > 0, 0, old[:, 4]); tall[was[:, 0], was[:, 1]] = old[:, 5]; kind = (home > city) & (town > .3); kind[was[:, 0], was[:, 1]] = False
on = town > .45; ways = [[int(q[0]) + canyon, 0, float(q[2] + SHIFT[0])] for q in D['gates']]; ends = np.concatenate([[starts[k], starts[k + 1] - 1] for k, l in enumerate(lines) if not l['loop'] and l['old'] != 'racepark']); junction = cKDTree(f[np.r_[ends, np.nonzero(ramp)[0][::6]]][:, [0, 2]])
sq = lambda x, z: (np.clip(np.round((x - X[0]) / G).astype(int), 0, W - 1), np.clip(np.round((z - Z[0]) / G).astype(int), 0, Z_ - 1))
for k, l in enumerate(lines):
    if l['old'] == 'racepark' or l['oneway'] or l['divided']: continue
    q = f[starts[k]:starts[k + 1]]; kn, gu = P['b'][starts[k]:starts[k + 1], 0], P['b'][starts[k]:starts[k + 1], 1:3]
    for ax, at, ph in ((0, X, a), (1, Z, c)):  # a street x = at (0) runs along z; it meets the road where that crosses it squarely enough
        for s in at[ph == 0]:
            v = q[:, 0 if ax == 0 else 2] - s
            for i in np.nonzero((v[:-1] <= 0) != (v[1:] <= 0))[0]:
                x, z = q[i, 0], q[i, 2]; across = abs(q[i, 3 if ax == 0 else 4])
                if across < .72 or kn[max(0, i - 8):i + 9].any() or not on[sq(np.array(x), np.array(z))] or junction.query([x, z])[0] < 75: continue
                if (gu[max(0, i - 4):i + 5] == 5).any() or (np.hypot(np.maximum(np.abs((x - pads[:, 0]) * pads[:, 2] + (z - pads[:, 1]) * pads[:, 3]) - pads[:, 5], 0), 0 * pads[:, 0] + np.minimum(np.abs((z - pads[:, 1]) * pads[:, 2] - (x - pads[:, 0]) * pads[:, 3]), 999)) < pads[:, 6] + 45).any(): continue
                if all(abs(w[0] - (starts[k] + i)) > 6 for w in ways): ways.append([int(starts[k] + i), ax, float(s)])
I, J = np.nonzero(town > .3); far = cKDTree(f[::4, [0, 2]]).query(np.c_[X[I], Z[J]])[0]; y = g(X[I], Z[J])
json.dump(dict(grid=G, keys=['x', 'z', 'a', 'b', 'town', 'tall', 'home', 'far', 'y', 'pad'], gates=[], ways=ways, lots=[[round(float(v), 3) for v in r] for r in np.c_[X[I], Z[J], a[I], c[J], town[I, J], tall[I, J], kind[I, J], far, y, 0 * far]]), open(sys.argv[4], 'w')); print(int(on.sum()), 'squares of town,', int((on & kind).sum()), 'of them neighborhoods,', len(ways), 'streets that meet a road')
