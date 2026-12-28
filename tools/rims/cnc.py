# Rims built the way a machine cuts them: the exact outline of every window, followed inwards and downwards by clean rows of faces for each bevel, wall and pocket; every step, pocket and ring on the front is laid along its own true line. No carving, no simplifying, so edges run true and light flows along them.
# Every point stands a fixed height over the face surface z(r) at its OWN radius. That is what makes another concavity exact: only z(r) changes.
from catalog import *
import bpy; from mathutils.geometry import delaunay_2d_cdt; from mathutils import Vector
from skimage.measure import find_contours
from scipy.ndimage import gaussian_filter1d, map_coordinates, minimum_filter1d
from scipy.spatial import cKDTree; from scipy.interpolate import CubicSpline
from matplotlib.path import Path
STEP = .00027  # the sides of the spokes never get deeper by more than this from one point to the next
HALF, NG = .25, 1300; GRID = np.linspace(-HALF, HALF, NG)
def resample(P, corner=.0008, straight=.0100, bend=3e-5, fine=1., must=None):  # points close together where the line bends, so that no chord leaves the true curve by more than `bend`; `must`: places along it that have to get a point
    d = np.linalg.norm(np.roll(P, -1, 0) - P, axis=1); N = np.roll(P, -2, 0) - np.roll(P, 2, 0); T = np.arctan2(N[:, 1], N[:, 0]); k = np.abs(np.angle(np.exp(1j * (np.roll(T, -3) - np.roll(T, 3))))) / np.maximum(d * 6, 1e-6); k = gaussian_filter1d(k, 4, mode='wrap'); step = np.clip(np.sqrt(8 * bend / np.maximum(k, 1)), corner, straight) * fine; step = gaussian_filter1d(step, 6, mode='wrap'); w = np.r_[0, np.cumsum(d / step)]; m = max(16, int(round(w[-1]))); q = np.linspace(0, w[-1], m, endpoint=False)
    if must is not None and len(must): f = np.interp(must, np.arange(len(P) + 1), w); q = q[np.min(np.abs((q[:, None] - f[None] + w[-1] / 2) % w[-1] - w[-1] / 2), 1) > .45]; q = np.sort(np.r_[q, f])
    q = np.interp(q, w, np.arange(len(P) + 1)); i = np.arange(len(P) + 1); return np.stack([np.interp(q, i, np.r_[P[:, c], P[0, c]]) for c in (0, 1)], 1)
def newton(f, P, level=0., n=3, e=8e-5):
    for _ in range(n): x, y = P[:, 0], P[:, 1]; g = np.stack([f(x + e, y) - f(x - e, y), f(x, y + e) - f(x, y - e)], 1) / (2 * e); q = (g * g).sum(1); s = (f(x, y) - level) / np.maximum(q, .04); P = P - g * np.clip(s, -.0006, .0006)[:, None]
    return P
class Region:  # an area with exact outlines: how far a point is from them
    def __init__(s, curves): c = [dense(k) for k in curves]; s.A = np.vstack(c); s.near = [np.vstack([np.roll(k, w, 0) for k in c]) for w in (-1, 1)]; s.tree = cKDTree(s.A)
    def __call__(s, x, y):
        p = np.stack([np.ravel(x), np.ravel(y)], 1); t, i = s.tree.query(p, distance_upper_bound=.034); best = np.full(len(p), .034); ok = np.flatnonzero(np.isfinite(t)); p, i = p[ok], i[ok]; a = s.A[i]; near = np.full(len(p), 9.)  # nothing needs to know more than 34 mm
        for E in s.near: v = E[i] - a; t = np.clip(((p - a) * v).sum(1) / np.maximum((v * v).sum(1), 1e-16), 0, 1); near = np.minimum(near, np.linalg.norm(p - a - v * t[:, None], axis=1))
        best[ok] = near; return best.reshape(np.shape(x))
def dense(P, true=1.5e-7):  # the same line in many small steps, smallest where it bends most
    d = np.linalg.norm(np.roll(P, -1, 0) - P, axis=1); P = P[d > 1e-8]; C = np.vstack([P, P[:1]]); w = np.r_[0, np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))]; f = CubicSpline(w, C, bc_type='periodic'); u = np.linspace(0, w[-1], max(24, int(w[-1] / .00015)), endpoint=False); a, b = f(u, 1), f(u, 2); k = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) / np.maximum((a * a).sum(1), 1e-9) ** 1.5; k = gaussian_filter1d(k, 2, mode='wrap'); s = np.clip(np.sqrt(8 * true / np.maximum(k, .1)), .00006, .0007); q = np.r_[0, np.cumsum(.00015 / s)]; m = max(24, int(q[-1])); return f(np.interp(np.linspace(0, q[-1], m, endpoint=False), q, np.r_[u, w[-1]]))
def ring(r, m, cx=0, cy=0): a = np.linspace(0, 2 * np.pi, m, endpoint=False); return np.c_[cx + r * np.sin(a), cy + r * np.cos(a)]
# One-line alphabet for the engraver: strokes on a grid 4 wide and 6 high.
arc = lambda cx, cy, rx, ry, a, b, n=9: [(cx + rx * np.cos(np.radians(t)), cy + ry * np.sin(np.radians(t))) for t in np.linspace(a, b, n)]
ABC = {'S': [arc(2, 4.45, 1.7, 1.55, 25, 270, 12) + arc(2, 1.45, 1.8, 1.45, 90, -155, 12)], 'L': [[(.4, 6), (.4, 0), (3.6, 0)]], 'I': [[(2, 0), (2, 6)]], 'P': [[(.4, 0), (.4, 6), (2.2, 6)] + arc(2.2, 4.4, 1.6, 1.6, 90, -90) + [(.4, 2.8)]], 'T': [[(0, 6), (4, 6)], [(2, 6), (2, 0)]], 'R': [[(.4, 0), (.4, 6), (2.2, 6)] + arc(2.2, 4.4, 1.6, 1.6, 90, -90) + [(.4, 2.8)], [(2.1, 2.8), (3.8, 0)]], 'E': [[(3.6, 6), (.4, 6), (.4, 0), (3.6, 0)], [(.4, 3.1), (3.1, 3.1)]], 'A': [[(0, 0), (2, 6), (4, 0)], [(.7, 2), (3.3, 2)]], 'M': [[(0, 0), (.2, 6), (2.2, 1.6), (4.2, 6), (4.4, 0)]], 'F': [[(.4, 0), (.4, 6), (3.6, 6)], [(.4, 3.1), (3.1, 3.1)]], 'O': [arc(2, 3, 1.9, 3, 0, 360, 22)], 'G': [arc(2, 3, 1.9, 3, 45, 335, 18) + [(3.8, 2.8), (2.3, 2.8)]], 'D': [[(.4, 0), (.4, 6), (1.6, 6)] + arc(1.6, 3, 2.2, 3, 90, -90, 13) + [(.4, 0)]]}
WIDE = {'I': 2.2, 'M': 4.6}
def lettering(text, size):  # strokes of a line of text in its own plane, middle at 0,0; metres
    k = size / 6; x = 0; out = []
    for c in text:
        w = WIDE.get(c, 4.); 
        if c == ' ': x += 3.2; continue
        out += [np.array([((px if c != 'I' else px - .9) + x, py - 3) for px, py in st]) for st in ABC[c]]; x += w + 1.7
    return [np.c_[(s[:, 0] - (x - 1.7) / 2) * k, s[:, 1] * k] for s in out]
def cut(name, depth=None, most=52000):  # a style at a depth, with as many faces as are allowed
    fine = 1.
    c = Cut(S[name], 0., S[name].depth[0] if depth is None else depth); c.measure()
    for _ in range(10):
        c.fine = fine; out = c.build()
        if len(out[1]) <= most: break
        if len(out[1]) > most * 1.4 and not c.lean: c.lean = True; continue  # too much of it: simpler walls first, coarser lines after that
        fine *= min(1.6, max(1.03, (len(out[1]) / most) ** 1.12))
    c.info['fine'] = round(fine, 2); return c, out
class Cut:
    def __init__(s, st, zo, depth, fine=1.): s.st, s.zo, s.depth, s.fine, s.lean = st, zo, depth, fine, False; s.soft = s.softened()
    def drawn(s, x, y): r = np.maximum(np.hypot(x, y), 1e-6); return s.pierced(s.st.flat(x, y, r, np.arctan2(x, y)), x, y)   # the windows as they are drawn, corners and all
    def pierced(s, d, x, y): v = s.st.valve; return d if v is None else np.maximum(d, v[2] - np.hypot(x - v[0] * np.sin(np.radians(v[1])), y - v[0] * np.cos(np.radians(v[1]))))   # a closed face needs a hole for the valve
    def rounded(s, d, D, q, side, X, Y):  # corners as a round tool leaves them: of the windows (side 1), or of the metal between them (side -1), which the bevel has to get round
        raw = s.lines(D, 0, d, straight=0, least=30); far = Region(raw); inner = lambda x, y: side * np.sign(d(x, y)) * far(x, y); k = side * D > -.001; H = np.full(D.shape, -.002); H[k] = np.sign(side * D[k]) * far(X[k], Y[k]); core = Region(s.lines(H, q, inner, straight=0, least=8))
        def f(x, y):
            v = np.full(np.size(x), -9.); x_, y_ = np.ravel(x), np.ravel(y); k = np.flatnonzero(side * d(x_, y_) > 0); v[k] = far(x_[k], y_[k]); return (side * (q + core(x_, y_) * np.where(v > q, 1, -1))).reshape(np.shape(x))
        G = np.where(D > 0, .01, -.01); k = (np.abs(D) < .012) & (np.hypot(X, Y) < .249) & (np.hypot(X, Y) > .066); G[k] = f(X[k], Y[k]); return f, G
    def table(s, X, Y):  # one sector of the front view, looked up for all the others: only there to find the outlines, which are then drawn exactly
        A = 2 * np.pi / s.st.n; r = np.arange(.06, .2501, .0004); m = int(np.ceil(A * .25 / .0004 / 2)) * 2 + 1; a = np.linspace(-A / 2, A / 2, m); R, T = np.meshgrid(r, a, indexing='ij'); tab = s.st.flat((R * np.sin(T)).ravel(), (R * np.cos(T)).ravel(), R.ravel(), T.ravel()).reshape(R.shape)
        q = np.hypot(X, Y); h = (np.arctan2(X, Y) + A / 2) % A; D = map_coordinates(tab, [np.clip((q - .06) / .0004, 0, len(r) - 1), h / A * (m - 1)], order=1); D[(q < .066) | (q > .2485)] = -.01; return s.pierced(D, X, Y)
    def grad(s, P, e=1e-4): x, y = P[:, 0], P[:, 1]; g = np.stack([s.d(x + e, y) - s.d(x - e, y), s.d(x, y + e) - s.d(x, y - e)], 1); return g / np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-9)
    def zs(s, r): r0, r1 = s.st.span(); t = np.clip((r - r0) / (r1 - r0), 0, 1); return s.zo - s.depth * (1 - t) ** s.st.p
    def softened(s):  # the front turns sharply upwards where the spokes leave the hub. Their backs follow in a wide bend instead of a corner, so there they are a little thinner. The same at every depth, or the depth could not be changed afterwards
        st = s.st; r0, r1 = st.span(); r = np.arange(.03, .30, .0002); z = -np.mean(st.depth) * (1 - np.clip((r - r0) / (r1 - r0), 0, 1)) ** st.p; return r, np.maximum(gaussian_filter1d(z, .0095 / .0002, mode='nearest') - z, 0) * (1 - sm(r1 - .06, r1 - .03, r))
    def lines(s, F, level, fn, corner=.0008, straight=.0100, bend=3e-5, gx=GRID, gy=GRID, least=12, fine=None):  # where F, known on a grid, crosses a level; fn is the same thing exactly
        out = []
        for c in find_contours(F, level):
            if len(c) < least or np.linalg.norm(c[0] - c[-1]) > 1.5: continue
            P = np.stack([np.interp(c[:-1, 0], np.arange(len(gx)), gx), np.interp(c[:-1, 1], np.arange(len(gy)), gy)], 1); P = newton(fn, P, level)
            if np.sum(P[:, 0] * np.roll(P[:, 1], -1) - P[:, 1] * np.roll(P[:, 0], -1)) < 0: P = P[::-1]
            out.append(resample(P, corner, straight, bend, fine or s.fine) if straight else P)
        return out
    def height(s, x, y, text=True):  # what the front stands above z(r), apart from the bevels at the windows
        st = s.st; r = np.hypot(x, y); h = np.zeros(np.shape(x))
        if st.steps: h = h + st.steps(r)
        if st.relief: h = h + st.relief(x, y, r)
        if st.edges: h = h + st.edges(s.win(x, y), r)
        for p, pd in s.pockets: h = h + p.prof(pd(x, y))
        if text and s.strokes: h = h + s.engraved(x, y)
        return h
    def front(s, x, y): return s.zs(np.hypot(x, y)) + s.height(x, y)
    def light(s, Q, e=4e-5): x, y = Q[:, 0], Q[:, 1]; n = np.stack([(s.front(x - e, y) - s.front(x + e, y)) / (2 * e), (s.front(x, y - e) - s.front(x, y + e)) / (2 * e), np.ones(len(x))], 1); return n / np.linalg.norm(n, axis=1, keepdims=True)
    def room(s, P, G):  # how far in from the outline the middle of the bar lies
        at = np.zeros(len(P)); go = np.ones(len(P), bool)
        for l in np.arange(.0008, .0200, .0003): v = s.win(*(P - G * l).T); go &= v > l * .93; at[go] = l
        return np.maximum(at, .0008)
    def hollow(s, P):  # how deep the side of the spoke is milled out at every point of a finely drawn outline: comes in and goes out over some 40 mm, so that no end of it is ever seen as a step. Gives the depth and how fast it changes along the line
        st = s.st; ease = lambda a, b, x: (lambda t: t * t * t * (t * (t * 6 - 15) + 10))(np.clip((x - a) / (b - a), 0, 1)); r = np.hypot(*P.T); rin = st.rin; m = np.minimum(st.mill * ease(st.hub + .001, st.hub + .041, r) * (1 - ease(rin - .046, rin - .003, r)), s.room(P, s.grad(P)) * .45)
        d = np.linalg.norm(np.roll(P, -1, 0) - P, axis=1); w = np.r_[0, np.cumsum(d)]; n = max(24, int(w[-1] / .0004)); u = np.linspace(0, w[-1], n, endpoint=False); h = w[-1] / n; q = np.interp(u, w, np.r_[m, m[0]]); k = lambda mm: min(mm / h, n / 8); q = gaussian_filter1d(gaussian_filter1d(minimum_filter1d(q, int(k(.009)) | 1, mode='wrap'), k(.0030), mode='wrap'), k(.0014), mode='wrap')
        g = (np.roll(q, -1) - np.roll(q, 1)) / (2 * h); return np.interp(w[:-1], u, q, period=w[-1]), np.interp(w[:-1], u, g, period=w[-1])
    def engraved(s, x, y, w=None, dep=.00016):
        w = w or s.tw; d = np.full(np.size(x), 9.); p = np.stack([np.ravel(x), np.ravel(y)], 1); lo, hi = s.tbox; k = np.flatnonzero((p > lo).all(1) & (p < hi).all(1))
        if len(k): q = p[k]; t = s.ttree.query(q)[0]; d[k] = t
        return (-dep * (1 - np.clip((d - w * .25) / (w * .75), 0, 1))).reshape(np.shape(x))
    def letters(s):  # where the maker's name goes: round the hub, or along a spoke
        st = s.st; s.strokes = []
        if not st.text: return
        kind, *o = st.text
        if kind == 'hub': r, size, a0 = o; T = lettering('SLIPSTREAM FORGED', size); s.strokes = [np.stack([(r + t[:, 1]) * np.sin(a0 + t[:, 0] / r), (r + t[:, 1]) * np.cos(a0 + t[:, 0] / r)], 1) for t in T]
        else:  # middle of the line (radius, degrees), direction in degrees from straight outwards
            r, a, turn, size = o; cx, cy = pol(r, a); b = np.radians(a + turn); u, v = np.array([np.sin(b), np.cos(b)]), np.array([-np.cos(b), np.sin(b)]); s.strokes = [np.array([cx, cy]) + t[:, :1] * u + t[:, 1:] * v for t in lettering('SLIPSTREAM FORGED', size)]
        s.tw = max(.00026, size * .098); pts = []
        for t in s.strokes:
            for a, b in zip(t[:-1], t[1:]): m = max(2, int(np.linalg.norm(b - a) / .00003)); pts.append(a + (b - a) * np.linspace(0, 1, m)[:, None])
        pts = np.vstack(pts); s.ttree = cKDTree(pts); s.tbox = pts.min(0) - .002, pts.max(0) + .002
    def cutlines(s, add):  # outlines of the letters
        f = lambda x, y: s.ttree.query(np.stack([np.ravel(x), np.ravel(y)], 1))[0].reshape(np.shape(x)); done = []
        for t in s.strokes:  # strokes that touch are cut as one letter
            for g in done:
                if min(np.linalg.norm(g[:, None] - t[None], axis=2).min(), 1) < s.tw * 3: g_ = np.vstack([g, t]); done = [g_ if q is g else q for q in done]; break
            else: done.append(t)
        for g in done:
            lo, hi = g.min(0) - .0012, g.max(0) + .0012; gx, gy = np.arange(lo[0], hi[0], .00007), np.arange(lo[1], hi[1], .00007); F = f(*np.meshgrid(gx, gy, indexing='ij'))
            for lv in (s.tw, s.tw * .25): [add(p) for p in s.lines(F, lv, f, corner=.00026, straight=.0016, bend=8e-6, fine=1., gx=gx, gy=gy) if len(p) > 5]
    def measure(s):  # the outlines, and how far every place on the front is from the nearest window
        st = s.st; X, Y = np.meshgrid(GRID, GRID, indexing='ij'); RR = np.hypot(X, Y); D = s.table(X, Y); s.pockets, s.strokes = [], []; s.d, D = s.rounded(s.drawn, D, st.edge + .0007, -1, X, Y); s.d, D = s.rounded(s.d, D, st.tool, 1, X, Y)
        raw = s.raw = s.lines(D, 0, s.d, straight=0); s.win = Region(raw) if raw else (lambda x, y: np.full(np.shape(x), .034)); M = (D < 0) & (RR < .249); L = np.full(D.shape, -.002); L[M] = s.win(X[M], Y[M]); band = ~M & (D < .001); L[band] = -s.win(X[band], Y[band]); grids = s.grids = []; s.L, s.RR = L, RR
        for p in st.pockets:  # areas cut into the front; their corners are as round as the tool
            area = lambda x, y, p=p: p.area(x, y, np.hypot(x, y), s.win(x, y)); G = np.full(D.shape, -.01); k = (RR < .249) & (RR > .034) if p.over else L > .0004; G[k] = area(X[k], Y[k]); K = s.lines(G, p.q, area, straight=0, least=14)
            if not K: continue
            reg = Region(K); pd = lambda x, y, p=p, reg=reg, area=area: p.q + reg(x, y) * np.where(area(x, y) > p.q, 1, -1); S = np.full(D.shape, -.002); k = G > -.0012; S[k] = pd(X[k], Y[k]); s.pockets.append((p, pd)); grids.append(S)
        s.letters()
    def build(s):
        st = s.st; V, N, F = [], [], []; n = 0; s.jump = 0.; multi = st.multi; R1 = .2235 if multi else .2456; Rg = .2210 if multi else .2450; e, c = st.edge, min(.00045, st.edge * .3); li = e + .0002; hubz = s.zo - s.depth; up = np.array([0, 0, 1.])
        def rows(rs):  # rings of points of equal length, each with its light: quads between them
            nonlocal n; m = len(rs[0][0]); base = n
            for p, q in rs: V.append(p); N.append(q / np.maximum(np.linalg.norm(q, axis=1, keepdims=True), 1e-12)); n += m
            i = np.arange(m); j = (i + 1) % m; f = np.vstack([q for k in range(len(rs) - 1) for a in (base + k * m,) for b in (a + m,) for q in (np.c_[a + i, a + j, b + j], np.c_[a + i, b + j, b + i])]); p, q = np.vstack([v[0] for v in rs]), np.vstack([v[1] for v in rs]); g = f - base; out = np.einsum('ij,ij->i', np.cross(p[g[:, 1]] - p[g[:, 0]], p[g[:, 2]] - p[g[:, 0]]), q[g].sum(1)).sum(); F.append(f if out > 0 else f[:, ::-1])  # the whole strip faces the way its light says
        def turnings(prof, m, cx=0, cy=0, z=0):  # (radius, height, light outwards, light upwards)
            a = np.linspace(0, 2 * np.pi, m, endpoint=False); rows([(np.c_[cx + r * np.sin(a), cy + r * np.cos(a), np.full(m, z + zz)], np.c_[nr * np.sin(a), nr * np.cos(a), np.full(m, float(nz))]) for r, zz, nr, nz in prof])
        raw, L, RR, grids = s.raw, s.L, s.RR, s.grids; r0, r1 = st.span(); rings = sorted([r0 - .0001, r0 + .0003] + ([r1 - .0003, r1 + .0002] if st.p < 1.3 else []) + ([q for q in st.steps.rows if .0372 < q < Rg - .0004] if st.steps else []) + list(st.rings)); inner = []
        for P in raw:
            G = s.grad(P); ri = np.hypot(*(P - G * li).T); rn = np.roll(ri, -1); must = np.concatenate([(lambda k: k + (q - ri[k]) / (rn[k] - ri[k]))(np.flatnonzero((ri - q) * (rn - q) < 0)) for q in rings + [.10, .15, .20]])  # the last three so that how deep a spoke is can be read off its points
            deep, fall = s.hollow(P) if st.mill else (np.zeros(len(P)),) * 2
            if st.mill: c_ = np.r_[0, np.cumsum(np.abs(np.diff(np.r_[deep, deep[0]])))]; must = np.r_[must, np.interp(np.arange(0, c_[-1] / STEP) * STEP, c_ + np.arange(len(c_)) * 1e-12, np.arange(len(c_)))]  # wherever it has got a little deeper there is a point
            near = cKDTree(P)
            P = newton(s.d, resample(P, fine=s.fine, must=must), n=2); G = s.grad(P); m = len(P); G3 = np.c_[G, np.zeros(m)]; R = []; t_, i_ = near.query(P, k=2); t_ = np.maximum(t_, 1e-9); t_ = (1 / t_) / (1 / t_).sum(1, keepdims=True); ml, fall = (deep[i_] * t_).sum(1), (fall[i_] * t_).sum(1); s.jump = max(s.jump, float(np.abs(np.roll(ml, -1) - ml).max())); T3 = np.roll(P, -1, 0) - np.roll(P, 1, 0); T3 = np.c_[T3 / np.maximum(np.linalg.norm(T3, axis=1, keepdims=True), 1e-12), np.zeros(m)] * fall[:, None]
            at = lambda l: P - G * (np.asarray(l).reshape(-1, 1) if np.ndim(l) else l); hw = s.height(*at(li).T); zw = lambda l: s.zs(np.hypot(*at(l).T)) + hw; put = lambda l, z, nrm: R.append((np.c_[at(l), z], nrm)); fn = s.light(at(li)); fz = fn / fn[:, 2:]; bev = fz + G3
            put(li, zw(li), fn); inner.append(at(li)); put(e - c, zw(e - c) - c, bev); put(c, zw(c) - e + c, bev); put(0, zw(0) - e - c, G3 + fz * .12)
            r = np.hypot(*P.T); th = st.thick[0] + (st.thick[1] - st.thick[0]) * sm(.06, .2, r) - np.interp(r, *s.soft);
            if st.mill:  # the sides of the spokes hollowed out to an I, with rounded corners
                a = max(e + c + .0016, .0052); b = th - .0060; k = (1.5 * ml / (ml + .0010))[:, None]; j = np.clip(ml * .64, np.minimum(ml, .0016), .0032)
                for u, z, nz in ((0, a, .1), (.10, a + j * .3, -.9), (.62, a + j * .9, -.9), (1., a + j * 1.9, 0), (1., b - j * 1.9, 0), (.62, b - j * .9, .9), (.10, b - j * .3, .9), (0, b, -.1)) if not s.lean else ((0, a, -.3), (1., a + j * 1.4, -.45), (1., a + j * 2.2, 0), (1., b - j * 2.2, 0), (1., b - j * 1.4, .45), (0, b, .3)): put(ml * u, zw(ml * u) - z, G3 + T3 * u + up * nz * k)
            put(0, zw(0) - th + .0016, G3 - up * .35); put(.0014, zw(.0014) - th, G3 - up); rows(R)
        edge = s.zs(np.array([Rg, Rg - 1e-5])) + (s.st.steps(np.array([Rg, Rg - 1e-5])) if st.steps else 0) - s.zo; ho, sl = edge[0], (edge[0] - edge[1]) / 1e-5
        if multi: turnings([(Rg, ho, -sl, 1), (Rg + .0004, ho - .0001, .1, 1), (R1 - .0005, ho - .0018, 1, 1), (R1, ho - .0026, 1, .05), (R1, -.018, 1, 0)], 200, z=s.zo)
        else: turnings([(Rg, ho, -sl, 1), (R1, ho + (R1 - Rg) * sl, -sl, 1)], 200, z=s.zo); turnings([(R1, ho + (R1 - Rg) * sl, 1, 0), (R1, ho - .010, 1, 0)], 200, z=s.zo)
        dish, dr, bore = (.008, .0415, .0285) if st.lock else (.0055, .0350, .0300); mb = 96
        if st.lock: turnings([(dr + .0014, 0, 0, 1), (dr + .0010, -.0001, -.2, 1), (dr + .0002, -.0011, -1, 1), (dr, -.0015, -1, .05), (dr, -dish + .0004, -1, 0), (dr - .0004, -dish, 0, 1), (bore + .0012, -dish, 0, 1), (bore, -dish - .0012, -1, .3), (bore, -dish - .02, -1, 0)], mb, z=hubz)
        else: turnings([(dr + .0014, 0, 0, 1), (dr + .0010, -.0001, -.2, 1), (dr + .0002, -.0011, -1, 1), (dr, -.0015, -1, .05), (dr, -.0036, -1, .05), (dr - .0004, -.0040, 0, 1), (dr - .0024, -.0040, 0, 1), (dr - .0028, -.0044, -1, .5), (dr - .0028, -.0060, -1, 0)], mb, z=hubz); turnings([(dr - .0028, -.0060, 0, 1), (bore, -.0062, 0, 1)], mb, z=hubz); turnings([(bore, -.0062, -1, 0), (bore, -.03, -1, 0)], mb, z=hubz)
        wells = []
        for k in range(0 if st.lock else 5): a = np.pi / 5 + 2 * np.pi * k / 5; cx, cy = .056 * np.sin(a), .056 * np.cos(a); q = .0128; turnings([(q + .0012, 0, 0, 1), (q + .0009, -.0001, -.2, 1), (q + .0001, -.0009, -1, 1), (q, -.0013, -1, .05), (q, -.0150, -1, 0), (q - .0006, -.0164, -.5, 1), (.0095, -.0170, 0, 1), (.0080, -.0190, -1, 1), (.0080, -.03, -1, 0)], 36, cx, cy, hubz); wells.append((cx, cy, ring(q + .0012, 36, cx, cy)))
        # The front itself: one net over everything between the outlines, with every line of it held.
        pts, edges = [], []
        def add(P, shut=True): b = len(pts); m = len(P); pts.extend(map(tuple, P[:, :2])); edges.extend((b + i, b + (i + 1) % m) for i in range(m if shut else m - 1))
        add(ring(Rg, 200)); add(ring(dr + .0014, mb)); [add(w[2]) for w in wells]; [add(p) for p in inner]; nb = len(pts); known = np.array(pts); B = np.vstack(inner) if inner else np.empty((0, 2)); Br = np.hypot(*B.T)
        for q in rings:  # a ring may be cut by windows; its ends then sit on points of their outlines
            m = 192 if q > .13 else 128; P = ring(q, m); ok = (s.d(*P.T) < 0) & (s.win(*P.T) > li + .0010); own = B[np.abs(Br - q) < 2e-5]
            for w in wells: ok &= np.hypot(P[:, 0] - w[0], P[:, 1] - w[1]) > .0148
            if ok.all(): add(P); continue
            if not ok.any(): continue
            P = np.roll(P, -np.flatnonzero(~ok)[0], 0); ok = np.roll(ok, -np.flatnonzero(~ok)[0])
            for a in np.split(np.arange(m), np.flatnonzero(np.diff(ok)) + 1):
                if not ok[a[0]]: continue
                ends = [];
                for o in (a[0], a[-1]): t = np.linalg.norm(own - P[o], axis=1) if len(own) else np.array([9.]); ends.append(own[t.argmin()][None] if t.min() < .009 else np.empty((0, 2)))
                add(np.vstack([ends[0], P[a], ends[1]]), False)
        if st.edges:
            C = np.where(L > li, st.edges.along(L, RR), -.002)
            for lv in st.edges.prof.rows:
                for p in s.lines(C, lv, lambda x, y: st.edges.along(s.win(x, y), np.hypot(x, y)), bend=1.4e-5, fine=s.fine ** .8) if lv > li + .0003 else []:  # only as far as there is a shoulder: not over the bolts, nor over the rim
                    q = np.hypot(*p.T); ok = (q > st.edges.fade[0]) & (q < Rg - .0012)
                    if ok.all(): add(p); continue
                    if ok.any(): k = np.flatnonzero(~ok)[0]; p, ok = np.roll(p, -k, 0), np.roll(ok, -k); [add(p[a], False) for a in np.split(np.arange(len(p)), np.flatnonzero(np.diff(ok)) + 1) if ok[a[0]] and len(a) > 1]
        for (p, pd), S in zip(s.pockets, grids):
            for K in s.lines(S, 0, pd, corner=.0008, bend=2e-5, fine=s.fine ** .35):  # its rim, and from that inwards row by row, point under point
                if len(K) < 8: continue
                e_ = 6e-5; x, y = K.T; g = np.stack([pd(x + e_, y) - pd(x - e_, y), pd(x, y + e_) - pd(x, y - e_)], 1); g /= np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-9); [add(K + g * lv) for lv in p.prof.rows]
        if s.strokes: s.cutlines(add)
        tree = cKDTree(np.array(pts)); step = st.grain * s.fine; fill = np.vstack([ring(r, max(24, int(2 * np.pi * r / step / 1.08))) for r in np.arange(dr + .004, Rg - .002, step)]); keep = (s.d(*fill.T) < 0) & (s.win(*fill.T) > li + .001) & (tree.query(fill)[0] > step * .48)
        for w in wells: keep &= np.hypot(fill[:, 0] - w[0], fill[:, 1] - w[1]) > .0155
        pts.extend(map(tuple, fill[keep])); vs, _, fs, _, _, _ = delaunay_2d_cdt([Vector((float(x) * 1000, float(y) * 1000)) for x, y in pts], edges, [], 0, 1e-4); Q = np.array([(v.x, v.y) for v in vs]) / 1000; T = np.array([f for f in fs if len(f) == 3]); cc = Q[T].mean(1); rr = np.hypot(*cc.T); inside = (rr < Rg - 1e-5) & (rr > dr + .00141)
        a, b_, c_ = Q[T[:, 0]], Q[T[:, 1]], Q[T[:, 2]]; inside &= ~((np.abs(np.hypot(*a.T) - Rg) < 1e-7) & (np.abs(np.hypot(*b_.T) - Rg) < 1e-7) & (np.abs(np.hypot(*c_.T) - Rg) < 1e-7))
        for w in wells: inside &= ~Path(w[2]).contains_points(cc)
        for w in inner: k = np.flatnonzero(inside & (cc[:, 0] > w[:, 0].min()) & (cc[:, 0] < w[:, 0].max()) & (cc[:, 1] > w[:, 1].min()) & (cc[:, 1] < w[:, 1].max())); inside[k] &= ~Path(w).contains_points(cc[k])
        T = T[inside]; t, k = cKDTree(known).query(Q); Q[t < 2e-6] = known[k[t < 2e-6]]; a = Q[T]; cr = (a[:, 1, 0] - a[:, 0, 0]) * (a[:, 2, 1] - a[:, 0, 1]) - (a[:, 1, 1] - a[:, 0, 1]) * (a[:, 2, 0] - a[:, 0, 0]); k = np.abs(cr) > 1e-12; T, cr = T[k], cr[k]; T[cr < 0] = T[cr < 0][:, ::-1]; use, inv = np.unique(T, return_inverse=True); Q, T = Q[use], inv.reshape(-1, 3)
        z, nv = s.front(*Q.T), s.light(Q); rq = np.hypot(*Q.T); z[np.abs(rq - Rg) < 1e-7] = s.zo + ho; z[np.abs(rq - dr - .0014) < 1e-7] = hubz  # where the net meets turned parts it has exactly their height
        for w in wells: z[np.abs(np.hypot(Q[:, 0] - w[0], Q[:, 1] - w[1]) - .0140) < 1e-7] = hubz
        C = T.ravel(); a = Q[T]; pull = (a + .06 * (a.mean(1, keepdims=True) - a)).reshape(-1, 2); cn = s.light(pull); off = np.einsum('ij,ij->i', cn, nv[C]) < np.cos(np.radians(14))  # at a sharp ridge each side keeps its own light
        P2 = np.vstack([np.c_[Q, z], np.c_[Q, z][C[off]]]); N2 = np.vstack([nv, cn[off]]); C = C.copy(); C[off] = len(Q) + np.arange(off.sum()); V.append(P2); N.append(N2); F.append(C.reshape(-1, 3) + n); P, I, Nn = np.vstack(V), np.vstack(F), np.vstack(N); s.info = dict(windows=len(raw), pockets=len(s.pockets), jump=round(s.jump * 1000, 3), split=int(off.sum())); return P, I, Nn, np.c_[np.arctan2(P[:, 0], P[:, 1]) / 2 / np.pi, np.hypot(P[:, 0], P[:, 1]) * 4]
