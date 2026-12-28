"""The roads of the forest map, found with the canyon's road engineer (see canyon_roads.py): tight, flowing two-lane roads, three ways over the mountains,
one along the lake and a dead end up to the lookout. Writes ways.npz, spots.json and map.png. python forest_roads.py OUT"""
import sys, json, numpy as np
from scipy import ndimage as nd
from canyon_roads import OUT, H, M, C, N, SIZE, low, shore, near, px, route

def pic(w): return np.array(w)[:, :2] * 1100 / M

if __name__ == '__main__':
    calm = dict(grade=.085, turn=2, bend=5., tunnel=0, bridge=3.6, sides=.8, steep=70., far=16); wild = dict(grade=.10, turn=3, bend=1.5, tunnel=0, bridge=4., sides=.6, steep=80., far=14)
    by_lake = 1.2 * np.clip((shore - 60) / 200, 0, 1); head = lambda w: (int(w[-1][0]), int(w[-1][1]))
    # The big loop, driven round the clock: along the valley, up the eastern shoulder, over the northern woods and down the far side of the lake.
    stops = [px(430, 735), px(610, 760), px(800, 742), px(945, 660), px(905, 500), px(800, 395), px(660, 300), px(500, 300), px(350, 285), px(262, 400), px(270, 540), px(320, 700)]; used = np.zeros((M, M)); parts = []
    for i, a in enumerate(stops):
        b = stops[(i + 1) % len(stops)]; a = head(parts[-1]) if parts else a; last = i == len(stops) - 1; w = route([a, stops[0] if last else b], False, used, start=parts[-1][-1][3] if parts else -1, finish=parts[0][0][3] if last else -1, exact=last, **(calm if i in (0, 1, 8, 9, 10) else wild)); used = used + near(w[:-10], 110, 4.); parts.append(w)
    loop = np.concatenate([parts[0]] + [w[1:] for w in parts[1:]])[:-1]; pick = lambda x, y: tuple(int(v) for v in loop[np.argmin(np.hypot(*(pic(loop) - (x, y)).T) + 50 * (loop[:, 2] > 0))][:2]); busy = near(loop, 90, 4.); roads = []
    def add(name, *pts, extra=0., **k):
        global busy
        w = route(list(pts), False, busy + extra, **{**wild, **k}); busy = busy + near(w, 80, 5.); roads.append((name, w)); return w
    over = add('Switchback Pass', pick(640, 755), px(655, 610), px(690, 480), pick(690, 310)); add('Lakeside Road', pick(470, 300), px(455, 480), px(470, 610), pick(470, 745), extra=by_lake, bend=6.)
    top = over[np.argmax(low[over[:, 1], over[:, 0]])]; Y, X = np.mgrid[:M, :M]; reach = np.hypot(X - top[0], Y - top[1]); peak = np.where((reach > 25) & (reach < 75) & (near(loop, 260, 1.) == 0), low, -1e9); y, x = np.unravel_index(peak.argmax(), peak.shape)
    add('Lookout Road', tuple(int(v) for v in top[:2]), (int(x), int(y)), grade=.13); add('Cedar Hollow', pick(815, 735), px(800, 600), pick(870, 455))
    np.savez(OUT + '/ways.npz', loop=loop, **{f'road{i}': w for i, (_, w) in enumerate(roads)})
    ways = [('Timber Loop', np.concatenate([loop, loop[:1]]))] + roads; total = 0
    for name, w in ways:
        d = np.diff(w[:, :2].astype(float), axis=0) * C; l = np.hypot(*d.T).sum() / 1609; total += l; a = np.unwrap(np.arctan2(d[:, 1], d[:, 0])); up = low[w[:, 1], w[:, 0]]; print(f'{name}: {l:.1f} mi, {np.abs(np.diff(a)).sum() * 57.3 / l:.0f} degrees of bend a mile, {up.min():.0f} to {up.max():.0f} m')
    print(f'{total:.1f} mi in all'); json.dump({n: pic(w).round(1).tolist() for n, w in ways}, open(OUT + '/ways.json', 'w'))
