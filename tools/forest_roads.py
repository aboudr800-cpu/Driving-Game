"""The roads of the forest map, found with the canyon's road engineer (see canyon_roads.py): tight, flowing two-lane roads, three ways over the mountains,
one along the lake and a dead end up to the lookout. Writes ways.npz, ways.json (for the picture) and roads.npz: every road as a smooth line of points
2 m apart, with its height and whether a bridge carries it. python forest_roads.py OUT"""
import sys, json, numpy as np
from scipy import ndimage as nd
from scipy.linalg import solveh_banded
from scipy.spatial import cKDTree
from canyon_roads import OUT, H, M, C, N, SIZE, low, shore, near, px, route

def climb(t, loop, weight, pins, limit, stiff=450., gap=2.):
    """The road's height: near the land, never steeper than `limit` (one number, or one for each point), without sudden crests, and exactly `pins` where it meets another road. Least squares, as in canyon_export.py."""
    n = len(t); pad = 400; idx = np.arange(-pad, n + pad) % n if loop else np.arange(n); g = np.where(np.isnan(pins), t, pins)[idx]; w = np.where(np.isnan(pins), weight, 1e4)[idx]; m = len(g); limit = np.broadcast_to(limit, n)[idx][:-1]; hold = np.zeros(m - 1); want = np.zeros(m - 1)
    for turn in range(80):
        D = np.zeros((3, m)); D[2] = w; D[2, :-2] += stiff; D[2, 1:-1] += 4 * stiff; D[2, 2:] += stiff; D[1, 1:-1] -= 2 * stiff; D[1, 2:] -= 2 * stiff; D[0, 2:] += stiff
        D[2, :-1] += hold; D[2, 1:] += hold; D[1, 1:] -= hold; b = w * g; b[:-1] -= hold * want; b[1:] += hold * want; y = solveh_banded(D, b); s = np.diff(y); over = np.abs(s) > limit * gap * 1.01
        if not over.any(): break
        want = np.where(over, np.sign(s) * limit * gap * .98, want); hold = np.where(over, np.minimum(np.maximum(hold * 3, .5), 3e4), hold)
    return y[pad:pad + n] if loop else y


def draw(w, main=None, loop=False, limit=.11, others=()):
    """From the engineer's squares to a true line: x, z, height, bridge. A side road (`main` given) meets the main one at both ends."""
    p = w[:, :2] * C + 10 - SIZE / 2; s = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]; t = np.arange(0, s[-1], 2.); q = np.stack([np.interp(t, s, p[:, i]) for i in (0, 1)], 1); over = w[np.clip(np.searchsorted(s, t), 0, len(w) - 1), 2] > 0; n = len(q)
    if loop: q = nd.gaussian_filter1d(q, 11, axis=0, mode='wrap')
    else: k = 45; q = nd.gaussian_filter1d(np.concatenate([2 * q[:1] - q[k:0:-1], q, 2 * q[-1:] - q[-2:-k - 2:-1]]), 11, axis=0)[k:-k]
    for end in (0, -1) if main is not None else ():
        i = np.argmin(np.hypot(*(main[:, :2] - q[end]).T))
        if np.hypot(*(main[i, :2] - q[end])) < 60: away = t if end == 0 else t[-1] - t; q = q + (main[i, :2] - q[end]) * np.clip(1 - away / 90, 0, 1)[:, None] ** 2
    s = np.r_[0, np.cumsum(np.hypot(*np.diff(np.r_[q, q[:1]] if loop else q, axis=0).T))]; m = int(round(s[-1] / 2)); t = np.linspace(0, s[-1], m + 1)[:-1] if loop else np.linspace(0, s[-1], m + 1); wrap = np.r_[q, q[:1]] if loop else q; over = over[np.minimum(np.searchsorted(s, t), n - 1)]; q = np.stack([np.interp(t, s, wrap[:, i]) for i in (0, 1)], 1); n = len(q)  # smoothing drew some points together: even again, 2 m apart
    land = np.maximum(nd.map_coordinates(low, [(q[:, 1] + SIZE / 2 - 10) / C, (q[:, 0] + SIZE / 2 - 10) / C], order=1, mode='nearest'), 1.8); pins = np.full(n, np.nan)
    if main is not None:  # wherever it touches a road that was there before it, at its ends or on the way across, that road decides the height
        far, i = cKDTree(main[:, :2]).query(q); near_ = far < 4.5; pins[near_] = main[i[near_], 2]; over = over & ~nd.binary_dilation(near_, iterations=12)
    weight = np.where(over, 1e-5, .02)
    if len(others): touch = cKDTree(others).query(q)[0] < 14; pad = np.tile(touch, 3) if loop else touch; away = nd.distance_transform_edt(~pad)[n:2 * n] if loop else nd.distance_transform_edt(~pad); limit = np.where(touch.any(), .03 + (limit - .03) * np.clip((away * 2 - 8) / 45, 0, 1), limit)  # roads level out where they meet
    if main is not None: soft = (far >= 4.5) & (far < 26); land = np.where(soft, main[i, 2], land); weight = np.where(soft, 60 * np.exp(-(far - 4.5) / 3.2) + .02, weight)  # it eases in and out of the junction alongside that road
    z = climb(land, loop, weight, pins, limit)
    free = np.clip(nd.distance_transform_edt(np.isnan(pins)) / 4, 0, 1) if (~np.isnan(pins)).any() else np.ones(n)  # and short bumps go, as in canyon.js
    for _ in range(70): a, b = (np.roll(z, 1), np.roll(z, -1)) if loop else (np.r_[z[:1], z[:-1]], np.r_[z[1:], z[-1:]]); z = z + free * ((a + b) / 2 - z) * .5
    return np.column_stack([q, z, over])


def even_(w):
    p = w[:, :2] * C + 10 - SIZE / 2; s = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]; t = np.arange(0, s[-1], 4.); return np.stack([np.interp(t, s, p[:, i]) for i in (0, 1)], 1)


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
    add('Lookout Road', pick(688, 387), (int(x), int(y)), grade=.09, steep=600., sides=.25, bend=.6, bridge=4.); add('Cedar Hollow', pick(815, 735), px(800, 600), pick(870, 455))
    np.savez(OUT + '/ways.npz', loop=loop, **{f'road{i}': w for i, (_, w) in enumerate(roads)})
    squares = {n: even_(w) for n, w in [('Timber Loop', np.concatenate([loop, loop[:1]]))] + roads}; rest = lambda name: np.concatenate([v for n, v in squares.items() if n != name])
    lines = {'Timber Loop': draw(loop, loop=True, others=rest('Timber Loop'))}
    for name, w in roads: lines[name] = draw(w, np.concatenate(list(lines.values())), others=rest(name))
    np.savez(OUT + '/roads.npz', **lines)
    for name, l in lines.items(): d = np.gradient(l[:, :2], axis=0); e = np.gradient(d, axis=0); k = np.abs(d[:, 0] * e[:, 1] - d[:, 1] * e[:, 0]) / np.maximum(np.hypot(*d.T), .1) ** 3; g = np.abs(np.gradient(l[:, 2]) / np.maximum(np.hypot(*d.T), .5))[9:-9] * 100; dig = np.abs(l[:, 2] - nd.map_coordinates(low, [(l[:, 1] + SIZE / 2 - 10) / C, (l[:, 0] + SIZE / 2 - 10) / C], order=1, mode='nearest'))[l[:, 3] == 0]; print(f'{name}: tightest bend {1 / np.percentile(k[9:-9], 99.8):.0f} m, steepest {np.percentile(g, 99.5):.0f}%, digs over 12 m on {100 * (dig > 12).mean():.0f}%, bridges {int((np.diff(l[:, 3]) > 0).sum())}')
    ways = [('Timber Loop', np.concatenate([loop, loop[:1]]))] + roads; total = 0
    for name, w in ways:
        d = np.diff(w[:, :2].astype(float), axis=0) * C; l = np.hypot(*d.T).sum() / 1609; total += l; a = np.unwrap(np.arctan2(d[:, 1], d[:, 0])); up = low[w[:, 1], w[:, 0]]; print(f'{name}: {l:.1f} mi, {np.abs(np.diff(a)).sum() * 57.3 / l:.0f} degrees of bend a mile, {up.min():.0f} to {up.max():.0f} m')
    print(f'{total:.1f} mi in all'); json.dump({n: pic(w).round(1).tolist() for n, w in ways}, open(OUT + '/ways.json', 'w'))
