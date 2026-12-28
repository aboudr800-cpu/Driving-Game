# Forged rims, modelled as solids: every shape is a distance to a surface, so that spokes flow into the hub and the barrel with real fillets and every edge can carry a machined chamfer.
# Written in the wheel's own space: z points out of the car, metres.
import numpy as np, sys, json, time
from skimage.measure import marching_cubes
from scipy.ndimage import map_coordinates
import pyfqmr
sm = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
def smin(a, b, k): h = np.clip(.5 + .5 * (b - a) / k, 0, 1); return b * (1 - h) + a * h - k * h * (1 - h)
smax = lambda a, b, k: -smin(-a, -b, k)
def cham(a, b, c, k=.0006): return smax(smax(a, b, k), (a + b + c) * .70710678, k)   # two faces meeting with a bevel c wide
def seg(x, y, ax, ay, bx, by, wa, wb):  # a tapering bar seen from the front
    ex, ey = bx - ax, by - ay; t = np.clip(((x - ax) * ex + (y - ay) * ey) / (ex * ex + ey * ey), 0, 1); return np.hypot(x - ax - ex * t, y - ay - ey * t) - (wa + (wb - wa) * t), t
pol = lambda r, a: (r * np.sin(np.radians(a)), r * np.cos(np.radians(a)))

class Rim:
    def __init__(s, n, face, r0=.0275, r1=.2475, zr=(-.075, .10)): s.n, s.face, s.r0, s.r1, s.zr = n, face, r0, r1, zr
    def field(s, r, a, z): return s.face(r * np.sin(a), r * np.cos(a), r, a, z)
    def mesh(s, step=.0008, tris=9000):
        A = 2 * np.pi / s.n; nr = int((s.r1 - s.r0) / step) + 1; na = int(s.r1 * .8 * A / step) + 1; nz = int((s.zr[1] - s.zr[0]) / step) + 1
        R = np.linspace(s.r0, s.r1, nr, dtype=np.float32); T = np.linspace(-A / 2, A / 2, na, dtype=np.float32); Z = np.linspace(s.zr[0], s.zr[1], nz, dtype=np.float32); F = np.empty((nr, na, nz), np.float32); r, a = np.meshgrid(R, T, indexing='ij')
        for k, z in enumerate(Z): F[:, :, k] = s.field(r, a, np.float32(z))
        F[0] = np.maximum(F[0], 1e-4); F[-1] = np.maximum(F[-1], 1e-4)
        v, f, _, _ = marching_cubes(F, 0); rr, aa, zz = np.interp(v[:, 0], np.arange(nr), R), np.interp(v[:, 1], np.arange(na), T), np.interp(v[:, 2], np.arange(nz), Z); V = np.c_[rr * np.sin(aa), rr * np.cos(aa), zz]
        m = pyfqmr.Simplify(); m.setMesh(V * 1000, f); m.simplify_mesh(target_count=tris, aggressiveness=5, preserve_border=True, verbose=0); V, f, _ = m.getMesh(); V = V / 1000
        P, I = [], []; # all round
        for k in range(s.n): c, d = np.cos(A * k), np.sin(A * k); P.append(np.c_[V[:, 0] * c + V[:, 1] * d, V[:, 1] * c - V[:, 0] * d, V[:, 2]]); I.append(f + k * len(V))
        P, I = np.vstack(P), np.vstack(I); key = np.round(P * 20000).astype(np.int64); _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True); inv = inv.ravel(); P, I = P[first], inv[I]; I = I[(I[:, 0] != I[:, 1]) & (I[:, 1] != I[:, 2]) & (I[:, 0] != I[:, 2])]
        return P, I
    def at(s, P): r = np.hypot(P[:, 0], P[:, 1]); a = np.arctan2(P[:, 0], P[:, 1]); A = 2 * np.pi / s.n; a = (a + A / 2) % A - A / 2; return s.field(np.maximum(r, 1e-6), a, P[:, 2])
    def normals(s, P, e=.00025):
        N = np.stack([s.at(P + e * np.eye(3)[k]) - s.at(P - e * np.eye(3)[k]) for k in range(3)], 1); return N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)

def lugs(x, y, d, z, zh, n, r=.056, off=0.):  # bolt pockets in the hub
    A = 2 * np.pi / n; a = np.arctan2(x, y) - off; a = (a + A / 2) % A - A / 2; q = np.hypot(np.hypot(x, y) * np.cos(a) - r, np.hypot(x, y) * np.sin(a)); d = -cham(-d, -np.maximum(q - .0132, zh - .017 - z), -.0014) if False else smax(d, -smax(q - .0132, (zh - .0165) - z, .0012), .0010); return smax(d, -(q - .0082), .0006)

# 1. Five pairs of long, thin spokes, deep concave, sides milled out to an I.
def duo(depth=.072, zo=.112, w=(.0098, .0062, .0092), split=(5.2, 17.5)):
    def f(x, y, r, a, z):
        X = np.abs(x); (ax, ay), (bx, by) = pol(.050, split[0]), pol(.256, split[1]); d, t = seg(X, y, ax, ay, bx, by, 0, 0); half = np.where(t < .55, w[0] + (w[1] - w[0]) * sm(0, .55, t), w[1] + (w[2] - w[1]) * sm(.55, 1, t)); d2 = d - half
        d2 = smin(d2, r - .0665, .020); d2 = smin(d2, .2415 - r, .013); t2 = np.clip((r - .062) / (.243 - .062), 0, 1); slope = depth * 1.75 * (1 - t2) ** .75 / .181; zf = zo - depth * (1 - t2) ** 1.75 + .0; zf = np.where(r < .062, zo - depth, zf); cs = 1 / np.sqrt(1 + slope ** 2)
        thick = .050 - .021 * sm(.06, .2, r); front = (z - zf) * cs; under = zf - z; ind = sm(.082, .102, r) * (1 - sm(.215, .234, r)); milled = d2 + .0029 * ind * sm(.0070, .0105, under) * (1 - sm(thick - .0105, thick - .0065, under)); side = milled + .05 * np.maximum(under - .004, 0)
        body = cham(side, front, .0024, .0007); body = cham(body, (zf - thick - z) * cs, .0016, .0008); dish = smax(r - .036, zo - depth - .0045 - z, .001); body = smax(body, -dish, .0009); return lugs(x, y, smax(body, -(r - .0305), .0008), z, zo - depth, 5, off=np.pi / 5)
    return Rim(5, f)
fold = lambda a, A: np.abs((a + A / 2) % A - A / 2)
def lace(zo, depth=.030, R=.2235, N=10):  # a three-piece centre: crossed bars, a ring of small bolts, a deep polished lip in front of it
    A = 2 * np.pi / N
    def f(x, y, r, a, z):
        h = fold(a, A); X, Y = r * np.sin(h), r * np.cos(h); pts = [(.060, 0), (.134, 18), (.212, 0)]; d2 = np.full(np.shape(r), 9., np.float32)
        for (r0, a0), (r1, a1), (w0, w1) in zip(pts, pts[1:], ((.0078, .0058), (.0058, .0066))): d, t = seg(X, Y, *pol(r0, a0), *pol(r1, a1), 0, 0); d2 = smin(d2, d - (w0 + (w1 - w0) * t), .006)
        bx, by = pol(.134, 18); X2 = X - bx; d2 = smin(d2, np.hypot(X2, Y - by) - .0098, .007)  # where two bars cross
        d2 = smin(d2, r - .0655, .012); d2 = smin(d2, .2045 - r, .009); t2 = np.clip((r - .062) / (.150), 0, 1); zf = zo - depth * (1 - t2) ** 1.6; cs = 1 / np.sqrt(1 + (depth * 1.6 * (1 - t2) ** .6 / .15) ** 2); thick = .034 - .016 * sm(.06, .19, r); under = zf - z
        crown = .0016 * sm(-.0012, -.0052, d2) * sm(.070, .082, r) * (1 - sm(.196, .203, r))                                  # bars are raised along the middle
        side = d2 + .10 * np.maximum(under - .002, 0); body = cham(side, (z - zf - crown) * cs, .0028, .0009); body = cham(body, (zf - thick - z) * cs, .0014, .0007); body = cham(body, r - R, .0016, .0005)
        body = smax(body, -smax(r - .037, zo - depth - .0045 - z, .001), .0009); return lugs(x, y, smax(body, -(r - .0305), .0008), z, zo - depth, 5)
    return Rim(5, f, r1=R + .002)
def six(zo, depth=.060):  # six broad spokes for the track, with a centre lock
    def f(x, y, r, a, z):
        X = np.abs(x); d, t = seg(X, y, *pol(.045, 0), *pol(.262, 0), 0, 0); half = .0215 - .0065 * sm(.05, .5, t) + .0075 * sm(.62, .98, t); d2 = d - half; d2 = smin(d2, r - .064, .026); d2 = smin(d2, .2415 - r, .020)
        t2 = np.clip((r - .060) / .183, 0, 1); zf = zo - depth * (1 - t2) ** 1.55; cs = 1 / np.sqrt(1 + (depth * 1.55 * (1 - t2) ** .55 / .183) ** 2); thick = .056 - .024 * sm(.06, .2, r); under = zf - z
        slot = smax(np.abs(X) - (.0062 + .0020 * sm(.12, .21, r)), np.maximum(.094 - r, r - .218), .004); pocket = .0075 * (1 - sm(-.0016, .0010, slot)); ind = sm(.078, .10, r) * (1 - sm(.205, .226, r)); milled = d2 + .0036 * ind * sm(.0085, .0130, under) * (1 - sm(thick - .0125, thick - .0080, under))
        body = cham(milled + .05 * np.maximum(under - .004, 0), (z - zf + pocket) * cs, .0032, .0008); body = cham(body, (zf - thick - z) * cs, .002, .0008); body = smax(body, -smax(r - .0415, zo - depth - .008 - z, .002), .0012); return smax(body, -(r - .0285), .001)
    return Rim(6, f)
