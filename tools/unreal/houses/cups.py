"""The trophies on the garage's wall (Homes/Feats.cpp): nine kinds, each in bronze, silver and gold, about 40 cm high, standing at 0 and looking along -y.
    python cups.py picture.jpg [width=1600]        all 27 on their shelves, to look at"""
import math, sys, os
if __name__ == '__main__': OUT, WIDE = sys.argv[1], int(dict(a.split('=') for a in sys.argv[2:]).get('width', 1200)); sys.argv = [sys.argv[0], '/tmp']
from kit import *; import samples as S
from samples import M, LAMPS
KINDS = ('street', 'strip', 'circuit', 'quarter', 'lap', 'speed', 'show', 'police', 'casino'); METALS = ('bronze', 'silver', 'gold')
RING = [tuple(int(v) / 420 for v in p.split(',')) for p in '''174,-122 183,-119 190,-112 191,-101 190,-91 189,-81 188,-70 189,-60 192,-50 196,-40 200,-31 203,-21 205,-10 204,0 202,9 197,19 192,28 187,37 184,47 182,57 183,68 185,78 188,88 190,98 189,108 182,116 172,118 162,119 152,121 141,121 133,115 130,106 127,96 123,86 113,83 104,81 94,77 90,69 87,58 85,48 81,39 73,33 62,32 52,31 42,29 33,23 27,15 25,5 25,-5 24,-15 24,-26 24,-36 23,-47 18,-56 10,-61 0,-63 -9,-60 -17,-54 -21,-44 -22,-34 -22,-23 -22,-13 -23,-3 -23,7 -24,17 -24,28 -24,38 -25,49 -25,59 -25,69 -26,80 -26,90 -27,101 -30,111 -38,117 -48,119 -58,120 -68,121 -79,122 -89,122 -100,121 -109,117 -117,110 -123,102 -129,93 -135,85 -141,76 -147,68 -154,59 -159,51 -165,43 -172,34 -178,25 -184,17 -190,8 -196,0 -202,-8 -208,-16 -208,-24 -198,-22 -189,-18 -179,-14 -169,-10 -160,-6 -151,-9 -145,-17 -140,-26 -135,-36 -132,-46 -137,-54 -146,-59 -155,-64 -165,-69 -171,-76 -172,-86 -172,-96 -171,-106 -168,-116 -160,-121 -149,-122 -139,-122 -128,-122 -118,-122 -108,-122 -97,-122 -87,-122 -76,-122 -66,-122 -55,-122 -45,-122 -35,-122 -24,-122 -14,-122 -3,-122 7,-122 17,-122 28,-122 38,-122 48,-122 59,-122 69,-122 80,-122 90,-122 101,-122 111,-122 121,-122 132,-122 142,-122 153,-122 163,-122'''.split()] # the race park's own circuit, from racepark.ride
def metal(m, dull=False): # polished, and the same metal brushed
    c = dict(bronze=(.56, .30, .15), silver=(.80, .81, .83), gold=(.86, .60, .22))[m]; return mat(f'Cup{m}{"Dull" if dull else ""}', tuple(q * (.8 if dull else 1) for q in c), .38 if dull else .12, 1.)
def turned(P, m, y=0., n=64): # a profile (radius, height) turned round
    V = [(a * math.cos(t), y + a * math.sin(t), b) for a, b in P for t in np.linspace(0, 2 * np.pi, n, endpoint=False)]; o = mesh('turned', V, [(q * n + j, q * n + (j + 1) % n, (q + 1) * n + (j + 1) % n, (q + 1) * n + j) for q in range(len(P) - 1) for j in range(n)], m, True); return o
def soft(P, k=5): # a smooth line through a few points
    P = [P[0], *P, P[-1]]; return [tuple(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) for a, b, c, d in zip(*P[i - 1:i + 3])) for i in range(1, len(P) - 2) for t in np.linspace(0, 1, k, endpoint=False)] + [P[-1]]
def plate(P, y0, y1, m, edge=.0025): # a flat shape (x, z), given all the way round against the clock, standing upright
    n = len(P); o = mesh('plate', [(x, y, z) for y in (y0, y1) for x, z in P], [tuple(range(n)), tuple(range(n, 2 * n))[::-1]] + [(j, n + j, n + (j + 1) % n, (j + 1) % n) for j in range(n)], m)
    if edge: b = o.modifiers.new('b', 'BEVEL'); b.width = edge; b.segments = 3; b.limit_method = 'ANGLE'; b.angle_limit = R(28); b.harden_normals = True; o.data.shade_smooth()
    return o
def face(x, z, r, y0, y1, m, inner=0., n=96): o = disc(0, 0, 0, r, y1 - y0, m, n, inner); o.data.transform(Matrix.Translation((x, y1, z)) @ Matrix.Rotation(R(90), 4, 'X')); b = o.modifiers.new('b', 'BEVEL'); b.width = min(.003, r * .2); b.segments = 3; b.limit_method = 'ANGLE'; b.angle_limit = R(30); b.harden_normals = True; o.data.shade_smooth(); return o # a round thing that looks at you
def foot(tier, m, wide=.085): # black marble in as many steps as the trophy is worth, a band of its metal on top; returns the height
    z = .0; k = METALS.index(tier)
    for i in range(k + 1): w = wide + .016 * (k - i); box(-w, w, -w, w, z, z + (.08 if i == k else .022), M('nero', ''), .004); z += .08 if i == k else .022
    box(-wide * .8, wide * .8, -wide * .8, wide * .8, z, z + .008, m, .002); return z + .008
def star(r, n=5, inner=.42, turn=90): return [((r if i % 2 == 0 else r * inner) * math.cos(R(turn + 180 / n * i)), (r if i % 2 == 0 else r * inner) * math.sin(R(turn + 180 / n * i))) for i in range(2 * n)]
def facets(P, x, y, z, deep, m): # raised to a point in the middle, as badges are
    n = len(P); [mesh('facet', [(x + P[i][0], y, z + P[i][1]), (x + P[(i + 1) % n][0], y, z + P[(i + 1) % n][1]), (x, y - s * deep, z)], [(0, 1, 2) if s > 0 else (1, 0, 2)], m) for i in range(n) for s in (1, -1)]
def cup(kind, tier):
    m, d = metal(tier), metal(tier, True); bk = mat('CupBlack', (.012, .012, .014), .3, coat=.6); wh = mat('CupWhite', (.8, .79, .76), .5); red = mat('CupRed', (.6, .012, .012), .28, coat=.8); z = foot(tier, m); a = [i * math.pi / 32 for i in range(65)]
    if kind == 'street': # the loving cup: a wide bowl with two handles, laurel round it
        turned(soft([(.05, z), (.046, z + .008), (.018, z + .024), (.012, z + .06), (.02, z + .075), (.013, z + .088), (.03, z + .10), (.066, z + .14), (.082, z + .20), (.088, z + .262), (.094, z + .272)]) + [(.090, z + .274)] + soft([(.084, z + .268), (.077, z + .20), (.05, z + .135), (.001, z + .112)]), m)
        for s in (-1, 1): pipe(soft([(s * .086, 0, z + .245), (s * .125, 0, z + .262), (s * .148, 0, z + .222), (s * .122, 0, z + .165), (s * .062, 0, z + .137)], 9), .0055, m, 16)
        for s in (-1, 1):
            for i in range(9): t = -.15 + i * .16; X = s * .062 * math.sin(t) * 1.0; Z = z + .165 + .055 * (1 - math.cos(t)); y = -math.sqrt(max(.0001, (.074 + .12 * (Z - z - .165)) ** 2 - X * X)); o = plate([(0, -.012), (.0045, -.002), (.0038, .006), (0, .013), (-.0038, .006), (-.0045, -.002)], -.0016, .0016, d, .0008); o.data.transform(Matrix.Translation((X, y - .001, Z)) @ Matrix.Rotation(math.atan2(X, -y), 4, 'Z') @ Matrix.Rotation(-s * (.5 + t * .75), 4, 'Y'))
    elif kind == 'strip': # the start tree, its last lamp green
        box(-.05, .05, -.035, .035, z, z + .018, d, .004); box(-.011, .011, -.011, .011, z + .018, z + .37, m, .003); box(-.03, .03, -.014, .014, z + .10, z + .365, bk, .006); box(-.0335, .0335, -.011, .017, z + .0965, z + .3685, m, .006)
        [face(s * .0155, z + .335, .0095, -.019, -.012, mat('CupLamp0', (.9, .88, .8), .2, glow=(1, .93, .8), power=.8)) for s in (-1, 1)]; col = [((.9, .30, .01), .35)] * 3 + [((.02, .7, .08), 1.2), ((.25, .008, .008), 0)]
        for i, (c, g) in enumerate(col):
            for s in (-1, 1): Z = z + .298 - i * .041; L = mat(f'CupLamp{1 if i < 3 else i}', c, .12, glow=c if g else None, power=g, coat=1.); o = turned([(.0165, 0), (.0155, .004), (.011, .008), (.005, .0098), (.0002, .0102)], L, n=32); o.data.transform(Matrix.Translation((s * .034, -.016, Z)) @ Matrix.Rotation(R(90), 4, 'X')); face(s * .034, Z, .0195, -.0175, .012, m, .0168, 48); face(s * .034, Z, .0168, -.014, .010, bk, n=48)
            pipe([(-.034, 0, Z), (.034, 0, Z)], .004, m)
    elif kind == 'circuit': # a chequered flag in the wind
        pipe([(-.075, 0, z), (-.075, 0, z + .345)], .0055, m, 20); turned([(.0055, z + .343), (.011, z + .348), (.0135, z + .356), (.011, z + .364), (.0002, z + .368)], m, 0, 32).data.transform(Matrix.Translation((-.075, 0, 0))); turned(soft([(.032, z), (.028, z + .006), (.010, z + .012), (.007, z + .03)]), m, 0, 40).data.transform(Matrix.Translation((-.075, 0, 0)))
        NX, NZ, F = 6, 5, 6; W = lambda u, v: (-.07 + .205 * u, .021 * math.sin(u * 7.2 + v * .7) * min(1, u * 3), z + .175 + .155 * v - .022 * u + .008 * math.sin(u * 6)); 
        for i in range(NX):
            for j in range(NZ):
                k = F + 1; V = [(lambda p, s: (p[0], p[1] + s * .0016, p[2]))(W((i + a_ / F) / NX, (j + b_ / F) / NZ), s) for s in (-1, 1) for b_ in range(k) for a_ in range(k)]; Q = [(b_ * k + a_, b_ * k + a_ + 1, b_ * k + k + a_ + 1, b_ * k + k + a_) for b_ in range(F) for a_ in range(F)]; mesh('flag', V, Q + [tuple(k * k + q for q in f[::-1]) for f in Q], m if (i + j) % 2 else bk, True)
        for v in (0, 1): pipe([W(i / 40, v) for i in range(41)], .0024, m, 12)
        pipe([W(1, i / 12) for i in range(13)], .0024, m, 12)
    elif kind == 'quarter': # a stopwatch
        c = z + .185; turned(soft([(.04, z), (.03, z + .01), (.012, z + .03), (.010, z + .075)]), m); face(0, c, .108, -.017, .017, m, .094); face(0, c, .108, -.010, .0165, d); face(0, c, .0945, -.012, -.009, wh)
        for i in range(60): o = box(-.0009 if i % 5 else -.0018, .0009 if i % 5 else .0018, -.0128, -.0118, .082 if i % 5 else .072, .089, bk, 0); o.data.transform(Matrix.Translation((0, 0, c)) @ Matrix.Rotation(R(6 * i), 4, 'Y'))
        for t, l, w, q in ((54, .078, .0016, red), (300, .045, .0026, bk)): o = plate([(-w, -.018), (w, -.018), (w * .5, l), (-w * .5, l)], -.0152, -.0138, q, 0); o.data.transform(Matrix.Translation((0, 0, c)) @ Matrix.Rotation(R(t), 4, 'Y'))
        face(0, c, .006, -.0172, -.012, m); [(lambda o: o.data.transform(Matrix.Translation((0, 0, c)) @ Matrix.Rotation(R(t), 4, 'Y')))(turned([(.008, .104), (.008, .118), (r, .119), (r, .119 + h), (r * .9, .121 + h), (.0002, .122 + h)], m, 0, 32)) for t, r, h in ((0, .015, .016), (-38, .010, .008), (38, .010, .008))]; pipe([(.024 * math.sin(t), 0, c + .145 + .024 * math.cos(t)) for t in np.linspace(0, 2 * np.pi, 40, endpoint=False)], .003, m, 12, True)
    elif kind == 'lap': # the circuit itself
        turned(soft([(.045, z), (.036, z + .010), (.014, z + .026), (.009, z + .055), (.008, z + .082)]), m); c = z + .225; P = [(x * .50, z_ * .50) for x, z_ in RING]; pipe([(x, 0, c + q) for x, q in P], .0066, m, 16, True); i0 = 125; x, q = P[i0]; box(x - .003, x + .003, -.0105, .009, c + q - .012, c + q + .012, wh, .001)
    elif kind == 'speed': # a wheel with wings
        turned(soft([(.045, z), (.036, z + .010), (.013, z + .03), (.009, z + .09), (.011, z + .13)]), m); c = z + .20; ty = turned([(.058, -.017), (.070, -.017), (.077, -.011), (.077, .011), (.070, .017), (.058, .017), (.058, -.017)], bk, 0, 80); ty.data.transform(Matrix.Translation((0, 0, c)) @ Matrix.Rotation(R(90), 4, 'X')); face(0, c, .059, -.016, .016, m, .052); face(0, c, .052, -.002, .010, d); face(0, c, .012, -.013, 0, m, n=40)
        for i in range(10): o = plate([(-.0035, .010), (.0035, .010), (.0058, .054), (-.0058, .054)], -.0115, -.001, m, .0012); o.data.transform(Matrix.Translation((0, 0, c)) @ Matrix.Rotation(R(36 * i), 4, 'Y'))
        for s in (-1, 1):
            for i in range(6): # feathers, the upper ones longest
                l = .135 - .017 * i; h = .056 - .0195 * i; up = R(31 - 7 * i); w = .0135; E = soft([(0, w * .55), (l * .5, w), (l * .85, w * .75), (l, .001), (l * .82, -w * .5), (l * .5, -w * .62), (0, -w * .5)], 5); Q = [(s * (.066 - .012 * abs(h) / .056 + x * math.cos(up) - q * math.sin(up)), c + h + x * math.sin(up) + q * math.cos(up)) for x, q in E]; Q = Q if s < 0 else Q[::-1]; plate(Q, -.004 - .0022 * (i % 2), .004 - .0022 * (i % 2), m if i % 2 == 0 else d, .0016)
    elif kind == 'show': # a star on a slender stem
        turned(soft([(.05, z), (.042, z + .010), (.016, z + .028), (.0095, z + .07), (.017, z + .098), (.0095, z + .115), (.007, z + .165), (.013, z + .185), (.005, z + .20)]), m); facets(star(.098, 5, .40), 0, 0, z + .272, .026, m); [pipe([(x + q * .012, 0, w), (x + q * .012 + .0001, 0, w + .0001)], .001, m) for x, q, w in ()]
        for r_, y in ((.086, 0),): pipe([(r_ * 1.02 * math.cos(t), y, z + .272 + r_ * 1.02 * math.sin(t)) for t in np.linspace(0, 2 * np.pi, 72, endpoint=False)], .0026, d, 12, True)
    elif kind == 'police': # a badge
        turned(soft([(.045, z), (.036, z + .010), (.013, z + .026), (.009, z + .06), (.008, z + .10)]), m); c = z + .205; H = [(0, -.118), (.040, -.092), (.074, -.055), (.086, -.005), (.078, .050), (.092, .085), (.060, .092), (.032, .084), (0, .104)]; E = soft([(-x, q) for x, q in H[1:-1]][::-1] + [H[0]] + H[1:-1], 4); E = soft([H[0], *H[1:5]], 5)[:-1] + [H[4]] + soft([H[5], *H[6:]], 4); E = E + [(-x, q) for x, q in E[1:-1]][::-1]
        big = lambda k, y0, y1, w, e: plate([(x * k, c + q * k) for x, q in E], y0, y1, w, e); big(1, -.008, .008, m, .003); big(.9, -.0095, 0, d, .001); face(0, c + .002, .050, -.0135, 0, m, .043); face(0, c + .002, .043, -.0105, 0, mat('CupBlue', (.008, .02, .10), .2, coat=1.)); facets(star(.038, 7, .5), 0, -.0105, c + .002, .009, m)
        for s in (-1, 1): [pipe([(s * (.022 + .008 * i), -.0105, c - .062 - .0065 * i + .0), (s * (.036 + .008 * i), -.0105, c - .050 - .0065 * i + .006)], .0016, m, 8) for i in range(-1, 2)]
        pipe([(-.034, -.0105, c + .068), (.034, -.0105, c + .068)], .0024, m, 12)
    else: # chips, and one standing on its edge
        def chip(col, n=8):
            r = .050; h = .0085; O = [disc(0, 0, -h / 2, r * .985, h, col, 96), disc(0, 0, -h / 2 - .0006, r * .66, h + .0012, wh if col is not wh else bk, 64), disc(0, 0, -h / 2 - .0009, r * .56, h + .0018, col, 64)]
            for i in range(n): a_ = 2 * math.pi * i / n; T_ = np.linspace(a_ - .16, a_ + .16, 7); V = [(q * math.cos(t), q * math.sin(t), w) for w in (-h / 2 - .0003, h / 2 + .0003) for q in (r * .74, r * .992) for t in T_]; I = lambda w, q, j: (w * 2 + q) * 7 + j; O.append(mesh('mark', V, [f for j in range(6) for f in ((I(1, 0, j), I(1, 1, j), I(1, 1, j + 1), I(1, 0, j + 1)), (I(0, 1, j), I(0, 1, j + 1), I(1, 1, j + 1), I(1, 1, j)), (I(0, 0, j + 1), I(0, 1, j + 1), I(0, 1, j), I(0, 0, j)))], m))
            O.append(disc(0, 0, -h / 2 - .0015, r * .30, h + .003, m, 48)); return O
        green, blue = mat('CupGreen', (.01, .16, .05), .35, coat=.4), mat('CupNavy', (.01, .03, .16), .35, coat=.4)
        def lay(O, X): [o.data.transform(X) for o in O]
        for (x, y, n), c in zip(((-.048, .018, 5), (.050, .014, 8), (.0, -.03, 0)), (red, blue, green)): [lay(chip(c), Matrix.Translation((x + .0012 * math.sin(i * 2.3), y + .0012 * math.cos(i * 3.1), z + .0046 + i * .0094)) @ Matrix.Rotation(i * 1.9, 4, 'Z')) for i in range(n)]
        s = 2.15; c = z + .185; turned(soft([(.030, z), (.020, z + .012), (.011, z + .04), (.009, z + .085)]), m); lay(chip(bk), Matrix.Translation((0, .0, c)) @ Matrix.Rotation(R(90), 4, 'X') @ Matrix.Scale(s, 4)); facets([(0, .021), (-.020, -.002), (-.014, -.013), (-.004, -.010), (-.007, -.022), (.007, -.022), (.004, -.010), (.014, -.013), (.020, -.002)], 0, -.0126, c + .001, .004, bk) # a spade in its middle
def label(): # what the letters stand on, leaning back a little
    o = box(-.215, .215, -.003, .003, 0, .058, mat('CupPlate', (.018, .018, .02), .32, 1.), .0015); o.data.transform(Matrix.Rotation(R(-15), 4, 'X')); box(-.215, .215, -.004, .022, 0, .004, metal('gold', True), .001)
def shelves():
    for z in (.75, 1.35, 1.95): box(-2.6, 2.6, -.38, -.0, z, z + .035, M('smoked', ''), .003); box(-2.6, 2.6, -.05, -.03, z + .035, z + .05, M('warm', ''), 0); S.lamp(0, -.2, z + .57, 5, .1, 22, LAMPS['warm'])
if __name__ == '__main__':
    fresh(); S.air((1, .97, .93), .25); box(-4, 4, 0, .1, 0, 3, M('walnut', ''), 0); box(-4, 4, -6, 0, -.1, 0, M('epoxy', ''), 0); shelves(); lamp(0, -2.2, 2.9, 5, .8, 130, LAMPS['soft'], (0, .6, -1)); view = bpy.context.view_layer
    for i, k in enumerate(KINDS):
        for j, m in enumerate(METALS):
            was = set(bpy.data.objects); cup(k, m); label_ = set(bpy.data.objects) - was; X = Matrix.Translation((-2.3 + i * .575, -.18, .785 + .6 * j)); view.update(); [setattr(o, 'matrix_world', X @ o.matrix_world) for o in label_]; was = set(bpy.data.objects); label(); view.update(); [setattr(o, 'matrix_world', Matrix.Translation((-2.3 + i * .575, -.345, .785 + .6 * j)) @ o.matrix_world) for o in set(bpy.data.objects) - was]
    picture(OUT, (0, -4.6, 1.55), (0, 0, 1.45), 30, (WIDE, WIDE * 7 // 16), 40, .35, bounces=6)
