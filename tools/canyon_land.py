"""Stage 1 of the canyon map: the land. A range is pushed up between the sea and a valley while rivers cut it down, the way real canyons form.
Writes land.npz (heights and water flow, 4 m apart) into the folder given. python canyon_land.py OUT"""
import sys, heapq, numpy as np
from numba import njit
from scipy import ndimage as nd

SPREAD, HARD, LIFT, POWER = [float(v) for v in (sys.argv[2:6] if len(sys.argv) > 5 else (.31, 6e-3, .84, .47))]
SIZE, N = 12288., 3072  # metres across, and points across the finished map
OUT = sys.argv[1]; rng = np.random.default_rng(11)


def noise(n, wave, seed, octaves=5, gain=.5):
    """Smooth random hills, -1 to 1, `wave` metres between them, the same whatever the grid."""
    g = np.linspace(0, SIZE, n, endpoint=False); out = np.zeros((n, n)); amp = 1; total = 0
    for o in range(octaves):
        r = np.random.default_rng(seed * 100 + o); m = int(SIZE / wave) + 4; k = r.standard_normal((m, m)); c = g / wave
        out += amp * nd.map_coordinates(k, np.meshgrid(c + 1, c + 1, indexing='ij'), order=3, mode='wrap'); total += amp * amp; amp *= gain; wave /= 2.03
    return out / np.sqrt(total) / 1.1


def step(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


@njit(cache=True)
def route(h, fixed):
    """Water runs downhill from everywhere to the fixed edge: who drains to whom, lowest first, pits filled just enough to overflow."""
    n = h.shape[0]; to = np.full(n * n, -1, np.int64); order = np.empty(n * n, np.int64); seen = np.zeros(n * n, np.bool_); heap = [(0., np.int64(0))]; heap.pop(); f = h.copy().ravel(); c = 0
    for k in range(n * n):
        if fixed.flat[k]: seen[k] = True; heapq.heappush(heap, (f[k], np.int64(k)))
    while heap:
        z, k = heapq.heappop(heap); order[c] = k; c += 1; i, j = k // n, k % n
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                y, x = i + a, j + b
                if (a or b) and 0 <= y < n and 0 <= x < n:
                    q = y * n + x
                    if not seen[q]: seen[q] = True; to[q] = k; f[q] = max(f[q], z + 1e-3); heapq.heappush(heap, (f[q], np.int64(q)))
    return to, order[:c], f.reshape(n, n)


@njit(cache=True)
def steepest(f, to, fixed, way):
    n = f.shape[0]
    for k in range(n * n):
        if fixed.flat[k]: continue
        i, j = k // n, k % n; best = 0.
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                y, x = i + a, j + b
                if (a or b) and 0 <= y < n and 0 <= x < n:
                    s = (f[i, j] - f[y, x]) / (1.4142 if a and b else 1.) * way[(y * 7 + x * 13 + a * 3 + b * 5 + (y * x) % 1021) % len(way)]  # a little chance, or valleys would run along the grid
                    if s > best: best = s; to[k] = y * n + x


@njit(cache=True)
def carve(h, lift, hard, fixed, to, order, cell, dt, m, spread):
    n = h.shape[0]; area = np.full(n * n, cell * cell); z = h.ravel()
    for c in range(len(order) - 1, -1, -1):
        k = order[c]
        if to[k] >= 0: area[to[k]] += area[k]
    for c in range(len(order)):
        k = order[c]
        if fixed.flat[k] or to[k] < 0: continue
        r = to[k]; d = cell * (1.4142 if (k // n != r // n and k % n != r % n) else 1.); z[k] += lift.flat[k] * dt
        if z[k] > z[r]: e = hard.flat[k] * area[k] ** m * dt / d; z[k] = (z[k] + e * z[r]) / (1 + e)
    return area.reshape(n, n)


@njit(cache=True)
def slump(h, fixed, cell, limit, passes):
    """Slopes steeper than they can stand let go."""
    n = h.shape[0]
    for _ in range(passes):
        for i in range(1, n - 1):
            for j in range(1, n - 1):
                for a, b in ((0, 1), (1, 0), (1, 1), (1, -1)):
                    d = h[i, j] - h[i + a, j + b]; top = limit[i, j] * cell * (1.4142 if a and b else 1.)
                    if abs(d) > top:
                        e = (abs(d) - top) * .25 * (1 if d > 0 else -1)
                        if not fixed[i, j]: h[i, j] -= e
                        if not fixed[i + a, j + b]: h[i + a, j + b] += e


@njit(cache=True)
def rain(h, soft, fixed, count, seed):
    """Single drops rolling down, digging gullies and leaving fans of gravel."""
    np.random.seed(seed); n = h.shape[0]
    for _ in range(count):
        x, y = np.random.random() * (n - 3) + 1, np.random.random() * (n - 3) + 1; dx = dy = 0.; v = 1.; w = 1.; load = 0.
        for _ in range(70):
            i, j = int(y), int(x); u, t = x - j, y - i; a, b, c, d = h[i, j], h[i, j + 1], h[i + 1, j], h[i + 1, j + 1]
            if fixed[i, j]: break
            gx = (b - a) * (1 - t) + (d - c) * t; gy = (c - a) * (1 - u) + (d - b) * u; z = a * (1 - u) * (1 - t) + b * u * (1 - t) + c * (1 - u) * t + d * u * t
            dx = dx * .1 - gx * .9; dy = dy * .1 - gy * .9; l = np.sqrt(dx * dx + dy * dy)
            if l < 1e-4: break
            dx /= l; dy /= l; x += dx; y += dy
            if not (1 < x < n - 2 and 1 < y < n - 2): break
            i2, j2 = int(y), int(x); u2, t2 = x - j2, y - i2; z2 = h[i2, j2] * (1 - u2) * (1 - t2) + h[i2, j2 + 1] * u2 * (1 - t2) + h[i2 + 1, j2] * (1 - u2) * t2 + h[i2 + 1, j2 + 1] * u2 * t2; dz = z2 - z
            room = max(-dz, .02) * v * w * 1.6
            if load > room or dz > 0: m = min(dz, load) if dz > 0 else (load - room) * .12; load -= m
            else: m = -min((room - load) * .14 * soft[i, j], -dz)
            if m < 0: load -= m
            h[i, j] += m * (1 - u) * (1 - t); h[i, j + 1] += m * u * (1 - t); h[i + 1, j] += m * (1 - u) * t; h[i + 1, j + 1] += m * u * t
            v = np.sqrt(max(0., v * v - dz * 1.2)); v = min(v, 6.); w *= .98


def plan(n):
    """Where things are. x goes east, z south. `a` runs along the range (south-west to north-east), `b` across it: the sea is on the plus side."""
    g = (np.arange(n) + .5) / n * SIZE - SIZE / 2; x, z = np.meshgrid(g, g); c, s = np.cos(.62), np.sin(.62); a, b = x * c - z * s, x * s + z * c
    wa, wb = 260 * noise(n, 2600, 3, 3), 330 * noise(n, 1700, 4, 4); b2 = b + wb - 180 * np.sin(a / 1500); a2 = a + wa
    sea = b2 > 2350 - 260 * np.cos(a2 / 2100) + 900 * step(3600, 6000, np.abs(a2)) * 0
    valley = (b2 < -2050) & (b2 > -4300)
    return a2, b2, sea, valley


def main():
    n = 512; h = None
    for n, steps in ((512, 100), (1024, 12)):
        cell = SIZE / n; a, b, sea, valley = plan(n); base = 58 + 16 * noise(n, 1500, 9, 3) + np.clip((-b - 2050) * .016, 0, 40); base = np.where(sea, -3., base); fixed = sea | valley
        ridge = np.exp(-((b - 60) / 1250) ** 2) * (1 - step(4300, 5700, np.abs(a))) ; ridge *= .72 + .3 * noise(n, 2400, 5, 3) + .25 * np.exp(-((a - 900) / 1500) ** 2)
        back = step(-4250, -5400, b) * (1.15 + .35 * noise(n, 2600, 6, 3)); ends = step(4700, 6500, np.abs(a)) * .32 * step(2300, 900, np.abs(b))
        lift = LIFT * (np.clip(ridge, .02, None) * .82 + back * 1.1 + ends * .7); lift[fixed] = 0
        hard = HARD * np.exp(.75 * noise(n, 1100, 7, 4)); dt = 22.; m = POWER
        if h is None: h = base + rng.random((n, n)) * 4 + 40 * lift
        else: h = nd.zoom(h, n / h.shape[0], order=3); h = np.where(fixed, base, h) + rng.random((n, n)) * .8; dt = 6.
        for k in range(steps):
            to, order, full = route(h, fixed); h = full; steepest(h, to, fixed, rng.random(4099) * .7 + .5); order = np.argsort(h.ravel(), kind='stable'); area = carve(h, lift, hard, fixed, to, order, cell, dt, m, 0.)
            h = np.where(fixed, h, nd.gaussian_filter(h, SPREAD))
            if k % 5 == 4: slump(h, fixed, cell, np.full((n, n), 1.05), 1)
        print(n, 'top', h.max().round(), 'middle', np.percentile(h[np.abs(b) < 1500], [10, 50, 90]).round())
        if len(sys.argv) > 5: np.savez(OUT + '/land.npz', h=h); return
    # The finished grid: finer noise in the rock, layers of harder stone that stand out as ledges, then rain.
    a, b, sea, valley = plan(N); cell = SIZE / N; h = nd.zoom(h, N / h.shape[0], order=3, mode='nearest', grid_mode=True); hill = np.clip(h / 160, 0, 1) * ~valley
    gy, gx = np.gradient(nd.gaussian_filter(h, 3), cell); steep = np.hypot(gx, gy)
    crag = noise(N, 170, 21, 5, .55); h += hill * (crag * (3 + 13 * step(.35, 1, steep)) + noise(N, 420, 22, 3) * 9)
    dip = h + (np.arange(N) * cell * .10)[None] + 30 * noise(N, 900, 23, 3); w = 34; f = (dip / w) % 1; ledge = (step(.18, .82, f) - f) * w; h += ledge * .42 * hill * step(.4, .95, steep) * step(-.35, .5, noise(N, 700, 24, 3))
    fixed = nd.binary_erosion(sea, iterations=6); soft = np.clip(1 - .75 * step(.5, 1.1, steep) * step(-.3, .5, crag), .15, 1); rain(h, soft, fixed, 3_000_000, 5); slump(h, fixed, cell, 1.15 + 1.3 * step(-.2, .7, noise(N, 330, 25, 3)), 3)
    # The shore: a cliff over a strip of beach, and the sea floor falling away.
    out = nd.distance_transform_edt(sea) * cell; inn = nd.distance_transform_edt(~sea) * cell; h = np.where(sea, np.minimum(h, 1.5 - out * .035 + 2 * noise(N, 60, 31, 3) * step(0, 60, out)), h)
    high = 26 + 20 * noise(N, 620, 32, 3); shelf = step(10, 34 + 14 * noise(N, 140, 33, 2), inn + 9 * noise(N, 45, 34, 3)); h = np.where(~sea & (inn < 500), np.minimum(h, 2.5 + inn * .05) * (1 - shelf) + np.maximum(h, high * step(520, 120, inn)) * shelf, h); h = np.where(sea, h, np.maximum(h, 2.2 + np.minimum(inn * .05, 3))); h = np.clip(h, -40, None)
    to, order, full = route(h[::3, ::3].copy(), sea[::3, ::3]); steepest(full, to, sea[::3, ::3], np.ones(7)); order = np.argsort(full.ravel(), kind='stable'); area = np.full(full.size, 144.)
    for k in order[::-1]:
        if to[k] >= 0: area[to[k]] += area[k]
    np.savez(OUT + '/land.npz', h=h.astype(np.float32), flow=np.log10(area.reshape(full.shape)).astype(np.float32), a=a[::4, ::4].astype(np.float32), b=b[::4, ::4].astype(np.float32), sea=sea, valley=valley); print('land', h.min(), h.max())


if __name__ == '__main__': main()
