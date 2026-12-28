"""Small helpers every part uses: numbers that change along a part said in plain figures, soft steps, aerofoils, outlines with round corners, flat plates."""
import numpy as np
from scipy.interpolate import PchipInterpolator
from surf import *

step = lambda a, b, x: (lambda t: t * t * t * (t * (6 * t - 15) + 10))(np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)) # from 0 at a to 1 at b, starting and ending gently


def soften(p, R, a=15, n=15):
    """An outline in its own plane with its corners rounded: every one that turns by more than `a` degrees. No corner takes more than its share of the side it stands on, so that wide ones never run into each other. R: one number, or one for every place."""
    p = np.asarray(p, float); e = unit(np.roll(p, -1, 0) - p); R = np.where((e * np.roll(e, 1, 0)).sum(1) < np.cos(np.radians(a)), R, 0.); L = np.linalg.norm(np.roll(p, -1, 0) - p, axis=1); share = R / np.maximum(R + np.roll(R, -1), 1e-9); out = [] # (a side is shared out as its two corners need it)
    for i in range(len(p)): a, b = min(R[i], .98 * L[i - 1] * (1 - share[i - 1])), min(R[i], .98 * L[i] * share[i]); out.append(bend(p[i] + unit(p[i - 1] - p[i]) * a, p[i], p[i] + unit(p[(i + 1) % len(p)] - p[i]) * b, n, .55) if min(a, b) > 1e-5 else p[i:i + 1])
    return np.concatenate(out)


def ramp(v):
    """A number that changes along a part, said in plain figures: [start, (how much more, from, to), ...], or just a number, or a function."""
    if callable(v): return v
    if not isinstance(v, (list, tuple)): return lambda x: v + 0 * np.asarray(x, float)
    return lambda x: v[0] + sum(a * step(b, c, x) for a, b, c in v[1:])


def through(points):
    """The same said as places: [(where, how much), ...], with a smooth line through them that never overshoots."""
    if callable(points): return points
    if np.isscalar(points): return lambda x: points + 0 * np.asarray(x, float)
    p = np.array(points, float); f = PchipInterpolator(*p[p[:, 0].argsort()].T); return lambda x: f(np.clip(x, p[:, 0].min(), p[:, 0].max()))


def curve(points, step_=.012, soft=.04, R=None):
    """A line seen from above, (x, z), through places. R: round corners between straight stretches, as in a drawing; without it a smooth line through all of them."""
    p = np.asarray(points, float)
    if R is not None: return smooth_poly(p, R, step_, soft)
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; t = np.linspace(0, d[-1], 400); return resample(np.stack([PchipInterpolator(d, p[:, k])(t) for k in (0, 1)], 1), step_, soft)


def from_middle(line, x0=-1e-6):
    """A line across the whole car cut down to its right half: it starts exactly on the middle."""
    z = np.interp(0, *(line[np.argsort(line[:, 0])]).T); q = line[line[:, 0] > .004]; return np.concatenate([[[0, z]], q]) if q[0, 0] < q[-1, 0] else np.concatenate([q, [[0, z]]])


def foil(n=34, camber=.055, at=.42, thick=.115, blunt=.004):
    """An aerofoil upside down, with a blunt tail: from the tail over the lower (sucking) side to the nose and back on top. Shares of its own length."""
    b = np.linspace(0, np.pi, n); x = (1 - np.cos(b)) / 2; t = 5 * thick * (.2969 * np.sqrt(x) - .126 * x - .3516 * x ** 2 + .2843 * x ** 3 - .1015 * x ** 4) + blunt * x; m, p = camber, at; c = np.where(x < p, m / p ** 2 * (2 * p * x - x * x), m / (1 - p) ** 2 * (1 - 2 * p + 2 * p * x - x * x)); return np.concatenate([np.stack([x, -c - t], 1)[::-1], np.stack([x, -c + t], 1)[1:]])


def outward(line):
    """Directions along a line seen from above, and the ones that point away from the car."""
    d = unit(np.gradient(line, axis=0)); d[0] = (np.sign(d[0, 0]), 0) if abs(line[0, 0]) < 1e-9 else d[0]; d[-1] = (np.sign(d[-1, 0]), 0) if abs(line[-1, 0]) < 1e-9 else d[-1]; o = np.stack([-d[:, 1], d[:, 0]], 1); N = len(line); return d, o if (o[N // 2] * line[N // 2]).sum() > 0 else -o


def tire_room(t, z, hub, P, steer=0., lift=0., low=0.):
    """How far points of the car, right side, lie from a tire: negative inside it. t: its R, width, x (how far out its middle stands), camber in degrees, pivot; z, hub: where the wheel's middle is. steer in radians about the place where the car's own wheel stands
    (`pivot`: the game turns it there, so a wheel that stands further out swings wide), lift: how far it has come up on its springs, low: how much lower it stands at stock height."""
    R, h = t['R'], t['width'] / 2; half = np.array(t['shoulder'] if 'shoulder' in t else [(0, R), (h - .053, R - .0005), (h - .026, R - .002), (h - .013, R - .006), (h - .007, R - .010), (h, R - .018), (h + .003, R - .032), (h + .004, R - .055), (h + .001, R - .085)]); c, a = np.radians(t['camber']), steer
    q = P - [t['pivot'], hub - low + lift, z]; q = np.stack([q[:, 0] * np.cos(a) - q[:, 2] * np.sin(a), q[:, 1], q[:, 0] * np.sin(a) + q[:, 2] * np.cos(a)], 1) - [t['x'] - t['pivot'], 0, 0]; x, r = abs(q[:, 0] * np.cos(c) + q[:, 1] * np.sin(c)), np.hypot(q[:, 1] * np.cos(c) - q[:, 0] * np.sin(c), q[:, 2]); g = np.stack([x, r], 1); out = np.full(len(P), 9.); deep = np.full(len(P), -9.)
    for u, v in zip(half[:-1], half[1:]): d = v - u; s = np.clip((g - u) @ d / (d @ d), 0, 1); out = np.minimum(out, np.linalg.norm(g - u - s[:, None] * d, axis=1)); n = np.array([-d[1], d[0]]) / np.linalg.norm(d); deep = np.maximum(deep, (g - u) @ n)
    return np.where(deep < 0, np.maximum(deep, -out), out)


def mesh_of(draw):
    """A few triangles on their own: draw(m) puts them into an empty Mesh. Points, directions, cloth, triangles of its only material."""
    m = Mesh(); draw(m); m = next(iter(m.done().values())); return m['P'], m['N'], m['U'], m['I']
