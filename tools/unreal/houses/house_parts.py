"""What the houses one can walk through are put together from: stairs, balustrades, kitchens, curtains, lights, and everything one can choose, each as a model of its own. house_bodies.py builds the three houses with it, build_houses.py writes them or paints pictures of them.
Metres; Blender's x right, y ahead, z up, as in plan.py. A material called @walls is whatever the owner has chosen for the walls."""
import sys, json, contextlib, time; ARGS = sys.argv[1:]; sys.argv = [sys.argv[0], '/tmp', *ARGS]
from kit import *; import kit, plan, samples as S, garden as G, aquarium as A
from samples import M, LAMPS, PARTS, LOOKS as THEMES
fresh(); PAINT = ARGS[0] == 'paint'; OPT = dict(a.split('=') for a in ARGS if '=' in a)

# ---- keeping book: what is built between `with part(...)` belongs to that part, with its lamps and the scanned things that stand in it
GROUPS = {}; PROPS_, LAMPS_ = [], []; IMAGES = {}; PIX = {}
def T(x, y, z=0., turn=0., scale=1.): return Matrix.Translation((x, y, z)) @ Matrix.Rotation(R(turn), 4, 'Z') @ Matrix.Scale(scale, 4)
def flat(o): # a picture laid on by place: its own measure, before anything is moved
    for s in o.material_slots:
        if s.material and s.material.name in IMAGES and o.type == 'MESH' and 'Own' not in o.data.uv_layers:
            a = IMAGES[s.material.name]; u = o.data.uv_layers.new(name='Own').data; X = o.matrix_world
            for l in o.data.loops: p = X @ o.data.vertices[l.vertex_index].co; u[l.index].uv = ((p.x - a[0]) / (a[2] - a[0]), ((p.z if len(a) > 4 else p.y) - a[1]) / (a[3] - a[1]))
@contextlib.contextmanager
def moved(M_=Matrix(), keep=None):
    bpy.context.view_layer.update(); was = {o.as_pointer() for o in bpy.data.objects}; p, l = len(PROPS_), len(LAMPS_); out = {}; yield out; bpy.context.view_layer.update(); new = [o for o in bpy.data.objects if o.as_pointer() not in was and not o.hide_render]
    for o in list(new):
        if o.type not in ('MESH', 'CURVE', 'FONT') or any(m and m.name.startswith('WaterDepth') for m in o.data.materials) or (keep and not keep(o)): new.remove(o); bpy.data.objects.remove(o, do_unlink=True); continue
        flat(o); o.matrix_world = M_ @ o.matrix_world
    for q in PROPS_[p:]: q['M'] = M_ @ q['M']
    for q in LAMPS_[l:]: q['at'] = M_ @ q['at']; q['way'] = (M_.to_3x3() @ q['way']).normalized(); q['up'] = (M_.to_3x3() @ q['up']).normalized()
    out.update(objs=new, props=PROPS_[p:], lamps=LAMPS_[l:])
@contextlib.contextmanager
def part(name, M_=Matrix(), keep=None):
    with moved(M_, keep) as g: yield
    h = GROUPS.setdefault(name, dict(objs=[], props=[], lamps=[])); [h[k].extend(g[k]) for k in h]
def r_prop(name, x, y, z, turn=0, scale=1., part=None, tilt=(0, 0), sink=0.):
    L_ = scanned(name); part = part % len(L_) if part is not None and len(L_) > 1 else None
    if L_: PROPS_.append(dict(name=name, part=part, M=Matrix.Translation((x, y, z - sink)) @ Matrix.Rotation(R(turn), 4, 'Z') @ Matrix.Rotation(R(tilt[0]), 4, 'X') @ Matrix.Rotation(R(tilt[1]), 4, 'Y') @ Matrix.Scale(scale, 4)))
def r_lamp(x, y, z, sx, sy, power, color=(1, .86, .7), way=(0, 0, -1), seen=False, spread=170): w = Vector(way).normalized(); q = w.to_track_quat('-Z', 'Y'); LAMPS_.append(dict(kind='area', at=Vector((x, y, z)), way=w, up=q @ Vector((1, 0, 0)), sx=sx, sy=sy, power=power, color=color, angle=spread))
def r_spot(x, y, z, power, to=(0, 0, -1), angle=50, color=(1, .84, .66), size=.03): LAMPS_.append(dict(kind='spot', at=Vector((x, y, z)), way=Vector(to).normalized(), up=Vector((1, 0, 0)), sx=size, sy=size, power=power, color=color, angle=angle))
real = dict(prop=kit.prop, lamp=kit.lamp, spot=kit.spot); no = lambda *a, **k: None
for m_ in (kit, S, G, A, sys.modules[__name__]): m_.prop, m_.lamp, m_.spot = r_prop, r_lamp, r_spot
A.many = lambda name, x, y, z, turn, scale, tilt=(0, 0), part=None: r_prop(name, x, y, z, turn, scale, part, tilt); A.ripple_light = no
S.room = S.air = S.sky = S.shoot = S.ground = S.car = S.bay = no; image0 = S.image
def r_image(name, make, rough=.7, glow=0., across=None): IMAGES[name] = across; PIX.setdefault(name, make); return image0(name, make, rough, glow, across)
S.image = r_image; S.CUPS = False
def patch(what, size=.5, many={}): # grass and pebbles: one small piece of ground many times over
    def lay(x0, x1, y0, y1, holes):
        r = random.Random(3)
        for i in range(int((x1 - x0) / size)):
            for j in range(int((y1 - y0) / size)):
                x, y = x0 + (i + .5) * size, y0 + (j + .5) * size
                if any(a - .12 < x < b + .12 and c - .12 < y < d + .12 for a, b, c, d in holes): continue
                PROPS_.append(dict(name=what, part=None, M=T(x, y, 0, 90 * r.randrange(4))))
    return lay
def r_turf(x0, x1, y0, y1, many=9000, high=.05, holes=(), near=None, land=None): patch('Turf')(x0, x1, y0, y1, holes)
def r_pebbles(x0, x1, y0, y1, n, size, m, holes=()): patch('Pebbles' if n > 50000 else 'PebblesFew')(x0, x1, y0, y1, holes)
turf0, pebbles0 = G.turf, G.pebbles; G.turf, G.pebbles = r_turf, r_pebbles; hedge0, ball0 = G.hedge, G.ball
G.hedge = lambda *q, **k: hedge0(*q, **{**k, 'many': 2300, 'size': .05}); G.ball = lambda x, y, r, z=None, many=4200, m=None, size=.042: ball0(x, y, r, z, many, m, size)
OWN_PROPS = dict(Turf=lambda: turf0(-.27, .27, -.27, .27, 2600, .05), Pebbles=lambda: pebbles0(-.25, .25, -.25, .25, 230, .017, G.PEB()), PebblesFew=lambda: pebbles0(-.25, .25, -.25, .25, 34, .02, G.PEB()))
def r_fish(kind, x, y, z, long, turn, pitch=0, bend=0): PROPS_.append(dict(name=f"Fish_{kind}_{str(bend).replace('-', 'm').replace('.', '')}", part=None, M=Matrix.Translation((x, y, z)) @ Matrix.Rotation(R(turn), 4, 'Z') @ Matrix.Rotation(R(-pitch), 4, 'Y') @ Matrix.Scale(long / 1.5, 4))) # each a thing of its own, so that the game can let it swim
A.fish = r_fish
for k_ in ('neon', 'angel', 'discus', 'sun'):
    for b_ in (-1, -.5, -.4, .4, .5, 1): OWN_PROPS[f"Fish_{k_}_{str(b_).replace('-', 'm').replace('.', '')}"] = lambda k_=k_, b_=b_: [setattr(o, 'hide_render', False) or o for o in A.fish_model(k_, b_)]
def r_flames(x0, x1, y, z, h, seed=1, n=None): # three sheets one behind the other; the game's own material makes them burn
    for k in range(3): d = .035 * (k - 1); o = mesh('flames', [(x0, y + d, z), (x1, y + d, z), (x1, y + d, z + h * 1.25), (x0, y + d, z + h * 1.25)], [(0, 1, 2, 3)], mat('HomeFire', glow=(1, .34, .06), power=8)); u = o.data.uv_layers.new(name='Own').data; w = (x1 - x0) / h; [setattr(u[i], 'uv', q) for i, q in enumerate(((k * 3.7, 0), (k * 3.7 + w, 0), (k * 3.7 + w, 1), (k * 3.7, 1)))]
if not PAINT: S.flames = r_flames
land0 = G.land; G.land = lambda *q, n=(500, 300), **k: land0(*q[:6], **k, n=tuple(min(v, 750) for v in (q[6] if len(q) > 6 else n)))
BIG = lambda o: max(o.dimensions) < 19 # not the ground and the walls of the little pictures

# ---- materials that are chosen
BLACKS = dict(sheer='SheerCloth', linen='LinenCloth')
def cloth(kind):
    n = BLACKS[kind]
    if n in bpy.data.materials: return bpy.data.materials[n]
    m, t, b, L, N = S.nodes(n); o = t.nodes['Material Output']; q = N('BsdfTranslucent'); c = (.9, .87, .8, 1) if kind == 'sheer' else (.62, .54, .43, 1); q.inputs[0].default_value = c; b.inputs['Base Color'].default_value = c; b.inputs['Roughness'].default_value = .9; x = N('MixShader'); x.inputs[0].default_value = .5; L(b.outputs[0], x.inputs[1]); L(q.outputs[0], x.inputs[2]); y = x
    if kind == 'sheer': tr = N('BsdfTransparent'); y = N('MixShader'); y.inputs[0].default_value = .45; L(x.outputs[0], y.inputs[1]); L(tr.outputs[0], y.inputs[2])
    L(y.outputs[0], o.inputs[0]); return m
ceilwood = lambda: mat('CeilWood', (.24, .13, .07), .5, scan='teak_veneer', size=2.2, dull=.66, tint=(.8, .72, .66)); night = lambda: mat('Night', (.004, .005, .012), .8); red_ = lambda: mat('ToolRed', (.42, .012, .01), .25, coat=.8)
name_of = {'floor': {'oak': 'boards', 'walnut': 'walnutboards', 'concrete': 'polished'}, 'gfloor': {'black': 'glossblack', 'white': 'glosswhite', 'concrete': 'polished', 'walnut': 'walnutboards'}, 'sofa': {'black': 'blackleather', 'green': 'velvet'}, 'gwalls': {'black': 'graphite', 'slats': 'walnut', 'glass': 'walnut', 'plaster': 'raw'}, 'front': {'white': 'plaster', 'dark': 'graphite', 'wood': 'cedar'}, 'ceiling': {'black': 'dark', 'slats': 'black'}}
def chosen(p, c):
    if p == 'ceiling' and c == 'wood': return ceilwood()
    if p == 'ceiling' and c == 'stars': return night()
    if p == 'curtains': return glass('PaneDim', (.16, .19, .24)) if c == 'dim' else glass('Pane')
    if p == 'pool': return G.mosaic('Tiles' + c, *(((.03, .035, .04), (.09, .10, .11)) if c == 'dark' else ((.50, .68, .68), (.72, .84, .82))))
    q = name_of.get(p, {}).get(c, c); return M(q, q)
SLOTTED = ('walls', 'floor', 'ceiling', 'counter', 'wood', 'sofa', 'curtains', 'front', 'gfloor', 'gwalls', 'pool'); at_ = lambda p: mat('@' + p, (.5, .5, .5)); WALLS, FLOOR, CEIL, COUNTER, WOOD, SOFA, PANE, FRONT, GFLOOR, GWALLS, TILES = map(at_, SLOTTED)

# ---- shared pieces
bk = M('black', ''); dark = M('dark', ''); steel = M('steel', ''); led = M('led', ''); warm = M('warm', ''); white = M('white', ''); conc = M('concrete', ''); leather = M('cognac', ''); pale = M('linen', ''); soft = M('soft', ''); road = mat('HomeDrive', (.2, .2, .2), .8, scan='granite_tile', size=2.2, tint=(.75, .74, .72)); deck = mat('Deck', (.52, .48, .42), .8, scan='marble_01', size=3., dull=.55, tint=(1.05, 1.03, 1.02)); wool = mat('RugWool', (.45, .42, .37), 1, scan='curly_teddy_natural', size=.8, dull=.4, tint=(.75, .72, .68)); brass = mat('Brass', (.7, .45, .2), .25, 1.); WATER = mat('HomeWater', (.02, .16, .2), .02)
def cuts(x0, x1, y0, y1, holes):
    p = plan.Plan(-1); p.floor(x0, x1, y0, y1, 0, holes); return [q[:4] for q in p.floors]
def plate(x0, x1, y0, y1, z0, z1, m, holes=(), round_=0):
    for q in cuts(x0, x1, y0, y1, holes): box(*q, z0, z1, m, round_)
def runs(a, b, holes):
    out = []; q = a
    for u, v in sorted(holes):
        if u > q + .02: out.append((q, u))
        q = v
    if b > q + .02: out.append((q, b))
    return out
def glazed(a, b, at, along, z0, z1, holes=(), pitch=2.4, over=None):
    """A wall of glass with gaps for its doors; over: how high these are."""
    P = lambda q: (q, at) if along == 'x' else (at, q)
    for u, v in runs(a, b, holes): windows(P(u), P(v), z0, z1, max(1, round((v - u) / pitch)), bk, PANE, .05, .1)
    if over:
        for u, v in holes: windows(P(u), P(v), z0 + over, z1, max(1, round((v - u) / pitch)), bk, PANE, .05, .1)
def rails(p, skip=lambda a, b: False):
    """Balustrades wherever the plan has one: glass, and a handrail of brushed steel."""
    for a, b, h in p.rails:
        if skip(a, b) or math.dist(a, b) < .1: continue
        l = math.dist(a[:2], b[:2]); n = max(1, round(l / 1.5)); d = [(q - w) / l for w, q in zip(a[:2], b[:2])]
        for i in range(n):
            f0, f1 = (i + .01) / n, (i + .99) / n; P = [[a[k] + (b[k] - a[k]) * f for k in range(3)] for f in (f0, f1)]; s = .006; V = [(q[0] - d[1] * s * e, q[1] + d[0] * s * e, q[2] + w) for w in (.05, h - .03) for e in (-1, 1) for q in P]; mesh('glass', V, [(0, 1, 5, 4), (3, 2, 6, 7), (4, 5, 7, 6), (0, 4, 6, 2), (1, 3, 7, 5)], PANELS)
        pipe([(*a[:2], a[2] + h), (*b[:2], b[2] + h)], .021, steel, 16); [box(q[0] - .03, q[0] + .03, q[1] - .03, q[1] + .03, q[2] - .02, q[2] + .11, steel, .004) for i in range(n + 1) for q in [[a[k] + (b[k] - a[k]) * i / n for k in range(3)]]]
PANELS = glass('Balustrade')
def stairs(p):
    """Floating steps between two flat steel strings, a line of light under each."""
    for x0, x1, y0, y1, lo, hi, up in p.stairs:
        y_ = up[1] == 'y'; plus = up[0] == '+'; L_ = (y1 - y0) if y_ else (x1 - x0); n = round((hi - lo) / .175); g = L_ / n; F = lambda a, b, u, v: (a, b, u, v) if y_ else (u, v, a, b); w0, w1, o = (x0, x1, y0) if y_ else (y0, y1, x0)
        for i in range(n): f = i if plus else n - 1 - i; z = lo + (hi - lo) * (i + 1) / n; a = o + f * g; box(*F(w0 + .05, w1 - .05, a, a + g + .03), z - .07, z, FLOOR, .008); box(*F(w0 + .2, w1 - .2, a + (.03 if plus else g - .03), a + (.045 if plus else g - .015)), z - .078, z - .07, warm, 0)
        for w in (w0, w1 - .04):
            e = [(o, lo - .12), (o + L_, hi - .12), (o + L_, hi + .06), (o, lo + .06)] if plus else [(o, hi - .12), (o + L_, lo - .12), (o + L_, lo + .06), (o, hi + .06)]; V = [((q, u, v) if y_ else (u, q, v)) for q in (w, w + .04) for u, v in e]; mesh('string', V, [(0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)], dark)
        for s in (0, 1): w = (w0 + .02, w1 - .02)[s]; P = [(o, lo), (o + L_, hi)] if plus else [(o, hi), (o + L_, lo)]; p.rails.append((*[((w, u, v) if y_ else (u, w, v)) for u, v in P], .95))
def ground(p, m=None, skip=()):
    """What cars drive on: each drive of the plan with its soft ends, a kerb of stone at both sides."""
    for i, (x0, x1, y0, y1, z, to, up) in enumerate(p.drives):
        if i in skip: continue
        n = 2 if z == to else 40; E = .18; K = 1 / (1 - E); at = lambda t: z + (to - z) * (K * t * t / (2 * E) if t < E else 1 - K * (1 - t) ** 2 / (2 * E) if t > 1 - E else K * (t - E / 2)); T_ = np.linspace(0, 1, n); f = lambda t: at(t if up == 'x' else 1 - t) if z != to else z
        V = [((x0 + (x1 - x0) * t, y, f(t) + .004 + .002 * i) if up == 'x' else (x, y0 + (y1 - y0) * t, f(t) + .004 + .002 * i)) for t in T_ for y, x in ((y0, x0), (y1, x1))]; mesh('drive', V, [((2 * k, 2 * k + 2, 2 * k + 3, 2 * k + 1) if up == 'x' else (2 * k, 2 * k + 1, 2 * k + 3, 2 * k + 2)) for k in range(n - 1)], m or road, False)
def downlight(x, y, z, power=30, angle=60, to=(0, 0, -1)): disc(x, y, z - .012, .055, .012, bk, 32, .042); disc(x, y, z - .006, .042, .004, led, 24); r_spot(x, y, z - .02, power, to, angle, (1, .9, .78))
def pendant(x, y, z, top, r_=.11, h=.18, power=25): disc(x, y, z, r_, h, brass, 48); disc(x, y, z - .004, r_ * .85, .006, led, 32); pipe([(x, y, z + h), (x, y, top)], .004, bk); r_spot(x, y, z - .02, power, angle=105)
def sofa_(x, y, z, l, turn, m=None, deep=.95): kit.sofa(x, y, z, l, turn, m or SOFA, dark, deep)
def bed(x0, x1, y0, z):
    """The bed, its head at the high y: a low walnut frame, linen, four pillows, a throw, two tables with lamps."""
    w = x1 - x0; box(x0 - .08, x1 + .08, y0 - .05, y0 + 2.3, z + .1, z + .24, WOOD, .01); box(x0 + .1, x1 - .1, y0 + .15, y0 + 2.1, z, z + .1, dark, 0); cushion(x0, x1, y0, y0 + 2.2, z + .24, z + .46, white, .07); cushion(x0 - .03, x1 + .03, y0 - .04, y0 + 1.55, z + .42, z + .56, M('linen', ''), .06); cushion(x0 - .04, x1 + .04, y0 + .1, y0 + .75, z + .50, z + .585, M('gray', ''), .04)
    for i in range(2): q = x0 + w * (.27 + .46 * i); [cushion(q - .36, q + .36, y0 + 1.95 - .16 * k, y0 + 2.17 - .16 * k, z + .46, z + .86 - .08 * k, (white, M('linen', ''))[k], .1) for k in (0, 1)]
    box(x0 - .9, x1 + .9, y0 + 2.34, y0 + 2.42, z, z + 1.5, WOOD, .006); box(x0 - .94, x1 + .94, y0 + 2.29, y0 + 2.45, z + 1.5, z + 1.53, WOOD, .006); [box(q, q + .04, y0 + 2.29, y0 + 2.45, z, z + 1.5, WOOD, .006) for q in (x0 - .94, x1 + .9)]; n = round((w + 1.8) / .24); g = (w + 1.8) / n  # upholstered in front, drawers behind: it stands free, with a way round it
    [cushion(x0 - .9 + i * g + .002, x0 - .9 + (i + 1) * g - .002, y0 + 2.27, y0 + 2.35, z + .47, z + 1.49, M('linen', ''), .03) for i in range(n)]; d_ = (w + 1.8) / 3; [(box(x0 - .9 + i * d_ + .004, x0 - .9 + (i + 1) * d_ - .004, y0 + 2.42, y0 + 2.44, z + .08 + k * .45, z + .52 + k * .45, WOOD, .003), box(x0 - .9 + (i + .5) * d_ - .09, x0 - .9 + (i + .5) * d_ + .09, y0 + 2.44, y0 + 2.455, z + .48 + k * .45, z + .492 + k * .45, brass, .002)) for i in range(3) for k in range(3)]
    box(x0 - .9, x1 + .9, y0 + 2.42, y0 + 2.44, z + 1.44, z + 1.47, warm, 0); r_lamp((x0 + x1) / 2, y0 + 2.5, z + 1.5, w + 1.6, .05, 40, LAMPS['warm'], (0, .4, 1))
    for q in (x0 - .5, x1 + .5): box(q - .27, q + .27, y0 + 1.85, y0 + 2.3, z + .22, z + .42, WOOD, .008); disc(q, y0 + 2.07, z + .42, .07, .02, brass, 32); pipe([(q, y0 + 2.07, z + .42), (q, y0 + 2.07, z + .72)], .008, brass); shade(q, y0 + 2.07, z + .62, .15, .23); r_spot(q, y0 + 2.07, z + .61, 14, angle=130); r_lamp(q, y0 + 2.07, z + .87, .1, .1, 12, LAMPS['warm'], (0, 0, 1))
def kitchen(x0, x1, y, z, h=2.7):
    """The long side of a kitchen, its back at y: tall cupboards at the ends, a lit niche of stone, oven, hob, sink and tap."""
    n = max(4, round((x1 - x0) / .62)); w = (x1 - x0) / n; tall = {0, n - 2, n - 1}; box(x0, x1, y - .6, y, z + .08, z + h, dark, 0); box(x0, x1, y - .55, y, z, z + .08, bk, 0)
    for i in range(n):
        a, b = x0 + i * w + .002, x0 + (i + 1) * w - .002
        for u, v in (((.09, h),) if i in tall else ((.09, .5), (.504, .86), (1.55, h))): box(a, b, y - .625, y - .6, z + u, z + v, WOOD, .002)
        if i in tall: box(b - .05, b - .035, y - .655, y - .625, z + .9, z + 1.7, brass, .003)
    a, b = x0 + w, x1 - 2 * w; box(a, b, y - .65, y, z + .87, z + .91, COUNTER, .003); box(a, b, y - .605, y - .59, z + .91, z + 1.55, COUNTER, 0); box(a, b, y - .62, y - .6, z + 1.53, z + 1.545, warm, 0); r_lamp((a + b) / 2, y - .66, z + 1.5, b - a, .06, 30, LAMPS['warm'], (0, .4, -1)); q = x1 - w * 1.5
    [box(q - w / 2 + .01, q + w / 2 - .01, y - .632, y - .62, z + u, z + u + .56, mat('Oven', (.006, .006, .007), .08), .004) for u in (.78, 1.36)]; [box(q - w / 2 + .05, q + w / 2 - .05, y - .665, y - .65, z + u, z + u + .015, steel, .003) for u in (1.26, 1.84)]; box(a + .5, a + 1.25, y - .60 + .02, y - .12, z + .91, z + .914, mat('Oven', (.006, .006, .007), .08), .001)
    if b - a > 2.2: box(b - 1.1, b - .45, y - .52, y - .15, z + .905, z + .912, steel, .002); tap(b - .78, y - .1, z + .91)
    [prop(k, u, y - .3, z + .91, 30 * i, s) for i, (k, u, s) in enumerate((('ceramic_vase_03', a + .25, .8), ('potted_plant_04', b - .2, .7)))]
def tap(x, y, z): pipe([(x, y, z), (x, y, z + .32), (x, y - .03, z + .37), (x, y - .18, z + .37), (x, y - .21, z + .30)], .013, steel, 16); pipe([(x + .02, y, z + .1), (x + .09, y, z + .13)], .006, steel)
def island(x0, x1, y0, y1, z, stools=(), side=-1):
    box(x0 + .08, x1 - .08, y0 + (.28 if side < 0 else .05), y1 - (.05 if side < 0 else .28), z, z + .87, WOOD, .003); box(x0, x1, y0, y1, z + .87, z + .92, COUNTER, .004); [box(*q, y0, y1, z, z + .87, COUNTER, .004) for q in ((x0, x0 + .05), (x1 - .05, x1))]; prop('ceramic_vase_01', x0 + .5, (y0 + y1) / 2, z + .92, 0)
    for q in stools: s = (y0 - .32) if side < 0 else (y1 + .32); prop('bar_chair_round_01', q, s, z, 20 * q)
def curtain_run(P, z0, z1, holes, inside):
    """The windows from P[0] to P[1]; holes: where doors are, in metres from P[0]; inside: 1 or -1, which side the room is on. Gives each choice its own model."""
    (ax, ay), (bx, by) = P; l = math.dist(*P); M_ = T(ax, ay, 0, math.degrees(math.atan2(by - ay, bx - ax))); y = .17 * inside
    def wave(x0, x1, m, folds, deep): n = max(6, int((x1 - x0) / .02)); V = [(x0 + (x1 - x0) * i / n, y + deep * math.sin(i * (x1 - x0) / n / folds * 2 * math.pi) * (.6 + .4 * math.sin(i * .13)), z) for z in (z0 + .015, z1 - .03) for i in range(n + 1)]; mesh('cloth', V, [(i, i + 1, n + 2 + i, n + 1 + i) for i in range(n)], m, True)
    yield 'sheer', M_, lambda: ([wave(u + .05, v - .05, cloth('sheer'), .14, .035) for u, v in runs(0, l, [(a - .1, b + .1) for a, b in holes])], box(0, l, y - .02, y + .02, z1 - .03, z1, bk, 0))
    yield 'linen', M_, lambda: ([wave(*q, cloth('linen'), .085, .065) for u, v in runs(0, l, [(a - .15, b + .15) for a, b in holes]) for q in ((u + .03, u + min(.7, (v - u) * .22)), (v - min(.7, (v - u) * .22), v - .03))], box(0, l, y - .02, y + .02, z1 - .03, z1, bk, 0))
    def blinds():
        for u, v in runs(0, l, [(a - .1, b + .1) for a, b in holes]):
            n = max(1, round((v - u) / 2.4)); w = (v - u) / n
            for i in range(n): a, b = u + i * w + .06, u + (i + 1) * w - .06; low = z1 - (z1 - z0) * (.62, .45, .55, .5)[i % 4]; V, F = [], []; [(F.extend([[len(V) + q for q in f] for f in ((0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (2, 6, 7, 3))]), V.extend([(x, y + e * .025, z + e * .014 + h) for h in (0, .003) for x, e in ((a, -1), (b, -1), (b, 1), (a, 1))])) for z in np.arange(low, z1 - .05, .045)]; mesh('blind', V, F, M('oak', '')); box(a, b, y - .02, y + .02, low - .03, low - .01, M('oak', ''), .002); box(a, b, y - .03, y + .03, z1 - .05, z1, bk, .002); [box(q - .008, q + .008, y - .027, y - .026, low, z1, white, 0) for q in (a + .3, b - .3)]
    yield 'blinds', M_, blinds
def curtains(house, W):
    for P, z0, z1, holes, inside in W:
        for c, M_, make in curtain_run(P, z0, z1, holes, inside):
            with part(f'{house}_curtains_{c}', M_): make()
def ceilings(house, rooms):
    """rooms: x0 x1 y0 y1 z and holes. Wood slats, and a sky of small stars."""
    for x0, x1, y0, y1, z, holes in rooms:
        plate(x0, x1, y0, y1, z, z + .02, CEIL, holes)
        with part(f'{house}_ceiling_slats'):
            for q in cuts(x0, x1, y0, y1, holes): V, F = [], []; [(F.extend([[len(V) + k for k in f] for f in ((0, 1, 5, 4), (3, 7, 6, 2), (0, 3, 2, 1))]), V.extend([(u, v, w) for v in (q[2], q[3]) for u, w in ((a, z), (a, z - .09), (a + .045, z - .09), (a + .045, z))])) for a in np.arange(q[0] + .03, q[1] - .05, .11)]; F = [[(0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6)][i % 3] for i in range(len(V) // 8 * 3)]; F = [[k + i // 3 * 8 for k in f] for i, f in enumerate(F)]; mesh('slats', V, F, M('oak', ''))
        with part(f'{house}_ceiling_stars'):
            r = random.Random(2); V, F = [], []
            for q in cuts(x0, x1, y0, y1, holes):
                for _ in range(int((q[1] - q[0]) * (q[3] - q[2]) * 15)): x, y, s = q[0] + (q[1] - q[0]) * r.random(), q[2] + (q[3] - q[2]) * r.random(), 2e-3 + .005 * r.random() ** 4; k = len(V); V += [(x + s * math.cos(a), y + s * math.sin(a), z - .003) for a in np.linspace(0, -6.283, 7)[:-1]]; F.append(tuple(range(k, k + 6)))
            mesh('stars', V, F, mat('Star', (0, 0, 0), glow=(.85, .92, 1), power=26))
def garage_walls(house, W, H, z):
    """W: from, to, seen from inside so that the room is on the left of the way."""
    for a, b in W:
        l = math.dist(a, b); M_ = T(*b, z, math.degrees(math.atan2(a[1] - b[1], a[0] - b[0]))); y = -.02 # each wall lies along x, the room towards -y
        with part(f'{house}_body', M_): box(0, l, y, 0, 0, H, GWALLS, 0)
        with part(f'{house}_gwalls_slats', M_): slats(0, l, y - .02, 0, H - .1, M('walnut', ''), bk)
        for c in ('black', 'white'):
            with part(f'{house}_gwalls_{c}', M_): [box(x - .006, x + .006, y - .003, y, 0, H, bk, 0) for x in np.arange(1.3, l - .3, 1.3)]; box(0, l, y - .003, y, H * .62, H * .62 + .01, bk, 0)
        with part(f'{house}_gwalls_glass', M_): windows((0, -.3), (l, -.3), 0, H - .1, max(1, round(l / 2)), bk, glass('Pane'), .05, .08); box(0, l, y - .015, y, H - .3, H - .27, warm, 0); r_lamp(l / 2, -.14, H - .3, l * .95, .08, 22 * l, LAMPS['warm'], (0, .2, -1))
        for c in ('stone', 'slats', 'plaster', 'concrete', 'black', 'white'):
            w = c in ('stone', 'slats', 'plaster')
            if l > 4:
                with part(f'{house}_gwalls_{c}', M_): box(0, l, -.17, -.15, H - .08, H - .05, warm if w else led, 0); box(0, l, -.2, -.17, H - .14, H, dark, 0); r_lamp(l / 2, -.13, H - .1, l * .95, .06, (17 if w else 12) * l, LAMPS['warm' if w else 'day'], (0, .12, -1))
def garage_lights(house, area, z, H, cars, turntables):
    """area: x0 x1 y0 y1; cars: where they stand (x, y, along y?); H: the ceiling."""
    x0, x1, y0, y1 = area; h = z + H; tube = mat('Tube', (0, 0, 0), glow=(1, .97, .94), power=11); day = LAMPS['day']; every = lambda k: [q for i, q in enumerate(cars) if i % k == 0]; box_ = lambda x, y, a, b, q0, q1, m, r=0: box(x - a, x + a, y - b, y + b, q0, q1, m, r)
    with part(f'{house}_glights_softbox'):
        for x, y, along in cars: a, b = (.75, 2.2) if along else (2.2, .75); box_(x, y, a, b, h - .15, h - .14, mat('Panel', (0, 0, 0), glow=(1, .97, .94), power=4), 0); box_(x, y, a + .05, b + .05, h - .14, h - .06, bk, .004); r_lamp(x, y, h - .17, a * 2, b * 2, 105, day)
        for x, y in turntables: disc(x, y, h - .2, 2.6, .1, mat('Panel'), 96, 2.3); disc(x, y, h - .21, 2.64, .15, bk, 96, 2.6); disc(x, y, h - .21, 2.3, .15, bk, 96, 2.26); r_lamp(x, y, h - .24, 4, 4, 210, day)
    with part(f'{house}_glights_hexagons'):
        V, F = [], []; w = .017; done = set()
        for i in range(int((x1 - x0) / .9) + 1):
            for j in range(int((y1 - y0) / 1.04) + 1):
                x, y = x0 + .7 + i * .9, y0 + .7 + j * 1.04 + (i % 2) * .52
                if x > x1 - .6 or y > y1 - .6: continue
                P = [(x + .6 * math.cos(R(60 * k)), y + .6 * math.sin(R(60 * k))) for k in range(6)]
                for k in range(6):
                    a, b = P[k], P[(k + 1) % 6]; key = (round((a[0] + b[0]) * 5), round((a[1] + b[1]) * 5))
                    if key in done: continue
                    done.add(key); d = ((b[0] - a[0]) / .6, (b[1] - a[1]) / .6); n = (-d[1] * w, d[0] * w); j_ = len(V); V += [(q[0] + s * n[0], q[1] + s * n[1], h - e) for e in (.05, .085) for q in (a, b) for s in (-1, 1)]; F += [[j_ + u for u in f] for f in ((4, 5, 7, 6), (0, 4, 6, 2), (1, 3, 7, 5))]
        mesh('hex', V, F, tube); nx, ny = max(1, round((x1 - x0) / 7)), max(1, round((y1 - y0) / 7)); [r_lamp(x0 + (i + .5) * (x1 - x0) / nx, y0 + (j + .5) * (y1 - y0) / ny, h - .12, 5.5, 5.5, 330, day) for i in range(nx) for j in range(ny)]
    with part(f'{house}_glights_lines'):
        n = max(3, round((y1 - y0) / 2.2)); [(box(x0 + .3, x1 - .3, y - .03, y + .03, h - .05, h - .01, tube, 0)) for y in np.linspace(y0 + 1, y1 - 1, n)]; nx = max(1, round((x1 - x0) / 10)); [r_lamp(x0 + (i + .5) * (x1 - x0) / nx, y, h - .08, (x1 - x0) / nx * .95, .5, 210, day) for i in range(nx) for y in np.linspace(y0 + 2, y1 - 2, 3)]
    with part(f'{house}_glights_rings'):
        for i, (x, y, along) in enumerate(cars): e = 1.05 if i % 2 else 1.3; pipe([(x + e * math.cos(t), y + e * math.sin(t), h - .45) for t in np.linspace(0, 6.283, 72)[:-1]], .028, tube, loop=True); [pipe([(x + e * math.cos(t), y + e * math.sin(t), h - .45), (x + e * math.cos(t), y + e * math.sin(t), h)], .003, bk) for t in (0, 2.09, 4.19)]; r_lamp(x, y, h - .5, 2, 2, 95, day)
        for x, y in turntables: [pipe([(x + e * math.cos(t), y + e * math.sin(t), h - q) for t in np.linspace(0, 6.283, 96)[:-1]], .032, tube, loop=True) for e, q in ((2.4, .4), (1.6, .7), (.9, 1.0))]; r_lamp(x, y, h - .5, 3.6, 3.6, 200, day)
    with part(f'{house}_glights_spots'):
        for x, y, along in cars + [(x, y, True) for x, y in turntables]:
            for u in (-1, 1): a, b = (x + .9 * u, y - 2.2) if along else (x - 2.2, y + .9 * u); disc(a, b, h - .22, .06, .2, bk, 24); disc(a, b, h - .223, .05, .003, led, 24); r_spot(a, b, h - .25, 150, (x - a, y - b, -(H - .9)), 44, (1, .92, .82))
    with part(f'{house}_glights_tubes'):
        nx, ny = max(1, round((x1 - x0) / 3)), max(2, round((y1 - y0) / 3))
        for i in range(nx):
            for j in range(ny):
                x, y = x0 + (i + .5) * (x1 - x0) / nx, y0 + (j + .5) * (y1 - y0) / ny; box_(x, y, .75, .09, h - .36, h - .3, steel, .004); [pipe([(x - .72, y + s * .045, h - .385), (x + .72, y + s * .045, h - .385)], .018, tube) for s in (-1, 1)]; [pipe([(x + s * .6, y, h - .3), (x + s * .6, y, h)], .005, bk) for s in (-1, 1)]
                if (i + j) % 2 == 0: r_lamp(x, y, h - .41, 1.5, .25, 125, day)
    with part(f'{house}_glights_runway'):
        for x, y, along in cars:
            for s in (-1.18, 1.18): [disc(*((x + s, y + q) if along else (x + q, y + s)), z + .003, .045, .008, mat('Run', (0, 0, 0), glow=(.35, .7, 1), power=40), 20) for q in np.arange(-2.4, 2.5, .6)]; box_(*((x + s * .93, y, .012, 2.5) if along else (x, y + s * .93, 2.5, .012)), z + .002, z + .006, tube, 0)
        for x, y in turntables: disc(x, y, z + .034, 2.9, .006, tube, 96, 2.87)
        [r_lamp(x, y, h - .1, 2, 3, 46, day) for x, y, _ in every(2)]
def garage_door(house, w, H):
    """One leaf of six, its lower edge at 0, its outer face towards -y."""
    h = H / 6; g = .004
    with part(f'{house}_gdoor_glass'): windows((-w, 0), (w, 0), g, h - g, max(2, round(w * 2 / 1.35)), bk, glass('Pane'), .05, .06)
    with part(f'{house}_gdoor_black'): box(-w, w, -.03, .03, g, h - g, M('graphite', ''), .004); [box(-w, w, -.034, -.028, z - .004, z + .004, bk, 0) for z in (h / 2,)]
    with part(f'{house}_gdoor_wood'): box(-w, w, 0, .03, g, h - g, bk, 0); n = round(2 * w / .16); [box(-w + i * 2 * w / n + .003, -w + (i + 1) * 2 * w / n - .003, -.035, 0, g, h - g, M('cedar', ''), .003) for i in range(n)]
    with part(f'{house}_gdoor_hidden'): box(-w, w, -.035, .03, .001, h - .001, FRONT, 0)
def slider(name, half, H):
    """One of the two leaves of a glass door, its middle at 0."""
    with part(name): windows((-half / 2, 0), (half / 2, 0), .02, H - .03, 1, bk, glass('Pane'), .045, .05); s = half / 2 - .09; [pipe([(s, e * .05, .85), (s, e * .05, 1.35)], .011, brass) for e in (-1, 1)]

# ---- things one chooses, the same in every house: the wall behind them at y = 0, the room towards -y
KINDS = ('fire', 'chairs', 'feature', 'featurewide', 'art', 'bench', 'lounge', 'cups', 'garden', 'sign', 'plants', 'rug', 'letters', 'logos')
def choices(only=None):
    """only: some of KINDS, so that several can be built at the same time."""
    on = lambda k: not only or k in only
    for c in PARTS['fire'] if on('fire') else ():
        if c == 'none': continue
        with part(f'fire_{c}'):
            p0 = S.prop; S.prop = no; S.fire(c); S.prop = p0
    for c in PARTS['chairs'] if on('chairs') else ():  # one chair, looking to -y
        with part(f'chairs_{c}', T(.75 if c != 'bucket' else .62, 1.35, -.02) if c != 'wire' else T(-.72, 1.35, -.02), keep=lambda o: BIG(o) and o.dimensions.x < 3): S.chairs(c)
        GROUPS[f'chairs_{c}']['props'] = [q for q in GROUPS[f'chairs_{c}']['props'] if 'table' not in q['name']]; pick(f'chairs_{c}')
    for wide, name in ((3.2, 'feature'), (5.2, 'featurewide')):
        if not on(name): continue
        for c in PARTS['feature']:
            if c == 'aquarium' and OPT.get('no') == 'aquarium': continue
            with part(f'{name}_{c}'):
                p0 = S.prop; S.prop = lambda n, *a, **k: None if n == 'modern_coffee_table_02' else p0(n, *a, **k); S.feature(c, wide, 3.45); S.prop = p0; r_lamp(0, -.16, 3.42, wide * 1.9, .06, 26 * wide, LAMPS['warm'], (0, .1, -1)) if c not in ('slats', 'onyx', 'aquarium') else None
                if c in ('stone', 'slats', 'marble'): h = .3; box(-2.4, 2.4, -.5, -.05, h, h + .34, WOOD, .008); box(-2.38, 2.38, -.48, -.1, h - .02, h, warm, 0); box(-1.45, 1.45, -.1, -.05, .95, 2.58, mat('Screen', (.004, .004, .005), .12), .006); prop('ceramic_vase_02', -2., -.28, h + .34, 0); prop('bronze_whale_statue', 1.9, -.28, h + .34, 30, .8)
    for c in PARTS['art'] if on('art') else ():
        if c == 'none': continue
        with part(f'art_{c}'):
            p0 = S.prop; S.prop = no; S.art(c); S.prop = p0
            if c != 'neon': [r_spot(x, -1.1, 3.2, 26, (0, .9, -1.4), 50, (1, .92, .82)) for x in (-1.3, 0, 1.3)]
    for c in ('steel', 'black', 'red', 'engine', 'wheels') if on('bench') else ():
        with part(f'bench_{c}', keep=lambda o: BIG(o) and not (o.dimensions.x > 7)):
            e0 = S.engine; S.engine = no; S.bench(c); S.engine = e0
    if on('bench'):
        with part('engine'): S.engine(0, 0, 0)
    for c in ('leather', 'simulator', 'pool', 'arcade', 'trophies') if on('lounge') else ():
        with part(f'lounge_{c}', keep=lambda o: BIG(o) and not (o.dimensions.x > 7)): S.lounge(c)
    if on('cups'): # what can stand on the wall of trophies, each by itself, and the little plate before each place
        import cups
        for k in cups.KINDS:
            for m in cups.METALS:
                with part(f'cup_{k}_{m}'): cups.cup(k, m)
        with part('cup_plate'): cups.label()
    for c in PARTS['garden'] if on('garden') else ():
        with part(f'garden_{c}', keep=lambda o: not (o.dimensions.x > 17.5)):
            S.garden(c); box(-8, 8, -5.9, 5., -.2, -.03, S.SOIL() if c in ('olive', 'desert') else S.UNDER() if c != 'japan' else M('gravel', ''), 0)
        g = GROUPS[f'garden_{c}']; g['props'] = [q for q in g['props'] if q['M'].translation.y < 5.05]
    if on('sign'):
        with part('sign_route', keep=lambda o: BIG(o) and not (o.dimensions.x > 7)): S.sign('route')
    for k in range(5) if on('plants') else ():  # few: two of them; many: all; olive and palms: three
        for c, L_ in dict(few=(('potted_plant_01', 0, 1.2), ('pachira_aquatica_01', .4, 1.6)), many=(('potted_plant_01', 0, 1.3), ('pachira_aquatica_01', .4, 1.7), ('calathea_orbifolia_01', .4, 1.4), ('potted_plant_02', 0, 1.25), ('fern_02', .4, 1.1)), olive=(('island_tree_02', .43, .34),) * 3, palms=(('palm', .38, 1),) * 3).items():
            if k >= len(L_): continue
            n, up, s = L_[k]
            with part(f'plants_{c}{k}'):
                if up: S.pot(0, 0, .24, .42)
                S.palm(0, 0, .38, 1.2 + .25 * k, 13, .95, .045, k + 2) if n == 'palm' else prop(n, 0, 0, up, 70 * k, s, 0 if n in ('pachira_aquatica_01', 'calathea_orbifolia_01', 'fern_02') else None)
    A_ = (-1.5, -1., 1.5, 1.); rm = {'wool': lambda: mat('Wool', (.6, .55, .48), 1, scan='curly_teddy_natural', size=.55, dull=.4, tint=(1.05, 1, .93), relief=1.4), 'silk': lambda: S.velvet('Silk', (.3, .31, .33)), 'persian': lambda: r_image('Persian', S.persian, .95, 0, A_), 'lines': lambda: r_image('Lines', S.stripes, .95, 0, A_), 'track': lambda: r_image('TrackRug', S.trackrug, .95, 0, A_)}
    if on('letters'): letters()
    if on('logos'): logos()
    for c, f in rm.items() if on('rug') else ():
        with part(f'rug_{c}'): box(-1.5, 1.5, -1, 1, .001, .025 if c == 'wool' else .012, f(), .005)
WIDTHS = {}  # how far one letter pushes on the next, for letters one metre in size
def letters(): # the name on the wall, in steel with a light behind it or as neon, and on the little plates: every sign one can type, an em of a metre high
    def one(text, **k):
        c = bpy.data.curves.new('n', 'FONT'); c.body = text; c.size = 1; c.font = bpy.data.fonts.load(S.FONT, check_existing=True); c.resolution_u = 5; [setattr(c, q, v) for q, v in k.items() if q != 'm']; k.get('m') and c.materials.append(k['m']); o = bpy.data.objects.new('n', c); bpy.context.scene.collection.objects.link(o); o.rotation_euler = (R(90), 0, 0); return o
    def wide(text): o = one(text); bpy.context.view_layer.update(); w = o.dimensions.x; bpy.data.objects.remove(o); return w
    h = wide('HH'); WIDTHS[32] = round(wide('H H') - h, 4); halo = mat('Halo', (0, 0, 0), glow=(1, .72, .42), power=22); tube = mat('NeonSign', (0, 0, 0), glow=(1, .25, .05), power=7); ink = M('white', '')
    for n in range(33, 127):
        c = chr(n); WIDTHS[n] = round(wide('H' + c + 'H') - h, 4)
        with part(f'steel{n}'): one(c, extrude=.027, bevel_depth=.004, m=steel).location = (0, -.13, 0); one(c, m=halo).location = (0, -.07, 0)
        with part(f'neon{n}'): one(c, fill_mode='NONE', bevel_depth=.028, m=tube).location = (0, -.08, 0)
        with part(f'ink{n}'): one(c, m=ink)
def logos(only=None): # the shop's logo beside its name, a metre across, in the same steel and the same neon: tools/unreal/shop_logos.py draws them
    halo = mat('Halo', (0, 0, 0), glow=(1, .72, .42), power=22); tube = mat('NeonSign', (0, 0, 0), glow=(1, .25, .05), power=7)
    for k, L in enumerate(json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'plate', 'shop_logos.json'))), 1):
        if only is not None and k != only: continue
        def one(m, **q):
            c = bpy.data.curves.new('n', 'CURVE'); c.dimensions = '2D'; c.fill_mode = 'BOTH'; [setattr(c, a, v) for a, v in q.items()]; c.materials.append(m)
            for r in [r for p in L['pieces'] for r in p]: l = c.splines.new('POLY'); l.points.add(len(r) - 1); l.points.foreach_set('co', [v for x, y in r for v in (x, y, 0, 1)]); l.use_cyclic_u = True
            o = bpy.data.objects.new('n', c); bpy.context.scene.collection.objects.link(o); o.rotation_euler = (R(90), 0, 0); return o
        with part(f'logosteel{k}'): one(steel, extrude=.027, bevel_depth=.004).location = (0, -.13, 0); one(halo).location = (0, -.07, 0)
        with part(f'logoneon{k}'): one(tube, fill_mode='NONE', bevel_depth=.016).location = (0, -.08, 0)
def named(text, logo): # the same put together for a picture, as Homes/Dress.cpp does it: three quarters of a metre, no wider than five
    letters(); logos(logo); g = lambda n: GROUPS[n]['objs']
    for style in ('steel', 'neon'):
        w = sum(WIDTHS[ord(c)] for c in text); room = 1.17 if logo else 0; s = min(.75, (4.2 if logo else 5) / w); at = (-w + room) / 2 * s
        with part(f'letters_{style}'):
            def put(name, x, z, k):
                for o in g(name): c = o.copy(); bpy.context.scene.collection.objects.link(c); c.matrix_world = T(x, 0, 1.35 + z, 0, k) @ o.matrix_basis
            if logo: put(f'logo{style}{logo}', at - .695 * s, .35 * s, .95 * s)
            for c in text: c != ' ' and put(f'{style}{ord(c)}', at, 0, s); at += WIDTHS[ord(c)] * s
def pick(name): # of a pair of chairs the one that ended up at 0
    g = GROUPS[name]; far = [o for o in g['objs'] if math.hypot(*o.matrix_world.translation.xy) > .5]; [(g['objs'].remove(o), bpy.data.objects.remove(o, do_unlink=True)) for o in far]; g['props'] = [q for q in g['props'] if math.hypot(*q['M'].translation.xy) < .5]
    turn = {'wire': -25, 'lounge': 25, 'shell': 25, 'bucket': 22}[name.split('_')[1]]; X = T(0, 0, 0, turn); [setattr(o, 'matrix_world', X @ o.matrix_world) for o in g['objs']]; [q.__setitem__('M', X @ q['M']) for q in g['props']]
def movers():
    with part('LiftPosts'): # a lift's posts and motor stand, the ramps move
        for i in (-1, 1): [(box(i * 1.38 - .06, i * 1.38 + .06, j * 1.5 - .07, j * 1.5 + .07, 0, 2.35, dark, .008), box(i * 1.38 - .13, i * 1.38 + .13, j * 1.5 - .14, j * 1.5 + .14, 0, .015, dark, .003), box(i * 1.38 - i * .062 - .004, i * 1.38 - i * .062 + .004, j * 1.5 - .025, j * 1.5 + .025, .1, 2.3, steel, 0)) for j in (-1, 1)]
        box(-1.56, -1.44, -1.42, -1.1, .9, 1.35, red_(), .01); box(-1.57, -1.55, -1.33, -1.19, 1.15, 1.28, mat('Screen', (.004, .004, .005), .12), .003); pipe([(-1.5, -1.5, .9), (-1.5, -1.5, .2), (-1.42, -1.5, .1)], .014, bk)
    with part('LiftDeck'): # 0 is where the tires stand
        for i in (-1, 1): box(i * .78 - .25, i * .78 + .25, -2.45, 2.45, -.11, 0, steel, .01); [box(i * .78 - .25, i * .78 + .25, e - .02, e + .02, 0, .05, dark, .004) for e in (-2.43, 2.43)]; [box(i * .78 - .22, i * .78 + .22, y, y + .012, 0, .005, dark, 0) for y in np.arange(-2.2, 2.2, .1)]
        for j in (-1, 1): box(-1.33, 1.33, j * 1.5 - .06, j * 1.5 + .06, -.16, -.03, dark, .008)
    with part('Turntable'): disc(0, 0, 0, 2.95, .03, GFLOOR, 128); disc(0, 0, 0, 3.0, .034, steel, 128, 2.95); [box(-2.9, 2.9, q - .003, q + .003, .03, .0315, dark, 0) for q in (-.9, .9)]
    with part('TurntableRing'): disc(0, 0, 0, 3.08, .012, led, 128, 3.04); disc(0, 0, 0, 3.04, .02, dark, 128, 3.0)
    with part('Stage'): box(-1.15, 1.15, -2.55, 2.55, 0, .012, GFLOOR, .003); [box(*q, 0, .016, led, 0) for q in ((-1.19, -1.16, -2.59, 2.59), (1.16, 1.19, -2.59, 2.59), (-1.16, 1.16, -2.59, -2.56), (-1.16, 1.16, 2.56, 2.59))]
    with part('PlateStand'): # the text lies on it, 0 in the middle of the plate's face
        box(-.24, .24, -.13, .13, 0, .02, steel, .006); box(-.2, .2, -.03, -.01, .02, .12, bk, .004); o = box(-.27, .27, -.13, .13, -.012, 0, M('graphite', ''), .004); o.data.transform(Matrix.Translation((0, -.02, .16)) @ Matrix.Rotation(R(32), 4, 'X'))

