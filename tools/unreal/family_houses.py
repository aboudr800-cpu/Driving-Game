"""Builds the family houses of the big map's neighborhoods and what stands round them: lap siding board by board, shingles course by course, porches, garages with sectional doors, gutters, chimneys, fences, mailboxes, pools.
    python tools/unreal/family_houses.py unreal/Import/City [name ...]        after city_parts.py, whose tools it uses; adds its models to city.json as SM_City_Home* and SM_Town_*
A house's front looks at -X with the garage towards +Y or -Y; metres, Z up, 0 at the ground of its lot. drive: the middle of the garage door across the front, and how far behind the house's foremost line it stands."""
import json, os, sys, numpy as np
from PIL import Image
from scipy import ndimage as nd
OUT = sys.argv[1]; ONLY = sys.argv[2:]; sys.argv = ['', '', OUT]; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_parts import House, A, cooler, paint
LAP, UP = .165, A(0, 0, 1)  # how much of a board shows
class Home(House):
    def __init__(s, seed, side, trim='G_white', door='Door0', roof='Shingle0', foot='Concrete', shutters=None): super().__init__(seed); s.side, s.trim, s.door, s.roof_, s.foot, s.shut = side, trim, door, roof, foot, shutters; s.pane = 0
    def face(s, o, r, n):  # tools for one wall: u along it, z up, e out of it
        o, r, n = A(*o), A(*r), A(*n); P = lambda u, z, e=0.: o + r * u + UP * z + n * e; return P, lambda slot, u0, z0, e0, u1, z1, e1, **k: s.box(slot, P(u0, z0, e0), P(u1, z1, e1), **k)
    def boards(s, P, n, r, runs, z0, z1, slot=None):
        """Lapped boards from z0 to z1. runs(z): the stretches [from, to] there are at a height; every board leans out at its foot and throws a line of shadow."""
        slot = slot or s.side; k = 0; z = z0; n, r = A(*n), A(*r); quads, looks, places, lips, lp = [], [], [], [], []
        while z < z1 - 1e-6:
            t = min(z + LAP, z1); lo, hi = runs(z + 1e-4), runs(t - 1e-4); lean = n + UP * .09; lean /= np.linalg.norm(lean)
            for (a, b), (c, d) in zip(lo, hi):
                if b - a < .02: continue
                quads.append([P(a, z, .022), P(b, z, .022), P(d, t, .006), P(c, t, .006)]); places.append([(a / 2.4, -z / 2.4), (b / 2.4, -z / 2.4), (d / 2.4, -t / 2.4), (c / 2.4, -t / 2.4)]); lips.append([P(a, z, 0), P(b, z, 0), P(b, z, .022), P(a, z, .022)]); lp.append([(a, 0), (b, 0), (b, .02), (a, .02)])
            z = t
        if quads: s.quads(slot, quads, lean, places); s.quads(slot, lips, -UP, lp)
    def wall(s, o, r, n, L, h, holes=(), gable=0., slot=None, corner=True):
        """A wall L long and h high with holes [u0, u1, z0, z1] in it; gable: how much higher its middle reaches."""
        P, at = s.face(o, r, n); edge = lambda z: (0., L) if z <= h else ((z - h) / gable * L / 2, L - (z - h) / gable * L / 2)
        def runs(z):
            a, b = edge(z); out = []
            for u0, u1, z0, z1 in sorted(q[:4] for q in holes if q[2] <= z < q[3]): out.append((a, max(a, u0))); a = max(a, u1)
            return out + [(a, b)]
        top = h + gable; cuts = sorted({0., h, top} | {float(z) for q in holes for z in q[2:4] if 0 < z < top})
        for a, b in zip(cuts[:-1], cuts[1:]): b - a > 1e-6 and s.boards(P, n, r, runs, a, b, slot)
        if corner: [at(s.trim, u - .0, 0, -.02, u + e * .13, h, .045, tile=2.) for u, e in ((0, 1), (L, -1))]
        at(s.foot, -.05, -4., -.2, L + .05, .02, .06, tile=2.4)
    def window(s, P, at, u0, u1, z0, z1, across=2, up=2, shut=True):
        """Casing, sill, two sashes with their bars, glass set in, sometimes shutters beside it."""
        t = .105; q = s.trim; at(q, u0 - t, z0 - .02, -.06, u0, z1 + t, .05); at(q, u1, z0 - .02, -.06, u1 + t, z1 + t, .05); at(q, u0 - t - .03, z1 + .0, -.06, u1 + t + .03, z1 + t + .02, .065); at(q, u0 - t - .04, z0 - .07, -.06, u1 + t + .04, z0, .10); s.pane += 1; g = -.045; c = s.pane
        s.quads('HomeGlass', [P(u0, z0, g), P(u1, z0, g), P(u1, z1, g), P(u0, z1, g)], P(0, 0, 1) - P(0, 0, 0), [(c + .02, .98), (c + .98, .98), (c + .98, .02), (c + .02, .02)]); m = (z0 + z1) / 2
        for a, b, c0, c1, e in ((u0, u1, z0, z0 + .05, -.005), (u0, u1, z1 - .05, z1, -.005), (u0, u0 + .045, z0, z1, -.005), (u1 - .045, u1, z0, z1, -.005), (u0, u1, m - .025, m + .025, -.0)): at(q, a, c0, -.05, b, c1, e)
        [at(q, u - .011, z0, -.05, u + .011, z1, -.022) for u in np.linspace(u0, u1, across + 1)[1:-1]]; [at(q, u0, z - .011, -.05, u1, z + .011, -.022) for z in np.linspace(z0, z1, up * 2 + 1)[1:-1]]
        if shut and s.shut and u1 - u0 < 1.5:
            w = (u1 - u0) * .42
            for a in (u0 - t - w - .02, u1 + t + .02): at(s.shut, a, z0 - .03, 0, a + w, z1 + .05, .045); [at(s.shut, a + .05, z, .045, a + w - .05, z + .035, .06) for z in np.arange(z0 + .06, z1 - .06, .075)]
    def entry(s, P, at, u, z, wide=.95, high=2.1, lights=True):
        """The front door in six panels, glass beside it, a knob, a bell, a mat, a lamp to each side."""
        q = s.trim; a, b = u - wide / 2, u + wide / 2; s.pane += 1; c = s.pane; out = (a - .42, b + .42) if lights else (a - .02, b + .02)
        at(s.door, a, z + .02, -.09, b, z + high, -.04)
        for i in range(2):
            for lo, hi in ((.12, .72), (.84, 1.44), (1.56, 1.94)): x0 = a + .11 + i * (wide / 2 - .035); at(s.door, x0, z + lo, -.04, x0 + wide / 2 - .185, z + hi, -.022); at(s.door, x0 + .05, z + lo + .05, -.022, x0 + wide / 2 - .235, z + hi - .05, -.012)
        s.box('G_steel', P(b - .1, z + .98, -.04), P(b - .055, z + 1.03, .035)); s.box('G_steel', P(b - .1, z + 1.16, -.04), P(b - .055, z + 1.21, -.02))
        if lights: [(s.quads('HomeGlass', [P(e, z + .1, -.05), P(e + .32, z + .1, -.05), P(e + .32, z + high, -.05), P(e, z + high, -.05)], P(0, 0, 1) - P(0, 0, 0), [(c + .1, .98), (c + .4, .98), (c + .4, .02), (c + .1, .02)]), [at(q, e, z + k, -.05, e + .32, z + k + .025, -.02) for k in (.1, .6, 1.1, 1.6)]) for e in (out[0] + .04, b + .06)]
        [at(q, e, z, -.09, e + .06, z + high + .0, .02) for e in (a - .06, b)]; at(q, out[0] - .11, z + high, -.09, out[1] + .11, z + high + .16, .07); [at(q, e, z, -.09, e + .11, z + high, .05) for e in (out[0] - .11, out[1])]; at('G_dark', a - .05, z, .1, b + .05, z + .015, .65); at('G_dark', a, z - .0, -.09, b, z + .03, .04)
        for e in (out[0] - .34, out[1] + .22): at('G_black', e, z + 1.72, 0, e + .12, z + 2.0, .04); at('G_warm', e + .01, z + 1.72, .05, e + .11, z + 1.93, .15); at('G_black', e - .01, z + 1.93, .03, e + .13, z + 1.97, .17); at('G_black', e, z + 1.69, .04, e + .12, z + 1.72, .16)
    def garage(s, P, at, u0, u1, high, glass=True):
        """A sectional door: four leaves, each with raised panels, the upper one with glass, on a level with the drive."""
        q = s.trim; [at(q, e, 0, -.12, e + .14, high + .14, .05) for e in (u0 - .14, u1)]; at(q, u0 - .14, high, -.12, u1 + .14, high + .16, .06); n = max(2, round((u1 - u0) / 1.2)); w = (u1 - u0) / n; h = high / 4; s.pane += 1
        for j in range(4):
            at(s.trim, u0, j * h + .006, -.16, u1, (j + 1) * h - .006, -.11)
            for i in range(n):
                a, b, lo, hi = u0 + i * w + .09, u0 + (i + 1) * w - .09, j * h + .09, (j + 1) * h - .09
                if j == 3 and glass: s.quads('HomeGlass', [P(a, lo, -.105), P(b, lo, -.105), P(b, hi, -.105), P(a, hi, -.105)], P(0, 0, 1) - P(0, 0, 0), [(s.pane + .1, .6), (s.pane + .9, .6), (s.pane + .9, .4), (s.pane + .1, .4)]); [at(s.trim, x - .012, lo, -.11, x + .012, hi, -.09) for x in (a, (a + b) / 2, b)]
                else: at(s.trim, a, lo, -.11, b, hi, -.098); at(s.trim, a + .05, lo + .05, -.098, b - .05, hi - .05, -.085)
        at('G_dark', u0, 0, -.15, u1, .03, -.09); at('G_black', (u0 + u1) / 2 - .08, .32, -.1, (u0 + u1) / 2 + .08, .36, -.06)
    def gable_roof(s, x0, x1, y0, y1, z, rise, along='y', over=.5, front=.35, open_=(1, 1)):
        """Two slopes of shingles over a block, its ridge along y or x; boards at its edges, gutters and pipes. z: where the walls end. front: how far it reaches past the gables."""
        t = lambda a, b, z_: A(a, b, z_) if along == 'y' else A(b, a, z_)  # a: across the ridge, b: along it
        a0, a1, b0, b1 = (x0, x1, y0, y1) if along == 'y' else (y0, y1, x0, x1); half = (a1 - a0) / 2; m = (a0 + a1) / 2; k = rise / half; run = half + over; L = np.hypot(run, run * k); b0 -= front * open_[0]; b1 += front * open_[1]; n = int(round(L / .19)); step = run / n; thick = .013
        for e in (-1, 1):
            up = t(e * k, 0, 1.) / np.hypot(1, k); P, U, E, V = [], [], [], []
            for j in range(n):  # j 0 at the eaves
                r0, r1 = run - j * step, run - (j + 1) * step - .0; z0, z1 = z + (half - r0) * k, z + (half - r1) * k; c = int(s.r.integers(8)) * .125 + j % 2 * .0625; g0, g1 = up * (.20 + thick), up * .20; P.append([t(m + e * r0, b0, z0) + g0, t(m + e * r0, b1, z0) + g0, t(m + e * r1, b1, z1) + g1, t(m + e * r1, b0, z1) + g1]); v0, v1 = j / 16, (j + 1) / 16; U.append([(b0 / 2.4 + c, -v0), (b1 / 2.4 + c, -v0), (b1 / 2.4 + c, -v1), (b0 / 2.4 + c, -v1)]); E.append([t(m + e * r0, b0, z0) + g1, t(m + e * r0, b1, z0) + g1, t(m + e * r0, b1, z0) + g0, t(m + e * r0, b0, z0) + g0]); V.append([(0, 0), (1, 0), (1, .01), (0, .01)])
            s.quads(s.roof_, P, up, U); s.quads(s.roof_, E, t(e, 0, 0.), V); lo, hi = z + (half - run) * k, z + rise; q0 = [t(m + e * run, b0, lo), t(m + e * run, b1, lo), t(m, b1, hi), t(m, b0, hi)]; s.quads(s.trim, [q0], -up, [(0, 0), (4, 0), (4, 4), (0, 4)])
            s.quads(s.trim, [[t(m + e * run, b0, lo), t(m + e * run, b1, lo), t(m + e * run, b1, lo) + up * .2, t(m + e * run, b0, lo) + up * .2]], t(e, 0, 0.), [(0, 0), (4, 0), (4, .1), (0, .1)])
            for b, sg in ((b0, -1), (b1, 1)): s.quads(s.trim, [[t(m + e * run, b, lo) - UP * .02, t(m, b, hi) - UP * .02, t(m, b, hi) + UP * .205 * np.hypot(1, k), t(m + e * run, b, lo) + up * .205]], t(0, sg, 0.), [(0, 0), (3, 0), (3, .1), (0, .1)])
            g = m + e * (run + .06); s.box(s.trim, t(g - .06, b0 + .05, lo + .08), t(g + .06, b1 - .05, lo + .2)); s.quads('G_dark', [[t(g - .05, b0 + .06, lo + .202), t(g + .05, b0 + .06, lo + .202), t(g + .05, b1 - .06, lo + .202), t(g - .05, b1 - .06, lo + .202)]], UP, [(0, 0), (.1, 0), (.1, 3), (0, 3)])
            for b, sg in ((b0, 1), (b1, -1)):  # the pipe goes back to the wall and down
                if not open_[0 if sg > 0 else 1]: continue
                y = b + sg * (front + .22); w = m + e * (half + .06); s.bar(s.trim, t(g, y, lo + .1), t(w, y, lo - .3), .07); s.bar(s.trim, t(w, y, lo - .3), t(w, y, .25), .07); s.bar(s.trim, t(w, y, .25), t(w + e * .35, y, .08), .07)
        top = z + rise + .2 * np.hypot(1, k) + .01; c = np.arange(b0, b1 - .01, .28); [s.quads(s.roof_, np.stack([[t(m, b, top + .02), t(m, min(b + .3, b1), top + .008), t(m + e * .16, min(b + .3, b1), top + .008 - .16 * k), t(m + e * .16, b, top + .02 - .16 * k)] for b in c]), t(e * k, 0, 1.) / np.hypot(1, k), np.tile([[(0, 0), (.15, 0), (.15, .08), (0, .08)]], (len(c), 1, 1))) for e in (-1, 1)]
    def porch(s, x0, x1, y0, y1, z, high, posts, rail=True, stairs=None):
        """A covered porch before the front: a deck of boards, square posts with caps, a railing, steps, a roof that leans on the house."""
        q = s.trim; s.box(s.foot, (x0 + .06, y0 + .06, -2.), (x1, y1 - .06, z - .06), 2.4); c = np.arange(x0, x1, .142); [s.box('Deck', (a, y0, z - .05), (min(a + .136, x1), y1, z)) for a in c]; s.box(q, (x0 - .02, y0 - .02, z - .26), (x0 + .02, y1 + .02, z - .05)); ys = np.linspace(y0 + .12, y1 - .12, posts)
        for y in ys: s.box(q, (x0 + .05, y - .09, z), (x0 + .23, y + .09, high)); s.box(q, (x0 + .01, y - .13, z), (x0 + .27, y + .13, z + .24)); s.box(q, (x0 + .02, y - .12, high - .14), (x0 + .26, y + .12, high)); s.box(q, (x0 + .03, y - .11, z + 1.0), (x0 + .25, y + .11, z + 1.06))
        s.box(q, (x0 + .03, y0, high), (x0 + .25, y1, high + .26)); [s.box(q, (x0 + .1, y, high), (x1, y + .16, high + .26)) for y in (y0, y1 - .16)]; s.box(q, (x0 + .1, y0 + .1, high + .10), (x1, y1 - .1, high + .13)); s.box('G_glow', ((x0 + x1) / 2 - .08, (y0 + y1) / 2 - .08, high + .06), ((x0 + x1) / 2 + .08, (y0 + y1) / 2 + .08, high + .1))
        gate = stairs if stairs is not None else (ys[0] + ys[-1]) / 2
        if rail:
            def fence(a, b):
                a, b = A(*a), A(*b); l = np.linalg.norm(b - a); [s.bar(q, a + UP * h_, b + UP * h_, .055) for h_ in (.12, .92)]; [s.bar(q, a + (b - a) * t + UP * .12, a + (b - a) * t + UP * .9, .032) for t in (np.arange(.12, l - .05, .125) / l)]
            for a, b in zip(ys[:-1], ys[1:]):
                if not a - .1 < gate < b + .1: fence((x0 + .14, a + .09, z), (x0 + .14, b - .09, z))
            [fence((x0 + .23, y, z), (x1 - .03, y, z)) for y in (y0 + .12, y1 - .12)]
        k = max(1, int(round(z / .17))); [s.box(s.foot, (x0 - .30 * (k - i), gate - .85, -.6), (x0 - .30 * (k - i - 1) + .02, gate + .85, z * (i + 1) / (k + 1)), 1.6) for i in range(k)]
        run = x1 - x0 + .35; rise = run * .33; up = A(-.33, 0, 1) / np.hypot(1, .33); n = int(run / .19); lo = high + .26; P, U = [], []
        for j in range(n): r0, r1 = j / n, (j + 1) / n; P.append([A(x0 - .35 + run * r0, y0 - .3, lo + rise * r0 - .02) + up * .113, A(x0 - .35 + run * r0, y1 + .3, lo + rise * r0 - .02) + up * .113, A(x0 - .35 + run * r1, y1 + .3, lo + rise * r1 - .02) + up * .1, A(x0 - .35 + run * r1, y0 - .3, lo + rise * r1 - .02) + up * .1]); c = int(s.r.integers(8)) * .125 + j % 2 * .0625; U.append([(c, -j / 16), (c + (y1 - y0) / 2.4, -j / 16), (c + (y1 - y0) / 2.4, -(j + 1) / 16), (c, -(j + 1) / 16)])
        s.quads(s.roof_, P, up, U); f0, f1 = A(x0 - .35, 0, lo - .04), A(x1, 0, lo + rise - .04); Y = lambda v, y: A(v[0], y, v[2]); s.box(q, (x0 - .38, y0 - .32, lo - .07), (x0 - .34, y1 + .32, lo + .1)); s.quads(q, [[Y(f0, y0 - .3), Y(f0, y1 + .3), Y(f1, y1 + .3), Y(f1, y0 - .3)]], -up, [(0, 0), (3, 0), (3, 1), (0, 1)]); [s.quads(q, [[Y(f0, y), Y(f1, y), Y(f1, y) + UP * .14, Y(f0, y) + UP * .14]], (0, sg, 0), [(0, 0), (1, 0), (1, .1), (0, .1)]) for y, sg in ((y0 - .3, -1), (y1 + .3, 1))]
    def chimney(s, x, y, a, b, top): s.box('Stone', (x - a / 2, y - b / 2, -1.), (x + a / 2, y + b / 2, top), 1.8, 'z'); s.box('Concrete', (x - a / 2 - .08, y - b / 2 - .08, top), (x + a / 2 + .08, y + b / 2 + .08, top + .12)); [s.drum('Terracotta', (x, y + e * b * .22, top + .12), .13, .42, 14, top=False) for e in (-1, 1)]
SIDE = lambda x0, x1, y0, y1: dict(front=((x0, y0, 0), (0, 1, 0), (-1, 0, 0), y1 - y0), back=((x1, y1, 0), (0, -1, 0), (1, 0, 0), y1 - y0), left=((x1, y0, 0), (-1, 0, 0), (0, -1, 0), x1 - x0), right=((x0, y1, 0), (1, 0, 0), (0, 1, 0), x1 - x0))
def house(seed, style, floors, wide, deep, garage, gable, porch_wide, flip, roof=.62):
    """floors: 1 or 2. gable: the ridge runs along the front ('y') or from front to back ('x'). garage: width of its doors, 0 for none. flip: the garage on the other side."""
    side, trim, door, tiles, foot, shutters = style; s = Home(seed, side, trim, door, tiles, foot, shutters); base = .52; h = base + 2.75 * floors + .15 * (floors - 1); r = s.r; gw = garage + 1.5 if garage else 0.; f = -1. if flip else 1.; total = wide + gw; y0 = -total / 2; yh0, yh1 = (y0, y0 + wide) if f > 0 else (y0 + gw, y0 + total); yg0, yg1 = (yh1, y0 + total) if f > 0 else (y0, yh0); ahead = 1.9 if garage and floors > 1 or garage and porch_wide else 0.; x0 = -deep / 2; x1 = deep / 2; mid = (yh0 + yh1) / 2; place = {}; ch = r.random() < .6; stack = 'left' if f > 0 else 'right'
    def openings(L, kinds):  # windows shared out along a wall; kinds: per floor a list of (where 0..1, width, sill, height)
        return [(L * u - w / 2, L * u + w / 2, base + fl * 2.9 + sill, base + fl * 2.9 + sill + hi) for fl, row in enumerate(kinds) for u, w, sill, hi in row]
    n_up = 4 if wide > 12 else 3; entry_u = {0: .5, 1: .27, 2: .5}[int(r.integers(3))] if wide > 10 else .5; low = [(u, 1.75 if abs(u - entry_u) > .3 else 1.05, .55, 1.65) for u in ((.2, .8) if entry_u == .5 else (.55, .82))]; high_ = [(u, 1.0, .75, 1.45) for u in np.linspace(.14, .86, n_up)]; walls = SIDE(x0, x1, yh0, yh1); rise = roof * (deep if gable == 'y' else wide) / 2
    for name, (o, rr, n, L) in walls.items():
        front = name == 'front'; q = [low] + ([high_] if floors > 1 else []) if front else [[(.18, 1.0, .75, 1.45), (.5, 1.0, .75, 1.45), (.8, .7, 1.1, 1.0)]] * floors if name in ('left', 'right') else [[(.2, 1.5, .55, 1.6), (.82, 1.1, .75, 1.4)]] + [[(u, 1.0, .75, 1.45) for u in (.16, .5, .84)]] * (floors - 1); near_garage = garage and (name == 'right') == (f > 0) and name in ('left', 'right'); q = [[] if near_garage and fl == 0 else [t for t in row if not (ch and name == stack and abs(t[0] - .5) < .1)] for fl, row in enumerate(q)]; holes = openings(L, q); doors = []
        if front: u = L * entry_u; doors = [(u - .92, u + .92, base, base + 2.26)]
        if name == 'back': u = L * .5; doors = [(u - 1.3, u + 1.3, base, base + 2.2)]
        end = (name in ('left', 'right')) == (gable == 'y'); loft = [(L / 2 - .42, L / 2 + .42, h + rise * .30, h + rise * .30 + 1.0)] if end and rise > 2.6 and not (ch and name == stack) else []
        s.wall(o, rr, n, L, h, holes + doors + loft, rise if end else 0.); P, at = s.face(o, rr, n); [s.window(P, at, *q_, across=3 if q_[1] - q_[0] > 1.3 else 2, up=1) for q_ in holes]; [s.window(P, at, *q_, shut=False) for q_ in loft]; at(trim, 0, h - .2, 0, L, h, .035); floors > 1 and at(trim, 0, base + 2.72, 0, L, base + 2.9, .035); at(trim, -.02, -.0 + .02, 0, L + .02, .2, .04)
        if end and not loft and rise > 1.6 and not (ch and name == stack): at(trim, L / 2 - .32, h + rise * .42, 0, L / 2 + .32, h + rise * .42 + .62, .05); [at('G_dark', L / 2 - .27, h + rise * .42 + .06 + k * .085, .05, L / 2 + .27, h + rise * .42 + .1 + k * .085, .06) for k in range(6)]
        if front: s.entry(P, at, L * entry_u, base); place['door'] = yh0 + L * entry_u
        if name == 'back':  # sliding glass onto a deck
            u = L * .5; s.pane += 1; c = s.pane; [s.quads('HomeGlass', [P(a, base + .06, e), P(b, base + .06, e), P(b, base + 2.1, e), P(a, base + 2.1, e)], n, [(c + .02, .98), (c + .98, .98), (c + .98, .02), (c + .02, .02)]) for a, b, e in ((u - 1.25, u + .03, -.06), (u - .03, u + 1.25, -.03))]; [at(trim, a, base, -.09, a + .06, base + 2.2, .0) for a in (u - 1.3, u - .03, u + 1.24)]; [at(trim, u - 1.3, z, -.09, u + 1.3, z + .07, .0) for z in (base, base + 2.1)]; [at(trim, a, base, 0, a + .11, base + 2.2, .05) for a in (u - 1.41, u + 1.3)]; at(trim, u - 1.45, base + 2.2, 0, u + 1.45, base + 2.34, .065)
    s.gable_roof(x0, x1, yh0, yh1, h, rise, gable)
    if garage:
        gx0 = x0 - ahead; gh = 3.0; gd = 7.2 + ahead; gx1 = gx0 + gd; w = garage; walls = SIDE(gx0, gx1, yg0, yg1); grise = .62 * (yg1 - yg0) / 2; L = yg1 - yg0; s.wall(*walls['front'], gh, [(L / 2 - w / 2, L / 2 + w / 2, 0, 2.25)], grise); P, at = s.face(*walls['front'][:3]); s.garage(P, at, L / 2 - w / 2, L / 2 + w / 2, 2.25)
        at(trim, 0, gh - .18, 0, L, gh, .035); at(trim, L / 2 - .3, gh + grise * .38, 0, L / 2 + .3, gh + grise * .38 + .6, .05); [at('G_dark', L / 2 - .25, gh + grise * .38 + .06 + k * .085, .05, L / 2 + .25, gh + grise * .38 + .1 + k * .085, .06) for k in range(6)]
        for u in (L / 2 - w / 2 - .42, L / 2 + w / 2 + .3): at('G_black', u, 1.75, 0, u + .12, 2.05, .04); at('G_warm', u + .01, 1.75, .05, u + .11, 1.97, .15); at('G_black', u - .01, 1.97, .03, u + .13, 2.01, .17)
        if s.r.random() < .55:  # stone round the foot of the garage's front
            [at('Stone', a, 0, 0, b, .95, .09, tile=1.8) for a, b in ((0, L / 2 - w / 2 - .14), (L / 2 + w / 2 + .14, L))]; [at('Concrete', a - .02, .95, 0, b + .02, 1.02, .13) for a, b in ((0, L / 2 - w / 2 - .14), (L / 2 + w / 2 + .14, L))]
        outer = 'right' if f > 0 else 'left'; o, rr, n, L_ = walls[outer]; hole = [(L_ * .5 - .5, L_ * .5 + .5, 1.2, 2.3)]; s.wall(o, rr, n, L_, gh, hole); P, at = s.face(o, rr, n); s.window(P, at, *hole[0], up=1, shut=False)
        if ahead: o, rr, n, _ = walls['left' if f > 0 else 'right']; o = A(*o) if f < 0 else A(x0, yg0, 0); s.wall(o, rr, n, ahead, gh, corner=False)
        if gx1 > x1 + .01 or True: o, rr, n, L_ = walls['back']; s.wall(o, rr, n, L_, gh, (), grise)
        s.gable_roof(gx0, gx1, yg0, yg1, gh, grise, 'x', over=.35, open_=(1, 1)); place['garage'] = (yg0 + yg1) / 2; cooler(s, x1 - 1., yh0 - .8 if f > 0 else yh1 + .8, 0, .9, .9, .8)
    if porch_wide:
        w = min(porch_wide, wide - .3); a = np.clip(place['door'] - w / 2, yh0 + .1, yh1 - .1 - w); s.porch(x0 - 1.85, x0, a, a + w, base, base + 2.42, max(2, int(round(w / 2.4)) + 1), rail=w > 4, stairs=place['door'])
    else: k = 3; [s.box(foot, (x0 - .32 * (k - i) - .9, place['door'] - .95, -.6), (x0 + .02, place['door'] + .95, base * (i + 1) / k - .02), 1.6) for i in range(k)]; s.box(trim, (x0 - 1.1, place['door'] - 1.25, base + 2.62), (x0, place['door'] + 1.25, base + 2.74)); [s.bar(trim, (x0 - .9, place['door'] + e, base + 2.6), (x0 - .03, place['door'] + e, base + 1.95), .09) for e in (-1.15, 1.15)]
    s.box('Deck', (x1, mid - 2.6, -.5), (x1 + 3.2, mid + 2.6, base - .06), 2.4); s.box('Deck', (x1 + 3.2, mid - 1., -.5), (x1 + 3.55, mid + 1., base * .5), 2.4)
    ch and s.chimney(0., (yh0 - .42) if f > 0 else (yh1 + .42), 1.5, .84, h + (rise if gable == 'y' else rise * .15) + .9)
    [s.drum('G_alu', (x1 - deep * .2, mid + e, h + rise * (.3 if gable == 'y' else .6)), .05, 1.0, 10) for e in (-1.4, 1.1)]
    foremost = min(x0 - (1.85 if porch_wide else 0), x0 - ahead); return s, total, deep, h + rise, dict(drive=[round(float(place.get('garage', 0)), 3), round(float((x0 - ahead) - foremost), 3), garage], door=round(float(place['door']), 3), front=round(float(foremost), 3), back=round(float(x1 + 3.2), 3))
WHITE, GRAY, BLUE, SAGE, SAND, NAVY, CLAY = (f'Siding{k}' for k in range(7)); T0, T1, T2 = 'Shingle0', 'Shingle1', 'Shingle2'; W, D = 'G_white', 'Trim1'
KINDS = {  # siding, trim, door, roof, foot, shutters; floors, width, depth, garage doors, ridge, porch, garage on the other side
    'Home0': (11, (WHITE, W, 'Door0', T0, 'Concrete', 'Shut0'), 2, 11.0, 9.0, 5.0, 'y', 10.7, 0), 'Home1': (12, (GRAY, W, 'Door1', T0, 'Concrete', None), 1, 14.5, 9.5, 5.0, 'y', 5.2, 1), 'Home2': (13, (BLUE, W, 'Door2', T1, 'Concrete', 'Shut1'), 2, 10.0, 9.5, 5.0, 'y', 0, 1), 'Home3': (14, (SAND, W, 'Door3', T2, 'Stone', None), 1, 13.0, 10.0, 2.7, 'x', 4.2, 0),
    'Home4': (15, (SAGE, W, 'Door0', T1, 'Stone', None), 2, 12.5, 9.0, 5.0, 'y', 6.0, 1), 'Home5': (16, (WHITE, D, 'Door4', T0, 'Concrete', None), 2, 10.5, 10.0, 5.0, 'x', 7.4, 0), 'Home6': (17, (NAVY, W, 'Door1', T0, 'Stone', None), 2, 11.5, 9.5, 5.0, 'y', 11.2, 1), 'Home7': (18, (CLAY, W, 'Door4', T2, 'Concrete', 'Shut2'), 1, 15.5, 9.0, 5.0, 'y', 7.5, 0),
    'Home8': (19, (GRAY, D, 'Door3', T1, 'Stone', None), 2, 9.5, 10.0, 2.7, 'x', 9.2, 1), 'Home9': (20, (WHITE, W, 'Door2', T2, 'Concrete', 'Shut1'), 1, 12.5, 9.0, 5.0, 'y', 12.2, 1)}
def fence(s):  # 2.4 m of a fence of boards, seen from -X; the post at its left end
    s.box('Fence', (-.05, -1.25, -.7), (.05, -1.15, 1.95)); s.box('Fence', (-.065, -1.265, 1.95), (.065, -1.135, 1.99)); [s.box('Fence', (.0, -1.2, z), (.045, 1.2, z + .09)) for z in (.25, .95, 1.6)]; [s.box('Fence', (-.022, y, .05 + s.r.uniform(-.006, .006)), (.0, y + .138, 1.83 + s.r.uniform(-.008, .008))) for y in np.arange(-1.15, 1.2, .1465)]
def picket(s):  # 2.4 m of a white one
    s.box('G_white', (-.05, -1.25, -.6), (.05, -1.15, 1.12)); s.box('G_white', (-.07, -1.27, 1.12), (.07, -1.13, 1.16)); [s.box('G_white', (0, -1.2, z), (.04, 1.2, z + .08)) for z in (.28, .78)]
    for y in np.arange(-1.08, 1.12, .152): s.box('G_white', (-.02, y, .07), (0, y + .085, .95)); s.quads('G_white', [[(-.02, y, .95), (-.02, y + .085, .95), (-.02, y + .0425, 1.02), (-.02, y + .0425, 1.02)], [(0, y, .95), (0, y + .085, .95), (0, y + .0425, 1.02), (0, y + .0425, 1.02)]], [(-1, 0, 0), (1, 0, 0)], [[(0, 0), (.1, 0), (.05, .1), (.05, .1)]] * 2)
def mailbox(s):  # its door looks at the street, -X
    s.box('Fence', (-.05, -.05, -.6), (.05, .05, 1.05)); s.box('Fence', (-.32, -.05, .96), (.2, .05, 1.05)); s.box('G_black', (-.30, -.09, 1.05), (.2, .09, 1.18)); a = np.linspace(0, np.pi, 11); q = np.stack([-.09 * np.cos(a), 1.18 + .09 * np.sin(a)], 1); [s.quads('G_black', [[(-.30, *p), (.2, *p), (.2, *p1), (-.30, *p1)]], (0, *(lambda v: v / np.linalg.norm(v))((p + p1) / 2 - A(0, 1.18))), [(0, 0), (.5, 0), (.5, .03), (0, .03)]) for p, p1 in zip(q[:-1], q[1:])]
    for x, g in ((-.302, -1), (.202, 1)): s.quads('G_black', [[(x, *q[10 - i]), (x, *q[i]), (x, *q[i + 1]), (x, *q[9 - i])] for i in range(5)], (g, 0, 0), [[(0, 0), (.1, 0), (.1, .1), (0, .1)]] * 5)
    s.box('G_steel', (-.325, -.015, 1.17), (-.302, .015, 1.21)); s.box('G_red', (-.05, .092, 1.16), (-.01, .098, 1.36)); s.box('G_red', (-.05, .092, 1.30), (.07, .098, 1.38))
def pool(s):  # 9 by 4.5 m, a paved edge a step high round it, stairs of steel
    a, b, e = 4.5, 2.25, 1.1; [s.box('Walk', lo, hi, 2.) for lo, hi in (((-b - e, -a - e, -1), (-b, a + e, .10)), ((b, -a - e, -1), (b + e, a + e, .10)), ((-b, -a - e, -1), (b, -a, .10)), ((-b, a, -1), (b, a + e, .10)))]; s.quads('PoolWater', [[(-b, -a, .02), (b, -a, .02), (b, a, .02), (-b, a, .02)]], UP, [(0, 0), (2 * b, 0), (2 * b, 2 * a), (0, 2 * a)])
    [s.box('G_white', lo, hi) for lo, hi in (((-b - .16, -a - .16, .10), (-b + .03, a + .16, .13)), ((b - .03, -a - .16, .10), (b + .16, a + .16, .13)), ((-b, -a - .16, .10), (b, -a + .03, .13)), ((-b, a - .03, .10), (b, a + .16, .13)))]
    for y in (-.28, .28):
        q = [(-b - .5, .13), (-b - .5, .75), (-b - .35, .95), (-b + .1, .95), (-b + .22, .75), (-b + .22, .02)]; [s.bar('G_steel', (u[0], y - 2.6, u[1]), (v[0], y - 2.6, v[1]), .045) for u, v in zip(q[:-1], q[1:])]
    for y in (-1.2, 1.0): s.box('G_white', (b + .22, y - .3, .36), (b + 1.0, y + .3, .42)); s.quads('G_white', [[(b + .9, y - .3, .42), (b + .9, y + .3, .42), (b + 1.35, y + .3, .95), (b + 1.35, y - .3, .95)]], A(-.76, 0, .65), [(0, 0), (.6, 0), (.6, .7), (0, .7)]); [s.box('G_steel', (x - .02, y + g * .27 - .02, .1), (x + .02, y + g * .27 + .02, .36)) for x in (b + .28, b + .95) for g in (-1, 1)]
def basket(s):  # a hoop beside a drive, its board at -X
    s.box('G_black', (.35, -.45, 0), (1.25, .45, .22)); s.bar('G_black', (.8, 0, .2), (.45, 0, 2.7), .1); s.bar('G_black', (.47, 0, 2.6), (.02, 0, 3.15), .06); s.box('G_white', (-.03, -.55, 2.9), (0, .55, 3.65)); [s.box('G_red', lo, hi) for lo, hi in (((-.034, -.25, 3.02), (-.03, .25, 3.05)), ((-.034, -.25, 3.4), (-.03, .25, 3.43)), ((-.034, -.25, 3.05), (-.03, -.22, 3.4)), ((-.034, .22, 3.05), (-.03, .25, 3.4)))]; a = np.linspace(0, 2 * np.pi, 17); q = np.c_[-.29 + .225 * np.cos(a), .225 * np.sin(a), 0 * a + 3.05]; [s.bar('G_red', u, v, .02) for u, v in zip(q[:-1], q[1:])]
    [s.bar('G_white', (-.29 + .225 * np.cos(t), .225 * np.sin(t), 3.04), (-.29 + .13 * np.cos(t + g), .13 * np.sin(t + g), 2.62), .008) for t in a[:-1:2] for g in (-.5, .5)]
def pictures():
    """Shingles: eight tabs across and sixteen courses up, 2.4 m wide, every tab of its own shade, grains of stone on them. _M: slant x and y, roughness, hollows, as the surfaces of the other houses have it."""
    r = np.random.default_rng(6); n = 1024; y, x = np.mgrid[:n, :n]; g = lambda k: nd.gaussian_filter(r.normal(size=(n, n)), k, mode='wrap') * k * 3.5; tab, row = x // 128, y // 64; u, v = x % 128, y % 64; own = r.normal(size=(16, 8)); half = r.normal(size=(16, 16)) * .5; shade = .60 + .085 * own[row, tab] + .06 * half[row, x // 64] + .045 * g(.6) + .03 * g(2.5) + .03 * g(40)
    slot = np.clip(1 - np.minimum(u, 128 - u) / 3.2, 0, 1) * (v > 6); foot = np.clip(1 - (63 - v) / 4., 0, 1); shade *= (1 - .72 * slot) * (1 - .35 * foot) * (.9 + .1 * np.clip(v / 20, 0, 1)); warm = .02 * own[(row * 3 + 1) % 16, tab][..., None] * np.array([1, .3, -1]); C = np.clip(shade[..., None] + warm, 0, 1); a = np.dstack([C, np.ones((n, n))]); paint(Image.fromarray((a * 255).astype('u1'), 'RGBA'), f'{OUT}/T_Shingle_C.png')
    H = .5 * g(.8) - 5 * slot - 3 * foot; gy, gx = np.gradient(H); q = lambda t: np.clip(.5 - t * .16, 0, 1); paint(Image.fromarray((np.dstack([q(gx), q(-gy), .88 + .05 * np.clip(g(3), -1, 1), 1 - .6 * np.maximum(slot, foot)]).clip(0, 1) * 255).astype('u1'), 'RGBA'), f'{OUT}/T_Shingle_M.png')
THINGS = dict(HomeFence=fence, HomePicket=picket, Mailbox=mailbox, HomePool=pool, HomeBasket=basket)
if __name__ == '__main__':
    pictures(); J = json.load(open(f'{OUT}/city.json')); models = {x['file']: x for x in J['models'] if 'City_Home' not in x['file']}; mine = {x['file']: x for x in J['models'] if 'City_Home' in x['file']}; things = {x['file']: x for x in J['things']}; bad = 0
    for name, (seed, style, *how) in KINDS.items():
        if ONLY and name not in ONLY: continue
        s, w, d, h, more = house(seed, style, *how); x, tris, wrong = s.save('City_' + name); mine[x['file']] = dict(**x, w=round(w, 2), d=round(d, 2), h=round(h, 1), floors=how[0], **more); bad += wrong > .001; print(f'{name}: {w:.1f} by {d:.1f}, {h:.1f} high, {tris:,} triangles, {100 * wrong:.2f}% wrong')
    for i, (name, make) in enumerate(THINGS.items()):
        if ONLY and name not in ONLY: continue
        s = Home(700 + i, WHITE); make(s); x, tris, wrong = s.save('Town_' + name); things[x['file']] = x; bad += wrong > .001; print(f'{name}: {tris:,} triangles, {100 * wrong:.2f}% wrong')
    json.dump(dict(models=list(models.values()) + [mine[k] for k in sorted(mine)], things=list(things.values())), open(f'{OUT}/city.json', 'w'), indent=1); sys.exit(1 if bad else 0)
