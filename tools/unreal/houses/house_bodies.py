"""The three houses themselves, room by room, after plan.py: what is always there goes into <house>_body, what depends on a choice into <house>_<part>_<choice>. THINGS says what else stands where."""
from house_parts import *
THINGS = {}  # house: [(part, choice or None, model, where)], more than one line of a part for things that stand there several times
def place(house, p, wide=False):
    """What one chooses, where the plan has a place for it."""
    L_ = THINGS.setdefault(house, []); at = lambda k: T(*[p.anchor[k][i] for i in (0, 1, 2, 3)])
    for k in ('fire', 'art', 'bench', 'lounge', 'garden'):
        if k in p.anchor: L_ += [(k, c, f'{k}_{c}', at(k)) for c in PARTS[k] if c != 'none']
    L_ += [('feature', c, f"feature{'wide' * wide}_{c}", at('feature')) for c in PARTS['feature'] if 'feature' in p.anchor] + [('sign', 'route', 'sign_route', at('sign')), ('sign', 'name', 'letters_steel', at('sign')), ('sign', 'neon', 'letters_neon', at('sign'))]; L_.append(('bench', 'engine', 'engine', at('bench') @ T(p.anchor['bench'][4], -1.75, 0, 0)))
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

# ---- the custom car shop
RAINBOW = ((.55, .01, .01), (.8, .16, .01), (.85, .5, .02), (.25, .42, .03), (.01, .25, .12), (.01, .3, .38), (.01, .09, .45), (.07, .02, .3), (.4, .02, .22), (.75, .74, .7), (.3, .31, .32), (.02, .02, .022), (.33, .2, .09), (.5, .53, .55))
rubber = lambda: mat('Rubber', (.016, .016, .017), .75)
def tires(x0, x1, y, z, rows, r_=.34):
    """Tires side by side on a rack of steel tube, their tread towards -y."""
    prof = [(-.125, .70), (-.13, .86), (-.118, .96), (-.095, 1.), (.095, 1.), (.118, .96), (.13, .86), (.125, .70)]; n = 40; V, F = [], []
    for k in range(rows):
        h = z + .12 + r_ + k * .86; [pipe([(x0, y + e * .2, h - r_ * .82), (x1, y + e * .2, h - r_ * .82)], .02, dark, 8) for e in (-1, 1)]
        for i in range(int((x1 - x0) / .285)):
            x = x0 + .16 + i * .285; j = len(V); V += [(x + a, y + r_ * b * math.cos(q), h + r_ * b * math.sin(q)) for a, b in prof for q in np.linspace(0, 6.2832, n, endpoint=False)]; F += [(j + u * n + v, j + (u + 1) * n + v, j + (u + 1) * n + (v + 1) % n, j + u * n + (v + 1) % n) for u in range(len(prof) - 1) for v in range(n)]
    mesh('tires', V, F, rubber(), True); V, F = [], []
    for k in range(rows):  # the grooves of the tread: thin dark rings just off it
        h = z + .12 + r_ + k * .86
        for i in range(int((x1 - x0) / .285)):
            for g in (-.055, 0, .055): x = x0 + .16 + i * .285 + g; j = len(V); V += [(x + a, y + (r_ + .0008) * math.cos(q), h + (r_ + .0008) * math.sin(q)) for a in (-.006, .006) for q in np.linspace(0, 6.2832, n, endpoint=False)]; F += [(j + v, j + n + v, j + n + (v + 1) % n, j + (v + 1) % n) for v in range(n)]
    mesh('grooves', V, F, mat('PegHole', (.004, .004, .004), .9)); [box(x - .03, x + .03, y + e * .22 - .02, y + e * .22 + .02, z, z + .1 + rows * .86, dark, .004) for x in (x0 - .03, x1 + .03) for e in (-1, 1)]
def shelf(x0, x1, y, z, levels, seed=1, deep=.6):
    """Steel shelves with boxes of parts, the back at y."""
    r = random.Random(seed); [box(x - .02, x + .02, y - deep + .0 + e * (deep - .04), y - deep + .04 + e * (deep - .04), z, z + levels * .56 + .1, mat('RackBlue', (.015, .05, .16), .4), .003) for x in (x0, x1) for e in (0, 1)]; kraft = [mat(f'Carton{k}', c, .9) for k, c in enumerate(((.42, .29, .17), (.36, .25, .15), (.5, .48, .45), (.03, .03, .035), (.4, .02, .02)))]
    for k in range(levels):
        h = z + .12 + k * .56; box(x0, x1, y - deep, y, h - .04, h, mat('Shelf', (.45, .45, .46), .4, .8), .002); x = x0 + .05
        while x < x1 - .25:
            w, d, e = .2 + .32 * r.random(), .3 + .2 * r.random(), .14 + .28 * r.random(); w = min(w, x1 - .04 - x); q = r.choice((0, 0, 1, 1, 2, 3, 4)); box(x, x + w, y - .05 - d, y - .05, h, h + e, kraft[q], .004); box(x + w * .44, x + w * .56, y - .051 - d, y - .05 - d + .002, h, h + e, mat('Tape', (.5, .4, .28), .3), 0) if q < 2 else None; box(x + w * .1, x + w * .1 + .09, y - .0515 - d, y - .05 - d, h + e * .5, h + e * .5 + .05, white, 0); x += w + .02 + .08 * r.random()
def rolls(x0, x1, y, z, rows):
    """Rolls of wrapping film on pegs, one color beside the other, their ends towards -y."""
    n = int((x1 - x0) / .17); box(x0 - .05, x1 + .05, y - .03, y, z, z + rows * .24 + .1, dark, .004)
    for k in range(rows):
        for i in range(n):
            c = RAINBOW[(i * 1 + k * 5) % len(RAINBOW)]; x, h = x0 + .085 + i * .17, z + .16 + k * .24; f = mat(f'Film{RAINBOW.index(c)}', c, .22, .25 if k % 2 else 0, coat=1.)
            for a, b_, r_, m in ((.03, .52, .062, f), (.025, .525, .038, mat('Carton0'))): o = disc(0, 0, 0, r_, b_ - a, m, 24); o.matrix_world = Matrix.Translation((x, y - a, h)) @ Matrix.Rotation(R(90), 4, 'X')
def cans(x0, x1, y, z, levels):
    """The paint mixer's shelf: tins with a stripe of their color, lit from behind the boards."""
    for k in range(levels):
        h = z + k * .34; box(x0, x1, y - .22, y, h - .025, h, steel, .003); box(x0, x1, y - .225, y - .22, h - .02, h - .01, led, 0)
        for i in range(int((x1 - x0) / .15)): x = x0 + .08 + i * .15; r_ = .058; disc(x, y - .11, h, r_, .16, mat('Tin', (.6, .6, .6), .3, 1.), 24); disc(x, y - .11, h + .03, r_ + .001, .09, mat(f'Film{(i * 3 + k * 5) % len(RAINBOW)}', RAINBOW[(i * 3 + k * 5) % len(RAINBOW)], .22, 0, coat=1.), 24)
def swatches(x0, x1, y, z, nx, nz):
    """What a customer picks a color from: little hoods of every paint, in rows."""
    w, h = (x1 - x0) / nx, .3
    for i in range(nx):
        for k in range(nz):
            q = (i + k * 4) % len(RAINBOW); c = RAINBOW[q]; m = mat(f'Film{q}', c, .22, 0 if k % 2 else .25, coat=1.); a, b = x0 + i * w + .02, x0 + (i + 1) * w - .02; u = np.linspace(0, 1, 9); V = [(a + (b - a) * s, y - .02 - .05 * math.sin(math.pi * s), z + k * h + v) for v in (.02, h - .02) for s in u]; mesh('chip', V, [(j, j + 1, 10 + j, 9 + j) for j in range(8)], m, True); box(a, b, y - .02, y, z + k * h + .02, z + k * h + h - .02, bk, 0)
def dyno(x, y, z):
    """Rollers in the floor, a plate round them, straps, the desk with the curve on its screen and the big fan that cools the car."""
    plate_ = mat('Plate', (.2, .2, .21), .4, 1., bump=.1, bumpsize=40); box(x - 1.45, x + 1.45, y - 2.6, y + 2.6, z + .001, z + .02, plate_, .004); roll = mat('Knurl', (.35, .35, .36), .35, 1., bump=.4, bumpsize=300)
    for e in (-1.38, 1.38): [(box(x + s * .8 - .38, x + s * .8 + .38, y + e - .34, y + e + .34, z + .02, z + .024, bk, 0), [pipe([(x + s * .8 - .36, y + e + q, z + .0), (x + s * .8 + .36, y + e + q, z + .0)], .075, roll, 24) for q in (-.17, .17)]) for s in (-1, 1)]
    [box(x + s * 1.45 - .03, x + s * 1.45 + .03, y - 2.6, y + 2.6, z + .02, z + .024, mat('Yellow', (.75, .45, .02), .5), 0) for s in (-1, 1)]
    a, b, c, d = x + 1.65, x + 2.5, y - 3., y - 2.45; box(a, b, c, d, z + .1, z + .95, dark, .02); box(a - .02, b + .02, c - .02, d + .04, z + .95, z + .98, steel, .004); pipe([(a + .42, d - .1, z + .98), (a + .42, d - .1, z + 1.12)], .02, bk); A = (a + .04, z + 1.1, b - .04, z + 1.52, 1); m = S.image('DynoScreen', dyno_screen, .2, 2.6, A); mesh('scr', [(A[0], d - .14, A[1]), (A[2], d - .14, A[1]), (A[2], d - .14, A[3]), (A[0], d - .14, A[3])], [(0, 1, 2, 3)], m); box(A[0] - .015, A[2] + .015, d - .135, d - .1, A[1] - .015, A[3] + .015, bk, .006); r_lamp((a + b) / 2, d - .2, z + 1.3, .6, .4, 4, (.5, .8, 1), (0, -1, -.2))
    f = (x - 1.0, y + 3.3); g = f[1]; [pipe([(x + .0 + .62 * math.cos(t), g + e, z + .85 + .62 * math.sin(t)) for t in np.linspace(0, 6.283, 48)[:-1]], .02, mat('ToolRed', (.42, .012, .01), .25, coat=.8), 10, True) for e in (-.18, .18)]; [pipe([(x + k * math.cos(t), g - .18, z + .85 + k * math.sin(t)) for t in np.linspace(0, 6.283, 40)[:-1]], .004, steel, 6, True) for k in (.1, .2, .3, .4, .5)]; disc_ = disc(0, 0, 0, .12, .2, bk, 24); disc_.matrix_world = Matrix.Translation((x, g + .1, z + .85)) @ Matrix.Rotation(R(90), 4, 'X')
    for k in range(6): q = R(60 * k); p_ = [(x + r_ * math.cos(q + s), g + e, z + .85 + r_ * math.sin(q + s)) for r_, s, e in ((.1, -.3, -.06), (.58, -.1, -.08), (.58, .35, .06), (.1, .4, .06))]; mesh('blade', p_ + p_[::-1], [(0, 1, 2, 3), (4, 5, 6, 7)], dark)
    [box(x + s * .5 - .03, x + s * .5 + .03, g - .25, g + .25, z, z + .32, bk, .004) for s in (-1, 1)]
def dyno_screen():
    from PIL import Image, ImageDraw
    w, h = 760, 420; i = Image.new('RGB', (w, h), (6, 9, 14)); d = ImageDraw.Draw(i); [d.line([60, y, w - 30, y], fill=(28, 36, 46)) for y in range(40, 380, 48)]; [d.line([x, 30, x, 376], fill=(28, 36, 46)) for x in range(60, w - 20, 80)]; P = [(60 + 670 * t, 370 - 300 * (t ** .8 * (1.18 - .28 * t ** 3))) for t in np.linspace(0, .98, 60)]; Q = [(60 + 670 * t, 370 - 235 * (1 - math.exp(-6 * t)) * (1 - .42 * max(0, t - .55) ** 1.4 * 2)) for t in np.linspace(.0, .98, 60)]; d.line(P, fill=(255, 70, 50), width=5); d.line(Q, fill=(70, 170, 255), width=5); return i
def honeycomb(x0, x1, y0, y1, z, r_=.62):
    """Hexagons of light side by side under a ceiling, as in the halls where cars are polished: each edge one thin tube."""
    tube = mat('Tube', (0, 0, 0), glow=(1, .97, .94), power=11); seen = set(); w = r_ * math.sqrt(3)
    for j in range(int((y1 - y0) / (r_ * 1.5)) + 1):
        for i in range(int((x1 - x0) / w) + 1):
            x, y = x0 + w * (i + .5 * (j % 2)), y0 + j * r_ * 1.5
            if x > x1 + .01 or y > y1 + .01: continue
            c = [(round(x + r_ * math.sin(R(60 * k)), 3), round(y + r_ * math.cos(R(60 * k)), 3)) for k in range(7)]
            for a, b in zip(c[:-1], c[1:]):
                k = tuple(sorted(((round(a[0], 1), round(a[1], 1)), (round(b[0], 1), round(b[1], 1)))))
                if k not in seen: seen.add(k); pipe([(*a, z), (*b, z)], .016, tube, 6); pipe([(*a, z + .022), (*b, z + .022)], .024, bk, 6)
def numeral(x, y, z, n, h, m):
    """A bay's number on the floor, as if sprayed through a stencil, to be read from -y."""
    w, b = h * .5, h * .15; on = {1: 'bc', 2: 'abged', 3: 'abgcd', 4: 'fgbc', 5: 'afgcd', 0: 'abcdef'}; at = dict(a=(0, w, h - b, h), g=(0, w, (h - b) / 2, (h + b) / 2), d=(0, w, 0, b), b=(w - b, w, h / 2 + .02, h), c=(w - b, w, 0, h / 2 - .02), f=(0, b, h / 2 + .02, h), e=(0, b, 0, h / 2 - .02))
    for i, q in enumerate((n // 10, n % 10)): [box(x + i * w * 1.3 + at[k][0], x + i * w * 1.3 + at[k][1], y + at[k][2], y + at[k][3], z, z + .0025 + .0002 * j, m, 0) for j, k in enumerate(on[q])]
def cabinets(x0, x1, y, z, body):
    """A row of low tool cabinets with a top of oak, their drawers towards +y."""
    n = round((x1 - x0) / .95); w = (x1 - x0) / n; box(x0, x1, y + .03, y + .62, z + .0, z + .1, bk, 0)
    for i in range(n):
        a = x0 + i * w; box(a + .004, a + w - .004, y, y + .66, z + .1, z + .88, body, .008); k = (5, 3, 2)[i % 3]; h = .74 / k
        [(box(a + .03, a + w - .03, y + .655, y + .675, z + .12 + j * h, z + .105 + (j + 1) * h, body, .005), box(a + .14, a + w - .14, y + .68, y + .7, z + .08 + (j + 1) * h, z + .094 + (j + 1) * h, steel, .003)) for j in range(k)]
    box(x0 - .01, x1 + .01, y - .01, y + .7, z + .88, z + .925, WOOD, .005)
def planter(x0, x1, y0, y1, z0, z1):
    for q in ((x0, x1, y0, y0 + .08), (x0, x1, y1 - .08, y1), (x0, x0 + .08, y0, y1), (x1 - .08, x1, y0, y1)): box(*q, z0, z1, conc, .012)
    box(x0 + .08, x1 - .08, y0 + .08, y1 - .08, z0, z1 - .05, S.SOIL(), 0); box(x0 + .03, x1 - .03, y0 - .012, y0 - .002, z0 + .04, z0 + .055, warm, 0); box(x0 + .03, x1 - .03, y1 + .002, y1 + .012, z0 + .04, z0 + .055, warm, 0)
def shop_house():
    H_ = 'shop'; p = plan.shop(); X0, X1, Y0, M_, Y1, H, W, U, z = -20, 18, -13, -1.5, 16, 5.0, 6.2, 3.2, .02; r = random.Random(7); paving = mat('Paving', (.3, .3, .29), .6, scan='concrete_tiles_02', size=2.4, dull=.5, tint=(.62, .62, .63)); line = mat('LineWhite', (.72, .72, .7), .7); black_ = mat('BlackSteel', (.018, .018, .02), .35, .6); yellow = mat('Yellow', (.75, .45, .02), .5); tube = mat('Tube', (0, 0, 0), glow=(1, .97, .94), power=11); day = LAMPS['day']
    with part(f'{H_}_body'):
        # ---- shell: a dark box of glass in front, the taller workshop behind it
        box(X0, X1 + .3, Y0 - .1, Y1, -.4, z, GFLOOR, 0); box(X0 - .3, X1 + .3, Y1 + .02, Y1 + .3, 0, 7.3, FRONT, 0); box(X0 - .3, X0 - .02, M_ - .3, Y1 + .02, 0, 7.3, FRONT, 0); box(X0 - .3, X0 - .02, Y0 - .1, M_ - .3, 0, 5.9, FRONT, 0); [box(X1 + .02, X1 + .3, a, b, c, d, FRONT, 0) for a, b, c, d in ((Y0 - .1, M_ - .3, 0, 5.9), (M_ - .3, .4, 0, 7.3), (5.8, Y1 + .02, 0, 7.3), (.4, 5.8, 4, 7.3))]
        box(X0 - .3, X1 + .3, M_ - .3, M_, H + .7, 7.3, FRONT, 0); box(X0 - .35, X1 + .35, M_ - .35, Y1 + .35, 7.3, 7.36, black_, .01); box(X0, X1, M_, Y1, W + .6, W + .7, dark, 0); box(X0 - .1, X1 + .1, Y0, M_ - .3, H + .55, H + .62, dark, 0)
        [box(x, x + .03, M_ - .34, M_ - .3, H + .7, 7.3, black_, 0) for x in np.arange(X0 - .3, X1 + .3, .4)]; [(box(X1 + .3, X1 + .34, y, y + .03, 4.02 if .4 < y < 5.8 else .1, 7.3, black_, 0), box(X0 - .34, X0 - .3, y, y + .03, .1, 7.3, black_, 0)) for y in np.arange(M_, Y1, .4)]  # standing seams
        # the canopy: black steel, wood below it, a line of light along its edge
        box(X0 - .6, X1 + .6, Y0 - 2.6, Y0 + .1, H + .12, H + .78, black_, .015); box(X0 - .5, X1 + .5, Y0 - 2.5, Y0 - .02, H + .09, H + .12, ceilwood(), 0); box(X0 - .6, X1 + .6, Y0 - 2.625, Y0 - 2.6, H + .14, H + .17, led, 0); [box(X0 - .6 if e < 0 else X1 + .6, X0 - .625 if e < 0 else X1 + .625, Y0 - 2.6, Y0 + .1, H + .14, H + .17, led, 0) for e in (-1, 1)]; [downlight(X0 + 2.2 + i * 4.2, Y0 - 1.3, H + .09, 55, 78) for i in range(9)]; [box(x - .12, x + .12, Y0 - 2.4, Y0 - 2.16, 0, H + .1, black_, .01) for x in (X0 - .35, X1 + .35)]
        glazed(X0, X1, Y0, 'x', z, H, [(-11.2, -8.8), (11.9, 17.3)], 2.9); windows((-11.2, Y0), (-8.8, Y0), 3.0, H, 1, bk, PANE, .05, .1); windows((11.9, Y0), (17.3, Y0), 4.06, H, 2, bk, PANE, .05, .1); box(X0, X1, Y0 - .08, Y0 + .08, H, H + .1, bk, 0); [box(x - .09, x + .09, Y0 - .1, Y0 + .14, 0, 4.1, bk, .006) for x in (11.81, 17.39)]; [box(x - .06, x + .06, Y0 - .09, Y0 + .09, 0, 3.0, bk, .006) for x in (-11.26, -8.74)]
        # the wall of glass to the workshop
        glazed(X0 + 8, X1, M_, 'x', z, H, [(-11, -9), (2.9, 8.3)], 2.25); windows((-11, M_), (-9, M_), 2.6, H, 1, bk, PANE, .05, .1); windows((2.9, M_), (8.3, M_), 4.06, H, 2, bk, PANE, .05, .1); [box(x - .08, x + .08, M_ - .14, M_ + .1, 0, 4.1, bk, .006) for x in (2.82, 8.38)]; box(X0, X1, M_ - .1, M_ + .1, H, W + .6, dark, 0); [box(.3 + .04, .3 + .08, 0, 1, 0, 1, bk, 0) for _ in ()]
        [box(X1 + .0, X1 + .34, *q, black_, .008) for q in ((.26, .4, 0, 4.12), (5.8, 5.94, 0, 4.12), (.26, 5.94, 4.0, 4.14))]; box(X1 + .3, X1 + 1.5, .1, 6.1, 4.25, 4.35, black_, .01); box(X1 + 1.5, X1 + 1.52, .1, 6.1, 4.27, 4.3, led, 0); [downlight(X1 + .9, y, 4.25, 45, 80) for y in (1.6, 4.6)]
        # ---- the showroom: counter, the wall with the name, colors and wheels
        box(X0, -12, M_ - .34, M_ - .06, 0, H, WALLS, 0); box(-12.02, -11.98, M_ - .36, M_ - .04, 0, H, bk, 0); box(X0 + .1, -12.1, M_ - .37, M_ - .35, 3.62, 3.65, warm, 0); r_lamp(-16, M_ - .5, 3.6, 7.4, .06, 90, LAMPS['warm'], (0, .25, -1)); box(X0, X0 + .02, Y0, M_ - .35, 0, H, WALLS, 0)
        box(-18, -13.6, -4.72, -3.95, .1, 1.02, WOOD, .004); box(-18.06, -13.54, -4.86, -3.9, 1.02, 1.07, COUNTER, .004); box(-18.06, -18, -4.86, -3.9, z, 1.02, COUNTER, .004); box(-17.9, -13.7, -4.74, -4.72, .1, .115, warm, 0); [(box(x - .26, x + .26, -4.28, -4.26, 1.2, 1.53, bk, .006), pipe([(x, -4.25, 1.07), (x, -4.25, 1.25)], .014, steel), box(x - .245, x + .245, -4.262, -4.258, 1.215, 1.515, mat('ScreenOn', (.01, .03, .05), .2, glow=(.1, .5, .9), power=1.5), 0)) for x in (-16.8, -14.9)]; prop('ceramic_vase_03', -17.6, -4.4, 1.07, 30, .8); [pendant(x, -4.38, 2.35, H) for x in (-17, -15.8, -14.6)]
        with moved(T(X1 - .02, -7.8, z, -90)):  # seen from the room: the wall lies along x, the room towards -y
            box(-4.6, 4.9, -.03, 0, 0, H, dark, 0); box(-4.5, 4.8, -.06, -.03, 3.3, 3.33, led, 0); r_lamp(.1, -.35, 3.5, 8.6, .08, 150, day, (0, .35, -1)); [(S.wheel(-3.7 + i * .95, -.2, .75 + j * .86, .36, (steel, mat('Bronze', (.25, .15, .08), .3, 1.), mat('GlossBlack', (.007, .007, .008), .05, coat=1.), mat('Gold', (.75, .5, .16), .25, 1.))[(i + j * 3) % 4])) for i in range(4) for j in range(3)]; [box(-4.2, .2, -.08, -.03, .34 + j * .86, .36 + j * .86, led, 0) for j in range(3)]
            swatches(.75, 4.3, -.04, .9, 10, 7); box(.7, 4.35, -.26, -.03, .78, .84, WOOD, .004)
        [downlight(x, y, H, 42, 62) for x in (-18.4, -14.6, -11, -6.2, 2., 6.4, 11.6, 16.2) for y in (-11.9, -4.4)]
        # ---- the workshop: roof of steel, windows in it, lines on the floor
        for x in np.arange(X0 + 1.9, X1, 3.8): box(x - .09, x + .09, M_, Y1, W - .02, W + .02, black_, .003); box(x - .09, x + .09, M_, Y1, W + .44, W + .48, black_, .003); [pipe([(x, M_ + k * 2.1, W + (.02 if k % 2 else .44)), (x, min(Y1, M_ + (k + 1) * 2.1), W + (.44 if k % 2 else .02))], .03, black_, 8) for k in range(9)]
        for x in (-13.3, -5.7, 1.9, 9.5): box(x + .3, x + 3.5, 2., 11., W + .585, W + .6, mat('SkyPane', (.5, .6, .7), .15, glow=(.55, .7, .9), power=.9), 0); box(x + .2, x + 3.6, 1.9, 11.1, 7.36, 7.6, black_, .01); box(x + .3, x + 3.5, 2., 11., 7.6, 7.62, glass('Pane'), 0); [box(x + 1.1 + .8 * k, x + 1.14 + .8 * k, 2, 11, W + .56, W + .585, black_, 0) for k in range(3)]
        [pipe([(X0 + .3, y, W - .28), (X1 - .3, y, W - .28)], r_, m, 20) for y, r_, m in ((Y1 - .7, .2, mat('Duct', (.5, .5, .5), .35, 1., bump=.1, bumpsize=30)), (Y1 - 1.15, .03, mat('PipeRed', (.45, .02, .015), .4)), (M_ + .6, .03, mat('PipeBlue', (.02, .1, .35), .4)))]
        [box(*q, z, z + .003, yellow, 0) for q in ((-8.2, X1 - .2, 8.06, 8.12), (-8.25, -8.17, 8.06, Y1 - .3), (-3.84, -3.76, 8.06, Y1 - .3), (.42, .5, 8.06, Y1 - .3), (11.2, 11.28, 8.06, Y1 - .3), (X1 - 3.4, X1 - .1, .3, .36), (X1 - 3.4, X1 - .1, 5.84, 5.9))]
        box(X0, X1, M_ + .02, Y1, z, z + .004, mat('ShopFloor', (.30, .31, .32), .2, mix=(.14, .3), coat=.7), 0); box(-8.17, X1 - .2, 7.0, 7.06, z + .004, z + .0065, yellow, 0); box(X0 + .02, X1, -1.4, .2, z + .004, z + .006, mat('ShopFloorDark', (.035, .036, .04), .22, coat=.7), 0)
        for k, x in enumerate((-6., -1.6, 2.95, 8.4, 14.5)): numeral(x - .42, 7.22 if k != 3 else 7.25, z + .004, k + 1, .62, yellow)
        honeycomb(12.4, 16.9, 8.6, 14.9, W - .5); honeycomb(-7.5, -.3, 8.9, 14.6, W - .5, .72)
        cabinets(-5.4, 1.35, -1.38, z, dark); cabinets(9.5, 16.9, -1.38, z, dark); S.engine(-6.5, -.72, z)
        prop('metal_toolbox', -4.6, -1.05, z + .925, 190); prop('bench_vice_01', .7, -1.0, z + .925, 180); prop('Drill_01', -2.2, -1.05, z + .925, 40); prop('metal_toolbox', 15.8, -1.05, z + .925, 170); [S.wheel(10.5 + i * .82, -1.0, z + .925 + .36, .35, (steel, mat('Bronze', (.25, .15, .08), .3, 1.), mat('GlossBlack', (.007, .007, .008), .05, coat=1.))[i % 3]) for i in range(5)]
        for q, c_ in (((3.72, 4.02), mat('StripeRed', (.5, .012, .01), .4)), ((4.12, 4.9), mat('StripeBlack', (.012, .012, .014), .4)), ((5.0, 5.12), mat('StripeRed'))): box(-8.9, 5.7, Y1 - .034, Y1 - .03, *q, c_, 0)
        dyno(2.95, 11.4, z); [(pipe([(x, 14.9, W - .4), (x, 14.9, 4.2)], .012, bk), pipe([(x + .0, 14.9, 4.2), (x + .1, 14.7, 2.2), (x + .04, 14.75, 1.7)], .016, mat('HoseYellow', (.7, .42, .02), .5), 8), (lambda o: setattr(o, 'matrix_world', Matrix.Translation((x + .09, 14.9, 4.3)) @ Matrix.Rotation(R(90), 4, 'Y')))(disc(0, 0, 0, .2, .18, mat('ToolRed', (.42, .012, .01), .25, coat=.8), 32))) for x in (-3.8, .3)]
        for x in (-8.0, -3.8): prop('metal_tool_chest', x + .05, 15.5, z, 0, 1.0)
        prop('korean_fire_extinguisher_01', 11.25, 15.6, z, 0); prop('korean_fire_extinguisher_01', 17.6, 6.5, z, 90)
        # the paint booth: white inside, its whole ceiling a light, folding doors of glass standing open
        a, b, c, d = 5.9, 10.9, 8.2, Y1; bw = mat('BoothWhite', (.82, .83, .84), .35); pan = mat('Panel', (0, 0, 0), glow=(1, .97, .94), power=4); [box(*q, z, 3.6, bw, .004) for q in ((a - .12, a, c, d), (b, b + .12, c, d), (a, b, d - .14, d - .02))]; box(a - .12, b + .12, c, d, 3.6, 3.9, bw, .01); [box(x - .05, x + .05, c - .04, c + .04, z, 3.66, black_, .004) for x in (a - .07, b + .07)]; box(a - .12, b + .12, c - .04, c + .04, 3.6, 3.92, black_, .004)
        [box(a + .35 + i * 1.12, a + 1.3 + i * 1.12, c + .3 + j * 1.85, c + 1.95 + j * 1.85, 3.585, 3.6, pan, 0) for i in range(4) for j in range(4)]; [r_lamp((a + b) / 2, y, 3.55, 4, 3, 300, (.96, .98, 1)) for y in (c + 1.9, c + 5.5)]; [box(x, x + .03, c + .7 + k * 1.75, c + 1.9 + k * 1.75, 1.0, 2.5, pan, .0) for x in (a + .002, b - .032) for k in range(4)]; box(a + .5, b - .5, d - .17, d - .14, .4, 3.1, mat('Filter', (.55, .56, .5), 1, bump=.5, bumpsize=70), 0); [box(a + .5 + k * 1., a + .53 + k * 1., d - .18, d - .17, .4, 3.1, steel, 0) for k in range(5)]; [box(x, x + .3, c + .4, d - .4, z, z + .012, mat('Grate', (.1, .1, .1), .5, .8, bump=.6, bumpsize=120), 0) for x in (a + .25, b - .55)]
        for x0_, x1_ in ((a - .13, a - .12), (b + .12, b + .13)):  # its outside: joints between the panels, a kick plate, a window in every second panel
            [box(x0_, x1_, y, y + .025, z + .32, 3.6, mat('BoothJoint', (.32, .33, .34), .5), 0) for y in np.arange(c + 1.3, d - .1, 1.3)]; box(x0_ - .01, x1_ + .01, c, d, z, z + .32, black_, 0); box(x0_ - .01, x1_ + .01, c, d, 3.38, 3.46, mat('StripeRed', (.5, .012, .01), .4), 0)
            for k in (1, 3): y = c + 1.3 * k; box(x0_ - .02, x1_ + .02, y + .16, y + 1.16, 1.15, 2.35, black_, .006); box(x0_ - .024, x1_ + .024, y + .22, y + 1.1, 1.21, 2.29, mat('BoothPane', (.6, .64, .66), .08, glow=(.95, .98, 1), power=.9), 0)
        for s, x in ((-1, a), (1, b)): windows((x, c - .1), (x - s * .25, c - 1.25), z, 3.5, 1, black_, glass('Pane'), .04, .05)
        box(a + 1, b - 1, c - .06, c - .04, 3.68, 3.84, mat('BoothSign', (0, 0, 0), glow=(.1, 1, .25), power=3), 0)
        # the bay where a car is finished: arches of light it stands under, for every scratch to show
        for y in (9.3, 10.7, 12.1, 13.5): pipe([(14.5 + 2.15 * s, y, h) for s, h in ((-1, .15), (-1, 2.1), (-.72, 2.55), (.72, 2.55), (1, 2.1), (1, .15))], .022, tube, 8); pipe([(14.5 + 2.2 * s, y, h) for s, h in ((-1, .02), (-1, 2.14), (-.74, 2.61), (.74, 2.61), (1, 2.14), (1, .02))], .03, black_, 8)
        [r_lamp(14.5 + 2. * s, 11.4, 1.3, 4.6, 1.8, 60, (1, .98, .95), (-s, 0, -.1)) for s in (-1, 1)]; shelf(11.3, 13.2, Y1 - .05, z, 3, 5, .5); cans(15.6, 17.8, Y1 - .05, 1., 4)
        # ---- under the balcony: tires, parts, film and paint
        tires(-19.6, -15.6, 15.55, z, 3); shelf(-15.3, -12.6, Y1 - .05, z, 4, 2); rolls(-12.3, -9.9, Y1 - .04, .9, 7); [S.wheel(-12.0 + k * .78, 15.75, .42, .34, (steel, mat('GlossBlack', (.007, .007, .008), .05, coat=1.), mat('Bronze', (.25, .15, .08), .3, 1.))[k]) for k in range(3)]
        with moved(T(X0, 11.9, z, 90)): shelf(-3.2, -.1, -.03, 0, 4, 8); shelf(.1, 3.2, -.03, 0, 4, 9)
        box(-20, -9, 6.5, Y1, U - .24, U - .02, dark, 0); box(-20, -9, 6.5, Y1, U - .02, U, FLOOR, 0); box(-16.2, -14.8, 5.2, 6.5, U - .2, U, FLOOR, 0); box(-20, -9, 6.44, 6.5, U - .3, U + .02, black_, .006); box(-9, -8.94, 6.44, Y1, U - .3, U + .02, black_, .006); box(-20, -9, 6.43, 6.44, U - .2, U - .17, led, 0); [box(x - .1, x + .1, y - .1, y + .1, 0, U - .2, black_, .006) for x, y in ((-9.05, 6.5), (-15, 6.6))]; [box(x - .6, x + .6, 10.9, 11., U - .3, U - .25, tube, 0) for x in (-18, -14.5, -11)]; [r_lamp(x, 11, U - .32, 1.4, 4, 70, day) for x in (-17, -12)]
        stairs(p); rails(p)
        # ---- the office on it
        box(-18.9, -16.7, 11.2, 12.0, U + .73, U + .78, WOOD, .006); [box(x, x + .05, 11.25, 11.95, U, U + .73, bk, .004) for x in (-18.85, -16.8)]; [(box(x - .33, x + .33, 11.72, 11.74, U + .92, U + 1.32, bk, .006), box(x - .315, x + .315, 11.716, 11.722, U + .935, U + 1.305, mat('ScreenOn'), 0), pipe([(x, 11.75, U + .78), (x, 11.75, U + 1.0)], .014, steel)) for x in (-18.15, -17.4)]; box(-18.1, -17.5, 11.35, 11.5, U + .78, U + .795, dark, .004); prop('dining_chair_02', -17.8, 10.9, U, 0)
        sofa_(-11.8, 15.1, U, 3.0, 0); prop('modern_coffee_table_02', -11.7, 12.55, U + .012, 0, .9); box(X0, -9, Y1 - .0, Y1 + .02, U, W, WALLS, 0); box(X0 - .0, X0 + .02, 6.5, Y1, U, W, WALLS, 0); box(X0 + .05, -9.05, Y1 - .05, Y1 - .02, W - .4, W - .37, warm, 0); r_lamp(-14.5, Y1 - .1, W - .42, 10, .06, 60, LAMPS['warm'], (0, .1, -1)); r_lamp(-14.5, 11, W - .1, 8, 7, 130, LAMPS['warm'])
        # ---- outside
        ground(p, paving, (4,)); box(X0 - 3.5, X1 + .3, Y0 - 2.4, Y0 - .1, -.1, .012, mat('Entry', (.3, .3, .3), .5, scan='granite_tile', size=1.2, dull=.3, tint=(.5, .5, .52)), 0)
        [box(x - .05, x + .05, -25.2, -20.4, .004, .009, line, 0) for x in np.arange(-22.2, 15, 2.9)]; [box(x - .95, x + .95, -20.75, -20.6, .0, .11, conc, .02) for x in np.arange(-20.75, 12, 2.9)]
        planter(-13.8, 17.3, -31.6, -28.6, 0, .45); box(-13.79, 17.29, -31.59, -28.61, -.7, .0, conc, 0); [(prop('island_tree_0%d' % (1 + i % 2), x, -30.1, .4, 70 * i, .95 + .2 * (i % 3)), [r_spot(x + e, -30.1 + e * .6, .52, 70, (-e, -.5 * e, 2.4), 80, (1, .8, .56)) for e in (-1.1, 1.1)]) for i, x in enumerate((-10.5, -2.5, 6., 14.))]; [prop('grass_medium_0%d' % r.choice((1, 2)), -13.5 + 30.5 * r.random(), -31.3 + 2.4 * r.random(), .42, 360 * r.random(), .6 + .5 * r.random(), r.randrange(17)) for _ in range(300)]
        for q in ((-26, -25.7, -31, 18.7, -1, 1.8), (28.7, 29, -31, 18.7, -1, 1.8), (-26, 29, 18.7, 19, -1, 1.8)): box(*q, conc, .01)
        for x in (-13.2, 16.7): box(x - .09, x + .09, -27.4, -27.22, -.7, 5.2, black_, .01); box(x - .25, x + .25, -27.56, -27.06, -.7, .05, conc, .01); box(x - .09, x + .09, -27.4, -25.9, 5.15, 5.22, black_, .006); box(x - .06, x + .06, -26.6, -25.95, 5.14, 5.15, led, 0); r_spot(x, -26.2, 5.1, 260, (0, .25, -1), 120, (1, .93, .84))
        [(box(x, x + 1.8, 12.2, 14.4, 7.36, 8.5, mat('ACUnit', (.5, .5, .49), .6), .03), disc(x + .9, 13.3, 8.5, .62, .05, bk, 32), [box(x + .1 + .2 * k, x + .2 + .2 * k, 12.17, 12.2, 7.6, 8.3, bk, 0) for k in range(8)]) for x in (-4, 3)]; pipe([(8.4, 14.5, 7.3), (8.4, 14.5, 9.4)], .32, mat('Duct'), 24)
        # bins in the yard
        for k, c_ in enumerate(((.02, .1, .35), (.03, .16, .05), (.05, .05, .055))): box(23.0 + k * 1.15, 24.0 + k * 1.15, 11.4, 12.1, .08, 1.15, mat(f'Bin{k}', c_, .5), .05); box(22.98 + k * 1.15, 24.02 + k * 1.15, 11.35, 12.12, 1.15, 1.22, mat(f'Bin{k}'), .03)
    G_ = [((X0, Y1), (X0, M_ + .1)), ((X1, Y1), (X0, Y1)), ((X1, M_ + .1), (X1, .26)), ((X1, 5.94), (X1, Y1))]; garage_walls(H_, G_, W - .1, z)
    sp = [(q[0], q[1], True) for q in p.spots if not q[4]]; garage_lights(H_, (X0 + .3, X1 - .3, Y0 + .6, M_ - .6), z, H - .02, [q for q in sp if q[1] < 0], [(q[0], q[1]) for q in p.spots if q[4]]); garage_lights(H_, (-8.6, X1 - .3, M_ + .6, 8.0), z, W - .05, [(x, 3.4, False) for x in (-4.6, 3.4, 11.4)], []); garage_lights(H_, (-8.6, 4.9, 8.2, Y1 - .3), z, W - .05, [q for q in sp if q[1] > 0 and q[0] < 4], [])
    garage_door(H_, 2.7, 4.0); slider(f'{H_}_slider12', 1.2, 2.98); slider(f'{H_}_slider10', 1.0, 2.58); ceilings(H_, [(X0, X1, Y0, M_ - .1, H, ())]); place(H_, p); seats(H_, [(-13.9, 12.2, U, 60)], (-13.2, -10.2, 11.5, 13.5, U))
    THINGS[H_] += [('sign', c, f'letters_{n}', T(-10, Y0 - 2.3, H + .8 - 1.35 * 1.7, 0, 1.7)) for c, n in (('name', 'steel'), ('neon', 'neon'))]; return p
HOUSES = dict(glass=glass_house, tower=tower_house, estate=estate_house, shop=shop_house)
