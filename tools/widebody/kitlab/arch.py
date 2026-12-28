"""Over-fenders, in two families. `bolted`: a panel set onto the car, with a flange that lies on the body, a rubber bead below it, a step up to the crest and a lip that turns in at the wheel; below one shut line its feet
are bare carbon. `grown`: no parts at all, the car's own fenders move out (grow.py). Both get a wheel house from the room the tire needs over its whole sweep.
Angles round the wheel: 0 forward, 90 up, 180 back. All of it is drawn for the right side; the writer mirrors it."""
import numpy as np
from scipy.interpolate import CubicSpline, LSQUnivariateSpline, RectBivariateSpline
from scipy.ndimage import gaussian_filter1d, maximum_filter1d
from shapes import *
rolled = lambda deep, r=.0032: (lambda p: (deep, None, r)) # an opening's edge, turned in softly


CubicHermite = lambda x, t, y, d: (lambda s, h: (1 + 2 * s) * (1 - s) ** 2 * y[0] + s * (1 - s) ** 2 * h * d[0] + s * s * (3 - 2 * s) * y[1] + s * s * (s - 1) * h * d[1])((x - t[0]) / (t[1] - t[0]), t[1] - t[0])



def fair(t, x, knots=7, over=.0005, wide=5, stand=.0062):
    """A long smooth curve that lies on or just outside of x, a row of measurements with holes and steps in it. Returns it and the way it leaves below it."""
    ok = np.isfinite(x)
    for _ in range(4): f = LSQUnivariateSpline(t[ok], x[ok], np.linspace(t[ok][0], t[ok][-1], knots + 2)[1:-1], k=3); e = x - f(t); ok = np.isfinite(x) & (e > -max(.0015, 2.5 * np.nanmedian(abs(e[ok])))) & (e < max(.004, 5 * np.nanmedian(abs(e[ok]))))
    y = f(np.clip(t, t[np.isfinite(x)][0], t[np.isfinite(x)][-1])); w = len(t) / 16
    for _ in range(8): e = np.where(np.isfinite(x), x - y, 0); y = y + 1.15 * gaussian_filter1d(maximum_filter1d(np.clip(e + stand * -.35, 0, .02), 2 * wide + 1), w) # wherever the body still looks out, the whole neighbourhood is raised a little
    return y + over


def follow(t, x, reach, trust):
    """The same for a flange that is bolted on: it runs with the body through every bend that is longer than `reach`, and lies on it on the whole. What is left between the two is taken up by lay()."""
    ok = np.isfinite(x) & (t > trust[0]) & (t < trust[1]); y = np.interp(t, t[ok], x[ok]); g = reach / (t[1] - t[0]); w = int(5 * g); e = np.concatenate([np.full(w, y[0]), y, np.full(w, y[-1])]); return gaussian_filter1d(e, g)[w:-w]


def lay(P, line, way, want, hold=.020, fade=.075):
    """Eases the car's own panels, by a few millimetres, so that they lie at one even depth below the edge of a part that is bolted onto them: a gap that opens and closes is what gives a homemade kit away. line: points along that edge;
    way: the direction it looks in; want(s): for the right (1) and the left side (-1) how far the panel has to come, at every point. All of it within `hold` metres of the line, nothing from `fade` on. The panel keeps the directions it had, so that no reflection shows the change. Returns new points."""
    from scipy.spatial import cKDTree; f = np.linspace(0, len(line) - 1, len(line) * 12); fine = lambda v: np.stack([np.interp(f, np.arange(len(line)), c) for c in np.atleast_2d(v.T)], -1); L = fine(line); W = unit(fine(way)); tree = cKDTree(L); P = P.copy()
    for s in (1, -1):
        e = fine(np.asarray(want(s)))[:, 0]; near = np.flatnonzero((P[:, 0] * s > .4) & (tree.query(P * [s, 1, 1], distance_upper_bound=fade)[0] < fade)); q = P[near] * [s, 1, 1]
        d, k = tree.query(q); P[near] = (q + W[k] * (e[k] * (1 - step(hold, fade, d)))[:, None]) * [s, 1, 1]
    return P


def polar(line, c, phi):
    """Distance from c of a line drawn in (z, y), at each angle: 0 points forward, 90 degrees up."""
    d = line - c; a = np.unwrap(np.arctan2(d[:, 1], -d[:, 0])); r = np.hypot(d[:, 0], d[:, 1]); o = np.argsort(a); return CubicSpline(*[v[np.unique(a[o], return_index=True)[1]] for v in (a[o], r[o])])(phi)


class Flare:
    """The master surface of an over-fender: sections that fan out from the wheel, from the outer edge on the body over the flange, up the step to the crest,
    across the face and down to the lip. All its long lines are drawn from one crest line, set off by a distance that changes slowly, so that they run alongside each other."""
    def __init__(self, k, zc, hub, LIP, crest, bends, wide, crestX, lipX, lift=None, over=None, reach=3., trust=(-24, 194), n=320, soft=(.036, .0075), end=None, drop=.003, blend=.035, straight=None, far=.8, room=0.):
        """zc, hub: the wheel's middle; LIP: radius of the opening. crest, bends: the crest line in side view from the wheel's middle (forwards, up) and how round its corners are; wide: how far outside of it the flange ends, by angle; crestX, lipX: how far out the crest
        and the lip stand; lift: how far the outer edge stands free of the body; over: from here to there it does, and the line runs on in one sweep (to `end`, if given). reach: bends of the body longer than this many degrees are followed.
        soft: how wide the bends at the foot and at the crest are; straight: (z, y) of a place -> the height at which the body is asked how far out it lies, where it curls under low down; room: how much higher the opening is over the top, for a wheel that comes up on its springs."""
        self.LIP = LIP; self.c = c = np.array([zc, hub - drop]); a0, a1 = np.radians(-41), np.radians(221); self.phi = phi = np.linspace(a0, a1, n); self.deg = deg = np.degrees(phi); at = lambda r: (zc - r * np.cos(phi), c[1] + r * np.sin(phi)); self.at = at
        C = smooth_poly([(zc - f, hub + u) for f, u in crest], bends, soft=.03); rC = polar(C, c, phi); big = gaussian_filter1d(rC, 11 / np.diff(deg)[0]); up_ = step(-25, 35, deg) * (1 - step(145, 205, deg)); rC = rC + (big - rC) * .55 * up_ # its straight runs have a slight crown
        w = gaussian_filter1d(np.interp(np.r_[deg[0] - 60:deg[0]:.5, deg, deg[-1] + .5:deg[-1] + 60:.5], *np.array(wide).T), 9 / np.diff(deg)[0])[120:120 + n]; C = np.stack(at(rC), 1); t = unit(np.gradient(C, axis=0)); out = np.stack([-t[:, 1], t[:, 0]], 1); out *= np.sign((out * (C - c)).sum(1, keepdims=True)); rF, rE = (polar(C + out * d[:, None], c, phi) for d in (w - k.flange, w))
        ground = (LIP + .004) / np.maximum(abs(np.cos(phi)), .5); rL = np.where(np.sin(phi) >= 0, LIP + .004 * np.cos(phi) ** 4 + room * step(.2, .85, np.sin(phi)), np.minimum(ground, .6)); rL = gaussian_filter1d(rL, 5)
        up = lift(deg) if lift else np.zeros(n); kk = np.clip(up / blend, 0, 1); low = lambda z, y: (z, straight(z, y) if straight else y)
        self.own = own = [k.side_x(*low(*at(r)), far=far) for r in (rE + .001, rF)]; bE = follow(deg, own[0], reach, trust); d = own[1] - own[0]; d[(up > 0) | (abs(d) > .09)] = np.nan; ok = np.isfinite(d)
        lean = LSQUnivariateSpline(deg[ok], gaussian_filter1d(d[ok], 6), np.linspace(deg[ok][0], deg[ok][-1], 6)[1:-1], k=3)(np.clip(deg, deg[ok][0], deg[ok][-1])); bF = bE + lean; stand = gaussian_filter1d(k.stand * np.sqrt(1 + (lean / k.flange) ** 2), 6) # the flange leans as the body does, on the whole, and stands off it squarely, which sideways is more where the body slopes
        if over: # from here to there the panel stands free of the body, and the line runs on in one sweep
            for b in (bE, bF): i, j = np.searchsorted(deg, over); b[i:j] = CubicHermite(deg[i:j], deg[[i, j]], [b[i], b[j] if end is None else end], [(b[i] - b[i - 6]) / (deg[i] - deg[i - 6]), 0]); b[j:] = b[j:] if end is None else end
        xC, xL = crestX(deg), lipX(deg); xE = bE + stand + up
        even = xE + (xC - xE) * (rE - rF) / (rE - rC); xF = (bF + stand) * (1 - kk) + even * kk; self.rE, self.rF, self.rC, self.rL, self.up, self.xF = rE, rF, rC, rL, up, xF
        K = [np.stack([a, b], 1) for a, b in ((rE, xE), (rF, xF), (rC, xC), (rL, xL))]; self.net = section(K, [soft[0], soft[1]], round_=14); r, x = self.net[..., 0], self.net[..., 1]
        self.S = Surf(np.stack([x, c[1] + r * np.sin(phi)[:, None], zc - r * np.cos(phi)[:, None]], 2)); t = self.S.normal([[n / 2, self.S.nv - 2]])[0]; self.S.flip = t[0] < 0; self.top = self.S.nv - 1
        arc = np.concatenate([np.zeros((n, 1)), np.cumsum(np.linalg.norm(np.diff(self.net, axis=1), axis=2), 1)], 1); arc -= arc[:, -1:]; f = RectBivariateSpline(np.arange(n), np.arange(self.S.nv), arc, kx=1, ky=1, s=0); self.cloth = lambda q: np.stack([f.ev(q[:, 0], q[:, 1]), self.S.at(q)[:, 1]], 1) # on the upright legs the threads run level and upright
    def level(self, y, end):
        """The line at one height across the front (0) or the rear (1) leg, from the outer edge to the lip. y may be a function of z."""
        v = np.linspace(0, self.top, 160); u = np.linspace(0, self.S.nu - 1, 1600); half = u[u < self.S.nu * .5] if end == 0 else u[u > self.S.nu * .5][::-1]; out = []
        for b in v:
            p = self.S.at(np.stack([half, np.full(len(half), b)], 1)); f = p[:, 1] - (y(p[:, 2]) if callable(y) else y); i = max(np.argmax(f > 0), 1); t = f[i - 1] / (f[i - 1] - f[i]); out.append([half[i - 1] + (half[i] - half[i - 1]) * t, b])
        return np.array(out)
    def cover(self, X, gone=None, up=None):
        """The radius at which the panel lies over places x, one row for every section; its outer edge where it does not reach and the body itself is cut away (gone, at the places up), else far away."""
        out = np.full(X.shape, 9.); cut = np.zeros(X.shape, bool)
        if gone is not None: cut[up] = gone
        for i, (n, x) in enumerate(zip(self.net, X)): j = max(2, int(n[:, 1].argmax())); a = np.maximum.accumulate(n[:j, 1]); out[i] = np.where(x >= a[0], np.interp(x, a, n[:j, 0]), np.where(cut[i], n[0, 0], 9.))
        return out
    def rows(self, step_): return np.linspace(0, self.S.nu - 1, int(round((self.S.nu - 1) / step_)) + 1)
    def lines(self): return np.unique(np.r_[np.arange(0, self.S.nv, 2), self.S.nv - 1])
    def wall(self, lip=.034, edge=.0036, r=.0017, rl=.0032, foot=None):
        """Edges are thin where they lie on the body, and turn far in at the wheel, but not above it, so that the tire can rise past them on its springs; the feet's lower ends are rounded over."""
        def f(p):
            d = np.hypot(p[:, 2] - self.c[0], p[:, 1] - self.c[1]); a = np.arctan2(p[:, 1] - self.c[1], -(p[:, 2] - self.c[0])); a = np.where(a < -np.pi / 2, a + 2 * np.pi, a); near = d - np.interp(a, self.phi, self.rL) < .0006; way = np.where(near[:, None], [[-1., 0, 0]], np.nan); lip_ = lip - (lip - .011) * step(-.05, .45, np.sin(a)); free = np.clip(np.interp(a, self.phi, self.up) / .02, 0, 1); deep, rr = np.where(near, lip_, edge + (.013 - edge) * free), np.where(near, rl, r + (.0034 - r) * free) # (where the panel stands free of the body its edge is turned in like a lip)
            if foot is not None: k = 1 - step(foot + .003, foot + .016, p[:, 1]); way = np.where(k[:, None] > .02, [[-1., 0, 0]], way); deep = deep + (lip - deep) * k; rr = rr + (.007 - rr) * k
            return deep, way, rr
        return f
    def z_at(self, end, y):
        """Where its outer edge lies along the car, at heights y."""
        k = self.deg < 90 if end == 0 else self.deg > 90; z, h = (v[k] for v in self.at(self.rE)); o = np.argsort(h); return np.interp(y, h[o], z[o])


def upper(k, f):
    a, b = f.level(k.line + k.gap, 0), f.level(k.line + k.gap, 1); u0, u1 = a[0, 0], b[0, 0]; e0, e1 = a[-1, 0], b[-1, 0]; return np.concatenate([np.stack([np.linspace(u0, u1, 400), np.zeros(400)], 1), b[1:-1], np.stack([np.linspace(e1, e0, 400), np.full(400, f.top)], 1), a[1:-1][::-1]])


def lower(k, f, end, foot):
    a, b = f.level(k.line - k.gap, end), f.level(foot, end); return np.concatenate([a, np.stack([np.linspace(a[-1, 0], b[-1, 0], 40)[1:-1], np.full(38, f.top)], 1), b[::-1], np.stack([np.linspace(b[0, 0], a[0, 0], 40)[1:-1], np.zeros(38)], 1)])


def footed(k, f, end, foot):
    """The outline of a fender's foot: close corners where it meets the paint, wide ones at the bottom."""
    low = lambda q: f.S.at(q[None])[0, 1] < (foot + k.line) / 2; return rounded(f.S, rounded(f.S, lower(k, f, end, foot), .014, 25, 9, leave=lambda q: not low(q)), .0035, 25, 5, leave=low)


def slots(f, quads, R=.006):
    """Openings through a panel, each drawn as four corners in side view."""
    return [rounded(f.S, f.S.find(np.concatenate([q[i] + (q[(i + 1) % 4] - q[i]) * np.linspace(0, 1, 12)[:-1, None] for i in range(4)]), (2, 1)), R, 40, 9) for q in map(np.asarray, quads)]


def behind(k, f, box, d1=.012, d2=.03):
    """A sheet of mesh behind part of a panel, and darkness behind that. box: from and to, in the net's own numbers."""
    u, v = np.meshgrid(np.linspace(box[0], box[1], 26), np.linspace(box[2], box[3], 14), indexing='ij'); g = np.stack([u.ravel(), v.ravel()], 1); P, N = f.S.at(g), f.S.normal(g)
    for d, mat in ((d1, 'mesh'), (d2, 'dark')): sheet(k.M, mat, (P - N * d).reshape(26, 14, 3), N.reshape(26, 14, 3), f.cloth(g).reshape(26, 14, 2))


def under(k, f, low, out=.0035, holes=None):
    """How far the body has to come to lie k.stand below a flange's outer edge: for each point of the edge, and each side of the car."""
    kk = np.stack([np.arange(len(f.phi)), np.zeros(len(f.phi))], 1); p, n = f.S.at(kk), f.S.normal(kk); o = unit(np.cross(unit(np.gradient(p, axis=0)), n)); o *= np.sign((o * (p - [0, f.c[1], f.c[0]]) * [0, 1, 1]).sum(1, keepdims=True)); free = 1 - step(.0002, .006, f.up)
    def want(s):
        h = [k.skin.ray((a + n_ * .04) * [s, 1, 1], -n_ * [s, 1, 1], .075) if a[1] > low else None for a, n_ in zip(p + o * out, n)]; e = np.array([np.nan if q is None else (a - q[0] * [s, 1, 1]) @ n_ for q, a, n_ in zip(h, p + o * out, n)]) - k.stand; ok = np.isfinite(e) & (abs(e) < .012) & ~k.skipped(p[:, 2], p[:, 1]); e = np.interp(np.arange(len(e)), np.flatnonzero(ok), e[ok]); print('  the body comes %.1f to %.1f mm towards the flange' % (1e3 * (e * free)[ok].min(), 1e3 * (e * free)[ok].max())); return gaussian_filter1d(e, 3.) * free
    return p, n, want


def bolts(k, f, lo, hi, n, off=.0125, r=.0062):
    """Bolts along a flange, evenly spaced and all at one distance from its edge. lo, hi: angles of the first and the last. r: size of the screws."""
    z, y = f.at(polar(np.stack(f.at(f.rE), 1), f.c, f.phi)); p = np.stack([z, y], 1); t = unit(np.gradient(p, axis=0)); o = np.stack([t[:, 1], -t[:, 0]], 1); o *= np.sign((o * (f.c - p)).sum(1, keepdims=True)); p = p + o * off; s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    for a in np.linspace(*np.interp([lo, hi], f.deg, s), n): q = f.S.find(np.array([[np.interp(a, s, p[:, 0]), np.interp(a, s, p[:, 1])]]), (2, 1)); bolt(k.M, f.S.at(q)[0], f.S.normal(q)[0], r)


def seam(f, line):
    """A line given in side view (along the car, up) on a fender, from its outer edge to its lip: u for every v."""
    v = np.linspace(0, f.top, 60); u = np.linspace(0, f.S.nu - 1, 900); out = []; line = np.array(line, float); line = line[line[:, 0].argsort()]
    for b in v: p = f.S.at(np.stack([u, np.full(len(u), b)], 1)); q = p[:, 1] - np.interp(p[:, 2], *line.T); i = np.flatnonzero((q[:-1] > 0) & (q[1:] <= 0) & (p[1:, 2] > f.c[0]))[0]; out.append([u[i] + (u[i + 1] - u[i]) * q[i] / (q[i] - q[i + 1]), b])
    return np.array(out)
def between(f, a, b): return np.concatenate([np.stack([np.linspace(a[0, 0], b[0, 0], 300), np.zeros(300)], 1), b[1:-1], np.stack([np.linspace(b[-1, 0], a[-1, 0], 300), np.full(300, f.top)], 1), a[1:-1][::-1]]) # the piece between two lines across a fender


def mouth(k, f, a, b, way, low, deep=.046, frame=.0050, fine=1.35):
    """Where a leg stands free of the body there is an opening as deep as it stands off, drawn as a duct: a thin carbon wall on the body's side, and well inside it a sheet of fine mesh in a carbon frame, so that nowhere cut wires lie against the paint; darkness behind. a, b: from and to, in degrees; way: 1 if the
    way in is backwards along the car, -1 forwards; low: it ends at this height; deep: how far in the mesh stands; frame: how wide its frame is; fine: how much finer than elsewhere the mesh is."""
    n = np.flatnonzero((f.deg > a) & (f.deg < b) & (f.c[1] + f.rE * np.sin(f.phi) > low)); n = n[np.linspace(0, len(n) - 1, 34).astype(int)]; m = len(n)
    def at(d): # both walls of the duct at a depth d: the body's, and the inside of the panel
        r = np.maximum(f.rE[n] - d, f.rL[n] + .012); z, y = f.c[0] - r * np.cos(f.phi[n]), f.c[1] + r * np.sin(f.phi[n]); x1 = f.S.at(f.S.find(np.stack([z, y], 1), (2, 1)))[:, 0] - .0036; h = k.side_x(z, np.maximum(y, .27), far=.70); ok = np.isfinite(h) & (h > x1 - .12); x0 = np.interp(np.arange(m), np.flatnonzero(ok), h[ok]) if ok.any() else x1 - .05; return z, y, np.minimum(gaussian_filter1d(x0, 1.2, mode='nearest'), x1 - .0005), x1
    put = lambda x, y, z: np.stack([x, y, z], 1); D = np.r_[.0015, .0035, .008, np.linspace(.018, deep + .012, 5)]; W = [at(d) for d in D]; off_ = [-.0030, .0009, .0014] + [.0014] * 5; wall = np.stack([put(w[2] + o, w[1], w[0]) for w, o in zip(W, off_)], 1); S = Surf(wall); loft(k.M, 'carbon', wall, flip=S.normal([[m // 2, 5]])[0][0] < 0) # its front edge is rolled down onto the paint
    z, y, x0, x1 = at(deep); x0 = x0 + .0010; w = np.maximum(x1 - x0, .001); e = np.minimum(frame, w * .3); back = -float(way); N = np.tile([0, 0, back], (m, 2, 1)); s = np.array([0, 0, back])
    for p, q, side in ((x0, x0 + e, 1), (x1 - e, x1, -1)): # the frame's two long bars: a face, and the narrow side that looks at the mesh
        g = np.stack([put(p, y, z), put(q, y, z)], 1); sheet(k.M, 'carbon', g + s * .0030, N, np.stack([g[..., 0], g[..., 1]], 2)); inner = g[:, 1 if side > 0 else 0]; sheet(k.M, 'carbon', np.stack([inner + s * .0030, inner - s * .0030], 1), np.tile([float(side), 0, 0], (m, 2, 1)), np.stack([np.stack([y, 0 * y], 1), np.stack([y, 0 * y + .006], 1)], 1))
    for i, j in ((0, 1), (m - 1, m - 2)): u = unit(np.array([0, y[j] - y[i], z[j] - z[i]])) * frame * 1.3; g = np.stack([[(x0[i], y[i], z[i]), (x1[i], y[i], z[i])], [(x0[i], y[i] + u[1], z[i] + u[2]), (x1[i], y[i] + u[1], z[i] + u[2])]]); sheet(k.M, 'carbon', g + s * .0028, np.tile(s, (2, 2, 1)), g[..., :2]) # and one across each end
    for d, mat in ((0, 'mesh'), (.016, 'dark')): v = put(x0, y, z) - s * d; q = put(x1, y, z) - s * d; P = np.stack([v + (q - v) * t for t in np.linspace(0, 1, 5)], 1); sheet(k.M, mat, P, np.tile(s, (m, 5, 1)), P[..., :2] * fine)


def bead(k, f, low):
    """A rubber lip of one width that looks out from under a flange all around and closes the gap below it."""
    on = (f.up < .006) & (f.c[1] + f.rE * np.sin(f.phi) > low); q = np.stack([np.arange(len(f.phi)), np.zeros(len(f.phi))], 1); pE, nE = f.S.at(q), f.S.normal(q); t = unit(np.gradient(pE, axis=0)); o = unit(np.cross(t, nE)); o *= np.sign((o * (pE - [0, f.c[1], f.c[0]]) * [0, 1, 1]).sum(1, keepdims=True))
    section_ = [(-.003, -.0022), (.0012, -.0022), (.0026, -.0027), (.0034, -.0038), (.0036, -.0052), (.0036, -.020)]; P = np.stack([pE + o * a + nE * b for a, b in section_], 1)[on]; loft(k.M, 'rubber', P, us=np.linspace(0, on.sum() - 1, max(8, on.sum() // 3)), flip=Surf(P).normal([[20, 2]])[0][0] < 0)


def house(k, end, phi, c, rL, xl, floor=.114, wall=.52, deep=.54, tall=(.36, .47), cover=None):
    """A wheel house of our own in place of the car's: from the lip in to the inner wall, and as wide everywhere as the tire needs it. phi: angles; c: middle (along, up); rL, xl: radius of the lip and how far out it stands, at each angle; cover: radius of the panel over it at places x (n angles, m)."""
    mk = lambda r, x: np.stack([x, c[1] + r * np.sin(phi), c[0] - r * np.cos(phi)], 1); depth = np.r_[.012, .03, .05, .07, np.linspace(.10, deep, 13)]; tall = np.arange(*tall, .002); G = []
    for d in depth: x = np.maximum(xl - d, wall); free = np.stack([k.least(mk(np.full(len(phi), r), x), end) for r in tall], 1); G.append(tall[(free > .009)[:, ::-1].cumprod(1)[:, ::-1].argmax(1)])
    need = np.array(G).T; need_ = 1e3 * need[c[1] + need[:, 0] * np.sin(phi) > .13, 0].max(); print('  the tire needs up to %.0f mm of radius, at the lip %.0f, the opening has %.0f%s' % (1e3 * need.max(), need_, 1e3 * rL.min(), '   TOO TIGHT' if need_ > 1e3 * rL.min() + 15 else '')); w = maximum_filter1d(maximum_filter1d(need, 13, axis=0), 3, axis=1); r = np.maximum(gaussian_filter1d(gaussian_filter1d(w, 4, axis=0), .7, axis=1), (rL + .0045)[:, None] + .006 * step(0, .1, depth)); r[:, 0] = rL + .0045
    X = np.maximum(xl[:, None] - depth, wall); ph, up = np.broadcast_to(phi[:, None], X.shape), np.broadcast_to(np.sin(phi)[:, None] > .25, X.shape); d = np.stack([0 * ph, np.sin(ph), -np.cos(ph)], -1)[up]; o = np.stack([X[up], np.full(up.sum(), c[1]), np.full(up.sum(), c[0])], 1) + d * .8; h = k.skin.rays(o, -d, .8)[0]; h_ = np.hypot(h[:, 1] - c[1], h[:, 2] - c[0]); cap = np.full(X.shape, 9.); gone = k.keep(np.nan_to_num(h)) <= 0; cap[up] = np.where(np.isfinite(h_), np.where(gone, 9., h_ - .007), 9.); cap = np.minimum(cap, cover(X, gone, up) - .006) if cover else cap; cap = -maximum_filter1d(-cap, 7, axis=0); r = np.minimum(r, np.maximum(cap, rL[:, None] + .0045)) # (never out through the top of a low fender)
    g = np.stack([mk(r[:, i], X[:, i]) for i in range(len(depth))] + [mk(np.full(len(phi), .30), X[:, -1])], 1); g = g[g[:, :, 1].min(1) > floor][::3]; sheet(k.M, 'dark', g[:, :-1], flip=True); sheet(k.M, 'dark', g[:, -2:], np.tile([1., 0, 0], (len(g), 2, 1))); k.houses[end] = (c, float(rL.min()), wall)


def crest(R, width=1., long=1., sag=0.):
    """The M4 kit's crest line made to fit another opening: R its radius; width: how broad the face between lip and crest is; long: how far it runs out towards the back; sag: how much lower it runs over the top, on a low fender."""
    s = R / .3655; w = lambda r: R + (r * s - R) * width; f = lambda a, b: (lambda r: (a * s * w(r) / (r * s) * (long if a < 0 else 1), b * s * w(r) / (r * s)))(np.hypot(a, max(b, 0)))
    down = (0, 0, .45, 1, 1, .45, 0, 0); return [(round(float(x), 4), round(float(y) - sag * d, 4)) for (x, y), d in zip((f(a, b) for a, b in ((.411, -.40), (.411, .06), (.337, .240), (.155, .383), (-.165, .383), (-.352, .240), (-.414, .04), (-.414, -.40))), down)], [round(v * s, 3) for v in (.24, .22, .22, .22, .22, .24)]


def bolted(k, end, crest, bends, wide, crest_x, lip_x, R, foot=(.128, .128), bolts_=None, gills=(), gill=(.0065, .0026), gill_corner=.006, mesh=(.0095, .0145), lift=None, over=None, to=None, reach=3., trust=(-24, 194), soft=(.036, .0075), floor=(None, None), drop=.005, blend=.04, split=None, inside=None, open_=(), screw=.0062, wall=.52, house_floor=.114, low=None, far=None, room=0., skip=()):
    """A whole over-fender: painted panel, bare carbon feet, flange, bead, bolts and wheel house. end: 0 front, 1 rear. crest_x, lip_x: how far out crest and lip stand, by angle (shapes.ramp); wide: how far beyond the crest the flange ends, by angle.
    bolts_: (angle of the first, of the last, how many). gills: openings through it, four corners each in side view (along, up), with an edge gill = (depth, radius) deep and mesh behind. lift, over, to: where it stands free of the body.
    floor: below this height the body is not asked for its place, ahead of and behind the wheel; split: a door's shut line (along, up) that the fender is cut on; inside: places where one can look behind it need backs: (from z, to z); skip: places where the car's side is no surface to follow, as its own ducts: boxes ((along, up), (along, up)); open_: mouths, (from angle, to angle, way)."""
    k.skip = skip; zc = k.z[end]; low_ = lambda z, y: np.where(z < zc, np.maximum(y, floor[0]) if floor[0] else y, np.maximum(y, floor[1]) if floor[1] else y); name = ('front', 'rear')[end]; k.M.part = name + ' flare'; print(name + ' over-fender'); M = k.M
    f = k.flare[end] = Flare(k, zc, k.hub[end], R, crest, bends, wide, ramp(crest_x), ramp(lip_x), lift=ramp(lift) if lift is not None else None, over=over, end=to, reach=reach, trust=trust, soft=soft, drop=drop, blend=blend, straight=low_ if any(floor) else None, far=far or k.sheet['arches'][name]['lip'][10][1] - .22, room=room)
    f.skip = skip; k.skip = (); rows = f.rows(3); see = (lambda P: (P[:, 2] > inside[0]) & (P[:, 2] < inside[1])) if inside else None; more = dict(back='dark', backs=see) if inside else {}; holes = slots(f, gills, gill_corner) if len(gills) else []; edges_ = [f.wall()] + [rolled(*gill)] * len(holes)
    if split:
        cut = seam(f, split); d = .0021 / np.linalg.norm(f.S.at([[cut[30, 0] + 1, 30.]]) - f.S.at([[cut[30, 0], 30.]])); a, b = f.level(k.line + k.gap, 0), f.level(k.line + k.gap, 1) # (half a door gap, in the net's numbers)
        panel(M, 'paint', f.S, [rounded(f.S, between(f, a, cut - [d, 0]), .005, 25, 9)], rows, f.lines(), hem=0, wall=f.wall(), **more); panel(M, 'paint', f.S, [rounded(f.S, between(f, cut + [d, 0], b), .005, 25, 9)] + holes, rows, f.lines(), hem=0, wall=edges_, **more)
    else: panel(M, 'paint', f.S, [rounded(f.S, upper(k, f), .005, 25, 9)] + holes, rows, f.lines(), hem=0, wall=edges_, **more)
    if holes: q = np.concatenate(holes); m = 3 + end; behind(k, f, (q[:, 0].min() - m, q[:, 0].max() + m, q[:, 1].min() - .5, q[:, 1].max() + .5), *mesh)
    f.S.uv = f.cloth
    for e in (0, 1): panel(M, 'carbon', f.S, [footed(k, f, e, foot[e])], rows, f.lines(), hem=0, wall=f.wall(foot=foot[e]), **more)
    for a, b, way in open_: mouth(k, f, a, b, way, .150)
    f.low = low if low is not None else (.15, .2)[end]; f.house_ = dict(floor=house_floor, wall=wall); f.bolts_ = bolts_; f.screw = screw; k.arch[end] = [round(float(f.c[1]) - k.tire[end]['R'], 4), round(float(f.LIP), 4)]; return f


def settle_under(k):
    """Once all over-fenders are drawn: the body under their flanges is brought to one depth below their edges, so that the bead shows as a line of one width; then beads, wheel houses and bolts."""
    for f in k.flare:
        if f: k.skip = f.skip; k.P = lay(k.P, *under(k, f, k.line - .027))
    k.skip = ()
    k.renew()
    for end, f in enumerate(k.flare):
        if not f: continue
        k.cut(lambda x, y, z, f=f: fits(f, x, y, z)); k.M.part = 'liners'; house(k, end, f.phi, f.c, f.rL, f.net[:, -1, 1], **f.house_, tall=(f.LIP - .006, f.LIP + .105), cover=f.cover); bead(k, f, f.low)
        if f.bolts_: k.M.part = 'bolts'; bolts(k, f, *f.bolts_, r=f.screw)


def fits(f, x, y, z, inner=.013):
    """How far points of the car lie outside of an over-fender's outer edge, a little inside of it; where it stands free of the body the car stays whole up to the wheel house. Over the top nothing goes that lies further in than the panel
    reaches: a fender can dip below its own arch there (the 765LT's does, beside the hood), and taking that away left a hole."""
    a = np.degrees(np.arctan2(y - f.c[1], -(z - f.c[0]))); a = np.where(a < -90, a + 360, a); r = np.hypot(z - f.c[0], y - f.c[1]); free = step(.0005, .012, f.up); edge = (f.rE - inner) * (1 - free) + (f.rL + .022) * free; top = step(.45, .75, np.sin(np.radians(a))); far = .70 + (np.interp(a, f.deg, f.net[:, 0, 1]) - .020 - .70) * top; g = np.maximum(r - np.interp(a, f.deg, edge), (far - x) * np.where(top > 0, 1, 9)); return np.where((x > .70) & (abs(z - f.c[0]) < .75) & (a > -40) & (a < 220), g, 1.)
