"""The land of the forest map: steep wooded mountains round a long lake, a river valley running down to it, and a high pass across the middle.
Made the same way as the canyon (see canyon_land.py, whose erosion it uses). Writes land.npz. python forest_land.py OUT"""
import sys, numpy as np
from scipy import ndimage as nd
import canyon_land as cl
from canyon_land import SIZE, N, noise, step, route, steepest, carve, slump, rain

OUT = sys.argv[1]; rng = np.random.default_rng(4); LAKE = 0.  # the lake's surface; the game takes everything below 0 for water


def plan(n):
    """x goes east, z south. The lake lies west of the middle, bent like a finger; the river comes to it from the east."""
    g = (np.arange(n) + .5) / n * SIZE - SIZE / 2; x, z = np.meshgrid(g, g); w, v = 420 * noise(n, 2300, 3, 3), 420 * noise(n, 2100, 4, 3); X, Z = x + w, z + v
    mid = -2050 + 620 * np.sin(Z / 1500); lake = np.hypot((X - mid) / 430, np.clip(np.abs(Z + 350) - 1500, 0, None) / 430) < 1 + .25 * noise(n, 420, 8, 3)
    line = 1500 + 900 * np.tanh((X + 1500) / 1700) + 260 * np.sin(X / 900); valley = np.clip(1 - np.abs(Z - line) / (210 + .05 * np.clip(X + 2000, 0, None)), 0, 1) * step(-2400, -1700, X)
    return X, Z, lake, valley


def main():
    h = None
    for n, steps in ((512, 90), (1024, 12)):
        cell = SIZE / n; X, Z, lake, valley = plan(n); low = lake | (valley > .35); base = np.where(lake, LAKE - 4, LAKE + 6 + 26 * step(-2000, 6000, X)); fixed = low.copy(); fixed[[0, -1]] = True; fixed[:, [0, -1]] = True
        d = nd.distance_transform_edt(~low) * cell; away = step(60, 1500, d); spine = np.exp(-((Z + 900 - .25 * X) / 1150) ** 2) * step(-1700, 300, X); north = np.exp(-((Z + 4300) / 1300) ** 2); west = np.exp(-((X + 4600) / 1100) ** 2); south = np.exp(-((Z - 4300) / 1250) ** 2)
        lift = .37 * away * (.22 + .85 * spine + .62 * north + .7 * west + .55 * south) * (.8 + .35 * noise(n, 1900, 5, 3)); lift = np.clip(lift, .01, None); lift[fixed] = 0; hard = 6.4e-3 * np.exp(.6 * noise(n, 1000, 7, 4)); dt = 22.
        if h is None: h = base + rng.random((n, n)) * 4 + 40 * lift
        else: h = nd.zoom(h, n / h.shape[0], order=3); h = np.where(fixed, base, h) + rng.random((n, n)) * .8; dt = 6.
        for k in range(steps):
            to, order, full = route(h, fixed); h = full; steepest(h, to, fixed, rng.random(4099) * .7 + .5); order = np.argsort(h.ravel(), kind='stable'); carve(h, lift, hard, fixed, to, order, cell, dt, .47, 0.)
            h = np.where(fixed, h, nd.gaussian_filter(h, .34))
            if k % 5 == 4: slump(h, fixed, cell, np.full((n, n), .82), 1)
        print(n, 'top', h.max().round(), flush=True)
    # Rounder than the canyon: soil and roots hold these slopes, and rock only shows where they are steepest.
    X, Z, lake, valley = plan(N); cell = SIZE / N; h = nd.zoom(h, N / h.shape[0], order=3, mode='nearest', grid_mode=True); h = nd.gaussian_filter(h, 2.2); hill = np.clip((h - LAKE) / 120, 0, 1); gy, gx = np.gradient(nd.gaussian_filter(h, 3), cell); steep = np.hypot(gx, gy)
    crag = noise(N, 170, 21, 5, .5); h += hill * (crag * (2 + 9 * step(.55, 1.05, steep)) + noise(N, 420, 22, 3) * 8); fixed = nd.binary_erosion(lake, iterations=4); rain(h, np.clip(1 - .6 * step(.6, 1.1, steep), .15, 1), fixed, 1_500_000, 5); slump(h, fixed, cell, 1.05 + .7 * step(-.1, .7, noise(N, 330, 25, 3)), 3)
    inn = nd.distance_transform_edt(~lake) * cell; out = nd.distance_transform_edt(lake) * cell; h = np.where(lake, np.minimum(h, LAKE + .4 - out * .06), np.maximum(h, LAKE + .6 + np.clip(inn * .1, 0, 4))); h = np.where(~lake & (inn < 60), np.maximum(np.minimum(h, LAKE + 1 + inn * .5), LAKE + .6), h)
    small = h[::3, ::3].copy(); to, order, full = route(small, lake[::3, ::3]); steepest(full, to, lake[::3, ::3], np.ones(7)); order = np.argsort(full.ravel(), kind='stable'); area = np.full(full.size, 144.)
    for k in order[::-1]:
        if to[k] >= 0: area[to[k]] += area[k]
    np.savez(OUT + '/land.npz', h=h.astype(np.float32), flow=np.log10(area.reshape(full.shape)).astype(np.float32), sea=lake, valley=valley > .35); print('land', h.min(), h.max())


if __name__ == '__main__': main()
