"""The carbon around the car: splitter, lip, dive planes, skirts, sills, trays, diffusers, exhaust panel, rain light. Every part is a function of the kit and a few plain numbers, all in metres and in the body's own
heights. Lines are places seen from above, (out from the middle, along the car); `bends` are the radii of their corners (without them a smooth line runs through the places). A part says itself what it takes the place of."""
import numpy as np
from scipy.interpolate import CubicSpline, PchipInterpolator, RBFInterpolator
from scipy.ndimage import gaussian_filter1d, maximum_filter1d
from shapes import *
from arch import fair


def band(M, line, y0, top, back=.03, soft=.007, rake=.004, shelf=0., mat='carbon', n=None):
    """An upright wall along a line (x, z) seen from above, which turns in over its top and runs back a little: the lip a body panel sits down on. y0, top: heights along it."""
    N = len(line); _, out = outward(line); y0, top = (np.broadcast_to(np.asarray(v, float), N) for v in (y0, top))
    K = [np.stack([np.broadcast_to(np.asarray(a, float), N), b], 1) for a, b in ((0., y0), (-rake, top), (-rake - np.broadcast_to(np.asarray(back, float), N), top + shelf))]; net = section(K, [soft], flat=4, round_=8); P = np.stack([line[:, 0, None] + out[:, 0, None] * net[..., 0], net[..., 1], line[:, 1, None] + out[:, 1, None] * net[..., 0]], 2); S = Surf(P); f = (S.normal([[N // 2, 1]])[0][[0, 2]] * out[N // 2]).sum() < 0
    loft(M, mat, P, flip=f, us=np.linspace(0, N - 1, n or N), uv=0); return P


def splitter(k, line, bends=None, wide=.27, y=.113, up=.100, over=(.42, -.02), t=.0085, lean=.10, curl=.038, n=52, part='splitter', soft=.04):
    """A splitter: one flat blade below the bumper from corner to corner, whose outer edge rises into an end plate in front of the wheel. line: its outer edge from the middle to the wheel; up: how high the end plate stands, over the last (from, to) metres of the line."""
    k.M.part = part; q = resample(from_middle(curve(line, .012, soft, bends)), .015); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]; k.M.across = 1; blade(k.M, 'carbon', q, wide, y, .0005 + up * step(s[-1] - over[0], s[-1] - over[1], s), t=t, lean=lean, curl=curl, caps=(False, True), n=n); k.M.across = 0; k.nose_edge = (q, y)


def lip(k, line, top, y0=.115, bends=None, back=.034, rake=.010, soft=.010, ease=.04, gap=.009, end=None, floor=None):
    """The wall that closes the bumper down to the splitter and turns in below the paint. line: where it stands, from the middle outwards; top: its height, [(out from the middle, height), ...]; the bumper is cut `gap` below it, ahead of `end`. floor: (from x, to x), a dark sheet that closes the intakes' floor behind it."""
    q = resample(curve(line, .012, ease, bends), .012); q = q[q[:, 0] > 0]; q = np.concatenate([[[0, q[0, 1]]], q]); h = ramp(top) if isinstance(top[0], (int, float)) else through(top); k.M.part = 'lip'; P = band(k.M, q, y0, h(q[:, 0]), back=back, rake=rake, soft=soft); end = q[-1, 1] + .1 if end is None else end; k.cut(lambda x, y, z: np.where(z < end, y - (h(x) - gap), 1.)); k.lip = (q, h, P)
    f = q[q[:, 0] < (floor or (0, q[-1, 0] - .05))[1]]; sheet(k.M, 'dark', np.stack([np.stack([f[:, 0] * (1 - .12 * t), h(f[:, 0]) - .006 - .01 * t, f[:, 1] + .02 + .24 * t], 1) for t in (0., .5, 1.)], 1))


def skirt(k, line, wide=.24, y=.112, front=(.018, -1.04, -.80), rear=(.108, .42, 1.05), t=.009, lean=.10, curl=.038, n=52, smooth=9):
    """A blade along the sill that turns up at both ends. line: [(along the car, out), ...]; front, rear: how high it turns up, and between which places along the car."""
    p = np.array(line, float); zs = np.linspace(p[0, 0], p[-1, 0], 150); a, b = 2 * p[0] - p[1], 2 * p[-1] - p[-2]; x = gaussian_filter1d(np.interp(zs, *np.concatenate([[a], p, [b]]).T), smooth, mode='nearest'); k.M.part = 'skirt'; blade(k.M, 'carbon', np.stack([x, zs], 1), wide, y, .0005 + front[0] * (1 - step(front[1], front[2], zs)) + rear[0] * step(rear[1], rear[2], zs), t=t, lean=lean, curl=curl, n=n)


def sill(k, ends, look=(.262, .272, .282, .292, .300), rows=((.0055, .3000), (.0135, .2815), (.0285, .2420), (.020, .1720), (-.012, .1165)), soft=(.012, .0205, .032), cut=.268, far=.75, knots=5, gaps=(.016, .0065)):
    """A carbon sill, one section run along the car on a long fair line that lies on or just outside of the body. ends: from and to along the car, a little into both wheels' over-fenders; look: heights at which the body is asked how far out it lies; rows: the section's
    corners, (out from that line, height); soft: how wide its bends are; cut: below this height the body goes. Its ends follow the over-fenders' edges."""
    k.M.part = 'sill'; zs = np.linspace(*ends, 160); own = np.nanmax([np.nan_to_num(k.side_x(zs, 0 * zs + y, far=far), nan=0) for y in look], 0); X0 = fair(zs, np.where(own > 0, own, np.nan), knots, .001, 4); print('  the sill stands up to %.1f mm off the body' % (1e3 * (X0 - own)[(zs > ends[0] + .13) & (zs < ends[1] - .2)].max()))
    top = k.side_x(zs, 0 * zs + rows[0][1] + .001, far=far - .1); top = gaussian_filter1d(np.where(np.isfinite(top), top, X0), 4, mode='nearest'); K = [np.stack([X0 + a, b + 0 * zs], 1) for a, b in rows]
    if (X0 - top).max() > .008: q = np.minimum(top - .004, X0 - .003); P = np.stack([np.stack([q + (X0 + .006 - q) * t, 0 * zs + rows[0][1] - .0012, zs], 1) for t in (0, .5, 1)], 1); on = np.flatnonzero((zs > ends[0] + .06) & (zs < ends[1] - .05) & (X0 - top > .004)); on = max(np.split(on, np.flatnonzero(np.diff(on) > 1) + 1), key=len); len(on) > 2 and sheet(k.M, 'carbon', P[on], np.tile([0, 1., 0], (len(on), 3, 1))) # where the body lies deeper the sill gets a flat top, back to it
    net = section(K, list(soft), flat=3, round_=9, ease=1.8); S = Surf(np.stack([net[..., 0], net[..., 1], np.broadcast_to(zs[:, None], net.shape[:2])], 2), uv=0); S.flip = S.normal([[80, 12]])[0][0] < 0
    def across(zf): # the line across the sill whose place along the car depends on the height
        v = np.linspace(0, S.nv - 1, 60); u = np.full(60, 80.)
        for _ in range(8): p = S.at(np.stack([u, v], 1)); u = np.interp(zf(p[:, 1]), zs, np.arange(160))
        return np.stack([u, v], 1)
    front, rear = k.flare; a, b = across(lambda y: front.z_at(1, y) - gaps[0] if front else 0 * y + (k.z[0] + k.grown_[0]['R'] + .003 if 0 in k.grown_ else ends[0] + .02)), across(lambda y: rear.z_at(0, y) - gaps[1] if rear else 0 * y + (k.z[1] - k.grown_[1]['R'] - .003 if 1 in k.grown_ else ends[1] - .02))
    panel(k.M, 'carbon', S, [rounded(S, np.concatenate([np.stack([np.linspace(a[0, 0], b[0, 0], 200), np.zeros(200)], 1), b[1:-1], np.stack([np.linspace(b[-1, 0], a[-1, 0], 200), np.full(200, S.nv - 1.)], 1), a[1:-1][::-1]]), .006)], np.linspace(0, 159, 40), np.r_[np.arange(0, S.nv - 1, 2), S.nv - 1], wall=.005, hem=.024); k.cut(lambda x, y, z: np.where((z > ends[0] - .05) & (z < ends[1] + .05) & (x > .6), y - cut, 1.))


def tray(k, line, bends=None, wide=.175, y=(.150, (.040, 0, .75)), up=(.0855, (-.085, .015, .40)), start=None, t=.0085, lean=.08, curl=.036, n=60, ease=.04):
    """The blade behind a rear wheel, from the wheel inwards to the diffuser. line: its outer edge, from the wheel; y, up: its height and how far its edge turns up, by metres along the line; start: it ends at this distance from the middle."""
    k.M.part = 'tray'; q = curve(line, .012, ease, bends); q = resample(q[q[:, 0] > 0], .015); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]; ty, rise = ramp(y)(s), ramp(up)(s); on = q[:, 0] > (start or 0); k.M.across = 1; blade(k.M, 'carbon', q[on], wide, ty[on], rise[on], t=t, lean=lean, curl=curl, caps=(True, True), n=n); k.M.across = 0; k.tray = (q, ty, s)


def corner(k, line, top, back=.045, shelf=0., rake=.004, soft=.008, bends=None, y0=None, cut=None, ease=.03):
    """The wall that closes the rear bumper down to the tray, along the shut line. line: where it stands; top: height of its upper edge; back, shelf: how far its upper edge runs back in, and how much that climbs, numbers or by places along the car; cut: (from x, from z): the bumper goes below `top` there."""
    k.M.part = 'corner'; q = resample(curve(line, .012, ease, bends), .014); lo = np.interp(q[:, 1], np.sort(k.tray[0][:, 1]), k.tray[1][np.argsort(k.tray[0][:, 1])]) - .002 if y0 is None else y0; band(k.M, q, lo, top + 0 * q[:, 0], back=through(back)(q[:, 1]), rake=rake, soft=soft, shelf=through(shelf)(q[:, 1])); cut and k.cut(lambda x, y, z: np.where((x > cut[0]) & (z > cut[1]), y - (top + .003), 1.))


def canard(k, z=(-2.210, -1.898), y=(.256, .306), wide=.078, power=1.4, flange=.0135, lip=.013, rise=.010, tail=.22, bolts_=3, th=.0044, part='canards'):
    """A dive plane on a corner of the nose, cut as a real one is made: a flange that lies on the body with the kit's screws through it, a round bend, a plane that widens towards its middle, and an outer edge turned up. z, y: where it starts and ends along the car, and how high (keep clear of
    sensors, and end on the panel, not over a duct); wide: how far it stands out; flange: how high it lies on the body; lip: how far its outer edge turns up; rise: how much the plane climbs outwards; tail: how much narrower it ends; th: how thick the sheet is."""
    k.M.part = part; n = 54; t = np.linspace(0, 1, n); zz = z[0] + (z[1] - z[0]) * t; yy = y[0] + (y[1] - y[0]) * t ** power; hs = np.linspace(-.004, flange + .004, 5); X = np.stack([k.side_x(zz, yy + h, .3) for h in hs], 1); T, H = np.meshgrid(t, hs / flange, indexing='ij'); Q = lambda t, h: np.stack([t ** i * h ** j for j in range(3) for i in range(5 - j)], -1); ok = np.isfinite(X)
    for _ in range(4): c = np.linalg.lstsq(Q(T[ok], H[ok]), X[ok], rcond=None)[0]; e = abs(X - Q(T, H) @ c); ok = np.isfinite(X) & (e < max(.0012, 3 * np.nanmedian(e[ok])))
    body = lambda h: Q(t, 0 * t + h / flange) @ c; print('  a dive plane lies on the body within %.1f mm%s' % (1e3 * np.nanmax(e[ok]), '' if ok.mean() > .85 else '   ITS LINE LEAVES THE PANEL')); x0 = body(0); d, out = outward(np.stack([x0, zz], 1)); own = lambda h: (body(h) - x0) * out[:, 0] # how far the body leans away above the plane
    grow = lambda a, b: step(a, b, t); w = .013 + (wide - .013) * np.sin(np.pi / 2 * np.clip(t / .62, 0, 1)) ** 1.15 * (1 - tail * grow(.72, 1.)); f = flange * (.35 + .65 * grow(0, .12)); l = .0008 + lip * grow(.10, .62); r = rise * w / wide; s = .0012
    K = [np.stack(np.broadcast_arrays(a, b), 1) for a, b in ((own(f) + s, f), (own(0) + s, 0 * t), (w, r), (w + l * .16, r + l))]; mid = section(K, [.0052, np.minimum(.007, l * .8)], flat=4, round_=8); q = unit(np.gradient(mid, axis=1)); nr = np.stack([-q[..., 1], q[..., 0]], 2); nr *= np.sign(nr[n // 2, 10, 1]); h = th / 2; a = np.linspace(np.pi / 2, -np.pi / 2, 7); m = mid.shape[1]
    nose = mid[:, -1:] + h * (np.cos(a)[None, :, None] * q[:, -1:] + np.sin(a)[None, :, None] * nr[:, -1:]); top = mid + nr * h; foot = np.stack([top[:, :1] + [-.0005, .0007], top[:, :1] + [-.0060, .0009]], 1)[:, :, 0]; P = np.concatenate([foot[:, ::-1], top[:, :-1], nose, (mid - nr * h)[:, :-1][:, ::-1]], 1); at = lambda P: np.stack([x0[:, None] + out[:, :1] * P[..., 0], yy[:, None] + P[..., 1], zz[:, None] + out[:, 1:] * P[..., 0]], 2)
    N = at(P); loft(k.M, 'carbon', N, flip=Surf(N).normal([[n // 2, 2 + m // 2]])[0][1] < 0, us=np.r_[0:n - 1:2, n - 1], uv=2 + m // 2)
    A, B = at(top[:, :-1]), at((mid - nr * h)[:, :-1])
    for i, s_ in ((0, -1), (-1, 1)): g = np.stack([A[i], B[i]], 1); sheet(k.M, 'carbon', g, np.broadcast_to([s_ * d[i, 0], 0, s_ * d[i, 1]], g.shape), np.stack([g[..., 0], g[..., 1]], 2))
    for u in np.linspace(.14, .93, bolts_) * (n - 1): i = int(u); p = at(np.stack([own(f * .60) + s + h, f * .60], 1)[:, None])[i, 0]; g = at(np.stack([own(f) + s, f], 1)[:, None])[i, 0] - at(np.stack([own(0) + s, 0 * t], 1)[:, None])[i, 0]; v = np.cross(unit(g), [d[i, 0], 0, d[i, 1]]); bolt(k.M, p, unit(v) * np.sign(v @ [out[i, 0], 0, out[i, 1]]), .0030)


def stays(k, at, y, r=.0042, lean=0., part='stays'):
    """Rods that hold a splitter's edge up: a rolled rod between two ball ends, each on a bolted foot with two ears. at: [((out, along) of the foot on the splitter, (out, up) of the one on the bumper, seen from the front), ...]; y: height of the splitter's upper side; r: the rod's radius."""
    M = k.M; M.part = part
    for (x0, z0), (x1, y1) in at:
        p, n, _ = k.skin.rays([[x1, y1, -9.]], [[0, 0, 1.]], 20.); p, n = p[0], unit(n[0] * [0, 1, 1] + [n[0][0] * .5, 0, 0]); a, up = np.array([x0, y, z0]), np.array([0, 1., 0]); h = .0135; ends = a + up * h, p + n * h; d = unit(ends[1] - ends[0]); L = np.linalg.norm(ends[1] - ends[0]); s = unit(np.array([1., 0, 0]) - d * d[0])
        F = frame(d); prof = [(.0002, .0045), (r * 1.25, .0045), (r * 1.55, .0075), (r * 1.55, .021), (r, .0235), (r, L - .0235), (r * 1.55, L - .021), (r * 1.55, L - .0075), (r * 1.25, L - .0045), (.0002, L - .0045)]; lathe(M, 'metal', ends[0], F, prof, 14)
        for h0 in (.0245, L - .0290): lathe(M, 'bolt', ends[0] + d * h0, F, [(r, 0), (r * 1.5, 0), (r * 1.62, .0007), (r * 1.62, .0038), (r * 1.5, .0045), (r, .0045)], 6) # the nuts that lock its length
        for e, m, foot in ((ends[0], up, a), (ends[1], n, p)):
            t = unit(np.cross(m, s)); sx = unit(np.cross(t, m)); lathe(M, 'bolt', e, frame(sx), [(.0002, -.0036), (.0068, -.0036), (.0080, -.0024), (.0080, .0024), (.0068, .0036), (.0002, .0036)], 16); lathe(M, 'bolt', e, frame(sx), [(.0002, -.0098), (.0036, -.0098), (.0040, -.0092), (.0040, .0092), (.0036, .0098), (.0002, .0098)], 12)
            on = lambda q, w, c: c + q[..., :1] * t + q[..., 1:] * m + w[..., None] * sx # ears: upright plates either side of the ball
            for w0 in (-.0062, .0062): plate(M, 'metal', [soften([(-.0135, .0012), (.0135, .0012), (.0072, h + .0062), (-.0072, h + .0062)], .0055, 10)], lambda q, w, w0=w0: on(q, w + w0, foot), .0028, edge=.0005, cell=.012)
            flat = lambda q, w: foot + q[..., :1] * t + q[..., 1:] * sx + (w[..., None] + .0014) * m; plate(M, 'metal', [soften([(-.0245, -.0125), (.0245, -.0125), (.0245, .0125), (-.0245, .0125)], .006)], flat, .0028, edge=.0006, cell=.02, back=False)
            for u in (-.0185, .0185): bolt(M, foot + t * u + m * .0028, m, .0032)


def vane(k, outline, x, t=.0055, lean=.30, round_=.012, y=.108):
    """A slim blade cut from sheet that stands on the skirt and holds the air against the car, as ahead of a side intake. outline: in side view (along, up); x: how far out it stands, [(along, out), ...]."""
    k.M.part = 'vane'; f = through(x); plate(k.M, 'carbon', [soften(outline, round_)], lambda q, h: np.stack([f(q[..., 0]) + h - lean * np.maximum(q[..., 1] - y, 0) ** 1.4, q[..., 1], q[..., 0]], -1), t, cell=.02)


def fin(k, x, outline, t=.007, tilt=0., R=.022, y_=.19): plate(k.M, 'carbon', [soften(outline, R)], lambda q, h: np.stack([x + h + (q[..., 1] - y_) * tilt, q[..., 1], q[..., 0]], -1), t, cell=.03) # an upright fin, cut from sheet


def diffuser(k, half, edge, height, start, floor=.1175, fins=(.105, .275, .450), side=None, deep=.086, tilt=-.28, kick=.016, longer=.016, cut=True, square=None):
    """A diffuser that is open at the back: a roof that climbs from the floor to a trailing edge with a small lip, and fins. half: half its width; edge: where it ends, [(out, along), ...]; height: how high, [(out, up), ...];
    start: where it leaves the floor, [(out, along), ...]; fins: how far out they stand; side: an outer fin that closes it off, or None; deep: how low the fins reach; longer: how far they stand out behind; square: fins cut straight instead of leaf shaped, with lower corners of this radius."""
    M = k.M; M.part = 'diffuser'; print('diffuser'); xs = np.linspace(0, half, 78); easy = lambda p, g=.022: (lambda q, v: through(np.stack([q, gaussian_filter1d(np.concatenate([v[::-1], v, 2 * v[-1] - v[-2::-1]]), g * 200 / half)[201:402]], 1)))(np.linspace(0, half, 201), through(p)(np.linspace(0, half, 201))); edge_z, edge_y, start_ = easy(edge), easy(height), easy(start); climb = lambda t: .62 * np.maximum(t, 0) ** 2.2 + .38 * np.maximum(t, 0) ** 1.35; roofy = lambda x, z: floor + (edge_y(x) - floor) * climb(np.clip((z - start_(x)) / (edge_z(x) - start_(x)), 0, 1.1))
    T = np.linspace(0, 1, 34); X, TT = np.broadcast_arrays(xs[:, None], T[None]); Z = start_(X) + (edge_z(X) - start_(X)) * TT; low = np.stack([X, roofy(X, Z), Z], 2); d = unit(low[:, -1] - low[:, -2]); up = np.stack([0 * d[:, 0], d[:, 2], -d[:, 1]], 1); r_ = .0045; c = low[:, -1] + up * r_
    nose = np.stack([c + r_ * (d * np.sin(b) - up * np.cos(b)) for b in np.linspace(0, np.radians(80), 6)[1:]], 1); kick_ = nose[:, -1] + np.array([0, kick, .006]) * (1 - .7 * step(half * .78, half, xs))[:, None]; topl = kick_ + np.array([0, .0015, -.006]); back = [topl - d * q + np.array([0, -.004, 0]) for q in (.012, .05, .10)]; net = np.concatenate([low, nose, np.stack([kick_, topl] + back, 1)], 1); M.across = 1; loft(M, 'carbon', net, flip=Surf(net).normal([[20, 12]])[0][1] > 0); M.across = 0; k.roof = (roofy, edge_z, half)
    rows_ = lambda x, n=12: [(z, float(roofy(x, z)) + .0012) for z in np.linspace(float(edge_z(x)) - .012, float(start_(x)) + .10, n)]
    under = lambda x, n=14: [(z, float(roofy(x + (float(roofy(x, z)) - .19) * tilt * x, z)) - .0005) for z in np.linspace(float(edge_z(x)) - .010, float(start_(x)) + .10, n)]
    if square: # a straight foot that runs level, and a straight rear edge that leans with the lip above it
        for x, o in [(x, 0.) for x in fins] + ([(side, .010)] if side else []): e, h, s = float(edge_z(x)), float(edge_y(x)), float(start_(x)); low_ = min(deep, h - .055); fin(k, x, [(s + .10, floor + .003), (s + .24, floor - .004), (s + .36, low_), (e + longer * .2 + o, low_), (e + longer + o, h - .034), (e + longer * .55, h - .016)] + under(x), t=.0065, tilt=tilt * x, R=square)
        fins, side = (), None
    for x in fins: e, h, s = float(edge_z(x)), float(edge_y(x)), float(start_(x)); fin(k, x, [(s + .16, floor + .003), (s + .28, floor - .010), (e - .10, deep), (e - .020, deep + .004), (e + longer, deep + .040), (e + .75 * longer, h - .08), (e - .006, h - .012)] + rows_(x), t=.0065, tilt=tilt * x, R=.02)
    if side: x = side; e, h, s = float(edge_z(x)), float(edge_y(x)), float(start_(x)); fin(k, x, [(s + .06, floor + .008), (s + .12, floor - .006), (e - .07, deep + .004), (e + .004, deep + .008), (e + longer + .01, deep + .044), (e + longer, min(deep + .104, h - .03)), (e - .002, h - .004)] + rows_(x, 8), t=.0065, tilt=tilt * x * .9, R=.018)
    if cut: k.cut(lambda x, y, z: np.where((x < half + .004) & (z > start_(x) + .10), y - (np.where(z < edge_z(x), roofy(x, np.minimum(z, edge_z(x))), edge_y(x)) + .012), 1.), every=True)


def screen(k, line, high, low=None, deep=.020, frame=.010, ribs=()):
    """A sheet of mesh with darkness behind it that closes the view into the car above a diffuser, in a carbon frame, so that it ends in a solid edge and not in cut wires. line: where it stands, [(out, along), ...]; high, low: heights along it; without low it stands on the diffuser's roof;
    frame: how wide the frame is; ribs: how far out thin uprights stand across it (best in line with the diffuser's fins)."""
    k.M.part = 'screen'; f, hi = through(line), through(high); x = np.linspace(line[0][0], line[-1][0], 40); z = f(x); lo = k.roof[0](x, z) + .002 if low is None else through(low)(x); d, out = outward(np.stack([x, z], 1)); out = out * np.sign(out[:1, 1:])
    for e, mat in ((0, 'mesh'), (deep, 'dark')): P = np.stack([np.stack([x, lo + (hi(x) - lo) * t, z - e], 1) for t in np.linspace(0, 1, 6)], 1); sheet(k.M, mat, P, np.tile([0, 0, 1.], (40, 6, 1)), P[..., :2])
    def bar(c, side, up): # one bar: a softened section run along a line of places c, `side` across it
        o = np.array([(-.5, -.003), (-.5, .006), (-.36, .0085), (.36, .0085), (.5, .006), (.5, -.003)]); s = section([np.tile(q, (len(c), 1)) for q in o], [.0012, .0012, .0012, .0012], flat=2, round_=4) * [frame, 1]; P = c[:, None] + s[..., :1] * side[:, None] + s[..., 1:] * up[:, None]; S = Surf(P); loft(k.M, 'carbon', P, flip=(S.normal([[len(c) // 2, S.nv // 2]])[0] * up[len(c) // 2]).sum() < 0, uv=S.nv // 2)
    if frame:
        up = np.stack([out[:, 0], 0 * x, out[:, 1]], 1); tall = np.tile([0, 1., 0], (40, 1)); [bar(np.stack([x, y, z], 1), tall, up) for y in (hi(x) - frame / 2, lo + frame / 2)]
        for i, w in [(39, 1.)] + [(int(np.argmin(abs(x - r))), .62) for r in ribs]: y = np.linspace(lo[i], hi(x)[i], 8); a = np.tile([d[i, 0], 0, d[i, 1]], (8, 1)) * w; bar(np.stack([0 * y + x[i], y, 0 * y + z[i] + .0008], 1), a, np.tile(up[i], (8, 1)))


def rain_light(k, outline, z, slope=0., cells=1, deep=.09, rim=.0042):
    """A small lamp low at the back: a gloss black housing with a rounded rim and the lamp let into its face, in so many cells side by side, each a cushion of its own with a dark line between. outline: seen from behind (across, up), all of it; z: how far back its face stands at the middle; slope: how it leans; deep: how far
    forward the housing runs, tapering; rim: how wide its rim is."""
    k.M.part = 'rain light'; o = soften(outline, .006); c = o.mean(0); face = lambda y: z + (y - c[1]) * slope; whole = lambda mat, P, f: (lambda m: k.WHOLE.append((mat, m[0], m[1], None, m[3])))(mesh_of(lambda m: sheet(m, 'x', P, flip=f(P)))); back = lambda P: Surf(P).normal([[2, P.shape[1] // 3]])[0][2] < 0
    def rows(o, prof): # rings that follow an outline: (how far in, how far out)
        n = unit(np.roll(o, -1, 0) - np.roll(o, 1, 0)); n = np.stack([-n[:, 1], n[:, 0]], 1); n *= np.sign((n * (o - o.mean(0))).sum()); P = np.stack([np.concatenate([o - n * a, (face((o - n * a)[:, 1]) + b)[:, None]], 1) for a, b in prof]); return np.concatenate([P, P[:, :1]], 1)
    flat = lambda P, b: np.concatenate([P, np.concatenate([P[-1:, :, :2] * .02 + c * .98, face(P[-1:, :, 1:2] * .02 + c[1] * .98) + b], 2)]); ring = rows(o, [(rim * 1.2, -deep), (0, -.012), (0, -.0022), (.0006, -.0007), (.0018, 0), (rim * .62, -.0002), (rim * .85, -.0014), (rim, -.0050)]); whole('gloss', flat(ring, -.0050), lambda P: Surf(P).normal([[4, 10]])[0][2] < 0)
    q = np.array(outline, float); q = q[np.argsort(np.arctan2(*(q - q.mean(0)).T[::-1]))]; low, high = q[q[:, 1] < c[1]], q[q[:, 1] > c[1]]; at = lambda e, u: e[e[:, 0].argmin()] + (e[e[:, 0].argmax()] - e[e[:, 0].argmin()]) * u; m = rim * 1.15
    for i in range(cells):
        a, b = i / cells, (i + 1) / cells; g = np.array([at(low, a), at(low, b), at(high, b), at(high, a)]); g += [(m if i == 0 else .0008, m), (-m if i == cells - 1 else -.0008, m), (-m if i == cells - 1 else -.0008, -m), (m if i == 0 else .0008, -m)]; g = soften(g, .0022); P = rows(g, [(0, -.0055), (0, -.0020), (.0005, -.0008), (.0016, -.0001), (.0034, .0002)]); e = g.mean(0); P = np.concatenate([P, np.concatenate([P[-1:, :, :2] * .02 + e * .98, P[-1:, :, 2:] * 0 + face(e[1]) + .0006], 2)]); whole('lamp', P, back)


def exhaust_panel(k, track, bends, end, top, pipes, half, arch, look=(.26, .60), corner=(.60, .86), hole=(.064, .0595, .0575)):
    """One carbon skin across the tail, around the corner and on along the bumper's side: it lies on the bumper with a flange, steps out around the exhausts, and leaves an arch for the diffuser. track: the line on the ground it is drawn from, with its bends; end: how far back its side end lies; top: height of its upper edge,
    [(metres along the track, up), ..., (None, up)] with None for its end; pipes: ([how far out, ...], up, radius); half: half the diffuser's width; arch: (half its width at the top, its height). Needs the tray to be drawn first."""
    M, skin, STAND = k.M, k.skin, k.stand; tray, ty, _ = k.tray; PX, PY, PR = pipes; XD = half; TOPX, TOPY = arch
    tray_y = lambda x: np.interp(x, tray[::-1, 0], ty[::-1]); tray_z = lambda x: np.interp(x, tray[::-1, 0], tray[::-1, 1])
    track = smooth_poly(track, bends, .004, .022); track = track[track[:, 0] >= 0]; track[0, 0] = 0; way = unit(np.gradient(track, axis=0)); way = np.stack([-way[:, 1], way[:, 0]], 1); way[0] = 0, 1; along_ = np.r_[0, np.cumsum(np.linalg.norm(np.diff(track, axis=0), axis=1))]; SE = np.interp(-end, -track[:, 1], along_); NS = 124
    on_ = lambda s, v: np.stack([np.interp(s, along_, v[:, i]) for i in (0, 1)], -1)
    def bumper(s, y): # how far out the bumper lies there
        c, w = on_(s, track), on_(s, way); r = np.interp(s, [.58, .70], [.75, .085]); h = [skin.ray((a[0] + b[0] * d, q, a[1] + b[1] * d), (-b[0], 0, -b[1]), d + .25) for a, b, d, q in zip(c, w, r, y)]; return np.array([np.nan if q is None else (q[0][[0, 2]] - a) @ b for q, a, b in zip(h, c, w)])
    x = np.linspace(0, SE, NS); mir = lambda v, g=3.4: gaussian_filter1d(np.concatenate([v[20:0:-1], v, 2 * v[-1] - v[-2:-20:-1]]), g)[20:20 + NS]; y0 = mir(PchipInterpolator(*np.array([(SE if a is None else a, b) for a, b in top], float).T)(x), 4)
    gx, gy = np.meshgrid(np.linspace(-.75, SE, 116), np.linspace(*look, 30), indexing='ij'); gz = bumper(abs(gx.ravel()), gy.ravel()); ok = np.isfinite(gz) & (gz > np.interp(abs(gx.ravel()), [.6, .7], [-.25, -.035])) & (abs(gy.ravel() - np.interp(abs(gx.ravel()), x, y0)) < .06); tail = RBFInterpolator(np.stack([gx.ravel(), gy.ravel()], 1)[ok] * 5, gz[ok], kernel='thin_plate_spline', smoothing=2e-3)
    tz = lambda x, y: tail(np.stack([x, y], 1) * 5); proud = np.max([np.nan_to_num(np.where((v := bumper(x, y0 - dy)) > -.035 - .215 * (x < .65), v, np.nan) - tz(x, y0 - dy), nan=0) for dy in (.002, .008, .014, .020, .026, .032)], 0); proud = gaussian_filter1d(np.maximum(proud, 0), 3) + .0012; print('  the panel follows the bumper within %.1f mm' % (1e3 * proud.max()))
    c_, w_ = on_(x, track), on_(x, way); far_ = np.array([(lambda t: (lambda a: (np.interp(0, a[:, 1][o := np.argsort(a[:, 1])], a[:, 0][o]), np.interp(0, a[:, 1][o], ty[t][o])))(np.stack([(tray[t] - c) @ w, (tray[t] - c) @ [w[1], -w[0]]], 1)))(np.flatnonzero((tray - c) @ w > .02)) for c, w in zip(c_, w_)]) # the tray's edge, seen from each place squarely
    side_ = step(*corner, x); flat_ = .35 + .19 * step(.52, .70, x); z0 = tz(x, y0) + STAND + proud; z1 = tz(x, y0 - .024) + STAND + .001 + proud; shelf_ = .030 - .021 * side_; zb = (np.maximum(far_[:, 0] - .028, z1 + .012) - .030 * (1 - step(.05, .22, x))) * (1 - side_) + (z1 + .024) * side_; yt = gaussian_filter1d(far_[:, 1], 3, mode='nearest') + .003
    K = [np.stack([a, b], 1) for a, b in ((z0, y0), (z1, y0 - .024), (z1 + shelf_, y0 - .024 - .022 * (1 - .3 * side_)), (z1 + shelf_ + (zb - z1 - shelf_) * flat_, yt + (y0 - .046 - yt) * .45), (zb, yt))]; net = section(K, [.010, .009, .05], flat=3, round_=8, ease=1.8); S = Surf(np.stack([c_[:, 0, None] + w_[:, 0, None] * net[..., 0], net[..., 1], c_[:, 1, None] + w_[:, 1, None] * net[..., 0]], 2), uv=8); S.flip = S.normal([[20, 20]])[0][2] < 0
    ring = lambda q, n=14: np.concatenate([np.linspace(q[i], q[(i + 1) % len(q)], n)[:-1] for i in range(len(q))])
    hole = rounded(S, S.find(ring([(PX[0] - hole[0], PY + hole[1]), (PX[-1] + hole[0], PY + hole[1]), (PX[-1] + hole[0], PY - hole[1]), (PX[0] - hole[0], PY - hole[1])]), (0, 1)), hole[2], 15, 25)
    NE = NS - 1.; side = S.find(np.concatenate([np.linspace((0, TOPY), (TOPX, TOPY), 30), np.linspace((TOPX, TOPY), (XD - .004, .20), 24)[1:]]), (0, 1)); side[0, 0] = 0; e = side[-1, 0]; low = np.array([e, S.nv - 1.]) # the arch over the diffuser
    outline = np.concatenate([np.stack([np.linspace(0, NE, 220), np.zeros(220)], 1), np.stack([np.full(20, NE), np.linspace(0, S.nv - 1, 22)[1:-1]], 1), np.stack([np.linspace(NE, e, 140), np.full(140, S.nv - 1.)], 1), np.linspace(low, side[-1], 8)[1:-1], side[::-1], np.stack([np.zeros(10), np.linspace(side[0, 1], 0, 12)[1:-1]], 1)]); q = rounded(S, rounded(S, outline, .022, 25, 12, leave=lambda q: q[0] < .5 or q[0] > NE - .5), .009, 25, 9, leave=lambda q: q[0] < NE - .5 or q[1] > 1)
    ends_ = S.at(np.stack([np.full(40, NE), np.linspace(0, S.nv - 1, 40)], 1)); inward = -np.array([w_[-1, 0], 0, w_[-1, 1]])
    def tailwall(p): m_ = p[:, 0] < 1e-5; a_ = (p[:, 0] < XD + .002) & (p[:, 1] < TOPY + .004); e_ = (p[:, 0] > .70) & (p[:, 2] < np.interp(p[:, 1], ends_[::-1, 1], ends_[::-1, 2]) + .004); return np.where(m_, 1e-5, np.where(a_, .016, np.where(e_, .022, .0035))), np.where(a_[:, None], [[0, 0, -1.]], np.where(e_[:, None], [inward], np.nan)), np.where(m_, 1e-6, np.where(a_, .0042, np.where(e_, .003, .0016)))
    M.part = 'valance'; panel(M, 'carbon', S, [q, hole], np.linspace(0, NE, 112), np.arange(S.nv), wall=[tailwall, lambda p: (.05, np.tile([0., 0, -1], (len(p), 1)), .0065)], hem=0); k.tail_at = lambda x, y: S.at(S.find(np.array([[x, y]]), (0, 1)))[0]
    sheet(M, 'dark', np.stack([np.stack([np.linspace(PX[0] - .1165, PX[-1] + .0945, 6), np.full(6, y), np.full(6, track[0, 1] - .045)], 1) for y in (PY - .0815, PY + .0835)], 1)) # behind the exhausts it is dark


def pipes(k, x, y, r, z=None, stand=.030):
    """Exhausts of rolled steel, two walls thick, cut off square. x: how far out each lies; z: where they end (else `stand` behind the exhaust panel)."""
    M = k.M; M.part = 'exhausts'; PX, PY, PR = x, y, r
    for px in PX: # rolled steel, two walls thick, cut off square
        ze = z if z is not None else k.tail_at(np.mean(PX), PY)[2] + stand; prof = [(PR - .006, -.19), (PR - .006, -.17), (PR, -.150)] + [(PR, -.004)] + [(PR - .0032 + .0032 * np.cos(a), -.0032 + .0032 * np.sin(a)) for a in np.linspace(0, np.pi, 9)] + [(PR - .0064, -.02), (PR - .0080, -.16)]; t = np.linspace(0, 2 * np.pi, 57); r_ = np.array([p[0] for p in prof]); h_ = np.array([p[1] for p in prof]); P = np.stack([px + np.cos(t)[:, None] * r_, PY + np.sin(t)[:, None] * r_, np.broadcast_to(ze + h_, (57, len(r_)))], 2); N = np.stack([np.gradient(h_), -np.gradient(r_)], 1); N = unit(N); N3 = np.stack([np.cos(t)[:, None] * N[:, 0], np.sin(t)[:, None] * N[:, 0], np.broadcast_to(N[:, 1], (57, len(r_)))], 2); sheet(M, 'steel', P, N3)
        c = np.array([px, PY, ze - .15]); sheet(M, 'dark', np.stack([np.stack([px + np.cos(t) * r, PY + np.sin(t) * r, 0 * t + c[2]], 1) for r in (PR - .007, .002)], 1))


def boxed_diffuser(k, half, arch, roof, slopes=(.02, .42), fins=((.092, -.035), (.182, -.10)), side=-.27, outer=((.52, -.08), (.70, -.14))):
    """A diffuser that ends in the arch of the exhaust panel. half, arch: as there; roof: how its roof climbs, [(along, up), ...] up to the panel, with its slope at both ends; fins: (how far out, how it leans); side: how the two outer ones lean, which close it off; outer: small ones below the trays."""
    M, tail_at = k.M, k.tail_at; TOPX, TOPY = arch; XD = half; tray, ty, _ = k.tray; tray_y = lambda x: np.interp(x, tray[::-1, 0], ty[::-1]); tray_z = lambda x: np.interp(x, tray[::-1, 0], tray[::-1, 1]); climb = roof
    M.part = 'fins'; ZE = tail_at(0, TOPY)[2] - .012; ramp = CubicSpline(*np.array([*climb, (ZE, TOPY + .001)]).T, bc_type=((1, slopes[0]), (1, slopes[1]))) # the diffuser's roof climbs from the flat floor to the panel's arch
    xs = np.linspace(0, .316, 14); zr_ = np.linspace(1.90, ZE, 30); edge = lambda y: XD - .004 - (XD - .004 - TOPX) * np.clip((y - .20) / (TOPY - .20), 0, 1); M.across = 1; loft(M, 'carbon', np.stack([np.stack([xs / .316 * (edge(ramp(z)) + .006), np.full(14, ramp(z)), np.full(14, z)], 1) for z in zr_]), flip=Surf(np.stack([np.stack([xs, np.full(14, ramp(z)), np.full(14, z)], 1) for z in zr_])).normal([[15, 7]])[0][1] > 0); M.across = 0
    roof = [(z, float(ramp(z)) + .003) for z in (ZE - .004, 2.40, 2.32, 2.24, 2.16, 2.08)]
    for x0, tilt in fins: fin(k, x0, [(2.02, .150), (2.10, .118), (ZE - .06, .094), (ZE + .012, .100), (ZE + .030, .150), (ZE + .010, .345)] + roof, tilt=tilt, R=.02)
    fin(k, XD + .001, [(1.96, .160), (2.04, .130), (ZE - .06, .088), (tray_z(XD) - .004, .094), (tray_z(XD) + .012, .128), (tray_z(XD) + .004, .196), (tail_at(XD, .24)[2] + .010, .25), (tail_at(XD - .03, .34)[2] + .006, .352), (ZE - .01, TOPY + .008)] + [(z, y + .006) for z, y in roof[1:]], tilt=side, R=.018, y_=.20)
    for x0, tilt in outer: e = tray_z(x0); fin(k, x0, [(1.96, .160), (2.02, .142), (e - .10, .092), (e - .015, .098), (e + .010, .128), (e - .008, .188), (e - .12, .189)], tilt=tilt)
    # the rain light: the car's own lamps, brought forward to a fitted housing between the fins


def mouth_blade(k, lead, y=.238, chord=.112, angle=9., bow=.004, struts=((.355, .20), (.560, .42)), top=.352, floor=.113, behind=None):
    """In a wide front intake: one thin wing from leg to leg, held by upright vanes. lead: its front edge, [(out, along), ...]; struts: (how far out, how they lean) of each; top: how high they reach; behind: a dark mesh further in, [(out, along), ...]."""
    M = k.M; M.part = 'mouth'; prof = foil(18, .05, .40, .11, .003); f = through(lead); xs = np.linspace(0, np.array(lead)[-1, 0], 26); z = gaussian_filter1d(np.r_[f(xs)[::-1], f(xs)[1:]], 2, mode='nearest')[25:]; a = np.radians(angle); q = prof * chord; W = np.array([np.stack([np.full(len(q), x), y + bow * (x / xs[-1]) ** 2 + q[:, 1] * np.cos(a) + q[:, 0] * np.sin(a), l + q[:, 0] * np.cos(a) - q[:, 1] * np.sin(a)], 1) for x, l in zip(xs, z)]); loft(M, 'carbon', W, flip=Surf(W).normal([[10, 26]])[0][1] < 0, uv=17)
    for x0, tilt in struts: z0 = float(np.interp(x0, xs, z)); o = soften([(z0 - .062, floor - .004), (z0 + .16, floor - .004), (z0 + .16, top), (z0 + .055, top), (z0 - .012, floor + .149)], .016); plate(M, 'carbon', [o], lambda q, h: np.stack([x0 + h - (q[..., 1] - .20) * tilt * .6 + (q[..., 0] - z0) * tilt * .35, q[..., 1], q[..., 0]], -1), .006, cell=.03)
    if behind: xx = np.linspace(0, np.array(behind)[-1, 0], 24); zz = through(behind)(xx); yy = np.linspace(floor - .013, top + .048, 6); [sheet(M, m, np.stack([np.stack([xx, 0 * xx + v, zz + d], 1) for v in yy], 1)) for m, d in (('mesh', 0), ('dark', .02))]


def belly(k, y):
    """Nothing of the car hangs below this height any more, where it is lower than its new blades."""
    k.cut(lambda x, y_, z: np.where(abs(z) < 9, y_ - y, 1.))


def clear(k, boxes):
    """Takes the car's own carbon and plastic away where new parts stand, but leaves the paint around it: boxes (low corner, high corner)."""
    for a, b in boxes: k.cut(lambda x, y, z, a=a, b=b: np.maximum.reduce([a[0] - x, x - b[0], a[1] - y, y - b[1], a[2] - z, z - b[2]]), paint=False)
