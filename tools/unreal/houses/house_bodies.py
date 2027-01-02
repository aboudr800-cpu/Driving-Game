"""The three houses themselves, room by room, after plan.py: what is always there goes into <house>_body, what depends on a choice into <house>_<part>_<choice>. THINGS says what else stands where."""
from house_parts import *
THINGS = {}  # house: [(part, choice or None, model, where)], more than one line of a part for things that stand there several times
def place(house, p, wide=False):
    """What one chooses, where the plan has a place for it."""
    L_ = THINGS.setdefault(house, []); at = lambda k: T(*[p.anchor[k][i] for i in (0, 1, 2, 3)])
    for k in ('fire', 'art', 'bench', 'lounge', 'garden'):
        if k in p.anchor: L_ += [(k, c, f'{k}_{c}', at(k)) for c in PARTS[k] if c != 'none']
    L_ += [('feature', c, f"feature{'wide' * wide}_{c}", at('feature')) for c in PARTS['feature']] + [('sign', 'route', 'sign_route', at('sign')), ('sign', 'name', 'letters_steel', at('sign')), ('sign', 'neon', 'letters_neon', at('sign'))]; L_.append(('bench', 'engine', 'engine', at('bench') @ T(p.anchor['bench'][4], -1.75, 0, 0)))
    L_ += [('plants', c, f'plants_{c}{k}', T(*q)) for k, q in enumerate(p.few) for c, n in (('few', 2), ('many', 5), ('olive', 3), ('palms', 3)) if k < n]
def seats(house, L_, rug):
    """L_: x y z turn of the chairs; rug: x0 x1 y0 y1 z, 3 to 2."""
    THINGS[house] += [('chairs', c, f'chairs_{c}', T(*q)) for q in L_ for c in PARTS['chairs']]; x0, x1, y0, y1, z = rug; q = T((x0 + x1) / 2, (y0 + y1) / 2, z) @ Matrix.Diagonal(((x1 - x0) / 3, (y1 - y0) / 2, 1, 1)); THINGS[house] += [('rug', c, f'rug_{c}', q) for c in PARTS['rug'] if c != 'none']
def lounger(x, y, z): cushion(x, x + .75, y, y + 1.8, z + .22, z + .34, pale, .05); o = cushion(x, x + .75, 0, .85, 0, .12, pale, .05); o.data.transform(Matrix.Translation((0, y + 1.75, z + .24)) @ Matrix.Rotation(R(38), 4, 'X')); box(x + .05, x + .7, y + .1, y + 2.4, z + .14, z + .21, M('cedar', ''), .01); [box(q, q + .05, w, w + .05, z, z + .15, bk, .004) for q in (x + .05, x + .65) for w in (y + .2, y + 2.2)]
def pool_(house, x0, x1, y0, y1, slope, deep, F, sides):
    """A pool one walks into: a long slope from its left end, eyes of light in the walls."""
    with part(f'{house}_body'):
        mesh('slope', [(x0, y0, F), (slope, y0, deep), (slope, y1, deep), (x0, y1, F)], [(0, 1, 2, 3)], TILES); box(slope, x1, y0, y1, deep - .1, deep, TILES, 0); [mesh('side', [(a, y, deep - .1), (b, y, deep - .1), (b, y, F - .02), (a, y, F - .02)], [f], TILES) for a, b, y, f in ((x0, x1, y1, (3, 2, 1, 0)), (x0, x1, y0, (0, 1, 2, 3)))]; box(x1, x1 + .02, y0, y1, deep, F - .02, TILES, 0); [box(*q, F - .1, F + .035, FRONT, .01) for q in sides]
        for q in (x1 - 1.62, x1 - 1.16):  # a ladder at the deep end
            a = np.linspace(0, math.pi, 13); pipe([(q, y1 + .42, F + .02), (q, y1 + .42, F + .5), *[(q, y1 + .17 + .25 * math.cos(t), F + .5 + .22 * math.sin(t)) for t in a], (q, y1 - .08, F + .3), (q, y1 - .08, deep + .35), (q, y1 - .01, deep + .30)], .019, steel, 20); disc(q, y1 + .42, F + .012, .05, .014, steel, 32)
        for k in range(4): box(x1 - 1.62, x1 - 1.16, y1 - .12, y1 - .04, F - .28 - k * .26, F - .262 - k * .26, steel, .004)
        o = mesh('water', [(x0 + .12, y0, F - .035), (x1, y0, F - .035), (x1, y1, F - .035), (x0 + .12, y1, F - .035)], [(0, 1, 2, 3)], WATER)
    K = dict(clear=[(1, .90, .72)] * 4, blue=[(.03, .26, 1)] * 4, dark=[(1, .78, .5)] * 4, color=[(1, .06, .45), (.42, .10, 1), (.03, .45, 1), (.05, .9, .6)])
    for c, k in K.items():
        with part(f'{house}_pool_{c}'):
            for i, x in enumerate(np.linspace(slope - 1.2, x1 - 1.2, 4)): o = disc(0, 0, 0, .10, .02, mat(f'Eye{c}{i if c == "color" else ""}', (0, 0, 0), glow=k[i], power=9), 24); o.matrix_world = Matrix.Translation((x, y1 - .005, -.62)) @ Matrix.Rotation(R(90), 4, 'X'); r_lamp(x, y1 - .1, -.62, .3, .3, 22, k[i], (0, -1, -.15))
def firepit(x, y, z): box(x - 1, x + 1, y - .35, y + .35, z, z + .36, FRONT, .02); box(x - .85, x + .85, y - .22, y + .22, z + .34, z + .372, bk, 0); [bpy_stone(x - .8 + 1.6 * rnd.random(), y - .18 + .36 * rnd.random(), z + .38) for _ in range(60)]; S.flames(x - .7, x + .7, y, z + .37, .3); r_lamp(x, y, z + .6, 1.5, .3, 45, (1, .5, .2), (0, 0, 1)); r_lamp(x, y, z + .62, 1.5, .3, 30, (1, .5, .2))
def bpy_stone(x, y, z): s = .03 + .02 * rnd.random(); mesh('stone', [(x + s * math.cos(a) * w, y + s * math.sin(a) * w, z + h * s) for h, w in ((-.6, .6), (0, 1), (.5, .55)) for a in np.linspace(0, 6.283, 7)[:-1]], [(i * 6 + j, i * 6 + (j + 1) % 6, i * 6 + 6 + (j + 1) % 6, i * 6 + 6 + j) for i in range(2) for j in range(6)] + [tuple(range(12, 18))], mat('Lava', (.03, .028, .027), .9), False)

def glass_house():
    H_ = 'glass'; p = plan.glass(); G_, F, U = -5.4, .07, 4.63; C = -.95; Z = 3.48; N = 6.6; down = (8.55, 9.95, -4.2, 4.8); up = (5.0, 6.3, -1.6, 5.0); body = f'{H_}_body'
    with part(body):
        stairs(p); rails(p, lambda a, b: a[0] < -20.35 and b[0] < -20.35 and a[2] < .01 and min(a[1], b[1]) < -5 or max(a[0], b[0]) < -20.35); ground(p, skip=(3,))
        # ---- the garage
        box(-20.4, 10.4, -12.3, 7.4, G_ - .4, G_, GFLOOR, 0); plate(-20.4, 11.2, -13.5, 7.4, C, -.02, white, [down], 0); [box(-20.4, -20.02, *q, conc, 0) for q in ((-12.3, -5.2, G_, C), (1.2, 7.4, G_, C), (-5.2, 1.2, G_ + 3.3, C))]; box(10.02, 10.4, -12.3, 7.4, G_, C, conc, 0); box(-20.4, 10.4, 7.02, 7.4, G_, C, conc, 0); plate(-20, 10, -12, 7, C - .055, C - .005, dark, [down], 0)
        windows((-20, -12), (10, -12), G_, C, 10, bk, glass('Pane'), .06, .14); box(-20.4, 10.4, -13.5, -12.3, G_ - .5, G_ - .02, FRONT, .01); [box(-20.1, -20.02, *q, bk, .004) for q in ((-5.28, -5.18, G_, G_ + 3.3), (1.18, 1.28, G_, G_ + 3.3), (-5.28, 1.28, G_ + 3.28, G_ + 3.38))]; box(-20.06, -20.0, -5.2, 1.2, G_ + 3.24, G_ + 3.27, led, 0)
        prop('korean_fire_extinguisher_01', -10.3, 6.8, G_, 0); box(-19.95, 9.95, 6.9, 6.98, G_, G_ + .09, bk, 0)
        for x in (8.55, 9.95 - .1): box(x, x + .1, -4.2, 4.8, C, F, white, 0)
        [box(8.45, 10.05, y, y + .1, C, F, white, 0) for y in (-4.3, 4.8)]
        # the ramp between its walls, a line of light low on both sides, lamps at the way in
        [box(-57, -20.4, *q, -6.5, .95, FRONT, .01) for q in ((1.6, 2.0), (-6.0, -5.6))]; [box(-57, -20.4, y, y + .02, .3 - .0, .33, warm, 0) for y in (1.57, -5.6)]; [(box(x - .15, x + .15, y, y + .03, -1.2 - (x + 57) / 36 * 3.2, -1.12 - (x + 57) / 36 * 3.2, led, 0), r_spot(x, y + (.1 if y < 0 else -.1), -1.15 - (x + 57) / 36 * 3.2, 14, (0, .4 if y < 0 else -.4, -1), 110)) for x in range(-54, -21, 5) for y in (1.57, -5.6)]
        [box(*q, -1, 1., FRONT, .01) for q in ((-66, -65.7, -6, 14), (-66, -57, -6.1, -5.8))]; [(box(x - .6, x + .6, 13.4, 14.0, 0, 2.2, FRONT, .01), box(x - .62, x - .6 if x < -60 else x - .6, 13.4, 14., 1.7, 1.74, warm, 0), r_lamp(x + (.7 if x < -60 else -.7), 13.7, 1.9, .3, .3, 25, LAMPS['warm'], (1 if x < -60 else -1, 0, -.7))) for x in (-66.3, -57.7)]
        # ---- the terrace
        plate(-20.4, 27, -13.6, 7.4, -.1, F, deck, [down, (6.4, 24.2, -13.74, -8.2), (-16, 10.3, -7, 6.9), (10.6, 26.6, -7, 5.2)], 0); box(-19.6, -17.6, 7.4, 13.6, -.1, F, deck, 0); box(-33, -19.6, 9.6, 11.6, -.1, F, deck, 0); [box(*q, -7.5, F, FRONT, 0) for q in ((10.4, 27.0, 7.0, 7.4), (27, 27.3, -13.8, 7.4), (10.4, 27.3, -13.95, -13.74))]; box(10.6, 26.6, -7, 5.2, -.3, -.13, dark, 0)
        # the pavilion
        plate(-16, 10.3, -7, 6.9, F - .1, F, FLOOR, [down, (4.7, 10.3, -7, -5.2)], 0); box(4.7, 10.3, -7, -5.2, F - .1, F, deck, 0); box(-19, 4.5, -10.4, 7.4, Z + .07, Z + .5, white, .012); box(-18.9, 4.4, -10.3, 7.3, Z + .035, Z + .07, ceilwood(), 0); glazed(-16, 4, -7, 'x', F, Z, [(-7.5, -5.1)]); glazed(-7, N, -16, 'y', F, Z, [(-2.4, 0)]); box(-16, 4, N, N + .3, F, Z, FRONT, 0); box(-16, 3.98, N - .02, N, F, Z, WALLS, 0); box(-16, 4, N - .035, N - .02, F, F + .08, white, .002)
        box(4, 4.7, -9.6, 2.0, F, 8, FRONT, .01); box(4, 4.7, 4.2, 7.4, F, 8, FRONT, .01); box(4, 4.7, 2.0, 4.2, F + 2.5, 8, FRONT, .01); [box(*q, F, F + 2.5, bk, 0) for q in ((3.99, 4.71, 1.99, 2.02), (3.99, 4.71, 4.18, 4.21))]; box(3.985, 4, -7, 2.0, F, Z, WALLS, 0); box(3.985, 4, 4.2, N, F, Z, WALLS, 0); box(3.985, 4, 2.0, 4.2, F + 2.5, Z, WALLS, 0)
        [box(x - .06, x + .06, -9.8, -9.68, F, Z + .05, bk, .01) for x in (-18.2, -9.3, -2.6)]; [downlight(-17.6 + i * 2.5, -8.7, Z + .035, 24) for i in range(9)]; [downlight(-14.2 + i * 3.1, y, Z, 38, 80) for i in range(6) for y in (-5.0, 1.6)]; r_lamp(-6, 0, Z - .06, 15, 9, 150, (1, .9, .78))
        # the hall of glass: stairs to the cars and to the bedroom
        glazed(4.7, 10.3, -5.2, 'x', F, U - .4, [(6.5, 8.5)], 1.6); glazed(-5.2, 6.9, 10.3, 'y', F, U - .4, (), 2.0); box(4.7, 10.3, 6.9, 7.1, F, U - .4, FRONT, 0); box(4.7, 10.3, 6.88, 6.9, F, U - .4, WALLS, 0); [pendant(7.4 + .5 * math.cos(a), 1 + .9 * math.sin(a), U - 1.2 - .35 * i, U - .4, .09, .13, 14) for i, a in enumerate((0, 1.3, 2.6, 3.9, 5.2))]; r_lamp(7.5, 1, U - .45, 4.5, 10, 70, LAMPS['soft'])
        # ---- upstairs
        a, b, c, d, v = .2, 17.4, -6.2, 6.6, 7.75; hole = [up]; plate(a, b, c, d, U - .38, U - .02, white, hole, 0); plate(a + .3, b - .38, c + .2, d - .2, U - .02, U, FLOOR, hole, 0); box(a, b, c, d, v - .38, v, white, .012); box(b - .38, b, c, d, U, v - .38, white, .01); box(a, a + .3, c, d, U, v - .38, white, .01); box(a, b, d - .25, d, U, v - .38, FRONT, 0); box(a + .3, b - .38, d - .27, d - .25, U, v - .38, WALLS, 0); [box(q, q + .02, c + 1.7, d - .27, U, v - .38, WALLS, 0) for q in (a + .3, b - .4)]; [box(q, q + .06, up[2], up[3], U - .4, U, white, 0) for q in (up[0] - .06, up[1])]; box(up[0] - .06, up[1] + .06, up[3], up[3] + .06, U - .4, U, white, 0)
        glazed(a + .3, b - .38, c + 1.7, 'x', U, v - .4, [(12.4, 14.8)]); bed(11.6, 13.8, 2.6, U); r_lamp(8.8, 1, v - .45, 14, 7, 340, (1, .8, .58)); [downlight(a + 2 + i * 3.1, y, v - .38, 60 if y else 24, 75) for i in range(5) for y in (c + .9, 0)]; [downlight(a + 2 + i * 3.1, -2.6, v - .38, 55, 75) for i in range(5)]; suite(U, v - .38, [('x', d - .27, 6.5, b - .42, 1), ('y', b - .4, -3.0, 4.2, 1)], (8.95, -2.3), (11.8, 1.9), (b - .4, -1.5))
        for i in range(6): q = 1.0; y = -1.2 + i * .8; box(.52, 1.12, y + .003, y + .797, U + .06, U + 2.7, WOOD, .003); box(1.12, 1.135, y + .74, y + .755, U + .9, U + 1.7, brass, .002)
        box(1.9, 3.6, -1.2, 1.4, U + .72, U + .8, COUNTER, .006); box(1.95, 3.55, -1.15, 1.35, U, U + .72, WOOD, .004); prop('Ottoman_01', 2.8, 2.6, U, 10, .8)
        # ---- what stands in the pavilion
        sofa_(-11.4, -.2, F, 4.4, 0); sofa_(-13.95, -2.8, F, 2.4, 90, leather); prop('modern_coffee_table_02', -11.5, -2.2, F + .02, 0); kitchen(-5.4, 3.95, N - .03, F, 2.72); island(-5.4, -1.2, -2.2, -1.0, F, (-4.7, -3.8, -2.9, -2.0)); [pendant(q, -1.6, F + 1.75, Z) for q in (-4.7, -3.3, -1.9)]
        # the terrace: sofas round the fire, beds by the pool
        sofa_(-11, -12.35, F, 3.8, 180, pale); sofa_(-14.1, -10.6, F, 2.4, 90, pale); sofa_(-7.9, -10.6, F, 2.4, -90, pale); firepit(-11, -10.55, F); [lounger(x, -7.75, F) for x in (17.6, 19.8, 22)]; prop('quiver_tree_02', -19, -12.6, F, 40, .9)
        for x, y, t, k, n in ((-23.5, 8.6, 20, 1.15, 'island_tree_01'), (-27, 13, 200, 1.35, 'island_tree_02'), (6.5, 12.6, 80, 1.4, 'island_tree_01'), (20, 12.2, 140, 1.25, 'island_tree_01'), (-36, 5.2, 0, 1.2, 'island_tree_02'), (-46, 5.2, 90, 1.3, 'island_tree_01')): prop(n, x, y, -.02, t, k); [r_spot(x + e, y - 1, .1, 60, (-e * .4, .4, 1.6), 70, (1, .8, .56)) for e in (-.7, .7)]
        [(box(x - .04, x + .04, y - .04, y + .04, 0, .6, bk, .004), box(x - .042, x + .042, y - .042, y + .042, .48, .55, warm, 0), r_lamp(x, y, .46, .25, .25, 10, LAMPS['warm'])) for x, y in ((-20.0, 13), (-17.2, 12), (-17.2, 9.4), (-24, 9.3), (-29, 9.3))]
    pool_(H_, 6.4, 24.2, -13.74, -8.2, 12, -1.35, F, ((6.0, 6.4, -13.74, -7.8), (24.2, 24.6, -13.74, -7.8), (6.4, 24.2, -8.2, -7.8)))
    garage_walls(H_, [((-20, 7), (-20, 1.28)), ((-20, -5.28), (-20, -12)), ((10, 7), (-20, 7)), ((10, -12), (10, 7))], C - G_ - .06, G_)
    garage_lights(H_, (-19.8, 8.4, -11.8, 6.8), G_, C - G_ - .06, [(q[0], q[1], True) for q in p.spots if not q[4]], [(q[0], q[1]) for q in p.spots if q[4]]); garage_door(H_, 3.2, 3.3); slider(f'{H_}_slider12', 1.2, Z - F); slider(f'{H_}_slider10', 1.0, U - .4 - F)
    ceilings(H_, [(-15.97, 3.97, -6.95, N, Z, ()), (a + .3, b - .4, c + 1.7, d - .27, v - .4, ())]); curtains(H_, [(((-15.9, -6.9), (3.9, -6.9)), F, Z, [(8.4, 10.8)], 1), (((-15.9, 6.5), (-15.9, -6.9)), F, Z, [(6.5, 8.9)], 1), (((a + .4, c + 1.8), (b - .45, c + 1.8)), U, v - .4, [(11.8, 14.2)], 1)])
    place(H_, p, True); seats(H_, [(-8.7, -3.6, F + .012, -62), (-9.3, -5.4, F + .012, -20)], (-14.7, -8.1, -4.6, -.2, F)); seats(H_, [(8.0, -2.3, U, 28), (9.9, -2.3, U, -28)], (10.1, 15.3, 1.15, 4.85, U)); THINGS[H_] += [('art', k, f'art_{k}', T(8.6, d - .27, U)) for k in PARTS['art'] if k != 'none']; return p

def suite(z, top, walls, chairs, bench, chest):
    """What makes a large bedroom a room: a table and a lamp between two chairs (chairs: the middle between them), a bench at the bed (x0, y0, which side its room is on), a chest of drawers with a mirror along the wall at x (chest: x, y0), and light that runs down the stone (walls: along, at, from, to, way to the wall)."""
    for along, at, u, v, s in walls:
        n = max(2, round((v - u) / 1.7)); [downlight(*((q, at - s * .55) if along == 'x' else (at - s * .55, q)), top, 60, 58, (0, .2 * s, -1) if along == 'x' else (.2 * s, 0, -1)) for q in np.linspace(u + .7, v - .7, n)]
        if along == 'x': box(u, v, at - .09 * s, at - .06 * s, top - .07, top - .04, warm, 0) if s < 0 else box(u, v, at - .09, at - .06, top - .07, top - .04, warm, 0); r_lamp((u + v) / 2, at - .08 * s, top - .06, (v - u) * .97, .05, 6 * (v - u), LAMPS['warm'], (0, .12 * s, -1))
    x, y = chairs; prop('modern_coffee_table_02', x, y - .4, z + .012, 0, .62); y += .7; disc(x, y, z, .16, .02, bk, 40); pipe([(x, y, z), (x, y, z + 1.5)], .011, brass); shade(x, y, z + 1.34, .21, .31); r_spot(x, y, z + 1.34, 40, angle=130); r_lamp(x, y, z + 1.68, .2, .2, 22, LAMPS['warm'], (0, 0, 1))
    x, y = bench; box(x, x + 1.8, y, y + .5, z + .1, z + .16, WOOD, .006); [box(x + q, x + q + .05, y + w, y + w + .05, z, z + .1, brass, .002) for q in (.08, 1.67) for w in (.04, .41)]; cushion(x, x + 1.8, y - .02, y + .52, z + .16, z + .46, SOFA, .07)
    x, y = chest
    for i in range(3): w = y + .02 + i * 1.1; box(x - .5, x, w + .004, w + 1.096, z + .14, z + .74, WOOD, .004); [box(x - .512, x - .5, w + .012, w + 1.088, z + q, z + q + .285, WOOD, .003) for q in (.15, .445)]; [box(x - .53, x - .512, w + .4, w + .7, z + q, z + q + .014, brass, .002) for q in (.40, .695)]
    box(x - .52, x, y, y + 3.34, z + .74, z + .77, COUNTER, .004); box(x - .44, x - .06, y + .12, y + 3.22, z, z + .14, bk, 0); prop('ceramic_vase_02', x - .28, y + .47, z + .77, 30); prop('bronze_whale_statue', x - .28, y + 2.87, z + .77, 80, .7); box(x - .05, x, y + .72, y + 2.62, z + 1.05, z + 2.35, bk, .004); box(x - .056, x - .05, y + .76, y + 2.58, z + 1.09, z + 2.31, mat('Mirror', (.9, .9, .9), .02, 1.), 0)
ROOMS_ = 8
def lit_rooms():
    """Eight rooms as one sees them from the street by night: a ceiling that is brighter round its lamp, a wall, what stands before it, curtains."""
    from PIL import Image, ImageDraw, ImageFilter
    W, H = 384, 512; A = Image.new('RGB', (W * ROOMS_, H)); r = random.Random(11)
    for k in range(ROOMS_):
        c = np.array(((255, 176, 104), (255, 190, 124), (255, 166, 92), (255, 208, 156), (214, 226, 255), (255, 184, 112), (255, 214, 170), (206, 220, 250))[k], 'f4') / 255; u, v = np.meshgrid(np.linspace(0, 1, W), np.linspace(0, 1, H)); lx = .25 + .5 * r.random(); wall = .16 + .5 * np.exp(-((u - lx) ** 2 * 5 + v ** 2 * 3.2)); wall[v < .17] = (.34 + .6 * np.exp(-((u - lx) ** 2 * 7 + (v - .09) ** 2 * 60)))[v < .17]; wall[v > .9] *= .55
        im = Image.fromarray((np.clip(wall[..., None] * c, 0, 1) * 255).astype('u1')); d = ImageDraw.Draw(im); dark_ = tuple(int(255 * q * .07) for q in c); mid = tuple(int(255 * q * .2) for q in c); bright = tuple(int(255 * min(1, q * 1.2)) for q in c)
        x = int(W * (.08 + .4 * r.random()))
        if k in (0, 3, 6): d.rectangle((x, 250, x + 120, 330), fill=mid); d.rectangle((x + 8, 258, x + 112, 322), fill=dark_)                    # a picture
        if k in (1, 2, 5): d.rectangle((x, 180, x + 90, 470), fill=mid); [d.rectangle((x + 5, 190 + 55 * i, x + 85, 226 + 55 * i), fill=dark_) for i in range(5)]  # shelves
        if k in (0, 1, 3, 5): d.rounded_rectangle((60, 400, 300, 475), 14, fill=dark_); d.rounded_rectangle((48, 375, 310, 425), 14, fill=dark_)           # a sofa
        if k in (2, 6): d.rectangle((70, 410, 320, 420), fill=dark_); [d.rectangle((q, 420, q + 6, 480), fill=dark_) for q in (84, 300)]; d.line((190, 80, 190, 230), fill=dark_, width=2); d.ellipse((160, 222, 220, 256), fill=bright)  # a table under its lamp
        if k in (4, 7): [(d.rectangle((q, 385, q + 110, 393), fill=dark_), d.rectangle((q + 30, 335, q + 80, 375), fill=(150, 180, 215))) for q in (30, 190)]; [d.rectangle((q, 40, q + 90, 50), fill=bright) for q in (60, 220)]  # an office
        if k in (0, 2, 5, 6): d.rectangle((326, 300, 330, 480), fill=dark_); d.polygon(((306, 300), (350, 300), (340, 262), (316, 262)), fill=bright)      # a lamp that stands
        im = im.filter(ImageFilter.GaussianBlur(2.2)); a = np.asarray(im, 'f4').copy(); q = (0, 44, 90, 0, 0, 120, 60, 0)[k]
        for x0, x1 in ((0, q), (W - q, W)): a[:, x0:x1] = (np.array(c) * 255 * .42) * (.75 + .25 * np.sin(np.arange(x0, x1) * .55))[None, :, None] * np.linspace(1, .6, H)[:, None, None]
        if k == 3: a[:210] = np.array(c) * 255 * .5 * (.86 + .14 * (np.arange(210) % 12 > 2))[:, None, None]                                       # a blind, half down
        A.paste(Image.fromarray(np.clip(a, 0, 255).astype('u1')), (k * W, 0))
    return A
def room_window(V, k, turned):
    """One lit window: V its corners, lower left, lower right, upper right, upper left as seen from outside."""
    m = S.image('LitRooms', lit_rooms, .2, 1.5, (0, 0, 1, 1)); o = mesh('room', V, [(0, 1, 2, 3)], m); L_ = o.data.uv_layers.new(name='Own').data; a, b = (k + .01) / ROOMS_, (k + .99) / ROOMS_; a, b = (b, a) if turned else (a, b)
    for q, w in zip(L_, ((a, .005), (b, .005), (b, .995), (a, .995))): q.uv = w
    t = m.node_tree; i = next(x for x in t.nodes if x.type == 'TEX_IMAGE')
    if not any(x.type == 'UVMAP' for x in t.nodes): u = t.nodes.new('ShaderNodeUVMap'); u.uv_map = 'Own'; t.links.new(u.outputs[0], i.inputs[0])

def tower_house():
    H_ = 'tower'; p = plan.tower(); z = 100.; X0, X1, Y0, Y1, H = -17, 22, -9, 8, 4.7; e0, e1, ey = 8.4, 14.6, 14.3; bronze = mat('Bronze', (.25, .15, .08), .3, 1.); r = random.Random(4)
    with part(f'{H_}_body'):
        box(X0, 0, Y0, Y1, z - .3, z, FLOOR, 0); box(0, X1, Y0, Y1 + .3, z - .3, z, GFLOOR, 0); box(X0 - .4, X1 + .4, Y0 - .4, Y1 + .3, z - .8, z - .3, bk, 0); box(X0 - .4, X1 + .4, Y0 - .5, ey + .4, z + H + .02, z + H + .6, dark, .02)
        glazed(X0, X1, Y0, 'x', z, z + H); glazed(Y0, Y1, X0, 'y', z, z + H); glazed(Y0, Y1, X1, 'y', z, z + H); glazed(Y0 + .1, Y1, 0, 'y', z, z + H, [(1.6, 4.0)], 1.6); box(X0 - .4, e0, Y1 + .02, Y1 + .3, z, z + H, dark, 0); box(e1, X1 + .4, Y1 + .02, Y1 + .3, z, z + H, dark, 0); box(e0, e1, Y1, Y1 + .3, z + 3.5, z + H, dark, 0); box(X0, -.05, Y1, Y1 + .02, z, z + H, WALLS, 0); box(X0, -.05, Y1 - .015, Y1, z, z + .08, bk, 0)
        [downlight(-15.4 + i * 2.8, y, z + H, 40) for i in range(6) for y in (-7.4, -2.6, 2.2)]; r_lamp(-8.5, -.5, z + H - .05, 14, 13, 230, (1, .8, .6)); [box(X0 + .1, -.1, y, y + .03, z + H - .02, z + H - .005, warm, 0) for y in (Y0 + .3,)]
        sofa_(-10.4, -.85, z, 5.4, 0, None, 1.05); sofa_(-13.4, -3.4, z, 3.2, 90, leather, 1.05); prop('modern_coffee_table_02', -10.9, -3.4, z + .015, 0, 1.15); prop('modern_coffee_table_02', -9.3, -3.7, z + .015, 0, .8); prop('horse_statue_01', -9.3, -3.7, z + .32, 40, .9)
        island(-6.4, -2.6, 5.0, 6.1, z, (-6, -4.9, -3.8)); tap(-3.2, 5.9, z + .92); [pendant(q, 5.5, z + 1.9, z + H) for q in (-5.9, -4.5, -3.1)]
        # ---- the shaft of glass, and what it lands on below
        [box(q, q + .2, Y1 + .3, ey, z + k * 4.2 - .1, z + k * 4.2 + .1, bk, 0) for q in (e0 - .2, e1) for k in range(-24, 2)]; [box(q, q + .2, u, u + .16, 0, z + H, bk, 0) for q in (e0 - .2, e1) for u in (Y1 + .3, ey - .16)]; [box(q + .09, q + .11, Y1 + .46, ey - .16, 0, z + H, PANELS, 0) for q in (e0 - .2, e1)]; box(e0 - .2, e1 + .2, ey - .06, ey - .04, 3.6, z + H, PANELS, 0); [box(e0 - .2, e1 + .2, ey - .1, ey, z + k * 4.2 - .1, z + k * 4.2 + .1, bk, 0) for k in range(-22, 2)]
        [box(q, q + .03, u, u + .03, .5, z + 4.2, led, 0) for q in (e0 + .02, e1 - .05) for u in (Y1 + .5, ey - .3)]; [box(q, q + .14, Y1 - .02, Y1 + .32, z, z + 3.5, steel, .01) for q in (e0 - .04, e1 - .1)]; box(e0 - .04, e1 + .04, Y1 - .02, Y1 + .32, z + 3.42, z + 3.56, steel, .01); [box(e0 + .1, e1 - .1, Y1 - .5 + k * .24, Y1 - .38 + k * .24, z + .001, z + .004, mat('Yellow', (.75, .45, .02), .5) if k % 2 == 0 else bk, 0) for k in range(2)]
        # ---- the tower under it: floors, fins of bronze, rooms that are lit
        for k in range(1, 25):
            q = k * 4 + 1.; box(X0 - .55, X1 + .55, Y0 - .55, Y1 + .1, q - .22, q + .22, mat('Slab', (.2, .195, .19), .7), .01)
        for k in range(0, 25):
            lo, hi = (0 if k == 0 else k * 4 + 1.22), k * 4 + 4.78
            for (a, b), at, al in (((X0 - .4, X1 + .4), Y0 - .4, 'x'), ((Y0 - .4, Y1), X0 - .4, 'y'), ((Y0 - .4, Y1), X1 + .4, 'y'), ((X0 - .4, X1 + .4), Y1 + .1, 'x')):
                n = round((b - a) / 3); w = (b - a) / n; s = 1 if at > 0 else -1; P = lambda u, v, f, g, m, lo_=lo, hi_=hi: box(u, v, *sorted((at - s * f, at - s * g)), lo_, hi_, m, 0) if al == 'x' else box(*sorted((at - s * f, at - s * g)), u, v, lo_, hi_, m, 0)
                P(a, b, .02, .05, mat('TowerGlass', (.02, .026, .034), .05, spec=.9))
                on = r.random() < .1
                for i in range(n):
                    P(a + i * w - .04, a + i * w + .04, -.16, .02, bronze)
                    if (on or r.random() < .22) and hi < 99:
                        u, v = a + i * w + .06, a + (i + 1) * w - .06; q = at + s * .004; z0, z1 = lo + .1, hi - .1; k_ = r.randrange(ROOMS_); u, v = (u, v) if (s < 0) == (al == 'x') else (v, u); room_window([(x, q, h) if al == 'x' else (q, x, h) for x, h in ((u, z0), (v, z0), (v, z1), (u, z1))], k_, r.random() < .5)
        # ---- the street: portal of bronze and stone, a canopy, lamps
        for x in (e0 - 1.7, e1 + .3): box(x, x + 1.4, ey - .3, ey + .1, 0, 5.2, slabs('Stone'), .01); box(x + .64, x + .76, ey + .1, ey + .13, .8, 4.4, warm, 0); r_lamp(x + .7, ey + .5, 3.4, .2, 1.4, 40, LAMPS['warm'], (0, 1, -.6))
        box(e0 - 2, e1 + 2, ey - .3, ey + 2.6, 5.2, 5.5, bronze, .02); [downlight(x, ey + 1.4, 5.2, 60, 80) for x in np.arange(e0 - 1, e1 + 1.1, 1.65)]; box(-17.5, 23, Y1 + .4, 17, -.1, .0, road, 0); [box(q, q + .2, Y1 + .4, ey, 0, 3.6, dark, 0) for q in (e0 - .4, e1 + .2)]; box(X0 - .4, X1 + .4, Y1 + .1, Y1 + .4, 0, 5, slabs('Stone'), 0)
        [(box(x - 1., x + 1., ey - 1.2, ey - .2, 0, .5, slabs('Stone'), .02), prop('island_tree_02', x, ey - .7, .48, 60 * i, .7), r_spot(x, ey + .2, .6, 60, (0, -.4, 2), 70)) for i, x in enumerate((-12, -6, 0, 19.5))]; ground(p, skip=(2,))
    with part('Elevator'): box(-3.05, 3.05, -2.95, 2.95, -.18, 0, mat('Plate', (.35, .35, .36), .32, 1., bump=.1, bumpsize=40), .01); [box(q, q + .05, -2.9, 2.9, .0, .03, led, 0) for q in (-3.02, 2.97)]; [box(q, q + .06, -2.9, 2.9, .03, 1.0, dark, .004) for q in (-3.04, 2.98)]; box(2.94, 3.0, -1.5, -1.3, 1.0, 1.35, steel, .01); disc(2.96, -1.4, 1.2, .03, .01, led, 24)
    for n in ('ElevatorDoor',):  # one of two halves: 0 is its lower edge, the upper half goes up, the lower one down behind it
        with part(n): windows((-3.1, 0), (3.1, 0), 0, 1.75, 4, bk, glass('Pane'), .06, .06)
    garage_walls(H_, [((e0 - .1, Y1), (0.05, Y1)), ((X1, Y1), (e1 + .1, Y1))], H - .02, z); garage_lights(H_, (.3, X1 - .2, Y0 + .3, Y1 - .2), z, H, [(q[0], q[1], abs(math.sin(q[2])) < .5) for q in p.spots if not q[4]], [(q[0], q[1]) for q in p.spots if q[4]]); slider(f'{H_}_slider12', 1.2, H)
    with part(f'{H_}_body'): box(.04, X1, Y0, Y1, z + H, z + H + .02, dark, 0)
    ceilings(H_, [(X0, -.04, Y0, Y1, z + H, ())]); curtains(H_, [(((X0 + .1, Y0 + .1), (-.1, Y0 + .1)), z, z + H, (), 1), (((X0 + .1, Y1 - .1), (X0 + .1, Y0 + .1)), z, z + H, (), 1)]); place(H_, p); seats(H_, [(-6.3, -3.0, z, -75), (-6.6, -5.2, z, -45)], (-14.4, -5.4, -6.9, -.9, z)); return p

def estate_house():
    H_ = 'estate'; p = plan.estate(); X0, X1, Y0, Y1, H = -26, 22, -9, 9, 5.4; w = (X1 - X0 - .5) / 8; a, b, c, d = X1 + .5, X1 + 17, -10, 6; F, U = .05, 3.95; Z = 3.45; A_, B_, C_, D_ = a + 1.2, a + 13, c + 2.6, d - 2; up = (27.6, 32.8, 2.7, 3.9); lawn = mat('Lawn', (.08, .1, .03), 1, scan='sparse_grass', size=2.4, dull=.7, tint=(.7, .8, .55)); r = random.Random(3)
    with part(f'{H_}_body'):
        # ---- the hall
        box(X0, X1, Y0 - .1, Y1, -.4, .02, GFLOOR, 0); box(X0 - .3, X1 + .3, Y1 + .02, Y1 + .3, 0, H + 1.1, FRONT, 0); box(X0 - .3, X0 - .02, Y0, Y1, 0, H + 1.1, FRONT, 0); [box(X1 + .02, X1 + .5, *q, FRONT, 0) for q in ((Y0 - 3.2, -2.4, 0, H + 1.6), (-.4, Y1 + .3, 0, H + 1.6), (-2.4, -.4, 2.5, H + 1.6))]; box(X0 - 1.2, X1 + .1, Y0 - 3., Y1 + .8, H + .7, H + 1.15, white, .015); box(X0 - 1.1, X1, Y0 - 2.9, Y1, H + .67, H + .7, ceilwood(), 0); box(X0, X1, Y0, Y1, H + .6, H + .66, dark, 0)
        for i in range(9): x = X0 + .25 + i * w; box(x - .16, x + .16, Y0 - .1, Y0 + .25, 0, H + .66, bk, .01); box(x - .1, x + .1, Y0, Y1, H - .02, H + .04, bk, .004); box(x - .1, x + .1, Y0, Y1, H + .4, H + .46, bk, .004); [pipe([(x, Y0 + k * 2.25, H + (.02 if k % 2 else .42)), (x, Y0 + (k + 1) * 2.25, H + (.42 if k % 2 else .02))], .035, bk) for k in range(8)]
        box(X0, X1, Y0 - .05, Y0 + .05, H, H + .62, bk, 0); [downlight(X0 + 3.2 + i * w, Y0 - 1.6, H + .67, 50, 75) for i in range(8)]
        D = 18.9; box(D - 1.6, D + 1.6, .6, 7.6, .021, .04, mat('Plate', (.2, .2, .21), .4, 1., bump=.1, bumpsize=40), .004); [pipe([(D - 1.3, y, .02), (D + 1.3, y, .02)], .2, steel, 24) for y in (2.75, 3.2, 5.5, 5.95)]; [box(D + s * 1.75 - .05, D + s * 1.75 + .05, .6, 7.6, .02, .1, mat('Yellow', (.75, .45, .02), .5), .01) for s in (-1, 1)]; box(21.2, 21.9, 1.6, 3.4, 0, 1.25, dark, .03); box(21.3, 21.36, 1.8, 3.2, 1.3, 2.0, mat('ScreenOn', (.01, .03, .05), .2, glow=(.1, .5, .9), power=1.5), .01)
        # ---- the house beside it
        plate(a, b, c, d, -.3, F, FLOOR, ()); box(X1, a, -2.4, -.4, 0, F, FLOOR, 0); box(b, b + 1.3, c - 1.7, d, -.1, F, deck, 0); box(a, b, c - 1.7, c, -.1, F, deck, 0); plate(a - .2, b + 1.4, c - 1.8, d + .4, 3.5, U - .02, white, [up], .0); plate(a, b + 1.3, c - 1.7, d, Z + .03, 3.5, ceilwood(), [up, (a, b, c, d)], 0); glazed(a, b, c, 'x', F, Z, [(29.2, 31.6)]); glazed(c, d, b, 'y', F, Z, [(-4.2, -1.8)]); box(a, b, d - .28, d, 0, 3.5, FRONT, 0); box(a, b, d - .3, d - .28, F, Z, WALLS, 0); [box(a - .0, a + .02, *q, WALLS, 0) for q in ((c, -2.4, F, Z), (-.4, d - .3, F, Z), (-2.4, -.4, 2.5, Z))]
        stairs(p); rails(p); sofa_(30.5, -4.45, F, 4, 0); prop('modern_coffee_table_02', 30.5, -6, F + .012, 0); kitchen(33.2, 38.6, 5.68, F, 2.6); island(33.6, 37.4, 2.2, 3.2, F, (34.2, 35.4, 36.6)); [pendant(q, 2.7, F + 1.75, Z) for q in (34.3, 35.5, 36.7)]; [downlight(24.2 + i * 3, y, Z, 80, 80) for i in range(5) for y in (-8, -3.6, .6)]; r_lamp((a + b) / 2, -3, Z - .06, 14, 11, 420, (1, .8, .58)); [downlight(x, d - .85, Z, 55, 62, (0, .22, -1)) for x in (23.6, 25.6, 28.6, 31.4)]; [downlight(a + .6, y, Z, 55, 62, (-.22, 0, -1)) for y in (-8.6, -6.2, -3.8, 1.6)]; [downlight(24 + 3.2 * i, c - .9, Z + .03, 22) for i in range(5)]
        # upstairs
        plate(A_, B_, C_, D_, U - .02, U, FLOOR, [up], 0); [box(*q, U, 7.2, FRONT, 0) for q in ((A_ - .1, A_, C_, D_ + .1), (B_, B_ + .1, C_, D_ + .1), (A_, B_, D_, D_ + .1))]; [box(*q, U, 7.0, WALLS, 0) for q in ((A_, A_ + .02, C_, D_), (B_ - .02, B_, C_, D_), (A_, B_, D_ - .02, D_))]; box(A_ - .3, B_ + .5, C_ - .9, D_ + .3, 7.2, 7.55, white, .01); glazed(A_, B_, C_ - .05, 'x', U, 7.0)
        with moved(T(64.2, -10.46, 0, 180)): bed(31, 33.2, -5.6, U)
        [(box(23.72, 24.3, y + .003, y + .797, U + .04, U + 2.6, WOOD, .003), box(24.3, 24.315, y + .74, y + .755, U + .9, U + 1.7, brass, .002)) for y in np.arange(-7, -3.1, .8)]; r_lamp(29.6, -2, 6.9, 9, 7, 300, (1, .8, .58)); [downlight(25 + 3.1 * i, y, 7.0, 60, 75) for i in range(4) for y in (-5.6, -.6)]; suite(U, 7.0, [('x', D_ - .02, A_ + .03, B_ - .03, 1), ('y', B_ - .02, -4.1, .9, 1)], (26.25, -.35), (31.2, -4.52), (B_ - .02, -2.92))
        [box(q, q + .06, up[2], up[3], 3.45, U, white, 0) for q in (up[0] - .06, up[1])]; [box(up[0], up[1], q, q + .06, 3.45, U, white, 0) for q in (up[2] - .06, up[3])]
        # ---- the yard: a long bed with olive trees, the way in between lawns, walls of stone, lamps
        ground(p); [box(*q, FRONT, .01) for q in ((-34, -33.6, -34, 9, -2, 1.6), (-34, 38, -34, -33.6, -2, 1.1), (45, 45.4, -34, 22, -2, 1.6))]; box(2, 21, -27, -23, .1, .45, white, .02); box(2.08, 20.92, -26.92, -23.08, 0, .1, dark, 0); [box(*q, .085, .1, warm, 0) for q in ((2.03, 20.97, -23.07, -23.03), (2.03, 2.07, -26.97, -23.03))]; box(2.2, 20.8, -26.8, -23.2, .44, .46, S.SOIL(), 0); [prop('grass_medium_0%d' % r.choice((1, 2)), 2.3 + 18.4 * r.random(), -26.7 + 3.4 * r.random(), .43, 360 * r.random(), .6 + .5 * r.random(), r.randrange(17)) for q in range(420)]
        for i, (x, y, k_) in enumerate(((5.6, -25.2, 1.0), (11.6, -24.8, 1.15), (17.6, -25.3, 1.05), (-31, -31, 1.4), (-31.4, -20, 1.5), (-31, -9, 1.3), (42.5, -10, 1.4), (42.6, 2, 1.5), (43, 12, 1.4))): prop('island_tree_0%d' % (2 - i % 2), x, y, .42 if i < 3 else -.03, 60 + 95 * i, k_); [r_spot(x + e, y + f, .55 if i < 3 else .12, 80, (-e, -f, 2.2), 80, (1, .8, .56)) for e, f in ((-1.3, .9), (.9, 1.1))]
        for i in range(8): x = -30 + 9 * i; box(x - .05, x + .05, -33.4, -33.3, 0, .75, bk, .01); box(x - .052, x + .052, -33.402, -33.298, .6, .68, warm, 0); r_lamp(x, -33.2, .59, .3, .3, 12, LAMPS['warm'])
        for x in (37.4, 45.2): box(x - .6, x + .6, -45, -44, 0, 2.4, FRONT, .01); box(x - .62, x + .62, -45.02, -45, 1.9, 1.94, warm, 0); r_lamp(x, -45.3, 2.2, .3, .3, 30, LAMPS['warm'], (0, -1, -.8))
        box(22.5, 39, 6.3, 7.3, -.1, .03, deck, 0); [prop('island_tree_01', x, y, -.03, 80 * i, 1.2) for i, (x, y) in enumerate(((41, 18), (21, 13)))]
    garage_walls(H_, [((X0, Y1), (X0, Y0 + .3)), ((X1, Y1), (X0, Y1)), ((X1, Y0 + .3), (X1, -2.4)), ((X1, -.4), (X1, Y1))], H - .1, .02)
    garage_lights(H_, (X0 + .2, X1 - .2, Y0 + .4, Y1 - .2), .02, H - .1, [(q[0], q[1], True) for q in p.spots if not q[4]], [(q[0], q[1]) for q in p.spots if q[4]]); garage_door(H_, w / 2 - .16, H); slider(f'{H_}_slider12', 1.2, Z - F); slider(f'{H_}_slider10', 1.0, 2.5 - F)
    ceilings(H_, [(a, b, c, d - .3, Z, [up]), (A_, B_, C_, D_, 7.0, ())]); curtains(H_, [(((a + .1, c + .1), (b - .1, c + .1)), F, Z, [(6.6, 9.0)], 1), (((b - .1, c + .1), (b - .1, d - .4)), F, Z, [(5.7, 8.1)], 1), (((A_ + .1, C_ + .1), (B_ - .1, C_ + .1)), U, 7.0, (), 1)]); place(H_, p); seats(H_, [(27.1, -6, F + .012, 60), (34.2, -6.4, F + .012, -60)], (27.5, 33.5, -7.6, -3.6, F)); seats(H_, [(25.3, -.35, U, 28), (27.2, -.35, U, -28)], (29.5, 34.7, -7.15, -3.45, U)); THINGS[H_] += [('art', c, f'art_{c}', T(25.7, D_ - .02, U)) for c in PARTS['art'] if c != 'none']; return p
HOUSES = dict(glass=glass_house, tower=tower_house, estate=estate_house)
