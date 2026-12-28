"""The close-up look of what a cabin is trimmed in: weaves.py
Draws leather grain, perforation, suede, cloth, carbon, wood, brushed metal, carpet and belt webbing as tiles that repeat without a seam, and writes
src/interiors/weaves.webp: one row for each, on the left how high every spot lies, on the right how light it is (half grey: as light as the colour picked).
src/interior.js turns the heights into slopes. Needs numpy, scipy and pillow."""
import os, numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
from scipy.spatial import cKDTree

N = 512; OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'src', 'interiors', 'weaves.webp'); rng = np.random.default_rng(7)
Y, X = np.mgrid[0:N, 0:N] / N
def soft(a, s): return gaussian_filter(a, s, mode='wrap')
def unit(a): a = a - a.mean(); return a / (a.std() + 1e-9)
def noise(s): return unit(soft(rng.standard_normal((N, N)), s))
def cells(n, jitter=.9, warp=0):  # distances to the nearest and second nearest of n*n scattered points, and which is nearest
    g = np.stack(np.meshgrid(np.arange(n), np.arange(n)), -1).reshape(-1, 2) + .5 + (rng.random((n * n, 2)) - .5) * jitter; p = (g[None] / n + np.array([[i, j] for i in (-1, 0, 1) for j in (-1, 0, 1)])[:, None]).reshape(-1, 2); q = np.stack([X, Y], -1)
    if warp: q = q + warp * np.stack([noise(9), noise(9)], -1)
    d, i = cKDTree(p).query(q.reshape(-1, 2), 2); return d[:, 0].reshape(N, N) * n, d[:, 1].reshape(N, N) * n, (i[:, 0] % (n * n)).reshape(N, N)
def rows(h, t): return np.concatenate([np.clip(h, 0, 1), np.clip(t, 0, 1)], 1)

def grain(n):  # pebbles of leather, no two alike, with fine creases between them that run together here and there
    a, b, i = cells(n, .95, .004); crease = np.clip((b - a) / .34, 0, 1) ** .7; a2, b2, _ = cells(n * 2 + 5, .95, .003); fine = np.clip((b2 - a2) / .4, 0, 1) ** .8; high = rng.random(n * n)[i]
    return .62 * crease * (.75 + .25 * high) + .22 * fine + .05 * noise(1.2) * .3, crease
def leather(): h, c = grain(42); return rows(.1 + .8 * h, .515 - .1 * (1 - c))
def perforated():  # the same hide with small round holes in it, each row shifted by half a step; 12 by 14 holes to a tile
    h, c = grain(18); u, v = X * 12, Y * 14; r = np.floor(v); u = u + .5 * (r % 2); d = np.hypot((u % 1 - .5) / 12, (v % 1 - .5) / 14) * 12; hole = np.clip((.2 - d) / .035, 0, 1); rim = np.clip((.36 - d) / .16, 0, 1)
    return rows((.1 + .8 * h) * (1 - rim * .35) * (1 - hole), (.5 - .07 * (1 - c)) * (1 - .93 * soft(hole, .7)))
def suede():  # short nap brushed this way and that
    f = rng.standard_normal((N, N)); nap = unit(gaussian_filter(f, (2.6, .8), mode='wrap')) * .5 + unit(gaussian_filter(rng.standard_normal((N, N)), (.9, 2.2), mode='wrap')) * .35 + noise(.7) * .3; brushed = noise(26) * .5 + noise(60) * .5
    return rows(.5 + .13 * nap, .5 + .04 * nap + .009 * brushed)
def cloth():  # a sturdy seat cloth: threads over and under, with a slight fleck
    n = 40; u, v = X * n, Y * n; over = (np.floor(u) + np.floor(v)) % 2; a = np.where(over, u % 1 - .5, v % 1 - .5); b = np.where(over, v % 1 - .5, u % 1 - .5); h = np.sqrt(np.clip(1 - (a * 1.9) ** 2, 0, 1)) * (1 - .7 * (b * 1.7) ** 2); fleck = rng.random((n, n))[np.floor(v).astype(int), np.floor(u).astype(int)]; h = soft(np.clip(h, 0, 1), .8)
    return rows(.1 + .75 * h + .03 * noise(.8), .5 + .16 * (h - .7) + .07 * (fleck - .5) + .02 * noise(1))
def carbon():  # 2 by 2 twill, 8 tows to a tile
    n = 8; u, v = X * n, Y * n; i, j = np.floor(u), np.floor(v); s = (i + j) % 4; over = s < 2; side = np.where(over, u % 1 - .5, v % 1 - .5); along = (np.where(over, s + v % 1, s - 2 + u % 1) + 0) * .5 - .5
    hair = unit(gaussian_filter(rng.standard_normal((N, N)), (9, .8), mode='wrap')), unit(gaussian_filter(rng.standard_normal((N, N)), (.8, 9), mode='wrap')); fibre = np.where(over, *hair); body = np.sqrt(np.clip(1 - (side * 1.86) ** 2, 0, 1)) * (1 - .8 * (along * 1.9) ** 4)
    return rows(.12 + .7 * soft(np.clip(body, 0, 1), 1) + .012 * fibre, .5 * (np.where(over, 1.4, .6) * (.5 + .5 * np.clip(body, 0, 1)) + .09 * fibre))
def wood():  # open-pored veneer, its figure running along x
    k = X * 2 * np.pi; bend = .05 * np.sin(k + 1) + .02 * np.sin(2 * k + 2) + .008 * unit(gaussian_filter(rng.standard_normal((N, N)), (22, 60), mode='wrap')); t = (Y + bend) * 9; ring = (.5 + .5 * np.sin(2 * np.pi * t)) ** 1.6 * .6 + .4 * (.5 + .5 * np.sin(2 * np.pi * (Y + bend * 1.4) * 23 + .8)); streak = unit(gaussian_filter(rng.standard_normal((N, N)), (.8, 40), mode='wrap')); pore = np.clip(unit(gaussian_filter(rng.standard_normal((N, N)), (.7, 9), mode='wrap')) - 1.7, 0, 1.4) / 1.4
    return rows(.8 - .7 * pore, .5 * (1.25 - .55 * ring + .10 * streak) * (1 - .6 * pore))
def brushed(): s = unit(gaussian_filter(rng.standard_normal((N, N)), (.7, 60), mode='wrap')) * .7 + unit(gaussian_filter(rng.standard_normal((N, N)), (2.2, 90), mode='wrap')) * .4; return rows(.5 + .13 * s, .5 + .035 * s)
def carpet():  # tufts standing close together
    a, b, i = cells(52, .8, .003); tuft = np.clip(1 - a * 1.5, 0, 1) ** .8; high = rng.random(52 * 52)[i]; return rows(tuft * (.55 + .45 * high) + .05 * noise(.8), .5 * (.62 + .55 * tuft * (.7 + .5 * high)) + .03 * noise(.7))
def webbing():  # seat belt: ribs across, zigzag along
    n = 24; u, v = X * n, Y * n; z = np.abs((u + 0) % 2 - 1); rib = .5 + .5 * np.cos(2 * np.pi * (v + z * .9)); edge = np.abs(np.cos(np.pi * u)) ** .3; h = rib * edge; return rows(.15 + .65 * soft(h, .8), .5 + .13 * (soft(h, .8) - .5) + .015 * noise(.8))

LAYERS = [leather, perforated, suede, cloth, carbon, wood, brushed, carpet, webbing]  # src/interior.js counts on this order
if __name__ == '__main__':
    im = np.concatenate([f() for f in LAYERS]); Image.fromarray(np.round(im * 255).astype(np.uint8)).convert('RGB').save(OUT, quality=72, method=6); print(OUT, os.path.getsize(OUT), 'bytes')
