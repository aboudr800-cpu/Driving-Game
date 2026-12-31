"""Builds what stands at the race park (racepark.json says where) and the dyno that rolls under the player's car: stands, tower, start tree, beams, boards, masts, pits, tire walls. Writes .rmesh files, parts.json and looks.json.
    python tools/unreal/park_parts.py unreal/Import/ParkParts [name ...]        (needs numpy and pillow; nothing to download)
Lengths are metres in Unreal's own way round: X ahead, Y to the right, Z up, 0 on the ground. What is long along the road is long along X and faces Y; tree, markers and gate face -X, where the drivers come from."""
import json, os, sys
OUT = sys.argv[1]; WANT = sys.argv[2:]; sys.argv = [sys.argv[0], '', OUT, *WANT]
from stop_parts import *
X1, Y1, Z1 = V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1)
# name: colour, roughness, metal, wear, light of its own
L = lambda c, rough=.5, metal=0., worn=.35, glow=(0, 0, 0), always=0, picture='': dict(color=c, rough=rough, metal=metal, worn=worn, glow=glow, always=always, picture=picture)
LOOKS = dict(Zinc=L((.46, .47, .48), .42, 1.), Alu=L((.70, .71, .72), .34, 1., .25), White=L((.78, .78, .76), .4), Black=L((.018, .019, .021), .42), Grey=L((.16, .165, .17), .5), Red=L((.52, .018, .014), .38), Blue=L((.02, .06, .22), .38), Orange=L((.80, .16, .015), .38), Yellow=L((.74, .47, .03), .42), Rubber=L((.022, .022, .023), .82, 0., .6), RubberW=L((.62, .61, .58), .7, 0., .7), RubberR=L((.42, .03, .025), .7, 0., .7), Plate=L((.22, .225, .23), .45, .9, .6), Knurl=L((.30, .305, .31), .55, 1., .3), Bright=L((.80, .80, .80), .18, 1., .1), Webbing=L((.85, .22, .02), .75, 0., .4), Sand=L((.44, .36, .25), .95, 0., .5), Mesh=L((.06, .062, .065), .5, .5), Dark=L((.008, .009, .011), .1, 0., 0.), Lamp=L((.9, .9, .88), .3, 0., 0., (9., 9.4, 10.)), Inner=L((.75, .74, .70), .6, 0., .1, (.05, .048, .042)), Screen=L((.01, .012, .016), .15, 0., 0.), Shutter=L((.60, .61, .62), .4, .6), Bulb=L((.02, .02, .02), .2), Net=L((.02, .02, .022), .9), ClothA=L((.86, .20, .02), .78), ClothB=L((.030, .031, .034), .8), Cord=L((.62, .60, .54), .85), Puddle=L((.016, .016, .017), .05, 0., 0.))
BRANDS = ('Halvorsen', 'Nordvik', 'Kestrel', 'Redleaf', 'Mesa', 'Obsidian', 'Pike', 'Park'); FLAGS = ('Orange', 'Black', 'White'); SIGNS = ('Name', 'M150', 'M100', 'M50', 'Pits', 'Gate', 'Bridge', *['Ad' + b for b in BRANDS]); LOOKS |= {'Sign' + s: L((.92, .92, .92), .42, 0., .12, picture='T_Park_' + s) for s in SIGNS} | {'Flag' + f: L((.92, .92, .92), .75, picture='T_Park_Flag' + f) for f in FLAGS}
pipe = lambda k, s, a, b, r, n=12, r1=None: k.log(s, a, b, r, r1, n, 0)
def bar(k, s, a, b, w, h=None, up=(0, 0, 1), worn=.003): k.beam(s, a, b, w, h or w, up, worn, 0)
def face(k, s, mid, out, w, h, up=Z1):
    """A picture w wide and h high, upright, seen from `out`."""
    mid, out, up = V3(*mid), unit(V3(*out)), V3(*up); r = np.cross(out, up); a, b = r * w / 2, up * h / 2; k.add(s, [mid - a - b, mid + a - b, mid + a + b, mid - a + b], [out] * 4, [(0, 1), (1, 1), (1, 0), (0, 0)], [(0, 1, 2), (0, 2, 3)] if np.dot(np.cross(2 * a, 2 * a + 2 * b), out) < 0 else [(0, 2, 1), (0, 3, 2)])
def disc(k, s, prof, way, at, n=40):
    """Turned on a lathe: (radius, height along `way`)."""
    way = unit(V3(*way)); u = unit(np.cross(way, Z1 if abs(way[2]) < .9 else X1)); v = np.cross(way, u); a = np.linspace(0, 2 * np.pi, n + 1); p = np.array(prof, 'f8')
    for (r0, h0), (r1, h1) in zip(p, p[1:]):  # each step with an edge of its own
        d = np.cos(a)[:, None] * u + np.sin(a)[:, None] * v; m = unit(V3(h1 - h0, r0 - r1, 0)); P = np.r_[at + d * r0 + way * h0, at + d * r1 + way * h1]; N = np.tile(d * m[0] + way * m[1], (2, 1)); i = np.arange(n); T = np.r_[np.c_[i, i + 1, i + n + 2], np.c_[i, i + n + 2, i + n + 1]]; f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); T = T[:, ::-1] if (f * N[T[:, 0]]).sum() > 0 else T; k.add(s, P, N, np.c_[np.tile(a * max(r0, r1), 2), np.repeat([h0, h1 + abs(r1 - r0)], n + 1)], T)
def bolts(k, pts, out, r=.011): [disc(k, 'Zinc', [(r, 0), (r, r * .8), (r * .85, r), (0, r)], out, V3(*p), 6) for p in pts]
def rail(k, a, b, high=1.07, each=1.8, slot='Zinc', mid=(.38, .72)):
    a, b = V3(*a), V3(*b); n = max(1, round(np.linalg.norm(b - a) / each)); [pipe(k, slot, a + (b - a) * i / n, a + (b - a) * i / n + Z1 * high, .024, 8) for i in range(n + 1)]; pipe(k, slot, a + Z1 * high, b + Z1 * high, .024, 8); [pipe(k, slot, a + Z1 * high * m, b + Z1 * high * m, .017, 6) for m in mid]

# ---- the dyno: an above-ground one, a unit for each axle and plates between them. The game sets the units under the wheels, turns the drums and pulls the straps tight.
DECK, DRUM, IN, WIDE = .36, .235, .40, 1.42  # top of the deck; the drums' radius, whose top is 12 mm above it; from the middle to where a drum begins; half the deck's width
def tread(k, x0, x1, y0, y1):  # chequer plate, with its small raised bars
    k.box('Plate', ((x0 + x1) / 2, (y0 + y1) / 2, DECK - .004), ((x1 - x0) / 2, (y1 - y0) / 2, .004), None, .001)
    for i, x in enumerate(np.arange(x0 + .035, x1 - .02, .052)):
        for j, y in enumerate(np.arange(y0 + .035, y1 - .02, .052)): s = .7071 * (1 if (i + j) % 2 else -1); k.box('Plate', (x, y, DECK + .0008), (.016, .0042, .0012), ((.7071, s, 0), (-s, .7071, 0), Z1), .0008)
def frame(k, half, ends=True):  # channel along both sides, cross members, feet
    for sg in (-1, 1): y = sg * (WIDE - .03); bar(k, 'Orange', (-half, y, DECK - .06), (half, y, DECK - .06), .06, .10); bar(k, 'Orange', (-half, y, .05), (half, y, .05), .06, .08); [bar(k, 'Orange', (x, y, .06), (x, y, DECK - .08), .06, .05, X1) for x in (-half + .03, half - .03)]; [disc(k, 'Zinc', [(.045, 0), (.045, .012), (.018, .016), (.018, .06)], Z1, V3(x, y, 0), 14) for x in (-half + .10, half - .10)]
    if ends: [bar(k, 'Orange', (x, -WIDE + .06, DECK - .06), (x, WIDE - .06, DECK - .06), .05, .09) for x in (-half + .025, half - .025)]
def dyno_unit(k):
    H, G = .55, .262; frame(k, H); y1 = 1.17  # G: half the opening the drums stand in
    tread(k, -H, H, -IN + .02, IN - .02)
    for s in (-1, 1): a, b = sorted((s * (y1 + .02), s * WIDE)); tread(k, -H, H, a, b); a, b = sorted((s * (IN - .02), s * (y1 + .02))); tread(k, -H, -G, a, b); tread(k, G, H, a, b)
    for s in (-1, 1):
        for x in (-G, G): bar(k, 'Yellow', (x, s * (IN - .01), DECK + .001), (x, s * (y1 + .01), DECK + .001), .022, .006)  # the edge of the opening, painted
        for y in (IN - .05, y1 + .05): k.box('Black', (0, s * y, .125), (.085, .028, .045), None, .006); disc(k, 'Black', [(.07, -.026), (.07, .026), (.028, .026)], Y1, V3(0, s * y, .137), 28); bolts(k, [(x, s * y, .17) for x in (-.06, .06)], Z1, .012)
        k.box('Dark', (0, s * (IN + y1) / 2, .02), (G, (y1 - IN) / 2, .004), None, .001)  # dark down there
        [k.box('Bright', (x, s * (WIDE - .13), DECK + .012), (.028, .010, .012), None, .004) for x in (-H + .10, H - .10)]; [disc(k, 'Bright', [(.030, -.006), (.036, 0), (.030, .006), (.022, .006), (.017, 0), (.022, -.006), (.030, -.006)], Y1, V3(x, s * (WIDE - .13), DECK + .036), 24) for x in (-H + .10, H - .10)]  # rings for the straps
    # the brake at the side: an eddy current drum with its fins, and the cable to the desk
    disc(k, 'Black', [(.03, 0), (.155, 0), (.155, .05), (.03, .05)], Y1, V3(0, WIDE + .10, .20), 40); disc(k, 'Bright', [(.03, .05), (.15, .05), (.15, .062), (.03, .062)], Y1, V3(0, WIDE + .10, .20), 40); disc(k, 'Black', [(.03, .062), (.155, .062), (.155, .115), (.0, .115)], Y1, V3(0, WIDE + .10, .20), 40)
    for a in np.linspace(0, 2 * np.pi, 16, endpoint=False): d = V3(np.cos(a), 0, np.sin(a)); k.box('Black', V3(0, WIDE + .13, .20) + d * .165, (.014, .028, .004), (d, Y1, np.cross(d, Y1)), .001)
    bar(k, 'Orange', (-.16, WIDE + .13, .02), (.16, WIDE + .13, .02), .16, .04); [bar(k, 'Orange', (x, WIDE + .13, .03), (x, WIDE + .13, .20), .05, .02, X1) for x in (-.165, .165)]; pipe(k, 'Zinc', (0, y1, .137), (0, WIDE + .10, .20), .016)
def dyno_drum(k):  # both of one axle; turns round Y through its own middle, which the game puts DECK + .012 - DRUM high
    for s in (-1, 1):
        a, b = sorted((s * IN, s * 1.17)); disc(k, 'Knurl', [(DRUM - .004, a), (DRUM, a + .004), (DRUM, b - .004), (DRUM - .004, b)], Y1, V3(0, 0, 0), 72); [disc(k, 'Black', [(DRUM - .004, 0), (.18, 0), (.17, -.02), (.06, -.02), (.05, 0), (.0, 0)], Y1 * q, V3(0, y, 0), 48) for y, q in ((a, -1), (b, 1))]
        for i in range(8):  # stripes along it, so that one sees it turn, and spokes at its ends
            t = i * np.pi / 4; d = V3(np.cos(t), 0, np.sin(t)); q = np.cross(Y1, d); k.box('White' if i % 4 == 0 else 'Bright', d * (DRUM + .0004) + Y1 * (a + b) / 2, (.012 if i % 4 == 0 else .003, (b - a) / 2 - .012, .0008), (q, Y1, d), .0003); [k.box('Zinc', d * .115 + Y1 * y, (.055, .004, .014), (d, Y1, q), .002) for y in (a - .001, b + .001)]
        for j in np.linspace(a + .03, b - .03, 26): disc(k, 'Knurl', [(DRUM - .0005, j - .003), (DRUM + .0012, j - .001), (DRUM + .0012, j + .001), (DRUM - .0005, j + .003)], Y1, V3(0, 0, 0), 72)
    pipe(k, 'Bright', (0, -1.22, 0), (0, 1.22, 0), .028, 20)
def dyno_plate(k): frame(k, .5, False); tread(k, -.5, .5, -WIDE, WIDE); [bar(k, 'Orange', (x, -WIDE + .06, DECK - .05), (x, WIDE - .06, DECK - .05), .05, .08) for x in (-.33, 0, .33)]  # one metre of it, for the game to stretch
def dyno_ramp(k):  # up towards -X, its high end at 0
    for s in (-1, 1):
        y = s * .80; n = 22; long = 1.55; at = lambda t, dy=0., dz=0.: V3(long * t, y + dy, DECK * (1 - t) + dz); x = unit(at(1) - at(0)); z = np.cross(x, Y1); z = z if z[2] > 0 else -z; k.box('Plate', at(.5, 0, -.006), (np.linalg.norm(at(1) - at(0)) / 2, .29, .004), (x, Y1, z), .001)
        for i in range(n): k.box('Alu', at((i + .5) / n), (.008, .28, .005), (x, Y1, z), .002)
        for q in (-.29, .29): bar(k, 'Orange', at(0, q, -.02), at(1, q, .0), .03, .06, z); bar(k, 'Orange', at(.12, q, -.05), at(.12, q, -DECK * .88 + .01), .03, .03, X1); bar(k, 'Orange', at(.5, q, -.04), at(.5, q, -DECK * .5 + .01), .03, .03, X1)
def dyno_strap(k):  # one metre along X: webbing; its ratchet and hooks are pieces of their own, so that only this is stretched
    k.box('Webbing', (.5, 0, 0), (.5, .024, .0014), None, .0008); [k.box('Black', (.5, y, .0016), (.5, .0012, .0003), None, .0001) for y in (-.017, .017)]
def dyno_ratchet(k): k.box('Zinc', (0, 0, .014), (.075, .034, .004), None, .002); [k.box('Zinc', (0, y, .028), (.07, .0025, .020), None, .001) for y in (-.034, .034)]; pipe(k, 'Bright', (-.03, -.04, .032), (-.03, .04, .032), .010); bar(k, 'Black', (-.02, 0, .050), (.105, 0, .066), .058, .010); disc(k, 'Webbing', [(.024, -.024), (.024, .024), (0, .024)], Y1, V3(-.03, 0, .032), 20)
def dyno_hook(k):
    a = np.linspace(-.6, 3.6, 12); c = [V3(.030 + .022 * np.cos(t), 0, .022 * np.sin(t)) for t in a]; [pipe(k, 'Bright', p, q, .0055, 8) for p, q in zip(c, c[1:])]; k.box('Bright', (0, 0, 0), (.010, .028, .004), None, .002)
def dyno_fan(k):  # blows at the radiator, facing -X
    o = V3(0, 0, .72); disc(k, 'Yellow', [(.47, -.17), (.50, -.19), (.52, -.17), (.52, .17), (.50, .19), (.47, .17), (.47, -.17)], X1, o, 64); [disc(k, 'Black', [(r - .003, s * .185), (r, s * .185 - .003), (r + .003, s * .185), (r, s * .185 + .003), (r - .003, s * .185)], X1, o, 48) for r in np.linspace(.08, .46, 11) for s in (-1, 1)]
    for s in (-1, 1): [bar(k, 'Black', o + X1 * s * .19, o + X1 * s * .19 + V3(0, np.cos(a), np.sin(a)) * .48, .008) for a in np.linspace(0, 2 * np.pi, 9)[:-1]]
    disc(k, 'Black', [(0, -.10), (.09, -.10), (.11, -.07), (.11, .13), (0, .13)], X1, o, 32); bar(k, 'Black', (.14, -.47, .72), (.14, .47, .72), .05)
    for a in np.linspace(0, 2 * np.pi, 7)[:-1]:  # the blades, turned against the wind
        d = V3(0, np.cos(a), np.sin(a)); t = np.cross(X1, d); e = unit(t * .82 + X1 * .57); k.box('Alu', o + d * .275, (.17, .085, .004), (d, e, np.cross(d, e)), .003)
    for y in (-.40, .40): bar(k, 'Black', (-.34, y, .10), (.34, y, .10), .05); bar(k, 'Black', (0, y, .10), (0, y * .9, .40), .05, .05, X1); [disc(k, 'Rubber', [(0, -.02), (.07, -.02), (.075, -.012), (.075, .012), (.07, .02), (0, .02)], Y1, V3(x, y, .075), 24) for x in (-.30, .30)]
    bar(k, 'Black', (.30, -.40, .10), (.30, .40, .10), .05); pipe(k, 'Black', (.34, -.40, .10), (.55, -.40, 1.02), .016); pipe(k, 'Black', (.34, .40, .10), (.55, .40, 1.02), .016); pipe(k, 'Rubber', (.55, -.42, 1.02), (.55, .42, 1.02), .019)
def dyno_desk(k):  # whoever runs it stands behind this and looks along -X at the car; the game paints the screen (Screen)
    [bar(k, 'Black', (x, y, 0), (x, y, 1.02), .04, .04, X1) for x in (-.26, .26) for y in (-.45, .45)]; [disc(k, 'Rubber', [(0, -.02), (.05, -.02), (.05, .02), (0, .02)], Y1, V3(x, y, .05), 20) for x in (-.26, .26) for y in (-.45, .45)]
    for z in (.30, 1.03): k.box('Grey', (0, 0, z), (.31, .50, .014), None, .005)
    k.box('Red', (0, -.02, .62), (.25, .41, .26), None, .012); [k.box('Black', (.254, -.02, z), (.004, .39, .003), None, .001) for z in (.52, .66, .77)]; [k.box('Alu', (.268, -.02, z), (.006, .20, .008), None, .003) for z in (.45, .59, .71, .82)]
    pipe(k, 'Black', (-.12, 0, 1.04), (-.12, 0, 1.30), .022); k.box('Black', (-.10, 0, 1.48), (.020, .36, .215), None, .008); face(k, 'Screen', (-.079, 0, 1.485), X1, .68, .3825); k.box('Black', (.10, .02, 1.052), (.075, .22, .009), None, .004)
    for i in range(5): [k.box('Grey', (.045 + i * .027, -.17 + j * .0272, 1.0635), (.011, .011, .0035), None, .002) for j in range(14)]
    k.box('Black', (.10, .33, 1.056), (.045, .028, .014), None, .010); pipe(k, 'Red', (.02, -.38, 1.045), (.02, -.38, 1.09), .026, 20); disc(k, 'Yellow', [(.042, 0), (.042, .006), (0, .006)], Z1, V3(.02, -.38, 1.044), 24)
    pipe(k, 'Black', (-.28, .40, 1.03), (-.28, .40, 1.95), .014); k.box('Black', (-.28, .40, 2.0), (.045, .045, .07), None, .01); [disc(k, s, [(.032, 0), (.032, .036), (.026, .040), (0, .040)], Z1, V3(-.28, .40, 2.07 + i * .042), 20) for i, s in enumerate(('Orange', 'Red'))]

def drag_bar(k):  # the wheelie bar: from under the rear axle, at 0, back to two small wheels; the game stretches it along X to the car
    for s in (-1, 1):
        lo, hi, end = V3(-.12, s * .33, .17), V3(-.10, s * .30, .25), V3(-1.45, s * .15, .085); pipe(k, 'Zinc', lo, end, .0135, 14); pipe(k, 'Zinc', hi, end + V3(.20, s * .021, .026), .0115, 14); [disc(k, 'Bright', [(.0, -.011), (.019, -.011), (.021, 0), (.019, .011), (0, .011)], Y1, p, 18) for p in (lo, hi)]
        for t in (.3, .62): a = lo + (end - lo) * t; b = hi + (end + V3(.20, s * .021, .026) - hi) * t; pipe(k, 'Zinc', a, b, .008, 10)
        w = V3(-1.45, s * .15, .062); disc(k, 'Rubber', [(.028, -.016), (.052, -.018), (.058, -.012), (.058, .012), (.052, .018), (.028, .016)], Y1, w, 36); disc(k, 'Red', [(.0, .019), (.012, .019), (.012, .013), (.028, .013), (.028, .016)][::-1], (0, s, 0), w, 28); bar(k, 'Bright', end + V3(0, -.024, 0), w + V3(0, -.024, -.004), .022, .005, X1); bar(k, 'Bright', end + V3(0, .024, 0), w + V3(0, .024, -.004), .022, .005, X1)
    pipe(k, 'Zinc', (-1.45, -.15, .085), (-1.45, .15, .085), .0125, 14); pipe(k, 'Zinc', (-.75, -.235, .127), (-.75, .235, .127), .010, 12); pipe(k, 'Zinc', (-.75, -.235, .127), (-1.45, .15, .085), .008, 10); pipe(k, 'Zinc', (-.75, .235, .127), (-1.45, -.15, .085), .008, 10)
def drag_chute(k):  # the parachute in its pack, on two arms that reach into the car; its tail is at 0
    for s in (-1, 1): bar(k, 'Black', (.30, .34 + s * .055, .50), (-.06, .34 + s * .055, .50), .030, .006, Y1); bolts(k, [(-.03, .34 + s * .060, .50)], (0, s, 0), .006)
    o = V3(-.06, .34, .505); disc(k, 'Black', [(0, 0), (.088, 0), (.092, .010), (.092, .020), (.080, .024)], -X1, o, 36); disc(k, 'Orange', [(.080, .022), (.095, .045), (.099, .10), (.097, .17), (.088, .215), (.066, .240), (.030, .246), (0, .246)], -X1, o, 40)
    for a in np.linspace(0, 2 * np.pi, 9)[:-1]: d = V3(0, np.cos(a), np.sin(a)); [k.box('Black', o - X1 * x + d * (r + .0015), (.030, .011, .0014), (X1, np.cross(d, X1), d), .0006) for x, r in ((.075, .098), (.140, .0985))]  # webbing round the pack
    [disc(k, 'Black', [(.0985, x - .009), (.1015, x - .009), (.1015, x + .009), (.0985, x + .009)], -X1, o, 40) for x in (.075, .150)]; k.box('Black', o - X1 * .249, (.004, .050, .050), None, .003); disc(k, 'Bright', [(.010, .252), (.012, .262), (.006, .270), (0, .270)], -X1, o, 16)
    c = [o + V3(-.02 + .30 * t, .02 * np.sin(t * 6), .098 + .035 * np.sin(np.pi * t)) for t in np.linspace(0, 1, 9)]; [pipe(k, 'Red', a, b, .0045, 8) for a, b in zip(c, c[1:])]  # the cable to the lever inside

def chute_open(k):  # the parachute as it flies: the cords meet at 0 and run back along -X to the edge of the cloth; the game blows it up by its width. U round it, V from the edge to the hole in the middle, for the flutter
    n, m, R, D, L_ = 16, 6, 1.75, 1.05, 4.2; rings = [(0, .30), (.345, .50), (.545, .70), (.745, .88)]  # strips of cloth with gaps between them, as shares of the way from the edge to the top
    def at(a, v): q = (a * n / (2 * np.pi)) % 1; puff = np.sin(np.pi * q); w = np.pi / 2 * (.06 + .84 * v); r = R * np.cos(w) * (1 + .055 * puff) * (1 - .06 * (1 - v) ** 3); return V3(-L_ - D * np.sin(w) * (1 + .03 * puff), r * np.cos(a), r * np.sin(a))
    for g in range(n):
        for i, (v0, v1) in enumerate(rings):
            a0 = 2 * np.pi * g / n; A, B = np.linspace(a0, a0 + 2 * np.pi / n, m + 1), np.linspace(v0, v1, 5); P = np.array([at(a, v) for v in B for a in A]); e = 1e-3; N = np.array([unit(np.cross(at(a + e, v) - at(a - e, v), at(a, min(1, v + e)) - at(a, v - e))) for v in B for a in A]); N *= np.where((N @ -X1 + (N[:, 1] * P[:, 1] + N[:, 2] * P[:, 2]) * .5) < 0, -1, 1)[:, None]
            T = np.array([t for r in range(4) for c in range(m) for t in ((r * (m + 1) + c, r * (m + 1) + c + 1, (r + 1) * (m + 1) + c + 1), (r * (m + 1) + c, (r + 1) * (m + 1) + c + 1, (r + 1) * (m + 1) + c))]); f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); T = T[:, ::-1] if (f * N[T[:, 0]]).sum() > 0 else T; k.add('ClothB' if (g // 2 + (i == 0)) % 2 else 'ClothA', P, N, np.array([(a / 2 / np.pi, v) for v in B for a in A]), T)
        a = 2 * np.pi * g / n; pipe(k, 'Cord', (0, 0, 0), at(a, 0), .0055, 6); q = [at(a, v) for v in np.linspace(0, .9, 9)]; [pipe(k, 'Cord', b, c, .0050, 5) for b, c in zip(q, q[1:])]
    for v, w in ((0, .012), (.90, .009)): c = [at(a, v) for a in np.linspace(0, 2 * np.pi, n * 4 + 1)]; [pipe(k, 'Cord', a, b, w, 5) for a, b in zip(c, c[1:])]
def chute_line(k): pipe(k, 'Cord', (0, 0, 0), (1, 0, 0), .011, 10)  # one metre of the line, for the game to stretch

# ---- the strip
LAMPS = [2.36, 2.20, 1.95, 1.72, 1.49, 1.26, 1.03]  # pre-stage, stage, three ambers, green, red; the game lights them (UI: Race/ParkLights.h knows these numbers too), left lane at -Y
def tree(k):
    k.box('Yellow', (0, 0, .20), (.34, .42, .20), None, .05); [k.box('Black', (-.341, y, .20), (.002, .045, .17), ((1, 0, 0), (0, .9, .43), (0, -.43, .9)), .0005) for y in (-.27, -.09, .09, .27)]; k.box('Black', (0, 0, 1.55), (.045, .055, 1.16), None, .008); k.box('Black', (0, 0, 2.76), (.06, .30, .05), None, .01)
    for s in (-1, 1):
        k.box('Black', (-.03, s * .17, 1.68), (.05, .115, .85), None, .014)
        for i, z in enumerate(LAMPS):
            r = .034 if i < 2 else .082
            for y in ((-.045, .045) if i < 2 else (0,)): o = V3(-.08, s * .17 + y, z); disc(k, 'Black', [(r + .010, 0), (r + .010, .055 if i > 1 else .02), (r + .004, .055 if i > 1 else .02), (r + .002, .002)], -X1, o, 28); disc(k, 'Dark', [(r + .002, .003), (r * .7, .009), (0, .012)], -X1, o, 28)
        k.box('Black', (-.05, s * .17, .74), (.07, .13, .05), None, .01)
def lens(k): disc(k, 'Bulb', [(1, 0), (.96, .10), (.85, .22), (.66, .33), (.40, .41), (.14, .44), (0, .44)], -X1, V3(0, 0, 0), 32)  # of a radius of 1, for the game to put in front of each lamp and light
def beams(k):  # two pairs to a lane: seven inches before the line, and on it; the boxes stand low between the lanes and at the walls
    for x in (-.178, 0):
        for lane in (-1, 1):
            for y in (lane * 1.25, lane * 8.1): k.box('Yellow', (x, y, .055), (.055, .10, .055), None, .012); face(k, 'Dark', (x, y + (.101 if y < lane * 4.6 else -.101), .065), (0, 1 if y < lane * 4.6 else -1, 0), .05, .03)
    [k.box('Rubber', (.05, y, .012), (.30, .06, .012), None, .008) for y in (-1.25, 1.25)]
def clock(k): k.box('White', (0, 0, .28), (.09, .09, .28), None, .012); k.box('Red', (0, 0, .50), (.092, .092, .035), None, .006); k.box('Zinc', (0, 0, .02), (.13, .13, .012), None, .004); bolts(k, [(x, y, .032) for x in (-.11, .11) for y in (-.11, .11)], Z1)
def timing_board(k):  # faces Y, one for each lane; the game paints the screen
    for x in (-2.6, 2.6): bar(k, 'Zinc', (x, 0, -.3), (x, 0, 6.3), .20, .20, X1, .008); k.box('Stonework', (x, 0, .12), (.35, .35, .24), None, .02); bar(k, 'Zinc', (x, -.12, 3.2), (x, -1.2, 0), .10, .10)
    k.box('Black', (0, .10, 4.7), (3.1, .16, 1.60), None, .02); face(k, 'Screen', (0, .262, 4.7), Y1, 6.0, 3.0); [bar(k, 'Zinc', (-3, -.08, z), (3, -.08, z), .08, .12) for z in (3.5, 4.7, 5.9)]
    bar(k, 'Orange', (-3.1, .12, 6.36), (3.1, .12, 6.36), .3, .07)
def truss(k, a, b, w=.42, slot='Zinc', each=.6):
    """Four tubes with a zigzag between them, as stages and gantries are hung from."""
    a, b = V3(*a), V3(*b); x = unit(b - a); y = unit(np.cross(Z1 if abs(x[2]) < .9 else Y1, x)); z = np.cross(x, y); L_ = np.linalg.norm(b - a); n = max(2, round(L_ / each)); c = [(y * i + z * j) * w / 2 for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]; [pipe(k, slot, a + q, b + q, .026, 8) for q in c]
    for i in range(n):
        for f in range(4): p, q = (c[f], c[(f + 1) % 4])[:: 1 if (i + f) % 2 else -1]; pipe(k, slot, a + x * L_ * i / n + p, a + x * L_ * (i + 1) / n + q, .013, 6)
def arch(k):  # over the finish line, wide along X, facing the cars at Y
    for s in (-1, 1): k.box('Stonework', (s * 12.4, 0, .35), (.8, .8, .35), None, .03); truss(k, (s * 12.4, 0, .7), (s * 12.4, 0, 8.6), .6); k.box('Zinc', (s * 12.4, 0, .72), (.45, .45, .02), None, .005)
    truss(k, (-12.7, 0, 8.3), (12.7, 0, 8.3), .7); k.box('Black', (0, .45, 8.3), (6.2, .05, .95), None, .02); face(k, 'SignName', (0, .502, 8.3), Y1, 12.2, 1.75); k.box('Black', (0, -.45, 8.3), (6.2, .05, .95), None, .02); face(k, 'SignName', (0, -.502, 8.3), -Y1, 12.2, 1.75)
def gantry(k):  # over the circuit's start: lights hang under it
    for s in (-1, 1): k.box('Stonework', (s * 11.6, 0, .4), (.7, .7, .4), None, .03); truss(k, (s * 11.6, 0, .8), (s * 11.6, 0, 7.6), .55)
    truss(k, (-11.9, 0, 7.3), (11.9, 0, 7.3), .6); k.box('Black', (0, .36, 7.45), (5.4, .04, .78), None, .02); face(k, 'SignName', (0, .402, 7.45), Y1, 10.6, 1.52)
    for i in range(5):
        x = (i - 2) * .75; k.box('Black', (x, .1, 6.15), (.26, .10, .62), None, .03); bar(k, 'Zinc', (x, 0, 6.7), (x, 0, 7.05), .05, .05, X1); [disc(k, 'Black', [(.155, 0), (.155, .09), (.145, .09), (.14, .004)], Y1, V3(x, .19, 6.15 + z), 28) for z in (-.3, .3)]; [disc(k, 'Dark', [(.14, .006), (0, .02)], Y1, V3(x, .19, 6.15 + z), 28) for z in (-.3, .3)]
def water(k):  # the burnout box: a puddle in each lane, its edge never the same
    for y in (-4.6, 4.6):
        n = 72; a = np.linspace(0, 2 * np.pi, n, endpoint=False); ph = k.r.random(4) * 6.28; r = 1 + .10 * np.sin(2 * a + ph[0]) + .07 * np.sin(5 * a + ph[1]) + .04 * np.sin(11 * a + ph[2]); P = [(0, y, .006)]; [P.extend(np.c_[3.4 * r * q * np.cos(a), y + 2.1 * r * q * np.sin(a), np.full(n, h)]) for q, h in ((.80, .006), (1., .001))]; i = np.arange(n); j = (i + 1) % n; k.add('Puddle', P, [(0, 0, 1)] * len(P), np.array(P)[:, :2], np.r_[np.c_[np.zeros(n, int), i + 1, j + 1], np.c_[i + 1, i + n + 1, j + n + 1], np.c_[i + 1, j + n + 1, j + 1]][:, ::-1])
def sandtrap(k):  # raked across, so that it looks dug and not poured
    n, m = 280, 45; x = np.linspace(-35, 35, n); y = np.linspace(-11, 11, m); X, Y = np.meshgrid(x, y, indexing='ij'); edge = np.clip(np.minimum(35 - abs(X), 11 - abs(Y)) / 1.2, 0, 1); Z = .02 + edge * (.05 + .035 * np.sin(X * 2 * np.pi / .75 + .4 * np.sin(Y * .7)) + .025 * np.sin(Y * 1.1 + X * .23)); gx, gy = np.gradient(Z, x, y); N = np.stack([-gx, -gy, np.ones_like(Z)], -1).reshape(-1, 3); i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing='ij'); a = (i * m + j).ravel(); k.add('Sand', np.stack([X, Y, Z], -1).reshape(-1, 3), N, np.stack([X, Y], -1).reshape(-1, 2), np.r_[np.c_[a, a + m + 1, a + m], np.c_[a, a + 1, a + m + 1]])
def net(k):  # what stops whoever did not
    for x in np.linspace(-11, 11, 6): pipe(k, 'Yellow', (x, 0, -.4), (x, 0, 3.1), .06, 14); pipe(k, 'Yellow', (x, 0, 2.6), (x, -1.8, 0), .035, 10)
    for z in np.linspace(.15, 3.0, 9): pipe(k, 'Net', (-11, .03, z), (11, .03, z), .012, 6)
    for x in np.linspace(-10.8, 10.8, 60): pipe(k, 'Net', (x, .03, .1), (x, .03, 3.02), .009, 5)
def stand(rows):
    """Bleachers of aluminium on a steel frame, 31 m long, looking towards Y over the wall."""
    def make(k):
        W, D, R = 15.5, 6.3 * 2 / rows, .33; first = .75; at = lambda i: (6.3 - (i + .5) * D, first + i * R); aisles = (-5.2, 5.2)
        for i in range(rows):
            y, z = at(i); runs = [(-W, aisles[0] - .55), (aisles[0] + .55, aisles[1] - .55), (aisles[1] + .55, W)]
            for a, b in runs: k.box('Alu', ((a + b) / 2, y - D * .22, z + .43), ((b - a) / 2, .14, .019), None, .006); [k.box('Zinc', (x, y - D * .22, z + .20), (.02, .10, .20), None, .003) for x in np.linspace(a + .4, b - .4, max(2, round((b - a) / 1.9)))]
            for q in (.10, .36): k.box('Alu', (0, y + D * .5 - q * D - .02, z), (W, D * .125, .019), None, .006)
            k.box('Alu', (0, y - D * .5, z + R / 2), (W, .006, R / 2), None, .002); [k.box('Yellow', (s, y + D * .5 - .02, z + .021), (.55, .018, .002), None, .001) for s in aisles]; [k.box('Alu', (s, y + D * .5 + D * .12, z - R / 2), (.55, D * .16, .014), None, .004) for s in aisles]
        for x in np.linspace(-W + .15, W - .15, 11):
            y0, z0 = at(0); y1, z1 = at(rows - 1); bar(k, 'Zinc', (x, y0 + D * .4, z0 - .06), (x, y1 - D * .4, z1 - .06), .06, .12)
            for i in range(0, rows, 3): y, z = at(i); bar(k, 'Zinc', (x, y, 0), (x, y, z - .08), .06, .06, X1); (y2, z2) = at(min(rows - 1, i + 3)); bar(k, 'Zinc', (x, y, .10), (x, y2, z2 - .15), .035, .035, X1)
            bar(k, 'Zinc', (x, y0, .06), (x, y1, .06), .05, .05); k.box('Stonework', (x, 0, .0), (.16, 6.3, .05), None, .01)
        for i in range(0, rows, 3): y, z = at(i); bar(k, 'Zinc', (-W, y, z - .10), (W, y, z - .10), .05, .05)
        y0, z0 = at(0); y1, z1 = at(rows - 1); rail(k, (-W, y1 - D * .5, z1), (W, y1 - D * .5, z1)); [rail(k, (s * W, y1 - D * .5, z1), (s * W, y0 + D * .4, z0)) for s in (-1, 1)]; rail(k, (-W, y0 + D * .55, z0), (aisles[0] - .6, y0 + D * .55, z0)); rail(k, (aisles[0] + .6, y0 + D * .55, z0), (aisles[1] - .6, y0 + D * .55, z0)); rail(k, (aisles[1] + .6, y0 + D * .55, z0), (W, y0 + D * .55, z0))
        k.box('Blue', (0, y1 - D * .5 - .05, z1 * .55), (W, .012, z1 * .40), None, .003)  # cloth along the back
        for s in aisles:
            for i in range(4): k.box('Alu', (s, y0 + D * .5 + .12 + i * .27, z0 - .15 - i * .17), (.55, .14, .014), None, .004)
            [bar(k, 'Zinc', (s + q * .56, y0 + D * .5, z0 - .08), (s + q * .56, y0 + D * .5 + 1.2, .02), .03, .12) for q in (-1, 1)]
    return make
def tower(k):  # three floors; the top one is glass all round
    X, Y = 8.6, 5.4; H = 3.4
    for f in range(3):
        z = f * H; k.box('Stonework', (0, 0, z + H - .14), (X + .25, Y + .25, .14), None, .02)
        if f < 2:
            for s in (-1, 1): k.box('White', (0, s * Y, z + (H - .28) / 2), (X, .10, (H - .28) / 2), None, .01); k.box('White', (s * X, 0, z + (H - .28) / 2), (.10, Y, (H - .28) / 2), None, .01)
            for x in np.linspace(-X + 1.6, X - 1.6, 6): k.box('Dark', (x, Y + .085, z + 1.75), (.95, .03, .68), None, .006); [k.box('Black', (x + q, Y + .11, z + 1.75), (.03, .03, .72), None, .004) for q in (-.97, 0, .97)]; [k.box('Black', (x, Y + .11, z + 1.75 + q), (.99, .03, .03), None, .004) for q in (-.7, .7)]
            [k.box('Blue', (0, s * (Y + .105), z + .35), (X, .006, .16), None, .002) for s in (-1, 1)]
        else:
            k.box('Inner', (0, 0, z + .02), (X - .2, Y - .2, .02), None, .005); k.box('Inner', (0, 0, z + H - .30), (X - .2, Y - .2, .02), None, .005); k.box('White', (0, 0, z + .42), (X, Y, .02), None, .004)
            for s in (-1, 1):
                k.box('White', (0, s * Y, z + .45), (X, .10, .45), None, .01); k.box('White', (s * X, 0, z + .45), (.10, Y, .45), None, .01); k.pane((-X, s * Y, z + .9), (2 * X, 0, 0), (0, s * .18, H - 1.2)); k.pane((s * X, -Y, z + .9), (0, 2 * Y, 0), (s * .18, 0, H - 1.2))
                [bar(k, 'Black', (x, s * Y, z + .9), (x, s * (Y + .18), z + H - .28), .06, .06, X1) for x in np.linspace(-X, X, 9)]; [bar(k, 'Black', (s * X, y, z + .9), (s * (X + .18), y, z + H - .28), .06, .06, Y1) for y in np.linspace(-Y, Y, 6)]
            for x in np.linspace(-X + 1.5, X - 1.5, 5): k.box('Grey', (x, Y - .7, z + .98), (1.2, .35, .02), None, .005); k.box('Black', (x, Y - .55, z + 1.22), (.30, .015, .18), None, .004); k.box('Black', (x + .1, Y - 1.5, z + .75), (.24, .24, .30), None, .06)
            [k.box('Lamp', (x, y, z + H - .325), (.6, .08, .008), None, .002) for x in (-5.5, 0, 5.5) for y in (-2.2, 2.2)]
    top = 3 * H; rail(k, (-X, Y, top), (X, Y, top)); rail(k, (-X, -Y, top), (X, -Y, top)); [rail(k, (s * X, -Y, top), (s * X, Y, top)) for s in (-1, 1)]; pipe(k, 'Zinc', (-6, -2, top), (-6, -2, top + 5), .05, 12, .025); [k.box('Black', (-7 + i * .6, Y + .4, top + .5), (.22, .30, .22), ((1, 0, 0), (0, .95, -.3), (0, .3, .95)), .03) for i in range(4)]
    k.box('Black', (2, Y + .30, 2 * H - .15), (4.7, .06, .72), None, .02); face(k, 'SignName', (2, Y + .362, 2 * H - .15), Y1, 9.2, 1.32)
    for f in range(3):  # the stair outside, at the end away from the start
        z0, z1 = f * H, (f + 1) * H; s = -1 if f % 2 else 1; a, b = V3(-X - .75, -s * 3.0, z0), V3(-X - .75, s * 3.0, z1); [bar(k, 'Zinc', a + X1 * q, b + X1 * q, .04, .20) for q in (-.45, .45)]; [k.box('Zinc', a + (b - a) * (i + .5) / 18, (.45, .14, .015), None, .003) for i in range(18)]; [rail(k, a + X1 * q, b + X1 * q) for q in (-.45, .45)]; k.box('Zinc', (-X - .75, s * 3.7, z1 - .03), (.75, .72, .03), None, .005); rail(k, (-X - 1.5, s * 3.0, z1), (-X - 1.5, s * 4.4, z1)); bar(k, 'Zinc', (-X - 1.4, s * 4.3, 0), (-X - 1.4, s * 4.3, z1), .10, .10, X1)
def mast(k):  # 27 m, its lamps turned to -Y
    k.box('Stonework', (0, 0, .25), (.55, .55, .30), None, .03); disc(k, 'Zinc', [(.0, .55), (.34, .55), (.34, .58), (.21, .58)], Z1, V3(0, 0, 0), 24); bolts(k, [(.29 * np.cos(a), .29 * np.sin(a), .58) for a in np.linspace(0, 6.28, 9)[:-1]], Z1, .02); pipe(k, 'Zinc', (0, 0, .57), (0, 0, 27), .20, 24, .09); k.box('Black', (0, .205, 1.5), (.09, .01, .22), None, .003)
    for j, z in enumerate((25.4, 26.5)):
        bar(k, 'Zinc', (-2.1, 0, z), (2.1, 0, z), .10, .10)
        for i in range(5): x = (i - 2) * .92; d = unit(V3(0, -1, -.95 - .12 * j)); u = np.cross(d, X1); k.box('Black', V3(x, -.22, z) - d * .05, (.34, .24, .07), (X1, u, d), .02); face(k, 'Lamp', V3(x, -.22, z) + d * .022, d, .60, .40, u if u[2] > 0 else -u); [k.box('Black', V3(x, -.22, z) - d * (.13), (.30, .20, .008), (X1, u, d), .002)]
    rail(k, (-1.6, .35, 24.6), (1.6, .35, 24.6)); k.box('Zinc', (0, .15, 24.58), (1.6, .25, .02), None, .004); [pipe(k, 'Zinc', (q, .26 - .004 * 0, 2.6), (q, .22, 24.6), .012, 6) for q in (-.18, .18)]; [pipe(k, 'Zinc', (-.18, .25, z), (.18, .25, z), .010, 6) for z in np.arange(2.8, 24.5, .33)]

# ---- the circuit
def pit_building(k):  # one garage of it, 8 m along X, open towards -Y; the game's list lays 32 side by side
    B, D, H = 4., 7., 4.2; k.box('Stonework', (0, 0, .03), (B, D, .03), None, .004)
    for s in (-1, 1): k.box('White', (s * B, .3, H / 2), (.10, D - .3, H / 2), None, .01); k.box('Stonework', (s * B, -D + .15, H / 2), (.22, .25, H / 2), None, .02)
    k.box('White', (0, D - .1, H / 2), (B, .10, H / 2), None, .01); k.box('Inner', (0, 0, H - .03), (B - .1, D - .1, .02), None, .004); [k.box('Lamp', (x, y, H - .07), (.07, .75, .018), None, .004) for x in (-2, 2) for y in (-4.2, -.8, 2.8)]
    for i in range(5): k.box('Shutter', (0, -D + .42 + i * .02, H - .22 - i * .10), (B - .22, .012, .05), None, .004)  # rolled up
    k.box('Grey', (0, D - .55, .45), (B - .4, .33, .42), None, .01); k.box('Alu', (0, D - .55, .89), (B - .36, .36, .018), None, .004); [k.box('Red', (x, D - .895, .45), (.42, .008, .36), None, .004) for x in np.linspace(-3, 3, 7)]; [k.box('Bright', (x, D - .91, .72), (.18, .008, .010), None, .003) for x in np.linspace(-3, 3, 7)]
    [k.box('Black', (B - .5, y, 1.25), (.06, .7, .5), None, .01) for y in (1.5, 3.6)]; k.box('Stonework', (0, -.6, H + .16), (B, D + .6, .16), None, .02)
    z = H + .32; rail(k, (-B, -D - 1.05, z), (B, -D - 1.05, z), 1.07, 2.); k.box('White', (0, 1.6, z + 1.55), (B, .08, 1.55), None, .01)  # the terrace above, and the rooms behind it
    k.pane((-B + .15, -2.4, z + .1), (2 * B - .3, 0, 0), (0, 0, 2.75)); [bar(k, 'Black', (x, -2.4, z), (x, -2.4, z + 2.95), .07, .07, X1) for x in np.linspace(-B, B, 5)]; k.box('Inner', (0, 2, z + .02), (B, 4.3, .02), None, .004); k.box('Inner', (0, 2, z + 2.95), (B, 4.3, .02), None, .004); [k.box('Lamp', (x, .2, z + 2.92), (.6, .07, .01), None, .003) for x in (-2, 2)]
    k.box('White', (0, D - .1, z + 1.55), (B, .10, 1.55), None, .01); k.box('White', (0, -.2, z + 3.22), (B, D + .2, .14), None, .02); k.box('Orange', (0, -D - .42, z + 3.22), (B, .012, .13), None, .003); k.box('Black', (0, -D - .02, H - .02), (1., .012, .26), None, .004); face(k, 'SignPits', (0, -D - .034, H - .02), -Y1, 1.9, .47)
def pit_wall(k):  # 10 m of it along X, the circuit at -Y
    k.box('Stonework', (0, 0, .55), (5, .13, .55), None, .03); k.box('Stonework', (0, 0, .10), (5, .26, .10), None, .03); [pipe(k, 'Zinc', (x, 0, 1.1), (x, 0, 3.3), .035, 8) for x in np.linspace(-5, 5, 6)]; [pipe(k, 'Zinc', (-5, 0, z), (5, 0, z), .010, 6) for z in np.linspace(1.3, 3.25, 9)]
    for x in np.linspace(-4.95, 4.95, 100): pipe(k, 'Zinc', (x, .008, 1.15), (x, .008, 3.28), .0022, 4)
    k.box('Red', (0, -.132, .86), (5, .003, .10), None, .001); k.box('White', (0, -.132, .62), (5, .003, .10), None, .001)
def tire_wall(k):  # 10 m along X: three rows, bolted together, with a belt of rubber in front on both sides
    r = k.r
    for i in range(16):
        for j, y in enumerate((-.62, 0, .62)):
            for z in range(4):
                o = V3(-5 + .3125 + i * .625 + r.normal() * .008, y + r.normal() * .01, .115 + z * .225 + r.normal() * .004); s = 'RubberR' if (i // 2) % 2 else 'RubberW'; s = s if z < 3 and j != 1 else 'Rubber'; disc(k, s, [(.18, -.085), (.20, -.105), (.27, -.108), (.305, -.085), (.312, -.045), (.312, .045), (.305, .085), (.27, .108), (.20, .105), (.18, .085)], Z1, o, 20)
    for s in (-1, 1): [k.box('Rubber', (0, s * .945, z), (5, .010, .16), None, .004) for z in (.30, .68)]; bolts(k, [(x, s * .955, z) for x in np.linspace(-4.7, 4.7, 16) for z in (.30, .68)], (0, s, 0), .016)
def marker(name):
    def make(k): [bar(k, 'Zinc', (.03, y, -.3), (.03, y, 1.25), .05, .05, X1) for y in (-.32, .32)]; k.box('White', (0, 0, 1.15), (.012, .50, .62), None, .006); face(k, 'Sign' + name, (-.0135, 0, 1.15), -X1, .97, 1.21); face(k, 'Grey', (.0135, 0, 1.15), X1, .97, 1.21)
    return make
def marshal(k):  # a hut behind the wall, open towards -Y... and Y, since both sides of a bend have one
    k.box('Stonework', (0, 0, .15), (1.5, 1.5, .15), None, .03); [bar(k, 'Zinc', (x, y, .3), (x, y, 2.6), .08, .08, X1) for x in (-1.4, 1.4) for y in (-1.4, 1.4)]; k.box('Orange', (0, 0, 2.68), (1.65, 1.65, .05), None, .02)
    for s in (-1, 1): k.box('White', (s * 1.4, 0, .85), (.02, 1.4, .55), None, .006); k.box('White', (0, s * 1.4, .75), (1.4, .02, .45), None, .006)
    [pipe(k, 'Red', (.9 + .13 * i, .9, .3), (.9 + .13 * i, .9, .85), .07, 16) for i in (0, 2)]; [pipe(k, 'Zinc', (-1.25, -1.0 + i * .14, .5), (-1.25, -1.0 + i * .14, 1.7), .010, 6) for i in range(5)]; [k.box(c, (-1.25, -1.0 + i * .14, 1.42), (.006, .06, .22), None, .002) for i, c in enumerate(('Yellow', 'Blue', 'Red', 'White', 'Black'))]
# ---- the paddock
def garage(k):  # 28 by 16 m, doors on both long sides
    X, Y, H = 13.8, 7.8, 5.2; ribs = lambda a, b, y0, z0, z1, n, slot='White': [k.box(slot, ((a + b) / 2 - (b - a) / 2 + (i + .5) * (b - a) / n, y0, (z0 + z1) / 2), ((b - a) / n / 2 * .55, .030, (z1 - z0) / 2), None, .008) for i in range(n)]
    k.box('Stonework', (0, 0, .04), (X + .3, Y + .3, .06), None, .01)
    for s in (-1, 1):
        y = s * Y; doors = (-9.2, -3.1, 3.1, 9.2)
        k.box('White', (0, y, H - .55), (X, .05, .55), None, .006); ribs(-X, X, y + s * .05, H - 1.1, H, 90)
        for a, b in zip((-X, *[d + 2.1 for d in doors]), (*[d - 2.1 for d in doors], X)): k.box('White', ((a + b) / 2, y, (H - 1.1) / 2), ((b - a) / 2, .05, (H - 1.1) / 2), None, .006); ribs(a, b, y + s * .05, .1, H - 1.1, max(2, round((b - a) / .31)))
        for i, d in enumerate(doors):
            open_ = (i + (s > 0)) % 3 == 0; z0 = 3.2 if open_ else .1; [k.box('Shutter', (d, y - s * .02, z), (2.1, .016, .075), None, .010) for z in np.arange(z0 + .08, H - 1.12, .16)]; [bar(k, 'Orange', (d + q * 2.13, y + s * .06, .1), (d + q * 2.13, y + s * .06, H - 1.1), .10, .08, X1) for q in (-1, 1)]; bar(k, 'Orange', (d - 2.18, y + s * .06, H - 1.06), (d + 2.18, y + s * .06, H - 1.06), .08, .12); k.box('Black', (d, y + s * .22, H - .72), (.16, .15, .07), None, .02); k.box('Lamp', (d, y + s * .24, H - .795), (.12, .10, .005), None, .001)
        k.box('White', (s * X, 0, H / 2), (.05, Y, H / 2), None, .006); [k.box('White', (s * (X + .05), v, H / 2), (.030, .085, H / 2), None, .008) for v in np.linspace(-Y + .15, Y - .15, 50)]
    for s in (-1, 1):  # a low roof of ribbed sheet
        a = np.arctan2(1.1, Y + .4); u = V3(0, s * np.cos(a), -np.sin(a)); w = np.cross(X1, u); w = w if w[2] > 0 else -w; mid = V3(0, 0, H + 1.12) + u * (Y + .4) / 2; k.box('Grey', mid, (X + .4, (Y + .5) / 2, .03), (X1, u, w), .004); [k.box('Grey', mid + X1 * x + w * .035, (.022, (Y + .5) / 2, .018), (X1, u, w), .004) for x in np.linspace(-X - .3, X + .3, 70)]; [k.box('White', (s * (X + .0), y, H + .5 * (1 - abs(y) / Y)), (.05, .30, .55 * (1 - abs(y) / Y) + .02), None, .004) for y in np.linspace(-Y + .3, Y - .3, 27)]
    k.box('Inner', (0, 0, H - .05), (X - .1, Y - .1, .02), None, .004); [k.box('Lamp', (x, y, H - .09), (.8, .08, .02), None, .004) for x in np.linspace(-10, 10, 5) for y in (-3.4, 3.4)]; [k.box('Red', (x, 0, .65), (.55, .30, .55), None, .02) for x in (-11, -4, 4.4, 11)]; k.box('Zinc', (0, 0, H + 1.16), (X + .4, .14, .03), None, .008)
def gate(k):  # over the road in, facing -X
    for s in (-1, 1): k.box('Stonework', (0, s * 7.6, 2.9), (.55, .55, 2.9), None, .05); k.box('Stonework', (0, s * 7.6, .2), (.8, .8, .2), None, .04); k.box('Lamp', (-.56, s * 7.6, 4.4), (.008, .10, .9), None, .002)
    k.box('Black', (0, 0, 5.75), (.28, 8.4, .80), None, .04); [face(k, 'SignGate', (s * .282, 0, 5.75), (s, 0, 0), 12.4, 1.55) for s in (-1, 1)]; [k.box('Orange', (0, 0, z), (.30, 8.42, .035), None, .01) for z in (4.93, 6.57)]
def trailer(k):  # a race team's, 14 m, with a ramp down at -X
    X, Y = 6.6, 1.28; k.box('White', (0, 0, 2.55), (X, Y, 1.42), None, .06); k.box('Black', (0, 0, 1.05), (X - .1, Y - .06, .09), None, .01); [k.box('Alu', (0, s * (Y + .004), 1.18), (X, .010, .06), None, .004) for s in (-1, 1)]; [k.box('Orange', (.6, s * (Y + .003), 2.1), (X - 1.1, .004, .20), ((1, 0, 0), (0, 1, 0), (0, 0, 1)), .001) for s in (-1, 1)]; [k.box('Black', (.6, s * (Y + .003), 1.80), (X - 1.1, .004, .05), None, .001) for s in (-1, 1)]
    for x in (-2.7, -1.6):
        for s in (-1, 1): o = V3(x, s * (Y - .16), .50); disc(k, 'Rubber', [(.30, -.13), (.46, -.14), (.50, -.10), (.50, .10), (.46, .14), (.30, .13)], (0, s, 0), o, 36); disc(k, 'Alu', [(.30, .13), (.29, .06), (.14, .04), (.12, .10), (0, .10)], (0, s, 0), o, 28); bolts(k, [o + V3(np.cos(a) * .19, s * .05, np.sin(a) * .19) for a in np.linspace(0, 6.28, 9)[:-1]], (0, s, 0), .014)
    [bar(k, 'Zinc', (5.4, s * .8, 0), (5.4, s * .8, 1.0), .11, .11, X1) for s in (-1, 1)]; [k.box('Zinc', (5.4, s * .8, .015), (.16, .16, .015), None, .004) for s in (-1, 1)]; k.box('Dark', (-X - .001, 0, 2.5), (.004, Y - .12, 1.28), None, .001)
    a, b = V3(-X, 0, 1.12), V3(-X - 3.6, 0, .04); x = unit(a - b); z = np.cross(x, Y1); z = z if z[2] > 0 else -z; k.box('Plate', (a + b) / 2, (np.linalg.norm(a - b) / 2, 1.18, .035), (x, Y1, z), .01); [k.box('Alu', b + (a - b) * t + z * .038, (.012, 1.10, .006), (x, Y1, z), .002) for t in np.linspace(.04, .96, 24)]; [pipe(k, 'Zinc', (-X, s * 1.2, 3.7), (-X - 2.6, s * 1.2, .45), .008, 6) for s in (-1, 1)]
    for i in range(3): k.box('Lamp', (-3.5 + i * 3.2, 1.292, 3.6), (.22, .010, .05), None, .003)
    # an awning on posts beside it
    k.box('Orange', (0, Y + 1.75, 3.72), (4.6, 1.75, .025), ((1, 0, 0), (0, .995, -.1), (0, .1, .995)), .008); [pipe(k, 'Alu', (x, Y + 3.42, 0), (x, Y + 3.42, 3.53), .025, 10) for x in (-4.5, 0, 4.5)]; [k.box('Red', (2.6 + i * .75, Y + .42, .48), (.34, .28, .46), None, .02) for i in range(3)]; k.box('Alu', (-1.6, Y + 2.2, .76), (.95, .38, .018), None, .006); [pipe(k, 'Zinc', (-1.6 + a * .85, Y + 2.2 + c * .3, 0), (-1.6 + a * .85, Y + 2.2 + c * .3, .75), .014, 8) for a in (-1, 1) for c in (-1, 1)]
    for i in range(2): [disc(k, 'Rubber', [(.19, -.15), (.31, -.155), (.335, -.11), (.335, .11), (.31, .155), (.19, .15)], Z1, V3(-3.6 + i * .8, Y + 1.0, .155 + j * .31), 28) for j in range(4 - i)]
def hoarding(k):  # the board with the fastest laps and runs, towards Y; the game paints it
    for x in (-4.6, 4.6): k.box('Stonework', (x, 0, 0), (.6, .6, .6), None, .04); truss(k, (x, 0, .6), (x, 0, 8.4), .5)
    k.box('Black', (0, .34, 5.6), (5.35, .10, 3.05), None, .03); face(k, 'Screen', (0, .442, 5.6), Y1, 10.4, 5.85); [bar(k, 'Zinc', (-5.2, .15, z), (5.2, .15, z), .10, .12) for z in (3.2, 5.6, 8.0)]; k.box('Orange', (0, .34, 8.72), (5.35, .12, .05), None, .01)

def cap(k):  # a baseball cap in its own measure: X to the front, 1 to its edge each way, the edge at 0, the top at 1. World/RideCrowd makes it fit each head
    n, m = 48, 14; a, t = np.meshgrid(np.linspace(0, 2 * np.pi, n + 1), np.linspace(0, 1, m + 1)); h = np.sin(t * np.pi / 2); r = np.cos(t * np.pi / 2) ** .84; seam = 1 - .012 * np.exp(-(((a / (np.pi / 3) + .5) % 1 - .5) / .035) ** 2) * (1 - t); fold = 1 + .02 * np.cos(a) * h  # six panels, the front ones a little fuller
    G = np.stack([np.cos(a) * r * seam * fold, np.sin(a) * r * seam, h], 2); du, dv = np.gradient(G, axis=1), np.gradient(G, axis=0); N = np.cross(du, dv); N[-1] = Z1; N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-9); N *= np.where((N * G).sum(2, keepdims=True) < 0, -1, 1); q = np.arange(m * (n + 1)).reshape(m, n + 1)[:, :n].ravel(); T = np.r_[np.c_[q, q + 1, q + n + 2], np.c_[q, q + n + 2, q + n + 1]]
    P, M = G.reshape(-1, 3), N.reshape(-1, 3); T = T if (np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]) * M[T[:, 0]]).sum() > 0 else T[:, ::-1]; k.add('CapCloth', P, M, np.c_[a.ravel(), t.ravel()], T[:, ::-1]); disc(k, 'CapCloth', [(.055, .985), (.05, 1.02), (.02, 1.035), (0, 1.037)], Z1, V3(0, 0, 0), 14)
    b = np.linspace(-1.02, 1.02, 21); u = np.linspace(0, 1, 9); B, U = np.meshgrid(b, u); inner = np.stack([np.cos(B), np.sin(B) * .98, 0 * B + .02], 2); reach = .74 * np.cos(B / 1.02 * np.pi / 2) ** .55; V = inner + np.stack([U * reach, 0 * U, -.10 * U - .24 * (np.abs(np.sin(B)) ** 2) * (.25 + .75 * U) + .02], 2)  # the peak, bent down at its sides
    for up in (1, -1):
        W = V + V3(0, 0, .010 * up); du, dv = np.gradient(W, axis=1), np.gradient(W, axis=0); N = np.cross(du, dv); N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-9); N *= np.where(N[..., 2:] * up < 0, -1, 1); w = 21; q = np.arange(8 * w).reshape(8, w)[:, :w - 1].ravel(); T = np.r_[np.c_[q, q + 1, q + w + 1], np.c_[q, q + w + 1, q + w]]; P, M = W.reshape(-1, 3), N.reshape(-1, 3); T = T if (np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]) * M[T[:, 0]]).sum() < 0 else T[:, ::-1]; k.add('CapCloth', P, M, np.c_[B.ravel(), U.ravel()], T)
# ---- along both tracks: what keeps wheels away from people, who paid for it, and flags
def fence(k):  # four metres of it, towards Y; its post at -X, the top leaning over the track
    P = lambda x, y, z: V3(x, y, z); lean = V3(0, .62, .62); pipe(k, 'Zinc', P(-2, 0, 0), P(-2, 0, 3.0), .045, 12); pipe(k, 'Zinc', P(-2, 0, 2.98), P(-2, 0, 3.0) + lean, .040, 12); k.box('Zinc', (-2, 0, .012), (.13, .13, .012), None, .004); bolts(k, [(-2 + x, y, .024) for x in (-.09, .09) for y in (-.09, .09)], Z1, .013); disc(k, 'Zinc', [(.046, 0), (.05, .01), (.03, .035), (0, .04)], unit(lean), P(-2, 0, 3.0) + lean, 12)
    for z in (.08, .85, 1.62, 2.39, 3.0): pipe(k, 'Zinc', P(-2, .048, z), P(2, .048, z), .0065, 6)  # steel cables
    pipe(k, 'Zinc', P(-2, .034, 3.034) + lean, P(2, .034, 3.034) + lean, .0065, 6); [k.box('Black', (-2, .05, z), (.03, .014, .022), None, .004) for z in (.08, .85, 1.62, 2.39, 3.0)]
def fence_wire(k):  # on its own: it is seen through, and Nanite draws the rest
    P = lambda x, y, z: V3(x, y, z); lean = V3(0, .62, .62)
    for a, b, h in ((P(0, .040, .05), P(0, .040, 3.0), 2.95), (P(0, .040, 3.0), P(0, .040, 3.0) + lean, .877)): n = np.cross(b - a, X1); n = n / np.linalg.norm(n); n = n if n[1] > 0 else -n; k.add('Wire', [a - X1 * 2, a + X1 * 2, b + X1 * 2, b - X1 * 2], [n] * 4, [(0, 0), (8, 0), (8, h * 2), (0, h * 2)], [(0, 1, 2), (0, 2, 3)] if np.dot(np.cross(X1 * 4, X1 * 4 + b - a), n) < 0 else [(0, 2, 1), (0, 3, 2)])  # half a metre a picture
def ad(name):
    def make(k):  # five metres wide, towards Y, behind the rail
        k.box('White', (0, 0, 1.03), (2.5, .018, .625), None, .003); face(k, 'SignAd' + name, (0, .0195, 1.03), Y1, 4.94, 1.19)
        for z in (.405, 1.655): k.box('Alu', (0, 0, z), (2.52, .028, .022), None, .004)
        for x in (-2.52, 2.52): k.box('Alu', (x, 0, 1.03), (.022, .028, .647), None, .004)
        for x in (-1.9, 0, 1.9): bar(k, 'Zinc', (x, -.045, 0), (x, -.045, 1.6), .05, .05, X1); bar(k, 'Zinc', (x, -.06, 1.25), (x, -.75, .03), .035, .035, X1); k.box('Zinc', (x, -.75, .015), (.09, .09, .015), None, .004)
    return make
def flag(color):
    def make(k):  # nine metres high, the cloth blowing towards X
        k.box('Stonework', (0, 0, .05), (.28, .28, .10), None, .02); k.box('Zinc', (0, 0, .165), (.12, .12, .012), None, .003); bolts(k, [(x, y, .177) for x in (-.08, .08) for y in (-.08, .08)], Z1, .012)
        disc(k, 'Alu', [(.062, .15), (.056, 3.), (.045, 6.), (.034, 9.0), (0, 9.0)], Z1, V3(0, 0, 0), 24); disc(k, 'Alu', [(0, -.055), (.03, -.047), (.055, 0), (.03, .047), (0, .055)], Z1, V3(0, 0, 9.07), 20); [disc(k, 'Black', [(.052, -.02), (.052, .02), (.03, .02)], Z1, V3(0, 0, z), 16) for z in (5.68, 8.86)]; pipe(k, 'White', (.052, .03, 1.2), (.040, .03, 8.95), .004, 6)
        n, m = 14, 40; x, z = np.meshgrid(np.linspace(.06, 1.02, n + 1), np.linspace(5.68, 8.86, m + 1)); q = np.arange(m * (n + 1)).reshape(m, n + 1)[:, :n].ravel(); k.add('Flag' + color, np.column_stack([x.ravel(), 0 * x.ravel(), z.ravel()]), np.tile(Y1, (x.size, 1)), np.column_stack([(x.ravel() - .06) / .96, (8.86 - z.ravel()) / 3.18]), np.r_[np.c_[q, q + 1, q + n + 2], np.c_[q, q + n + 2, q + n + 1]])  # the material moves it
    return make
def bridge(k):  # over the circuit, whose way is X; 26 m between its towers
    for s in (-1, 1):
        for x in (-.75, .75): truss(k, (x, s * 13.6, .3), (x, s * 13.6, 8.9), .45)
        k.box('Stonework', (0, s * 13.6, .1), (1.4, .8, .25), None, .03); [bar(k, 'Zinc', (-.75, s * 13.6, z), (.75, s * 13.6, z), .08, .08) for z in (2.2, 4.4, 6.0)]
    k.box('Black', (0, 0, 7.45), (.80, 14.1, .98), None, .04); [k.box('Orange', (0, 0, z), (.83, 14.12, .035), None, .01) for z in (6.45, 8.45)]; k.box('Plate', (0, 0, 8.52), (.72, 13.9, .02), None, .004)
    for s in (-1, 1): face(k, 'SignBridge', (s * .803, 0, 7.45), (s, 0, 0), 14.4, 1.8); [face(k, 'SignAd' + b, (s * .803, y, 7.45), (s, 0, 0), 6.0, 1.5) for b, y in (('Halvorsen', 10.6), ('Nordvik', -10.6))]; rail(k, (s * .72, -13.8, 8.54), (s * .72, 13.8, 8.54))

THINGS = dict(Fence=fence, FenceWire=fence_wire, Cap=cap, Bridge=bridge, **{'Ad' + b: ad(b) for b in BRANDS}, **{'Flag' + c: flag(c) for c in FLAGS}, DynoUnit=dyno_unit, DynoDrum=dyno_drum, DynoPlate=dyno_plate, DynoRamp=dyno_ramp, DynoStrap=dyno_strap, DynoRatchet=dyno_ratchet, DynoHook=dyno_hook, DynoFan=dyno_fan, DynoDesk=dyno_desk, DragBar=drag_bar, DragChute=drag_chute, ChuteOpen=chute_open, ChuteLine=chute_line, Tree=tree, Lens=lens, Beams=beams, Clock=clock, Board=timing_board, Arch=arch, Gantry=gantry, SandTrap=sandtrap, Water=water, Net=net, Stand14=stand(14), Stand18=stand(18), Tower=tower, Mast=mast, PitBay=pit_building, PitWall=pit_wall, TireWall=tire_wall, Marker150=marker('M150'), Marker100=marker('M100'), Marker50=marker('M50'), Marshal=marshal, Garage=garage, Gate=gate, Trailer=trailer, Hoarding=hoarding)
if __name__ == '__main__':
    import shutil
    SKINS.clear(); good = build(THINGS, {}, {}, 300); json.dump(LOOKS, open(f'{OUT}/looks.json', 'w'), indent=1); here = os.path.dirname(os.path.abspath(__file__)); [shutil.copy(f'{here}/pictures/T_Park_{s}.png', OUT) for s in (*SIGNS, *['Flag' + f for f in FLAGS])]
    import park_pictures; park_pictures.make(OUT)
    used = {s for m in json.load(open(f'{OUT}/parts.json'))['models'] for s in m['slots']}; lost = used - set(LOOKS) - {'Pane', 'Stonework', 'Wire', 'CapCloth'}; print('surfaces nobody knows:', lost) if lost else None; sys.exit(0 if good and not lost else 1)
