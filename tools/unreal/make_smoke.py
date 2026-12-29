"""Makes the tyre smoke's pictures: two puffs worked out as real fluids in three dimensions - a billowing one, and one that is torn into wisps - each photographed 64 times while it comes apart, and a fine noise that eats into the edges.
    python tools/unreal/make_smoke.py unreal/Import/Effects               unpacks the finished pictures of tools/unreal/smoke (seconds)
    python tools/unreal/make_smoke.py unreal/Import/Effects --fresh       works them out again, about a quarter of an hour; needs numpy, scipy, numba, pillow
Writes T_TyreSmoke.png, 8 across and 16 down, 512 dots each: red and green say which way the light finds its way in (a normal, x to the right and y up), blue how much light gets there at all, alpha how thick the smoke is; and T_SmokeBreak.png, which repeats: coarse, fine and streaky noise."""
import os, sys, numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); KEPT = os.path.join(HERE, 'smoke'); FRAMES, SIZE = 64, 512

def puffs(N, kind, frames=FRAMES):
    from concurrent.futures import ThreadPoolExecutor
    from numba import njit, prange
    from scipy import fft
    from scipy.ndimage import gaussian_filter, zoom
    cores = os.cpu_count() or 4; f32 = np.float32; rng = np.random.default_rng(23 + kind * 8); X = np.stack(np.meshgrid(*[np.arange(N, dtype=f32)] * 3, indexing='ij')); C = (X - N / 2 + .5) / N  # x right, y up, z towards the viewer
    k = np.stack(np.meshgrid(fft.fftfreq(N) * N, fft.fftfreq(N) * N, fft.rfftfreq(N) * N, indexing='ij')).astype(f32); k2 = (k ** 2).sum(0); k2[0, 0, 0] = 1; S = N / 112  # speeds are in cells a picture
    F = lambda a: fft.rfftn(a, workers=cores); I = lambda a: fft.irfftn(a, s=(N,) * 3, workers=cores).astype(f32); pool = ThreadPoolExecutor(3); soft = lambda a, s: gaussian_filter(a, s, truncate=3)
    @njit(parallel=True, fastmath=True)
    def carry(a, v, dt, sharp):  # where every bit of air was a moment ago; cubic, and never beyond its neighbours, so that fine folds stay without ringing
        n = a.shape[0]; out = np.empty_like(a)
        for x in prange(n):
            w = np.empty((3, 4), np.float32)
            for y in range(n):
                for z in range(n):
                    p = (x - v[0, x, y, z] * dt, y - v[1, x, y, z] * dt, z - v[2, x, y, z] * dt); i0 = int(np.floor(p[0])); j0 = int(np.floor(p[1])); l0 = int(np.floor(p[2]))
                    if i0 < 1 or j0 < 1 or l0 < 1 or i0 > n - 3 or j0 > n - 3 or l0 > n - 3: out[x, y, z] = 0; continue
                    for q in range(3):
                        f = p[q] - np.floor(p[q]); w[q, 0] = ((-.5 * f + 1) * f - .5) * f; w[q, 1] = (1.5 * f - 2.5) * f * f + 1; w[q, 2] = ((-1.5 * f + 2) * f + .5) * f; w[q, 3] = (.5 * f - .5) * f * f
                    s = 0.; lo = 1e9; hi = -1e9
                    for i in range(4):
                        for j in range(4):
                            r = 0.
                            for l in range(4): r += a[i0 - 1 + i, j0 - 1 + j, l0 - 1 + l] * w[2, l]
                            s += r * w[0, i] * w[1, j]
                    for i in range(2):
                        for j in range(2):
                            for l in range(2): c = a[i0 + i, j0 + j, l0 + l]; lo = min(lo, c); hi = max(hi, c)
                    out[x, y, z] = min(hi, max(lo, s))
        return out
    def still(v):  # keeps the flow from squeezing or stretching the air
        V = np.stack([F(a) for a in v]); V -= k * ((k * V).sum(0) / k2); return np.stack([I(a) for a in V])
    def noise(slope, low, high): a = F(rng.standard_normal((N,) * 3).astype(f32)); r = np.sqrt(k2); a = a * r ** slope * (r > low) * (r < high); a[0, 0, 0] = 0; a = I(a); return a / a.std()
    def seen(d):
        s = np.clip(d, 0, None).astype(f32) * (.30 if kind == 0 else .20) / S; blur = soft(s, 1.3 * S); see = s * 0; t = np.flip(np.cumsum(np.flip(s, 2), 2), 2) - s / 2; see = np.exp(-t) * (1 - np.exp(-s)); got = []
        for ax, back in ((0, 1), (0, 0), (1, 1), (1, 0), (2, 1)):  # light from the right, the left, above, below and the front; some of it is scattered on and gets deeper than a straight ray
            a = np.flip(blur, ax) if back else blur; t = np.cumsum(a, ax) - a / 2; a = .62 * np.exp(-1.5 * t) + .38 * np.exp(-.32 * t); got.append((see * (np.flip(a, ax) if back else a)).sum(2))
        return [np.clip(zoom(np.flip(q.T, 0), SIZE / N, order=3), 0, None).astype(f32) for q in (*got, see.sum(2))]
    r = np.sqrt((C ** 2).sum(0)); wide = np.array([1, 1, 1] if kind == 0 else [.72, 1.35, .9], f32); R = np.sqrt(sum((C[i] / wide[i]) ** 2 for i in range(3))); d = np.clip((1.15 - R / .15 + .55 * noise(-2., 1, 40) + (0 if kind == 0 else .5 * noise(-1.6, 4, 50))) * (1.6 if kind == 0 else 1.2), 0, 1).astype(f32); d = soft(d, .5 * S)
    v = still(np.stack([noise(-1.95, 1.5, 60) for _ in range(3)])) * np.exp(-(r / .32) ** 2) * (1.7 if kind == 0 else 2.6) * S; v += C * np.exp(-(r / .2) ** 2) * (9.5 if kind == 0 else 6) * S; A = np.zeros((frames, 6, SIZE, SIZE), f32); wall = np.clip((.5 - np.abs(C).max(0)) / .1, 0, 1) ** .25
    for n in range(frames):
        A[n] = seen(d); lift = np.zeros_like(v); lift[1] = (d - d.mean()) * .15 * S; g = [np.gradient(v[i], axis=j) for i, j in ((2, 1), (1, 2), (0, 2), (2, 0), (1, 0), (0, 1))]; w = np.stack([g[0] - g[1], g[2] - g[3], g[4] - g[5]]); m = np.sqrt((w ** 2).sum(0)); g = np.stack(np.gradient(m)); g /= np.sqrt((g ** 2).sum(0)) + 1e-4  # curls are kept turning
        v = still(v + lift * .5 + np.cross(g, w, axis=0).astype(f32) * (.34 if kind == 0 else .42) * S).astype(f32); d, *v = [carry(q.astype(f32), v, 1., 1) for q in (d, *v)]; v = np.stack(v) * f32(.985); d = np.clip(d, 0, None) * wall.astype(f32)
        if n % 8 == 0: print(kind, n, 'smoke', round(float(d.sum())), 'speed', round(float(np.abs(v).max()), 1), flush=True)
    a = np.clip(A[:, 5], 0, 1); thin = np.maximum(a, .004)[:, None]; w = np.clip(a * 40, 0, 1); lit = np.clip(A[:, :5] / thin, 0, 1); full = lambda q: gaussian_filter(q * w, (0, 8, 8)) / (gaussian_filter(w, (0, 8, 8)) + 1e-4); lit = np.stack([lit[:, i] * w + full(lit[:, i]) * (1 - w) for i in range(5)], 1)  # light carried on past the smoke's edge, so that none of it gets a rim
    nx, ny = lit[:, 0] - lit[:, 1], lit[:, 2] - lit[:, 3]; long = np.maximum(1, np.sqrt(nx ** 2 + ny ** 2) / .92); inside = (lit.mean(1) - .25) / .55; return np.stack([nx / long * .5 + .5, ny / long * .5 + .5, np.clip(inside, 0, 1), np.clip((a - .012) / .988, 0, 1)], -1)

def broken(n=1024):  # noise that repeats: soft cells, fine ones, and drawn-out streaks
    from scipy import fft
    rng = np.random.default_rng(5); y, x = np.meshgrid(fft.fftfreq(n) * n, fft.fftfreq(n) * n, indexing='ij')
    def one(low, high, slope, flat=1): r = np.hypot(x, y * flat); a = np.fft.ifft2(np.fft.fft2(rng.standard_normal((n, n))) * np.where((r >= low) & (r <= high), np.maximum(r, 1) ** slope, 0)).real; return a / a.std()
    def billow(low, high, slope): a = sum(np.abs(one(low * 2 ** i, high * 2 ** i, slope)) / 2 ** i for i in range(4)); return a
    rank = lambda a: (np.argsort(np.argsort(a.ravel())).reshape(a.shape) / a.size); return np.stack([1 - rank(billow(2, 6, -.5)), 1 - rank(billow(10, 24, -.5)), rank(one(3, 90, -1.1, 7))], -1)

if __name__ == '__main__':
    to = sys.argv[1]; os.makedirs(to, exist_ok=True); fresh = '--fresh' in sys.argv; N = int(next((a[2:] for a in sys.argv if a.startswith('n=')), 208)); kept = [os.path.join(KEPT, f) for f in ('light.webp', 'thick.webp', 'break.webp')]
    if fresh or not all(map(os.path.exists, kept)):
        both = np.concatenate([puffs(N, 0), puffs(N, 1)]); sheet = np.concatenate([np.concatenate(list(both[i * 8:i * 8 + 8]), 1) for i in range(16)], 0); sheet = (sheet * 255 + .5).astype('u1'); os.makedirs(KEPT, exist_ok=True)
        Image.fromarray(sheet[..., :3]).save(kept[0], quality=84, method=4); Image.fromarray(np.repeat(sheet[..., 3:], 3, -1)).save(kept[1], quality=90, method=4); Image.fromarray((broken() * 255).astype('u1')).save(kept[2], quality=92, method=4)
    Image.MAX_IMAGE_PIXELS = None; light, thick = (Image.open(f).convert('RGB') for f in kept[:2]); light.putalpha(thick.getchannel('G')); light.save(os.path.join(to, 'T_TyreSmoke.png'), compress_level=3); Image.open(kept[2]).convert('RGB').save(os.path.join(to, 'T_SmokeBreak.png')); print('smoke:', light.size)
