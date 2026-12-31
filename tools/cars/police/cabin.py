"""NOT USED: the player does not want police interiors, and nothing reads what this makes. Builds the cabin of the police Explorer, whose own is a bare box: dashboard, instruments, screens, vents, console with radio and siren, laptop on its arm, wheel, seats, partition and doors. Needs Blender's bpy; writes explorer_cabin.npz and its pictures here. Own work.
    python tools/cars/police/cabin.py
Metres, x forward, y right, z up, as in Unreal. The driver sits at y = -.47."""
import os, sys, math, bpy, bmesh, numpy as np
from mathutils import Vector, Matrix
from PIL import Image, ImageDraw, ImageFont, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__)); D = -.47; bpy.ops.wm.read_factory_settings(use_empty=True); PARTS = []
MATS = dict(pad=([.021, .021, .023], .74, 0, 'grain'), hard=([.030, .030, .033], .58, 0, 'grain'), trim=([.012, .012, .013], .32, 0, None), satin=([.34, .34, .36], .34, 1, None), gap=([.004, .004, .004], .9, 0, None), cloth=([.030, .031, .034], .93, 0, 'weave'), vinyl=([.024, .024, .026], .52, 0, 'grain'), stitch=([.16, .16, .17], .8, 0, None), leather=([.017, .017, .018], .46, 0, 'grain'), mark=([.62, .63, .65], .5, 0, None), red=([.42, .015, .012], .45, 0, None), blue=([.012, .05, .40], .45, 0, None), amber=([.75, .30, .02], .4, 0, None), steel=([.05, .05, .052], .5, 0, 'grain'), belt=([.035, .035, .037], .85, 0, 'weave'), cluster=([1, 1, 1], .1, 0, 'cluster'), center=([1, 1, 1], .1, 0, 'center'), laptop=([1, 1, 1], .12, 0, 'laptop'), radio=([1, 1, 1], .2, 0, 'radio'), liner=([.36, .355, .34], .95, 0, 'weave'))
def add(ob, mat, wheel=False): PARTS.append((ob, mat, wheel)); return ob
def mesh(V, F, mat, wheel=False, smooth=True, mods=()):
    me = bpy.data.meshes.new('m'); me.from_pydata([tuple(map(float, v)) for v in V], [], [tuple(map(int, f)) for f in F]); me.validate(); ob = bpy.data.objects.new('o', me); bpy.context.scene.collection.objects.link(ob); [setattr(p, 'use_smooth', smooth) for p in me.polygons]
    for kind, kw in mods: m = ob.modifiers.new(kind, kind); [setattr(m, k, v) for k, v in kw.items()]
    return add(ob, mat, wheel)
def place(at, rx=0, ry=0, rz=0): return Matrix.Translation(at) @ Matrix.Rotation(math.radians(rz), 4, 'Z') @ Matrix.Rotation(math.radians(ry), 4, 'Y') @ Matrix.Rotation(math.radians(rx), 4, 'X')
def box(size, M, mat, r=.004, seg=3, wheel=False):  # a block with rounded edges
    s = Vector(size) / 2; V = [M @ Vector((x * s.x, y * s.y, z * s.z)) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]; F = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    return mesh(V, F, mat, wheel, True, [('BEVEL', dict(width=min(r, min(s) * .98), segments=seg, limit_method='ANGLE')), ('WEIGHTED_NORMAL', dict(keep_sharp=False))])
def lathe(prof, M, mat, n=40, wheel=False, squash=1.):  # turned about its own x; prof: (along, radius)
    k = len(prof); V = [M @ Vector((a, r * math.cos(2 * math.pi * i / n), r * squash * math.sin(2 * math.pi * i / n))) for i in range(n) for a, r in prof]; F = [(i * k + j, (i + 1) % n * k + j, (i + 1) % n * k + j + 1, i * k + j + 1) for i in range(n) for j in range(k - 1)]
    ob = mesh(V, F, mat, wheel); m = ob.modifiers.new('E', 'EDGE_SPLIT'); m.split_angle = math.radians(38); return ob
def tube(path, r, mat, n=10, wheel=False, closed=False, r2=None):
    P = [Vector(p) for p in path]; V, F = [], []; up = None; k = len(P)
    for i, p in enumerate(P):
        t = (P[(i + 1) % k] - P[i - 1] if closed else P[min(i + 1, k - 1)] - P[max(i - 1, 0)]).normalized(); up = (Vector((0, 0, 1)) if abs(t.z) < .9 else Vector((1, 0, 0))) if up is None else up; a = (up - t * up.dot(t)).normalized(); up = a; b = t.cross(a); ri = r[i] if hasattr(r, '__len__') else r
        V += [p + a * ri * math.cos(2 * math.pi * j / n) + b * (r2 or ri) * math.sin(2 * math.pi * j / n) for j in range(n)]
    F = [(i * n + j, i * n + (j + 1) % n, (i + 1) % k * n + (j + 1) % n, (i + 1) % k * n + j) for i in range(k if closed else k - 1) for j in range(n)]
    if not closed: F += [tuple(range(n))[::-1], tuple((k - 1) * n + j for j in range(n))]
    return mesh(V, F, mat, wheel)
def spline(P, n):  # soft line through points
    P = np.array(P, float); Q = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]]); out = []
    for i in range(1, len(Q) - 2):
        for t in np.linspace(0, 1, n, endpoint=False): a, b, c, d = Q[i - 1:i + 3]; out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    return np.array(out + [P[-1]])
def sheet(grid, mat, thick=0, wheel=False):  # rows of points
    g = np.array(grid); a, b = g.shape[:2]; return mesh(g.reshape(-1, 3), [(i * b + j, i * b + j + 1, (i + 1) * b + j + 1, (i + 1) * b + j) for i in range(a - 1) for j in range(b - 1)], mat, wheel, True, [('SOLIDIFY', dict(thickness=thick, offset=0))] if thick else ())
step = lambda x, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
def pane(w, h, M, mat, wheel=False):  # a picture facing back, with its own picture places
    ob = mesh([M @ Vector((0, y * w / 2, z * h / 2)) for y, z in ((-1, -1), (1, -1), (1, 1), (-1, 1))], [(0, 3, 2, 1)], mat, wheel, False); uv = ob.data.uv_layers.new(name='pic'); [setattr(uv.data[l], 'uv', {0: (0, 0), 1: (1, 0), 2: (1, 1), 3: (0, 1)}[ob.data.loops[l].vertex_index]) for l in range(4)]; return ob
# ---- dashboard. Across it swings back towards the doors; over the instruments it rises into a hood
Y = np.linspace(-.80, .80, 129); back = lambda y: .055 * step(abs(y), .5, .8); hood = lambda y: step(y, D - .245, D - .165) * (1 - step(y, D + .165, D + .245))
top = [[(1.150, 1.182), (1.06, 1.222), (.98, 1.252), (.90, 1.270), (.845, 1.274), (.815, 1.262), (.803, 1.238), (.806, 1.212), (.818, 1.196)], [(1.150, 1.182), (1.06, 1.226), (.97, 1.272), (.88, 1.312), (.80, 1.334), (.752, 1.336), (.737, 1.328), (.742, 1.319), (.775, 1.314)]]
prof = [spline([(a, 0, b) for a, b in t], 6)[:, [0, 2]] for t in top]
sheet([[(x + back(y) * step(1.15 - x, 0, .3), y, z) for x, z in prof[0] * (1 - hood(y)) + prof[1] * hood(y)] for y in Y], 'pad')
for s in (-1, 1):  # double seam along the pad's edge
    line = [(p[0] + back(y) * step(1.15 - p[0], 0, .3), y, p[1] + .0008) for y in Y[4:-4] for p in [(prof[0] * (1 - hood(y)) + prof[1] * hood(y))[21 + s]]]; [mesh([(a[0], a[1] + (b[1] - a[1]) * u, a[2] + (b[2] - a[2]) * u + w) for u in (.1, .8) for w in (0, .0011)], [(0, 1, 3, 2)], 'stitch') for k in range(3) for a, b in zip(line[k::3], line[k + 1::3]) if k < 1]
band = spline([(.822, 0, 1.200), (.802, 0, 1.190), (.792, 0, 1.166), (.792, 0, 1.138), (.803, 0, 1.118), (.826, 0, 1.112)], 5)[:, [0, 2]]
sheet([[(x + back(y), y, z) for x, z in band] for y in Y], 'trim'); sheet([[(x + back(y) - .0035, y, z) for x, z in spline([(.799, 0, 1.193), (.794, 0, 1.186), (.797, 0, 1.180)], 4)[:, [0, 2]]] for y in Y], 'satin')
low = spline([(.830, 0, 1.116), (.802, 0, 1.104), (.786, 0, 1.066), (.788, 0, 1.0), (.812, 0, .93), (.87, 0, .87), (.97, 0, .84)], 5)[:, [0, 2]]
sheet([[(x + back(y), y, z) for x, z in low] for y in Y], 'hard')
# glove box: a lid that stands a hair proud, with its gap and latch
G = np.linspace(.20, .73, 40); lid = low[5:22]; sheet([[(x + back(y) - .0018, y, z) for x, z in lid] for y in (G[0] - .003, *G, G[-1] + .003)], 'gap'); sheet([[(x + back(y) - .0046 * min(1, (min(i, len(G) - 1 - i, j, len(lid) - 1 - j) + .4) / 1.4), y, z) for j, (x, z) in enumerate(lid)] for i, y in enumerate(G)], 'hard'); box((.012, .10, .022), place((.780, .45, 1.052), ry=-4), 'trim', .005)
box((.010, .40, .15), place((.788, D, 1.015), ry=6), 'hard', .02, 5)
def vent(y, z, w=.125, h=.052, x=.792):  # a frame, a dark box behind, slats and the little wheel that turns them
    M = place((x + back(y), y, z)); o = .006
    for q, e in (((0, 0, h / 2 + o / 2), (.014, w + 2 * o, o)), ((0, 0, -h / 2 - o / 2), (.014, w + 2 * o, o)), ((0, w / 2 + o / 2, 0), (.014, o, h + 2 * o)), ((0, -w / 2 - o / 2, 0), (.014, o, h + 2 * o))): box(e, M @ Matrix.Translation(q), 'satin', .0022, 2)
    pane(w, h, M @ Matrix.Translation((.0002, 0, 0)), 'gap')
    for k in range(4): box((.016, w, .0022), M @ place((-.004, 0, (k - 1.5) * h / 4.2), ry=-22), 'trim', .0009, 1)
    box((.010, .012, .010), M @ Matrix.Translation((-.012, 0, 0)), 'trim', .003, 2)
[vent(*v) for v in ((-.715, 1.155, .11), (.715, 1.155, .11), (-.088, 1.155, .135), (.088, 1.155, .135))]
# instruments: a 12 inch pane deep under the hood
M = place((.812, D, 1.257), ry=10); box((.03, .335, .125), M @ Matrix.Translation((.016, 0, 0)), 'trim', .008); pane(.300, .100, M @ Matrix.Translation((-.0002, 0, 0)), 'cluster')
# screen on the middle of the dash, with its knob
M = place((.772, 0, 1.268), ry=9); box((.022, .232, .152), M @ Matrix.Translation((.0125, 0, 0)), 'trim', .009, 5); pane(.205, .118, M @ Matrix.Translation((.0012, 0, .008)), 'center'); lathe([(-.018, 0), (-.018, .0095), (-.0165, .0112), (0, .0118)], M @ Matrix.Translation((.002, 0, -.062)), 'satin', 32)
# climate: two knobs with grips, a row of keys
sheet([[(.783 - .001 * math.sin(math.pi * j / 6), y, z) for j, z in enumerate(np.linspace(1.045, 1.100, 7))] for y in np.linspace(-.14, .14, 9)], 'trim', .004)
for s in (-1, 1): M = place((.781, s * .112, 1.073)); lathe([(-.020, 0), (-.020, .0135), (-.0185, .0150), (-.002, .0162), (-.002, .0195), (.002, .0195)], M, 'trim', 40); lathe([(-.0205, .0132), (-.0212, .0142), (-.0202, .0152)], M, 'satin', 40); box((.002, .0016, .008), M @ Matrix.Translation((-.0205, 0, .0095)), 'mark', .0004, 1)
for k in range(7): box((.006, .0225, .0145), place((.779, (k - 3) * .0248, 1.082)), 'hard', .0022, 2); box((.0006, .009, .0018), place((.7758, (k - 3) * .0248, 1.0835)), 'mark', .0002, 1); box((.006, .0225, .0105), place((.779, (k - 3) * .0248, 1.063)), 'hard', .0022, 2)
# start button, light switch, hazard
lathe([(-.006, 0), (-.006, .013), (-.004, .0145), (.002, .015)], place((.782, D + .255, 1.075)), 'satin', 36); lathe([(-.0065, 0), (-.0065, .0115)], place((.782, D + .255, 1.075)), 'trim', 36); lathe([(-.016, 0), (-.016, .014), (-.013, .016), (0, .0175)], place((.80, D - .225, 1.075)), 'trim', 36)
# ---- console: sides, and what a patrol car carries on it
con = spline([(.80, 0, 1.050), (.70, 0, 1.020), (.60, 0, .985), (.45, 0, .965), (.20, 0, .950), (-.10, 0, .938)], 8)[:, [0, 2]]
sheet([[(x, -.133 if k < 5 else .133, (.36 + (z - .012 - .36) * k / 4) if k < 5 else (z - .012 - (z - .372) * (k - 5) / 4)) for k in range(10)] for x, z in con], 'hard')
sheet([[(x, .133 * math.sin(a), z - .012 * abs(math.sin(a)) ** 6) for a in np.linspace(-math.pi / 2, math.pi / 2, 21)] for x, z in con], 'pad')
R = place((.655, 0, 1.024), ry=-19 + 180); up = lambda x, y=0, h=0: place((x, y, float(np.interp(x, con[::-1, 0], con[::-1, 1])) + h), ry=math.degrees(math.atan2(-(np.interp(x + .01, con[::-1, 0], con[::-1, 1]) - np.interp(x - .01, con[::-1, 0], con[::-1, 1])), .02)))
box((.36, .218, .022), up(.555, 0, .008), 'steel', .003, 2)  # the tray everything is screwed to
def flat(w, h, M, mat): ob = pane(w, h, M @ Matrix.Rotation(math.radians(90), 4, 'Y'), mat); return ob
def unit(x, d):  # one device of the usual width
    M = up(x, 0, .026); box((d, .186, .030), M, 'trim', .004, 3); [lathe([(0, .0032), (.0012, .003), (.0016, 0)], M @ Matrix.Translation((sx * (d / 2 - .007), sy * .098, -.006)) @ Matrix.Rotation(math.radians(-90), 4, 'Y'), 'satin', 14) for sx in (-1, 1) for sy in (-1, 1)]; return M @ Matrix.Translation((0, 0, .0152))
M = unit(.675, .062); flat(.095, .034, M @ Matrix.Translation((.004, 0, .0004)), 'radio'); [lathe([(0, .0100), (.012, .0092), (.013, .008), (.013, 0)], M @ Matrix.Translation((0, s * .074, 0)) @ Matrix.Rotation(math.radians(-90), 4, 'Y'), 'hard', 28) for s in (-1, 1)]; [box((.007, .013, .003), M @ Matrix.Translation((-.021, (k - 2.5) * .0165, .001)), 'hard', .001, 2) for k in range(6)]
M = unit(.595, .080); [box((.015, .021, .005), M @ Matrix.Translation((.022 - r * .020, (k - 3) * .0245, .001)), ('red' if k == 0 else 'blue' if k == 1 else 'hard') if r == 0 else ('amber' if k == 6 and r == 1 else 'hard'), .0015, 2) for r in range(3) for k in range(7)]; [box((.0012, .010, .0006), M @ Matrix.Translation((.022 - r * .020, (k - 3) * .0245, .0037)), 'mark', .0002, 1) for r in range(3) for k in range(7) if not (r == 0 and k < 2)]
M = unit(.505, .070); [lathe([(0, .0125), (.014, .0115), (.0155, .0100), (.0155, 0)], M @ Matrix.Translation((.004, y, 0)) @ Matrix.Rotation(math.radians(-90), 4, 'Y'), 'hard', 30) for y in (-.066, .066)]; [box((.010, .004, .007), M @ Matrix.Translation((.004, (k - 1.5) * .022, .003)), 'satin', .0015, 2) for k in range(4)]; [box((.014, .014, .0012), M @ Matrix.Translation((-.022, (k - 3) * .021, .0004)), 'hard', .0005, 1) for k in range(7)]
for y in (-.055, .055):  # cup holders
    M = up(.385, y, .012) @ Matrix.Rotation(math.radians(-90), 4, 'Y'); lathe([(-.004, .047), (.003, .0465), (.004, .044), (.002, .041), (.0012, .041)], M, 'satin', 44); lathe([(.0015, .0412), (.0010, .036), (.0006, .03), (.0004, 0)], M, 'gap', 44)
box((.30, .21, .055), up(.12, 0, .035), 'vinyl', .022, 6); sheet([[(x, y, z) for y in (-.1055, .1055)] for x, z in ((-.02, .967), (-.02, .969))], 'stitch')
mic = place((.575, -.150, .985), rx=-12); box((.052, .024, .070), mic, 'trim', .009, 4); [box((.030, .0008, .0016), mic @ Matrix.Translation((0, -.0122, .018 - k * .0045)), 'gap', .0003, 1) for k in range(5)]  # microphone on its clip and its coiled lead
t = np.linspace(0, 1, 420); a = t * 2 * math.pi * 30; tube(np.stack([.575 + .10 * t + .006 * np.cos(a), -.150 + .02 * np.sin(math.pi * t) * -1 + .006 * np.sin(a), .950 - .075 * np.sin(math.pi * t) + .03 * t], 1), .0017, 'trim', 6)
# ---- laptop on its arm, turned to the driver
tube([(.46, .165, .62), (.46, .165, .99)], .019, 'steel', 20); lathe([(0, .034), (.012, .034), (.014, .030), (.014, 0)], place((.46, .165, .985)) @ Matrix.Rotation(math.radians(-90), 4, 'Y'), 'trim', 32); tube([(.46, .165, 1.0), (.47, .15, 1.012), (.49, .13, 1.018)], .013, 'steel', 16)
L = place((.50, .130, 1.034), rz=24); box((.235, .300, .024), L, 'trim', .006, 3); box((.250, .315, .007), L @ Matrix.Translation((0, 0, -.015)), 'steel', .003, 2)
for r in range(5):
    for k in range(13): box((.0135, .0165, .0022), L @ Matrix.Translation((.080 - r * .0175, (k - 6) * .0205, .0126)), 'hard', .001, 1)
box((.050, .085, .0010), L @ Matrix.Translation((-.065, 0, .0124)), 'hard', .0004, 1); H = L @ place((.118, 0, .014), ry=16); box((.014, .300, .205), H @ Matrix.Translation((.006, 0, .104)), 'trim', .006, 3); pane(.258, .162, H @ Matrix.Translation((-.0014, 0, .108)), 'laptop'); [lathe([(-.03, 0), (-.03, .007), (.03, .007), (.03, 0)], L @ place((.118, s * .10, .014), rz=90), 'trim', 16) for s in (-1, 1)]
# ---- steering wheel, about its own hub: x along the column, away from the driver
AT = (.6390, -.4690, 1.2028); ax = Vector((-.96129, .00104, .27554)).normalized(); W = Matrix.Translation(AT) @ (Vector((-1, 0, 0)).rotation_difference(ax).to_matrix().to_4x4()); n = 96; ang = np.linspace(0, 2 * math.pi, n, endpoint=False)
thumb = lambda a: .0024 * sum(np.exp(-((a - c + math.pi) % (2 * math.pi) - math.pi) ** 2 / .02) for c in (.42, math.pi - .42)); K = .186
tube([W @ Vector((0, K * math.cos(a), K * math.sin(a) * .985)) for a in ang], [.0158 + thumb(a) for a in ang], 'leather', 18, True, True)
for k in range(150): a = 2 * math.pi * k / 150; q = [W @ Vector((x, (K - .0158 - thumb(a) - .0004) * math.cos(a + d), (K - .0158 - thumb(a) - .0004) * .985 * math.sin(a + d))) for x, d in ((-.002, 0), (-.002, .012), (.002, .022), (.002, .010))]; mesh(q, [(0, 1, 2, 3)], 'stitch', True)
hub = [(1, 0), (.93, .55), (.62, .86), (0, .93), (-.62, .86), (-.93, .55), (-1, 0), (-.86, -.58), (-.45, -.95), (0, -1), (.45, -.95), (.86, -.58)]; ring = spline([(0, y, z) for y, z in hub] + [(0, 1, 0)], 5)[:-1, 1:]; rows = [(-.004, 1.0), (-.018, 1.0), (-.027, .965), (-.031, .90), (-.034, .74), (-.0355, .5), (-.036, .25), (-.036, .02)]
V = [W @ Vector((x, y * .073 * s, z * .062 * s)) for x, s in rows for y, z in ring]; m = len(ring); mesh(V, [(i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j) for i in range(len(rows) - 1) for j in range(m)], 'leather', True)
lathe([(-.0366, .021), (-.0385, .020), (-.0385, 0)], W, 'satin', 48, True, .62); lathe([(-.0386, .0185), (-.0392, .017), (-.0394, 0)], W, 'blue', 48, True, .56)
for s in (-1, 1):  # spokes with a satin frame, and keys on them
    sheet([[W @ Vector((-.020 + .012 * u + .004 * math.cos(v * math.pi), s * (.062 + .116 * u), .004 + v * (.034 - .010 * u))) for v in np.linspace(-1, 1, 9)] for u in np.linspace(0, 1, 10)], 'trim', .012, True)
    box((.006, .062, .044), W @ place((-.0262, s * .108, .006), rz=s * 6), 'satin', .010, 5, True); box((.007, .056, .038), W @ place((-.0275, s * .108, .006), rz=s * 6), 'trim', .008, 5, True)
    for q, e in (((0, .011), (.022, .011)), ((0, -.011), (.022, .011)), ((-.017, 0), (.010, .013)), ((.017, 0), (.010, .013)), ((0, 0), (.012, .008))): box((.005, *e), W @ place((-.0315, s * .108 + q[0], .006 + q[1]), rz=s * 6), 'hard', .002, 2, True); box((.0005, e[0] * .4, .0016), W @ place((-.0342, s * .108 + q[0], .006 + q[1]), rz=s * 6), 'mark', .0002, 1, True)
    sheet([[W @ Vector((-.014 + .012 * u, s * (.020 + .012 * u) + v * .010, -.052 - .122 * u)) for v in np.linspace(-1, 1, 5)] for u in np.linspace(0, 1, 8)], 'satin', .010, True)
lathe([(-.004, .070), (.006, .066), (.05, .052), (.06, .05)], W, 'trim', 40, True)
C = W @ Matrix.Translation((.115, 0, -.006)); box((.13, .115, .100), C, 'hard', .030, 6); box((.10, .13, .004), C, 'gap', .001, 1)
for s, dz in ((-1, .012), (1, .012)): tube([C @ Vector((-.03, s * .05, dz)), C @ Vector((-.032, s * .10, dz + .004)), C @ Vector((-.040, s * .150, dz + .010))], [.0065, .0060, .0085], 'trim', 14); lathe([(-.022, .0085), (-.020, .0095), (.012, .0095), (.016, .007), (.016, 0)], C @ place((-.0425, s * .160, dz + .012), rz=s * 97), 'trim', 20)
tube([C @ Vector((-.02, .05, .03)), C @ Vector((-.055, .12, .07)), C @ Vector((-.065, .175, .075))], [.006, .0055, .006], 'satin', 14); lathe([(-.03, 0), (-.03, .010), (-.02, .0135), (.02, .0125), (.028, .008), (.028, 0)], C @ place((-.066, .195, .077), rz=90), 'trim', 24)  # gear lever on the column, as patrol cars have it
# ---- front seats: cloth between firm sides, seams, posts and head rests
def seat(y0):
    def shell(line, wide, side, mat_mid, mat_side, thick, up):  # line: points along the middle; wide: half widths; side: how far the sides stand up
        L = spline([(a, 0, b) for a, b in line], 6)[:, [0, 2]]; W_ = np.interp(np.linspace(0, 1, len(L)), np.linspace(0, 1, len(wide)), wide); S_ = np.interp(np.linspace(0, 1, len(L)), np.linspace(0, 1, len(side)), side); T = np.gradient(L, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True); N = np.stack([-T[:, 1], T[:, 0]], 1) * up; e = len(L)
        def row(i, u):  # u from -1 to 1 across
            a = abs(u); lift = S_[i] * step(a, .52, .80) * (1 - .55 * step(a, .86, 1)); end = min(i, e - 1 - i) / (e - 1); dome = -.030 * (1 - step(end, 0, .10)) - .012 * step(a, .86, 1) - (.0048 * math.exp(-((a - .56) / .016) ** 2)) - (.0032 * math.exp(-((((i / (e - 1) * 5) % 1) - .5) / .05) ** 2) if a < .55 and .08 < end else 0) + .006 * math.cos(u * 2.6) ; return lift + dome
        U_ = np.unique(np.r_[np.linspace(-1, 1, 65), .54, .56, .58, -.54, -.56, -.58]); g = [[(L[i, 0] + N[i, 0] * row(i, u), y0 + W_[i] * u, L[i, 1] + N[i, 1] * row(i, u)) for u in U_] for i in range(e)]
        k0, k1 = np.searchsorted(U_, -.5601), np.searchsorted(U_, .5601); sheet([r[k0:k1] for r in g], mat_mid); sheet([r[:k0 + 1] for r in g], mat_side); sheet([r[k1 - 1:] for r in g], mat_side)
        rim = [g[i][-1] for i in range(e)] + g[-1][::-1][1:] + [g[i][0] for i in range(e)][::-1][1:] + g[0][1:-1]; c = np.array([(L[:, 0] - N[:, 0] * thick).mean(), y0, (L[:, 1] - N[:, 1] * thick).mean()]); rim = np.array(rim); ni = np.r_[N, np.tile(N[-1], (len(U_) - 1, 1)), N[::-1][1:], np.tile(N[0], (len(U_) - 2, 1))]; off = np.stack([ni[:, 0], 0 * ni[:, 0], ni[:, 1]], 1); mid = rim.mean(0); out_ = rim - mid; out_ -= (out_ * off).sum(1)[:, None] * off; out_ /= np.linalg.norm(out_, axis=1, keepdims=True)
        rows = [rim, rim - off * .010 + out_ * .006, rim - off * thick * .5 + out_ * .012, rim - off * thick * .85 + out_ * .004, rim - off * thick - out_ * .02, rim - off * thick - out_ * .10]; sheet([list(r) + [r[0]] for r in rows], mat_side); m_ = len(rim); last = rows[-1]; mesh(np.vstack([last, last.mean(0)]), [(j, (j + 1) % m_, m_) for j in range(m_)], mat_side)
    shell([(.575, .930), (.50, .962), (.36, .955), (.20, .938), (.06, .930)], [.235, .250, .262, .262, .235], [.018, .034, .040, .040, .03], 'cloth', 'vinyl', .115, 1)
    shell([(.060, .945), (.035, 1.04), (.000, 1.16), (-.050, 1.28), (-.105, 1.375), (-.135, 1.425)], [.235, .262, .262, .245, .205, .165], [.030, .052, .058, .046, .026, .010], 'cloth', 'vinyl', .100, -1)
    [tube([(-.165, y0 + s * .062, 1.40), (-.195, y0 + s * .062, 1.49)], .0065, 'satin', 14) for s in (-1, 1)]; box((.085, .255, .175), place((-.185, y0, 1.535), ry=-17), 'vinyl', .038, 8)
    box((.40, .40, .05), place((.27, y0, .815)), 'hard', .012, 3); [box((.62, .035, .028), place((.27, y0 + s * .19, .76)), 'steel', .004, 2) for s in (-1, 1)]; s = -1 if y0 < 0 else 1
    box((.26, .030, .070), place((.24, y0 + s * .272, .87)), 'hard', .012, 4); box((.10, .012, .018), place((.28, y0 + s * .290, .885)), 'trim', .005, 3); tube([(.05, y0 - s * .275, .82), (.06, y0 - s * .278, .955)], .009, 'trim', 10); box((.022, .030, .062), place((.062, y0 - s * .279, .975), ry=-8), 'trim', .006, 3); box((.003, .014, .010), place((.050, y0 - s * .279, 1.0), ry=-8), 'red', .001, 1)
    sheet([[(x, y0 + s * (.345 - w), z) for w in (-.023, .023)] for x, z in spline([(-.215, 0, .60), (-.225, 0, .95), (-.24, 0, 1.30), (-.25, 0, 1.44)], 8)[:, [0, 2]]], 'belt', .0014)
[seat(y) for y in (D, -D)]
# ---- partition behind them: a steel frame, a panel below, a grid above
for y in (-.70, .70): tube([(-.47, y, .60), (-.47, y, 1.32), (-.485, y * .93, 1.50), (-.49, y * .85, 1.585)], .013, 'steel', 14)
for z, w in ((1.10, .70), (1.585, .60)): tube([(-.475, -w, z), (-.475, w, z)], .012, 'steel', 14)
box((.006, 1.38, .52), place((-.475, 0, .84)), 'steel', .002, 1); tube([(-.475, 0, 1.10), (-.485, 0, 1.585)], .011, 'steel', 14)
for k in range(1, 28): y = -.70 + k * .05; w = .70 - .10 * step(1.585, 1.3, 1.585); tube([(-.475, y, 1.10), (-.487, y * .88, 1.58)], .0016, 'trim', 5)
for k in range(1, 9): z = 1.10 + k * .053; w = .69 - .09 * step(z, 1.25, 1.585); tube([(-.478, -w, z), (-.478, w, z)], .0016, 'trim', 5)
# ---- doors: soft top, arm rest with switches, handle, pocket and speaker
for s in (-1, 1):
    for a, b in ((-.36, .74), (-1.24, -.44)):
        X = np.linspace(a, b, 30); ends = lambda x: step(x, a, a + .03) * (1 - step(x, b - .03, b)); pr = spline([(0, 0, 1.198), (.018, 0, 1.196), (.030, 0, 1.180), (.030, 0, 1.13), (.014, 0, 1.10), (.010, 0, 1.06)], 5)[:, [0, 2]]; sheet([[(x, s * (.817 - d * ends(x)), z) for d, z in pr] for x in X], 'pad'); sheet([[(x, s * (.817 - .0125 * ends(x)), z) for z in np.linspace(1.062, 1.052, 3)] for x in X], 'satin')
        arm = spline([(.004, 0, 1.012), (.046, 0, 1.010), (.062, 0, .998), (.062, 0, .968), (.040, 0, .935), (.004, 0, .915)], 5)[:, [0, 2]]; sheet([[(x, s * (.817 - d * (step(x, a + .02, a + .14) * (1 - step(x, b - .30, b - .12)))), z) for d, z in arm] for x in X], 'vinyl')
        box((.17, .030, .008), place((b - .42, s * .785, 1.0115)), 'trim', .003, 2); [box((.026, .014, .007), place((b - .47 + .034 * k, s * .785, 1.017), ry=-8), 'hard', .002, 2) for k in range(4 if a > -1 and s < 0 else 1)]
        box((.115, .008, .042), place((b - .24, s * .806, 1.085)), 'trim', .010, 4); box((.090, .010, .017), place((b - .235, s * .799, 1.085), rz=s * 5), 'satin', .006, 4)
        box((.52, .034, .105), place(((a + b) / 2 - .02, s * .802, .60)), 'hard', .014, 4); box((.48, .020, .004), place(((a + b) / 2 - .02, s * .796, .6535)), 'gap', .001, 1); box((b - a - .06, .010, .26), place(((a + b) / 2, s * .812, .785)), 'cloth', .010, 3)
        lathe([(-.010, 0), (-.0085, .05), (-.006, .072), (-.004, .078), (.003, .080)], place((b - .17, s * .806, .62), rz=90 if s > 0 else -90), 'hard', 44); [lathe([(-.0098 + .00055 * k, .012 + .012 * k), (-.0108 + .00055 * k, .0145 + .012 * k), (-.0092 + .00055 * k, .017 + .012 * k)], place((b - .17, s * .806, .62), rz=90 if s > 0 else -90), 'gap', 40) for k in range(5)]
    box((.165, .36, .014), place((.345, s * .43, 1.600), ry=16), 'liner', .006, 4); box((.03, .09, .0012), place((.300, s * .43, 1.578), ry=16), 'mark', .0004, 1)
box((.20, .20, .030), place((.20, 0, 1.628), ry=3), 'liner', .012, 4); [box((.05, .055, .004), place((.18, s * .05, 1.612), ry=3), 'mark', .002, 2) for s in (-1, 1)]
# ---- pictures
def grain(n=512):  # leather grain: cells with soft furrows between
    rng = np.random.default_rng(5); P = rng.random((1500, 2)) * n; from scipy.spatial import cKDTree; Q = np.concatenate([P + [i * n, j * n] for i in (-1, 0, 1) for j in (-1, 0, 1)]); X, Y_ = np.meshgrid(np.arange(n) + .5, np.arange(n) + .5); d, _ = cKDTree(Q).query(np.stack([X, Y_], -1), 2); return np.clip((d[..., 1] - d[..., 0]) / 5, 0, 1) ** .7 * 1.5
def weave(n=512): X, Y_ = np.meshgrid(np.arange(n), np.arange(n)); a, b = X * 2 * np.pi / 16, Y_ * 2 * np.pi / 16; o = (X // 8 + Y_ // 8) % 2; return np.where(o, abs(np.sin(a)) * 1.6, abs(np.sin(b)) * 1.6) + np.random.default_rng(2).random((n, n)) * .5
def slopes(h, name): gx, gy = (np.roll(h, -1, a) - np.roll(h, 1, a) for a in (1, 0)); N = np.dstack([-gx * .5, gy * -.5 * -1, np.ones_like(h)]); N /= np.linalg.norm(N, axis=2, keepdims=True); Image.fromarray(((N * .5 + .5) * 255 + .5).astype('u1')).save(f'{HERE}/{name}_N.png')
slopes(grain(), 'grain'); slopes(weave(), 'weave')
import glob; FONT = next((f for f in glob.glob(HERE + '/../../../**/BarlowCondensed-*.ttf', recursive=True) if 'SemiBold' in f or 'Medium' in f), None) or next(iter(glob.glob('/usr/share/fonts/**/DejaVuSans.ttf', recursive=True)))
f = lambda s: ImageFont.truetype(FONT, s * 2)
def picture(name, w, h, draw): im = Image.new('RGB', (w * 2, h * 2), (3, 5, 9)); d = ImageDraw.Draw(im); draw(d, im); glow = im.filter(ImageFilter.GaussianBlur(9)); im = Image.fromarray(np.clip(np.asarray(im, float) + np.asarray(glow, float) * .25, 0, 255).astype('u1')); im.resize((w, h), Image.LANCZOS).save(f'{HERE}/{name}.png')
def tx(d, x, y, s, size, c=(225, 232, 240), a='mm'): d.text((x * 2, y * 2), s, font=f(size), fill=c, anchor=a)
def cluster(d, im):
    for cx, hi, name in ((190, 160, 'mph'), (834, 8, 'x1000')):
        d.arc([(cx - 140) * 2, 30 * 2, (cx + 140) * 2, 310 * 2], 140, 400, (52, 92, 140), 10)
        for k in range(41): a = math.radians(140 + k * 6.5); r0 = 112 if k % 5 == 0 else 124; d.line([(cx + r0 * math.cos(a)) * 2, (170 + r0 * math.sin(a)) * 2, (cx + 132 * math.cos(a)) * 2, (170 + 132 * math.sin(a)) * 2], (230, 236, 242), 5 if k % 5 == 0 else 2)
        for k in range(9): a = math.radians(140 + k * 32.5); tx(d, cx + 92 * math.cos(a), 170 + 92 * math.sin(a), str(hi * k // 8), 22)
        a = math.radians(140 if name == 'mph' else 172); d.line([(cx + 40 * math.cos(a)) * 2, (170 + 40 * math.sin(a)) * 2, (cx + 128 * math.cos(a)) * 2, (170 + 128 * math.sin(a)) * 2], (255, 70, 40), 9); tx(d, cx, 250, name, 18, (130, 150, 172))
    tx(d, 190, 170, '0', 64); tx(d, 834, 170, 'P', 58); tx(d, 512, 70, '72°F   10:42', 24, (170, 186, 204)); tx(d, 512, 150, 'PURSUIT READY', 28); tx(d, 512, 190, '34,218 mi', 24, (150, 166, 184)); [d.rectangle([(420 + k * 19) * 2, 250 * 2, (434 + k * 19) * 2, 266 * 2], (74, 170, 110) if k < 8 else (32, 40, 50)) for k in range(10)]; tx(d, 512, 290, 'FUEL', 18, (130, 150, 172))
def roads(d, x0, y0, x1, y1, seed, dark=(16, 24, 34)):
    d.rectangle([x0 * 2, y0 * 2, x1 * 2, y1 * 2], dark); rng = np.random.default_rng(seed); w, h = x1 - x0, y1 - y0
    d.polygon([(x0 * 2, (y1 - h * .25) * 2), ((x0 + w * .4) * 2, (y1 - h * .12) * 2), ((x0 + w * .5) * 2, y1 * 2), (x0 * 2, y1 * 2)], (18, 44, 66))
    for k in range(9): y = y0 + h * (k + rng.random() * .6) / 9; x = x0 + w * (k + rng.random() * .6) / 9; c = (74, 86, 100) if k % 3 else (150, 132, 78); d.line([x0 * 2, y * 2, x1 * 2, (y + h * .06 * rng.normal()) * 2], c, 5 if k % 3 else 11); d.line([x * 2, y0 * 2, (x + w * .05 * rng.normal()) * 2, y1 * 2], c, 5 if k % 3 else 11)
    d.line([((x0 + w * a) * 2, (y0 + h * b) * 2) for a, b in ((.1, .8), (.35, .72), (.42, .45), (.7, .4), (.86, .1))], (40, 130, 255), 14); cx, cy = (x0 + w * .42) * 2, (y0 + h * .45) * 2; d.polygon([(cx, cy - 26), (cx + 18, cy + 18), (cx, cy + 8), (cx - 18, cy + 18)], (245, 248, 252))
    for x, y in rng.random((60, 2)): x_, y_ = (x0 + 4 + x * (w - 8)) * 2, (y0 + 4 + y * (h - 8)) * 2; y_ < (y1 - h * .3) * 2 and d.rectangle([x_, y_, x_ + 12, y_ + 9], (26, 36, 48))
    d.rectangle([x0 * 2 - 40, y0 * 2, x0 * 2, y1 * 2], (3, 5, 9)); d.rectangle([x1 * 2 + 1, y0 * 2, x1 * 2 + 200, y1 * 2], (3, 5, 9))
def center(d, im):
    roads(d, 0, 52, 560, 512, 4); d.rectangle([1122, 0, 1800, 1024], (9, 13, 20)); tx(d, 60, 27, '10:42', 28); tx(d, 830, 27, '72°F', 28); tx(d, 724, 100, 'NOW PLAYING', 20, (110, 150, 196)); d.rounded_rectangle([632 * 2, 128 * 2, 816 * 2, 300 * 2], 16, (30, 46, 70)); d.ellipse([672 * 2, 162 * 2, 776 * 2, 266 * 2], (58, 92, 140)); d.ellipse([712 * 2, 202 * 2, 736 * 2, 226 * 2], (12, 18, 28)); tx(d, 724, 332, 'City Radio 98.4', 28); d.rectangle([632 * 2, 366 * 2, 816 * 2, 370 * 2], (50, 62, 78)); d.rectangle([632 * 2, 366 * 2, 730 * 2, 370 * 2], (70, 150, 255)); [d.rounded_rectangle([(600 + k * 84) * 2, 420 * 2, (676 + k * 84) * 2, 490 * 2], 14, (22, 30, 42)) for k in range(3)]; [tx(d, 638 + k * 84, 455, t, 20, (180, 194, 210)) for k, t in enumerate(('Audio', 'Phone', 'Nav'))]
def laptop(d, im):
    d.rectangle([0, 0, 2048, 90], (18, 34, 62)); tx(d, 20, 22, 'MOBILE DISPATCH   UNIT 27', 26, a='lm'); tx(d, 1004, 22, '10:42', 26, a='rm'); roads(d, 560, 56, 1010, 460, 8, (20, 28, 38)); rows = [('1  Traffic stop', 'Harbor Rd', (240, 190, 60)), ('2  Welfare check', 'Pine St', (90, 200, 120)), ('3  Noise complaint', 'Lake Ave', (90, 200, 120)), ('2  Collision', 'Route 9', (240, 90, 70)), ('4  Parking', 'Main St', (150, 160, 175)), ('3  Alarm', 'Mill Rd', (240, 190, 60)), ('4  Report', 'Hill St', (150, 160, 175))]
    for k, (a, b, c) in enumerate(rows): d.rectangle([24, (62 + k * 58) * 2, 1080, (112 + k * 58) * 2], (15, 22, 33) if k else (28, 52, 92)); d.rectangle([24, (62 + k * 58) * 2, 38, (112 + k * 58) * 2], c); tx(d, 36, 87 + k * 58, a, 26, a='lm'); tx(d, 524, 87 + k * 58, b, 22, (150, 168, 190), 'rm')
    for k, t in enumerate(('En route', 'On scene', 'Clear', 'Search', 'Messages')): d.rounded_rectangle([(12 + k * 200) * 2, 490 * 2, (202 + k * 200) * 2, 620 * 2], 12, (24, 40, 66)); tx(d, 107 + k * 200, 556, t, 28)
def radio(d, im): d.rectangle([0, 0, 1024, 400], (10, 26, 20)); tx(d, 20, 50, 'DISPATCH 1', 52, (120, 240, 170), 'lm'); tx(d, 20, 125, 'CH 04   ZONE A', 34, (90, 190, 136), 'lm'); [d.rectangle([(430 + k * 14) * 2, (70 - k * 9) * 2, (439 + k * 14) * 2, 80 * 2], (120, 240, 170)) for k in range(5)]
picture('cluster', 1024, 340, cluster); picture('center', 880, 512, center); picture('laptop', 1024, 640, laptop); picture('radio', 512, 184, radio)
# ---- out: per material and mesh, places, slopes and picture places; the grain lies in metres, along the two directions a face shows most of
out, dg = {}, bpy.context.evaluated_depsgraph_get(); total = 0; bins = {}
for ob, mat, wheel in PARTS:
    e = ob.evaluated_get(dg); me = e.to_mesh(); me.calc_loop_triangles(); L = np.empty(len(me.loop_triangles) * 3, 'i4'); me.loop_triangles.foreach_get('loops', L); vi = np.empty(len(me.loops), 'i4'); me.loops.foreach_get('vertex_index', vi); P = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('co', P); P = P.reshape(-1, 3)[vi[L]]
    N = np.array([n.vector for n in me.corner_normals], 'f4')[L]; F = np.repeat(np.cross(P[1::3] - P[::3], P[2::3] - P[::3]), 3, 0); size = np.linalg.norm(F, axis=1); keep = np.repeat(size[::3] > 1e-12, 3)
    if 'pic' in me.uv_layers: U = np.array([d.uv for d in me.uv_layers['pic'].data], 'f4')[L]; U[:, 1] = 1 - U[:, 1]
    else: ax_ = abs(F).argmax(1); U = np.where((ax_ == 0)[:, None], P[:, [1, 2]], np.where((ax_ == 1)[:, None], P[:, [0, 2]], P[:, [1, 0]])) / (.045 if MATS[mat][3] == 'grain' else .038)
    bins.setdefault((mat, wheel), []).append((P[keep], N[keep], U[keep])); e.to_mesh_clear()
for (mat, wheel), z in bins.items():
    P, N, U = (np.concatenate([q[k] for q in z]) for k in range(3)); A = np.c_[P.round(5), N.round(3), U.round(4)]; u, i = np.unique(A, axis=0, return_inverse=True); T = i.reshape(-1, 3); T = T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])]; F = np.cross(u[T[:, 1], :3] - u[T[:, 0], :3], u[T[:, 2], :3] - u[T[:, 0], :3]); T[(F * u[T[:, 0], 3:6]).sum(1) > 0] = T[(F * u[T[:, 0], 3:6]).sum(1) > 0][:, ::-1]; key = f"{'wheel' if wheel else 'body'}.{mat}"; out[key + '.V'] = u.astype('f4'); out[key + '.T'] = T.astype('u4'); total += len(T)
import json; out['materials'] = np.array(json.dumps(MATS)); np.savez_compressed(HERE + '/explorer_cabin.npz', **out); print(total, 'triangles', {k[:-2]: len(v) for k, v in out.items() if k.endswith('.T') and len(v) > 8000}, os.path.getsize(HERE + '/explorer_cabin.npz') // 1024, 'KB', os.path.basename(FONT))
