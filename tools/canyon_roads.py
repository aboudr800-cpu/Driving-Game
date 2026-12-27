"""Stage 2 of the canyon map: the roads. Each one finds its own way over the land like a road engineer would: gentle grades, few sharp bends,
along the slopes, with a tunnel or a bridge only where going round costs more. Writes roads.npz. python canyon_roads.py OUT"""
import sys, numpy as np
from numba import njit
from scipy import ndimage as nd

OUT = sys.argv[1]; L = np.load(OUT + '/land.npz'); H = L['h'].astype(np.float32); SIZE, N = 12288., 3072; C = 16.; M = 768
low = nd.gaussian_filter(H, 5.)[2::4, 2::4]
wet = nd.binary_dilation(H < 1.6, iterations=3)[2::4, 2::4]; shore = nd.distance_transform_edt(~wet) * C
gz, gx = np.gradient(low, C)
STEPS = np.array([(2, 0), (2, 1), (1, 1), (1, 2), (0, 2), (-1, 2), (-1, 1), (-2, 1), (-2, 0), (-2, -1), (-1, -1), (-1, -2), (0, -2), (1, -2), (1, -1), (2, -1)])  # columns, rows


def px(x, y):
    """A point on the 1100 wide picture of the map, moved to the nearest good ground."""
    Y, X = np.mgrid[:M, :M]; k = np.argmin(np.hypot(X - x / 1100 * M, Y - y / 1100 * M) + 1e4 * (shore < 70) + 20 * np.hypot(gx, gz)); return int(k % M), int(k // M)



@njit(cache=True)
def push(hk, hv, n, k, v):
    i = n; hk[i] = k; hv[i] = v
    while i > 0:
        p = (i - 1) >> 1
        if hk[p] <= hk[i]: break
        hk[p], hk[i] = hk[i], hk[p]; hv[p], hv[i] = hv[i], hv[p]; i = p
    return n + 1


@njit(cache=True)
def pop(hk, hv, n):
    k, v = hk[0], hv[0]; n -= 1; hk[0], hv[0] = hk[n], hv[n]; i = 0
    while True:
        a = 2 * i + 1
        if a >= n: break
        if a + 1 < n and hk[a + 1] < hk[a]: a += 1
        if hk[i] <= hk[a]: break
        hk[a], hk[i] = hk[i], hk[a]; hv[a], hv[i] = hv[i], hv[a]; i = a
    return k, v, n


@njit(cache=True)
def find(h, gx, gz, wet, extra, steps, a, b, dir0, grade, turn, bend, tunnel, bridge, sides, steep, far, ok, end_dir):
    """Cheapest way from a to b. State: a cell and one of 16 headings. Returns columns, rows and how each piece was made (0 road, 1 tunnel, 2 bridge)."""
    m = h.shape[0]; S = m * m * 16; best = np.full(S, np.inf, np.float32); came = np.full(S, -1, np.int32); how = np.zeros(S, np.uint8); size = 60_000_000
    hk = np.empty(size, np.float32); hv = np.empty(size, np.int32); n = 0
    for d in range(16):
        if dir0 >= 0 and min((d - dir0) % 16, (dir0 - d) % 16) > 1: continue
        s = (a[1] * m + a[0]) * 16 + d; best[s] = 0; n = push(hk, hv, n, np.hypot(b[0] - a[0], b[1] - a[1]) * 16., s)
    end = -1
    while n > 0:
        k, s, n = pop(hk, hv, n); d = s % 16; c = s // 16; y, x = c // m, c % m; g = best[s]
        if k > g + np.hypot(b[0] - x, b[1] - y) * 16. + 1.: continue
        if np.hypot(b[0] - x, b[1] - y) <= ok and (end_dir < 0 or min((d - end_dir) % 16, (end_dir - d) % 16) <= 1): end = s; break
        for t in range(-turn, turn + 1):
            e = (d + t) % 16; X, Y = x + steps[e, 0], y + steps[e, 1]
            if X < 2 or Y < 2 or X >= m - 2 or Y >= m - 2 or wet[Y, X]: continue
            l = np.hypot(steps[e, 0], steps[e, 1]) * 16.; s0 = abs(h[Y, X] - h[y, x]) / l; ux, uz = steps[e, 0] * 16. / l, steps[e, 1] * 16. / l
            mx, my = (x + X) // 2, (y + Y) // 2; bump = abs(h[my, mx] - (h[y, x] + h[Y, X]) / 2); cross = abs(gx[Y, X] * -uz + gz[Y, X] * ux)
            over = max(0., s0 - grade)
            cost = l * (1. + (s0 / grade) ** 2 * .5 + over * steep + cross * sides + cross * cross * sides + extra[Y, X]) + bump * 6. + bend * t * t
            q = (Y * m + X) * 16 + e
            if g + cost < best[q]:
                best[q] = g + cost; came[q] = s; how[q] = 0
                if n < size - 9: n = push(hk, hv, n, g + cost + np.hypot(b[0] - X, b[1] - Y) * 16., q)
        for r in range(3, far):  # straight on, through a ridge or over a gorge
            X, Y = x + steps[d, 0] * r, y + steps[d, 1] * r
            if X < 2 or Y < 2 or X >= m - 2 or Y >= m - 2: break
            l = np.hypot(steps[d, 0], steps[d, 1]) * 16. * r; s0 = (h[Y, X] - h[y, x]) / l
            if abs(s0) > grade * .7 or wet[Y, X]: continue
            up = 0; down = 0; top = 0.; deep = 0.
            for w in range(1, r):
                v = h[y + steps[d, 1] * w, x + steps[d, 0] * w] - (h[y, x] + s0 * l * w / r); up += v > 9.; down += v < -7.; top = max(top, v); deep = min(deep, v)
            if up >= r - 1 and top > 24. and tunnel > 0 and l > 110.: cost = l * (tunnel + extra[Y, X]) + 260.; kind = 1
            elif down >= r - 1 and deep > -95. and bridge > 0 and l < 330.: cost = l * (bridge + extra[Y, X]) + 160.; kind = 2
            else: continue
            q = (Y * m + X) * 16 + d
            if g + cost < best[q]:
                best[q] = g + cost; came[q] = s; how[q] = kind
                if n < size - 9: n = push(hk, hv, n, g + cost + np.hypot(b[0] - X, b[1] - Y) * 16., q)
    out = []
    while end >= 0: c = end // 16; out.append((c % m, c // m, how[end], end % 16)); end = came[end]
    return out[::-1]


def route(points, loop, extra, start=-1, finish=-1, exact=True, **k):
    """Joins the way between each pair of points, carrying the heading along."""
    way = []; d = -1; pts = points + points[:1] if loop else points
    for i, b in enumerate(pts[1:]):
        a = pts[0] if not way else (int(way[-1][0]), int(way[-1][1])); last = i == len(pts) - 2
        r = find(low, gx, gz, wet, extra.astype(np.float32), STEPS, a, b, d if way else start, ok=0. if last and exact else 7., end_dir=finish if last else -1, **k); assert r, (a, b); d = r[-1][3]; way += r if not way else r[1:]
    return np.array(way)


def near(way, wide, amount):
    f = np.ones((M, M), bool)
    for (x, y, _, _), (X, Y, _, _) in zip(way[:-1], way[1:]):
        n = max(abs(X - x), abs(Y - y), 1)
        for t in range(n + 1): f[y + (Y - y) * t // n, x + (X - x) * t // n] = False
    e = nd.distance_transform_edt(f) * C; return amount * np.clip(1 - e / wide, 0, 1)


if __name__ == '__main__':
    coast = .25 * np.clip((shore - 90) / 300, 0, 1) + .9 * np.clip((45 - shore) / 45, 0, 1)
    fast = dict(grade=.06, turn=1, bend=30., tunnel=2.7, bridge=3.2, sides=1.3, steep=60., far=22); slow = dict(grade=.09, turn=2, bend=8., tunnel=4.2, bridge=4., sides=.9, steep=70., far=24)
    A = px(745, 222); B = px(955, 520); D = px(405, 895); E_ = px(150, 655)
    X, Y = np.meshgrid(np.arange(M) * 1100 / M, np.arange(M) * 1100 / M); south = 3. * np.clip((Y - 930 + .25 * (X - 400)) / 25, 0, 1) + 3. * np.clip((110 - X) / 25, 0, 1); east = 3. * np.clip((X - 985) / 25, 0, 1)
    # The big loop: down the coast, round the south, back up the valley beside the city, and over the north end.
    outer = [route([B, px(842, 632), px(620, 728), D], False, coast, exact=False, **fast)]; used = near(outer[0][:-14], 150, 3.); head = lambda w: (int(w[-1][0]), int(w[-1][1]))
    outer.append(route([head(outer[0]), E_], False, used + south, start=outer[0][-1][3], exact=False, **fast)); used += near(outer[1][:-14], 150, 3.)
    outer.append(route([head(outer[1]), px(300, 425), px(520, 360), A], False, used, start=outer[1][-1][3], exact=False, **fast)); used += near(outer[2][:-14], 150, 3.) + near(outer[0][14:], 150, 3.)
    outer.append(route([head(outer[2]), B], False, used + east, start=outer[2][-1][3], finish=outer[0][0][3], **fast))
    loop = np.concatenate([outer[0]] + [w[1:] for w in outer[1:]])[:-1]
    print('loop', len(loop), 'tunnels', (loop[:, 2] == 1).sum(), 'bridges', (loop[:, 2] == 2).sum())
    pick = lambda x, y: tuple(int(v) for v in loop[np.argmin(np.hypot(loop[:, 0] - x / 1100 * M, loop[:, 1] - y / 1100 * M) + 50 * (loop[:, 2] > 0))][:2])
    line = near(loop, 40, 1.) > 0; busy = near(loop, 110, 4.) + near(loop, 480, 1.) + 40. * ~nd.binary_fill_holes(line); inner = []
    def add(*pts, only=0.):
        global busy
        w = route(list(pts), False, busy + only, **slow); inner.append(w); busy = busy + near(w, 70, 5.); print('road', len(w), 'tunnels', (w[:, 2] == 1).sum(), 'bridges', (w[:, 2] == 2).sum())
    add(pick(610, 300), pick(700, 690), only=3. * np.clip((X - 760) / 20, 0, 1))
    add(pick(370, 390), px(462, 582), px(520, 640), pick(560, 735), only=6. * np.clip((X - 610) / 20, 0, 1) + 6. * np.clip((340 - X) / 20, 0, 1))
    one, two = inner; mid = lambda w: tuple(int(v) for v in w[np.argmax(low[w[:, 1], w[:, 0]] - 1e3 * (w[:, 2] > 0))][:2])
    k = one[np.argmin(np.hypot(one[:, 0] - 645 * M / 1100, one[:, 1] - 570 * M / 1100))]; add((int(k[0]), int(k[1])), tuple(int(v) for v in two[np.argmin(np.hypot(two[:, 0] - 555 * M / 1100, two[:, 1] - 640 * M / 1100) + 99 * (two[:, 2] > 0))][:2]))
    np.savez(OUT + '/ways.npz', loop=loop, **{f'road{i}': w for i, w in enumerate(inner)})
    from PIL import Image, ImageDraw
    im = Image.open(OUT + '/map.png').convert('RGB'); d = ImageDraw.Draw(im); s = 1100 / M
    for w, c in [(np.concatenate([loop, loop[:1]]), (255, 230, 90))] + [(w, (255, 140, 90)) for w in inner]:
        for p, q in zip(w[:-1], w[1:]): d.line([(p[0] * s, p[1] * s), (q[0] * s, q[1] * s)], fill=(255, 60, 255) if q[2] == 1 else (90, 240, 255) if q[2] == 2 else c, width=2)
        l = np.hypot(*(np.diff(w[:, :2], axis=0) * C).T).sum(); print(f'{l / 1609:.1f} mi')
    im.save(OUT + '/ways.png')
