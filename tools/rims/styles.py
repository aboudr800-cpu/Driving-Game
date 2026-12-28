# The catalogue. Each style is a front view (bars, windows or both), a side profile, and how the metal is worked. Names are the game's own.
from parts import *; import functools; from scipy.interpolate import CubicSpline, PchipInterpolator; from scipy.spatial import cKDTree
def bar(x, y, pts, w, curved=False):  # a chain of tapering bars: pts [(radius, degrees)], w the half width at each, metres; with five points or more, or when asked, one smooth curve
    if len(pts) >= 5 or curved: t, W, R = line(tuple(map(tuple, pts)), tuple(w)); return along(x, y, t, W, R)
    d = np.full(np.shape(x), 9.); n = len(pts)
    for i in range(n - 1): q, t = seg(x, y, *pol(*pts[i]), *pol(*pts[i + 1]), 0, 0); d = np.minimum(d, q - (w[i] + (w[i + 1] - w[i]) * t)) if i == 0 else smin(d, q - (w[i] + (w[i + 1] - w[i]) * t), .004)
    return d
@functools.lru_cache(None)
def line(pts, w): k = np.arange(len(pts)); u = np.linspace(0, len(pts) - 1, 1200); r, a = CubicSpline(k, np.array(pts))(u).T; P = np.stack(pol(r, a), 1); return cKDTree(P), CubicSpline(k, np.array(w))(u), P
def along(x, y, tree, W, P):  # distance to a finely drawn curve, less its width there; nobody asks for more than 3 cm
    far = W.max() + .030; p = np.stack([np.ravel(x), np.ravel(y)], 1); d, i = tree.query(p, distance_upper_bound=far); out = np.full(len(p), .030); ok = np.flatnonzero(np.isfinite(d)); p, i = p[ok], np.clip(i[ok], 1, len(P) - 2); T = P[i + 1] - P[i - 1]; L = (T * T).sum(1); q = p - P[i]; t = np.clip((q * T).sum(1) / L, -.5, .5); t = np.where((d[ok] > 0) & (((i == 1) & (t < -.4)) | ((i == len(P) - 2) & (t > .4))), np.nan, t)
    e = q - T * np.nan_to_num(t)[:, None]; n = np.abs(e[:, 0] * T[:, 1] - e[:, 1] * T[:, 0]) / np.sqrt(L); n = np.where(np.isnan(t), d[ok], n); out[ok] = n - np.interp(i + np.nan_to_num(t) * 2, np.arange(len(P)), W); return out.reshape(np.shape(x))
def curve(r0, a0, r1, a1, bend, n=5): return [(r0 + (r1 - r0) * t, a0 + (a1 - a0) * t + bend * np.sin(np.pi * t)) for t in np.linspace(0, 1, n)]
def disk(x, y, r, a, q): X, Y = pol(r, a); return np.hypot(x - X, y - Y) - q
def slot(x, y, pts, w): return bar(x, y, pts, w)

class Profile:  # a section: (distance, height, radius of the rounding) … as a smooth curve with the rows of points it needs
    def __init__(s, pts, deg=30):
        s.pts = pts; S, H, s.rows = [pts[0][0]], [pts[0][1]], []; n = len(pts)
        for i in range(n):
            a, h, q = pts[i]
            if i in (0, n - 1) or not q: S.append(a); H.append(h); s.rows.append(a); continue
            u, v = np.array([pts[i - 1][0] - a, pts[i - 1][1] - h]), np.array([pts[i + 1][0] - a, pts[i + 1][1] - h]); lu, lv = np.hypot(*u), np.hypot(*v); u /= lu; v /= lv; c = min(q, lu * .48, lv * .48); turn = np.degrees(np.arccos(np.clip(-u @ v, -1, 1))); t = np.linspace(0, 1, 25); b = np.outer((1 - t) ** 2, np.array([a, h]) + u * c) + np.outer(2 * t * (1 - t), [a, h]) + np.outer(t * t, np.array([a, h]) + v * c); S += list(b[:, 0]); H += list(b[:, 1]); m = max(1, int(np.ceil(turn / deg))); s.rows += list(np.interp(np.linspace(0, 1, m + 1), t, b[:, 0]))
        S = np.maximum.accumulate(np.array(S)) + np.arange(len(S)) * 1e-9; s.S, s.H = S, np.array(H); s.rows = sorted(set(round(float(r), 6) for r in s.rows))
    def __call__(s, d): return np.interp(d, s.S, s.H)
class Pocket:  # an area cut into the front, or raised from it when the depth is below 0. area(x, y, r, l) is above 0 inside, l being the distance to the nearest window; q the radius of the tool, which rounds the corners; `over`: windows may lie inside it
    def __init__(s, area, q, depth, wall=.0012, soft=.0008, over=False):
        s.area, s.q, s.over = area, q, over
        while True:  # a wall can be no wider than the tool that leaves the corner
            s.prof = Profile([(-.001, 0, 0), (.0001, 0, min(soft, wall * .5)), (wall + .0001, -depth, min(soft * 1.3, wall * .7)), (max(.03, wall * 3), -depth, 0)], 46); s.prof.rows = s.prof.rows[1:-1]
            if s.prof.rows[-1] <= q * .98: break
            wall *= .92; soft *= .92
class Shoulder:  # the section of a spoke from its edge inwards: [(distance, height, rounding) ...]. `wide(r)` stretches it where a spoke gets broader; on the hub it fades out, as bolts need a flat place
    def __init__(s, pts, wide=None, fade=(.0735, .092)): s.prof, s.wide, s.fade = Profile(pts), wide, fade; s.prof.rows = s.prof.rows[1:-1]
    def along(s, l, r): return l / s.wide(r) if s.wide else l
    def __call__(s, l, r): return s.prof(s.along(l, r)) * sm(*s.fade, r)
def around(x, y, n, off=0.): A = 2 * np.pi / n; return (np.arctan2(x, y) - off + A / 2) % A - A / 2   # the angle from the nearest of n places
def between(x, y, r, l):  # what a hub does not need between its bolts is taken out
    a = around(x, y, 5, np.pi / 5); q = np.hypot(r * np.cos(a) - .056, r * np.sin(a)); return np.minimum(np.minimum(r - .0445, .0660 - r), np.minimum(q - .0178, l - .0040))
BETWEEN = Pocket(between, .0034, .0050); ROUNDNUT = Pocket(lambda x, y, r, l: np.minimum(np.minimum(np.minimum(r - .0462, .0625 - r), .0150 - np.abs(around(x, y, 8) * r)), l - .004), .0040, .0045)
soft = lambda w=.0055, drop=.0016, q=.0016, **k: Shoulder([(0, -drop, 0), (w, 0, q), (.05, 0, 0)], **k)   # sloping shoulders and a flat top
dome = lambda w=.0060, drop=.0020, **k: Shoulder([(0, -drop * 1.25, 0), (w * .45, -drop * .32, w * .4), (w, 0, w * .4), (.05, 0, 0)], **k)
channel = lambda a, r0, r1, q=.0028, depth=.0032, wall=.0016, **k: Pocket(lambda x, y, r, l: np.minimum(np.minimum(l - a, r - r0), r1 - r), q, depth, wall, **k)  # a pocket along the middle of the spokes, `a` in from their edges
def tilt(n, path, low, high, ends=(.080, .110, .205, .232), reach=2):  # blades that lie at an angle like those of a fan: height from one side of the middle line to the other; path(r) in radians
    def f(x, y, r): a = np.arctan2(x, y) - path(r); A = 2 * np.pi / n; q = ((a + A / 2) % A - A / 2) / (A / 2); return (low + (high - low) * (q + 1) / 2) * sm(ends[0], ends[1], r) * (1 - sm(ends[2], ends[3], r))
    return f
class Style:
    def __init__(s, name, n, shape, mirror=True, bars=True, depth=(.060, .096), p=1.7, hub=.0772, kh=.018, kr=.012, ring=.2368, thick=(.050, .029), edge=.0024, mill=.0028, crown=0., groove=0., gw=.0045, lock=False, multi=False, finish='black', bolts=0, lugoff=None, back=.0016, inset=.012, tris=None, fine=.0009, face_bolts=None, reach=2, group='Forged', deep=None, r0=None, steps=None, relief=None, edges=None, pockets=(), text=None, rings=(), grain=.0072, tool=.0036, whole=False, rin=None, valve=None):  # valve: (radius, degrees from the top, radius of the hole)
        s.__dict__.update({k: v for k, v in locals().items() if k != 's'})
        s.rin = rin or (.2050 if multi else ring)
        r0, r1 = s.span(); s.deep = deep or round(max(depth[1], min(1.08 * (r1 - r0) / p, 1.9 * depth[0])), 3)   # at this the spokes leave the hub at 47 degrees: more looks like a funnel
        s.pockets = list(pockets) + ([BETWEEN] if not lock else [ROUNDNUT])
    def span(s): return s.r0 or (.0660 if s.lock else .0710), (.212 if s.multi else .243)
    def flat(s, x, y, r, a):  # the front view: below 0 is metal
        if s.whole: d = s.shape(x, y, r, a); d = smin(d, r - s.hub, s.kh); return smin(d, s.rin - r, s.kr)
        A = 2 * np.pi / s.n; h = (a + A / 2) % A - A / 2; h = np.abs(h) if s.mirror else h; X, Y = r * np.sin(h), r * np.cos(h)
        if s.mirror: d = s.shape(X, Y, r, h)
        else:  # only the copies that can be near are looked at
            m, X_ = (np.minimum, 9.) if s.bars else (np.maximum, -9.); d = np.full(np.shape(r), X_)
            for k in range(-s.reach, s.reach + 1): u = h + k * A; d = m(d, s.shape(r * np.sin(u), r * np.cos(u), r, u))
        rin = s.rin
        if s.bars: d = smin(d, r - s.hub, s.kh); d = smin(d, rin - r, s.kr)
        return d
    def plan(s, x, y, r, a, zo, depth):  # everything that does not change with z
        d = s.flat(x, y, r, a); R = .2235 if s.multi else 9.; rin = s.rin; r0, r1 = s.span(); t = np.clip((r - r0) / (r1 - r0), 0, 1); zf = zo - depth * (1 - t) ** s.p; sl = depth * s.p * np.maximum(1 - t, 1e-6) ** (s.p - 1) / (r1 - r0) * (t > 0) * (t < 1); cs = 1 / np.sqrt(1 + sl ** 2); th = s.thick[0] + (s.thick[1] - s.thick[0]) * sm(.06, .2, r); span = sm(s.hub + .010, s.hub + .030, r) * (1 - sm(rin - .030, rin - .012, r))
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
