"""Real mountains for the highway: rain cuts valleys and gullies into the smooth hills of the map file, landslides take what is too steep. Only far from roads, tunnels and the city; what the land is close to them stays exactly as it was. Trees, wheels and eyes all read the same file. (The canyon's land was made this way from the start.)
    python tools/unreal/mountains.py unreal/Data/highway.ride [preview.jpg]        (needs numpy, scipy and numba; a file that has them already is left alone)"""
import math, os, struct, sys, numpy as np
from numba import njit, prange
from scipy import ndimage
PATH = sys.argv[1]; b = bytearray(open(PATH, 'rb').read()); h = struct.unpack('<16i', b[:64]); f = struct.unpack('<8f', b[64:96]); _, _, count, lines, N, tiles, sq, things, pads = h[:9]; wide, low, rise, tile = f[:4]
MARK = 0x4B414550  # "PEAK" in a word of the head the game does not read
if h[15] == MARK: print('the mountains are there already'); sys.exit()
at = 96 + lines * 32; road = np.frombuffer(bytes(b[at:at + count * 40]), '<f4').reshape(count, 10); grid = at + count * 40 + things * 24 + pads * 36; tail = grid + N * N * 2
C = np.frombuffer(bytes(b[grid:tail]), '<u2').reshape(N, N); H = (low + rise * C.astype('f8')); cell = wide / N; place = lambda v: np.clip(((v + wide / 2) / cell).astype(int), 0, N - 1)

# ---- how far every spot is from what people built: the fine squares round the roads, the city
built = np.zeros((N, N), bool); one = 12 + (sq + 1) ** 2 * 2
spots = np.frombuffer(bytes(b[tail:tail + tiles * 12]), '<i4').reshape(tiles, 3)[:, :2]
for i, j in spots: x, z = place(np.array([i * tile, (i + 1) * tile])), place(np.array([j * tile, (j + 1) * tile])); built[z[0]:z[1] + 1, x[0]:x[1] + 1] = True
built[place(road[:, 2]), place(road[:, 0])] = True
if h[9] and h[10]:
    t = tail + tiles * 12 + tiles * (sq + 1) ** 2 * 2; tx, tz, tc = struct.unpack('<3f', b[t:t + 12]); on = np.frombuffer(bytes(b[t + 12:t + 12 + h[9] * h[10]]), 'u1').reshape(h[10], h[9]); v, u = np.nonzero(on); built[place(tz + v * tc), place(tx + u * tc)] = True
away = ndimage.distance_transform_edt(~built) * cell; step = lambda a, b, v: (lambda q: q * q * (3 - 2 * q))(np.clip((v - a) / (b - a), 0, 1)); M = step(25, 260, away)

# ---- first the plain cones lose their round outline
rng = np.random.default_rng(11)
def noise(metres):
    n = int(math.ceil(wide / metres)) + 4; g = rng.standard_normal((n, n)); s = np.arange(N) * cell / metres + 1; return ndimage.map_coordinates(g, np.meshgrid(s, s, indexing='ij'), order=3, prefilter=False) * 1.6
gz, gx = np.gradient(ndimage.gaussian_filter(H, 60 / cell), cell); steep = step(.06, .42, np.hypot(gx, gz)); I = np.meshgrid(np.arange(N, dtype='f8'), np.arange(N, dtype='f8'), indexing='ij')
warp = M * 70 / cell; E = ndimage.map_coordinates(H, [I[0] + warp * noise(310), I[1] + warp * noise(310)], order=1, mode='nearest')
ridge = lambda m: 1 - np.abs(noise(m)) * 1.5
E += M * steep * (34 * ridge(430) + 15 * ridge(170) + 5 * noise(60) + 1.4 * noise(17))

@njit(parallel=True)
def slide(E, M, talus, cell, rounds):  # what lies steeper than it can comes down
    n = E.shape[0]
    for _ in range(rounds):
        D = np.zeros_like(E)
        for i in prange(1, n - 1):
            for j in range(1, n - 1):
                s = 0.
                for a, b, d in ((0, 1, 1.), (1, 0, 1.), (0, -1, 1.), (-1, 0, 1.), (1, 1, 1.4142), (1, -1, 1.4142), (-1, 1, 1.4142), (-1, -1, 1.4142)):
                    q = E[i, j] - E[i + a, j + b]; t = talus[i, j] * cell * d
                    if q > t: s -= (q - t) * .11
                    elif -q > t: s += (-q - t) * .11
                D[i, j] = s
        for i in prange(n):
            for j in range(n): E[i, j] += D[i, j] * (M[i, j] > 0)
@njit
def rain(E, M, K, cell, rounds, seed):  # water runs to a lower neighbour, mostly the lowest, and the more has gathered the deeper it cuts
    np.random.seed(seed); n = E.shape[0]; luck = (.6 + .8 * np.random.random((n * n, 9))).astype(np.float32); to = np.empty(n * n, np.int64); far = np.empty(n * n); e = E.ravel(); m = M.ravel()
    for r in range(rounds):
        order = np.argsort(e)
        for k in range(n * n):
            i = k // n; j = k % n; best = 0.; to[k] = k; far[k] = 1.
            if i == 0 or j == 0 or i == n - 1 or j == n - 1: continue
            for a in (-1, 0, 1):
                for b in (-1, 0, 1):
                    if a or b:
                        d = 1.41421356 if a and b else 1.; q = (e[k] - e[k + a * n + b]) / d
                        if q > 0: q *= luck[k, a * 3 + b + 4]  # the same in every round, so that a valley stays where it is
                        if q > best: best = q; to[k] = k + a * n + b; far[k] = d
        area = np.ones(n * n)
        for o in range(n * n - 1, -1, -1):
            k = order[o]
            if to[k] != k: area[to[k]] += area[k]
        for o in range(n * n):
            k = order[o]
            if to[k] != k and m[k] > 0: c = K * (area[k] * cell * cell) ** .45 / (far[k] * cell) * m[k]; e[k] = (e[k] + c * e[to[k]]) / (1 + c)
rock = 1.05 + .30 * noise(240) + .18 * noise(70); rock = np.clip(rock, .6, 1.9)  # how steep it can stand
for by, K, rounds, soft in ((4, .075, 18, .7), (2, .055, 12, .6), (1, .030, 9, .6)):  # great valleys first, gullies in their sides last
    small = lambda v: ndimage.zoom(ndimage.gaussian_filter(v, by * .5) if by > 1 else v, 1 / by, order=1, grid_mode=True, mode='nearest') if by > 1 else v.copy(); L, m, was = small(E), small(M), small(E)
    for k in range(3): rain(L, m, K, cell * by, rounds // 3, by); slide(L, m, small(rock), cell * by, 12)
    D = ndimage.gaussian_filter(L - was, soft); E += ndimage.zoom(D, by, order=3, grid_mode=True, mode='nearest') if by > 1 else D
    E += M * ndimage.gaussian_filter(H - E, 420 / cell) * .8  # the mountains stay as high as they were
E += M * steep * (1.1 * noise(14) + .7 * noise(9)); E = H + (E - H) * M; E = np.clip(E, low, low + rise * 65535)
print(f'{N} x {N} spots of {cell:.1f} m; {100 * (M > .5).mean():.0f}% far from roads; highest {H.max():.0f} -> {E.max():.0f} m; moved by {np.abs(E - H)[M > .5].mean():.1f} m on average, {np.abs(E - H).max():.0f} m at most; not at all close to roads: {np.abs(E - H)[built].max():.3f} m')
if len(sys.argv) > 2:
    from PIL import Image
    def shade(E): gz, gx = np.gradient(E, cell); l = (-gx * .6 - gz * .5 + .62) / np.sqrt(gx * gx + gz * gz + 1); return np.clip(l * 235, 0, 255).astype('u1')
    ci, cj = place(road[:, 2].mean()), place(road[:, 0].mean()); a, c = max(0, ci - 700), max(0, cj - 700); o = np.hstack([shade(H)[a:a + 1400, c:c + 1400], shade(E)[a:a + 1400, c:c + 1400]]); Image.fromarray(o).save(sys.argv[2], quality=90); np.save(sys.argv[2] + '.npy', E.astype('f4'))
else:
    b[grid:tail] = np.round((E - low) / rise).astype('<u2').tobytes(); b[60:64] = struct.pack('<i', MARK); open(PATH + '.new', 'wb').write(b); os.replace(PATH + '.new', PATH)
