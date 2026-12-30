"""The noise clouds are made of, as a block of 128 x 128 x 128 that repeats without a seam, its layers side by side in one picture (16 across, 8 down).
    python tools/unreal/make_clouds.py unreal/Import/Sky
Red: soft heaps, round ones pressed out of drifting ones; green and blue: ever smaller round lumps; alpha: slow drift. Each is evened out to lie around a half."""
import os, sys
import numpy as np
from PIL import Image
S = 128; rng = np.random.default_rng(7); X = (np.arange(S) + .5) / S

def lumps(n):
    """1 in the middle of round lumps, 0 in the seams between them; n lumps to a side."""
    at = rng.random((n, n, n, 3)); q = X * n; c = np.floor(q).astype(int); best = np.full((S, S, S), 9., np.float32); f = (q - c).astype(np.float32)
    for dz in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                p = at[np.ix_((c + dz) % n, (c + dy) % n, (c + dx) % n)].astype(np.float32)
                d = (p[..., 0] + dx - f[None, None, :]) ** 2 + (p[..., 1] + dy - f[None, :, None]) ** 2 + (p[..., 2] + dz - f[:, None, None]) ** 2; best = np.minimum(best, d)
    return 1 - np.clip(np.sqrt(best), 0, 1)

def drift(n):
    """Gradient noise, n waves to a side."""
    g = rng.normal(size=(n, n, n, 3)); g /= np.linalg.norm(g, axis=-1, keepdims=True); g = g.astype(np.float32); q = X * n; c = np.floor(q).astype(int); f = (q - c).astype(np.float32); s = f * f * f * (f * (f * 6 - 15) + 10); out = np.zeros((S, S, S), np.float32)
    for dz in (0, 1):
        for dy in (0, 1):
            for dx in (0, 1):
                a = g[np.ix_((c + dz) % n, (c + dy) % n, (c + dx) % n)]; w = (s if dx else 1 - s)[None, None, :] * (s if dy else 1 - s)[None, :, None] * (s if dz else 1 - s)[:, None, None]
                out += w * (a[..., 0] * (f - dx)[None, None, :] + a[..., 1] * (f - dy)[None, :, None] + a[..., 2] * (f - dz)[:, None, None])
    return out

def even(v, wide=.2): v = (v - v.mean()) / v.std(); return np.clip(.5 + wide * v, 0, 1)
soft = sum(drift(n) * k for n, k in ((3, 1.), (6, .5), (12, .25))); soft = even(soft); big = lumps(4) * .625 + lumps(8) * .25 + lumps(16) * .125
red = even(soft * .5 + even(big)); green = even(lumps(7) * .6 + lumps(14) * .4); blue = even(lumps(14) * .65 + lumps(28) * .35)
v = np.stack([red, green, blue, soft], -1); sheet = np.zeros((S * 8, S * 16, 4), np.uint8)
for k in range(S): sheet[k // 16 * S:(k // 16 + 1) * S, k % 16 * S:(k % 16 + 1) * S] = (v[k] * 255 + .5).astype(np.uint8)
os.makedirs(sys.argv[1], exist_ok=True); Image.fromarray(sheet, 'RGBA').save(os.path.join(sys.argv[1], 'T_CloudNoise.png')); print('cloud noise', v.mean((0, 1, 2)).round(3), v.std((0, 1, 2)).round(3))
