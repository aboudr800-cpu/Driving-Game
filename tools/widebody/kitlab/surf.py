"""Surfaces for body panels. A panel is cut out of a smooth master surface, as in a real CAD job: the master is a net of sections drawn with curvature-continuous
corners, cutting lines are drawn on it, and only then is it turned into triangles. Every normal comes from the master and not from the triangles, so reflections run
true however few triangles there are. Panels have a rolled edge, a visible thickness, and a back where one can see it."""
import numpy as np
from scipy.interpolate import RectBivariateSpline, CubicSpline, PchipInterpolator
from scipy.ndimage import gaussian_filter1d

FINE = 1 # 2: twice as many points each way, for the version that goes to Unreal (kit.py sets it)
thick_ = lambda v: np.asarray(v, float) if FINE == 1 or len(v) < 3 else np.interp(np.linspace(0, len(v) - 1, (len(v) - 1) * FINE + 1), np.arange(len(v)), np.asarray(v, float))
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def bend(A, C, B, n, k=.62):
    """A corner at C from A to B, drawn so that its curvature starts and ends at nought: a curve of the fifth degree with three points on each leg."""
    t = np.linspace(0, 1, n)[:, None, None] if np.ndim(A) > 1 else np.linspace(0, 1, n)[:, None]; q = [A, A + (C - A) * k * .5, A + (C - A) * (.5 + .5 * k) * 1.06, B + (C - B) * (.5 + .5 * k) * 1.06, B + (C - B) * k * .5, B]
    w = [1, 5, 10, 10, 5, 1]; return sum(w[i] * (1 - t) ** (5 - i) * t ** i * q[i] for i in range(6))


def section(K, cut, flat=6, round_=12, ease=2.2):
    """Sections through corner points K[k] (each an (m, 2 or 3) array: one row for every place along the panel) with a softened corner at every inner one.
    cut[k]: how far from corner k its bend starts, as a length for every row. The points lie close together in the bends, and the spacing changes gently,
    as a net that jumps from wide to narrow makes a surface ripple. The stretches between the bends are straight: a little fullness there, faded at both ends, turned every highlight into a wave. Returns an (m, n, dim) net."""
    fine, node, m = [], [0.], len(K[0]); q = 24; L = [np.linalg.norm(K[i + 1] - K[i], axis=1) for i in range(len(K) - 1)]; c = [np.zeros(m)] + [np.minimum(np.broadcast_to(np.asarray(cut[i], float), m), .47 * np.minimum(L[i], L[i + 1])) for i in range(len(K) - 2)] + [np.zeros(m)]
    end = K[0]
    for i in range(1, len(K)):
        d = unit(K[i] - K[i - 1]); a = K[i] - d * c[i][:, None]; ts = np.linspace(0, 1, q + 1); leg = np.stack([end + (a - end) * t for t in ts], 1)
        fine.append(leg if not fine else leg[:, 1:]); node += list(node[-1] + np.arange(1, flat + 1) * q / flat)
        if i < len(K) - 1:
            e = unit(K[i + 1] - K[i]); b = K[i] + e * c[i][:, None]; w = np.moveaxis(bend(a, K[i], b, q + 1), 0, 1); fine.append(w[:, 1:]); node += list(node[-1] + np.arange(1, round_ + 1) * q / round_); end = b
    F = np.concatenate(fine, 1); arc = np.concatenate([np.zeros((m, 1)), np.cumsum(np.linalg.norm(np.diff(F, axis=1), axis=2), 1)], 1); at = np.array([np.interp(node, np.arange(F.shape[1]), r) for r in arc]); gap = np.diff(at, axis=1); g = np.exp(gaussian_filter1d(np.log(np.maximum(gap, 1e-5)), ease, axis=1, mode='nearest')); g *= arc[:, -1:] / g.sum(1, keepdims=True); at = np.concatenate([np.zeros((m, 1)), np.cumsum(g, 1)], 1); at[:, -1] = arc[:, -1]
    return np.stack([np.stack([CubicSpline(*_mono(r, f[:, k]))(t) for k in range(F.shape[2])], 1) for r, f, t in zip(arc, F, at)])


def _mono(s, v): ok = np.r_[True, np.diff(s) > 1e-9]; return s[ok], v[ok]


def smooth_poly(pts, R, step=.002, soft=.012, closed=False):
    """A line through straight stretches with round corners, then eased so that its curvature has no jumps. pts (k, 2 or 3), R: radius for every inner corner."""
    pts = np.asarray(pts, float); out = [pts[:1]]
    for i in range(1, len(pts) - 1):
        a, c, b = pts[i - 1], pts[i], pts[i + 1]; u, v = unit(a - c), unit(b - c); half = np.arccos(np.clip(u @ v, -1, 1)) / 2; cut = min((R[i - 1] if np.ndim(R) else R) / np.tan(half), .49 * np.linalg.norm(a - c), .49 * np.linalg.norm(b - c)); out.append(bend(c + u * cut, c, c + v * cut, 24, .55))
    out.append(pts[-1:]); return resample(np.concatenate(out), step, soft)


def resample(q, step, soft=0):
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]; ok = np.r_[True, np.diff(d) > 1e-9]; q, d = q[ok], d[ok]; n = max(3, int(np.ceil(d[-1] / step)) + 1); s = np.linspace(0, d[-1], n); r = np.stack([np.interp(s, d, q[:, k]) for k in range(q.shape[1])], 1)
    if soft: # both ends keep their place and direction
        g = soft / (d[-1] / (n - 1)); w = int(4 * g) + 2; ext = np.concatenate([2 * r[0] - r[w:0:-1], r, 2 * r[-1] - r[-2:-w - 2:-1]]); r = gaussian_filter1d(ext, g, axis=0)[w:-w]
    return r


class Surf:
    """A master surface through a net of points P[u, v]; u and v count the net's lines."""
    def __init__(self, P, flip=False, uv=None):
        self.P = P = np.asarray(P, float); self.nu, self.nv = P.shape[:2]; self.flip = flip; i, j = np.arange(self.nu), np.arange(self.nv); self.s = [RectBivariateSpline(i, j, P[..., k], kx=min(3, self.nu - 1), ky=min(3, self.nv - 1), s=0) for k in range(3)]
        a = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=2).mean(1))]; b = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=1), axis=2).mean(0))]; self.uv = uv if callable(uv) else (lambda q: np.stack([np.interp(q[:, 0], i, a), np.interp(q[:, 1], j, b)], 1))
        if isinstance(uv, (int, np.integer)): # cloth laid on: threads run true across every section, measured from line `uv` of the net
            c = np.concatenate([np.zeros((self.nu, 1)), np.cumsum(np.linalg.norm(np.diff(P, axis=1), axis=2), 1)], 1); c -= c[:, uv:uv + 1]; d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P[:, uv], axis=0), axis=1))]; f = RectBivariateSpline(i, j, c, kx=1, ky=1, s=0); self.uv = lambda q: np.stack([np.interp(q[:, 0], i, d), f.ev(q[:, 0], q[:, 1])], 1)
    def at(self, q):
        q = np.atleast_2d(q); u, v = np.clip(q[:, 0], 0, self.nu - 1), np.clip(q[:, 1], 0, self.nv - 1); return np.stack([s.ev(u, v) for s in self.s], 1)
    def normal(self, q):
        q = np.atleast_2d(q); u, v = np.clip(q[:, 0], 0, self.nu - 1), np.clip(q[:, 1], 0, self.nv - 1); a = np.stack([s.ev(u, v, dx=1) for s in self.s], 1); b = np.stack([s.ev(u, v, dy=1) for s in self.s], 1); n = unit(np.cross(a, b)); return -n if self.flip else n
    def find(self, target, axes, start=None):
        """Where on the surface the given two coordinates are met: target (n, 2), axes e.g. (2, 1) for z and y."""
        i, j = np.meshgrid(np.linspace(0, self.nu - 1, self.nu * 2 - 1), np.linspace(0, self.nv - 1, self.nv * 2 - 1), indexing='ij'); q0 = np.stack([i.ravel(), j.ravel()], 1); from scipy.spatial import cKDTree
        if not hasattr(self, '_t'): self._t = {}
        if axes not in self._t: self._t[axes] = cKDTree(self.at(q0)[:, axes])
        q = q0[self._t[axes].query(target)[1]].copy()
        for _ in range(12):
            u, v = np.clip(q[:, 0], 0, self.nu - 1), np.clip(q[:, 1], 0, self.nv - 1); F = np.stack([self.s[k].ev(u, v) for k in axes], 1) - target; J = np.stack([np.stack([self.s[k].ev(u, v, dx=1), self.s[k].ev(u, v, dy=1)], 1) for k in axes], 1); det = J[:, 0, 0] * J[:, 1, 1] - J[:, 0, 1] * J[:, 1, 0]; det = np.where(abs(det) < 1e-12, 1e-12, det)
            du = (J[:, 1, 1] * F[:, 0] - J[:, 0, 1] * F[:, 1]) / det; dv = (J[:, 0, 0] * F[:, 1] - J[:, 1, 0] * F[:, 0]) / det; q = np.stack([np.clip(u - np.clip(du, -3, 3), 0, self.nu - 1), np.clip(v - np.clip(dv, -3, 3), 0, self.nv - 1)], 1)
        return q


class Mesh:
    """Collects triangles for each material."""
    def __init__(self): self.d = {}; self.count = {}; self.part = ''; self.across = 0; self.set = '' # `across`: which of the two cloth coordinates runs across the car: on the other side it counts on below nought, so that one cloth covers both halves. `set`: parts that belong to a choice (the wing, or the tail) are kept apart
    def add(self, mat, P, N, U, I):
        if len(I) == 0: return
        self.count[self.part] = self.count.get(self.part, 0) + len(I)
        e = self.d.setdefault((mat, self.set) if self.set else mat, dict(P=[], N=[], U=[], F=[], I=[], n=0, by=[])); P, N, U, I = np.asarray(P, float), np.asarray(N, float), np.asarray(U, float), np.asarray(I, int); g = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); bad = (g * N[I].mean(1)).sum(1) < 0; I = I.copy(); I[bad] = I[bad][:, [0, 2, 1]]; I = I[np.linalg.norm(g, axis=1) > 1e-12]
        e['P'].append(P); e['N'].append(N); e['U'].append(U); e['F'].append(U * np.where(np.arange(2) == self.across, -1, 1)); e['I'].append(I + e['n']); e['n'] += len(P); e['by'].append((self.part, len(I)))
    def bypart(self):
        """The triangles of every part on their own: {(part, material, choice): (points, triangles)}."""
        out = {}
        for k, e in self.d.items():
            P, n = np.concatenate(e['P']), 0; mat, choice = k if isinstance(k, tuple) else (k, '')
            for (part, _), I in zip(e['by'], e['I']): out.setdefault((part, mat, choice), []).append(I)
            for (part, m, c), I in list(out.items()):
                if (m, c) == (mat, choice) and isinstance(I, list): out[part, m, c] = (P, np.concatenate(I))
        return out
    def normals(self): return {k if isinstance(k, tuple) else (k, ''): unit(np.concatenate(e['N'])) for k, e in self.d.items()}
    def done(self):
        out = {}
        for k, e in self.d.items():
            P, N, U, F, I = (np.concatenate(e[x]) for x in 'PNUFI'); g = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); own = np.zeros_like(N); np.add.at(own, I, g[:, None]); bad = np.linalg.norm(N, axis=1) < .5; N[bad] = own[bad]; used, inv = np.unique(I, return_inverse=True); out[k] = dict(P=P[used], N=unit(N[used]), U=U[used], F=F[used], I=inv.reshape(-1, 3))
        return out


def inside(pt, loop):
    x, y = pt[:, 0], pt[:, 1]; a, b = loop, np.roll(loop, -1, 0); c = np.zeros(len(pt), bool)
    for (x1, y1), (x2, y2) in zip(a, b):
        if y1 != y2: c ^= ((y1 > y) != (y2 > y)) & (x < (x2 - x1) * (y - y1) / (y2 - y1) + x1)
    return c


def strip(m, mat, A, B, NA, NB, UA, UB, closed=True, off=None):
    n = len(A); i = np.arange(n if closed else n - 1); j = (i + 1) % n; k = slice(None) if off is None else ~(off[i] & off[j]); i, j = i[k], j[k]; m.add(mat, np.concatenate([A, B]), np.concatenate([NA, NB]), np.concatenate([UA, UB]), np.concatenate([np.stack([i, j, j + n], 1), np.stack([i, j + n, i + n], 1)]))


def panel(m, mat, S, loops, us, vs, edge=.0011, wall=.003, back=None, hem=.01, hemmat='dark', thick=.0025, world=.016, backs=None, cells=True, arc=.32):
    """Cuts a panel out of S and rounds its edges. loops: outer line, then holes, as (n, 2) in the net's own numbers; us, vs: the net lines that get points.
    wall: depth of the edge, a number or for every loop a function of (places on the surface) that gives (depth, direction or None, radius); back: material of the inside, if it can be seen."""
    import bpy; from mathutils.geometry import delaunay_2d_cdt # (bpy brings mathutils)
    us, vs = thick_(us), thick_(vs); world, arc = world / FINE, arc / FINE; su, sv = np.arange(len(us)), np.arange(len(vs)); enc = lambda q: np.stack([np.interp(q[:, 0], us, su), np.interp(q[:, 1], vs, sv)], 1); dec = lambda q: np.stack([np.interp(q[:, 0], su, us), np.interp(q[:, 1], sv, vs)], 1)
    rings = []
    for L in loops: # points no further apart than one cell of the net and `world` metres
        L = np.asarray(L, float); w = S.at(L); e = enc(L); nxt = np.roll(np.arange(len(L)), -1); f = unit(w[nxt] - w); turn = np.arccos(np.clip((f * f[nxt]).sum(1), -1, 1))
        steps = np.linalg.norm(w[nxt] - w, axis=1) / world + (turn + np.roll(turn, 1)) / 2 / arc # closer together where the line bends
        if cells: steps = np.maximum(steps, np.linalg.norm(e[nxt] - e, axis=1) / .8)
        cum = np.r_[0, np.cumsum(steps)]; n = max(8, int(np.ceil(cum[-1]))); t = np.linspace(0, cum[-1], n, endpoint=False); Lc = np.concatenate([L, L[:1]]); q = np.stack([np.interp(t, cum, Lc[:, k]) for k in (0, 1)], 1); rings.append(q)
    E = [enc(q) for q in rings]; [print('  %s: AN OPENING RUNS OVER THE EDGE near %s' % (m.part, S.at(q[:1])[0].round(3))) for q, e in zip(rings[1:], E[1:]) if not inside(e, E[0]).all()]; g = np.stack([a.ravel() for a in np.meshgrid(su, sv, indexing='ij')], 1).astype(float); ok = inside(g, E[0])
    for e in E[1:]: ok &= ~inside(g, e)
    g = g[ok]; from scipy.spatial import cKDTree; dense = np.concatenate([np.concatenate([e + (np.roll(e, -1, 0) - e) * t for t in (0, .25, .5, .75)]) for e in E]); g = g[cKDTree(dense).query(g)[0] > .42]
    V = np.concatenate(E + [g]); con, n = [], 0
    for e in E: k = len(e); con += [(n + i, n + (i + 1) % k) for i in range(k)]; n += k
    v2, _, tri, orig, _, _ = delaunay_2d_cdt([tuple(x) for x in V], con, [], 0, 1e-7); v2 = np.array([tuple(x) for x in v2]); tri = np.array([t for t in tri if len(t) == 3]); mid = v2[tri].mean(1); ok = inside(mid, E[0])
    for e in E[1:]: ok &= ~inside(mid, e)
    tri = tri[ok]; q = dec(v2); P, N, U = S.at(q), S.normal(q), S.uv(q); m.add(mat, P, N, U, tri)
    if back: # only where one can look behind the panel
        t = tri[backs(P)[tri].any(1)] if backs else tri; m.add(back, P - N * thick, -N, U, t[:, ::-1])
    out = []
    for i, L in enumerate(rings):
        p, n, uv = S.at(L), S.normal(L), S.uv(L); eps = 1e-3; t = unit(np.roll(p, -1, 0) - np.roll(p, 1, 0)); b = unit(np.cross(t, n)); e = E[i]; area = .5 * np.sum(e[:, 0] * np.roll(e[:, 1], -1) - np.roll(e[:, 0], -1) * e[:, 1])
        # which way is out: step a little along b and see whether it leaves the loop
        du = (S.at(L + [eps, 0]) - p) / eps; dv = (S.at(L + [0, eps]) - p) / eps; G = np.stack([np.stack([(du * du).sum(1), (du * dv).sum(1)], 1), np.stack([(du * dv).sum(1), (dv * dv).sum(1)], 1)], 1); r = np.stack([(b * du).sum(1), (b * dv).sum(1)], 1); st = np.linalg.solve(G + np.eye(2) * 1e-12, r[..., None])[..., 0]; Le = enc(L + st * .0004); away = ~inside(Le, e) if i == 0 else inside(Le, e); 
        if away.mean() < .5: b, st = -b, -st
        c = uv - S.uv(L - st * .0004); lay_ = np.where(np.linalg.norm(c, axis=1, keepdims=True) > 1e-5, unit(c), 0) # the threads run on over the edge the way they lie on the face (one that counted on the same way everywhere drew light teeth along slanting edges)
        w = wall[i] if isinstance(wall, (list, tuple)) else wall; depth, way, r = w(p) if callable(w) else (w, None, edge); r = np.broadcast_to(np.asarray(r, float), len(p))[:, None]; depth = np.broadcast_to(np.asarray(depth, float), len(p))[:, None]; way = -n if way is None else np.where(np.isnan(way), -n, way)
        A, NA, o_ = p, n, 0.; mid = p[:, 0] < 1e-5 # no edge along the car's middle, where the other half goes on: turned directions there left a dark fold
        for a in ((45, 90) if np.max(r) < .002 and FINE == 1 else (22.5, 45, 67.5, 90)): a = np.radians(a); B, NB = p + b * r * np.sin(a) - n * r * (1 - np.cos(a)), n * np.cos(a) + b * np.sin(a); strip(m, mat, A, B, NA, NB, uv + lay_ * r * o_, uv + lay_ * r * a, off=mid); A, NA, o_ = B, NB, a
        B = A + way * depth; nb = unit(b - way * (b * way).sum(1, keepdims=True)); strip(m, mat, A, B, NA, nb, uv + lay_ * r * o_, uv + lay_ * (r * o_ + depth), off=mid)
        if hem: strip(m, hemmat, B, B - b * hem * np.minimum(1, depth / .001), way, way, uv, uv + hem) # what one sees of the inside when looking up at an edge
        out.append(dict(p=p, n=n, b=b, foot=B, q=L))
    return out


def sheet(m, mat, P, N=None, U=None, flip=False):
    """A plain net of points as triangles."""
    P = np.asarray(P, float); a, b = P.shape[:2]; i, j = np.meshgrid(np.arange(a - 1), np.arange(b - 1), indexing='ij'); k = (i * b + j).ravel(); T = np.concatenate([np.stack([k, k + b, k + b + 1], 1), np.stack([k, k + b + 1, k + 1], 1)])
    if N is None: N = unit(np.cross(np.gradient(P, axis=0), np.gradient(P, axis=1))); N = -N if flip else N
    if U is None: U = np.stack([np.repeat(np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=2).mean(1))][:, None], b, 1), np.repeat(np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=1), axis=2).mean(0))][None], a, 0)], 2)
    m.add(mat, P.reshape(-1, 3), N.reshape(-1, 3), U.reshape(-1, 2), T)


def frame(n, up=(0, 1, 0)):
    n = unit(np.asarray(n, float)); a = np.cross(up, n); a = np.array([1., 0, 0]) if np.linalg.norm(a) < 1e-6 else unit(a); return np.stack([a, np.cross(n, a), n], 1)


def lathe(m, mat, at, F, prof, n=28):
    """Turns a profile of (radius, height, [hard]) about F's third axis. Hard points split the shading."""
    n *= FINE; t = np.linspace(0, 2 * np.pi, n, endpoint=False); ring = np.stack([np.cos(t), np.sin(t)], 1)
    for (r0, h0), (r1, h1) in zip(prof[:-1], prof[1:]):
        d = np.array([r1 - r0, h1 - h0]); d /= np.linalg.norm(d) or 1; nr, nh = d[1], -d[0]; mk = lambda r, h: at + (np.concatenate([ring * r, np.full((n, 1), h)], 1)) @ F.T
        nn = np.concatenate([ring * nr, np.full((n, 1), nh)], 1) @ F.T; uv = np.zeros((n, 2)); strip(m, mat, mk(r0, h0), mk(r1, h1), nn, nn, uv, uv)


def bolt(m, at, n, r=.0062):
    """A countersunk screw in a dished washer, with a hexagon socket. Placed on a surface at `at`, its outward direction n."""
    F = frame(n); at = np.asarray(at, float); w = r * 1.62
    lathe(m, 'washer', at, F, [(w, -.0006), (w * .98, .0010), (w * .92, .0012), (r * 1.08, .0012), (r * 1.02, .0006)], 15); lathe(m, 'bolt', at, F, [(r * 1.02, .0005), (r * .96, .0009), (r * .60, .0010)], 15)
    t = np.linspace(0, 2 * np.pi, 12, endpoint=False); hexr = r * .5 / np.maximum(np.cos((t + np.pi / 6) % (np.pi / 3) - np.pi / 6), .1); c = np.stack([np.cos(t), np.sin(t)], 1); mk = lambda rr, h: at + np.concatenate([c * np.reshape(rr, (-1, 1)), np.full((12, 1), h)], 1) @ F.T; N = np.tile(F[:, 2], (12, 1)); uv = np.zeros((12, 2))
    strip(m, 'bolt', mk(np.full(12, r * .60), .001), mk(hexr, .001), N, N, uv, uv); inn = -np.concatenate([c, np.zeros((12, 1))], 1) @ F.T; strip(m, 'dark', mk(hexr, .001), mk(hexr, .0002), inn, inn, uv, uv); strip(m, 'dark', mk(hexr, .0002), mk(np.full(12, 1e-5), .0002), N, N, uv, uv)


def rounded(S, loop, R=.004, sharp=25, n=7, leave=None):
    """Rounds the corners of a line on a surface by R metres, with n points each."""
    n_ = n
    loop = np.asarray(loop, float); fine = []
    for a, b in zip(loop, np.roll(loop, -1, 0)): k = max(1, int(np.linalg.norm(S.at(a) - S.at(b)) / (R * .5))); fine.append(a + (b - a) * np.arange(k)[:, None] / k)
    q = np.concatenate(fine); p = S.at(q); d = np.linalg.norm(np.roll(p, -1, 0) - p, axis=1); keep = d > 1e-7; q, p = q[keep], p[keep]; n = len(q); f = unit(np.roll(p, -1, 0) - p); a = np.degrees(np.arccos(np.clip((f * np.roll(f, 1, 0)).sum(1), -1, 1))); out = [q]; cut = np.zeros(n, bool); new = {}
    for c in np.nonzero(a > sharp)[0]:
        if leave is not None and leave(q[c]): continue # (corners on the car's middle, where the other half goes on)
        i = c; s = 0
        while s < R: s += np.linalg.norm(p[i] - p[i - 1]); i -= 1
        j = c; s = 0
        while s < R: s += np.linalg.norm(p[(j + 1) % n] - p[j % n]); j += 1
        for k in range(i, j + 1): cut[k % n] = True
        new[i % n] = bend(q[i % n], q[c], q[j % len(q)], n_, .55)
    res = []
    for k in range(n):
        if k in new: res += list(new[k])
        elif not cut[k]: res.append(q[k])
    return np.array(res)


def loft(m, mat, P, flip=False, uv=None, us=None, vs=None):
    """A net of points as a smooth surface with true normals."""
    S = Surf(P, flip, uv); us = thick_(np.arange(S.nu) if us is None else us); vs = thick_(np.arange(S.nv) if vs is None else vs); g = np.stack([a.ravel() for a in np.meshgrid(us, vs, indexing='ij')], 1); sh = (len(us), len(vs)); sheet(m, mat, S.at(g).reshape(*sh, 3), S.normal(g).reshape(*sh, 3), S.uv(g).reshape(*sh, 2)); return S


def blade(m, mat, line, wide, y, rise, t=.0075, tip=.011, lean=.10, curl=.03, caps=(True, True), n=None, up=None):
    """A flat blade that follows a line (x, z) seen from above and curls up along its outer edge. line: (n, 2), its outside on the left of its direction when it
    runs from the nose to the tail on the car's right. y: height of its middle; rise: how high the curl stands; both one number for every point."""
    N = len(line); d = unit(np.gradient(line, axis=0)); d[0] = (np.sign(d[0, 0]), 0) if abs(line[0, 0]) < 1e-9 else d[0]; out = np.stack([-d[:, 1], d[:, 0]], 1); out = out if (out[N // 2] @ [1, 0]) > 0 else -out; y, rise, wide = (np.broadcast_to(np.asarray(a, float), N) for a in (y, rise, wide)); e = np.maximum(rise, .0005)
    K = [np.stack([-wide, 0 * y], 1), np.stack([-tip * 0 - e * 0, 0 * y], 1), np.stack([e * lean, e], 1)]; mid = section(K, [np.minimum(curl, e * .9 + 1e-4)], flat=3, round_=7)
    q = np.gradient(mid, axis=1); q = unit(q); nr = np.stack([-q[..., 1], q[..., 0]], 2); h = t / 2; k = mid.shape[1]; s = np.concatenate([np.zeros((N, 1)), np.cumsum(np.linalg.norm(np.diff(mid, axis=1), axis=2), 1)], 1); left = s[:, -1:] - s; th = h * np.clip(1 - .55 * np.clip(1 - left / tip, 0, 1) ** 2, 0, 1) # thinner towards the edge
    a = np.linspace(np.pi / 2, -np.pi / 2, 6); E = mid[:, -1:]; nose = E + th[:, -1:, None] * (np.cos(a)[None, :, None] * q[:, -1:] + np.sin(a)[None, :, None] * nr[:, -1:]); top, bot = mid + nr * th[..., None], mid - nr * th[..., None]
    sec = np.concatenate([top[:, :-1], nose, bot[:, :-1][:, ::-1]], 1); P = np.stack([line[:, :1] + out[:, :1] * sec[..., 0], y[:, None] + sec[..., 1], line[:, 1:] + out[:, 1:] * sec[..., 0]], 2)
    S = Surf(P[:, :k + 4]); f = S.normal([[N // 2, 3]])[0][1] < 0
    way = d; d = s - wide[:, None]; d = np.concatenate([d[:, :-1], d[:, -1:] + th[:, -1:] * (np.pi / 2 - a)[None], 2 * d[:, -1:] + np.pi * th[:, -1:] - d[:, :-1][:, ::-1]], 1); W = [RectBivariateSpline(np.arange(N), np.arange(P.shape[1]), line[:, i:i + 1] + out[:, i:i + 1] * d, kx=1, ky=1, s=0) for i in (1, 0)] # the cloth lies flat as seen from above, rolls up the curl and runs on over the edge to the underside
    loft(m, mat, P, flip=f, us=np.linspace(0, N - 1, n or N), uv=lambda q: np.stack([w.ev(q[:, 0], q[:, 1]) for w in W], 1))
    for i, on in ((0, caps[0]), (N - 1, caps[1])):
        if on: r = P[i]; w = r.shape[0]; g = np.stack([r[:w // 2], r[::-1][:w // 2]], 1); nn = np.array([way[i, 0], 0, way[i, 1]]) * (1 if i else -1); sheet(m, mat, g, np.broadcast_to(nn, g.shape), np.stack([(g[..., 0] - line[i, 0]) * out[i, 0] + (g[..., 2] - line[i, 1]) * out[i, 1], g[..., 1]], 2))
    return P


def crossing(loop):
    """Where a closed line runs through itself, or None. Such an outline gives slivers and slits."""
    a, b = loop, np.roll(loop, -1, 0); d = b - a; n = len(a); w = a[None] - a[:, None]; x = lambda u, v: u[..., 0] * v[..., 1] - u[..., 1] * v[..., 0]; D = x(d[:, None], d[None]); D = np.where(abs(D) < 1e-14, np.nan, D); t, s = x(w, d[None]) / D, x(w, d[:, None]) / D; i, j = np.indices((n, n)); far = (abs(i - j) > 1) & (abs(i - j) < n - 1); k = np.argwhere(far & (t > 1e-6) & (t < 1 - 1e-6) & (s > 1e-6) & (s < 1 - 1e-6)); return a[k[0, 0]] if len(k) else None


def plate(m, mat, loops, place, thick, edge=.0015, cell=.02, back=True, arc=.21):
    """A flat piece cut from sheet: loops in its own plane, first the outline; place(p2, h) gives points in space. Both faces, rounded edges."""
    L = [np.asarray(l, float) for l in loops]; [print('  %s: AN OUTLINE CROSSES ITSELF near %s' % (m.part, np.round(x, 3))) for x in (crossing(l) for l in L) if x is not None]; lo, hi = L[0].min(0) - .01, L[0].max(0) + .01; n = [max(4, int((hi[k] - lo[k]) / cell)) for k in (0, 1)]; g = np.stack(np.meshgrid(np.linspace(lo[0], hi[0], n[0]), np.linspace(lo[1], hi[1], n[1]), indexing='ij'), 2); toq = lambda l: (l - lo) / (hi - lo) * (np.array(n) - 1)
    for side in ((1, -1) if back else (1,)):
        at = lambda q, h: place(q, np.full(q.shape[:-1], float(h))); S = Surf(at(g, side * thick / 2)); want = at(g[:1, :1], thick)[0, 0] - at(g[:1, :1], 0)[0, 0]; S.flip = (S.normal([[1, 1]])[0] @ want) * side < 0; panel(m, mat, S, [toq(l) for l in L], np.arange(n[0]), np.arange(n[1]), edge=edge, wall=thick / 2 - edge, hem=0, world=.03, cells=False, arc=arc)
