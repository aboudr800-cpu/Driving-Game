# A quick look at exported faces without a renderer: python quick.py <out.jpg> <view> <px> <columns> ids…  Reflections of a drawn studio, soft shade from the depths; about two seconds a picture.
import sys, os, numpy as np; from PIL import Image, ImageDraw; from scipy.ndimage import gaussian_filter, map_coordinates
from export import unpack, OUT; from parts import *; from render import FIN, VIEW, remap, below, TWO
def studio():  # what the metal sees, as a map of directions (height, turn)
    H, W = 256, 512; el = np.linspace(-np.pi / 2, np.pi / 2, H)[:, None]; az = np.linspace(-np.pi, np.pi, W, endpoint=False)[None]; E = np.interp(el, [-1.57, -.45, -.06, 0, .30, .62, .72, 1.57], [.05, .03, .05, .50, .20, .14, .95, 1.1]) + 0 * az
    for a, w, e0, e1, v in ((-1.35, .10, -.5, 1.0, 3.2), (.95, .11, -.4, .9, 2.6), (.15, .9, .50, .66, 1.6), (2.6, .3, -.2, .8, 1.2), (-2.5, .2, -.6, .7, 1.4)): E = np.maximum(E, v * (np.abs(az - a) < w) * (el > e0) * (el < e1))
    return [gaussian_filter(E, (s * .5 + .2, s + .2), mode=('nearest', 'wrap')) for s in (0, 3, 8, 18, 40)]
ENV = studio()
def seen(D, level): u = (np.arctan2(D[:, 0], D[:, 2]) + np.pi) / 2 / np.pi * 512; v = (np.arcsin(np.clip(D[:, 1], -1, 1)) / np.pi + .5) * 255; k = min(int(level), 3); f = level - k; g = lambda E: map_coordinates(E, [v, u], order=1, mode='grid-wrap'); return g(ENV[k]) * (1 - f) + g(ENV[k + 1]) * f
def scene(h, parts, depth, W=.262):
    zl = W / 2 + .001; zo = zl - h['inset']; zh = zo - depth; P, I, N = parts['face']; low = below({**h, 'z0': 0}, P)[I].max(1) > .0008; P, N = remap(h, P, N, depth); two = os.environ.get('FINISH') or h['finish']; two = TWO.get(two, (two, two)); f = FIN[two[1]]; t = lambda q, m: (q[0], orient(*q[:3]), q[2], m); dark = (.02, .02, .022, .5, .35, .5); L = [(P + [0, 0, zo], I[low], N, f), (P + [0, 0, zo], I[~low], N, FIN[two[0]]), t(turn(lathe(barrel(zl, W, step=lip3(zl, zo) if h['multi'] else None), 160)), FIN['polished'] if h['multi'] else f)]
    L += [t(q, (.012, .012, .013, 0, .75, .1)) for q in tyre3(zl, W)[:2]]; zd = zh - .062; L += [t(q, (.10, .10, .11, .8, .5, 0)) for q in disc3(zd)[:1]] + [t(bell(zd), dark)]
    if h['lock']: L.append(t(lock(zh - .008), (.32, .012, .016, .95, .28, .6)))
    else: L += [t(bolts(None, 5, .056, np.pi / 5, zh - .0165, .0074, .015), (.10, .105, .115, 1, .3, 0)), t(cap(zh - .0035), dark)]
    if h['bolts']: L.append(t(bolts(None, h['bolts'], .2140, np.pi / h['bolts'], zo + .0002, .0034, .0036), (.55, .56, .58, 1, .22, 0)))
    if h['faceBolts']: n, R = h['faceBolts']; L += [t(bolts(None, n, R, 0, zl + .0050, .0046, .0050), (.55, .56, .58, 1, .22, 0)), t(turn(lathe(fillet([(.2480, zl - .012, 0), (.2480, zl + .0050, .0015), (.2615, zl + .0050, .0015), (.2670, zl - .0010, .002), (.2670, zl - .008, 0)], 3), 128)), FIN['gunmetal'])]
    return L
def picture(L, at, to, lens, px, ss=2):
    n = px * ss; at, to = np.array(at, float), np.array(to, float); f = at - to; f /= np.linalg.norm(f); x = np.cross([0, 1, 0], f); x /= np.linalg.norm(x); y = np.cross(f, x); M = np.stack([x, y, f]); k = lens / 36 * n; Z = np.full(n * n, 9., np.float32); T = np.full(n * n, -1); tri, nor, mats, view = [], [], [], []
    for m, (P, I, N, c) in enumerate(L): q = (P - at) @ M.T; tri.append(q[I]); nor.append(N[I]); mats.append(np.full(len(I), m))
    tri, nor, mats = np.concatenate(tri), np.concatenate(nor), np.concatenate(mats); d = -tri[..., 2]; s = np.stack([tri[..., 0] / d * k + n / 2, n / 2 - tri[..., 1] / d * k], -1); area = (s[:, 1, 0] - s[:, 0, 0]) * (s[:, 2, 1] - s[:, 0, 1]) - (s[:, 1, 1] - s[:, 0, 1]) * (s[:, 2, 0] - s[:, 0, 0]); lo = np.clip(np.floor(s.min(1)), 0, n - 1).astype(int); hi = np.clip(np.ceil(s.max(1)), 0, n - 1).astype(int); keep = np.flatnonzero((area < 0) & (d.min(1) > .02) & (hi >= lo).all(1) & (s.max(1) > 0).all(1) & (s.min(1) < n).all(1)); w = hi - lo + 1; cnt = (w[:, 0] * w[:, 1])[keep]; best = None
    out = []; 
    for g in np.array_split(keep, max(1, int(cnt.sum() / 6e6) + 1)):
        c = w[g, 0] * w[g, 1]; i = np.repeat(np.arange(len(g)), c); o = np.arange(c.sum()) - np.repeat(np.cumsum(c) - c, c); t = g[i]; X = lo[t, 0] + o % w[t, 0]; Y = lo[t, 1] + o // w[t, 0]; u = X + .5; v = Y + .5; a = s[t]; e1 = ((a[:, 2, 0] - a[:, 1, 0]) * (v - a[:, 1, 1]) - (a[:, 2, 1] - a[:, 1, 1]) * (u - a[:, 1, 0])) / area[t]; e2 = ((a[:, 0, 0] - a[:, 2, 0]) * (v - a[:, 2, 1]) - (a[:, 0, 1] - a[:, 2, 1]) * (u - a[:, 2, 0])) / area[t]; e3 = 1 - e1 - e2; ok = (e1 >= 0) & (e2 >= 0) & (e3 >= 0); t, X, Y, e = t[ok], X[ok], Y[ok], np.stack([e1, e2, e3], 1)[ok]; q = e / d[t]; z = 1 / q.sum(1); out.append((Y * n + X, z, t, q * z[:, None]))
    p, z, t, b = [np.concatenate(v) for v in zip(*out)]; o = np.lexsort((z, p)); p, z, t, b = p[o], z[o], t[o], b[o]; first = np.r_[True, p[1:] != p[:-1]]; p, z, t, b = p[first], z[first], t[first], b[first]; D = np.full(n * n, z.max() + .3); D[p] = z; D = D.reshape(n, n); occ = np.zeros((n, n))
    for r, w_ in ((.006, .8), (.018, 1.), (.045, 1.)): sg = r * k / z.mean(); q = gaussian_filter(D, sg); occ += w_ * np.clip((D - q) / r / 2.2, 0, 1)
    ao = np.exp(-1.7 * occ).ravel()[p]; N = np.einsum('ij,ijk->ik', b, nor[t]); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); px_, py_ = p % n + .5, p // n + .5; V = np.stack([(px_ - n / 2) / k, (n / 2 - py_) / k, -np.ones(len(p))], 1) @ M; V /= np.linalg.norm(V, axis=1, keepdims=True); c = np.einsum('ij,ij->i', V, N); R = V - 2 * c[:, None] * N; fres = (1 - np.clip(-c, 0, 1)) ** 5; C = np.zeros((len(p), 3)); diff = seen(N, 3.99); m = mats[t]
    for i, (_, _, _, q) in enumerate(L):
        j = m == i
        if not j.any(): continue
        col, met, rough, coat = np.array(q[:3]), *q[3:]; a = ao[j, None]; fr = fres[j, None]; C[j] = (col * (1 - met) * diff[j, None] + (col * met + .04 * (1 - met) + (1 - col) * met * fr) * seen(R[j], min(rough * 6.5, 3.99))[:, None]) * a + coat * (.04 + .8 * fr) * seen(R[j], .2)[:, None] * a
    A = np.full((n * n, 3), .30); A[p] = C; A = A.reshape(px, ss, px, ss, 3).mean((1, 3)); A = 1 - np.exp(-A * 1.55); return Image.fromarray((np.clip(A, 0, 1) ** (1 / 2.2) * 255 + .5).astype('uint8'))
if __name__ == '__main__':
    out, views, px, cols, *ids = sys.argv[1:]; px, cols = int(px), int(cols); src = os.environ.get('RIMS', OUT); ids = ids or [f[:-4] for f in sorted(os.listdir(src)) if f.endswith('.bin') and f != 'caliper.bin']; tiles = [(i, v) for i in ids for v in views.split(',')]; S = Image.new('RGB', (cols * px, -(-len(tiles) // cols) * px)); d = ImageDraw.Draw(S)
    for n, (i, v) in enumerate(tiles):
        h, parts = unpack(f'{src}/{i}.bin'); deep = v == 'deep'; at, to, lens, _ = VIEW['front' if deep else v]; im = picture(scene(h, parts, h['deep'] if deep else h['depth'], .308 if deep else .262), at, to, lens, px); S.paste(im, (n % cols * px, n // cols * px)); d.text((n % cols * px + 6, n // cols * px + 4), f"{h['name']} {v if v != 'front' else ''}", (20, 20, 20))
    S.save(out, quality=91)
