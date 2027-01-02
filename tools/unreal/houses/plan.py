"""The plans of the three houses and the custom car shop: every floor, wall, stair, door and place for a car. The game's rules (Homes/Place) and the models (house_parts.py) both go by them, so that what one sees is what one walks into.
    python tools/unreal/houses/plan.py [unreal/Data]        writes home_glass.txt, home_tower.txt, home_estate.txt and home_shop.txt
Here as in the models: metres, x right, y away from the sea, z up. In the files, as everywhere in the game: x, z = -y, height y; the ground floor lies at 0.
Lines of a file: floor X0 X1 Z0 Z1 Y | steps X0 X1 Z0 Z1 Y To Along (1: x, 2: z) | wall X Z Ux Uz A B Low High | door Kind X Z Ux Uz Half Low High (0 slides open for people, 1 garage door, 2 the car elevator's upper door, 3 its lower one)
drive X0 X1 Z0 Z1 Y To Along (cars: level, or a ramp with soft ends) | platform X0 X1 Z0 Z1 Low High | spot X Z Yaw Lift Turn | room Name X0 X1 Z0 Z1 Y | entry X Z Turn (where a guest arrives) | park X Z Turn (cars of guests) | keep X0 X1 Z0 Z1 (the lot) | dig X0 X1 Z0 Z1 Y (the land is no higher here) | garden X0 X1 Z0 Z1 Y | when Part Choice ... (the walls after it stand there only then) ... when none"""
import os, sys
WALK = 2.0  # so high is whatever one walks under

class Plan:
    def __init__(s, front): s.out = [f'front {front}']; s.stairs = []; s.walls = []; s.floors = []; s.doors = []; s.spots = []; s.data = {}; s.rails = []; s.drives = []; s.anchor = {}
    def put(s, *a): s.out.append(' '.join(q if isinstance(q, str) else '%.5g' % (q + 0.) for q in a))
    def wall(s, x0, x1, y0, y1, lo, hi): s.walls.append((x0, x1, y0, y1, lo, hi)); s.put('wall', (x0 + x1) / 2, -(y0 + y1) / 2, 1, 0, abs(x1 - x0) / 2, abs(y1 - y0) / 2, lo, hi)
    def run(s, a, b, at, along, holes, lo, hi, thick=.1, over=None):
        """A wall from a to b with doorways (from, to) in it; along 'x' or 'y'. over: how high a doorway is, the wall goes on above."""
        cuts = sorted(holes); q = a
        def one(u, v, l, h):
            if v - u > .02: s.wall(u, v, at - thick / 2, at + thick / 2, l, h) if along == 'x' else s.wall(at - thick / 2, at + thick / 2, u, v, l, h)
        for u, v in cuts: one(q, u, lo, hi); q = v; over and one(u, v, lo + over, hi)
        one(q, b, lo, hi)
    def floor(s, x0, x1, y0, y1, z, holes=()):
        """A floor with openings: cut into strips."""
        parts = [(x0, x1, y0, y1)]
        for a, b, c, d in holes:
            new = []
            for p, q, r, t in parts:
                if a >= q or b <= p or c >= t or d <= r: new.append((p, q, r, t)); continue
                if a > p: new.append((p, a, r, t))
                if b < q: new.append((b, q, r, t))
                p_, q_ = max(p, a), min(q, b)
                if c > r: new.append((p_, q_, r, c))
                if d < t: new.append((p_, q_, d, t))
            parts = new
        for p, q, r, t in parts: s.floors.append((p, q, r, t, z)); s.put('floor', p, q, -t, -r, z)
    def stair(s, x0, x1, y0, y1, lo, hi, up, rails=(True, True)):
        """Steps between y0 and y1 (or x0 and x1), up: '+y', '-y', '+x', '-x'. Handrails at the two long sides, and nobody walks into them from below."""
        s.stairs.append((x0, x1, y0, y1, lo, hi, up)); n = 10; y_ = up[1] == 'y'; plus = up[0] == '+'
        if y_: s.put('steps', x0, x1, -y1, -y0, hi if plus else lo, lo if plus else hi, 2)
        else: s.put('steps', x0, x1, -y1, -y0, lo if plus else hi, hi if plus else lo, 1)
        for i in range(n):
            f0, f1 = i / n, (i + 1) / n; h = lo + (hi - lo) * (i if plus else n - 1 - i) / n; t = h + (hi - lo) / n
            box = (x0, x1, y0 + (y1 - y0) * f0, y0 + (y1 - y0) * f1) if y_ else (x0 + (x1 - x0) * f0, x0 + (x1 - x0) * f1, y0, y1)
            s.wall(*box, lo, h - .3) if lo + .75 < h <= lo + WALK + .4 else None; low = h - .3 if h - lo > WALK + .4 else lo  # under it
            for k, side in enumerate(rails):
                if side: (s.wall(*((x0 - .03, x0 + .03) if k == 0 else (x1 - .03, x1 + .03)), *box[2:], low, t + .9) if y_ else s.wall(*box[:2], *((y0 - .03, y0 + .03) if k == 0 else (y1 - .03, y1 + .03)), low, t + .9))
    def rail(s, *line, z, high=1.05):
        for (a, b), (c, d) in zip(line[:-1], line[1:]): s.rails.append(((a, b, z), (c, d, z), high)); s.wall(min(a, c) - .03, max(a, c) + .03, min(b, d) - .03, max(b, d) + .03, z, z + high)
    def door(s, kind, x, y, along, half, lo, hi): s.doors.append((kind, x, y, along, half, lo, hi)); s.put('door', kind, x, -y, *((1, 0) if along == 'x' else (0, 1)), half, lo, hi)
    def drive(s, x0, x1, y0, y1, z, to=None, up='x'): s.drives.append((x0, x1, y0, y1, z, z if to is None else to, up)); s.put('drive', x0, x1, -y1, -y0, *((z, z, 0) if to is None else (z, to, 1) if up == 'x' else (to, z, 2)))  # up: the axis along which it goes from z to `to`
    def spot(s, x, y, yaw, lift, turn=False): s.spots.append((x, y, yaw, lift, turn)); s.put('spot', x, -y, yaw, int(lift), int(turn))
    def room(s, name, x0, x1, y0, y1, z): s.put('room', name, x0, x1, -y1, -y0, z)
    # ---- what stands there depends on what the owner has chosen: a line `when Part Choice Choice ...` counts for the walls after it, until `when none`
    def at(s, part, x, y, turn=0, z=0., wide=0.): s.anchor[part] = (x, y, z, turn, wide)  # where the thing's own middle lies; at turn 0 its back is to +y and it looks to -y
    def solid(s, part, choices, *boxes):
        x, y, z, turn, _ = s.anchor[part]; c, q = {0: (1, 0), 90: (0, 1), 180: (-1, 0), -90: (0, -1)}[turn]; s.put('when', part, *choices)
        for a, b, d, e, *h in boxes: P = [(x + u * c - v * q, y + u * q + v * c) for u, v in ((a, d), (b, e))]; s.wall(min(P[0][0], P[1][0]), max(P[0][0], P[1][0]), min(P[0][1], P[1][1]), max(P[0][1], P[1][1]), z + (h[1] if len(h) > 1 else 0), z + h[0])
        s.put('when', 'none')
    def things(s, few):
        """Everything one can choose that one would bump into; few: where the plants stand."""
        r = lambda x, y, q, h: (x - q, x + q, y - q, y + q, h); F = lambda part, *q: part in s.anchor and s.solid(part, *q); w = s.anchor.get('feature', [0] * 5)[4] / 2
        F('fire', ['long'], (-1.9, 1.9, -.34, 0, 2.8)); F('fire', ['hanging'], r(0, -1.1, .42, 2)); F('fire', ['stone'], (-1.7, 1.7, -.75, 0, 2.8)); F('feature', ['bookshelf'], (-w, w, -.34, 0, 2.8)); F('feature', ['aquarium'], (-w, w, -.62, 0, 2.8))
        F('bench', ['steel', 'black', 'red', 'engine'], (-2.62, 2.62, -.7, 0, .95)); F('bench', ['engine'], r(s.anchor['bench'][4], -1.75, .45, 1.2))
        F('lounge', ['leather'], (-1.9, .5, -1.75, -.8, .8), r(-.5, -2.6, .4, .4), (1.1, 3.5, -1.3, -.65, 1.1), (1.1, 3.5, -.28, 0, 2.2)); F('lounge', ['simulator'], (-1.6, -.7, -3, -1.2, 1.4), (.7, 1.6, -3, -1.2, 1.4)); F('lounge', ['pool'], (-1.41, 1.41, -2.74, -1.16, .84)); F('lounge', ['arcade'], (-2.1, 2.05, -1.15, -.4, 1.9)); F('lounge', ['trophies'], (-2.6, 2.6, -.38, 0, 2.2), r(-1.2, -1.7, .35, .7), r(1.1, -1.7, .35, .7))
        s.few = few
        for k, (x, y, z) in enumerate(few): s.put('when', 'plants', *([] if k > 1 else ['few']), 'many', *(['olive', 'palms'] if k < 3 else [])); s.wall(x - .2, x + .2, y - .2, y + .2, z, z + .9); s.put('when', 'none')
        if 'garden' in s.anchor:  # as samples.py plants it
            F('garden', ['olive'], *[r(x, y, .14, 2) for x, y in ((-2.9, 1.3), (3., .5), (-4.6, 3.6), (4.8, 3.2))]); F('garden', ['lawn'], (-6, -1.55, 3.7, 4.6, 1.5), (1.45, 6, 3.7, 4.6, 1.5), (-6, -1.9, 2.9, 3.45, .75), (1.8, 6, 2.9, 3.45, .75)); F('garden', ['palms'], *[r(x, y, .16, 2) for x, y in ((-2.9, 2.6), (2.7, 3.), (5., 1.2), (-5.2, .8))])
            F('garden', ['desert'], *[r(x, y, .22, .9) for x, y in ((-.55, -.3), (-.95, -1.05), (2., -.35), (-2.9, .2))], *[r(x, y, .3, 2) for x, y in ((-2.3, 2.8), (2.05, 3.4))]); F('garden', ['japan'], r(-2.5, .8, .4, .5), r(-1.5, .5, .25, .4), r(.75, -1.35, .25, .4), r(3.5, 2.7, .16, 2), r(1.25, 1.9, .24, 1.3))
    def write(s, name): open(name, 'w').write('\n'.join(s.out) + '\n')

def glass():
    """The house on the cliff. The road lies towards +y; the sea, the pool and the garage's glass wall towards -y."""
    p = Plan(-1); G, F, U = -5.4, .07, 4.63; C = -.95
    p.put('keep', -66, 28, -19.5, 15); p.put('entry', -18.6, -11.5, 180.); p.put('park', -40, -10.5, 90.); p.put('park', -48, -10.5, 90.)
    # ---- the way in for cars: off the road, round, and down into the rock
    p.drive(-65.5, -58.5, -5.6, 20, 0); p.drive(-60, -57, -5.6, 1.6, 0); p.drive(-57, -21, -5.6, 1.6, 0, G); p.drive(-21, 10, -12, 7, G); p.put('dig', -20.9, 10.9, -8, 13.6, G - .3); p.put('dig', -57, -20.9, -2, 6, 1); p.drive(-58.5, -33, 7.6, 13.4, 0)
    p.wall(-57, -20.4, 1.6, 2.0, -9, .95); p.wall(-57, -20.4, -6.0, -5.6, -9, .95); p.rail((-57, 1.8), (-20.4, 1.8), z=0); p.wall(-66, -65.7, -6, 14, -1, 1.); p.wall(-66, -57, -6.1, -5.8, -1, 1.)
    # ---- the garage: x -20..10, y -12..7
    p.run(-12.3, 7.4, -20.2, 'y', [(-5.2, 1.2)], G, C + .95, .4, 3.3); p.door(1, -20.15, -2, 'y', 3.2, G, G + 3.3); p.wall(10, 10.4, -12.3, 7.4, G, C); p.wall(-20.4, 10.4, 7, 7.4, G, C); p.wall(-20.4, 10.4, -12.25, -12, G, C)
    p.at('bench', -2.9, 7, 0, G); p.at('lounge', 10, -8.3, -90, G); p.at('fire', 4, -4.6, -90, F); p.at('art', 4, -.3, -90, F); p.at('feature', -10.78, 6.6, 0, F, 10.4); p.at('garden', 18.6, -1.2, 0, F); p.at('sign', -14.6, 7, 0, G); p.wall(-10.5, -10.1, 6.6, 7, G, G + 1.6)  # an extinguisher
    p.spot(3.4, -1.6, .6, False, True); [p.spot(x, 3.9, 3.1416, True) for x in (-17.4, -13.4, -9.4)]; [p.spot(x, -8.9, 0, True) for x in (-17.4, -13.4, -9.4, -5.4, -1.4)]
    
    # ---- the terrace and the pavilion on it
    down = (8.55, 9.95, -4.2, 4.8); p.floor(-20.4, 27, -13.6, 7.4, F, [down, (6.4, 24.2, -13.74, -8.2)]); p.floor(-19.6, -17.6, 7.4, 13.6, F); p.floor(-33, -19.6, 9.6, 11.6, F); W, E_, S_, N_, Z = -16, 4, -7, 6.6, 3.55
    p.put('pool', 6.4, 24.2, 8.2, 13.74, 0); p.put('steps', 6.4, 12, 8.2, 13.74, F, -1.35, 1); p.floor(12, 24.2, -13.74, -8.2, -1.35); p.wall(6.4, 24.6, -13.8, -13.7, -2, F + .4)  # one walks into the water down a long slope
    p.run(S_, N_, W, 'y', [(-2.4, 0)], F, Z); p.door(0, W, -1.2, 'y', 1.2, F, Z); p.run(W, E_, S_, 'x', [(-7.5, -5.1)], F, Z); p.door(0, -6.3, S_, 'x', 1.2, F, Z); p.wall(W, E_, N_, N_ + .3, F, Z)
    p.wall(E_, E_ + .7, -9.6, 2.0, F, 8); p.wall(E_, E_ + .7, 4.2, 7.4, F, 8); p.wall(E_, E_ + .7, 2.0, 4.2, F + 2.5, 8)
    # the hall of glass beside it: down to the cars, up to the bedroom
    hx, hs = 10.3, -5.2; p.run(E_ + .7, hx, hs, 'x', [(6.5, 8.5)], F, U - .4); p.door(0, 7.5, hs, 'x', 1., F, U - .4); p.wall(hx - .05, hx + .05, hs, 7.0, F, U - .4); p.wall(E_ + .7, hx, 6.9, 7.1, F, U - .4)
    p.stair(*down, G, F, '+y'); p.rail((down[0], down[2]), (down[1], down[2]), z=F); p.rail((down[0], down[2]), (down[0], down[3]), z=F)
    up = (5.0, 6.3, -3.8, 5.0); p.stair(*up, F, U, '+y'); p.rail((up[0], -1.6), (up[1], -1.6), z=U); p.rail((up[1], -1.6), (up[1], up[3]), z=U); p.rail((up[0], -1.6), (up[0], up[3]), z=U)
    # upstairs: the white frame over the with a balcony
    a, b, c, d = .2, 17.4, -6.2, 6.6; p.floor(a, b, c, d, U, [(up[0], up[1], -1.6, up[3])]); p.wall(a, a + .3, c, d, U, 7.4); p.wall(b - .38, b, c, d, U, 7.4); p.wall(a, b, d - .25, d, U, 7.4); p.run(a + .3, b - .38, c + 1.7, 'x', [(12.4, 14.8)], U, 7.4); p.door(0, 13.6, c + 1.7, 'x', 1.2, U, 7.4); p.rail((a, c + .1), (b, c + .1), z=U)
    p.wall(11.6, 13.8, 2.6, 4.9, U, U + .7); p.wall(10.9, 14.5, 5, 5.12, U, U + 1.5); p.wall(1.0, 3.6, -1.2, 3.6, U, U + .8); p.wall(7.6, 8.4, -2.7, -1.9, U, U + .8); p.wall(9.5, 10.3, -2.7, -1.9, U, U + .8); p.wall(11.8, 13.6, 1.88, 2.42, U, U + .45); p.wall(16.45, 17.02, -1.5, 1.85, U, U + .8)  # the bed, its back, a dressing table
    # railings round the terrace
    p.rail((-20.4, -13.4), (6.0, -13.4), z=F); p.rail((24.6, -13.4), (27, -13.4), (27, 7.4), z=F); p.rail((-20.3, -13.4), (-20.3, 7.4), z=F); p.rail((-20.3, 7.4), (-19.6, 7.4), z=F); p.rail((-17.6, 7.4), (27, 7.4), z=F)
    [p.wall(x - .06, x + .06, -9.8, -9.68, F, Z) for x in (-18.2, -9.3, -2.6)]
    # what stands in the pavilion
    p.wall(-13.7, -9.1, -.35, .75, F, F + .8); p.wall(-14.5, -13.5, -4, -1.6, F, F + .8); p.wall(-12.1, -10.9, -2.8, -1.6, F, F + .45); p.wall(-5.4, -1.2, -2.2, -1.0, F, F + .9); p.wall(-5.4, 3.95, 5.88, 6.6, F, F + 2.7); p.solid('feature', ['stone', 'slats', 'marble'], (-3.4, 3.4, -.5, 0, .62)); p.wall(-9.1, -8.3, -4, -3.2, F, F + .8)
    p.wall(-12.9, -9.1, -12.4, -11.4, F, F + .8); p.wall(-14.2, -13.2, -11.8, -9.4, F, F + .8); p.wall(-8.8, -7.8, -11.8, -9.4, F, F + .8); p.wall(-12, -10, -10.9, -10.2, F, F + .4); [p.wall(x, x + .75, -7.4, -5.6, F, F + .5) for x in (17.6, 19.8, 22)]
    p.put('garden', 10.6, 26.6, -7, 5.2, F)
    p.things([(-15.3, -6.3, F), (3.5, -6.76, F), (-15.3, 5.3, F), (-8.2, -6.5, F), (9.7, 6.3, F)])
    p.room('garage', -20, 10, -12, 7, G); p.room('living', W, E_, S_, N_, F); p.room('hall', E_ + .7, hx, hs, 6.9, F); p.room('bedroom', a, b, c, d, U); p.room('terrace', -20.4, 27, -13.6, 7.4, F); return p

def tower():
    """The penthouse. The street lies towards +y, a hundred metres below; one comes up with the car."""
    p = Plan(-1); T = 100.; X0, X1, Y0, Y1, H = -17, 22, -9, 8, 4.7; e0, e1, ey = 8.4, 14.6, 14.3; p.data['top'] = T
    p.put('keep', -21, 26, -13, 30); p.put('entry', 6.0, -18.5, 180.); p.put('park', -4, -20.5, 90.); p.put('park', -12, -20.5, 90.); p.put('tower', X0 - .4, X1 + .4, -Y1 - .3, -Y0 + .4, T)
    p.drive(8, 15, 14.2, 32, 0); p.drive(-18, 23, 17, 24, 0); p.drive(.1, X1, Y0, Y1 + .3, T); p.put('platform', e0, e1, -ey + .1, -Y1 - .3, 0, T); p.wall(X0 - .4, .05, Y0 - .4, Y1 + .3, -1, 99); p.wall(X0 - .4, X1 + .4, Y1, 8.2, -1, 99.3)
    # the shaft, of glass, and its two doors
    for x in (e0 - .2, e1): p.wall(x, x + .2, Y1 + .3, ey, -1, T + H)
    p.door(2, (e0 + e1) / 2, Y1 + .15, 'x', 3.1, T, T + 3.5); p.door(3, (e0 + e1) / 2, ey, 'x', 3.1, 0, 3.5); p.run(X0 - .4, X1 + .4, Y1 + .15, 'x', [(e0, e1)], T, T + H, .3, 3.5)
    p.floor(X0, .1, Y0, Y1, T); p.wall(X0 - .1, X1 + .1, Y0 - .1, Y0, T, T + H); p.wall(X0 - .1, X0, Y0, Y1, T, T + H); p.wall(X1, X1 + .1, Y0, Y1, T, T + H)
    p.run(Y0, Y1, 0, 'y', [(1.6, 4.0)], T, T + H, .08); p.door(0, 0, 2.8, 'y', 1.2, T, T + H)
    p.spot(18.0, 1.6, .6, False, True); [p.spot(x, -6.1, 0, True) for x in (2.6, 6.6, 10.6, 14.6, 18.6)]; [p.spot(3.4, y, -1.5708, False) for y in (-1.2, 5.6)]
    # the lounge: sofas, the fire, the bar; a study behind the slate
    p.wall(-13.2, -7.6, -.85, .25, T, T + .8); p.wall(-14.45, -13.35, -5, -1.8, T, T + .8); p.wall(-11.6, -10.2, -4.1, -2.7, T, T + .4); p.wall(-9.8, -8.8, -4.1, -3.3, T, T + .4); p.wall(-6.7, -5.9, -3.4, -2.6, T, T + .8); p.wall(-7, -6.2, -5.6, -4.8, T, T + .8); p.at('bench', 5.5, 8, 0, T, 1.9); p.at('lounge', 18, 8, 0, T); p.at('fire', -8.4, 8, 0, T); p.at('art', -3.3, 8, 0, T); p.at('feature', -13.8, 8, 0, T, 6.4); p.at('sign', 11.5, 7.98, 0, T + 2.4)
    p.solid('feature', ['stone', 'slats', 'marble'], (-2.4, 2.4, -.5, 0, .62)); p.wall(-6.4, -2.6, 5.0, 6.1, T, T + .93); [p.wall(x - .2, x + .2, 4.3, 4.7, T, T + .8) for x in (-6, -4.9, -3.8)]
    p.things([(-1.2, -7.8, T), (-15.9, -7.9, T), (-15.9, 1.6, T), (-1.0, .4, T), (-5.6, -7.9, T)])
    p.room('garage', 0, X1, Y0, Y1, T); p.room('living', X0, 0, Y0, Y1, T); p.room('elevator', e0, e1, Y1, ey, T); return p

def estate():
    """The estate by the track. The road lies towards -y; the hills behind it towards +y."""
    p = Plan(1); X0, X1, Y0, Y1, H = -26, 22, -9, 9, 5.4; w = (X1 - X0 - .5) / 8
    p.put('keep', -40, 46, -36, 22); p.put('entry', 30.5, 13.5, 0.); p.put('park', -29, 14, 90.); p.put('park', 31, 26, 90.)
    p.drive(-32, 42, -33, Y0 - .1, 0); p.drive(38, 45, -45, -14, 0); p.drive(X0, X1, Y0 - .1, Y1, .02)
    # the hall, and its eight glass doors
    p.wall(X0 - .3, X1 + .3, Y1, Y1 + .3, 0, 6.5); p.wall(X0 - .3, X0, Y0, Y1, 0, 6.5); p.run(Y0 - 3.2, Y1, X1 + .25, 'y', [(-2.4, -.4)], 0, 7, .5, 2.5)
    [p.wall(X0 + .25 + i * w - .16, X0 + .25 + i * w + .16, Y0 - .1, Y0 + .25, 0, H) for i in range(9)]; [p.door(1, X0 + .25 + (i + .5) * w, Y0 + .05, 'x', w / 2 - .16, 0, H) for i in range(8)]
    mid = lambda i: X0 + .25 + (i + .5) * w; p.spot(mid(2), -5.2, .6, False, True); p.spot(mid(6), -5.2, -.6, False, True); [p.spot(mid(i), -5.7, 3.1416, False) for i in (0, 1, 7)]; p.spot(mid(5), -5.7, 3.1416, False); [p.spot(-23.6 + 3.6 * k, 5.6, 3.1416, True) for k in range(7)]; [p.spot(x, 4.6, 3.1416, True) for x in (9.4, 14.4)]; p.spot(18.9, 4.4, 3.1416, False)
    p.at('bench', 11.9, 9); p.at('lounge', 3.4, 9); p.wall(21.2, 21.9, 1.6, 3.4, 0, 2)
    # the house beside it
    a, b, c, d = X1 + .5, X1 + 17, -10, 6; F, U = .05, 3.95; p.floor(a, b + 1.3, c - 1.7, d, F); p.floor(X1 - .1, a + .1, -2.4, -.4, F); up = (25.6, 32.8, 2.7, 3.9)
    p.run(a, b, c, 'x', [(29.2, 31.6)], F, 3.5); p.door(0, 30.4, c, 'x', 1.2, F, 3.5); p.run(c, d, b, 'y', [(-4.2, -1.8)], F, 3.5); p.door(0, b, -3, 'y', 1.2, F, 3.5); p.wall(a, b, d - .3, d, F, 3.5); p.door(0, X1 + .25, -1.4, 'y', 1., F, 2.5)
    p.stair(*up, F, U, '+x'); A, B, C, D = a + 1.2, a + 13, c + 2.6, d - 2; p.floor(A, B, C, D, U, [(27.6, up[1], up[2], up[3])]); p.rail((27.6, up[2]), (up[1], up[2]), z=U); p.rail((27.6, up[2]), (27.6, up[3]), z=U); p.wall(A, B, C - .1, C, U, 7.2); p.wall(A, B, D, D + .1, U, 7.2); p.wall(A - .1, A, C, D, U, 7.2); p.wall(B, B + .1, C, D, U, 7.2)
    p.wall(28.5, 32.5, -4.5, -3.5, F, F + .8); p.wall(29.9, 31.1, -6.6, -5.4, F, F + .4); p.wall(26.7, 27.5, -6.4, -5.6, F, F + .8); p.wall(33.2, 38.6, 5.0, 5.7, F, F + 2.4); p.wall(33.6, 37.4, 2.2, 3.2, F, F + .92); p.wall(31, 33.2, -7.2, -4.9, U, U + .7); p.wall(23.7, 24.35, -7, -3, U, U + 2.2); p.wall(24.9, 25.7, -.75, .05, U, U + .8); p.wall(26.8, 27.6, -.75, .05, U, U + .8); p.wall(31.2, 33, -4.55, -4, U, U + .45); p.wall(34.95, 35.5, -2.95, .45, U, U + .8)
    p.at('feature', a, -6.2, 90, F, 6.4); p.at('fire', a, 1.6, 90, F); p.at('art', 28.6, d - .3, 0, F); p.at('garden', 30.7, 13.2); p.at('sign', -10.5, 9); p.solid('feature', ['stone', 'slats', 'marble'], (-2.4, 2.4, -.5, 0, .62)); p.things([(38.2, -9.2, F), (23.2, -9.6, F), (38.3, .4, F), (33.4, -.6, F), (24.2, 5., F)])
    # walls and hedges round the lot, open where the drive comes in
    p.wall(-34, -33.6, -34, 9, -2, 1.6); p.wall(-34, 38, -34, -33.6, -2, 1.1); p.wall(45, 45.4, -34, 22, -2, 1.6); p.wall(2, 21, -27, -23, 0, .45); p.put('garden', 22.5, 39, 7.4, 19.6, 0)
    p.room('garage', X0, X1, Y0, Y1, 0); p.room('living', a, b, c, d, F); p.room('bedroom', A, B, C, D, U); return p
def shop():
    """The player's custom car shop. The street lies towards -y: behind it a forecourt, the showroom all in glass, and behind a second wall of glass the workshop, with an office on a balcony over its parts store."""
    p = Plan(1); X0, X1, Y0, M, Y1, H, W = -20, 18, -13, -1.5, 16, 5.0, 6.2; U = 3.2
    p.put('keep', -26, 29, -19, 34); p.put('entry', -10, 16.5, 180.); p.put('park', -17.6, 22.6, 90.); p.put('park', -4.5, 22.6, 90.)
    p.drive(-23.5, 26.5, -27, Y0 - .1, 0); p.drive(-22, -14.5, -37, -27, 0); p.drive(18, 25.5, -37, -27, 0); p.drive(X1 + .3, 26.5, Y0 - .1, 12, 0); p.drive(X0, X1 + .3, Y0 - .1, Y1, .02)
    # the walls; in front and between the rooms glass with a door for cars and one for people
    p.wall(X0 - .3, X1 + .3, Y1, Y1 + .3, 0, 7); p.wall(X0 - .3, X0, Y0, Y1, 0, 7); p.run(Y0, Y1, X1 + .15, 'y', [(.4, 5.8)], 0, 7, .3, 4); p.door(1, X1 + .15, 3.1, 'y', 2.7, 0, 4)
    p.run(X0, X1, Y0, 'x', [(-11.2, -8.8), (11.9, 17.3)], 0, H, .14, 4); p.door(0, -10, Y0, 'x', 1.2, .02, 3); p.door(1, 14.6, Y0, 'x', 2.7, 0, 4)
    p.run(X0, X1, M, 'x', [(-11, -9), (2.9, 8.3)], 0, W, .12, 4); p.door(0, -10, M, 'x', 1., .02, 2.6); p.door(1, 5.6, M, 'x', 2.7, 0, 4)
    # where cars stand: the turntable and two more before the glass; in the workshop two lifts, the dyno, the booth, and the bay where a car is finished
    p.spot(-2.2, -7.2, .6, False, True); [p.spot(x, -9.6, 2.79, False) for x in (4.6, 8.9)]; [p.spot(x, 11.4, 3.1416, True) for x in (-6.0, -1.6)]; [p.spot(x, 11.4, 3.1416, False) for x in (2.95, 8.4, 14.5)]
    p.at('bench', X0, 1.9, 90, .02, 1.9); p.at('lounge', X0, -8.7, 90, .02); p.at('sign', -15.9, M - .36, 0, .5); p.at('art', -14.6, Y1, 0, U)
    p.wall(-20, -12, M - .35, M - .06, 0, 3.6); p.wall(-18, -13.6, -4.8, -3.9, 0, 1.1)  # the wall with the name, the counter before it
    p.wall(5.78, 5.9, 8.2, Y1, 0, 3.6); p.wall(10.9, 11.02, 8.2, Y1, 0, 3.6); p.wall(4.6, 5.5, 8.4, 9.0, 0, 1.5)  # the paint booth, the dyno's desk
    p.wall(-5.4, 1.35, -1.38, -.68, 0, .95); p.wall(9.5, 16.7, -1.38, -.68, 0, .95); p.wall(-6.95, -6.05, -1.1, -.3, 0, 1.3)  # tool cabinets along the glass, an engine on its stand
    # the balcony and its stair; the parts store below it
    a, b = -20, -9; p.floor(a, b, 6.5, Y1, U); p.floor(-16.2, -14.8, 5.2, 6.5, U); p.stair(-14.8, -8.9, 5.2, 6.4, .02, U, '-x'); p.rail((-16.2, 6.5), (-16.2, 5.2), (-14.8, 5.2), z=U); p.rail((a, 6.5), (-16.2, 6.5), z=U); p.rail((-14.8, 6.5), (b, 6.5), (b, Y1), z=U)
    p.wall(-20, -9.6, 15.3, Y1, 0, 2.8); p.wall(-20, -19.3, 8.6, 15.3, 0, 2.6); p.wall(-9.15, -8.95, 6.4, 6.6, 0, U - .3); p.wall(-15.1, -14.9, 6.5, 6.7, 0, U - .3)
    p.wall(-18.9, -16.7, 11.2, 12.0, U, U + .78); p.wall(-13.4, -10.2, 14.2, 15.2, U, U + .8); p.wall(-12.3, -11.1, 12.1, 13.0, U, U + .42)  # desk, sofa, table
    p.things([(-12.6, -12.2, .02), (16.9, -2.4, .02), (-19.4, 15.4, U), (-12.9, -2.6, .02), (-9.6, 7.1, U)])
    p.wall(17.2, 18, -11.6, -4.0, 0, 2.6)  # wheels and colors on the wall
    # outside: the bed along the street, and the two lamps at the ways in
    p.wall(-13.8, 17.3, -31.6, -28.6, -1, .45); p.wall(-26, -25.7, -31, 18, -1, 1.8); p.wall(28.7, 29, -31, 18, -1, 1.8); p.wall(-26, 29, 18.7, 19, -1, 1.8)
    p.room('garage', X0, X1, M, Y1, 0); p.room('showroom', X0, X1, Y0, M, 0); p.room('living', a, b, 6.5, Y1, U); return p
KINDS = dict(glass=glass, tower=tower, estate=estate, shop=shop)
if __name__ == '__main__':
    to = sys.argv[1] if len(sys.argv) > 1 else 'unreal/Data'
    for n, f in KINDS.items(): p = f(); p.write(os.path.join(to, f'home_{n}.txt')); print(n, len(p.walls), 'walls', len(p.floors), 'floors', len(p.stairs), 'stairs', len(p.doors), 'doors', len(p.spots), 'places')
