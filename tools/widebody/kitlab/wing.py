"""Wings and what holds them, and tails that grow out of the trunk. Each is a choice of its own (`choice`), so that a kit can offer several: the lab and the game show one at a time."""
import numpy as np
from scipy.interpolate import CubicSpline
from scipy.ndimage import gaussian_filter1d
from shapes import *


def wing(k, half, chord, angle, lead, height, gurney=.010, camber=.055, at=.42, thick=.115, n=28, flap=None, choice='wing'):
    """A straight wing. half: half its span; chord, angle (degrees), lead (where its front edge lies along the car), height: numbers, or ramps along its half from 0 in the middle to 1 at the tip; gurney: height of the small upright lip along its tail (0: none).
    flap: a second, small wing in the wash of the first, dict(chord, angle, gap, over, gurney): how high its nose stands above the tail of the first, and how far it reaches forward over it; the first one is then best given gurney=0."""
    M = k.M; M.set = choice; M.part = 'wing'; print('wing'); prof = foil(26, camber, at, thick); xs = np.linspace(0, half, n); r = xs / half; c, a, z, y = (ramp(v)(r) for v in (chord, angle, lead, height)); a = np.radians(a); W = []
    for i in range(n): q = prof * c[i]; cs, sn = np.cos(a[i]), np.sin(a[i]); W.append(np.stack([np.full(len(q), xs[i]), y[i] + q[:, 1] * cs + q[:, 0] * sn, z[i] + q[:, 0] * cs - q[:, 1] * sn], 1))
    W = np.array(W); loft(M, 'carbon', W, flip=Surf(W).normal([[20, 20]])[0][1] > 0, uv=25); e = np.stack([W[:, 0], W[:, -1]], 1); sheet(M, 'carbon', e, np.broadcast_to([0, 0, 1.], e.shape), np.zeros((*e.shape[:2], 2)))
    if flap: q_ = flap; F = second(xs, W, *(ramp(q_[v])(r) for v in ('chord', 'angle')), q_.get('gap', .012), q_.get('over', .008)); loft(M, 'carbon', F, flip=Surf(F).normal([[20, 8]])[0][1] > 0, uv=25); e = np.stack([F[:, 0], F[:, -1]], 1); sheet(M, 'carbon', e, np.broadcast_to([0, 0, 1.], e.shape), np.zeros((*e.shape[:2], 2)))
    for te, gurney in ((W[:, -1], gurney), *([(F[:, -1], flap.get('gurney', .007))] if flap else [])):
      if not gurney: continue
      g = np.stack([te + [0, -.001, -.004], te + [0, gurney, -.001], te + [0, gurney, .002], te + [0, -.004, .0015]], 1)
      for i, j, m in ((0, 1, [0, .25, -1]), (1, 2, [0, 1, 0]), (2, 3, [0, 0, 1])): q = g[:, [i, j]]; sheet(M, 'carbon', q, np.broadcast_to(unit(np.array(m, float)), q.shape), np.zeros((*q.shape[:2], 2))) # (too narrow for a weave: it would look like a row of stitches)
    k.wing_ = (xs, W); M.set = ''


def second(xs, W, chord, angle, gap, over):
    """The sections of a flap behind a wing's sections W: air slips through the slot between the two and keeps to the flap's underside."""
    prof = foil(18, .06, .38, .12, .005); a = np.radians(angle); out = []
    for i, x in enumerate(xs): q = prof * chord[i]; cs, sn = np.cos(a[i]), np.sin(a[i]); y, z = W[i, -1, 1] + gap, W[i, -1, 2] - over; out.append(np.stack([np.full(len(q), x), y + q[:, 1] * cs + q[:, 0] * sn, z + q[:, 0] * cs - q[:, 1] * sn], 1))
    return np.array(out)


def endplates(k, outline, round_=.034, bow=(1.2, .07, .010), t=.007, bolts_=(), choice='wing'):
    """The plates at a wing's tips. outline: in side view (along, up); bow: below this height, over that much, they lean out by the last number; bolts_: places of the screws that hold them, (along, up)."""
    M = k.M; M.set = choice; M.part = 'endplates'; half = k.wing_[0][-1]; plate(M, 'carbon', [soften(outline, round_)], lambda q, h: np.stack([half + h + bow[2] * np.clip((bow[0] - q[..., 1]) / bow[1], 0, 1) ** 2, q[..., 1], q[..., 0]], -1), t)
    for z, y in bolts_: bolt(M, [half + t / 2 + .0001, y, z], [1, 0, 0], .0045)
    M.set = ''


def deck_under(k, x, z0, z1, wide=.06):
    """The trunk's own surface around a foot, as a formula: height and direction at any place near (x, between z0 and z1). Fitted to rays, so that a foot follows it exactly and not its facets."""
    g = np.stack([a.ravel() for a in np.meshgrid(np.linspace(x - wide, x + wide, 7), np.linspace(z0, z1, 12), indexing='ij')], 1); y = k.top_y(*g.T); ok = np.isfinite(y); ok &= y > np.median(y[ok]) - .05; g, y = g[ok], y[ok]; zm = (z0 + z1) / 2; Q = lambda a, b: np.stack([1 + 0 * a, a - x, b - zm, (a - x) ** 2, (b - zm) ** 2, (a - x) * (b - zm)], -1)
    for _ in range(4): c = np.linalg.lstsq(Q(*g.T), y, rcond=None)[0]; e = abs(y - Q(*g.T) @ c); ok = e < max(.002, 2.5 * np.median(e)); g, y = g[ok], y[ok]
    print('  the wing\'s feet fit the deck within %.1f mm' % (1e3 * abs(y - Q(*g.T) @ c).max())); deck = lambda a, b: Q(np.asarray(a, float), np.asarray(b, float)) @ c
    return deck, lambda a, b: unit(np.array([-(deck(a + 1e-3, b) - deck(a - 1e-3, b)) / 2e-3, 1., -(deck(a, b + 1e-3) - deck(a, b - 1e-3)) / 2e-3]))


def necks(k, x, foot, under, over, hold, eyes=(), t=.010, round_=.034, pad=(.036, .014), shade=True, bolts_=(), tail=.012, choice='wing'):
    """Swan necks: two plates that stand on the deck, bend over the wing and hold it from above. x: how far out they stand; foot: (from, to) along the car; under, over: the outline (along, up) from the foot's rear end up to the wing's nose, and back from behind the
    wing over the top down to the foot's front end; hold: places along the car where they lie on the wing; eyes: openings, each (outline, corner radius); bolts_: screws through neck and wing, (along, height or None for just above the wing); tail: how round the upper corner behind the wing is. The outline is one closed line: `under` has to end just above the wing's top, in front of the first place in `hold`."""
    M = k.M; M.set = choice; M.part = 'necks'; xs, W = k.wing_; i = np.interp(x, xs, np.arange(len(xs))); w = W[int(i)] * (1 - i % 1) + W[min(int(i) + 1, len(W) - 1)] * (i % 1); w = w[len(w) // 2:]; top = lambda z: float(np.interp(z, w[:, 2], w[:, 1])) - .003; z0, z1 = foot; deck, up = deck_under(k, x, z0 - .012, z1 + .022)
    o = [(z0 + .023, deck(x, z0 + .023) + .006), (z1 - .033, deck(x, z1 - .033) + .006), *under, *((z, top(z)) for z in hold), (hold[-1] + .002, top(hold[-1]) + .026), *over]; plate(M, 'metal', [soften(o, [.006, .006, *[round_] * (len(under) - 1), .012, *[.010] * (len(hold) - 1), .009, tail, *[round_] * len(over)])] + [soften(e, r) for e, r in eyes], lambda q, h: np.stack([x + h, q[..., 1], q[..., 0]], -1), t, arc=.19)
    a, r = pad; pad_ = lambda g: soften([(-a - g, z0 - g), (a + g, z0 - g), (a + g, z1 + g), (-a - g, z1 + g)], r); on = lambda h0: (lambda q, h: np.stack([x + q[..., 0], deck(x + q[..., 0], q[..., 1]) + h0 + h, q[..., 1]], -1)); plate(M, 'rubber', [pad_(.0025)], on(.0006), .0022, edge=.0006, back=False); plate(M, 'metal', [pad_(0)], on(.0045), .0056, edge=.0014, back=False) # a foot shaped to the trunk, on a thin gasket
    if shade: gg = np.stack(np.meshgrid(np.linspace(-a - .042, a + .042, 17), np.linspace(z0 - .042, z1 + .042, 28), indexing='ij'), 2); d = np.hypot(np.maximum(abs(gg[..., 0]) - a, 0), np.maximum(abs(gg[..., 1] - (z0 + z1) / 2) - (z1 - z0) / 2, 0)); k.SHADES[choice] = .62 * np.exp(-(d / .014)) * (1 - step(.02, .042, d)); sheet(M, 'contact', np.stack([x + gg[..., 0], deck(x + gg[..., 0], gg[..., 1]) + .0010, gg[..., 1]], 2)) # the shade the foot throws on the trunk around it: it goes when the wing goes
    for dx in (-a * .61, a * .61):
        for z in (z0 + .023, z1 - .023): bolt(M, [x + dx, float(deck(x + dx, z)) + .0074, z], up(x + dx, z), .0045)
    for z, y in bolts_: y = top(z) + .020 if y is None else y; bolt(M, [x + t / 2 + .0002, y, z], [1, 0, 0], .004); bolt(M, [x - t / 2 - .0002, y, z], [-1, 0, 0], .004)
    M.set = ''


def low_wing(k, path, bends, chord=(.262, (-.030, .35, .9)), angle=9.5, lead=1.985, sweep=(.030, .060), stands=None, camber=.058, thick=.108, choice='wing'):
    """A low and wide wing whose tips bend down in one piece. path: seen from behind, (out, up) from the middle to the tip, with its bends; sweep: how far its front edge runs back towards the tips, and in the bend; stands: (how far out, outline (along, up), radius) of the two blades that carry it; None in an outline's height means the wing's underside."""
    M = k.M; M.set = choice; M.part = 'wing'; p = smooth_poly(path, bends, .006, .012); p = p[p[:, 0] >= 0]; p[0, 0] = 0; s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; n = len(p); d = unit(np.gradient(p, axis=0)); d[0] = 1, 0; nr = np.stack([-d[:, 1], d[:, 0]], 1); L = s[-1]; tip = step(L - .20, L - .06, s)
    c = ramp(chord)(s) - .075 * step(L - .115, L, s); a = np.radians(angle - 3 * step(.25, .7, s) - (angle - 3) * tip); z = lead + sweep[0] * (s / L) ** 2 + sweep[1] * step(L - .13, L, s); th = 1 - .55 * tip; prof = foil(26, camber, .42, thick); W = []
    for i in range(n): q = prof * [c[i], c[i] * th[i]]; cs, sn = np.cos(a[i]), np.sin(a[i]); u = q[:, 1] * cs + q[:, 0] * sn; W.append(np.stack([p[i, 0] + nr[i, 0] * u, p[i, 1] + nr[i, 1] * u, z[i] + q[:, 0] * cs - q[:, 1] * sn], 1))
    W = np.array(W); S = Surf(W); loft(M, 'carbon', W, flip=S.normal([[20, 40]])[0][1] < 0, us=np.unique(np.r_[np.arange(0, n * .85, 5), np.arange(int(n * .8), n, 1.), n - 1]), uv=25); e = W[-1]; h = len(e) // 2; sheet(M, 'carbon', np.stack([e[:h + 1], e[::-1][:h + 1]], 1), np.broadcast_to([0, -1., 0], (h + 1, 2, 3))); g = np.stack([W[:, 0], W[:, -1]], 1); sheet(M, 'carbon', g, np.broadcast_to([0, 0, 1.], g.shape), np.zeros((*g.shape[:2], 2)))
    if stands: x, o, r = stands; w = W[int(np.argmin(abs(p[:, 0] - x)))][:26][::-1]; low = lambda z: float(np.interp(z, w[:, 2], w[:, 1])) + .004; M.part = 'stands'; plate(M, 'metal', [soften([(a, low(a) if b is None else b) for a, b in o], r)], lambda q, h: np.stack([x + h, q[..., 1], q[..., 0]], -1), .0085, arc=.19)
    M.set = ''


def ducktail(k, edge, reach=.25, high=.052, kick=.012, parts=((0, .6055, 40, (0, 1)), (.6095, .735, 14, (1, 1))), fade_=(.40, .735), thin_=(.60, .737), mat='paint', choice='tail'):
    """A tail bonded onto the trunk: the trunk's own surface, lifted by a curve that starts flat and ends in a kick. edge: where it ends, seen from above, [(out, along), ...]; reach: how far forward it begins; high: how high it ends;
    parts: its pieces, as a trunk lid and the shoulders beside it, (from, to, how many sections, closed at which ends); fade_: over what stretch it runs out sideways."""
    M = k.M; M.set = choice; M.part = 'ducktail'
    for x0, x1, n, wall in parts:
        f = CubicSpline(*np.array(edge, float).T, bc_type=((1, 0), 'not-a-knot')); x = np.linspace(x0, x1, n); ze = f(x); far = (reach * (1 - .965 * step(*thin_, x)))[:, None]; t = np.linspace(0, 1, 34); X, Z = np.broadcast_arrays(x[:, None], ze[:, None] - .003 - far * (1 - t)); Y = k.top_y(X, Z, 1.3)
        u, v = (X - x0) / (x1 - x0), (Z - ze[:, None]) / reach; T = np.stack([u ** i * v ** j for i in range(5) for j in range(5 - i)], -1); ok = np.isfinite(Y); [ok := ok & (abs(Y - T @ np.linalg.lstsq(T[ok], Y[ok], rcond=None)[0]) < lim) for lim in (.05, .015, .004)]; c = np.linalg.lstsq(T[ok], Y[ok], rcond=None)[0]; base = T @ c; e = np.where(ok, Y - base, 0); base = base + gaussian_filter1d(gaussian_filter1d(e, 1.5, axis=0, mode='nearest'), 1.5, axis=1, mode='nearest'); print('  the tail follows the trunk within %.2f mm' % (1e3 * abs((Y - base)[ok]).max()))
        fade = 1 - step(*fade_, x)[:, None]; h = high * fade + .0002; y = base + .0009 + h * t ** 2.8; top_ = np.stack([X, y, Z + kick * fade * t ** 6], 2); d = unit(top_[:, -1] - top_[:, -2]); r_ = .0010 + .0028 * fade; nn = np.stack([0 * d[:, 0], d[:, 2], -d[:, 1]], 1); m_ = top_[:, -1] - nn * r_; nose = [m_ + r_ * (nn * np.cos(w) + d * np.sin(w)) for w in np.linspace(0, np.radians(150), 8)[1:]]; end = np.stack([x, base[:, -1] - .014, ze - .008], 1); q = nose[-1]; under = [q + (end - q) * w + np.stack([0 * x, -.004 * fade[:, 0], -.010 * fade[:, 0]], 1) * np.sin(np.pi * w) for w in np.linspace(0, 1, 8)[1:]]
        first = top_[:, 0] + [0, -.0014, 0]; P = np.concatenate([top_, np.stack(nose + under, 1)], 1); loft(M, mat, P, flip=Surf(P).normal([[n // 2, 10]])[0][1] < 0); lip = np.stack([first, top_[:, 0]], 1); sheet(M, mat, lip, np.broadcast_to([0, .5, -.866], lip.shape))
        for i, on in ((0, wall[0]), (n - 1, wall[1])):
            if on: g = P[i]; w = len(g) // 2; e = np.stack([g[:w], g[::-1][:w]], 1); sheet(M, mat, e, np.broadcast_to([1. if i else -1., 0, 0], e.shape))
    M.set = ''
