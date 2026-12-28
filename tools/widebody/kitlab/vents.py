"""Openings in the car's own panels: the vent behind a front wheel, and louvres over the wheels. (Slits through an over-fender are cut when it is drawn: arch.bolted, gills.)"""
import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.spatial import cKDTree
from shapes import *
from arch import lay
from body import Skin


def side_vent(k, outline, bends, rear, apart=.062, far=.80, cut=.0035):
    """The opening behind a front wheel: a clean cut in the car's side, a carbon frame on it with a narrow flange, thin vanes that lean along the way the air takes, mesh and darkness behind them. outline: in side view (along, up), a closed line that starts and
    ends on a straight stretch, with its bends; rear: its rear edge, from bottom to top; apart: from vane to vane."""
    M = k.M; M.part = 'side vent'; line_ = smooth_poly(np.array(outline, float), bends, step=.002, soft=.004)[:-1]; (z0, y0), (z1, y1) = line_.min(0) + [.08, 0], line_.max(0); zm, ym = z0 + .08, (y0 + y1) / 2
    g = np.stack([a.ravel() for a in np.meshgrid(np.linspace(z0 - .05, z1 + .01, 27), np.linspace(y0 - .02, y1 + .01, 27), indexing='ij')], 1); x = k.side_x(*g.T, far=far); T = lambda z, y: np.stack([1 + 0 * z, z - zm, y - ym, (z - zm) ** 2, (y - ym) ** 2, (z - zm) * (y - ym), (y - ym) ** 3], -1); ok = np.isfinite(x)
    for _ in range(8): c_ = np.linalg.lstsq(T(*g[ok].T), x[ok], rcond=None)[0]; e = x - T(*g.T) @ c_; ok = np.isfinite(x) & (abs(e) < max(.004, 1.6 * np.nanmedian(abs(e[ok]))))
    hull = lambda z, y: T(*np.broadcast_arrays(z, y)) @ c_
    zr = through([(y, z) for z, y in rear]) # the rear edge of the opening
    t, yy = np.meshgrid(np.linspace(0, 1, 16), np.linspace(y0 - .02, y1 + .01, 30), indexing='ij'); zz = z0 + (zr(np.clip(yy, y0, y1)) + .012 - z0) * t; X = hull(zz, yy) # (no further back: it would show through the door's shut line)
    for d, mat in ((.090, 'mesh'), (.118, 'dark')): sheet(M, mat, np.stack([X - d, yy, zz], 2), U=np.stack([zz, yy], 2))
    for y in np.arange(y0 + .045, y1 - .05, apart): # thin vanes, that lean along the way the air takes; one looks past them at the mesh
        z = np.linspace(z0 + .005, float(zr(y)) + .001, 14); o = np.linspace(0, 1, 6); line = np.stack([np.stack([hull(z, y + 0 * z) - .012 - .040 * t, y + .004 * t + .011 * t * t + (z - zm + .01) * -.16, z], 1) for t in o], 1); n_ = Surf(line).normal(np.stack([a.ravel() for a in np.meshgrid(np.arange(14), np.arange(6), indexing='ij')], 1)).reshape(14, 6, 3); th = .0019
        n_ = n_ if n_[7, 3, 1] > 0 else -n_; a_ = np.linspace(np.pi / 2, -np.pi / 2, 7); d0 = unit(line[:, 0] - line[:, 1]); nose = line[:, :1] + th * (np.cos(a_)[None, :, None] * d0[:, None] + np.sin(a_)[None, :, None] * n_[:, :1]); loft(M, 'carbon', np.concatenate([(line + n_ * th)[:, :0:-1], nose, (line - n_ * th)[:, 1:]], 1), flip=False, uv=8, us=np.linspace(0, 13, 6))
    # and a carbon frame around it: a narrow flange that lies on the body and covers the cut, and turns in through it
    q = line_[::5]; t = unit(np.roll(q, -1, 0) - np.roll(q, 1, 0)); o = np.stack([t[:, 1], -t[:, 0]], 1); o *= np.sign((o * (q - q.mean(0))).sum()); own = [k.side_x(*(q + o * a).T, far=far + .03) for a in (.0088, .004, .0008)]; own = [np.where(np.isfinite(v), v, np.interp(np.arange(len(q)), np.flatnonzero(np.isfinite(v)), v[np.isfinite(v)], period=len(q))) for v in own]; lean = gaussian_filter1d(own[2] - own[0], 9, mode='wrap'); X = gaussian_filter1d(own[0], 2.2, mode='wrap'); print('  the body comes %.1f to %.1f mm to meet the frame' % tuple(1e3 * f((X - own[0])[(q[:, 0] > zm - .01)]) for f in (np.min, np.max))); X = [X, X + lean * .6, X + lean]
    ring_ = lambda v: np.concatenate([v, v[:1]]); k.P = lay(k.P, ring_(np.stack([X[0], q[:, 1] + o[:, 1] * .0088, q[:, 0] + o[:, 0] * .0088], 1)), ring_(np.tile([1., 0, 0], (len(q), 1))), lambda s: ring_(X[0] - own[0]), hold=.008, fade=.050); k.renew() # the door's shoulder line runs out into the frame, and the frame keeps one section
    K = [(.0088, X[0] - .0012), (.0088, X[0] + .0010), (.0040, X[1] + .0019), (-.0008, X[2] + .0019), (-.0030, X[2] - .0060), (-.0035, X[2] - .032)]; net = section([np.stack([np.full(len(q), a), b], 1) for a, b in K], [.0008, .0012, .0026, .003], flat=2, round_=5, ease=1.2); P = np.stack([net[..., 1], q[:, 1, None] + o[:, 1, None] * net[..., 0], q[:, 0, None] + o[:, 0, None] * net[..., 0]], 2); P = np.concatenate([P[-6:], P, P[:7]]); S = Surf(P, uv=14); S.flip = S.normal([[len(P) / 2, 10]])[0][0] < 0; bend_ = np.degrees(np.arccos(np.clip((t * np.roll(t, -1, 0)).sum(1), -1, 1))); us = np.concatenate([i + 6 + np.arange(k) / k for i, k in enumerate(np.clip(np.ceil(bend_ / 4.), 1, 8).astype(int))] + [[len(q) + 6]]); loft(M, 'carbon', P, flip=S.flip, us=us,  vs=np.r_[np.arange(0, S.nv - 1, 2), S.nv - 1], uv=14)
    z = np.linspace(z0 - .10, z1 - .03, 14); X = hull(z, y1 + 0 * z); sheet(M, 'dark', np.stack([np.stack([v, y1 + .013 + 0 * z, z], 1) for v in (X - .013, X * 0 + .60)], 1)) # and a dark roof over it
    def hole(x, y, z):
        q = np.stack([z, y], 1); g = np.ones(len(q)); i = np.flatnonzero((x > far - .02) & (z > z0 - .2) & (z < z1 + .1) & (y > y0 - .1) & (y < y1 + .1)); d = cKDTree(line_).query(q[i])[0]; g[i] = np.where(inside(q[i], line_), -d, d) - cut; return g
    k.cut(hole); k.opened.append([[far - .10, float(y0) - .02, float(z0) - .02], [9., float(y1) + .02, float(z1) + .02]])


def corner_vanes(k, box, ys, ends, back=.074, inset=.004, deep=.056, rise=.018, lean=.10, tip=.0030, look=None):
    """Closes the hollow in a bumper's corner behind a rear wheel (or ahead of a front one) with a set of thin blades that carry the bumper's own shape across it, mesh and darkness behind them. box: ((along, up), (along, up)) of the hollow; ys: heights of the blades; ends: from and to along the car: both ends run
    in behind the panels beside it; back: how far in the mesh stands; inset: how far below the bumper's skin the blades stay; deep: how far they run in, and rise by this much; lean: how much they climb along the car; tip: half a blade's thickness; look: box from which the bumper's shape is read. Take the car's own trim out of the hollow with `clear`."""
    M = k.M; M.part = 'corner vanes'; (z0, y0), (z1, y1) = box; a, b = look or ((z0, y0 - .06), (z1 + .16, y1 + .10)); g = np.stack([v.ravel() for v in np.meshgrid(np.linspace(a[0], b[0], 34), np.linspace(a[1], b[1], 30), indexing='ij')], 1); p, n, _ = k.skin.rays(np.stack([0 * g[:, 0] + 1.6, g[:, 1], g[:, 0]], 1), [-1., 0, 0], 1.6); x = p[:, 0]; zm, ym = (z0 + z1) / 2, (y0 + y1) / 2
    T = lambda z, y: np.stack([1 + 0 * z, z - zm, y - ym, (z - zm) ** 2, (y - ym) ** 2, (z - zm) * (y - ym), (z - zm) ** 3], -1); ok = np.isfinite(x) & ~((g[:, 0] > z0 - .02) & (g[:, 0] < z1) & (g[:, 1] > y0) & (g[:, 1] < y1)); ok &= x > np.nanmedian(x[ok]) - .16
    for _ in range(10): c = np.linalg.lstsq(T(*g[ok].T), x[ok], rcond=None)[0]; e = x - T(*g.T) @ c; ok &= abs(e) < max(.006, 2.2 * np.median(abs(e[ok])))
    print('  the blades follow the bumper within %.1f mm' % (1e3 * np.percentile(abs(e[ok]), 90))); hull = lambda z, y: T(*np.broadcast_arrays(np.asarray(z, float), np.asarray(y, float))) @ c; nose = np.linspace(np.pi / 2, -np.pi / 2, 7); own = Skin(k.P, k.N, k.I) # (its paint alone: the blades run in behind it)
    for y in ys:
        z = np.linspace(*ends, 90); yy = y + (z - zm) * lean; p = own.side(z, yy, .3); open_ = np.flatnonzero(~(np.isfinite(p) & (p > hull(z, yy) - .06))); z = np.linspace(ends[0], min(ends[1], z[open_[-1]] + .020) if len(open_) else ends[1], 22) # (a blade ends a finger's breadth behind the bumper's edge: a longer one came out through it further on)
        yy = y + (z - zm) * lean; x = hull(z, yy); p = own.side(z, yy, .3); x = gaussian_filter1d(np.where(np.isfinite(p) & (abs(p - x) < .06), np.minimum(p - .005, x), x), 1.2, mode='nearest') - inset; q = np.stack([x, yy, z], 1); o = unit(np.cross(np.gradient(q, axis=0), [0, 1., 0])); o *= np.sign(o[:, :1]); s = np.linspace(0, 1, 7); mid = np.stack([q - o * deep * t + np.array([0, rise * t ** 1.4, 0]) for t in s], 1); N = Surf(mid).normal(np.stack([v.ravel() for v in np.meshgrid(np.arange(22), np.arange(7), indexing='ij')], 1)).reshape(22, 7, 3); N = N if N[11, 3, 1] > 0 else -N
        P = np.concatenate([(mid + N * tip)[:, :0:-1], mid[:, :1] + tip * (np.cos(nose)[None, :, None] * o[:, None] + np.sin(nose)[None, :, None] * N[:, :1]), (mid - N * tip)[:, 1:]], 1); S = Surf(P, uv=9); loft(M, 'carbon', P, flip=S.normal([[11, 2]])[0][1] < 0, uv=9, us=np.linspace(0, 21, 12))
    z, y = np.linspace(ends[0], ends[1] + .01, 12), np.linspace(y0 - .02, y1 + .02, 8); Z, Y = np.meshgrid(z, y, indexing='ij'); X = hull(Z, Y); [sheet(M, m, np.stack([X - d, Y, Z], 2), np.tile([1., 0, 0], (12, 8, 1)), np.stack([Z, Y], 2)) for d, m in ((back, 'mesh'), (back + .02, 'dark'))]
    sheet(M, 'dark', np.stack([np.stack([hull(z, 0 * z + y0 - .015) - d, 0 * z + y0 - .015, z], 1) for d in (inset + .02, back + .02)], 1)); k.vanes_hull = hull


def louvres(k, slots, low=.60, vane=(.022, .036), dark=.032):
    """Slots cut through a fender's top, each with a rolled edge and a carbon vane that leads the air up and back. slots: [(out from the middle, along the car, half its length across, half its width, how far it leans), ...]; low: only what lies above this height is cut."""
    M = k.M; M.part = 'louvres'; skin = k.skin
    def onto(x, z): # the fender's top from above; a ray that slips through between two triangles is tried again beside it
        P, N = np.full((len(x), 3), np.nan), np.zeros((len(x), 3))
        for e in (0, 1e-4, -1e-4, 5e-4, -5e-4, 2e-3): m = np.isnan(P[:, 0]); p, n, _ = skin.rays(np.stack([x[m] + e, 0 * x[m] + 1.6, z[m] + .7 * e], 1), [0, -1., 0], 1.6 - low); P[m], N[m] = p, n
        return P, N
    for x0, z0, a, b, lean in slots:
        w = np.linspace(0, np.pi, 16)[1:-1]; u = np.concatenate([np.linspace(b - a, a - b, 30), a - b + b * np.sin(w), np.linspace(a - b, b - a, 30), b - a - b * np.sin(w)]); v = np.concatenate([np.full(30, b), b * np.cos(w), np.full(30, -b), -b * np.cos(w)]); P, NN = onto(x0 + u, z0 - lean * u + v)
        if np.isnan(P).any(): raise ValueError('a louvre at %.2f, %.2f lies off the fender' % (x0, z0))
        rim = np.stack([x0 + u, P[:, 1], z0 - lean * u + v], 1); inn = -unit(np.stack([u / a * .3, 0 * u, v / b], 1)); rows_ = [(rim - inn * .0008, NN), (rim + inn * .0010 - NN * .0010, unit(NN + inn)), (rim + inn * .0018 - NN * .0035, inn), (rim + inn * .0018 - NN * .014, inn)]; [strip(M, 'paint', p, q, m, n, np.zeros((len(u), 2)), np.zeros((len(u), 2))) for (p, m), (q, n) in zip(rows_[:-1], rows_[1:])]
        t = np.linspace(-a - .004, a + .004, 14); o = np.argsort(u); yr = np.interp(t, u[o], P[o, 1]); V = np.stack([np.stack([x0 + t, yr - .003 - vane[0] * c ** 1.6, z0 - lean * t + b + .002 - vane[1] * c], 1) for c in np.linspace(0, 1, 7)], 1); loft(M, 'carbon', V, flip=Surf(V).normal([[7, 3]])[0][1] < 0)
        def hole(x, y, z, s=(x0, z0, a, b, lean)): x_, z_, a_, b_, l_ = s; dx = x - x_; return np.where(y > low, np.hypot(np.maximum(abs(dx) - (a_ - b_), 0), z - z_ + l_ * dx) - b_, 1.)
        k.cut(hole); k.opened.append([[x0 - a - .01, low, z0 - b - .03], [x0 + a + .01, 9., z0 + b + .03]])
    s = np.array(slots); m = s[:, 2].max(); x, z = np.meshgrid(np.linspace(s[:, 0].min() - m - .01, s[:, 0].max() + m + .01, 8), np.linspace(s[:, 1].min() - .05, s[:, 1].max() + .05, 10), indexing='ij'); P, _ = onto(x.ravel(), z.ravel()); y = np.where(np.isnan(P[:, 1]), np.nanmin(P[:, 1]), P[:, 1]).reshape(x.shape); sheet(M, 'dark', np.stack([x, gaussian_filter1d(y, 1, axis=0) - dark, z], 2))
