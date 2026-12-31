"""The cliff over the sea that the glass houses stand on, for their pictures: land, rock face and shore as one sheet, folded by noise, and the sea before it."""
import numpy as np, kit
from kit import *
def lattice(seed):
    g = np.random.default_rng(seed).random((64, 64, 64)).astype('f4')
    def at(x, y, z):
        i = [np.floor(v).astype(int) for v in (x, y, z)]; f = [v - k for v, k in zip((x, y, z), i)]; f = [v * v * (3 - 2 * v) for v in f]; o = 0
        for a in (0, 1):
            for b in (0, 1):
                for c in (0, 1): o = o + g[(i[0] + a) & 63, (i[1] + b) & 63, (i[2] + c) & 63] * (f[0] if a else 1 - f[0]) * (f[1] if b else 1 - f[1]) * (f[2] if c else 1 - f[2])
        return o * 2 - 1
    return at
def clouds(x, y, z, size, oct=5, seed=1, ridge=False):
    f = lattice(seed); o = 0; a = 1; t = 0
    for k in range(oct): v = f(x / size * 2 ** k + 7.3 * k, y / size * 2 ** k + 3.1 * k, z / size * 2 ** k + 1.7 * k); o = o + a * (1 - 2 * np.abs(v) if ridge else v); t += a; a *= .5
    return o / t
def edge(x):
    """Where the land ends: straight before the house, then bays and headlands."""
    far = np.clip((np.abs(x - 2) - 34) / 60, 0, 1); return -13.4 + far * (46 * np.sin(x / 95 + .5) + 24 * np.sin(x / 41 + 2.) + 8 * np.sin(x / 13)) - .0
def land(rock, low=-40., shelf=None, x0=-420, x1=520, fine=1., soil=None):
    """shelf(x, y) -> height of the ground, or None for the open country."""
    X = np.unique(np.concatenate([np.linspace(-60, 60, int(520 * fine)), np.linspace(x0, -60, int(330 * fine)), np.linspace(60, x1, int(330 * fine))])); top = np.r_[np.geomspace(420, .02, int(210 * fine)), 0.]; face = np.linspace(0, 1, int(230 * fine))[1:]; n, a, b = len(X), len(top), len(face)
    E = edge(X)[:, None]; Yt = E + top[None]; Xt = np.repeat(X[:, None], a, 1); hill = np.clip(Yt - 40, 0, 400) * .055 + np.clip((Yt - 60) / 200, 0, 1) * (14 + 30 * clouds(Xt, Yt, 0 * Xt, 170, 4, 21, True)) + 9 * clouds(Xt, Yt, 0 * Xt, 60, 4, 3) * np.clip((np.abs(Xt - 2) - 30) / 50 + np.clip((Yt - 20) / 60, 0, 1), 0, 1); Zt = hill + .25 * clouds(Xt, Yt, 0 * Xt, 3, 4, 5)
    if shelf is not None: Zt = shelf(Xt, Yt, Zt)
    z1 = Zt[:, -1:]; Zf = z1 + (low - 3 - z1) * face[None]; Xf = np.repeat(X[:, None], b, 1); drop = -(Zf - z1); Yf = E - drop * .28 - 9 * np.clip((drop - 26) / 14, 0, 1) ** 2
    big = clouds(Xf, Yf, Zf * .55, 19, 5, 7, True); layer = clouds(Xf * .18, Yf * .18, Zf, 2.6, 4, 9); small = clouds(Xf, Yf, Zf, 4.2, 6, 11, True); push = np.clip(drop / 5, 0, 1); Yf = Yf - push * (2.6 * big + 1.3 * layer + 1.7 * small); Zf = Zf + push * (.8 * small)
    Px, Py, Pz = (np.concatenate(q, 1) for q in ((Xt, Xf), (Yt, Yf), (Zt, Zf))); m = a + b; V = np.stack([Px, Py, Pz], -1).reshape(-1, 3); i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing='ij'); k = (i * m + j).ravel(); F = np.stack([k, k + 1, k + m + 1, k + m], -1)
    me = bpy.data.meshes.new('land'); me.vertices.add(len(V)); me.vertices.foreach_set('co', V.ravel().astype('f4')); me.loops.add(F.size); me.loops.foreach_set('vertex_index', F.ravel()); me.polygons.add(len(F)); me.polygons.foreach_set('loop_start', np.arange(0, F.size, 4)); me.materials.append(rock); me.materials.append(soil or rock); me.polygons.foreach_set('material_index', ((np.stack([k % m], 0)[0] < a - 6)).astype('i4')); me.update(); me.validate(); me.shade_smooth(); o = bpy.data.objects.new('land', me); bpy.context.scene.collection.objects.link(o)
    
    def at(x, y): i = int(np.clip(np.searchsorted(X, x), 0, n - 1)); return float(np.interp(y - E[i, 0], top[::-1], Zt[i, ::-1]))
    return dict(at=at)
def sea(low=-40., name='Sea', deep=(.004, .03, .045)):
    m = water(name, deep, .16, 7., .05); s = 9000; mesh('sea', [(-s, -s, low), (s, -s, low), (s, 300, low), (-s, 300, low)], [(0, 1, 2, 3)], m)
