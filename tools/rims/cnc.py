# Rims built the way a machine cuts them: the exact outline of every window, followed inwards and downwards by clean rows of faces for each bevel, wall and pocket. No carving, no simplifying, so edges run true and light flows along them.
from styles import *
import bpy; from mathutils.geometry import delaunay_2d_cdt; from mathutils import Vector
from skimage.measure import find_contours
from scipy.ndimage import gaussian_filter1d
E3 = 1e-3
class Cut:
    def __init__(s, st, zo, depth): s.st, s.zo, s.depth = st, zo, depth
    def d(s, x, y): r = np.maximum(np.hypot(x, y), 1e-6); return s.st.plan(x, y, r, np.arctan2(x, y), s.zo, s.depth)[0]
    def grad(s, P, e=.00015): x, y = P[:, 0], P[:, 1]; g = np.c_[s.d(x + e, y) - s.d(x - e, y), s.d(x, y + e) - s.d(x, y - e)]; return g / np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-9)
    def z(s, r):
        st = s.st; r0, r1 = st.hub - .004, (.212 if st.multi else .243); t = np.clip((r - r0) / (r1 - r0), 0, 1); return s.zo - s.depth * (1 - t) ** st.p
    def zn(s, P): r = np.hypot(P[:, 0], P[:, 1]); sl = (s.z(r + 2e-4) - s.z(r - 2e-4)) / 4e-4; n = np.c_[-sl * P[:, 0] / r, -sl * P[:, 1] / r, np.ones(len(P))]; return n / np.linalg.norm(n, axis=1, keepdims=True)
    def loops(s):  # outlines of the windows, points close together where they bend
        R = s.st.ring + .004 if not s.st.multi else .2065; n = 1300; g = np.linspace(-.25, .25, n); X, Y = np.meshgrid(g, g, indexing='ij'); r = np.hypot(X, Y); D = s.d(X.ravel(), Y.ravel()).reshape(n, n); D[r < s.st.hub - .006] = -.01; D[r > .2475] = -.01; out = []
        for c in find_contours(D, 0):
            if len(c) < 40 or np.linalg.norm(c[0] - c[-1]) > 2: continue
            P = np.interp(c[:-1], np.arange(n), g)
            for _ in range(4): P = P - s.d(P[:, 0], P[:, 1])[:, None] * s.grad(P)
            d = np.linalg.norm(np.roll(P, -1, 0) - P, axis=1); N = s.grad(P); T = np.arctan2(N[:, 1], N[:, 0]); k = np.abs(np.angle(np.exp(1j * (np.roll(T, -3) - np.roll(T, 3))))) / np.maximum(d * 6, 1e-6); k = gaussian_filter1d(k, 4, mode='wrap'); step = np.clip(.16 / np.maximum(k, 1), .0009, .0062); step = gaussian_filter1d(step, 6, mode='wrap'); w = np.r_[0, np.cumsum(d / step)]; m = max(16, int(round(w[-1]))); q = np.interp(np.linspace(0, w[-1], m, endpoint=False), w, np.arange(len(P) + 1)); P = np.c_[[np.interp(q, np.arange(len(P) + 1), np.r_[P[:, k], P[0, k]]) for k in (0, 1)]].T
            for _ in range(3): P = P - s.d(P[:, 0], P[:, 1])[:, None] * s.grad(P)
            if np.sum(P[:, 0] * np.roll(P[:, 1], -1) - P[:, 1] * np.roll(P[:, 0], -1)) < 0: P = P[::-1]
            out.append(P)
        return out
    def room(s, P, G):  # how far in from the outline the middle of the bar lies
        best = np.zeros(len(P)); at = np.zeros(len(P))
        for l in np.arange(.0008, .0165, .0006): v = -s.d(*(P - G * l).T); k = (v > best) & (at >= l - .0011); best[k] = v[k]; at[k] = l
        return np.maximum(at, .001)
    def build(s):
        st = s.st; V, N, F = [], [], []; n = 0
        def rows(rs, ok=None):  # rings of points of equal length, each with its light: quads between them
            nonlocal n; m = len(rs[0][0]); base = n
            for p, q in rs: V.append(p); N.append(q); n += m
            i = np.arange(m); j = (i + 1) % m
            for k in range(len(rs) - 1): a = base + k * m; b = a + m; F.append(np.c_[a + i, a + j, b + j]); F.append(np.c_[a + i, b + j, b + i])
        hubz = s.zo - s.depth; face, inner = [], []
        for P in s.loops():
            G = s.grad(P); r = np.hypot(*P.T); sp = sm(st.hub + .010, st.hub + .030, r) * (1 - sm((.2050 if st.multi else st.ring) - .030, (.2050 if st.multi else st.ring) - .012, r)); room = s.room(P, G); e = np.minimum(st.edge, room * .55); up = np.array([0, 0, 1.]); G3 = np.c_[G, np.zeros(len(P))]; R = []
            at = lambda l: P - G * np.asarray(l).reshape(-1, 1) if np.ndim(l) else P - G * l
            def put(l, z, nrm): q = at(l); R.append((np.c_[q, z], nrm / np.linalg.norm(nrm, axis=1, keepdims=True)))
            zf = lambda l: s.z(np.hypot(*at(l).T)); fn = s.zn(P)
            deep = st.groove or -st.crown
            if deep:  # a pocket along the middle, or a raised one
                a = np.minimum(st.gw if st.groove else .0014, room * .45); b = a + np.minimum(.0016 if st.groove else .0042, room * .4); h = deep * sp; w = b - a; tilt = G3 * (h / np.maximum(w, 1e-5))[:, None] * -1 + fn
                put(b + .0004, zf(b + .0004) - h, fn); inner.append(R[-1][0]); put(b, zf(b) - h, fn * .7 + tilt * .5 if st.groove else fn); put(b - w * .12, zf(b - w * .12) - h * .90, tilt); put(a + w * .12, zf(a + w * .12) - h * .10, tilt); put(a, zf(a), fn); 
                if (a > e + .0009).all(): put(e + .0005, zf(e + .0005), fn)
            else: put(e + .0006, zf(e + .0006), fn); inner.append(R[-1][0])
            c = .00045; bev = fn + G3; put(e + .0002, zf(e + .0002), fn); put(e - c, zf(e - c) - c, bev); put(np.full(len(P), c), zf(np.full(len(P), c)) - e + c, bev); z0 = zf(np.zeros(len(P))) - e; put(np.zeros(len(P)), z0 - c, G3)
            th = st.thick[0] + (st.thick[1] - st.thick[0]) * sm(.06, .2, r); top = zf(np.zeros(len(P))); ml = np.minimum(st.mill * sp, room * .45)
            if st.mill:
                sh = st.mill * sp / .0032; put(np.zeros(len(P)), top - .0070, G3); lo = G3 - up * sh[:, None]; put(ml * .10, top - .0076, lo); put(ml * .90, top - .0102, lo); put(ml, top - .0110, G3); put(ml, top - th + .0110, G3); hi = G3 + up * sh[:, None]; put(ml * .90, top - th + .0102, hi); put(ml * .10, top - th + .0076, hi); put(np.zeros(len(P)), top - th + .0068, G3)
            put(np.zeros(len(P)), top - th + .0020, G3); put(np.full(len(P), .0018), top - th, G3 - up); rows(R)
        # The front itself: everything between the outlines, the bolt holes, the bore and the outer edge.
        def ring(r, m, cx=0, cy=0): a = np.linspace(0, 2 * np.pi, m, endpoint=False); return np.c_[cx + r * np.sin(a), cy + r * np.cos(a)]
        def turnings(prof, m, cx=0, cy=0, z=0):  # (radius, z, nr, nz)
            a = np.linspace(0, 2 * np.pi, m, endpoint=False); rs = []
            for r, zz, nr, nz in prof: q = np.hypot(nr, nz); rs.append((np.c_[cx + r * np.sin(a), cy + r * np.cos(a), np.full(m, z + zz)], np.c_[nr / q * np.sin(a), nr / q * np.cos(a), np.full(m, nz / q)]))
            rows(rs)
        M = 200; R1 = (.2235 if st.multi else .2450); holes = []
        if st.multi: turnings([(R1 - .0022, 0, 0, 1), (R1 - .0018, -.0001, .1, 1), (R1 - .0003, -.0015, 1, 1), (R1, -.0020, 1, .05), (R1, -.018, 1, 0)], M, z=s.zo)
        else: turnings([(R1 - .0008, 0, 0, 1), (R1 + .0004, 0, 0, 1), (R1 + .0006, -.006, 1, 0)], M, z=s.zo)
        outer = ring(R1 - (.0022 if st.multi else .0008), M); dish, dr, bore = (.008, .0415, .0285) if st.lock else (.0045, .036, .0305); mb = 96
        turnings([(dr + .0014, 0, 0, 1), (dr + .0011, -.0001, -.1, 1), (dr + .0002, -.0011, -1, 1), (dr, -.0015, -1, .05), (dr, -dish + .0004, -1, 0), (dr - .0004, -dish, 0, 1), (bore + .0012, -dish, 0, 1), (bore, -dish - .0012, -1, .3), (bore, -dish - .02, -1, 0)], mb, z=hubz); center = ring(dr + .0014, mb)
        if not st.lock:
            for k in range(5): a = np.pi / 5 + 2 * np.pi * k / 5; cx, cy = .056 * np.sin(a), .056 * np.cos(a); q = .0128; turnings([(q + .0012, 0, 0, 1), (q + .0009, -.0001, -.1, 1), (q + .0001, -.0009, -1, 1), (q, -.0013, -1, .05), (q, -.0150, -1, 0), (q - .0006, -.0164, -.5, 1), (.0095, -.0170, 0, 1), (.0080, -.0190, -1, 1), (.0080, -.03, -1, 0)], 36, cx, cy, hubz); holes.append(ring(q + .0012, 36, cx, cy))
        pts, edges = [], []
        def add(P): b = len(pts); pts.extend(Vector((float(x) * 1000, float(y) * 1000)) for x, y in P[:, :2]); edges.extend((b + i, b + (i + 1) % len(P)) for i in range(len(P)))
        add(outer); add(center); [add(h) for h in holes]; [add(p) for p in inner]; nb = len(pts); known = np.array([(p.x, p.y) for p in pts]) / 1000
        from scipy.spatial import cKDTree; tree = cKDTree(known); fill = []
        for r in np.arange(dr + .004, R1 - .002, .0048): m = max(24, int(2 * np.pi * r / .0052)); fill.append(ring(r, m))
        fill = np.vstack(fill); dd = s.d(*fill.T); keep = (dd < -.0008 - st.edge) & (tree.query(fill)[0] > .0022); keep &= np.all([np.hypot(fill[:, 0] - h[:, 0].mean(), fill[:, 1] - h[:, 1].mean()) > .0155 for h in holes], axis=0) if holes else True; pts.extend(Vector((float(x) * 1000, float(y) * 1000)) for x, y in fill[keep])
        vs, _, fs, orig, _, _ = delaunay_2d_cdt(pts, edges, [], 0, 1e-5); Q = np.array([(v.x, v.y) for v in vs]) / 1000; T = np.array([f for f in fs if len(f) == 3]); c = Q[T].mean(1); rr = np.hypot(*c.T); inside = (rr < R1) & (rr > dr + .0013)
        for h in holes: inside &= np.hypot(c[:, 0] - h[:, 0].mean(), c[:, 1] - h[:, 1].mean()) > .0139
        from matplotlib.path import Path
        for p in inner: near = np.hypot(*(c - p[:, :2].mean(0)).T) < .13; idx = np.flatnonzero(inside & near); inside[idx] &= ~Path(p[:, :2]).contains_points(c[idx])
        T = T[inside]; rq = np.hypot(*Q.T); z = s.z(rq); nn = s.zn(Q); 
        if st.groove or st.crown:
            D = np.vstack([p for p in inner]); kd = cKDTree(D[:, :2]); dist, near = kd.query(Q); lift = D[near, 2] - s.z(np.hypot(*D[near, :2].T)); sp = sm(st.hub + .010, st.hub + .030, rq) * (1 - sm((.2050 if st.multi else st.ring) - .030, (.2050 if st.multi else st.ring) - .012, rq)); z = z + np.where(dist < 1e-6, lift, -(st.groove or -st.crown) * sp)
        b = n; V.append(np.c_[Q, z]); N.append(nn); F.append(T + b); P, I, Nn = np.vstack(V), np.vstack(F), np.vstack(N); u = np.c_[np.arctan2(P[:, 0], P[:, 1]) / 2 / np.pi, np.hypot(P[:, 0], P[:, 1]) * 4]; return P, I, Nn, u
