"""Makes the tyre smoke: a puff of hot smoke worked out as a real fluid in three dimensions, then photographed 64 times as it billows and
comes apart, each time lit from six sides. The game mixes the six by where the sun is.

    python -I tools/build_smoke.py src/smoke      (needs numpy, scipy, Pillow)

Writes a.webp (light from the right, the left, above) and b.webp (from below, from the viewer's side, and how thick the smoke is), 8 by 8 pictures each."""
import sys, numpy as np
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from scipy import fft
from scipy.ndimage import map_coordinates, gaussian_filter, zoom
from PIL import Image
out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True); N, FRAMES, SIZE = 112, 64, 256; rng = np.random.default_rng(11); f32 = np.float32
X = np.stack(np.meshgrid(*[np.arange(N, dtype=f32)] * 3, indexing='ij')); C = (X - N / 2 + .5) / N  # x to the right, y up, z towards the viewer
k = np.stack(np.meshgrid(fft.fftfreq(N) * N, fft.fftfreq(N) * N, fft.rfftfreq(N) * N, indexing='ij')).astype(f32); k2 = (k ** 2).sum(0); k2[0, 0, 0] = 1
pool = ThreadPoolExecutor(4); F = lambda a: fft.rfftn(a, workers=4); I = lambda a: fft.irfftn(a, s=(N,) * 3, workers=4).astype(f32)
def still(v):  # keeps the flow from squeezing or stretching the air
    V = np.stack([F(a) for a in v]); V -= k * ((k * V).sum(0) / k2); return np.stack([I(a) for a in V])
def carry(fields, v, dt): at = X - v * dt; return list(pool.map(lambda a: map_coordinates(a, at, order=1, mode='constant', prefilter=False), fields))
def noise(slope, low, high): a = F(rng.standard_normal((N,) * 3).astype(f32)); r = np.sqrt(k2); a = a * r ** slope * (r > low) * (r < high); a[0, 0, 0] = 0; a = I(a); return a / a.std()
r = np.sqrt((C ** 2).sum(0)); lump = noise(-2.2, 1, 30); d = np.clip(1.25 - r / .155 + .42 * lump, 0, 1).astype(f32); d = gaussian_filter(d, .6)
v = still(np.stack([noise(-2.3, 1.5, 26) for _ in range(3)])) * np.exp(-(r / .3) ** 2) * 1.5; v += C * np.exp(-(r / .22) ** 2) * 9; A = np.zeros((FRAMES, 6, SIZE, SIZE), f32)
def seen(d):
    s = np.clip(d, 0, None) * .16; through = lambda a, ax: np.exp(-1.0 * (np.cumsum(a, ax) - a / 2)); back = lambda a, ax: np.flip(through(np.flip(a, ax), ax), ax); soft = gaussian_filter(s, 1.2)
    see = back(s, 2) * (1 - np.exp(-s)); see = see.astype(f32); lit = [back(soft, 0), through(soft, 0), back(soft, 1), through(soft, 1), back(soft, 2)]; got = [(see * a).sum(2) for a in lit] + [see.sum(2)]
    return [np.clip(zoom(np.flip(np.asarray(a).T, 0), SIZE / N, order=3), 0, None) for a in got]
for n in range(FRAMES):
    A[n] = seen(d); rise = np.zeros_like(v); rise[1] = d * .16 - (d * .16).mean(); w = [np.gradient(v[i], axis=j) for i, j in ((2, 1), (1, 2), (0, 2), (2, 0), (1, 0), (0, 1))]; w = np.stack([w[0] - w[1], w[2] - w[3], w[4] - w[5]]); m = np.sqrt((w ** 2).sum(0)); g = np.stack(np.gradient(m)); g /= np.sqrt((g ** 2).sum(0)) + 1e-4
    v = v + rise * .5 + np.cross(g, w, axis=0) * .28; v = still(v); *v, d = carry([*v, d], v, 1.0); v = np.stack(v) * .985; d = np.clip(d, 0, None) * np.clip((.5 - np.abs(C).max(0)) / .09, 0, 1) ** .25  # nothing reaches the picture's edge
    if n % 16 == 0: print(n, 'smoke', float(d.sum()), 'speed', float(np.abs(v).max()), flush=True)
a = np.clip(A[:, 5], 0, 1); thin = np.maximum(a, .004)[:, None]; w = np.clip(a * 40, 0, 1); lit = np.clip(A[:, :5] / thin, 0, 1); full = lambda q: gaussian_filter(q * w, (0, 5, 5)) / (gaussian_filter(w, (0, 5, 5)) + 1e-4); lit = np.stack([lit[:, i] * w + full(lit[:, i]) * (1 - w) for i in range(5)], 1); a = np.clip((a - .012) / .988, 0, 1)  # carries the light on past the smoke's edge, so none of it gets a rim
print('thickest', a.reshape(FRAMES, -1).max(1)[::8].round(2), 'light', lit.mean((0, 2, 3)).round(2))
sheet = lambda q: np.concatenate([np.concatenate(list(q[i * 8:i * 8 + 8]), 1) for i in range(8)], 0)
for name, c in (('a', (lit[:, 0], lit[:, 1], lit[:, 2])), ('b', (lit[:, 3], lit[:, 4], a))): Image.fromarray((np.stack([sheet(q) for q in c], -1) * 255 + .5).astype('u1')).save(out / f'{name}.webp', quality=90, method=6)
