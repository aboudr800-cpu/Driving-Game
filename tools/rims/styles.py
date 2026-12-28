# The catalogue. Each style is a front view (bars, windows or both), a side profile, and how the metal is worked. Names are the game's own.
from parts import *
def bar(x, y, pts, w):  # a chain of tapering bars: pts [(radius, degrees)], w the half width at each, metres; a bend in it is drawn as a smooth curve
    if len(pts) >= 5: t = np.linspace(0, len(pts) - 1, 26); from scipy.interpolate import CubicSpline as cs; k = np.arange(len(pts)); q = cs(k, np.array(pts))(t); pts, w = [tuple(v) for v in q], cs(k, np.array(w))(t)
    d = np.full(np.shape(x), 9., np.float32); n = len(pts)
    for i in range(n - 1): q, t = seg(x, y, *pol(*pts[i]), *pol(*pts[i + 1]), 0, 0); d = np.minimum(d, q - (w[i] + (w[i + 1] - w[i]) * t)) if i == 0 or n > 6 else smin(d, q - (w[i] + (w[i + 1] - w[i]) * t), .004)
    return d
def curve(r0, a0, r1, a1, bend, n=5): return [(r0 + (r1 - r0) * t, a0 + (a1 - a0) * t + bend * np.sin(np.pi * t)) for t in np.linspace(0, 1, n)]
def disk(x, y, r, a, q): X, Y = pol(r, a); return np.hypot(x - X, y - Y) - q
def slot(x, y, pts, w): return bar(x, y, pts, w)

class Style:
    def __init__(s, name, n, shape, mirror=True, bars=True, depth=(.060, .096), p=1.7, hub=.0665, kh=.018, kr=.012, ring=.2415, thick=(.050, .029), edge=.0024, mill=.0028, crown=0., groove=0., gw=.0045, lock=False, multi=False, finish='black', bolts=0, lugoff=None, back=.0016, inset=.012, tris=None, fine=.0009, face_bolts=None, reach=2):
        s.__dict__.update({k: v for k, v in locals().items() if k != 's'})
    def plan(s, x, y, r, a, zo, depth):  # everything that does not change with z
        A = 2 * np.pi / s.n; h = (a + A / 2) % A - A / 2; h = np.abs(h) if s.mirror else h; X, Y = r * np.sin(h), r * np.cos(h)
        if s.mirror: d = s.shape(X, Y, r, h)
        else: d = np.minimum.reduce([s.shape(r * np.sin(h + k * A), r * np.cos(h + k * A), r, h + k * A) for k in range(-s.reach, s.reach + 1)]) if s.bars else np.maximum.reduce([s.shape(r * np.sin(h + k * A), r * np.cos(h + k * A), r, h + k * A) for k in range(-s.reach, s.reach + 1)])
        R = .2235 if s.multi else 9.; rin = .2050 if s.multi else s.ring
        if s.bars: d = smin(d, r - s.hub, s.kh); d = smin(d, rin - r, s.kr)
        else: d = np.maximum(d, np.float32(-.03))
        r0, r1 = s.hub - .004, (.212 if s.multi else .243); t = np.clip((r - r0) / (r1 - r0), 0, 1); zf = zo - depth * (1 - t) ** s.p; sl = depth * s.p * np.maximum(1 - t, 1e-6) ** (s.p - 1) / (r1 - r0) * (t > 0) * (t < 1); cs = 1 / np.sqrt(1 + sl ** 2); th = s.thick[0] + (s.thick[1] - s.thick[0]) * sm(.06, .2, r); span = sm(s.hub + .010, s.hub + .030, r) * (1 - sm(rin - .030, rin - .012, r))
        lift = s.crown * sm(-.0012, -.0060, d) * span - s.groove * (sm(-s.gw, -s.gw - .0018, d)) * span; return d, zf + lift, cs, th, span, R
    def solid(s, r, z, g, zo, depth):
        d, zf, cs, th, span, R = g; u = zf - z; side = d + s.mill * span * sm(.0070, .0105, u) * (1 - sm(th - .0105, th - .0065, u)) + .05 * np.maximum(u - .004, 0); b = cham(side, (z - zf) * cs, s.edge, .0007); b = cham(b, (zf - th - z) * cs, s.back, .0008)
        if s.multi: b = cham(b, r - R, .0016, .0005)
        dish, dr = (.008, .0415) if s.lock else (.0045, .036); b = smax(b, -smax(r - dr, zo - depth - dish - z, .001), .0009); return smax(b, -(r - (.0285 if s.lock else .0305)), .0008)
    def lugged(s, x, y, b, z, zh): return b if s.lock else lugs(x, y, b, z, zh, 5, off=s.lugoff if s.lugoff is not None else np.pi / 5)

class Made(Rim):  # meshes the spokes with their own symmetry and the hub with that of its bolts
    def __init__(s, st, zo, depth, zr): s.st, s.zo, s.depth, s.zr = st, zo, depth, zr; s.cut = st.hub - .0005
    def at(s, P):
        x, y, z = P[:, 0], P[:, 1], P[:, 2]; r = np.maximum(np.hypot(x, y), 1e-6); a = np.arctan2(x, y); out = np.empty(len(P))
        for q in range(0, len(P), 400000): k = slice(q, q + 400000); b = s.st.solid(r[k], z[k], s.st.plan(x[k], y[k], r[k], a[k], s.zo, s.depth), s.zo, s.depth); out[k] = np.where(r[k] < s.cut, s.st.lugged(x[k], y[k], b, z[k], s.zo - s.depth), b)
        return out
    def ringmesh(s, n, r0, r1, lug, tris, step, ends):
        A = 2 * np.pi / n; nr = int((r1 - r0) / step) + 2; na = int(r1 * .8 * A / step) + 2; nz = int((s.zr[1] - s.zr[0]) / step) + 1; R, T, Z = np.linspace(r0, r1, nr, dtype=np.float32), np.linspace(-A / 2, A / 2, na, dtype=np.float32), np.linspace(*s.zr, nz, dtype=np.float32); r, a = np.meshgrid(R, T, indexing='ij'); x, y = r * np.sin(a), r * np.cos(a); g = s.st.plan(x, y, r, a, s.zo, s.depth); F = np.empty((nr, na, nz), np.float32)
        for k, z in enumerate(Z): b = s.st.solid(r, z, g, s.zo, s.depth); F[:, :, k] = s.st.lugged(x, y, b, z, s.zo - s.depth) if lug else b
        if ends[0]: F[0] = np.maximum(F[0], 1e-4)
        if ends[1]: F[-1] = np.maximum(F[-1], 1e-4)
        v, f, _, _ = marching_cubes(F, 0); rr, aa, zz = np.interp(v[:, 0], np.arange(nr), R), np.interp(v[:, 1], np.arange(na), T), np.interp(v[:, 2], np.arange(nz), Z); V = np.c_[rr * np.sin(aa), rr * np.cos(aa), zz]; m = pyfqmr.Simplify(); m.setMesh(V * 1000, f); m.simplify_mesh(target_count=int(tris / n), aggressiveness=5, preserve_border=True, verbose=0); V, f, _ = m.getMesh(); V = V / 1000; P, I = [], []
        for k in range(n): c, d = np.cos(A * k), np.sin(A * k); P.append(np.c_[V[:, 0] * c + V[:, 1] * d, V[:, 1] * c - V[:, 0] * d, V[:, 2]]); I.append(f + k * len(V))
        P, I = np.vstack(P), np.vstack(I); key = np.round(P * 20000).astype(np.int64); _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True); I = inv.ravel()[I]; P = P[first]; return P, I[(I[:, 0] != I[:, 1]) & (I[:, 1] != I[:, 2]) & (I[:, 0] != I[:, 2])]
    def mesh(s, step=.0009, tris=30000):
        st = s.st; edge = .2255 if st.multi else .2475; A, I = s.ringmesh(st.n, s.cut, edge, False, tris, step, (0, 1)); B, J = s.ringmesh(5 if not st.lock else 6, .0275 if not st.lock else .0265, s.cut, True, 5200, step, (1, 0)); return np.vstack([A, B]), np.vstack([I, J + len(A)])
