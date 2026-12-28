"""Builds the Apex kit for the M4: bolt-on over-fenders and race aero, as one file.
    python tools/widebody/apex/build.py [out.bin] [--draft]      (python with bpy, scipy, embreex, pyfqmr, pypardiso; surf.py, body.py, skin.py and pack.py beside it)
Everything is drawn for the car's right side (+x; y up, -z forward, metres, origin on the ground between the axles) and mirrored. The car stands on lowered springs with it:
35 mm down, so the wheels' centres are at y = .38 here. Paint above, bare carbon below one shut line that runs around the whole car. The car's own painted panels are part of the
file too, made fair by skin.py and cut where the kit takes over, so that old and new reflect alike."""
import os, sys, time
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy  # noqa: F401 (brings mathutils)
from scipy.interpolate import LSQUnivariateSpline, RBFInterpolator
from scipy.ndimage import maximum_filter1d
from body import load, islands, own_skin, Skin
from surf import *
import skin as fairing, pack

SCRATCH = '/tmp/claude-0/s/958587818758/scratchpad/w/'; OUT = sys.argv[1] if len(sys.argv) > 1 and sys.argv[1][0] != '-' else SCRATCH + 'kits/apex.bin'; DRAFT = '--draft' in sys.argv; t0 = time.time()
AXLE, HUB = 1.4285, .38          # half the wheelbase; the wheels' middle on lowered springs, in the body's own heights
LIP = .3655                      # radius of the new openings: the tyre is .345
LINE, GAP = .262, .0015          # height of the shut line around the car, and half its width before the rounding
GAPD = .0032                     # the gap between the front fender and the door, from edge to edge
STAND = .0062                    # how high a bolted flange lies above the body
LIGHT = .30                      # how many of the fair body's triangles are kept
PAINT = 'PaintTNR_Material_004'; FLANGE = .024
# The crest of the over-fenders seen from the side, from the wheel's middle: forwards, up; the same for both ends of the car.
CREST, CREST_R = [(.411, -.40), (.411, .06), (.337, .240), (.155, .383), (-.165, .383), (-.352, .240), (-.414, .04), (-.414, -.40)], [.24, .22, .22, .22, .22, .24]

head, parts = load(); P_, N_, I_, L_ = own_skin(parts); PI = [p['mat'] for p in parts].index(PAINT)
def others(p): return p['group'] in ('body', 'window') and p['mat'] != PAINT and head['mats'][p['mat']].get('role') not in ('glass', 'lens') and p['mat'] not in ('glass', 'red_glass', 'glasswindshiled')
skin = Skin(P_, N_, I_, np.full(len(I_), PI)); M = Mesh(); SHADES = {}; print('the car: %d painted triangles, %.0f s' % (len(I_), time.time() - t0))
step = lambda a, b, x: (lambda t: t * t * t * (t * (6 * t - 15) + 10))(np.clip((x - a) / (b - a), 0, 1))
side_x = lambda z, y, far=.5: np.array([np.nan if (h := skin.ray((1.6, b, a), (-1, 0, 0), 1.6 - far)) is None else h[0][0] for a, b in zip(np.ravel(z), np.ravel(y))])


def fair(t, x, k=7, over=.0005, wide=5):
    """A long smooth curve that lies on or just outside of x, a row of measurements with holes and steps in it. Returns it and the way it leaves below it."""
    ok = np.isfinite(x)
    for _ in range(4): f = LSQUnivariateSpline(t[ok], x[ok], np.linspace(t[ok][0], t[ok][-1], k + 2)[1:-1], k=3); e = x - f(t); ok = np.isfinite(x) & (e > -max(.0015, 2.5 * np.nanmedian(abs(e[ok])))) & (e < max(.004, 5 * np.nanmedian(abs(e[ok]))))
    y = f(np.clip(t, t[np.isfinite(x)][0], t[np.isfinite(x)][-1])); w = len(t) / 16
    for _ in range(8): e = np.where(np.isfinite(x), x - y, 0); y = y + 1.15 * gaussian_filter1d(maximum_filter1d(np.clip(e + STAND * -.35, 0, .02), 2 * wide + 1), w) # wherever the body still looks out, the whole neighbourhood is raised a little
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


def shut(P, N):
    """The gap between the front fender and the door. The model's fender ends up to seven millimetres too deep there, in a wave, and the door's frame looked out through it. Now it ends flush with the door, all along one even gap, with an edge
    that is rolled in, and dark rubber behind it. The way it faces runs over from the door's own, so that a line of light crosses the gap in one stroke. Both sides of the car are alike."""
    ys = np.arange(.236, .952, .002); piece_ = np.full(len(P), -1); piece_[I_] = L_[:, None]; smooth = lambda v, s: gaussian_filter1d(v, s / .002, mode='nearest')
    def end(piece, last): # where the outer skin of a piece ends, at every height: out, along
        t = I_[L_ == piece]; f = unit(np.cross(P[t[:, 1]] - P[t[:, 0]], P[t[:, 2]] - P[t[:, 0]])); c = P[t]; k = (abs(f[:, 0]) > .55) & (c[..., 0].mean(1) > .7) & (abs(c[..., 2].mean(1) + .73) < .13); c = c[k]; out = []
        for y in ys + 1e-6:
            q = c[(c[..., 1].min(1) < y) & (c[..., 1].max(1) > y)]; a, b = q, np.roll(q, -1, 1); d = b[..., 1] - a[..., 1]; h = (y - a[..., 1]) / np.where(abs(d) < 1e-12, 1e9, d); h = (a + (b - a) * h[..., None])[(h > 0) & (h < 1)]; out.append(h[(h[:, 2] if last else -h[:, 2]).argmax()][[0, 2]] if len(h) else [np.nan] * 2)
        return np.array(out).T
    (xf, zf), (xd, zd) = end(0, True), end(3, False); ok = np.isfinite(xd) & (ys > .255) & (ys < .866); xd, zd = (w + np.interp(ys, ys[ok], (v - w)[ok]) for v, w in ((xd, xf), (zd, zf))); zd = smooth(zd, .012); own = step(.850, .895, ys); lean = np.sqrt(1 + np.gradient(zd, ys) ** 2) # (above the door it is the window's trim that it meets)
    xt = smooth(xd + .0022, .005); zt = zd - GAPD * lean; xt, zt = xt * (1 - own) + (xf - 0) * own, zt * (1 - own) + (zf + .0012) * own; print('  the fender comes %.1f to %.1f mm out to the door, %.1f to %.1f mm along' % tuple(1e3 * v for v in ((xt - xf).min(), (xt - xf).max(), (zt - .0012 - zf).min(), (zt - .0012 - zf).max())))
    at = lambda y, v: np.interp(y, ys, v); S = np.sign(P[:, :1]) * [1, 0, 0] + [0, 1, 1]; Q = P * S; k = np.flatnonzero((piece_ == 0) & (Q[:, 1] > .237) & (Q[:, 1] < .951) & (Q[:, 0] > .7) & (N[:, 0] * S[:, 0] > .5) & (Q[:, 2] > at(Q[:, 1], zf) - .11)); q = Q[k]
    def moved(q): d = at(q[:, 1], zf) - q[:, 2]; return np.stack([q[:, 0] + at(q[:, 1], xt - xf) * (1 - step(0, .062, d)), q[:, 1], q[:, 2] + at(q[:, 1], zt - .0012 - zf) * (1 - step(0, .03, d))], 1)
    h = 1e-4; J = np.stack([(moved(q + e) - moved(q - e)) / (2 * h) for e in np.eye(3) * h], 2); n = unit(np.linalg.solve(np.swapaxes(J, 1, 2), (N[k] * S[k])[..., None])[..., 0]); d = at(q[:, 1], zf) - q[:, 2]; P, N = P.copy(), N.copy(); P[k] = moved(q) * S[k]; N[k] = n * S[k]
    door = [skin.ray((1.2, a, b), (-1, 0, 0), .6) for a, b in zip(ys, zd + .013 * lean)]; good = np.array([v is not None and v[1][0] > .4 for v in door]); door = np.stack([np.interp(ys, ys[good], np.array([v[1] for v in door if v is not None and v[1][0] > .4])[:, c]) for c in range(3)], 1) # the way the door faces along its front edge
    soft = [np.stack([smooth(door[:, c], g) for c in range(3)], 1) for g in (.0025, .010)]; y = q[:, 1] + .093 * d; f = np.clip(d / .08, 0, 1)[:, None]; run = unit(sum(np.stack([np.interp(y, ys, t[:, c]) for c in range(3)], 1) * w for t, w in zip(soft, (1 - f, f)))) # it runs on over the fender, along the door's shoulder line, which softens on its way into the vent's frame
    w = step(.25, .285, q[:, 1]) * (1 - step(.755, .815, q[:, 1])) * (1 - step(.085, .11, d)); N[k] = unit(run * w[:, None] + N[k] * S[k] * (1 - w[:, None])) * S[k]
    loose = np.zeros(len(P)); loose[k] = step(.775, .805, q[:, 1]) * (1 - step(.875, .915, q[:, 1])) * (1 - step(.05, .10, d)); N = fairing.settle(P, N, I_, loose) # further up, where the door turns in below the mirror, it settles by itself
    j = np.flatnonzero(((piece_ == 1) | (piece_ == 2)) & (Q[:, 1] > .25) & (Q[:, 1] < .90) & (Q[:, 2] < at(Q[:, 1], zt) + .016) & (Q[:, 2] > at(Q[:, 1], zt) - .06)); P[j, 0] = np.minimum(Q[j, 0], at(Q[j, 1], xt) - .0105 * (1 - step(.87, .90, Q[j, 1]))) * S[j, 0] # the door's frame steps back out of the gap
    i = np.flatnonzero((ys > .245) & (ys < .885))[::3]; a = np.radians(np.linspace(0, 90, 5)); R = .0013; prof = [(R + .0004, .0002, 0.)] + [(R - R * np.sin(b), R - R * np.cos(b), b) for b in a] + [(.0003, .008, np.pi / 2)]; e = np.stack([np.stack([xt[i] - u, ys[i], zt[i] - b], 1) for b, u, _ in prof], 1); nn = np.stack([np.stack([np.full(len(i), np.cos(b)), 0 * ys[i], np.full(len(i), np.sin(b))], 1) for *_, b in prof], 1); lost = unit(soft[0][i])
    nn = unit(nn[..., :1] * lost[:, None] + nn[..., 2:] * [0, 0, 1.]); sheet(M, 'paint', e, nn); sheet(M, 'dark', np.stack([np.stack([xt[i] - .0072, ys[i], zt[i] + b], 1) for b in (-.012, .0052)], 1), np.tile([1., 0, 0], (len(i), 2, 1))); return P, N


def rest(P, N):
    """Two places where the model's own directions wander, which showed as rings and clouds in the paint: the tail between the trunk and the kit's panel, and the quarter ahead of the rear wheel, below its shoulder and above it."""
    x, y, z = abs(P[:, 0]), P[:, 1], P[:, 2]; piece_ = np.full(len(P), -1); piece_[I_] = L_[:, None]; out = (piece_ == 6) & (N[:, 2] > .5) & (x < .70) & (z > 2.2); low = np.interp(x, [0, .235, .335, .40, .60, .655, .70], [.448, .448, .480, .493, .496, .480, .452]); top = np.interp(x, [0, .37, .41, .45, .50, .55, .575, .70], [.613, .613, .622, .640, .675, .720, .745, .90]) - .006; held = np.zeros(len(P), bool); N = N.copy()
    for k in (np.flatnonzero(out & (abs(y - top + .006) < .006) & (x < .42)), np.flatnonzero(out & (abs(y - low) < .009) & (x < .62))): # what holds it above and below is itself a fair curve across the car
        T = np.stack([x[k] ** i for i in (0, 2, 4)], 1); fit = lambda v, T: T @ np.linalg.lstsq(T, v, rcond=None)[0]; r = N[k]; n = unit(np.stack([fit(r[:, 0], P[k][:, :1] * T), fit(r[:, 1], T), fit(r[:, 2], T)], 1)); f = (1 - step(.30, .40, x[k]) if y[k].min() > .55 else 1 - step(.50, .62, x[k]))[:, None]; print('    the tail\'s border: %d points, turned up to %.1f degrees' % (len(k), np.degrees(np.arccos(np.clip((n * r).sum(1), -1, 1))).max())); N[k] = unit(n * f + r * (1 - f)); held[k] = True
    N = fairing.settle(P, N, I_, out * (1 - step(.50, .66, x)), held, (piece_ == 6) & ((y > top) | (y < low - .009) | (N[:, 2] < .4))); q = (piece_ == 7) | (piece_ == 8); near = lambda k, d: cKDTree(P[k]).query(P, distance_upper_bound=d)[0] < d; crease = np.interp(z, [.9, 1., 1.1, 1.3], [.738, .758, .785, .82]); from scipy.spatial import cKDTree
    N = fairing.settle(P, N, I_, q * step(.27, .36, y) * (1 - step(crease - .045, crease - .008, y)) * (1 - step(.92, 1.08, z)), None, q & near(q & (abs(N[:, 0]) < .84), .004)); return fairing.settle(P, N, I_, q * step(crease + .035, crease + .06, y) * step(.75, .92, z) * (1 - step(1.32, 1.5, z)), None, q & near(q & (N[:, 1] > .84), .004))


CubicHermite = lambda x, t, y, d: (lambda s, h: (1 + 2 * s) * (1 - s) ** 2 * y[0] + s * (1 - s) ** 2 * h * d[0] + s * s * (3 - 2 * s) * y[1] + s * s * (s - 1) * h * d[1])((x - t[0]) / (t[1] - t[0]), t[1] - t[0])


def polar(line, c, phi):
    """Distance from c of a line drawn in (z, y), at each angle: 0 points forward, 90 degrees up."""
    d = line - c; a = np.unwrap(np.arctan2(d[:, 1], -d[:, 0])); r = np.hypot(d[:, 0], d[:, 1]); o = np.argsort(a); return CubicSpline(*[v[np.unique(a[o], return_index=True)[1]] for v in (a[o], r[o])])(phi)


class Flare:
    """The master surface of an over-fender: sections that fan out from the wheel, from the outer edge on the body over the flange, up the step to the crest,
    across the face and down to the lip. All its long lines are drawn from one crest line, set off by a distance that changes slowly, so that they run alongside each other."""
    def __init__(self, zc, wide, crestX, lipX, lift=None, over=None, reach=3., trust=(-24, 194), n=320, soft=(.036, .0075), room=0.):
        self.c = c = np.array([zc, HUB - .005]); a0, a1 = np.radians(-41), np.radians(221); self.phi = phi = np.linspace(a0, a1, n); self.deg = deg = np.degrees(phi); at = lambda r: (zc - r * np.cos(phi), c[1] + r * np.sin(phi)); self.at = at
        C = smooth_poly([(zc - f, HUB + u) for f, u in CREST], CREST_R, soft=.03); rC = polar(C, c, phi); big = gaussian_filter1d(rC, 11 / np.diff(deg)[0]); up_ = step(-25, 35, deg) * (1 - step(145, 205, deg)); rC = rC + (big - rC) * .55 * up_ # its straight runs have a slight crown
        w = gaussian_filter1d(np.interp(np.r_[deg[0] - 60:deg[0]:.5, deg, deg[-1] + .5:deg[-1] + 60:.5], *np.array(wide).T), 9 / np.diff(deg)[0])[120:120 + n]; C = np.stack(at(rC), 1); t = unit(np.gradient(C, axis=0)); out = np.stack([-t[:, 1], t[:, 0]], 1); out *= np.sign((out * (C - c)).sum(1, keepdims=True)); rF, rE = (polar(C + out * d[:, None], c, phi) for d in (w - FLANGE, w))
        ground = (LIP + .004) / np.maximum(abs(np.cos(phi)), .5); rL = np.where(np.sin(phi) >= 0, LIP + .004 * np.cos(phi) ** 4 + room * step(.2, .85, np.sin(phi)), np.minimum(ground, .6)); rL = gaussian_filter1d(rL, 5)
        up = lift(deg) if lift else np.zeros(n); k = np.clip(up / .04, 0, 1); low = lambda z, y: (z, np.where((phi > np.pi) & (zc < 0), np.maximum(y, .24), y)) # behind the front wheel the body curls under, low down: the panel stands straight there
        self.own = own = [side_x(*low(*at(r)), far=.80) for r in (rE + .001, rF)]; bE = follow(deg, own[0], reach, trust); d = own[1] - own[0]; d[(up > 0) | (abs(d) > .09)] = np.nan; ok = np.isfinite(d)
        lean = LSQUnivariateSpline(deg[ok], gaussian_filter1d(d[ok], 6), np.linspace(deg[ok][0], deg[ok][-1], 6)[1:-1], k=3)(np.clip(deg, deg[ok][0], deg[ok][-1])); bF = bE + lean; stand = gaussian_filter1d(STAND * np.sqrt(1 + (lean / FLANGE) ** 2), 6) # the flange leans as the body does, on the whole, and stands off it squarely, which sideways is more where the body slopes
        if over: # from here to there the panel stands free of the body, and the line runs on in one sweep
            for b in (bE, bF): i, j = np.searchsorted(deg, over); b[i:j] = CubicHermite(deg[i:j], deg[[i, j]], b[[i, j]], [(b[i] - b[i - 6]) / (deg[i] - deg[i - 6]), 0])
        xC, xL = crestX(deg), lipX(deg); xE = bE + stand + up
        straight = xE + (xC - xE) * (rE - rF) / (rE - rC); xF = (bF + stand) * (1 - k) + straight * k; self.rE, self.rF, self.rC, self.rL, self.up, self.xF = rE, rF, rC, rL, up, xF
        K = [np.stack([a, b], 1) for a, b in ((rE, xE), (rF, xF), (rC, xC), (rL, xL))]; self.net = section(K, [soft[0], soft[1]], round_=14); r, x = self.net[..., 0], self.net[..., 1]
        self.S = Surf(np.stack([x, c[1] + r * np.sin(phi)[:, None], zc - r * np.cos(phi)[:, None]], 2)); t = self.S.normal([[n / 2, self.S.nv - 2]])[0]; self.S.flip = t[0] < 0; self.top = self.S.nv - 1
        arc = np.concatenate([np.zeros((n, 1)), np.cumsum(np.linalg.norm(np.diff(self.net, axis=1), axis=2), 1)], 1); arc -= arc[:, -1:]; f = RectBivariateSpline(np.arange(n), np.arange(self.S.nv), arc, kx=1, ky=1, s=0); self.cloth = lambda q: np.stack([f.ev(q[:, 0], q[:, 1]), self.S.at(q)[:, 1]], 1) # on the upright legs the threads run level and upright
    def level(self, y, end):
        """The line at one height across the front (0) or the rear (1) leg, from the outer edge to the lip. y may be a function of z."""
        v = np.linspace(0, self.top, 160); u = np.linspace(0, self.S.nu - 1, 1600); half = u[u < self.S.nu * .5] if end == 0 else u[u > self.S.nu * .5][::-1]; out = []
        for b in v:
            p = self.S.at(np.stack([half, np.full(len(half), b)], 1)); f = p[:, 1] - (y(p[:, 2]) if callable(y) else y); i = max(np.argmax(f > 0), 1); t = f[i - 1] / (f[i - 1] - f[i]); out.append([half[i - 1] + (half[i] - half[i - 1]) * t, b])
        return np.array(out)
    def rows(self, step_): return np.linspace(0, self.S.nu - 1, int(round((self.S.nu - 1) / step_)) + 1)
    def lines(self): return np.unique(np.r_[np.arange(0, self.S.nv, 2), self.S.nv - 1])
    def wall(self, lip=.034, edge=.0036, r=.0017, rl=.0032, foot=None):
        """Edges are thin where they lie on the body, and turn far in at the wheel, but not above it, so that the tire can rise past them on its springs; the feet's lower ends are rounded over."""
        def f(p):
            d = np.hypot(p[:, 2] - self.c[0], p[:, 1] - self.c[1]); a = np.arctan2(p[:, 1] - self.c[1], -(p[:, 2] - self.c[0])); a = np.where(a < -np.pi / 2, a + 2 * np.pi, a); near = d - np.interp(a, self.phi, self.rL) < .0006; way = np.where(near[:, None], [[-1., 0, 0]], np.nan); lip_ = lip - (lip - .011) * step(-.05, .45, np.sin(a)); deep, rr = np.where(near, lip_, edge), np.where(near, rl, r)
            if foot is not None: k = 1 - step(foot + .003, foot + .016, p[:, 1]); way = np.where(k[:, None] > .02, [[-1., 0, 0]], way); deep = deep + (lip - deep) * k; rr = rr + (.007 - rr) * k
            return deep, way, rr
        return f
    def z_at(self, end, y):
        """Where its outer edge lies along the car, at heights y."""
        k = self.deg < 90 if end == 0 else self.deg > 90; z, h = (v[k] for v in self.at(self.rE)); o = np.argsort(h); return np.interp(y, h[o], z[o])


def upper(f, lo=LINE):
    a, b = f.level(lo + GAP, 0), f.level(lo + GAP, 1); u0, u1 = a[0, 0], b[0, 0]; e0, e1 = a[-1, 0], b[-1, 0]; return np.concatenate([np.stack([np.linspace(u0, u1, 400), np.zeros(400)], 1), b[1:-1], np.stack([np.linspace(e1, e0, 400), np.full(400, f.top)], 1), a[1:-1][::-1]])


def lower(f, end, foot, lo=LINE):
    a, b = f.level(lo - GAP, end), f.level(foot, end); return np.concatenate([a, np.stack([np.linspace(a[-1, 0], b[-1, 0], 40)[1:-1], np.full(38, f.top)], 1), b[::-1], np.stack([np.linspace(b[0, 0], a[0, 0], 40)[1:-1], np.zeros(38)], 1)])


def footed(f, end, foot):
    """The outline of a fender's foot: close corners where it meets the paint, wide ones at the bottom."""
    low = lambda q: f.S.at(q[None])[0, 1] < (foot + LINE) / 2; return rounded(f.S, rounded(f.S, lower(f, end, foot), .014, 25, 9, leave=lambda q: not low(q)), .0035, 25, 5, leave=low)


FLAT = Surf(np.stack([*np.meshgrid(np.linspace(-3, 3, 7), np.linspace(-3, 3, 7), indexing='ij'), np.zeros((7, 7))], 2))
soften = lambda p, R, a=15: rounded(FLAT, np.asarray(p, float) + 3, R, a, 15) - 3 # an outline in its own plane, with its corners rounded


def slots(f, quads, R=.006):
    """Openings through a panel, each drawn as four corners in side view."""
    return [rounded(f.S, f.S.find(np.concatenate([q[i] + (q[(i + 1) % 4] - q[i]) * np.linspace(0, 1, 12)[:-1, None] for i in range(4)]), (2, 1)), R, 40, 9) for q in map(np.asarray, quads)]
rolled = lambda deep, r=.0032: (lambda p: (deep, None, r)) # an opening's edge, turned in softly


def behind(f, box, d1=.012, d2=.03):
    """A sheet of mesh behind part of a panel, and darkness behind that. box: from and to, in the net's own numbers."""
    u, v = np.meshgrid(np.linspace(box[0], box[1], 26), np.linspace(box[2], box[3], 14), indexing='ij'); g = np.stack([u.ravel(), v.ravel()], 1); P, N = f.S.at(g), f.S.normal(g)
    for d, mat in ((d1, 'mesh'), (d2, 'dark')): sheet(M, mat, (P - N * d).reshape(26, 14, 3), N.reshape(26, 14, 3), f.cloth(g).reshape(26, 14, 2))


# ---------------------------------------------------------------- the car's own panels, first of all
M.part = 'door gap'; print('panels'); P_, N_ = shut(P_, N_); N_ = rest(P_, N_)
x, y, z = abs(P_[:, 0]), P_[:, 1], P_[:, 2]; P_ = P_ + np.sign(P_[:, :1]) * [1, 0, 0] * (.0019 * step(2.05, 2.15, z) * (1 - step(2.27, 2.33, z)) * step(.25, .29, y) * (1 - step(.64, .70, y)) * step(.80, .85, x))[:, None] # the black insert of the air slot in the rear bumper touched the paint from behind, and came through it as a dashed line
skin = Skin(P_, N_, I_, np.full(len(I_), PI))

# ---------------------------------------------------------------- the front over-fender
M.part = 'front flare'; print('front')
front = Flare(-AXLE, [(-90, .066), (10, .064), (50, .046), (80, .037), (100, .041), (114, .066), (128, .135), (143, .185), (157, .150), (172, .102), (190, .084), (270, .086)], lambda d: 1.052 + .014 * step(0, 100, d) - .004 * step(150, 215, d), lambda d: 1.050 + .018 * step(0, 100, d) - .003 * step(150, 215, d), lift=lambda d: .044 * step(143, 208, d), over=(127, 200), reach=4.4, room=.0045) # (braking hard, the nose comes down 26 mm: the lip above the tire leaves room for that)
rows = front.rows(3); louvre = slots(front, [[(a, y), (b, y - .012), (b + .010, y + .001), (a - .006, y + .014)] for y, a, b in ((.752, -1.180, -1.004), (.725, -1.147, -1.020), (.698, -1.108, -1.040))]); see = lambda P: P[:, 2] > -1.13
panel(M, 'paint', front.S, [rounded(front.S, upper(front), .005, 25, 9)] + louvre, rows, front.lines(), hem=0, wall=[front.wall()] + [rolled(.0065, .0026)] * len(louvre), back='dark', backs=see)
q = np.concatenate(louvre); behind(front, (q[:, 0].min() - 3, q[:, 0].max() + 3, q[:, 1].min() - .5, q[:, 1].max() + .5), .0095, .0145); front.S.uv = front.cloth; FOOT = .128
for end in (0, 1): panel(M, 'carbon', front.S, [footed(front, end, FOOT)], rows, front.lines(), hem=0, wall=front.wall(foot=FOOT), back='dark', backs=see)

# ---------------------------------------------------------------- the rear over-fender
M.part = 'rear flare'; print('rear')
rear = Flare(AXLE, [(-90, .22), (-10, .185), (8, .145), (32, .088), (58, .064), (90, .062), (118, .063), (140, .084), (165, .136), (182, .142), (270, .143)], lambda d: 1.062 + .012 * step(10, 95, d) - .012 * step(115, 205, d), lambda d: 1.066 + .012 * step(10, 95, d) - .014 * step(115, 205, d), trust=(-7, 193))
rows = rear.rows(3); gills = slots(rear, [[(1.866, y), (1.930 - .016 * k, y + .012), (1.924 - .016 * k, y + .036), (1.860 - .008 * k, y + .024)] for k, y in enumerate((.335, .390, .445))]); panel(M, 'paint', rear.S, [rounded(rear.S, upper(rear), .005, 25, 9)] + gills, rows, rear.lines(), hem=0, wall=[rear.wall()] + [rolled(.010, .0036)] * len(gills))
q = np.concatenate(gills); behind(rear, (q[:, 0].min() - 4, q[:, 0].max() + 4, q[:, 1].min() - .5, q[:, 1].max() + .5), .0145, .026); rear.S.uv = rear.cloth
for end, foot in ((0, FOOT), (1, .180)): panel(M, 'carbon', rear.S, [footed(rear, end, foot)], rows, rear.lines(), hem=0, wall=rear.wall(foot=foot))

# The body under the flanges is brought to one depth below their edges: the bead that seals them then shows as a line of one width all the way round.
def under(f, low, out=.0035):
    """How far the body has to come to lie STAND below a flange's outer edge: for each point of the edge, and each side of the car."""
    k = np.stack([np.arange(len(f.phi)), np.zeros(len(f.phi))], 1); p, n = f.S.at(k), f.S.normal(k); o = unit(np.cross(unit(np.gradient(p, axis=0)), n)); o *= np.sign((o * (p - [0, f.c[1], f.c[0]]) * [0, 1, 1]).sum(1, keepdims=True)); free = 1 - step(.0002, .006, f.up)
    def want(s):
        h = [skin.ray((a + n_ * .04) * [s, 1, 1], -n_ * [s, 1, 1], .075) if a[1] > low else None for a, n_ in zip(p + o * out, n)]; e = np.array([np.nan if q is None else (a - q[0] * [s, 1, 1]) @ n_ for q, a, n_ in zip(h, p + o * out, n)]) - STAND; ok = np.isfinite(e) & (abs(e) < .012); e = np.interp(np.arange(len(e)), np.flatnonzero(ok), e[ok]); print('  the body comes %.1f to %.1f mm towards the flange' % (1e3 * (e * free)[ok].min(), 1e3 * (e * free)[ok].max())); return gaussian_filter1d(e, 3.) * free
    return p, n, want
for f in (front, rear): P_ = lay(P_, *under(f, .235))
skin = Skin(P_, N_, I_, np.full(len(I_), PI))

# ---------------------------------------------------------------- the room the tires need. The game turns a front wheel about the place where the car's own wheel stood, and this one stands further out, so its shoulders swing wide
SHOULDER = np.array([(0, .3452), (.084, .345), (.111, .344), (.124, .340), (.130, .336), (.137, .3285), (.140, .314), (.141, .293), (.139, .262)]) # the lab's tire, half of it: from the middle of its tread to its side
def room(P, end, steer=0., lift=0., low=0., camber=1.6):
    """How far points of the car, right side, lie from the tire: negative inside it. end: 0 front, 1 rear; steer in radians, lift: how far the wheel has come up on its springs, low: how much lower it stands at stock height."""
    half = SHOULDER + [(.023 if end else 0), 0]; half[0, 0] = 0; c, a = np.radians(camber), steer; q = P - [.822, HUB - low + lift, (-AXLE, AXLE)[end]]; q = np.stack([q[:, 0] * np.cos(a) - q[:, 2] * np.sin(a), q[:, 1], q[:, 0] * np.sin(a) + q[:, 2] * np.cos(a)], 1) - [(.095, .081)[end], 0, 0]
    x, r = abs(q[:, 0] * np.cos(c) + q[:, 1] * np.sin(c)), np.hypot(q[:, 1] * np.cos(c) - q[:, 0] * np.sin(c), q[:, 2]); g = np.stack([x, r], 1); out = np.full(len(P), 9.); deep = np.full(len(P), -9.)
    for u, v in zip(half[:-1], half[1:]): d = v - u; t = np.clip((g - u) @ d / (d @ d), 0, 1); out = np.minimum(out, np.linalg.norm(g - u - t[:, None] * d, axis=1)); n = np.array([-d[1], d[0]]) / np.linalg.norm(d); deep = np.maximum(deep, (g - u) @ n)
    return np.where(deep < 0, np.maximum(deep, -out), out)
STATES = ([(a, 0., l) for a in np.linspace(-.62, .62, 25) for l in (0., .035)] + [(a, .025, 0.) for a in np.linspace(-.3, .3, 9)], [(0., 0., .035), (0., 0., 0.), (0., .0125, 0.), (0., .025, 0.)]) # turned from lock to lock standing, lowered and not, and 25 mm up its springs
least = lambda P, end: np.min([room(P, end, *s) for s in STATES[end]], 0)

M.part = 'liners'
# ---------------------------------------------------------------- inside the arches, and the seal under the flanges
for f, low in ((front, .15), (rear, .2)):
    # a wheel house of our own in place of the car's: from the lip in to the inner wall, and as wide everywhere as the tire needs it
    end = int(f is rear); phi, c = f.phi, f.c; xl = f.net[:, -1, 1]; mk = lambda r, x: np.stack([x, c[1] + r * np.sin(phi), c[0] - r * np.cos(phi)], 1); depth = np.r_[.012, .03, .05, .07, np.linspace(.10, .54, 13)]; tall = np.arange(.36, .47, .002); G = []
    for d in depth: x = np.maximum(xl - d, .52); free = np.stack([least(mk(np.full(len(phi), r), x), end) for r in tall], 1); G.append(tall[(free > .009)[:, ::-1].cumprod(1)[:, ::-1].argmax(1)])
    need = np.array(G).T; print('  the tire needs up to %.0f mm of radius, at the lip %.0f' % (1e3 * need.max(), 1e3 * need[c[1] + need[:, 0] * np.sin(phi) > .13, 0].max())); w = maximum_filter1d(maximum_filter1d(need, 13, axis=0), 3, axis=1); r = np.maximum(gaussian_filter1d(gaussian_filter1d(w, 4, axis=0), .7, axis=1), (f.rL + .0045)[:, None] + .006 * step(0, .1, depth)); r[:, 0] = f.rL + .0045
    X = np.maximum(xl[:, None] - depth, .52); g = np.stack([mk(r[:, k], X[:, k]) for k in range(len(depth))] + [mk(np.full(len(phi), .30), X[:, -1])], 1); keep = g[:, :, 1].min(1) > (.114, .152)[end]; sheet(M, 'dark', g[keep][::3, :-1], flip=True); sheet(M, 'dark', g[keep][::3, -2:], np.tile([1., 0, 0], (len(g[keep][::3]), 2, 1)))
    on = (f.up < .006) & (c[1] + f.rE * np.sin(phi) > low); pE, nE = (g(np.stack([np.arange(len(phi)), np.zeros(len(phi))], 1)) for g in (f.S.at, f.S.normal)); t = unit(np.gradient(pE, axis=0)); o = unit(np.cross(t, nE)); o *= np.sign((o * (pE - [0, c[1], c[0]]) * [0, 1, 1]).sum(1, keepdims=True)) # the bead: a rubber lip of one width that looks out from under the flange all around and closes the gap below it
    lipline = [(-.003, -.0022), (.0012, -.0022), (.0026, -.0027), (.0034, -.0038), (.0036, -.0052), (.0036, -.020)]; high = .0019 * step(.45, .85, np.sin(phi))[:, None]; bead = np.stack([pE + o * a + nE * (b + high * (a > 0)) for a, b in lipline], 1); # (over the top one looks at it from below, past the flange's own edge)
    loft(M, 'rubber', bead[on], us=np.linspace(0, on.sum() - 1, max(8, on.sum() // 3)), flip=Surf(bead[on]).normal([[20, 2]])[0][0] < 0)


def bolts(f, lo, hi, n, off=.0125):
    """Bolts along a flange, evenly spaced and all at one distance from its edge. lo, hi: angles of the first and the last."""
    z, y = f.at(polar(np.stack(f.at(f.rE), 1), f.c, f.phi)); p = np.stack([z, y], 1); t = unit(np.gradient(p, axis=0)); o = np.stack([t[:, 1], -t[:, 0]], 1); o *= np.sign((o * (f.c - p)).sum(1, keepdims=True)); p = p + o * off; s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    for a in np.linspace(*np.interp([lo, hi], f.deg, s), n): q = f.S.find(np.array([[np.interp(a, s, p[:, 0]), np.interp(a, s, p[:, 1])]]), (2, 1)); bolt(M, f.S.at(q)[0], f.S.normal(q)[0])


# The height of the shut line at the nose: low across the face, and behind the intakes it climbs to join the line around the car.
liptop = lambda x: .2015 - .0145 * step(.27, .40, x) + .0735 * step(.880, .962, x)
# The opening behind the front wheel, from the side (along the car, up): a clean cut in place of the model's own, a little larger all around.
VENT_REAR = [(.293, -.800), (.37, -.818), (.45, -.834), (.55, -.849), (.64, -.856), (.70, -.856), (.79, -.850)]
VENT = smooth_poly(np.array([(-1.05, .79), (-.850, .79), (-.856, .70), (-.856, .64), (-.849, .55), (-.834, .45), (-.818, .37), (-.800, .293), (-.925, .293), (-1.000, .50), (-1.080, .79), (-1.05, .79)]), [.030, .4, .4, .4, .4, .4, .022, .020, .4, .05], step=.002, soft=.004)[:-1]
M.part = 'bolts'; bolts(front, -5, 121, 7); bolts(rear, 1, 187, 10)
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'aero.py')).read()) # carbon: sills, splitter, tail, wing

# ---------------------------------------------------------------- what comes off the car
print('cutting'); CUT = {}
def off(mat, rule):
    """Marks triangles of one of the car's own parts. rule(points of its pieces: low corner, high corner) for whole pieces, or a mask."""
    i = next(i for i, p in enumerate(parts) if p['group'] == 'body' and p['mat'] == mat); p = parts[i]; c = p['pos'][p['idx']]; m = CUT.setdefault((i, ''), np.zeros(len(c), bool)); lab = islands(p['pos'], p['idx'])
    for k in np.unique(lab): v = c[lab == k].reshape(-1, 3); m[lab == k] |= bool(rule(v.min(0), v.max(0)))
    return i, c, m
off('Base_Material1.001', lambda a, b: a[2] > 1.7 and b[0] > .9 or a[2] > -1.25 and b[2] < -.8 and b[1] < .8) # the soft diffuser, the vents behind the front wheels
off('LightA_Material1', lambda a, b: a[2] > 2.0 and b[1] < .39); off('Coloured_Material_004', lambda a, b: a[2] > 2.24 and a[1] > .98 and b[1] < 1.04 and b[0] - a[0] > 1.1) # the exhaust pipes, the black lip on the trunk
off('BadgeA_Material1', lambda a, b: min(abs(a[0]), abs(b[0])) > .8 and b[2] < -.7); lamp_i, lamp_c, m = off('wmit_red', lambda a, b: True) # badges on the old vents; the rain light, which moves
for mat in ('Base_Material1', 'glass'): off(mat, lambda a, b: a[2] > 2.4 and max(b[0], -a[0]) < .06 and b[1] < .40) # what the rain light sat in
i, c, m = off('dark', lambda a, b: a[2] > 2.1 and b[1] < .37); x, y, z = abs(c[..., 0]), c[..., 1], abs(c[..., 2]); m |= (c[..., 2].min(1) > 1.93) & (x.max(1) < .46) & (y.max(1) < .44) | (y.min(1) < .15) & (x.mean(1) > .48) & (z.mean(1) < 1.85) & (z.mean(1) > 1.0) # a beam behind the diffuser, and flaps of the old liners that hung below the body
r = np.hypot(z - AXLE, y - .375); m |= (x.max(1) > .56) & (x.min(1) > .50) & (r.min(1) > .30) & (r.max(1) < .43) # the old wheel houses: the kit has its own, wide enough for its wheels to turn in
for mat, far_ in (('dark', .006), ('Base_Material1.001', .006), ('GrilleNoAlpha9A_Material1', .006), ('EngineA_Material1', .035)): # and whatever else the tires would touch: ducts and black backs of the bumper
    i, c, m = off(mat, lambda a, b: False); q = np.concatenate([c, c.mean(1, keepdims=True), (c + np.roll(c, 1, 1)) / 2], 1) * [1, 1, 1]; q[..., 0] = abs(q[..., 0]); k = np.flatnonzero((q[..., 0].max(1) > .6) & (np.hypot(abs(q[..., 2]) - AXLE, q[..., 1] - HUB).min(1) < .5)); g = np.min([least(q[k].reshape(-1, 3), e).reshape(len(k), -1).min(1) for e in (0, 1)], 0); m[k[g < far_]] = True; print('  %s: %d triangles go for the tires' % (mat, (g < far_).sum()))
i, c, m = off('EngineA_Material1', lambda a, b: False); q = c.mean(1); m |= (abs(q[:, 0]) > .55) & (q[:, 1] > .60) & (q[:, 1] < .83) & (q[:, 2] > -1.13) & (q[:, 2] < -.78) | (abs(q[:, 0]) > .45) & (np.hypot(q[:, 2] + AXLE, q[:, 1] - HUB) < .43) # a bracket that caught the light behind the front vents, and what hung into the wheel houses
CUT[PI, ''] = np.ones(len(parts[PI]['idx']), bool); parts_off = {i: m for (i, _), m in CUT.items()}
for mat, rule in (('BadgeA_Material1', lambda a, b: a[2] > 2.2 or b[2] < -2), ('Coloured_Material_004', lambda a, b: a[2] > 2.3 and a[1] > .87 and b[1] < .99 and b[0] < .3 and b[0] - a[0] < .2)): # the maker's badges, nose and tail
    i = next(i for i, p in enumerate(parts) if p['group'] == 'body' and p['mat'] == mat); p = parts[i]; lab = islands(p['pos'], p['idx']); c = p['pos'][p['idx']]; w = np.zeros(len(c), bool)
    for k in np.unique(lab): v = c[lab == k].reshape(-1, 3); w[lab == k] = rule(v.min(0), v.max(0))
    CUT[i, 'plain'] = w

# The painted panels are cut where the kit covers them, a little inside its edges, and opened up for the wider wheels.
x, y, z = abs(P_[:, 0]), P_[:, 1], P_[:, 2]; g = np.full(len(P_), 1.); outside = x > .70
for f in (front, rear):
    a = np.degrees(np.arctan2(y - f.c[1], -(z - f.c[0]))); a = np.where(a < -90, a + 360, a); r = np.hypot(z - f.c[0], y - f.c[1]); free = step(.0005, .012, f.up); inner = (f.rE - .013) * (1 - free) + np.maximum(f.rL + .022, 0) * free; q = r - np.interp(a, f.deg, inner); g = np.where(outside & (abs(z - f.c[0]) < .75), np.minimum(g, np.where((a > -40) & (a < 220), q, 1.)), g)
g = np.where((z < -1.80), np.minimum(g, y - (liptop(x) - .009)), g); g = np.where((z > 1.93) & (x > .72), np.minimum(g, y - (LINE + GAP + .0015)), g); g = np.where((abs(z) < 1.0) & (x > .6), np.minimum(g, y - .268), g); g = np.where((z > 2.10) & (x > .72) & (x < .82), np.minimum(g, y - .306), g); r = np.hypot(abs(z) - AXLE, y - .375); g = np.where((x > .53) & ((x < .80) & (y > .3) & (r < .42) | (x < .95) & (y < .50) & (r < .436) & (z > -AXLE) & (z < 0)), -1., g) # (bits of the inner fenders that hung into the wheel houses)
g = np.where((z < -1.8) & (x > .27) & (x < .70), np.minimum(g, y - (intake(x, np.maximum(z, np.interp(x, lipz[:, 0], lipz[:, 1]) + .016)) - .005)), g) # the ledges in the intakes give way to the ramp
k = np.flatnonzero((x > .78) & (z < -.70) & (z > -1.2) & (y > .2) & (y < .9)); from scipy.spatial import cKDTree; from surf import inside; q = np.stack([z[k], y[k]], 1); d = cKDTree(VENT).query(q)[0]; g[k] = np.minimum(g[k], np.where(inside(q, VENT), -d, d) - .0035)
P1, N1, I1 = P_, N_, I_; body = [fairing.clip((P1, N1, I1[L_ == k]), g) for k in range(L_.max() + 1)]

kit = M.done()
def whole(): # everything that is there to be looked at or to cast shade, both sides: (points, triangles)
    bare = lambda i, p: p['idx'][~(parts_off.get(i, False) | CUT.get((i, 'plain'), False))] if i in parts_off or (i, 'plain') in CUT else p['idx']; out = [(p['pos'], bare(i, p)) for i, p in enumerate(parts) if others(p)] + [(w[1], w[4]) for w in WHOLE]
    for k, e in kit.items():
        if isinstance(k, tuple) and k[1]: continue # (the wing or the tail: neither may leave its shade on the car for the other)
        for s in (1, -1): out.append((e['P'] * [s, 1, 1], e['I']))
    return out
eyes = ((-.38, 1.12, 0.), (0, 1.1, .4), (.38, 1.12, 0.), (-.38, 1.1, .9)); s = fairing.scene(whole() + [(p, i) for p, n, i in body]); keep = []; RINGS = []; print('  painted triangles after cutting:', sum(len(i) for *_, i in body))
for k, (p, n, i) in enumerate(body):
    if len(i) == 0: continue
    if p[i][..., 2].max() < -2.1 and abs(p[i][..., 0]).max() < .05 and p[i][..., 1].min() > .63: RINGS.append((p, n, i)); continue # the painted ring around the badge on the nose goes when the badge does; the panel below it is whole
    i = i[fairing.seen(s, p, i, eyes, 60 if DRAFT else 140)]
    if len(i) == 0: continue
    u, j = np.unique(i, return_inverse=True); keep.append((p[u], n[u], j.reshape(-1, 3)))
LINING = []
for p, n, i in keep: # the bumper is one skin: where its inside shows through the grille and the intakes it is lined with black
    i = i[(p[i][..., 2].max(1) < -1.55) & (p[i][..., 1].min(1) < .80)]
    if len(i) < 1000: continue
    i = i[fairing.inner(s, p, n, i, 100 if DRAFT else 1500, rings=5)]
    if len(i): i = i if DRAFT else fairing.lighter(p, np.c_[n, 0 * n[:, 0]], i, .15, .05); u, j = np.unique(i, return_inverse=True); j = j.reshape(-1, 3); LINING.append(len(WHOLE)); WHOLE.append(('dark', p[u] - n[u] * .0016, -n[u], None, j[:, ::-1])); print('  black behind the bumper: %d triangles' % len(j))
for mat in ('EngineA_Material1', 'dark', 'Base_Material1.001', 'Base_Material1'): # what nobody can see goes too: thin parts right under the hood showed through it as rows of specks, and the engine alone is as many triangles as half the kit
    i = next(i for i, p in enumerate(parts) if p['group'] == 'body' and p['mat'] == mat); p = parts[i]; m = CUT.setdefault((i, ''), np.zeros(len(p['idx']), bool)); parts_off[i] = m; k = np.flatnonzero(~m); m[k[~fairing.seen(s, p['pos'], p['idx'][k], eyes, 40 if DRAFT else 140, .10, 1)]] = True; print('  %s: %d of %d triangles stay' % (mat, (~m).sum(), len(m)))
o = np.cumsum([0] + [len(k[0]) for k in keep]); FAIR = [len(k[2]) > 3000 for k in keep]; BODY = tuple(np.concatenate([k[j] + (o[i] if j == 2 else 0) for i, k in enumerate(keep)]) for j in range(3)); print('  the car\'s own panels: %d triangles, %.0f s' % (len(BODY[2]), time.time() - t0))


# ---------------------------------------------------------------- out: mirrored, soft shadows baked in
def write():
    th = np.linspace(0, 2 * np.pi, 49)[:-1]; ring = lambda r, x, z: np.stack([np.full(48, x), HUB + r * np.sin(th), z + r * np.cos(th)], 1); a = np.arange(48); b = (a + 1) % 48; wheels = []
    for z in (-AXLE, AXLE):
        for s in (1, -1): V = np.concatenate([ring(.345, s * 1.04, z), ring(.345, s * .76, z), ring(.26, s * 1.03, z), ring(.26, s * .80, z)]); wheels.append((V, np.concatenate([np.stack([a + p, b + p, b + q], 1).tolist() + np.stack([a + p, b + q, a + q], 1).tolist() for p, q in ((0, 48), (0, 96), (96, 144), (48, 144))])))
    s = fairing.scene(whole() + [(BODY[0], BODY[2])] + wheels); sky = (lambda P, N: np.ones(len(P))) if DRAFT else (lambda P, N: fairing.light(s, P, N)); out = []; u = lambda P, N, I, S, U=None: (lambda k, j: (P[k], N[k], j.reshape(-1, 3), S[k], None if U is None else U[k]))(*np.unique(I, return_inverse=True))
    near = Skin(np.concatenate([e['P'] * [q, 1, 1] for k, e in kit.items() if k in ('paint', 'carbon', 'rubber') for q in (1, -1)]), None, np.concatenate([i + o for (i, o) in (lambda L: zip([i for _, i in L], np.cumsum([0] + [len(p) for p, _ in L])))([(e['P'], e['I']) for k, e in kit.items() if k in ('paint', 'carbon', 'rubber') for q in (1, -1)])]), None)
    for (P, N, I), big in zip(keep, FAIR):
        S = sky(P, N)
        if big and not DRAFT: S = fairing.calm(P, I, S, 14, np.array([near.tree.find_nearest(p, .022)[0] is not None for p in P.tolist()])); I = fairing.lighter(P, np.concatenate([N, S[:, None]], 1), I, LIGHT)
        P, N, I, S, _ = u(P, N, I, S); out.append(dict(P=P, N=N, I=I, S=S))
    o = np.cumsum([0] + [len(p['P']) for p in out]); out = [dict(mat='paint', U=None, I=np.concatenate([p['I'] + a for p, a in zip(out, o)]), **{k: np.concatenate([p[k] for p in out]) for k in 'PNS'})]
    for k, e in kit.items():
        mat, choice = k if isinstance(k, tuple) else (k, ''); P, N, I, U = e['P'], e['N'].copy(), e['I'], np.concatenate([e['U'], e['F']], 1) if mat in ('carbon', 'mesh') else None; N[abs(P[:, 0]) < 1e-6, 0] = 0; N = unit(N); S = sky(P, N) if mat != 'contact' else SHADES[choice].reshape(-1)
        if mat in ('paint', 'carbon') and not DRAFT: S = fairing.calm(P, I, S, 2)
        if mat in ('paint', 'carbon', 'metal', 'steel', 'dark') and not DRAFT: I = fairing.lighter(P, np.concatenate([N, S[:, None]], 1), I, dict(paint=.6, carbon=.55, metal=.45, steel=.6, dark=.6)[mat], U=None if U is None else U[:, :2]); P, N, I, S, U = u(P, N, I, S, U)
        both = lambda v: np.concatenate([v, v * [-1, 1, 1]]); out.append(dict(mat=mat, set=choice, P=both(P), N=both(N), U=None if U is None else np.concatenate([U[:, :2], U[:, 2:]]), I=np.concatenate([I, I[:, ::-1] + len(P)]), S=np.concatenate([S, S])))
    for P, N, I in RINGS: P, N, I, S, _ = u(P, N, I, np.ones(len(P))); out.append(dict(mat='paint', set='badge', P=P, N=N, U=None, I=I, S=S))
    for k, (mat, P, N, U, I) in enumerate(WHOLE): out.append(dict(mat=mat, P=P, N=N, U=None, I=I, S=sky(P, N), lining=k in LINING))
    q = parts[lamp_i]; out.append(dict(mat='wmit_red', P=q['pos'] + [0, 0, LZ], N=q['nor'], U=None, I=q['idx'], S=np.ones(len(q['pos'])))); cuts = [(i, c, m) for (i, c), m in CUT.items()]; total, size = pack.write(OUT, out, cuts, dict(v=1, id='apex', name='Apex', car='m4', low=.035)); print({k: 2 * v for k, v in M.count.items()}); print(OUT, 'triangles', total, {(o['mat'], o.get('set')): len(o['I']) for o in out}, 'bytes', size, 'the car loses', sum(int(m.sum()) for (i, c), m in CUT.items() if not c), '%.0f s' % (time.time() - t0))
    if DRAFT: return
    far = [] # a light version for cars further off: no bolts, a quarter of the triangles
    for p in out:
        if p['mat'] in ('bolt', 'washer', 'contact') or p.get('lining'): continue # (the bumper's lining would come out through the coarser panels)
        if p['mat'] == 'dark': on = np.array([near.tree.find_nearest(q, .0045)[0] is not None for q in p['P'].tolist()]); p = {**p, 'I': p['I'][~on[p['I']].all(1)]} # panels need no backs there, and coarser ones would come out through their fronts
        if p['mat'] not in ('mesh', 'wmit_red', 'gloss'): I = fairing.lighter(p['P'], np.concatenate([p['N'], p['S'][:, None]], 1), p['I'], .36 if p['mat'] == 'carbon' else .30 if 'set' in p else .18, .25, U=p.get('U')); P, N, I, S, U = u(p['P'], p['N'], I, p['S'], p.get('U')); p = {**p, 'P': P, 'N': N, 'I': I, 'S': S, 'U': U}
        if len(p['I']): far.append(p)
    print('far:', *pack.write(OUT.replace('.bin', '-far.bin'), far, cuts, dict(v=1, id='apex', name='Apex', car='m4', low=.035, far=True)))


if not {'--view', '--check'} & set(sys.argv): write()


def check():
    """Turns the wheels and lifts them on their springs, and says for every material how near the tire comes: millimetres, negative inside."""
    def dots(P, I, h=.004): # points all over some triangles, no further apart than h
        t = P[I]; n = np.ceil(np.linalg.norm(t - np.roll(t, 1, 1), axis=2).max(1) / h).astype(int); out = []
        for k in np.unique(n): a, b = np.meshgrid(np.arange(k + 1), np.arange(k + 1)); q = (a + b <= k); w = np.stack([a[q], b[q], k - a[q] - b[q]], 1) / k; out.append((w @ t[n == k]).reshape(-1, 3))
        return np.concatenate(out)
    things = [((k if isinstance(k, str) else k[0]), e['P'], e['I']) for k, e in kit.items() if not isinstance(k, tuple)] + [("car's paint", *[BODY[0], BODY[2]])] + [("car's " + p['mat'], p['pos'], p['idx'][~CUT[i, '']] if (i, '') in CUT else p['idx']) for i, p in enumerate(parts) if p['group'] == 'body' and p['mat'] != PAINT]
    for end, name in enumerate(('front', 'rear')):
        print('TIRE ROOM,', name); Z = (-AXLE, AXLE)[end]; cases = {'standing, straight': [(0, 0, 0)], '25 mm up': [(0, .025, 0)], 'stock height': [(0, 0, .035)], 'stock height, 60 mm up': [(0, .06, .035)]}
        if not end: cases = {**cases, 'turned .3': [(.3, 0, 0), (-.3, 0, 0)], 'lock to lock': [(a, 0, 0) for a in np.linspace(-.62, .62, 32)], '25 mm up, turned .15': [(a, .025, 0) for a in (-.15, .15)], '25 mm up, turned .3': [(a, .025, 0) for a in (-.3, .3)], 'stock height, lock to lock': [(a, 0, .035) for a in np.linspace(-.62, .62, 32)]}
        for mat, P, I in things:
            c = P[I]; k = (c[..., 0].max(1) > .55) & (np.hypot(c[..., 1] - HUB, c[..., 2] - Z).min(1) < .7) & (c[..., 1].min(1) > .10)
            if not k.any(): continue
            q = dots(P, I[k]); q = q[(np.hypot(q[:, 1] - HUB, q[:, 2] - Z) < .5) & (q[:, 0] > .6)]; row = {}
            for case, states in cases.items(): v = np.array([room(q, end, *s) for s in states]) if len(q) else np.array([[9.]]); m = np.unravel_index(v.argmin(), v.shape); row[case] = (1e3 * v.min(), q[m[1]] if len(q) else None)
            if min(v for v, _ in row.values()) < 25: print('  %-26s' % mat, ', '.join('%s %.0f%s' % (k, v, '' if v > 3 or a is None else ' at %.2f %.2f %.2f' % tuple(a)) for k, (v, a) in row.items()))
if '--check' in sys.argv: check()
