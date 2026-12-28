"""Arches that are not parts set onto a car: its own fenders grow. A field moves the fair panels out around a wheel and pulls the edge of the opening onto a true curve, so every line the car has runs on over the new width, and so do the
vents, lamps and shut lines in it. Angles round the wheel as everywhere: 0 forward, 90 up, 180 back."""
import numpy as np
from scipy.ndimage import gaussian_filter1d
from shapes import *
from arch import house
import skin as fairing


def eased(points, soft):
    """Values at angles, [(degrees, value), ...], with their corners eased over `soft` degrees."""
    g = np.arange(-90, 271, 1.); p = np.array(sorted(points), float); v = gaussian_filter1d(np.interp(g, *p.T), soft); return lambda a: np.interp(a, g, v)


def opening(k, end):
    """The edge of the car's own opening as its sheet has it, seen from where the wheel's middle is with the kit on: [(degrees, radius), ...]."""
    w = k.sheet['wheels'][('front', 'rear')[end]]['hub']; e = np.array(k.sheet['arches'][('front', 'rear')[end]]['edge']); a = np.radians(e[:, 0]); f, u = e[:, 1] * np.cos(a), e[:, 1] * np.sin(a) + w[1] - k.hub[end]; b = np.degrees(np.arctan2(u, f)); return [(float(x), float(y)) for x, y in zip(np.where(b < -90, b + 360, b), np.hypot(f, u))]


def lip_of(R):
    """Radius of a new opening at an angle: round above, and running down almost upright below the wheel's middle."""
    return lambda a: (lambda s: np.where(np.sin(s) >= 0, R, np.minimum(R / np.maximum(abs(np.cos(s)), .3) ** .8, .62)))(np.radians(a))


def grown(k, end, R, wide, reach, power=((-40, 2.3), (220, 2.3)), edge=None, hold=((.53, .80), (.66, .93)), sill=(.62, .80), band=.034, crisp=.006, turn=(.009, .003), ease=(8., 8., 3.), along=(), wall=None, floor=.135, inner=None):
    """R: radius of the new opening; wide, reach, power: by angle, how far the body goes out, over what length it runs back to where it was, and how gently it leaves the body (a higher number is gentler); edge: the car's own opening by angle (its sheet knows it);
    hold: between these distances from the middle the widening sets in, low down and (above `sill`) higher up; band, crisp: the flat band along the opening, and how sharp the crest above it is; turn: how far the edge turns in, and its radius; along: more materials that go out with the paint."""
    k.M.part = ('front', 'rear')[end] + ' arch'; print(k.M.part + ', grown'); zc, yc = k.z[end], k.hub[end]; W, L, Q, E = eased(wide, ease[0]), eased(reach, ease[1]), eased(power, 8.), eased(edge or opening(k, end), ease[2]); lip = lip_of(R); side = np.sign(zc)
    def field(P):
        s = np.where(P[:, 0] < 0, -1., 1.); x, y, z = abs(P[:, 0]), P[:, 1], P[:, 2]; dz, dy = z - zc, y - yc; r = np.hypot(dz, dy); a = np.degrees(np.arctan2(dy, -dz)); a = np.where(a < -90, a + 360, a); on = step(.50, .80, x) * (r < 1.35) * (z * side > 0)
        ed, lp = E(a), lip(a); q = r - ed; r2 = r + (lp - .004 - ed) * (1 - step(0, .19, np.maximum(q, 0))) * step(.70, .88, x); rho = np.maximum(r2 - lp, -.05); t = crisp * np.logaddexp(0, (rho - band) / crisp) / (L(a) - band); g = np.maximum(1 - t, 0) ** Q(a)
        up = step(*sill, y); a0, b0 = hold[0][0] + (hold[1][0] - hold[0][0]) * up, hold[0][1] + (hold[1][1] - hold[0][1]) * up; m = np.where(on > 0, r2 / np.maximum(r, 1e-6), 1); return np.stack([s * (x + W(a) * g * step(0, 1, (x - a0) / (b0 - a0)) * on), yc + dy * m, zc + dz * m], 1)
    def grown_(P, N): # directions turn as the field bends space, so fair panels stay fair
        h = 2e-4; Q_ = field(P); J = np.stack([(field(P + np.eye(3)[i] * h) - field(P - np.eye(3)[i] * h)) / (2 * h) for i in range(3)], 2); return Q_, unit(np.linalg.solve(np.swapaxes(J, 1, 2) + 1e-9 * np.eye(3), N[..., None])[..., 0])
    k.P, k.N = grown_(k.P, k.N); k.trim += [i for i, p in enumerate(k.parts) if p['mat'] in along and p['group'] == 'body' and i not in k.trim]
    for i in k.trim:
        p = k.parts[i]; Q_, m = grown_(p['pos'], p['nor']); far = np.linalg.norm(Q_ - p['pos'], axis=1) > 3e-4
        if far.any(): k.parts[i] = {**p, 'pos': Q_, 'nor': m}; k.moved[i] = k.moved.get(i, False) | far[p['idx']].any(1)
    k.renew(); r_ = lambda x, y, z: np.hypot(y - yc, z - zc); ang = lambda y, z: (lambda a: np.where(a < -90, a + 360, a))(np.degrees(np.arctan2(y - yc, -(z - zc)))); rule = lambda x, y, z: np.where((x > .80 * float(np.median([r[1] for r in k.sheet['arches'][('front', 'rear')[end]]['lip']]))) & (y > floor) & (z * side > 0) & (abs(z - zc) < .7), r_(x, y, z) - lip(ang(y, z)) + .0035, 1.); k.cut(rule); k.late.append(lambda body: turned(k, body, end, lip, *turn))
    phi = np.radians(np.linspace(-34, 214, 200)); rL = lip(np.degrees(phi)); x = k.side_x(zc - (rL + .012) * np.cos(phi), np.maximum(yc + (rL + .012) * np.sin(phi), .2), .7); on = np.isfinite(x); xl = gaussian_filter1d(np.interp(phi, phi[on], x[on]), 4) - .002; k.grown_[end] = dict(R=R, phi=phi, rL=rL, xl=xl, x=float(np.median(xl))); k.M.part = 'liners'; house(k, end, phi, np.array([zc, yc]), rL, xl, floor=floor, wall=wall or .52, tall=(R - .006, R + .105))


def borders(P, N, I):
    """The borders of a panel as closed lines of point numbers, longest first."""
    w, first = fairing.weld(P, 1e-5); T = w[I]; T = T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 2] != T[:, 0])]; e = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]); u, i, c = np.unique(np.sort(e, 1), axis=0, return_index=True, return_counts=True); nxt = {}
    for a, b in e[i[c == 1]]: nxt.setdefault(int(a), []).append(int(b)); nxt.setdefault(int(b), []).append(int(a))
    out, used = [], set()
    for s in nxt:
        if s in used: continue
        line = [s]; used.add(s)
        while True:
            n = [q for q in nxt[line[-1]] if q not in used]
            if not n: break
            line.append(n[0]); used.add(n[0])
        out.append(first[line])
    return sorted(out, key=lambda l: -np.linalg.norm(np.diff(P[l], axis=0), axis=1).sum())


def turned(k, body, end, lip, deep, r):
    """The return of a painted panel around a grown opening: in towards the car, softly rounded."""
    k.M.part = ('front', 'rear')[end] + ' arch'
    for P, N, I in body:
        if len(I) < 50 or P[I][..., 0].mean() < 0 and P[I][..., 0].max() < .1: continue
        for l in borders(P, N, I):
            q = P[l]; m = len(l); rr = np.hypot(q[:, 1] - k.hub[end], q[:, 2] - k.z[end]); a = np.degrees(np.arctan2(q[:, 1] - k.hub[end], -(q[:, 2] - k.z[end]))); a = np.where(a < -90, a + 360, a); on = (abs(rr - lip(a)) < .013) & (q[:, 0] > .80) & (q[:, 1] > .14); i = np.flatnonzero(on & np.roll(on, -1))
            if len(i) < 5: continue
            c = unit(np.stack([0 * q[:, 0], k.hub[end] - q[:, 1], k.z[end] - q[:, 2]], 1)); n = N[l]; rows_ = [(q, n), (q + c * r * .3 - n * r * .3, unit(n + c)), (q + c * r - n * r, c), (q + c * r - [deep, 0, 0], c)]; V, VN = np.concatenate([a for a, _ in rows_]), np.concatenate([b for _, b in rows_]); j = (i + 1) % m
            k.M.add('paint', V, VN, np.zeros((len(V), 2)), np.concatenate([np.concatenate([np.stack([i + t * m, j + t * m, j + t * m + m], 1), np.stack([i + t * m, j + t * m + m, i + t * m + m], 1)]) for t in range(3)]))
