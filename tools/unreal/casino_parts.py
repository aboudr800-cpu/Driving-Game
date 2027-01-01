"""Builds the casino in Blender's own language: tables, chairs, wheel, cards and chips, the hall with its bar and cash desk, the way in, and the house from outside. Paints pictures of it, and writes it for Unreal.
    pip install bpy numpy          (Python 3.13), or run it inside Blender 5
    python tools/unreal/casino_parts.py paint <folder of what lies on the tables, from unreal/Tests/Felt.cpp> <folder for the pictures> [blackjack roulette poker room bar door outside ...] [size=1280x720] [rays=64]
    python tools/unreal/casino_parts.py write unreal/Import/Casino        .rmesh files (see car_parts.py), casino_parts.json: what each is made of, what stands where, every lamp
After casino_surfaces.py. Metres. casino/room.json is the plan. The tables' own measure is that of Net/Felt.cpp (x right, y up, z towards the players), the house's own is the same with z towards the road, and so are all numbers here: change both. Blender's is x, -z, y; an .rmesh has -z ahead, x to the right, y up."""
import bpy, bmesh, json, math, os, random, struct, sys, numpy as np
from math import sin, cos, pi, radians, hypot, atan2
from mathutils import Matrix, Vector
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE)); ART = os.path.join(HERE, 'casino'); SURF = os.path.join(ROOT, 'unreal', 'Import', 'Casino'); ARGS = [a for a in sys.argv[1:] if '=' not in a]; OPT = dict(a.split('=') for a in sys.argv[1:] if '=' in a); PAINT = ARGS[0] == 'paint'; LIES, OUT, VIEWS = (ARGS[1], ARGS[2], ARGS[3:]) if PAINT else (None, ARGS[1], [])
TOP = .92; B = lambda x, y, z: (x, -z, y); bpy.ops.wm.read_factory_settings(use_empty=True); SCENE = bpy.context.scene; PICS = {}; ROOM = json.load(open(os.path.join(ART, 'room.json'))); LOOKS = {}; LAMPS = []; THINGS = []; luck = random.Random(5)

# ---- What things are made of. A picture lies on the metres of a thing (across, along) or, for what is printed, once on the whole of it (cs = 1, 1)
def pic(path):
    if path not in PICS: PICS[path] = bpy.data.images.load(path)
    return PICS[path]
class Mat:
    def __init__(s, name, color=(.5, .5, .5), rough=.5, metal=0., coat=0., sheen=0., art=None, surf=None, size=(1, 1), bump=1., glow=0., own=None, spec=.5, leaf=False, glass=False):
        """art: a printed picture of casino/; surf: a picture of casino_surfaces.py, `size` metres across and along; own: does its roughness count (then rough says how much rougher)."""
        s.name = name; own = bool(surf) if own is None else own; colour_too = surf and os.path.exists(f'{SURF}/T_Ca{surf}_C.png'); LOOKS[name] = dict(color=color, rough=rough, metal=metal, coat=coat, art=art, surf=surf, size=size, bump=bump, glow=glow, own=own, picture=bool(colour_too), leaf=leaf, glass=glass, sheen=sheen)
        s.m = bpy.data.materials.new(name); s.m.use_nodes = True; t = s.m.node_tree; p = t.nodes['Principled BSDF']; I = p.inputs; N = t.nodes.new; L = t.links.new
        for k, v in {'Roughness': rough, 'Metallic': metal, 'Coat Weight': coat, 'Coat Roughness': .08, 'Sheen Weight': sheen, 'Specular IOR Level': spec, 'Base Color': (*color, 1)}.items(): I[k].default_value = v
        if glass: I['Transmission Weight'].default_value = .93; I['IOR'].default_value = 1.05
        if glow: I['Emission Color'].default_value = (*color, 1); I['Emission Strength'].default_value = glow
        c = None
        def at(sx, sy): m = N('ShaderNodeMapping'); m.inputs['Scale'].default_value = (sx, sy, 1); L(N('ShaderNodeUVMap').outputs[0], m.inputs[0]); return m.outputs[0]
        if art: c = N('ShaderNodeTexImage'); c.image = pic(os.path.join(ART, art + '.jpg')); c.interpolation = 'Cubic'
        elif colour_too: c = N('ShaderNodeTexImage'); c.image = pic(f'{SURF}/T_Ca{surf}_C.png'); L(at(1 / size[0], 1 / size[1]), c.inputs[0])
        if c: x = N('ShaderNodeMix'); x.data_type = 'RGBA'; x.blend_type = 'MULTIPLY'; x.inputs[0].default_value = 1; L(c.outputs[0], x.inputs[6]); x.inputs[7].default_value = (*color, 1); L(x.outputs[2], I['Base Color']); glow and L(x.outputs[2], I['Emission Color'])
        if surf:
            q = N('ShaderNodeTexImage'); q.image = pic(f'{SURF}/T_Ca{surf}_M.png'); q.image.colorspace_settings.name = 'Non-Color'; L(at(1 / size[0], 1 / size[1]), q.inputs[0]); a = N('ShaderNodeSeparateColor'); L(q.outputs[0], a.inputs[0]); i = N('ShaderNodeMath'); i.operation = 'SUBTRACT'; i.inputs[0].default_value = 1; L(a.outputs[1], i.inputs[1]); j = N('ShaderNodeCombineColor'); L(a.outputs[0], j.inputs[0]); L(i.outputs[0], j.inputs[1]); j.inputs[2].default_value = 1; k = N('ShaderNodeNormalMap'); k.inputs[0].default_value = bump; L(j.outputs[0], k.inputs[1]); L(k.outputs[0], I['Normal'])
            if own: w = N('ShaderNodeMath'); w.operation = 'MULTIPLY'; w.use_clamp = True; w.inputs[1].default_value = rough * 2; L(a.outputs[2], w.inputs[0]); L(w.outputs[0], I['Roughness'])
WOOD = dict(surf='Walnut', size=(.6, 2.4), bump=.6, coat=.5); WALNUT = Mat('Walnut', (.62, .60, .60), .42, **WOOD); PANEL = Mat('Panel', (1.05, 1.0, .98), .50, **WOOD); BRASS = Mat('Brass', (.86, .60, .27), .2, 1.); STEEL = Mat('Steel', (.72, .72, .73), .24, 1.); BLACK = Mat('Black', (.012, .012, .013), .25, coat=.4); MIRROR = Mat('Mirror', (.86, .85, .82), .03, 1.)
SKIN = dict(surf='Leather', size=(.16, .16), bump=.8, coat=.10); HIDE = Mat('Hide', (.040, .023, .017), .48, **SKIN); SEAT = Mat('Seat', (.150, .020, .024), .46, **SKIN); TAN = Mat('Tan', (.29, .120, .048), .47, **SKIN)
NERO = Mat('Nero', (1, 1, 1), .5, surf='MarbleDark', size=(1.6, 1.6), coat=.3); CREAM = Mat('Cream', (1, 1, 1), .5, surf='MarbleLight', size=(1.6, 1.6), coat=.3); STONE = Mat('Stone', (1, 1, 1), .55, surf='Stone', size=(2.4, 2.4)); GRANITE = Mat('Granite', (2.2, 2.1, 2.0), .9, surf='MarbleDark', size=(1.1, 1.1)); BRONZE = Mat('Bronze', (.105, .068, .038), .36, .9)
PLASTER = Mat('Plaster', (.62, .51, .37), .52, surf='Plaster', size=(1.5, 1.5)); DAMASK = Mat('Damask', (.085, .020, .026), .5, surf='Cloth', size=(.06, .06), sheen=.3); CEIL = Mat('Ceiling', (.36, .30, .23), .55, surf='Plaster', size=(1.5, 1.5)); VELVET = Mat('Velvet', (.13, .008, .016), .8, surf='Cloth', size=(.05, .05), sheen=.7); SILK = Mat('Silk', (.20, .012, .018), .34, surf='Cloth', size=(.03, .03), bump=.3, sheen=.6, own=False, spec=.6); CHROME = Mat('Chrome', (.62, .63, .66), .10, 1.); SLOT = Mat('SlotGlass', (1, 1, 1), .12, art='slot_glass', coat=.8, glow=.85); REELS = Mat('Reels', (1, 1, 1), .35, art='slot_reels', glow=.55); FORTUNE = Mat('Fortune', (1, 1, 1), .3, art='prize_wheel', coat=.6, glow=.12); TILE = Mat('Tile', (1, 1, 1), .4, art='tiles', glow=3.); CASH = Mat('CashScreen', (1, 1, 1), .16, art='cash_screen', coat=.8, glow=1.5); INKS = Mat('SlotKeys', (1, 1, 1), .22, art='slot_keys', coat=.7, glow=.55); BRUSHED = Mat('Brushed', (.56, .55, .54), .34, 1.); KEYS = [Mat('Key%d' % i, c, .3, glow=.75) for i, c in enumerate(((1., .05, .02), (1., .60, .16), (.05, .42, 1.)))]; GLOWS = [Mat('Trim%d' % i, c, glow=1.5) for i, c in enumerate(((1., .045, .015), (1., .42, .06), (.03, .36, 1.)))]; CARPET = Mat('Carpet', (1, 1, 1), .5, art='carpet', surf='Pile', size=(.22 / 1.05, .22 / 1.05), sheen=.3, own=False); CARPET.m.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value = .97; RUNNER = Mat('Runner', (.20, .012, .018), .97, surf='Pile', size=(.22, .22), sheen=.3, own=False)
FELTS = {k: Mat('Felt_' + k, (1, 1, 1), .93, art='felt_' + k, surf='Cloth', size=q, sheen=.35, own=False, spec=.2) for k, q in dict(blackjack=(.025, .039), poker=(.024, .0444), roulette=(.02, .043), craps=(.0214, .0455)).items()}; CARD = Mat('Card', (1, 1, 1), .33, art='cards', coat=.25); CHIP = Mat('Chip', (1, 1, 1), .42, art='chips', coat=.06); RING = Mat('Ring', (1, 1, 1), .3, art='wheel_numbers', coat=.5); PAINTINGS = Mat('Paintings', (1, 1, 1), .6, art='paintings'); IVORY = Mat('Ivory', (.9, .87, .8), .16, coat=.6)
DICE = Mat('Dice', (.42, .006, .010), .07, coat=1.); RUBBER = Mat('Rubber', (.012, .045, .080), .62); SCREEN = Mat('Screen', (.10, .32, .60), .2, coat=.8, glow=3.); POCKETS = [Mat('PocketGreen', (.01, .16, .05), .3, coat=.4), Mat('PocketRed', (.36, .008, .012), .3, coat=.4), Mat('PocketBlack', (.010, .010, .011), .3, coat=.4)]
SHADE = Mat('Shade', (1., .74, .42), glow=2.2); COVE = Mat('Cove', (1., .70, .40), glow=9.); BULB = Mat('Bulb', (1., .72, .38), glow=26.); LETTER = Mat('Letter', (1., .62, .28), glow=5.); CRYSTAL = Mat('Crystal', (1., .80, .54), .05, glow=.8, coat=1.); PANE = Mat('Pane', (.85, .9, .88), .02, glass=True); LEAF = Mat('Leaf', (.045, .085, .022), .5, leaf=True); SOIL = Mat('Soil', (.03, .02, .013), .95)
DRINKS = [Mat('Drink%d' % i, c, .06, coat=1.) for i, c in enumerate(((.10, .030, .004), (.008, .030, .010), (.17, .17, .15), (.040, .006, .004), (.22, .10, .014)))]; LABEL = Mat('Label', (.72, .66, .52), .7)

# ---- Shapes. Points are given in the measure of the table or the house. Without a picture place of its own, a face takes it from its metres, the grain along the longest side
def mesh(name, P, F, mat, uv=None, smooth=True, group=None, Q=None, grain=None):
    # A level sheet that one looks down on (felt, a disc, an inlay) has to face up: Unreal leaves out what faces away, Blender's own pictures do not. Ceilings and undersides stay as they are.
    if F and not name.startswith(('Under', 'Up', 'Ceil', 'Card', 'Back', 'Face')) and max(p[1] for p in P) < 4:
        way = [sum(P[f[i]][2] * P[f[(i + 1) % len(f)]][0] - P[f[i]][0] * P[f[(i + 1) % len(f)]][2] for i in range(len(f))) / 2 for f in F]
        if max(way) < 1e-12 and max(p[1] for p in P) - min(p[1] for p in P) < .02 and sum(way) < -1e-6: print('faces up now:', group.name if group else '', name, round(-sum(way), 4)); F = [tuple(f[::-1]) for f in F]
    me = bpy.data.meshes.new(name); me.from_pydata([B(*p) for p in P], [], F); me.materials.append(mat.m); l = me.uv_layers.new(name='UVMap')
    if uv: [setattr(l.data[i], 'uv', uv(me.loops[i].vertex_index, f.index)) for f in me.polygons for i in f.loop_indices]
    else:
        Q = np.array(Q if Q is not None else P, 'f8'); long = int(np.ptp(Q, 0).argmax()) if grain is None else grain; ou, ov = luck.random() * 9, luck.random() * 9
        for f in me.polygons:
            v = Q[list(f.vertices)]; n = np.abs(np.cross(v[1] - v[0], v[2] - v[0])) if len(v) < 4 else np.abs(np.cross(v[2] - v[0], v[3] - v[1])); k = int(n.argmax()); a, b = [j for j in range(3) if j != k]; a, b = (b, a) if a == long else (a, b)
            for i in f.loop_indices: q = Q[me.loops[i].vertex_index]; l.data[i].uv = (q[a] + ou, q[b] + ov)
    if smooth: me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
    me.validate(); me.update(); o = bpy.data.objects.new(name, me); (group or SCENE.collection).objects.link(o); return o
def bevel(o, w, n=3, angle=35):
    m = o.modifiers.new('b', 'BEVEL'); m.width = w; m.segments = n; m.limit_method = 'ANGLE'; m.angle_limit = radians(angle); o.modifiers.new('w', 'WEIGHTED_NORMAL').weight = 100; return o
def lathe(name, prof, mat, at=(0, 0, 0), n=64, group=None):
    """prof: (radius, height) from below to above."""
    P = [(at[0] + r * sin(2 * pi * i / n), at[1] + y, at[2] + r * cos(2 * pi * i / n)) for i in range(n) for r, y in prof]; k = len(prof); F = [(i * k + j, (i + 1) % n * k + j, (i + 1) % n * k + j + 1, i * k + j + 1) for i in range(n) for j in range(k - 1)]; run = np.r_[0, np.cumsum([hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(prof, prof[1:])])]; R = max(r for r, _ in prof); off = luck.random()
    def uv(v, f): i, j = v // k, v % k; i = n if i == 0 and f // (k - 1) == n - 1 else i; return (run[j] + off, i / n * 2 * pi * R + off)
    return mesh(name, P, F, mat, uv, group=group)
def sweep(name, path, prof, mat, closed=False, group=None):
    """prof: (outwards, height), carried along the path of (x, z), which runs so that outside is on its right seen from above."""
    n, k = len(path), len(prof); P = []; run = [0.]
    for i, (x, z) in enumerate(path):
        a, b = (path[(i - 1) % n], path[(i + 1) % n]) if closed else (path[max(0, i - 1)], path[min(n - 1, i + 1)]); dx, dz = b[0] - a[0], b[1] - a[1]; l = hypot(dx, dz) or 1; nx, nz = dz / l, -dx / l; P += [(x + nx * o, y, z + nz * o) for o, y in prof]; e = path[(i + 1) % n]; run.append(run[-1] + hypot(e[0] - x, e[1] - z))
    m = n if closed else n - 1; F = [(i * k + j, i * k + (j + 1) % k, (i + 1) % n * k + (j + 1) % k, (i + 1) % n * k + j) for i in range(m) for j in range(k)]; across = np.r_[0, np.cumsum([hypot(prof[(j + 1) % k][0] - q[0], prof[(j + 1) % k][1] - q[1]) for j, q in enumerate(prof)])]; sides = m * k
    if not closed: F += [tuple(range(k))[::-1], tuple((n - 1) * k + j for j in range(k))]
    def uv(v, f):
        i, j = v // k, v % k
        if f < sides: i = n if i == 0 and f // k == n - 1 else i; j = k if j == 0 and f % k == k - 1 else j
        return (across[j], run[i])
    o = mesh(name, P, F, mat, uv, group=group); b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.recalc_face_normals(b, faces=b.faces); b.to_mesh(o.data); b.free(); o.modifiers.new('e', 'EDGE_SPLIT').split_angle = radians(50); return o
def box(name, mid, size, mat, w=.004, group=None, turn=0, grain=None):
    x, y, z = (v / 2 for v in size); c, s = cos(turn), sin(turn); Q = [(a * x, b * y, e * z) for a in (-1, 1) for b in (-1, 1) for e in (-1, 1)]; o = mesh(name, [(mid[0] + p[0] * c + p[2] * s, mid[1] + p[1], mid[2] - p[0] * s + p[2] * c) for p in Q], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], mat, group=group, smooth=bool(w), Q=Q, grain=grain); return bevel(o, w) if w else o
def flat(name, path, y, mat, uv=None, group=None): return mesh(name, [(x, y, z) for x, z in path], [tuple(range(len(path)))], mat, uv and (lambda v, f: uv(path[v][0], path[v][1])), False, group)
def tube(name, points, r, mat, n=10, group=None):
    P = []; pts = [np.array(p, 'f8') for p in points]
    for i, p in enumerate(pts): d = pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]; d /= np.linalg.norm(d); a = np.cross(d, (0, 1, 0) if abs(d[1]) < .9 else (1, 0, 0)); a /= np.linalg.norm(a); b = np.cross(d, a); P += [tuple(p + r * (cos(2 * pi * j / n) * a + sin(2 * pi * j / n) * b)) for j in range(n)]
    o = mesh(name, P, [(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j) for i in range(len(pts) - 1) for j in range(n)] + [tuple(range(n))[::-1], tuple((len(pts) - 1) * n + j for j in range(n))], mat, group=group); b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.recalc_face_normals(b, faces=b.faces); b.to_mesh(o.data); b.free(); o.modifiers.new('e', 'EDGE_SPLIT').split_angle = radians(50); return o
def group(name): return bpy.data.collections.new(name)
def put(g, x, z, turn=0, y=0, into=None): o = bpy.data.objects.new(g.name, None); o.instance_type = 'COLLECTION'; o.instance_collection = g; o.location = B(x, y, z); o.rotation_euler = (0, 0, turn); (into or SCENE.collection).objects.link(o); return o
def stand(g, x, z, turn=0, y=0, tag=None): THINGS.append([g.name, x, y + LEVEL, z, turn, tag]); return put(g, x, z, turn, y) # a thing of the house, for the picture and for Unreal
oval = lambda a, b, n=128, x=0, z=0: [(x + a * sin(2 * pi * i / n), z + b * cos(2 * pi * i / n)) for i in range(n)][::-1]
def rounded(x0, x1, z0, z1, r, n=10): return [(cx + r * cos(radians(a0 + 90 * i / n)), cz + r * sin(radians(a0 + 90 * i / n))) for cx, cz, a0 in ((x1 - r, z1 - r, 0), (x0 + r, z1 - r, 90), (x0 + r, z0 + r, 180), (x1 - r, z0 + r, 270)) for i in range(n + 1)][::-1]
PAD = [(.004, TOP - .004), (.012, TOP + .016), (.030, TOP + .031), (.056, TOP + .036), (.084, TOP + .030), (.106, TOP + .012), (.114, TOP - .012), (.106, TOP - .034), (.084, TOP - .046), (.010, TOP - .046)] # the soft edge one leans on
def pedestal(g, x, z, r=.17): lathe('Foot', [(r * 1.9, 0), (r * 1.92, .03), (r * 1.75, .055), (r * 1.2, .075), (r * .82, .13), (r * .66, .24), (r * .72, .42), (r * .92, .56), (r * .80, .66), (r * 1.1, .74), (r * 1.7, .80), (r * 1.7, .86)], WALNUT, (x, 0, z), group=g); lathe('FootRing', [(r * 1.93, .004), (r * 1.98, .012), (r * 1.98, .030), (r * 1.93, .038)], BRASS, (x, 0, z), group=g); lathe('Collar', [(r * .86, .655), (r * .93, .665), (r * .93, .680), (r * .86, .690)], BRASS, (x, 0, z), group=g)

def blackjack():
    g = group('Blackjack'); C = -.42; arc = [(sin(radians(a)), C + cos(radians(a))) for a in range(-90, 91, 2)]; path = [(-1, -.55)] + arc + [(1, -.55)]; flat('Felt', path[::-1], TOP, FELTS['blackjack'], lambda x, z: ((x + 1.2) / 2.4, 1 - (z + .6) / (1840 / 1200)), g); back = path[::-1]
    sweep('Rail', back, PAD, HIDE, group=g); sweep('Trim', back, [(.088, TOP - .046), (.118, TOP - .046), (.120, TOP - .052), (.120, TOP - .060), (.088, TOP - .060)], BRASS, group=g); sweep('Apron', back, [(.0, TOP - .060), (.100, TOP - .060), (.092, TOP - .085), (.070, TOP - .100), (.066, TOP - .165), (.050, TOP - .180), (.0, TOP - .180)], WALNUT, group=g)
    box('Back', (0, TOP - .088, -.565), (2.2, .184, .05), WALNUT, .008, g); flat('Under', path, TOP - .17, WALNUT, group=g)
    for x in (-.46, .46): pedestal(g, x, -.08)
    # the dealer's tray, sunk into the edge, with every sort of chip lying on its side; the shoe; and the box for played cards
    box('TrayRim', (0, TOP + .004, -.487), (.60, .014, .112), BRASS, .004, g); box('TrayIn', (0, TOP + .0085, -.487), (.585, .008, .098), BLACK, .003, g); return g
def shoe(g, x, z, turn): # the box the cards come out of
    for d in (-.040, .040): box('ShoeSide', (x + d * cos(turn), TOP + .052, z - d * sin(turn)), (.006, .104, .30), BLACK, .002, g, turn)
    box('ShoeFloor', (x, TOP + .008, z), (.080, .012, .30), BLACK, .002, g, turn); box('ShoeLid', (x - .03 * sin(turn), TOP + .100, z - .03 * cos(turn)), (.082, .008, .22), BLACK, .003, g, turn); box('ShoeEdge', (x + .148 * sin(turn), TOP + .030, z + .148 * cos(turn)), (.086, .006, .012), BRASS, .002, g, turn); box('ShoeCards', (x, TOP + .046, z), (.066, .062, .24), IVORY, .001, g, turn)
def discard(g, x, z): box('BinBase', (x, TOP + .004, z), (.088, .008, .112), BLACK, .003, g); [box('BinSide', (x + d, TOP + .034, z), (.004, .062, .10), BLACK, .0015, g) for d in (-.040, .040)]; box('BinBack', (x, TOP + .034, z - .052), (.084, .062, .004), BLACK, .0015, g)
def poker():
    g = group('Poker'); a, b = 1.22, .62; flat('Felt', oval(a + .01, b + .01)[::-1], TOP, FELTS['poker'], lambda x, z: ((x + 1.25) / 2.5, 1 - (z + .675) / 1.35), g); sweep('Rail', oval(a, b), PAD, HIDE, True, g); sweep('Trim', oval(a, b), [(.088, TOP - .046), (.118, TOP - .046), (.121, TOP - .053), (.118, TOP - .060), (.088, TOP - .060)], BRASS, True, g)
    sweep('Apron', oval(a, b), [(-.02, TOP - .060), (.100, TOP - .060), (.092, TOP - .085), (.070, TOP - .100), (.066, TOP - .165), (.050, TOP - .180), (-.02, TOP - .180)], WALNUT, True, g); flat('Under', oval(a, b), TOP - .17, WALNUT, group=g)
    for x in (-.62, .62): pedestal(g, x, 0, .19)
    box('Slot', (.20, TOP + .002, -.42), (.075, .004, .10), BLACK, .001, g); return g
def roulette():
    g = group('Roulette'); path = rounded(-1.47, 1.40, -.60, .62, .16); flat('Felt', path[::-1], TOP, FELTS['roulette'], lambda x, z: ((x + 1.5) / 3, 1 - (z + .7) / 1.4), g); path = path[::-1]; sweep('Rail', path, [(o * .82, y) for o, y in PAD], HIDE, True, g); sweep('Trim', path, [(.070, TOP - .046), (.098, TOP - .046), (.101, TOP - .053), (.098, TOP - .060), (.070, TOP - .060)], BRASS, True, g)
    sweep('Apron', path, [(-.02, TOP - .060), (.082, TOP - .060), (.076, TOP - .085), (.055, TOP - .100), (.050, TOP - .185), (.036, TOP - .200), (-.02, TOP - .200)], WALNUT, True, g); flat('Under', path[::-1], TOP - .19, WALNUT, group=g)
    for x in (-.98, 0, .95): pedestal(g, x, 0, .165)
    X = -1.02; lathe('Bowl', [(.36, TOP), (.408, TOP + .002), (.417, TOP + .030), (.417, TOP + .086), (.411, TOP + .096), (.400, TOP + .098), (.393, TOP + .092), (.391, TOP + .072), (.380, TOP + .064), (.352, TOP + .043), (.336, TOP + .032), (.334, TOP + .002)], WALNUT, (X, 0, 0), 128, g); lathe('BowlRim', [(.3905, TOP + .0725), (.3915, TOP + .078), (.3895, TOP + .0835)], BRASS, (X, 0, 0), 128, g)
    for i in range(8): # the diamonds the ball strikes
        a = 2 * pi * i / 8; r, t = .363, (.018, .006) if i % 2 else (.006, .018); c, s = cos(a), sin(a); at = lambda u, v, h: (X + s * (r + v) + c * u, TOP + .0515 + v * .75 + h, c * (r + v) - s * u); mesh('Diamond', [at(-t[0], 0, 0), at(0, -t[1], 0), at(t[0], 0, 0), at(0, t[1], 0), at(0, 0, .007)], [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)], BRASS, group=g, smooth=False)
    return g
def craps():
    """A tub: the felt lies between walls, which the dice have to touch, with a soft rail round the top to lean on. The pit is Felt::PitX by PitZ."""
    g = group('Craps'); path = rounded(-1.385, 1.385, -.645, .645, .20, 16); h = .15; flat('Felt', path[::-1], TOP, FELTS['craps'], lambda x, z: ((x + 1.4) / 2.8, 1 - (z + .66) / 1.32), g); path = path[::-1]; sweep('Wall', path, [(-.004, TOP - .002), (-.004, TOP + h), (.05, TOP + h), (.05, TOP - .002)], RUBBER, True, g); sweep('Rail', path, [(o * .82 + .012, y + h) for o, y in PAD], HIDE, True, g)
    sweep('Trim', path, [(.070, TOP + h - .046), (.110, TOP + h - .046), (.113, TOP + h - .053), (.110, TOP + h - .060), (.070, TOP + h - .060)], BRASS, True, g); sweep('Side', path, [(.0, TOP + h - .060), (.090, TOP + h - .060), (.084, TOP + h - .085), (.066, TOP + h - .105), (.066, TOP - .20), (.080, TOP - .215), (.080, TOP - .245), (.050, TOP - .260), (.0, TOP - .260)], WALNUT, True, g); sweep('Line', path, [(.064, TOP - .115), (.070, TOP - .112), (.070, TOP - .104), (.064, TOP - .101)], BRASS, True, g); flat('Under', path[::-1], TOP - .25, WALNUT, group=g)
    P, F = [], []
    for e in (-1, 1): # the rubber at both ends, all small pyramids, which throws the dice back any way it likes
        for i in range(27):
            for j in range(3): z, y, a = (i - 13) * .032, TOP + .030 + j * .036, .0145; x = e * 1.381; k = len(P); P += [(x, y - a, z), (x, y, z - a), (x, y + a, z), (x, y, z + a), (x - e * .013, y, z)]; F += [(k + q, k + (q + 1) % 4, k + 4) if e < 0 else (k + (q + 1) % 4, k + q, k + 4) for q in range(4)]
    mesh('Studs', P, F, RUBBER, None, False, g); [pedestal(g, x, 0, .19) for x in (-.80, .80)]
    [box('Shelf', (0, .655, e * .70), (1.9, .022, .11), WALNUT, .006, g) for e in (1,)]; [box('Bracket', (x, .625, .665), (.02, .05, .10), BRASS, .003, g) for x in (-.8, 0, .8)]
    return g
def one_die(): # its middle at 0, 0, 0: the one on top, the six below, the two in front, the five behind, the three on the right, the four on the left
    g = group('OneDie'); a = .019; b = box('Die', (0, 0, 0), (a, a, a), DICE, .0016, g); P, F = [], []; d = a * .25; h = a / 2 + .00012; dots = {1: [(0, 0)], 2: [(-1, -1), (1, 1)], 3: [(-1, -1), (0, 0), (1, 1)], 4: [(-1, -1), (1, -1), (-1, 1), (1, 1)], 5: [(-1, -1), (1, -1), (0, 0), (-1, 1), (1, 1)], 6: [(-1, -1), (1, -1), (-1, 0), (1, 0), (-1, 1), (1, 1)]}
    for n, (o, u, v) in {1: ((0, 1, 0), (1, 0, 0), (0, 0, -1)), 6: ((0, -1, 0), (1, 0, 0), (0, 0, 1)), 2: ((0, 0, 1), (1, 0, 0), (0, 1, 0)), 5: ((0, 0, -1), (-1, 0, 0), (0, 1, 0)), 3: ((1, 0, 0), (0, 0, -1), (0, 1, 0)), 4: ((-1, 0, 0), (0, 0, 1), (0, 1, 0))}.items():
        for p, q in dots[n]: k = len(P); P += [tuple(o[i] * h + u[i] * (p * d + .00185 * cos(t)) + v[i] * (q * d + .00185 * sin(t)) for i in range(3)) for t in (2 * pi * j / 16 for j in range(16))]; F.append(tuple(range(k, k + 16)))
    mesh('Pips', P, F, IVORY, None, False, g); return g
def puck(): # its middle at 0, 0, 0: ON, white, on one side; OFF, black, on the other
    g = group('OnOff'); lathe('On', [(0, 0), (.041, 0), (.041, .0055), (.0395, .007), (0, .007)], IVORY, n=64, group=g); lathe('Off', [(0, -.007), (.0395, -.007), (.041, -.0055), (.041, 0), (0, 0)], BLACK, n=64, group=g); lathe('Band', [(.0405, -.0008), (.0418, -.0005), (.0418, .0005), (.0405, .0008)], BRASS, n=64, group=g)
    for t, up, m in (('ON', 1, BLACK), ('OFF', -1, IVORY)):
        n = len(g.objects); letters(g, t, 0, -.0125, 0, .036 if up > 0 else .032, .0004, m, m, FONT, 1.02)
        for o in list(g.objects)[n:]: o.rotation_euler = (-pi / 2 if up > 0 else pi / 2, 0, 0); o.location = (0, 0, .0071 * up)
    return g
def rotor():
    """The part that turns: its middle is at 0, 0; field i of the numbers lies clockwise from the front."""
    g = group('Rotor'); n = 37; k = 4; m = n * k; ang = lambda i: -2 * pi * i / m; ring = lambda r, y, i: (r * sin(ang(i)), TOP + y, r * cos(ang(i)))
    P = [q for i in range(m + 1) for q in (ring(.285, .024, i), ring(.333, .031, i))]; mesh('Numbers', P, [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(m)], RING, lambda v, f: (v // 2 / m, v % 2), group=g)
    cols = POCKETS
    for i in range(n):
        q = [ring(r, y, i * k + j) for j in range(k + 1) for r, y in ((.285, .024), (.284, .010), (.236, .008), (.232, .026))]; mesh('Pocket', q, [(j * 4 + a, j * 4 + a + 1, j * 4 + a + 5, j * 4 + a + 4) for j in range(k) for a in range(3)], cols[0 if i == 0 else 1 if i % 2 else 2], group=g, smooth=False); a = ang(i * k); mid = .259; box('Fret', (mid * sin(a), TOP + .018, mid * cos(a)), (.0018, .017, .052), BRASS, 0, g, a)
    lathe('RingEdge', [(.2835, .0235), (.2845, .0262), (.2860, .0245)], BRASS, (0, TOP, 0), 128, g); lathe('Cone', [(.234, .025), (.228, .030), (.17, .046), (.10, .063), (.060, .070), (.052, .070)], WALNUT, (0, TOP, 0), 96, g); lathe('Inlay', [(.196, .0402), (.190, .0420), (.188, .0420), (.182, .0438)], BRASS, (0, TOP, 0), 96, g)
    lathe('Turret', [(.056, .068), (.058, .074), (.040, .080), (.022, .094), (.017, .115), (.026, .128), (.030, .138), (.018, .152), (.012, .165), (.018, .176), (.019, .184), (.012, .194), (0, .197)], BRASS, (0, TOP, 0), 48, g)
    for i in range(4): a = pi / 2 * i + .4; box('Arm', (.045 * sin(a), TOP + .137, .045 * cos(a)), (.009, .009, .09), BRASS, .003, g, a); lathe('Knob', [(0, -.011), (.008, -.008), (.011, 0), (.008, .008), (0, .011)], BRASS, (.094 * sin(a), TOP + .137, .094 * cos(a)), 20, g)
    return g
def chair():
    """Its middle at 0, 0, whoever sits there looks to -z."""
    g = group('Chair'); s = box('Seat', (0, .645, 0), (.47, .10, .47), SEAT, .04, g); s.modifiers['b'].segments = 6; box('Frame', (0, .585, 0), (.45, .04, .45), WALNUT, .008, g); P = []; n = 16; rows = 11; LOW, TALL = .652, .480; lean = lambda u, v: .222 + .060 * v - .050 * u * u
    for sg in (0, 1): # the back: bent round whoever sits there, thicker in the middle; it begins behind the seat, so that no light falls between the two
        for j in range(rows):
            v = j / (rows - 1); y = LOW + TALL * v
            for i in range(n + 1): u = i / n * 2 - 1; w = .236 * (1 + .06 * v); thick = .034 * (1 - abs(u) ** 6 * .75) * (1 - abs(2 * v - 1) ** 8 * .7) * (1 + .22 * max(0, 1 - ((v - .36) / .22) ** 2) * (1 - u * u)); lift = -.035 * u * u * v ** 3; P.append((u * w, y + lift, lean(u, v) + (thick * .55 if sg else -thick)))
    k = n + 1; h = rows * k; F = [(a, a + 1, a + k + 1, a + k) for j in range(rows - 1) for i in range(n) for a in [j * k + i]] + [(h + a, h + a + k, h + a + k + 1, h + a + 1) for j in range(rows - 1) for i in range(n) for a in [j * k + i]]; edge = [i for i in range(n)] + [j * k + n for j in range(rows - 1)] + [(rows - 1) * k + i for i in range(n, 0, -1)] + [j * k for j in range(rows - 1, 0, -1)]; F += [(edge[i], h + edge[i], h + edge[(i + 1) % len(edge)], edge[(i + 1) % len(edge)]) for i in range(len(edge))]; o = mesh('BackRest', P, F, SEAT, group=g); m = o.modifiers.new('s', 'SUBSURF'); m.levels = m.render_levels = 1
    for x in (-1, 1):
        for z in (-1, 1): q = [(.188 * x + a, .57, .182 * z + b) for a, b in ((-.019, -.019), (.019, -.019), (.019, .019), (-.019, .019))] + [(.225 * x + a, 0, .220 * z + b) for a, b in ((-.012, -.012), (.012, -.012), (.012, .012), (-.012, .012))]; bevel(mesh('Leg', q, [(0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)], WALNUT, group=g), .003); lathe('Cap', [(.018, 0), (.018, .035), (.016, .038)], BRASS, (.224 * x, 0, .219 * z), 20, g)
        tube('Post', [(.165 * x, .575, .212), (.165 * x, .62, .226)] + [(.165 * x, LOW + TALL * v, lean(.69, v) + .020 + .004) for v in (.06, .2, .35, .5, .62)], .0115, WALNUT, 12, g); tube('PostEnd', [(.165 * x, LOW + TALL * v, lean(.69, v) + .024) for v in (.615, .645)], .0125, BRASS, 12, g); box('Rung', (.212 * x, .24, 0), (.016, .022, .40), WALNUT, .004, g)
    tube('Piping', [(u * .232, LOW + TALL - .004 - .035 * u * u, lean(u, 1) - .008) for u in np.linspace(-.97, .97, 15)], .0042, SEAT, 8, g)
    box('FootRail', (0, .27, -.206), (.41, .020, .020), BRASS, .008, g); box('RungBack', (0, .30, .204), (.40, .022, .016), WALNUT, .004, g); return g
def chip(i):
    g = group(f'Chip{i}'); r, h, n = .0195, .0033, 40; prof = [(0, 0), (r * .985, 0), (r, h * .15), (r, h * .85), (r * .985, h), (0, h)]; P = [(a * sin(2 * pi * j / n), y, a * cos(2 * pi * j / n)) for j in range(n) for a, y in prof]; k = 6; F = [(j * k + a, (j + 1) % n * k + a, (j + 1) % n * k + a + 1, j * k + a + 1) for j in range(n) for a in range(k - 1)]; H = 1344
    def uv(v, f):
        a, j = v % k, v // k
        if f % (k - 1) == 2: jj = j if not (j == 0 and f // (k - 1) == n - 1) else n; return (jj / n, 1 - (1024 + i * 32 + (6 if a == 3 else 26)) / H)
        x, y, z = P[v]; return ((i % 5 + .5 + x / r * .497) / 5, 1 - (i // 5 * 512 + 256 + z / r * 254) / H)
    mesh('Chip', P, F, CHIP, uv, True, g).modifiers.new('e', 'EDGE_SPLIT').split_angle = radians(50); return g
def card(i):
    g = group(f'Card{i}'); w, d, r = .0635 / 2, .0889 / 2, .0035; path = rounded(-w, w, -d, d, r, 5); n = len(path); P = [(x, .0002, z) for x, z in path] + [(x, 0, z) for x, z in path]
    def uv(v, f): c = i if f == 0 else 52; x, _, z = P[v]; x = x if f == 0 else -x; return ((c % 9 + .5 + x / w * .492) / 9, 1 - (c // 9 + .5 + z / d * .494) / 6)
    mesh('Card', P, [tuple(range(n))[::-1], tuple(range(n, 2 * n))] + [(j, (j + 1) % n, n + (j + 1) % n, n + j) for j in range(n)], CARD, uv, False, g); return g
def ball(): g = group('Ball'); bpy.ops.mesh.primitive_uv_sphere_add(radius=.0095, segments=32, ring_count=16, location=(0, 0, .0095)); o = bpy.context.object; bpy.ops.object.shade_smooth(); SCENE.collection.objects.unlink(o); g.objects.link(o); o.data.materials.append(IVORY.m); return g
def button(): g = group('Button'); lathe('Puck', [(0, 0), (.026, 0), (.0275, .002), (.0275, .007), (.026, .009), (0, .009)], IVORY, n=48, group=g); lathe('PuckRing', [(.019, .0091), (.0195, .0095), (.021, .0095), (.0215, .0091)], BLACK, n=48, group=g); return g

# ---- One card and one chip for Unreal, which say themselves which they are: slot Face, Back and Edge; the game gives each its number (the same squares as in casino/cards.jpg and chips.jpg)
def one_card():
    g = group('OneCard'); w, d, r = .0635 / 2, .0889 / 2, .0035; path = rounded(-w, w, -d, d, r, 5); n = len(path); face = lambda s: lambda v, f: (.5 + s * path[v % n][0] / w * .492, .5 + path[v % n][1] / d * .494)
    mesh('Face', [(x, .0002, z) for x, z in path], [tuple(range(n))], Mat('CardFace', art='cards'), lambda v, f: (face(1)(v, f)[0], 1 - face(1)(v, f)[1]), False, g); mesh('Back', [(x, 0, z) for x, z in path], [tuple(range(n))[::-1]], Mat('CardBack', art='cards'), lambda v, f: (face(-1)(v, f)[0], 1 - face(-1)(v, f)[1]), False, g); mesh('Edge', [(x, y, z) for y in (.0002, 0) for x, z in path], [(j, n + j, n + (j + 1) % n, (j + 1) % n) for j in range(n)], IVORY, None, False, g); return g
def one_chip():
    g = group('OneChip'); r, h, n = .0195, .0033, 40; ring = lambda a, y: [(a * sin(2 * pi * j / n), y, a * cos(2 * pi * j / n)) for j in range(n)]
    for name, y, s in (('Top', h, 1), ('Under', 0, -1)): P = ring(r * .985, y); mesh(name, P, [tuple(range(n)) if s > 0 else tuple(range(n))[::-1]], Mat('ChipFace', art='chips') if s > 0 else bpy_mat('ChipFace'), lambda v, f, P=P, s=s: (.5 + s * P[v][0] / r * .497, 1 - (.5 + P[v][2] / r * .497)), False, g)
    P = ring(r * .985, 0) + ring(r, h * .15) + ring(r, h * .85) + ring(r * .985, h); mesh('Ring', P, [(k * n + j, k * n + (j + 1) % n, (k + 1) * n + (j + 1) % n, (k + 1) * n + j) for k in range(3) for j in range(n)], Mat('ChipRing', art='chips'), lambda v, f: ((n if v % n == 0 and f % n == n - 1 else v % n) / n, 1 - (.12 + .76 * (v // n) / 3)), True, g); return g
class bpy_mat: # a material that has been made already
    def __init__(s, name): s.name, s.m = name, bpy.data.materials[name]

# ---- The house
HX0, HX1, HZ0, HZ1 = ROOM['hall']; FX0, FX1, FZ0, FZ1 = ROOM['foyer']; HIGH = ROOM['high']; ARCH = ROOM['arch']; LEVEL = ROOM['floor']; UP = ROOM['up']; high_at = lambda x, z: UP if any(a <= x <= b and c <= z <= d for a, b, c, d in ROOM['raised']) else 0.
OUTSIDE = False # what is measured from the forecourt, not from the floor inside
def outdoors(make):
    global OUTSIDE; OUTSIDE = True; g = make(); OUTSIDE = False; return g
def lamp(kind, x, y, z, power, size, color=(1., .80, .56), cone=0, aim=None, shadow=False, far=8., long=0):
    """kind: spot, area or point. power: watts, as Blender counts them; unreal_casino.py makes candela of them."""
    up = 0 if OUTSIDE else LEVEL; LAMPS.append(dict(kind=kind, out=OUTSIDE, at=[x, y + up, z], power=power, size=size, color=color, cone=cone, aim=[aim[0], aim[1] + up, aim[2]] if aim else None, shadow=shadow, far=far, long=long))
    if not PAINT: return
    d = bpy.data.lights.new('L', kind.upper()); d.energy = power; d.color = color
    if kind == 'spot': d.spot_size = radians(cone); d.spot_blend = .7; d.shadow_soft_size = size
    elif kind == 'point': d.shadow_soft_size = size
    else:
        d.size = size
        if long: d.shape = 'RECTANGLE'; d.size_y = long
    o = bpy.data.objects.new('L', d); o.location = B(x, y - (LEVEL if OUTSIDE else 0), z); SCENE.collection.objects.link(o); o.visible_camera = o.visible_glossy = kind != 'area'
    if aim: o.rotation_euler = (Vector(B(aim[0], aim[1] - (LEVEL if OUTSIDE else 0), aim[2])) - Vector(o.location)).to_track_quat('-Z', 'Y').to_euler()
PENDANTS = {}
def pendant(long, y0=0): # a long lamp of brass and glass over a table
    global HIGH; whole = HIGH; HIGH = whole - y0; g = group('Pendant%d%s' % (round(long * 10), 'Up' if y0 else '')); n = 3 if long > 1.3 else 2; box('Bar', (0, 2.34, 0), (long, .022, .022), BRASS, .006, g); [box('Rod', (d * long * .36, (2.35 + HIGH - .02) / 2, 0), (.010, HIGH - 2.37, .010), BRASS, 0, g) for d in (-1, 1)]; [lathe('Rose', [(0, HIGH - .06), (.05, HIGH - .055), (.06, HIGH - .02), (.06, HIGH)], BRASS, (d * long * .36, 0, 0), 32, g) for d in (-1, 1)]
    for i in range(n): c = (i - (n - 1) / 2) * long / n; lathe('Hood', [(.185, 2.09), (.190, 2.092), (.172, 2.16), (.115, 2.245), (.045, 2.285), (.030, 2.33), (.0, 2.335)], BLACK, (c, 0, 0), 48, g); lathe('HoodRim', [(.184, 2.086), (.192, 2.088), (.192, 2.096), (.184, 2.098)], BRASS, (c, 0, 0), 48, g); lathe('Bulb', [(0, 2.135), (.05, 2.14), (.075, 2.165), (.06, 2.20), (0, 2.21)], SHADE, (c, 0, 0), 32, g); lathe('Within', [(.180, 2.098), (.166, 2.16), (.110, 2.238), (.04, 2.278)], BRASS, (c, 0, 0), 48, g)
    HIGH = whole; return g
def wall(g, a, b, inward, high=HIGH, pictures=(), sconces=True, upper=None, base=0.):
    """A wall from a to b: walnut panels below, framed plaster above, lamps between. pictures: which panels have one."""
    high -= base; L = hypot(b[0] - a[0], b[1] - a[1]); t = math.atan2(-(b[1] - a[1]), b[0] - a[0]); at = lambda s, o=0: (a[0] + cos(t) * s + inward[0] * o, a[1] - sin(t) * s + inward[1] * o); n = max(1, round(L / 1.35)); w = L / n
    def piece(s, y, l, h, o, d, mat, e=.006, grain=None): p = at(s, o); box('W', (p[0], y + base, p[1]), (l, h, d), mat, e, g, t, grain)
    piece(L / 2, high / 2, L, high, -.06, .12, upper or PLASTER, 0); piece(L / 2, .075, L, .15, .010, .028, WALNUT); piece(L / 2, 1.16, L, .07, .016, .034, WALNUT, .012); piece(L / 2, 1.203, L, .012, .020, .040, BRASS, .003); piece(L / 2, .62, L, 1.05, .004, .012, PANEL, 0, 1); piece(L / 2, high - .47, L, .10, .030, .06, WALNUT, .02); piece(L / 2, high - .53, L, .02, .034, .05, BRASS, .005)
    for i in range(n):
        c = (i + .5) * w
        for px, py, pw, ph in ((0, .24, w - .22, .035), (0, 1.02, w - .22, .035), (-(w - .24) / 2, .63, .035, .80), ((w - .24) / 2, .63, .035, .80)): piece(c + px, py, pw, ph, .017, .024, WALNUT, .008)
        lo, hi = 1.42, high - .72
        if w > .9: # a frame of plaster round a field of dark cloth
            piece(c, (lo + hi) / 2, w - .30, hi - lo - .02, .003, .008, DAMASK, 0)
            for px, py, pw, ph in ((0, lo, w - .26, .034), (0, hi, w - .26, .034), (-(w - .29) / 2, (lo + hi) / 2, .034, hi - lo + .034), ((w - .29) / 2, (lo + hi) / 2, .034, hi - lo + .034)): piece(c + px, py, pw, ph, .011, .024, PLASTER, .007)
        if i in pictures:
            k = len(THINGS) + i; p = at(c, .040); Hy, Hx = .98, .70; my = (lo + hi) / 2
            for px, py, pw, ph in ((0, my - Hy / 2, Hx + .07, .05), (0, my + Hy / 2, Hx + .07, .05), (-Hx / 2, my, .05, Hy), (Hx / 2, my, .05, Hy)): piece(c + px, py, pw, ph, .030, .05, BRASS, .010)
            q = [at(c + e * Hx / 2, .022) for e in (-1, 1)]; third = (i + round(a[0])) % 3; mesh('Picture', [(q[0][0], base + my - Hy / 2, q[0][1]), (q[1][0], base + my - Hy / 2, q[1][1]), (q[1][0], base + my + Hy / 2, q[1][1]), (q[0][0], base + my + Hy / 2, q[0][1])], [(0, 1, 2, 3)] if (cos(t) * inward[1] + sin(t) * inward[0]) > 0 else [(3, 2, 1, 0)], PAINTINGS, lambda v, f: ((third + ((v in (1, 2)) if (cos(t) * inward[1] + sin(t) * inward[0]) > 0 else (v in (0, 3)))) / 3, float(v > 1)), False, g); p = at(c, .16); tube('PictureLamp', [(p[0] - cos(t) * .16, base + my + Hy / 2 + .13, p[1] + sin(t) * .16), (p[0] + cos(t) * .16, base + my + Hy / 2 + .13, p[1] - sin(t) * .16)], .016, BRASS, 12, g)
        if (i in sconces if isinstance(sconces, tuple) else sconces) and i and i % 2 == 0: q = at(i * w, .035); box('SconcePlate', (q[0], base + 2.02, q[1]), (.07, .30, .03), BRASS, .008, g, t); q = at(i * w, .12); lathe('SconceShade', [(.050, 1.99), (.082, 2.21)], SHADE, (q[0], base, q[1]), 32, g); lathe('SconceCup', [(0, 1.93), (.022, 1.935), (.054, 1.985), (.052, 1.995)], BRASS, (q[0], base, q[1]), 32, g); lamp('spot', q[0], base + 2.26, q[1], 26, .06, cone=150, aim=(q[0], base + 5, q[1]), far=3.)
def ceiling(name, x0, x1, z0, z1, nx, nz, bw=.28, deep=.36, power=20):
    g = group(name); H = HIGH; flat('Ceil', [(x0, z0), (x1, z0), (x1, z1), (x0, z1)], H, CEIL, group=g); W, D = x1 - x0, z1 - z0
    for i in range(nx + 1): box('Beam', (x0 + W * i / nx, H - deep / 2, (z0 + z1) / 2), (bw, deep, D), WALNUT, .02, g); box('BeamLine', (x0 + W * i / nx, H - deep - .004, (z0 + z1) / 2), (.05, .012, D), BRASS, .004, g)
    for j in range(nz + 1): box('Beam', ((x0 + x1) / 2, H - deep / 2 - .001, z0 + D * j / nz), (W, deep + .002, bw), WALNUT, .02, g)
    for i in range(nx):
        for j in range(nz):
            cx, cz, w, d = x0 + W * (i + .5) / nx, z0 + D * (j + .5) / nz, W / nx - bw, D / nz - bw
            for a, b, l, k in ((0, -d / 2 + .07, w, .10), (0, d / 2 - .07, w, .10), (-w / 2 + .07, 0, .10, d), (w / 2 - .07, 0, .10, d)): box('Ledge', (cx + a, H - .20, cz + b), (l, .05, k), WALNUT, .008, g)
            for a, b, l, k in ((0, -d / 2 + .05, w - .1, .03), (0, d / 2 - .05, w - .1, .03), (-w / 2 + .05, 0, .03, d - .1), (w / 2 - .05, 0, .03, d - .1)): box('Cove', (cx + a, H - .168, cz + b), (l, .012, k), COVE, 0, g)
            lamp('area', cx, H - .42, cz, power * w * d / 11, 2.1, (1., .79, .56), aim=(cx, 0, cz), far=7.)
    return g
def letters(g, text, x, y, z, size, deep, face, side, font, spacing=1.08):
    c = bpy.data.curves.new('Text', 'FONT'); c.body = text; c.font = bpy.data.fonts.load(font, check_existing=True); c.size = size; c.extrude = deep / 2; c.bevel_depth = size * .006 if size > .1 else 0; c.resolution_u = 12 if size > .2 else 4; c.bevel_resolution = 4 if size > .2 else 1; c.align_x = 'CENTER'; c.space_character = spacing; o = bpy.data.objects.new('Text', c); SCENE.collection.objects.link(o); bpy.context.view_layer.update(); me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); bpy.data.objects.remove(o); V = [v.co.copy() for v in me.vertices]; front = [p for p in me.polygons if p.normal.z > .9]; rest = [p for p in me.polygons if p.normal.z <= .9]
    for faces, mat in ((front, face), (rest, side)): used = sorted({i for p in faces for i in p.vertices}); at = {i: k for k, i in enumerate(used)}; mesh('Letters', [(x + V[i].x, y + V[i].y, z + V[i].z) for i in used], [tuple(at[i] for i in p.vertices) for p in faces], mat, None, False, g)
def stool(name='BarStool', less=0): # less: how much lower, for the slot machines, so that whoever sits there sits as on a chair
    g = group(name); L_ = less; lathe('Base', [(0, 0), (.215, 0), (.220, .012), (.10, .035), (.030, .055), (.026, .30), (.026, .66 - L_), (.05, .69 - L_), (0, .69 - L_)], BRASS, n=48, group=g); lathe('Rest', [(.150, .268), (.160, .275), (.160, .285), (.150, .292)], BRASS, n=48, group=g); [tube('Spoke', [(0, .28, 0), (.15 * sin(a), .28, .15 * cos(a))], .007, BRASS, 8, g) for a in (.3, .3 + 2.09, .3 + 4.19)]; lathe('Cushion', [(q, y - L_) for q, y in ((0, .69), (.17, .69), (.196, .712), (.204, .745), (.196, .782), (.160, .802), (0, .810))], SEAT, n=48, group=g); lathe('Band', [(q, y - L_) for q, y in ((.196, .690), (.206, .696), (.206, .710), (.196, .716))], BRASS, n=48, group=g); return g
def armchair():
    g = group('Armchair'); soft = lambda n, m, s, w=.07, t=0: setattr(box(n, m, s, TAN, w, g, t).modifiers['b'], 'segments', 6); soft('Seat', (0, .36, -.02), (.58, .20, .62), .06); box('Under', (0, .21, 0), (.80, .14, .74), TAN, .03, g)
    for e in (-1, 1): soft('Arm', (e * .37, .40, .0), (.17, .46, .78), .08); [lathe('Leg', [(.018, 0), (.026, .15)], WALNUT, (e * .33, 0, z), 16, g) for z in (-.30, .30)]
    b = box('Back', (0, .60, .33), (.80, .58, .19), TAN, .09, g); b.modifiers['b'].segments = 6; b.rotation_euler = (radians(8), 0, 0); b.location = (0, .0, 0); c = box('Pillow', (0, .62, .20), (.54, .40, .14), TAN, .065, g); c.modifiers['b'].segments = 6; return g
def low_table(): g = group('LowTable'); lathe('Top', [(0, .43), (.40, .43), (.41, .437), (.41, .457), (.40, .463), (0, .463)], NERO, n=64, group=g); lathe('Rim', [(.404, .428), (.414, .434), (.414, .444), (.404, .448)], BRASS, n=64, group=g); lathe('Stem', [(0, 0), (.24, 0), (.245, .012), (.09, .035), (.035, .07), (.030, .40), (.08, .43)], BRASS, n=48, group=g); return g
def leaves(g, spots, size, seed=1):
    r = np.random.default_rng(seed); P, F = [], []
    for p, n in spots:
        n = np.array(n, 'f8') + r.normal(size=3) * .55; n /= np.linalg.norm(n); a = np.cross(n, r.normal(size=3)); a /= np.linalg.norm(a); b = np.cross(n, a); s = size * r.uniform(.7, 1.3); k = len(P); p = np.array(p) + r.normal(size=3) * size * .4; P += [tuple(p - a * s), tuple(p + b * s * .42 + n * s * .12), tuple(p + a * s), tuple(p - b * s * .42 + n * s * .12)]; F.append((k, k + 1, k + 2, k + 3))
    mesh('Leaves', P, F, LEAF, lambda v, f: ((v % 4 in (1, 2)) * 1., (v % 4 > 1) * 1.), False, g)
def topiary(name, kind): # clipped box: a hedge, or a tall cone in a pot
    g = group(name); r = np.random.default_rng(3); S_ = []
    if kind == 'hedge':
        for _ in range(9000):
            p = np.array([r.uniform(-1.25, 1.25), r.uniform(.58, 1.12), r.uniform(-.26, .26)]); k = r.integers(3); q = p.copy()
            if k == 0: q[1] = 1.12; n = (0, 1, 0)
            elif k == 1: q[2] = r.choice((-.26, .26)); n = (0, 0, q[2])
            else: n = (0, 0, 1); q[0] = r.choice((-1.25, 1.25)) if r.random() < .3 else q[0]; q[2] = q[2] if abs(q[0]) == 1.25 else r.choice((-.26, .26)); n = (q[0], 0, q[2]) if abs(q[0]) == 1.25 else (0, 0, q[2])
            S_.append((q, n))
        box('Core', (0, .84, 0), (2.44, .50, .46), SOIL, .05, g); box('Trough', (0, .30, 0), (2.7, .60, .72), NERO, .015, g); box('TroughLine', (0, .545, 0), (2.72, .03, .74), BRASS, .005, g); box('Earth', (0, .60, 0), (2.55, .02, .58), SOIL, 0, g)
    else:
        for _ in range(9000): v = 1 - np.sqrt(r.random()); a = r.random() * 6.283; R = .40 * (1 - v) + .02; S_.append(((R * sin(a), .62 + 1.75 * v, R * cos(a)), (sin(a), .25, cos(a))))
        lathe('Core', [(0, .62), (.37, .62), (.01, 2.36)], SOIL, n=24, group=g); lathe('Pot', [(0, 0), (.25, 0), (.26, .02), (.32, .50), (.35, .52), (.35, .58), (.32, .585), (.30, .56), (0, .56)], NERO, n=48, group=g); lathe('PotLine', [(.335, .505), (.356, .515), (.356, .530), (.335, .54)], BRASS, n=48, group=g)
    leaves(g, S_, .030 if kind == 'hedge' else .028); return g
def chandelier(name='Chandelier', rings=((.62, 1.02, .34), (.44, 1.22, .36), (.26, 1.42, .38)), H=HIGH):
    g = group(name); tube('Rod', [(0, H - .34, 0), (0, H - rings[-1][1], 0)], .012, BRASS, 12, g)
    for R, y, l in ((R, H - y, l) for R, y, l in rings):
        lathe('Hoop', [(R - .012, y), (R + .012, y), (R + .014, y + .02), (R + .012, y + .04), (R - .012, y + .04), (R - .012, y)], BRASS, n=64, group=g); n = round(R * 2 * pi / .034); [tube('Drop', [(R * sin(2 * pi * i / n), y, R * cos(2 * pi * i / n)), (R * sin(2 * pi * i / n), y - l, R * cos(2 * pi * i / n))], .010, CRYSTAL, 6, g) for i in range(n)]; [tube('Arm', [(0, y + .02, 0), (R * sin(a), y + .02, R * cos(a))], .006, BRASS, 8, g) for a in (0, pi / 2, pi, 3 * pi / 2)]
    return g
BOTTLES = [[(0, 0), (.036, 0), (.038, .01), (.038, .19), (.030, .225), (.014, .25), (.013, .31), (0, .31)], [(0, 0), (.044, 0), (.046, .01), (.046, .13), (.036, .165), (.015, .19), (.015, .25), (0, .25)], [(0, 0), (.034, 0), (.035, .01), (.038, .17), (.024, .23), (.013, .27), (.013, .33), (0, .33)], [(0, 0), (.050, 0), (.052, .02), (.040, .10), (.022, .15), (.014, .18), (.016, .24), (0, .24)]]
def bar():
    b = ROOM['bar']; X, Z, h = b['x'], b['z'], b['half']; g = group('Bar'); box('Body', (X, .53, Z - .02), (2 * h, 1.06, .52), PANEL, .01, g, 0, 1); box('Kick', (X, .05, Z + .25), (2 * h - .1, .10, .04), BLACK, .004, g); box('Top', (X, 1.105, Z + .02), (2 * h + .16, .05, .72), NERO, .012, g); box('TopLine', (X, 1.070, Z + .02), (2 * h + .12, .02, .68), BRASS, .004, g); box('Glow', (X, 1.048, Z + .255), (2 * h - .1, .010, .02), COVE, 0, g); n = 7
    for i in range(n):
        c = X - h + (i + .5) * 2 * h / n; w = 2 * h / n
        for px, py, pw, ph in ((0, .20, w - .16, .04), (0, .93, w - .16, .04), (-(w - .18) / 2, .565, .04, .77), ((w - .18) / 2, .565, .04, .77)): box('BarPanel', (c + px, py, Z + .252), (pw, ph, .028), WALNUT, .008, g)
    tube('Rail', [(X - h + .1, .20, Z + .42), (X + h - .1, .20, Z + .42)], .024, BRASS, 16, g); [tube('RailArm', [(X - h + .3 + i * (2 * h - .6) / 5, .20, Z + .42), (X - h + .3 + i * (2 * h - .6) / 5, .20, Z + .25)], .012, BRASS, 10, g) for i in range(6)]
    k = group('BackBar'); z = HZ0 + .01; box('Cabinet', (X, .47, z + .24), (2 * h, .94, .46), PANEL, .01, k, 0, 1); box('CabinetTop', (X, .965, z + .25), (2 * h + .06, .05, .52), NERO, .01, k); bays = 3; w = 2 * h / bays; r = random.Random(9)
    for i in range(bays + 1): box('Pilaster', (X - h + i * w, 2.32, z + .16), (.20, 2.70, .32), WALNUT, .012, k, 0, 1); box('PilasterLine', (X - h + i * w, 2.32, z + .322), (.03, 2.5, .012), BRASS, .004, k)
    box('Cornice', (X, 3.72, z + .19), (2 * h + .34, .16, .42), WALNUT, .03, k); box('CorniceLine', (X, 3.63, z + .20), (2 * h + .30, .03, .42), BRASS, .006, k)
    for i in range(bays):
        c = X - h + (i + .5) * w; box('MirrorPane', (c, 2.32, z + .02), (w - .18, 2.60, .012), MIRROR, 0, k); box('BayGlow', (c, 3.60, z + .10), (w - .24, .014, .05), COVE, 0, k); lamp('area', c, 3.5 + UP, z + .22, 12, w - .5, (1., .72, .42), aim=(c, 0, z + .25), far=3.5, long=.1)
        for j, y in enumerate((1.36, 1.84, 2.32, 2.80)):
            box('Shelf', (c, y, z + .16), (w - .21, .022, .24), WALNUT, .004, k); box('ShelfGlow', (c, y - .014, z + .055), (w - .26, .006, .012), COVE, 0, k); x = c - w / 2 + .20
            while x < c + w / 2 - .18: # bottles, in small groups of the same
                kind = r.randrange(4); many = r.randint(2, 4); col = r.choice(DRINKS)
                for _ in range(many):
                    if x > c + w / 2 - .18: break
                    lathe('Bottle', [(p, q * 1.08) for p, q in BOTTLES[kind]], col, (x, y + .011, z + .16 + r.uniform(-.02, .02)), 14, k); x += .104 + r.uniform(0, .012)
                x += .05
    return g, k
def cage():
    b = ROOM['cage']; X, Z, h = b['x'], b['z'], b['half']; g = group('Cage'); box('Desk', (X, .52, Z), (2 * h, 1.04, .40), PANEL, .01, g, 0, 1); box('DeskTop', (X, 1.065, Z), (2 * h + .1, .05, .56), NERO, .012, g); box('Head', (X, 2.62, Z), (2 * h + .1, .50, .34), WALNUT, .02, g); box('HeadLine', (X, 2.36, Z - .02), (2 * h + .12, .03, .36), BRASS, .006, g); box('Behind', (X, 1.8, 5.93), (2 * h, 1.6, .02), DAMASK, 0, g); box('Up', (X, (2.8 + HIGH) / 2, Z + .2), (2 * h + .1, HIGH - 2.8, .06), PLASTER, 0, g); n = 4
    for i in range(n + 1): box('Post', (X - h + i * 2 * h / n, 1.72, Z), (.07, 1.30, .07), WALNUT, .01, g)
    for i in range(n):
        c = X - h + (i + .5) * 2 * h / n; w = 2 * h / n - .07; m = 8
        for j in range(1, m): x = c - w / 2 + w * j / m; tube('Bar', [(x, 1.09 if i not in (1, 2) or abs(j - m / 2) > 2.4 else 1.42, Z), (x, 2.36, Z)], .006, BRASS, 8, g)
        box('Cross', (c, 1.42, Z), (w, .018, .014), BRASS, .004, g); box('Cross', (c, 2.16, Z), (w, .018, .014), BRASS, .004, g)
    [box('End', (X + e * h, 1.3, Z + .38), (.05, 2.6, .5), PANEL, 0, g, 0, 1) for e in (-1, 1)]; mark = len(g.objects); letters(g, 'CASHIER', 0, 0, 0, .26, .02, LETTER, BRASS, FONT, 1.25)
    for o in list(g.objects)[mark:]: o.rotation_euler = (0, 0, pi); o.location = B(X, 2.54, Z - .185)
    lamp('area', X, 2.30, Z + .18, 14, 2 * h - .5, (1., .80, .56), aim=(X, 0, Z + .2), far=4., long=.2); return g
def outside():
    """The house from the road: limestone fins with bronze between them, lit from below, a stepped cornice, and over the way in a roof full of bulbs."""
    X0, X1, Z0, Z1 = ROOM['outer']; g = group('Outside'); F = 3.4
    def side(a, b, out, gaps=()):
        L = hypot(b[0] - a[0], b[1] - a[1]); t = math.atan2(-(b[1] - a[1]), b[0] - a[0]); at = lambda s, o=0: (a[0] + cos(t) * s + out[0] * o, a[1] - sin(t) * s + out[1] * o); free = lambda s, pad=0: not any(p - pad < s < q + pad for p, q in gaps)
        def piece(s, y, l, h, o, d, mat, e=.02): p = at(s, o); box('F', (p[0], y, p[1]), (l, h, d), mat, e, g, t)
        spans = []; last = 0
        for p, q in sorted(gaps): spans.append((last, p)); last = q
        spans.append((last, L))
        for p, q in spans:
            if q - p < .05: continue
            m, w = (p + q) / 2, q - p; piece(m, 3.9, w, 6.6, -.47, .10, BRONZE, 0); piece(m, .32, w, .64, -.16, .52, GRANITE, .02); piece(m, .665, w, .05, -.14, .56, BRASS, .01); n = max(1, round(w / 1.55))
            for i in range(n + 1): s = p + .22 + (w - .44) * i / n; piece(s, 3.72, .42, 6.1, -.20, .40, STONE, .03); piece(s, 3.72, .05, 6.0, .012, .03, BRASS, .006)
            for i in range(n):
                s = p + .22 + (w - .44) * (i + .5) / n; gap = (w - .44) / n - .42
                for y in (1.9, 3.3, 4.7): piece(s, y, gap, .05, -.40, .08, BRASS, .006)
                q_ = at(s, -.26); piece(s, .70, gap * .8, .02, -.26, .10, COVE, 0); (q_[1] > 10 or i % 2 == 0) and lamp('spot', q_[0], .78, q_[1], 260, .05, (1., .68, .36), cone=74, aim=(q_[0] - out[0] * .10, 7, q_[1] - out[1] * .10), far=7.)
        for y, h, o, mat in ((6.92, .34, .06, STONE), (7.13, .08, .10, BRASS), (7.36, .40, .00, STONE), (7.60, .07, .05, BRASS), (7.80, .34, -.12, STONE)): p = at(L / 2, o / 2 - .25); box('Cornice', (p[0], y, p[1]), (L + 2 * o, h, .5 + o), mat, .02, g, t)
        p = at(L / 2, .075); box('CorniceGlow', (p[0], 6.735, p[1]), (L, .02, .03), COVE, 0, g, t)
    side((X0, Z1), (X1, Z1), (0, 1), [(X1 - F, X1 + F)]); side((X1, Z1), (X1, Z0), (1, 0)); side((X1, Z0), (X0, Z0), (0, -1)); side((X0, Z0), (X0, Z1), (-1, 0)); flat('Roof', [(X0, Z0), (X0, Z1), (X1, Z1), (X1, Z0)], 7.5, SOIL, group=g)
    # the middle: a tall portal in black marble round the glass, and a fan of brass over it
    for e in (-1, 1): box('Jamb', (e * (F - .10), 3.5, Z1 + .05), (.62, 7.0, .74), NERO, .03, g); box('JambLine', (e * (F - .46), 3.4, Z1 + .33), (.06, 6.8, .10), BRASS, .008, g)
    box('Lintel', (0, 5.15, Z1 - .10), (2 * F - .4, .5, .44), NERO, .02, g); box('PortalBack', (0, 6.2, Z1 - .30), (2 * F - .3, 1.9, .08), NERO, 0, g)
    for i in range(15): a = radians(-84 + 12 * i); l = 1.55; box('Ray', (sin(a) * l * .56, 5.45 + cos(a) * l * .56, Z1 - .21), (.045, l * .86, .05), BRASS, .006, g).rotation_euler = (0, 0, 0)
    for o in [o for o in g.objects if o.name.startswith('Ray')]:
        i = [q for q in g.objects if q.name.startswith('Ray')].index(o); a = radians(-84 + 12 * i); c = Vector(B(sin(a) * 1.55 * .56, 5.45 + cos(a) * 1.55 * .56, Z1 - .21)); o.data.transform(Matrix.Translation(c) @ Matrix.Rotation(a, 4, 'Y') @ Matrix.Translation(-c))
    e = [(sin(radians(a)) * .34, 5.42 + max(0, cos(radians(a))) * .34) for a in range(-90, 91, 10)]; mesh('Sun', [(x, y, Z1 - .17) for x, y in e] + [(x, y, Z1 - .24) for x, y in e], [tuple(range(len(e)))[::-1]] + [(i, i + 1, len(e) + i + 1, len(e) + i) for i in range(len(e) - 1)], LETTER, None, False, g)
    box('Terrace', (0, LEVEL / 2 - .0, (Z1 + 13.1) / 2), (18.4, LEVEL, 13.1 - Z1 + .1), GRANITE, .02, g); return g
def canopy():
    g = group('Canopy'); y0, hx, z0, z1 = 4.35, 7.7, ROOM['outer'][3] + .02, 19.7; zc, d = (z0 + z1) / 2, z1 - z0; box('Slab', (0, y0 + .44, zc), (2 * hx, .80, d), BLACK, .02, g)
    for y, o, mat, h in ((y0 + .02, .05, BRASS, .07), (y0 + .86, .05, BRASS, .07), (y0 + .44, .015, NERO, .66)): box('Edge', (0, y, zc + o / 2), (2 * (hx + o), h, d + o), mat, .008, g)
    bulb = [(0, -.030), (.018, -.026), (.030, -.010), (.031, .006), (.022, .022), (.015, .034)]; n = 0
    for i in range(27): lathe('B', [(r, y) for r, y in bulb], BULB, (-hx + .2 + i * (2 * hx - .4) / 26, y0 + .16, z1 + .075), 10, g); lathe('B', bulb, BULB, (-hx + .2 + i * (2 * hx - .4) / 26, y0 + .72, z1 + .075), 10, g)
    for i in range(15):
        for e in (-1, 1): [lathe('B', bulb, BULB, (e * (hx + .075), y0 + v, z0 + .3 + i * (d - .5) / 14), 10, g) for v in (.16, .72)]
    for i in range(13): # the underside: squares of brass with a bulb in each
        for j in range(8): x, z = -hx + .6 + i * (2 * hx - 1.2) / 12, z0 + .55 + j * (d - 1.1) / 7; lathe('Cup', [(.16, y0 - .035), (.15, y0 - .01), (.05, y0 + .02), (0, y0 + .03)], BRASS, (x, 0, z), 20, g); lathe('B', [(r * 1.3, y * 1.3) for r, y in bulb], BULB, (x, y0 - .015, z), 10, g)
    for x in (-4.6, 0, 4.6): [lamp('area', x, y0 - .12, z, 90, 2.2, (1., .73, .42), aim=(x, 0, z), far=11., shadow=x == 0) for z in (13.2, 17.4)]
    for x, z in ROOM['pillars']: lathe('Column', [(.46, .02), (.46, .30), (.44, .33), (.36, .36), (.35, .42), (.33, 3.9), (.35, 3.96), (.46, 4.05), (.50, 4.20), (.50, y0)], CREAM, (x, 0, z), 64, g); lathe('ColumnBase', [(.47, 0), (.48, .02), (.48, .26), (.47, .30)], NERO, (x, 0, z), 64, g); [lathe('Collar', [(a, y), (a + .025, y + .015), (a + .025, y + .045), (a, y + .06)], BRASS, (x, 0, z), 64, g) for a, y in ((.355, .36), (.340, 3.84))]
    letters(g, 'CASINO', 0, y0 + 1.02, z1 - .5, 2.35, .26, LETTER, BRASS, FONT, 1.10); [box('Prop', (x, y0 + 1.0, z1 - .62), (.05, .5, .05), BLACK, 0, g) for x in np.arange(-3.3, 3.4, 1.1)]; box('PropRail', (0, y0 + 1.02, z1 - .5), (7.4, .05, .22), BLACK, .004, g); lamp('area', 0, y0 + 2.0, z1 + 1.2, 60, 5., (1., .76, .46), aim=(0, 4, 30), far=16., long=1.4)
    box('RunnerCloth', (0, LEVEL + .008, 12.0), (2.4, .016, 2.2), RUNNER, .004, g); [lathe('Bollard', [(.07, 0), (.075, .02), (.055, .04), (.055, .86), (.075, .88), (.07, .93), (.03, .97), (0, .98)], BRASS, (x, 0, 13.45), 32, g) for x in (-3.6, -2.0, 2.0, 3.6)]; return g
def foyer():
    g = group('Foyer'); x0, x1, z0, z1 = FX0, FX1, HZ1, FZ1; flat('Floor', [(x0, z0), (x0, z1 + .5), (x1, z1 + .5), (x1, z0)], 0, CREAM, group=g); box('Inlay', (0, .001, (z0 + z1) / 2), (3.4, .004, 3.4), NERO, 0, g); lathe('Star', [(1.30, .0035), (1.36, .0035)], BRASS, (0, 0, (z0 + z1) / 2), 96, g)
    for i in range(16): a = 2 * pi * i / 16; b = pi / 16; R, q = (1.24, .42) if i % 2 == 0 else (.86, .42); mesh('Point', [(0, .0036, (z0 + z1) / 2), (q * sin(a - b), .0036, (z0 + z1) / 2 + q * cos(a - b)), (R * sin(a), .0036, (z0 + z1) / 2 + R * cos(a)), (q * sin(a + b), .0036, (z0 + z1) / 2 + q * cos(a + b))], [(0, 1, 2, 3)], BRASS if i % 2 == 0 else CREAM, None, False, g)
    wall(g, (x1, z0 + .2), (x1, z1), (-1, 0), pictures=(1,)); wall(g, (x0, z1), (x0, z0 + .2), (1, 0), pictures=(1,)); return g
def front(): # the glass between the foyer and the forecourt; its two doors slide
    g = group('FrontFrame'); z, w = ROOM['doors_z'] + .02, FX1; dw = ROOM['door']; top = 2.55
    for x in (-w, -dw, dw, w): box('Mullion', (x, 2.2, z), (.07, 4.4, .12), BRASS, .008, g)
    for y in (.04, top, 4.36): box('Rail', (0, y, z), (2 * w, .08 if y > .1 else .03, .12), BRASS, .008, g)
    p = group('FrontGlass'); [box('Pane', (e * (w + dw) / 2, 1.30, z), (w - dw - .08, 2.44, .012), PANE, 0, p) for e in (-1, 1)]; [box('Pane', (x, 3.46, z), (l, 1.74, .012), PANE, 0, p) for x, l in ((0, 2 * dw - .08), (-(w + dw) / 2, w - dw - .08), ((w + dw) / 2, w - dw - .08))]
    l = group('Leaf'); h = top - .06; [box('Stile', (e * (dw / 2 - .03), h / 2 + .02, 0), (.055, h, .045), BRASS, .006, l) for e in (-1, 1)]; [box('Cross', (0, y, 0), (dw - .06, .07, .045), BRASS, .006, l) for y in (.055, h - .01)]; tube('Pull', [(dw / 2 - .13, .75, .05), (dw / 2 - .13, 1.65, .05)], .016, BRASS, 14, l); tube('Pull', [(dw / 2 - .13, .75, -.05), (dw / 2 - .13, 1.65, -.05)], .016, BRASS, 14, l); [tube('PullArm', [(dw / 2 - .13, y, -.05), (dw / 2 - .13, y, .05)], .008, BRASS, 8, l) for y in (.85, 1.55)]
    q = group('LeafGlass'); box('Pane', (0, h / 2 + .02, 0), (dw - .11, h - .10, .010), PANE, 0, q); return g, p, l, q
def hall():
    f = group('HallFloor'); s = 1.05; at_ = lambda x, z: (x / s, -z / s); X_, Z_ = 11., -10.8; flat('Floor', [(-X_, Z_), (-X_, HZ1), (X_, HZ1), (X_, Z_)], 0, CARPET, at_, f); box('Threshold', (0, .003, HZ1 + .12), (2 * ARCH, .008, .5), NERO, 0, f)
    box('Way', (0, .002, (HZ1 + .95) / 2 + .02), (2 * ARCH - .6, .006, HZ1 - .95), CREAM, 0, f); [box('WayLine', (e * (ARCH - .3), .003, (HZ1 + .95) / 2 + .02), (.03, .009, HZ1 - .95), BRASS, 0, f) for e in (-1, 1)] # stone from the way in to the car, and round it
    st_ = ROOM['stage']; [lathe('Round', [(a, y), (b, y)], m, (st_['x'], 0, st_['z']), 128, f) for a, b, y, m in ((2.7, 4.05, .0062, CREAM), (3.40, 3.44, .0070, BRASS), (4.03, 4.07, .0070, BRASS), (3.86, 3.92, .0070, NERO))]
    r = group('HallRaised')
    for x0, x1, z0, z1 in ROOM['raised']: back = x1 - x0 > 9; flat('Up', [(x0, z0), (x0, z1), (x1, z1), (x1, z0)], UP, NERO if back else CARPET, None if back else at_, r)
    def edge(x0, z0, x1, z1): # the step's own face in black marble, brass along it, a line of light under it
        n = (0, 1) if z0 == z1 else (1 if x0 < 0 else -1, 0); m = ((x0 + x1) / 2, (z0 + z1) / 2); l = abs(x1 - x0) + abs(z1 - z0); size = lambda h, d: (l, h, d) if n[1] else (d, h, l); box('Face', (m[0] - n[0] * .03, UP / 2, m[1] - n[1] * .03), size(UP, .06), NERO, 0, r); box('Nose', (m[0] - n[0] * .13, UP - .012, m[1] - n[1] * .13), size(.036, .30), NERO, .008, r); box('NoseLine', (m[0] - n[0] * .27, UP + .001, m[1] - n[1] * .27), size(.008, .025), BRASS, .002, r); box('EdgeGlow', (m[0] + n[0] * .008, UP - .040, m[1] + n[1] * .008), size(.010, .014), COVE, 0, r)
    edge(-X_, Z_, X_, Z_); edge(-X_, Z_, -X_, HZ1); edge(X_, Z_, X_, HZ1)
    for x, z, w, dx, dz in ROOM['steps']:
        for k, o in ((UP / 2, .16),): box('Step', (x + dx * o, k / 2, z + dz * o), (2 * w, k, .32) if dz else (.32, k, 2 * w), NERO, .008, r); box('StepLine', (x + dx * (o + .13), k + .001, z + dz * (o + .13)), (2 * w, .008, .02) if dz else (.02, .008, 2 * w), BRASS, .002, r); box('StepGlow', (x + dx * (o + .165), k - .03, z + dz * (o + .165)), (2 * w, .012, .01) if dz else (.01, .012, 2 * w), COVE, 0, r)
        for e in (-1, 1): # a post and a handrail beside them
            px, pz = (x + e * w, z) if dz else (x, z + e * w); tube('HandRail', [(px - dx * .05, UP + .96, pz - dz * .05), (px + dx * .40, .98, pz + dz * .40), (px + dx * .62, .90, pz + dz * .62)], .021, BRASS, 14, r); lathe('HandPost', [(.05, 0), (.052, .012), (.022, .03), (.018, .93), (0, .93)], BRASS, (px + dx * .52, 0, pz + dz * .52), 24, r); lathe('HandBall', [(0, .90), (.035, .92), (.045, .95), (.035, .98), (0, 1.0)], BRASS, (px + dx * .62, -.03, pz + dz * .62), 24, r)
    for x0, z0, x1, z1 in ROOM['rails']:
        l = hypot(x1 - x0, z1 - z0); n = max(1, round(l / 1.3)); ax, az = (-.09 if x0 > 0 else .09) * -(x0 == x1), -.09 * (z0 == z1); at = lambda i: (x0 + (x1 - x0) * i / n + ax, z0 + (z1 - z0) * i / n + az)
        for i in range(n + 1): p = at(min(max(i, .04), n - .04)); lathe('RailPost', [(.045, UP), (.047, UP + .012), (.020, UP + .03), (.016, UP + .90), (.026, UP + .92), (.026, UP + .95)], BRASS, (p[0], 0, p[1]), 24, r)
        for y, q in ((.96, .024), (.14, .010)): a, b = at(0), at(n); tube('Rail', [(a[0], UP + y, a[1]), (b[0], UP + y, b[1])], q, BRASS, 14, r)
        for i in range(n): # glass between the posts
            a, b = at(i + .07), at(i + .93); m = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2); box('RailGlass', (m[0], UP + .54, m[1]), (abs(b[0] - a[0]) + .012, .68, abs(b[1] - a[1]) + .012), PANE, 0, r)
    gs = [group('HallWall' + k) for k in ('Back', 'Right', 'FrontR', 'FrontL', 'Left', 'FrontRR', 'FrontLL')]; wall(gs[0], (HX0, HZ0), (HX1, HZ0), (0, 1), pictures=(1, 3, 20, 22), base=UP); wall(gs[1], (HX1, HZ0), (HX1, HZ1), (-1, 0), pictures=(2, 7, 9, 11, 14), base=UP); wall(gs[2], (X_, HZ1), (ARCH, HZ1), (0, -1), pictures=(0,), sconces=(4,)); wall(gs[3], (-ARCH, HZ1), (-X_, HZ1), (0, -1), sconces=False); wall(gs[4], (HX0, HZ1), (HX0, HZ0), (1, 0), pictures=(2,), base=UP, sconces=False); wall(gs[5], (HX1, HZ1), (X_, HZ1), (0, -1), pictures=(1,), base=UP); wall(gs[6], (-X_, HZ1), (HX0, HZ1), (0, -1), pictures=(1,), base=UP)
    # the room for those who play high: walls of its own, and velvet in the way in
    q = ROOM['salon']; o0, o1 = q['open']; k = group('Salon'); flat('SalonFloor', [(q['x0'], HZ0), (q['x0'], q['z1']), (HX1, q['z1']), (HX1, HZ0)], UP + .004, CARPET, at_, k); lamp('area', 12.4, HIGH - .5, -13.2, 95, 2.4, (1., .80, .56), aim=(12.4, 0, -13.2), far=8.); X0, Z1 = q['x0'], q['z1']; wall(k, (X0, Z1 - .12), (X0, HZ0), (1, 0), base=UP, pictures=(1,)); wall(k, (X0 - .24, HZ0), (X0 - .24, Z1 + .0), (-1, 0), base=UP, pictures=(1,))
    for a, b in ((X0 - .24, o0), (o1, HX1)): wall(k, (b, Z1 - .24), (a, Z1 - .24), (0, -1), base=UP, sconces=b - a > 3); wall(k, (a, Z1), (b, Z1), (0, 1), base=UP, sconces=b - a > 3)
    m = (o0 + o1) / 2; box('Over', (m, (2.75 + UP + HIGH) / 2, Z1 - .12), (o1 - o0, HIGH - 2.75 - UP, .24), PLASTER, 0, k); box('OverWood', (m, 2.80 + UP, Z1 - .12), (o1 - o0 + .3, .22, .34), WALNUT, .015, k); box('OverLine', (m, 2.68 + UP, Z1 - .12), (o1 - o0 + .24, .025, .36), BRASS, .005, k); [box('Post', (x, 1.4 + UP, Z1 - .12), (.18, 2.8, .34), WALNUT, .012, k, 0, 1) for x in (o0, o1)]; letters(k, 'HIGH LIMIT', m, 2.725 + UP, -(Z1 + .055) * -1, .16, .02, LETTER, BRASS, FONT, 1.3)
    for e, x0 in ((1, o0 + .09), (-1, o1 - .09)): # curtains, drawn aside and tied
        P = []; nu, nv = 72, 22
        for v in range(nv + 1):
            y = v / nv; tie = .34 + .66 * abs(y - .42) ** .8 / .62; wide = .62 * min(1, tie) if y > .42 else .62 * min(1, .34 + 1.1 * (.42 - y))
            for u in range(nu + 1): t = u / nu; P.append((x0 + e * wide * t, UP + .02 + 2.62 * y, Z1 - .12 + .045 * sin(t * 2 * pi * 9) * (.5 + .5 * min(1, tie))))
        mesh('Curtain', P, [(v * (nu + 1) + u, v * (nu + 1) + u + 1, (v + 1) * (nu + 1) + u + 1, (v + 1) * (nu + 1) + u) for v in range(nv) for u in range(nu)] , VELVET, group=k).modifiers.new('s', 'SOLIDIFY').thickness = .006; box('Tie', (x0 + e * .12, UP + .02 + 2.62 * .42, Z1 - .12), (.26, .05, .13), BRASS, .015, k)
    for i, (x, z) in enumerate(ROOM['columns']): # square pillars of walnut and brass, with a light on every side
        c = group('Column%d' % i); y0 = high_at(x, z); box('Shaft', (x, (HIGH + y0) / 2, z), (.44, HIGH - y0, .44), WALNUT, .015, c, 0, 1); box('Plinth', (x, y0 + .16, z), (.54, .32, .54), NERO, .012, c); box('PlinthLine', (x, y0 + .335, z), (.50, .03, .50), BRASS, .004, c); box('Cap', (x, HIGH - .50, z), (.56, .28, .56), WALNUT, .02, c); box('CapLine', (x, HIGH - .66, z), (.50, .03, .50), BRASS, .004, c)
        for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)): box('ColumnGlow', (x + dx * .226, y0 + 2.55, z + dz * .226), (.02 if dx else .10, 1.5, .02 if dz else .10), SHADE, .004, c); box('GlowFrame', (x + dx * .222, y0 + 2.55, z + dz * .222), (.02 if dx else .14, 1.56, .02 if dz else .14), BRASS, .004, c)
        lamp('point', x, y0 + 2.6, z, 14, .3, (1., .74, .42), far=4.); gs.append(c)
    gs += [r, k]
    a = group('Arch'); box('Over', (0, (3.3 + HIGH) / 2, HZ1 + .13), (2 * ARCH + .4, HIGH - 3.3, .30), PLASTER, 0, a); box('OverLine', (0, 3.30, HZ1 + .13), (2 * ARCH + .1, .06, .40), BRASS, .01, a); box('OverWood', (0, 3.42, HZ1 + .13), (2 * ARCH + .3, .20, .37), WALNUT, .02, a); [box('ArchPost', (e * (ARCH + .02), 1.68, HZ1 + .13), (.30, 3.36, .40), WALNUT, .02, a, 0, 1) for e in (-1, 1)]; [box('ArchLine', (e * (ARCH - .134), 1.68, HZ1 + .13), (.012, 3.2, .05), BRASS, .003, a) for e in (-1, 1)]; return [f, *gs, a]

# ---- The slot machines: a cabinet of chrome and black, lit glass above and below, three reels behind a window. Its own measure: the front at z = +.35, whoever plays sits towards +z
# ---- Panels: a flat face of a machine, which may lean. F: where its lower edge is and which way is up along it (y and z), and out of it
def face_of(y0, z0, y1, z1): d = hypot(y1 - y0, z1 - z0); ty, tz = (y1 - y0) / d, (z1 - z0) / d; return y0, z0, ty, tz, -tz, ty
def on_face(F, x, t, h): return x, F[0] + F[2] * t + F[4] * h, F[1] + F[3] * t + F[5] * h
def corners(x0, x1, t0, t1, r, n=6): r = min(r, (x1 - x0) / 2 - 1e-5, (t1 - t0) / 2 - 1e-5); return [(cx + r * cos(radians(a + 90 * i / n)), ct + r * sin(radians(a + 90 * i / n))) for cx, ct, a in ((x1 - r, t1 - r, 0), (x0 + r, t1 - r, 90), (x0 + r, t0 + r, 180), (x1 - r, t0 + r, 270)) for i in range(n + 1)]
def shell(name, loops, mat, g, ring): # loops of as many points each, joined; ring: the last to the first, otherwise both ends are closed
    k = len(loops[0]); m = len(loops); P = [p for l in loops for p in l]; F = [(i * k + j, i * k + (j + 1) % k, (i + 1) % m * k + (j + 1) % k, (i + 1) % m * k + j) for i in range(m if ring else m - 1) for j in range(k)] + ([] if ring else [tuple(range(k)), tuple((m - 1) * k + j for j in range(k))]); o = mesh(name, P, F, mat, None, True, g); b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.recalc_face_normals(b, faces=b.faces); b.to_mesh(o.data); b.free(); o.modifiers.new('w', 'WEIGHTED_NORMAL').weight = 100; return o
def bezel(g, F, x0, x1, t0, t1, wide, h, mat, r=.02, soft=.004, low=0., name='Bezel'): q = lambda i, y: [on_face(F, x, t, y) for x, t in corners(x0 + i, x1 - i, t0 + i, t1 - i, max(.0015, r - i))]; return shell(name, [q(0, low), q(0, h - soft), q(soft * .3, h - soft * .3), q(soft, h), q(wide - soft, h), q(wide - soft * .3, h - soft * .3), q(wide, h - soft), q(wide, low)], mat, g, True)
def plate(g, F, x0, x1, t0, t1, h, mat, r=.006, soft=.002, low=0., name='Plate', art=None): # art: (material, u0, u1, v0, v1): a print on its face
    q = lambda i, y: [on_face(F, x, t, y) for x, t in corners(x0 + i, x1 - i, t0 + i, t1 - i, max(.0012, r - i))]; o = shell(name, [q(0, low), q(0, h - soft), q(soft * .3, h - soft * .3), q(soft, h)], mat, g, False)
    if art: m, u0, u1, v0, v1 = art; c = corners(x0 + soft, x1 - soft, t0 + soft, t1 - soft, max(.0012, r - soft)); mesh('Print', [on_face(F, x, t, h + .0006) for x, t in c], [tuple(range(len(c)))], m, lambda v, f: (u0 + (u1 - u0) * (c[v][0] - x0) / (x1 - x0), v0 + (v1 - v0) * (c[v][1] - t0) / (t1 - t0)), False, g)
    return o
def machine(k): # k: 0 to 2, which kind
    g = group('Slot%d' % k); w = .72; side = [(-.33, 0), (-.33, 2.00), (-.30, 2.06), (-.22, 2.09), (.10, 2.09), (.17, 2.06), (.196, 1.99), (.128, 1.515), (.02, 1.49), (.02, 1.14), (.155, 1.115), (.395, .925), (.400, .875), (.330, .795), (.310, .115), (.255, .095), (.255, 0)] # z, y from the back round over the top
    n = len(side); P = [(e * w / 2, y, z) for e in (-1, 1) for z, y in side]; bevel(mesh('Cabinet', P, [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [((i + 1) % n, i, n + i, n + (i + 1) % n) for i in range(n)], BLACK, None, True, g), .012, 3, 25)
    for e in (-1, 1): line = side[4:8] + side[10:15]; tube('Edge', [(e * (w / 2 - .003), y, z) for z, y in line], .0095, BRUSHED, 10, g); tube('EdgeGlow', [(e * (w / 2 - .018), y + .002, z + .006) for z, y in side[6:8]], .0045, GLOWS[k], 8, g); tube('EdgeGlow', [(e * (w / 2 - .018), y, z + .006) for z, y in (side[13], side[14])], .0045, GLOWS[k], 8, g)
    a0, a1 = k / 3 + .004, (k + 1) / 3 - .004
    top = face_of(1.515, .128, 1.99, .196); plate(g, top, -.325, .325, .018, .462, .008, BLACK, .018, .002, 0, 'Pane', (SLOT, a0, a1, 1 - 690 / 1200, .995)); bezel(g, top, -.338, .338, .005, .475, .020, .016, BRUSHED, .024)
    low = face_of(.115, .310, .795, .330); plate(g, low, -.322, .322, .020, .655, .006, BLACK, .018, .002, 0, 'Pane', (SLOT, a0, a1, .01, .41)); bezel(g, low, -.336, .336, .006, .669, .020, .014, BRUSHED, .024)
    kick = face_of(0, .255, .095, .255); plate(g, kick, -.345, .345, .006, .088, .004, BRUSHED, .004)
    # the window: one deep frame, the gaps between the reels, and the line that counts
    look = face_of(1.10, .075, 1.52, .075); bezel(g, look, -.348, .348, .012, .408, .062, .092, BLACK, .030, .010); bezel(g, look, -.292, .292, .068, .352, .010, .0945, CHROME, .016, .003, .06); box('WindowBack', (0, 1.31, .028), (.60, .34, .006), BLACK, 0, g); [box('Gap', (x, 1.31, .128), (.018, .30, .02), BLACK, .003, g) for x in (-.093, .093)]; [mesh('Line', [(e * .284, 1.31, .1705), (e * .300, 1.319, .1705), (e * .300, 1.301, .1705)], [(0, 1, 2) if e < 0 else (0, 2, 1)], GLOWS[0], None, False, g) for e in (-1, 1)]; box('WindowLight', (0, 1.452, .128), (.54, .006, .012), SHADE, 0, g)
    box('Rear', (0, 1.0, -.337), (.64, 1.86, .012), PANEL, .003, g, 0, 1); [box('RearLine', (0, y, -.343), (.56, .010, .006), BRASS, 0, g) for y in (.16, 1.84)]; [box('RearLine', (e * .28, 1.0, -.343), (.010, 1.69, .006), BRASS, 0, g) for e in (-1, 1)]
    # what one presses, on the slope before the window: lit keys in rings of chrome, the round one to spin; behind them the slots for bills, tickets and the card
    desk = face_of(.925, .395, 1.115, .155); plate(g, desk, -.343, .343, .010, .296, .004, BLACK, .020); bezel(g, desk, -.347, .347, .006, .300, .005, .006, BRUSHED, .022, .002)
    for i in range(4): x = -.262 + i * .098; bezel(g, desk, x - .043, x + .043, .062, .128, .006, .011, CHROME, .012, .002); plate(g, desk, x - .036, x + .036, .069, .121, .014, IVORY, .007, .003, 0, 'Key', (INKS, i / 5 + .006, (i + 1) / 5 - .006, .15, .85))
    bezel(g, desk, .168, .288, .035, .155, .010, .014, CHROME, .060, .004); plate(g, desk, .179, .277, .046, .144, .018, IVORY, .049, .005, 0, 'Spin', (INKS, .806, .994, .03, .97))
    for x0, x1, glow in ((-.305, -.215, 2), (-.165, .045, 1), (.160, .300, 2)): plate(g, desk, x0, x1, .205, .262, .016, BRUSHED, .008, .003); plate(g, desk, x0 + .012, x1 - .012, .226, .234, .0168, BLACK, .002, .0005); plate(g, desk, x0 + .012, x1 - .012, .240, .243, .0172, KEYS[glow], .001, .0004)
    tube('Rest', [(x, .893, .402) for x in np.linspace(-.335, .335, 9)], .030, HIDE, 20, g); [tube('RestEnd', [(e * .333, .893, .402), (e * .345, .893, .402)], .0315, BRUSHED, 20, g) for e in (-1, 1)]
    # the lamp on top that calls somebody
    lathe('Lamp', [(0, 2.09), (.060, 2.09), (.060, 2.100), (.042, 2.106), (.042, 2.118), (.036, 2.120)], BRUSHED, (0, 0, -.10), 32, g); lathe('LampGlass', [(.036, 2.120), (.037, 2.124), (.037, 2.205), (.034, 2.209)], GLOWS[k], (0, 0, -.10), 32, g); lathe('LampTop', [(.034, 2.209), (.041, 2.211), (.041, 2.221), (.034, 2.228), (0, 2.231)], BRUSHED, (0, 0, -.10), 32, g); lathe('LampBand', [(.0372, 2.160), (.0385, 2.161), (.0385, 2.166), (.0372, 2.167)], BRUSHED, (0, 0, -.10), 32, g); return g
STOP = .050; REEL_R = .130 # how long one of the 22 places is on a reel
def reel(k=None, at=0): # the front half of a reel, which stands still: the strip runs over it. k, at: for the pictures, which of the three and what is on the line. In the game both come with each reel, and v says how many places above the line a point is, as a part of 22
    g = group('OneReel' if k is None else 'Reel%d_%d' % (k, at)); n = 40; w = .166; a = [pi * (i / n - .5) for i in range(n + 1)]; P = [(e * w / 2, REEL_R * sin(t), REEL_R * cos(t)) for t in a for e in (-1, 1)]; up = lambda v: a[v // 2] * REEL_R / STOP / 22; mesh('Reel', P, [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(n)], REELS, (lambda v, f: (v % 2, up(v))) if k is None else (lambda v, f: ((k + v % 2) / 3, 1 - (at + .5) / 22 + up(v))), True, g); return g
def one_tile(): g = group('OneTile'); mesh('Tile', [(-.5, 0, 0), (.5, 0, 0), (.5, 1.25, 0), (-.5, 1.25, 0)], [(0, 1, 2, 3)], TILE, lambda v, f: ((0, 0), (1, 0), (1, 1), (0, 1))[v], False, g); return g # one metre wide; the game makes it smaller and says which it is

# ---- The stage in the middle: a disc that turns, whatever stands on it under a silk cloth, a rope round it
def stage():
    q = ROOM['stage']; R, h = q['r'], q['h']; g = group('Stage'); lathe('Foot', [(R + .10, 0), (R + .10, .05), (R + .02, .06), (R + .02, h - .05), (R + .06, h - .04), (R + .06, h - .005), (R - .03, h - .002)], NERO, (0, 0, 0), 128, g); lathe('Glow', [(R + .035, .062), (R + .045, .075), (R + .035, .088)], COVE, n=128, group=g); lathe('Line', [(R + .058, h - .030), (R + .068, h - .026), (R + .068, h - .012), (R + .058, h - .008)], BRASS, n=128, group=g); n = 12
    for i in range(n):
        a, b = 2 * pi * (i + .5) / n, 2 * pi * (i + 1.5) / n; r = q['rope']; p = (r * sin(a), r * cos(a)); e = (r * sin(b), r * cos(b)); lathe('RopePost', [(.13, 0), (.135, .012), (.05, .03), (.022, .05), (.022, .90), (.034, .915), (.034, .94), (.020, .955), (.034, .975), (.028, 1.0), (0, 1.01)], BRASS, (p[0], 0, p[1]), 32, g); tube('Rope', [(p[0] + (e[0] - p[0]) * t, .92 - .26 * (1 - (2 * t - 1) ** 2), p[1] + (e[1] - p[1]) * t) for t in np.linspace(0, 1, 13)], .021, VELVET, 12, g)
    d = group('StageDisc'); lathe('Disc', [(0, h), (R - .03, h)], BLACK, n=128, group=d); lathe('DiscRing', [(R - .32, h + .001), (R - .28, h + .001)], BRASS, n=128, group=d); lathe('DiscEdge', [(R - .06, h + .001), (R - .03, h + .001)], BRASS, n=128, group=d); return g, d
def covered(): # what stands on it until there is a car to win: silk that has fallen over something low and wide (casino_cloth.py)
    g = group('CoveredCar'); q = np.load(os.path.join(ART, 'cloth.npz')); ny, nx = (int(v) for v in q['n']); p = q['p'] / 2000.; h = ROOM['stage']['h']; k = min(1, (ROOM['stage']['r'] - .12) / np.hypot(p[:, 0], p[:, 1]).max()); o = mesh('Cloth', [(x * k, h + .004 + z * k, -y * k) for x, y, z in p], [(j * nx + i, j * nx + i + 1, (j + 1) * nx + i + 1, (j + 1) * nx + i) for j in range(ny - 1) for i in range(nx - 1)], SILK, lambda v, f: (v % nx / nx * 4, v // nx / ny * 6), True, g); m = o.modifiers.new('s', 'SUBSURF'); m.levels = m.render_levels = 1; o.modifiers.new('d', 'SOLIDIFY').thickness = .003; return g
def halo(): # the round ceiling over the stage: a gold bowl with light round its edge
    R = 3.5; H = HIGH; g = group('Halo'); lathe('Bowl', [(R, H - .40), (R, H - .62), (R - .10, H - .66), (R - .62, H - .66), (R - .70, H - .60), (R - .70, H - .44), (R - .9, H - .39), (0, H - .39)], CEIL, n=128, group=g); [lathe('HaloLine', [(r, y), (r + .02, y + .02), (r, y + .04)], BRASS, n=128, group=g) for r, y in ((R + .002, H - .60),)]; lathe('HaloLine', [(R - .20, H - .663), (R - .20, H - .672), (R - .24, H - .672), (R - .24, H - .663)], BRASS, n=128, group=g); lathe('HaloGlow', [(R - .74, H - .47), (R - .72, H - .455), (R - .74, H - .44)], COVE, n=128, group=g)
    n = 28; [lathe('HaloBulb', [(0, H - .705), (.030, H - .690), (.040, H - .665)], BULB, ((R - .42) * sin(2 * pi * i / n), 0, (R - .42) * cos(2 * pi * i / n)), 12, g) for i in range(n)]; return g

# ---- The wheel of fortune: turns about x = z = 0, y = the hub's height
HUB = ROOM['hub']; WHEEL_R = 1.36
def fortune():
    g = group('Fortune'); box('Base', (0, .10, -.05), (1.9, .20, .80), NERO, .015, g); box('BaseLine', (0, .205, -.05), (1.86, .014, .76), BRASS, .004, g); [box('Upright', (e * .50, 1.27, -.18), (.16, 2.2, .14), WALNUT, .015, g, 0, 1) for e in (-1, 1)]; box('Cross', (0, HUB, -.18), (1.16, .26, .12), WALNUT, .015, g); lathe('Crown', [(.05, 0), (.05, .02), (0, .02)], BRASS, (0, HUB, 0), 32, g)
    P = [(0, HUB + WHEEL_R - .10, .075), (-.055, HUB + WHEEL_R + .16, .075), (.055, HUB + WHEEL_R + .16, .075), (0, HUB + WHEEL_R - .10, .035), (-.055, HUB + WHEEL_R + .16, .035), (.055, HUB + WHEEL_R + .16, .035)]; bevel(mesh('Pointer', P, [(0, 2, 1), (3, 4, 5), (0, 1, 4, 3), (1, 2, 5, 4), (2, 0, 3, 5)], BRASS, None, True, g), .006); box('PointerArm', (0, HUB + WHEEL_R + .19, -.06), (.16, .10, .30), WALNUT, .012, g); box('Spine', (0, 2.13, -.26), (.24, 3.86, .10), WALNUT, .012, g, 0, 1); letters(g, 'WIN THE CAR', 0, HUB + WHEEL_R + .30, -.02, .34, .06, LETTER, BRASS, FONT, 1.12); box('SignFoot', (0, HUB + WHEEL_R + .27, -.03), (1.9, .035, .10), BRASS, .006, g)
    d = group('FortuneWheel'); n = 96; face = lambda r, y: [(r * sin(2 * pi * i / n), r * cos(2 * pi * i / n), y) for i in range(n)]; mesh('Face', face(WHEEL_R - .055, .045), [tuple(range(n))[::-1]], FORTUNE, lambda v, f: (.5 + .4883 * sin(2 * pi * v / n), .5 + .4883 * cos(2 * pi * v / n)), False, d); mesh('Rear', face(WHEEL_R, -.045), [tuple(range(n))], WALNUT, None, False, d)
    prof = [(WHEEL_R - .06, .045), (WHEEL_R - .055, .062), (WHEEL_R + .015, .062), (WHEEL_R + .02, .05), (WHEEL_R + .02, -.04), (WHEEL_R, -.045)]; k = len(prof); mesh('Rim', [(r * sin(2 * pi * i / n), r * cos(2 * pi * i / n), z) for i in range(n) for r, z in prof], [(i * k + j, i * k + j + 1, (i + 1) % n * k + j + 1, (i + 1) % n * k + j) for i in range(n) for j in range(k - 1)], WALNUT, None, True, d)
    for i in range(24): a = 2 * pi * (i + .5) / 24; tube('Pin', [((WHEEL_R - .02) * sin(a), (WHEEL_R - .02) * cos(a), .055), ((WHEEL_R - .02) * sin(a), (WHEEL_R - .02) * cos(a), .105)], .009, BRASS, 10, d); b = 2 * pi * i / 24; tube('RimBulb', [((WHEEL_R - .02) * sin(b), (WHEEL_R - .02) * cos(b), .058), ((WHEEL_R - .02) * sin(b), (WHEEL_R - .02) * cos(b), .074)], .014, BULB, 10, d)
    return g, d
def jackpot(): # a sign over the machines, in whose dark field the game writes what is in the pot
    g = group('Jackpot'); box('Board', (0, 0, .06), (4.6, 1.14, .12), BLACK, .02, g); box('BoardLine', (0, 0, .055), (4.7, 1.24, .10), BRASS, .02, g); letters(g, 'JACKPOT', 0, .15, .135, .34, .02, LETTER, BRASS, FONT, 1.3); box('Field', (0, -.21, .123), (3.5, .50, .006), BLACK, 0, g); n = 26
    for i in range(n): x = -2.2 + 4.4 * i / (n - 1); [tube('Bulb', [(x, y, .12), (x, y, .15)], .016, BULB, 10, g) for y in (-.51, .51)]
    return g
def board(): # what the ball fell on last: a post with a dark field, beside the wheel
    g = group('NumberBoard'); lathe('Post', [(.16, 0), (.165, .015), (.05, .04), (.025, .06), (.025, 1.30)], BRASS, n=32, group=g); box('Frame', (0, 1.86, 0), (.42, 1.16, .07), WALNUT, .012, g); box('FrameLine', (0, 1.86, .028), (.37, 1.11, .02), BRASS, .003, g); box('Field', (0, 1.86, .036), (.34, 1.08, .010), BLACK, 0, g); return g
def cash_machine():
    """Its front at z = +.26, whoever uses it stands towards +z. Steel and black glass, let into a case of walnut."""
    g = group('CashMachine'); side = [(-.27, .08), (-.27, 1.70), (.13, 1.70), (.16, 1.66), (.085, 1.225), (.120, 1.185), (.245, 1.045), (.255, 1.00), (.255, .08)]; n = len(side); w = .58; P = [(e * w / 2, y, z) for e in (-1, 1) for z, y in side]; bevel(mesh('Case', P, [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [((i + 1) % n, i, n + i, n + (i + 1) % n) for i in range(n)], BLACK, None, True, g), .008, 3, 25)
    for e in (-1, 1): box('Cheek', (e * .325, .99, .0), (.068, 1.90, .60), WALNUT, .010, g, 0, 1); box('CheekLine', (e * .325, .99, .302), (.008, 1.82, .004), BRASS, .001, g)
    box('Plinth', (0, .04, -.005), (.74, .08, .60), NERO, .006, g); box('PlinthLine', (0, .084, -.003), (.724, .008, .606), BRASS, .002, g); box('Head', (0, 1.83, -.010), (.584, .24, .56), WALNUT, .008, g); sign = face_of(1.725, .270, 1.935, .270); plate(g, sign, -.27, .27, .004, .206, .010, BLACK, .012); bezel(g, sign, -.277, .277, -.003, .213, .009, .014, BRASS, .016, .002); letters(g, 'CASH', 0, 1.785, .286, .145, .012, LETTER, BRASS, FONT, 1.35); box('HeadLight', (0, 1.706, .225), (.46, .006, .05), SHADE, 0, g)
    # the face with the screen, eight keys beside it
    up = face_of(1.225, .085, 1.66, .160); plate(g, up, -.283, .283, .004, .436, .006, BRUSHED, .014, .003); bezel(g, up, -.212, .212, .070, .372, .022, .018, BLACK, .012, .006); plate(g, up, -.192, .192, .090, .352, .008, BLACK, .003, .001, 0, 'Screen', (CASH, .003, .997, .003, .997))
    for e in (-1, 1):
        for i in range(4): t = .118 + i * .063; bezel(g, up, e * .247 - .024, e * .247 + .024, t - .015, t + .015, .003, .010, BLACK, .006, .001); plate(g, up, e * .247 - .0195, e * .247 + .0195, t - .0105, t + .0105, .014, CHROME, .004, .002)
    plate(g, up, -.022, .022, .396, .414, .009, BLACK, .009, .002); plate(g, up, -.006, .006, .399, .411, .0105, CHROME, .006, .001) # the eye above it
    # the shelf: the numbers under a hood, the slot for the card
    desk = face_of(1.045, .245, 1.185, .120); plate(g, desk, -.283, .283, .004, .184, .005, BRUSHED, .012, .002); bezel(g, desk, -.170, .050, .012, .176, .007, .026, BLACK, .012, .004)
    for i in range(16): c, r = i % 4, i // 4; x, t = -.131 + c * (.044 if c < 3 else .0455), .148 - r * .0355; q = [.0175, .0235][c == 3]; plate(g, desk, x - .0175, x - .0175 + 2 * q, t - .0130, t + .0130, .013, BRUSHED if c < 3 else [KEYS[0], KEYS[1], LEAF, BLACK][r], .004, .0025, 0, 'Key')
    bezel(g, desk, .092, .222, .060, .130, .014, .022, BLACK, .014, .005); plate(g, desk, .106, .208, .074, .116, .006, CHROME, .006, .002); plate(g, desk, .112, .202, .092, .097, .0068, BLACK, .001, .0004); bezel(g, desk, .104, .210, .072, .118, .0025, .0235, KEYS[2], .007, .0008, .018)
    # the front: receipt, cash behind its shutter, the door to the safe with lock and hinge line
    front = face_of(.08, .255, 1.00, .255); plate(g, front, -.283, .283, .612, .912, .006, BRUSHED, .012, .003); bezel(g, front, -.190, .190, .690, .800, .022, .024, BLACK, .018, .007); plate(g, front, -.168, .168, .712, .778, .010, CHROME, .004, .002); plate(g, front, -.160, .160, .742, .747, .0108, BLACK, .001, .0004); bezel(g, front, -.170, .170, .710, .780, .003, .0255, KEYS[1], .008, .0008, .020)
    bezel(g, front, -.085, .085, .846, .886, .010, .016, BLACK, .010, .004); plate(g, front, -.073, .073, .863, .868, .008, CHROME, .001, .0004)
    plate(g, front, -.283, .283, .012, .600, .008, BLACK, .010, .003); bezel(g, front, -.262, .262, .032, .580, .004, .0095, BRUSHED, .008, .001); lathe('Lock', [(0, 0)], BRASS, n=3, group=g) if 0 else None; plate(g, front, .196, .232, .300, .336, .013, CHROME, .018, .003); plate(g, front, .212, .216, .309, .327, .0136, BLACK, .001, .0004); return g
def rope_gate(): # the posts of the rope before the high-roller room and the sign on one of them; the rope itself comes off
    g = group('GatePosts'); a, b, z = GATE
    for x in (a + .06, b - .06): lathe('RopePost', [(.15, 0), (.155, .012), (.055, .03), (.024, .05), (.024, .90), (.036, .915), (.036, .94), (.022, .955), (.036, .975), (.030, 1.0), (0, 1.01)], BRASS, (x, 0, z), 40, g)
    return g
def rope(name, off):
    g = group(name); a, b, z = GATE; a, b = a + .06, b - .06; P = [(b - .012 - .05 * sin(t * 2.2), .92 - .74 * t, z + .035 + .03 * sin(t * 3)) for t in np.linspace(0, 1, 14)] if off else [(a + (b - a) * t, .92 - .24 * (1 - (2 * t - 1) ** 2), z) for t in np.linspace(0, 1, 25)]; tube('Rope', P, .023, VELVET, 14, g)
    for p, q in ((P[0], P[1]), (P[-1], P[-2])): tube('Hook', [p, tuple(p[i] + (q[i] - p[i]) * .9 for i in range(3))], .027, BRASS, 14, g)
    return g
def small_sign(name, text, high, wide=.34, small=None): # a brass plate on a post
    g = group(name); lathe('Post', [(.14, 0), (.145, .012), (.05, .03), (.016, .05), (.016, high)], BRASS, n=32, group=g); box('Plate', (0, high + .10, 0), (wide, .24, .018), BLACK, .008, g); box('PlateLine', (0, high + .10, -.002), (wide + .024, .264, .014), BRASS, .008, g); letters(g, text, 0, high + (.10 if small else .065), .0095, .085, .003, LETTER, BRASS, FONT, 1.1); small and letters(g, small, 0, high + .035, .0095, .042, .002, BRASS, BRASS, FONT, 1.1); return g
def valet_desk():
    """Where the valet stands beside: a desk of walnut and brass, and behind its little door the keys."""
    g = group('ValetDesk'); box('Desk', (0, .54, 0), (.50, 1.02, .36), PANEL, .012, g, 0, 1); box('Foot', (0, .04, 0), (.54, .08, .40), WALNUT, .01, g); box('FootLine', (0, .085, 0), (.545, .008, .405), BRASS, .002, g); box('TopLine', (0, 1.052, 0), (.545, .010, .405), BRASS, .002, g); box('Top', (0, 1.075, 0), (.56, .036, .42), NERO, .008, g); letters(g, 'VALET', 0, .72, .185, .135, .012, LETTER, BRASS, FONT, 1.2); lathe('Shade', [(.0, 1.42), (.05, 1.42), (.10, 1.34), (.098, 1.338), (.046, 1.415), (0, 1.415)], BRASS, (-.17, 0, -.08), 32, g); lathe('Bulb', [(0, 1.35), (.022, 1.36), (.026, 1.38), (.014, 1.405), (0, 1.41)], SHADE, (-.17, 0, -.08), 20, g); lathe('Stem', [(.055, 1.093), (.057, 1.10), (.010, 1.112), (.007, 1.13), (.007, 1.415)], BRASS, (-.17, 0, -.08), 24, g); box('Book', (.09, 1.103, .03), (.24, .020, .17), HIDE, .004, g, .12); box('Page', (.09, 1.114, .03), (.225, .004, .158), LABEL, .001, g, .12)
    return g
def winners(): # the board of the biggest wins: the game writes into the dark field, eight rows
    g = group('Winners'); W, H = 2.72, 1.62; box('Board', (0, H / 2, .05), (W, H, .10), WALNUT, .02, g); box('Line', (0, H / 2, .055), (W - .10, H - .10, .11), BRASS, .004, g); box('Field', (0, H / 2, .060), (W - .13, H - .13, .11), BLACK, .002, g); letters(g, 'BIGGEST WINS', 0, H - .235, .122, .155, .016, LETTER, BRASS, FONT, 1.35); box('Under', (0, H - .275, .117), (W - .4, .006, .008), BRASS, 0, g); return g
def tray(): # the waiter's, its middle on the hand
    g = group('Tray'); lathe('Dish', [(0, .004), (.168, .004), (.178, .010), (.186, .024), (.190, .025), (.188, .020), (.180, .006), (.168, 0), (0, 0)], CHROME, n=72, group=g); lathe('Mat', [(0, .0045), (.160, .0045)], BLACK, n=48, group=g); return g
def ashtray(): # heavy pressed glass with three notches, a ring of brass under it
    g = group('Ashtray'); n = 96; prof = [(0, .003), (.046, .003), (.053, .006), (.056, .013), (.0555, .022), (.053, .0255), (.049, .0260), (.045, .0245), (.041, .014), (.037, .0095), (0, .0085)]; k = len(prof); P = []
    for i in range(n):
        a = 2 * pi * i / n; d = (a * 3 / (2 * pi) + .5) % 1 - .5; cut = .0075 * max(0, 1 - (d * 2 * pi / 3 * .05 / .0062) ** 2) ** .5
        P += [(r * sin(a), y - (cut if .0225 < y else 0), r * cos(a)) for r, y in prof]
    mesh('Glass', P, [(i * k + j, (i + 1) % n * k + j, (i + 1) % n * k + j + 1, i * k + j + 1) for i in range(n) for j in range(k - 1)], PANE, None, True, g); lathe('Ring', [(.040, 0), (.0475, .0004), (.0475, .0026), (.040, .003)], BRASS, n=48, group=g); return g
def tumbler(name, drink): # a glass that somebody has left
    g = group(name); lathe('Glass', [(0, .002), (.030, .002), (.036, .010), (.040, .092), (.0385, .092), (.034, .014), (0, .012)], PANE, n=32, group=g); lathe('Drink', [(0, .013), (.033, .013), (.0355, .050), (0, .050)], drink, n=32, group=g); return g

FONT = os.path.join(bpy.app.tempdir, 'barlow.ttf')
from fontTools.ttLib import TTFont
_f = TTFont(os.path.join(ROOT, 'src', 'fonts', 'barlow-700.woff2') if os.path.exists(os.path.join(ROOT, 'src', 'fonts', 'barlow-700.woff2')) else os.path.join(ROOT, 'src', 'fonts', 'barlow-600.woff2')); _f.flavor = None; _f.save(FONT)
def seats(game):
    if game == 'blackjack': e = [(sin(radians(a)), -.42 + cos(radians(a)), radians(a)) for a in (66, 39.6, 13.2, -13.2, -39.6, -66)]
    elif game == 'poker': e = [(x := sin(radians(a)) * 1.22, z := cos(radians(a)) * .62, math.atan2(x / 1.22 ** 2, z / .62 ** 2)) for a in (125, 75, 25, -25, -75, -125)]
    elif game == 'craps': e = [] # one stands
    else: e = [(1.05, .62, 0), (.55, .62, 0), (.05, .62, 0), (-.45, .62, 0), (1.42, .02, pi / 2), (.78, -.58, pi)]
    return e
TABLES = {'blackjack': blackjack(), 'poker': poker(), 'roulette': roulette(), 'craps': craps()}; shoe(TABLES['blackjack'], .70, -.34, radians(-28)); discard(TABLES['blackjack'], -.66, -.30); ROTOR, CHAIR = rotor(), chair(); GATE = (ROOM['salon']['open'][0] + .25, ROOM['salon']['open'][1] - .25, ROOM['salon']['z1'] - .12); PLACES = {}; chips = [chip(i) for i in range(10)]
for c in range(9): # the dealer's chips, on their sides in the tray
    for k in range(2 * 13): o = put(chips[[2, 3, 3, 4, 4, 5, 6, 7, 1][c]], 0, 0, into=TABLES['blackjack']); o.matrix_world = Matrix.Translation(B(-.26 + c * .065, TOP + .015, -.530 + k * .0034)) @ Matrix.Rotation(radians(90), 4, 'X') @ Matrix.Rotation(k * 1.7, 4, 'Z')
for c, (x, k_) in enumerate(zip((-.36, -.30, -.24, -.18, -.12, -.06, 0, .06, .12, .18, .24, .30, .36), (3, 3, 4, 4, 5, 5, 6, 6, 7, 4, 3, 1, 1))): [put(chips[k_], x, -.598, k * 1.7, TOP + k * .0033, TABLES['craps']) for k in range(16 - c * 5 % 7)] # the bank's stacks at the dice, against the wall
for g in hall() + [ceiling('HallCeiling', HX0, HX1, HZ0, HZ1, *ROOM['coffers']), foyer(), ceiling('FoyerCeiling', FX0, FX1, HZ1 + .28, FZ1 + .4, 2, 1, power=14), cage()]: stand(g, 0, 0)
[stand(g, 0, 0, 0, UP) for g in bar()]
[stand(outdoors(k), 0, 0, 0, -LEVEL) for k in (outside, canopy)]
frame, glass, leaf, leafglass = front(); stand(frame, 0, 0); stand(glass, 0, 0)
for e in (-1, 1): [stand(q, e * ROOM['door'] / 2 - e * .0, ROOM['doors_z'] - .07, pi if e > 0 else 0, tag='CasinoDoor%d' % (e > 0)) for q in (leaf, leafglass)]
for t in ROOM['tables']:
    x, z, turn, game = t['x'], t['z'], radians(t['turn']), t['game']; y0 = high_at(x, z); stand(TABLES[game], x, z, turn, y0); long = {'blackjack': 1.2, 'poker': 1.5, 'roulette': 2.1, 'craps': 2.1}[game]; name = 'Pendant%d' % round(long * 10); c_ = .1 if game == 'roulette' else 0; px, pz = x + c_ * cos(turn), z - c_ * sin(turn); stand(PENDANTS.setdefault((long, y0), None) or PENDANTS.__setitem__((long, y0), pendant(long, y0)) or PENDANTS[long, y0], px, pz, turn, y0); n = 3 if long > 1.3 else 2
    for i in range(n): c = (i - (n - 1) / 2) * long / n; lamp('spot', px + c * cos(turn), 2.08 + y0, pz - c * sin(turn), {'blackjack': 30, 'poker': 17, 'roulette': 22, 'craps': 24}[game], .09, cone=128, aim=(px + c * cos(turn), 0, pz - c * sin(turn)), shadow=True, far=6.)
    world_of = lambda px, py, pz, x=x, z=z, turn=turn, y0=y0: (x + px * cos(turn) + pz * sin(turn), py + y0, z - px * sin(turn) + pz * cos(turn)); PLACES.setdefault(game, world_of); stand(ROTOR, *world_of(-1.02, 0, 0)[::2], turn, tag='CasinoRotor') if game == 'roulette' and not PAINT else None
    for i, (sx, sz, a) in enumerate(seats(game)): cx, _, cz = world_of(sx + sin(a) * .42, 0, sz + cos(a) * .42); THINGS.append([CHAIR.name, cx, LEVEL + y0, cz, turn + a, None]); PAINT and not (i == 2 and game in VIEWS and PLACES[game] is world_of) and put(CHAIR, cx, cz, turn + a + .10 * sin(i * 7.3), y0)
st = stool(); b_ = ROOM['bar']; [stand(st, b_['x'] - 4.2 + i * 1.2, b_['z'] + .82, 0, UP) for i in range(8)]; ac, lt = armchair(), low_table(); [stand(ac, x, z, radians(t), high_at(x, z)) for x, z, t in ROOM['lounge']]; glasses = [tumbler('GlassA', DRINKS[0]), tumbler('GlassB', DRINKS[4])]; [(stand(lt, x, z, 0, high_at(x, z)), [stand(glasses[i], x + .24 * sin(i * 2.4 + x), z + .24 * cos(i * 2.4 + x), i, high_at(x, z) + .463) for i in range(2)], lamp('spot', x, HIGH - .5, z, 40, .15, cone=70, aim=(x, 0, z), far=7.)) for x, z in ROOM['low']]; [stand(glasses[i % 2], x, b_['z'] + .12, i, UP + 1.13) for i, x in enumerate((-3.6, -1.3, 1.9))]
low_stool = stool('SlotStool', .11); SLOTS = [machine(k) for k in range(3)]; REEL3 = {}
for i, (x, z, t, k) in enumerate(ROOM['machines']):
    y0, t = high_at(x, z), radians(t); stand(SLOTS[k], x, z, t, y0); stand(low_stool, x + sin(t) * .86, z + cos(t) * .86, 0, y0)
    for q in range(3) if PAINT else (): at = luck.randrange(22); o = put(REEL3.get((q, at)) or REEL3.setdefault((q, at), reel(q, at)), 0, 0); o.matrix_world = Matrix.Translation(B(x, 1.31 + y0, z)) @ Matrix.Rotation(t, 4, 'Z') @ Matrix.Translation(B((q - 1) * .186, 0, .0))
for x in (-15.0, -10.1): lamp('area', x, high_at(x, 0) + 1.75, -4.5 if x < -12 else -3.0, 26, 9.5 if x < -12 else 6.5, (1., .55, .32), aim=(x + 1, 0, -4.5 if x < -12 else -3.0), far=5., long=.3)
q = ROOM['stage']; base, disc = stage(); stand(base, q['x'], q['z']); stand(disc, q['x'], q['z'], tag='CasinoStage'); stand(covered(), q['x'], q['z'], .62, tag='CasinoPrize'); stand(halo(), q['x'], q['z']); stand(chandelier('GrandChandelier', ((1.75, .62, .55), (1.32, .92, .55), (.92, 1.22, .55), (.52, 1.52, .60)), HIGH - .04), q['x'], q['z']); lamp('point', q['x'], HIGH - 1.4, q['z'], 210, .9, (1., .80, .55), far=11., shadow=True)
for i in range(4): a = pi / 4 + i * pi / 2; lamp('spot', q['x'] + 3.08 * sin(a), HIGH - .72, q['z'] + 3.08 * cos(a), 230, .10, (1., .86, .68), cone=58, aim=(q['x'], .6, q['z']), far=8.)
q = ROOM['fortune']; still, spins = fortune(); stand(still, q['x'], q['z']); stand(spins, q['x'], q['z'], 0, HUB, tag='CasinoFortune'); [lamp('spot', q['x'] + e * 1.6, HIGH - .6, q['z'] + 2.6, 120, .10, (1., .86, .66), cone=46, aim=(q['x'], HUB, q['z']), far=7.) for e in (-1, 1)]
jx, jz = ROOM['jackpot']; stand(jackpot(), jx, jz, pi / 2, 3.72)
for t in ROOM['tables']:
    if t['game'] == 'roulette': T_ = radians(t['turn']); stand(board(), t['x'] - 1.55 * cos(T_) - .95 * sin(T_) * 1, t['z'] + 1.55 * sin(T_) - .95 * cos(T_) * 1, T_)
if PAINT: BIG = [mesh('Digit', [(-.5, 0, 0), (.5, 0, 0), (.5, 1.25, 0), (-.5, 1.25, 0)], [(0, 1, 2, 3)], TILE, lambda v, f, n=n: ((n % 8 + (v in (1, 2))) / 8, 1 - (n // 8 + (v < 2)) / 12), False, group('Digit%d' % i)) for i, n in enumerate((47, 39, 41, 48, 45, 38, 42))]; [setattr(o := put(o_.users_collection[0], jx + .135, jz + 1.05 - i * .35, pi / 2, 3.72 - .43), 'scale', (.33, .33, .33)) for i, o_ in enumerate(BIG)]
[lamp('area', x_, HIGH - .5, -13.1, 60, 1.6, (1., .80, .56), aim=(x_, 0, -13.1), far=8.) for x_ in (-14.2, -11.9)] # over the dice
x, z, t = ROOM['atm']; stand(cash_machine(), x, z, radians(t)); lamp('spot', x, HIGH - .6, z - 1.6, 60, .08, cone=40, aim=(x, 1.0, z), far=6.); x, z, t = ROOM['wins']; stand(winners(), x, z, radians(t), 1.3); [lamp('spot', x + e * .7, HIGH - .6, z - 1.9, 60, .08, cone=40, aim=(x + e * .5, 2.1, z), far=6.) for e in (-1, 1)]
x, z, t = ROOM['desk']; stand(valet_desk(), x, z, radians(t), -LEVEL); reserved = small_sign('Reserved', 'RESERVED', .95, .44, 'BLACK CARD'); [stand(reserved, e * x, z, 0, -LEVEL) for e in (-1, 1) for x, z in ROOM['reserved']]
stand(rope_gate(), 0, 0, 0, UP); stand(rope('GateShut', False), 0, 0, 0, UP, tag='CasinoGateShut'); PAINT or stand(rope('GateOpen', True), 0, 0, 0, UP, tag='CasinoGateOpen'); stand(small_sign('GoldSign', 'HIGH LIMIT', 1.12, .46, 'GOLD CARD'), GATE[1] + .42, GATE[2] + .30, 0, UP)
if PAINT: # what the game writes on the board of the biggest wins, for the picture
    TILE_ = {}; code = lambda c: 47 if c == '$' else 48 if c == ',' else 37 + int(c) if c.isdigit() else 50 + ord(c) - 65 if c.isalpha() else 49
    def say(t, x, y, z, w, turn=0):
        for i, c in enumerate(t):
            if c == ' ': continue
            n = code(c); g = TILE_.get(n) or TILE_.setdefault(n, group('T%d' % n)); g.objects or mesh('Digit', [(-.5, 0, 0), (.5, 0, 0), (.5, 1.25, 0), (-.5, 1.25, 0)], [(0, 1, 2, 3)], TILE, lambda v, f, n=n: ((n % 8 + (v in (1, 2))) / 8, 1 - (n // 8 + (v < 2)) / 12), False, g); o = put(g, x + i * w * cos(turn), z - i * w * sin(turn), turn, y); o.scale = (w / .94 * .98,) * 3
    x, z, t = ROOM['wins']; t = radians(t)
    for i, (a, b, c) in enumerate((('COLE', '$1,240,000', 'SLOTS'), ('SAM', '$412,500', 'CRAPS'), ('ALEX', '$96,000', 'ROULETTE'))): Y = 1.3 + 1.62 - .435 - i * .139; q = lambda d: (x + d * cos(t) + .118 * sin(t), Y, z - d * sin(t) + .118 * cos(t)); say(a, *q(-1.18), .080, t); say(b, *q(.52 - len(b) * .080), .080, t); say(c, *q(.62), .070, t)
stand(chandelier(), 0, (HZ1 + FZ1) / 2); lamp('point', 0, HIGH - 1.3, (HZ1 + FZ1) / 2, 46, .3, (1., .78, .52), far=7.)
cone, hedge = topiary('Topiary', 'cone'), topiary('Hedge', 'hedge'); [stand(cone, e * 3.0, 12.0, e) for e in (-1, 1)]; [stand(hedge, e * x, 12.0) for e in (-1, 1) for x in (4.9, 7.8)]; [stand(cone, x, z, x) for x, z in ROOM['plants']]

# ---- For Unreal
def write():
    D = bpy.context.evaluated_depsgraph_get(); os.makedirs(OUT, exist_ok=True); models = []
    def gather(g, M, parts):
        for o in g.objects:
            if o.type == 'EMPTY': gather(o.instance_collection, M @ (o.matrix_world if o.matrix_world != Matrix() else o.matrix_basis), parts); continue
            e = o.evaluated_get(D); me = bpy.data.meshes.new_from_object(e, depsgraph=D); X = np.array(M @ o.matrix_basis); me.calc_loop_triangles(); n = len(me.loops); V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', V); V = V.reshape(-1, 3) @ X[:3, :3].T + X[:3, 3]; N = np.empty(n * 3); me.corner_normals.foreach_get('vector', N); N = N.reshape(-1, 3) @ np.linalg.inv(X[:3, :3]); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); U = np.empty(n * 2); me.uv_layers[0].data.foreach_get('uv', U); U = U.reshape(-1, 2); L = np.empty(n, 'i4'); me.loops.foreach_get('vertex_index', L); T = np.empty(len(me.loop_triangles) * 3, 'i4'); me.loop_triangles.foreach_get('loops', T); slot = me.materials[0].name; P = V[L]
            Q = np.concatenate([np.stack([P[:, 1], P[:, 0], P[:, 2]], 1), np.stack([N[:, 1], N[:, 0], N[:, 2]], 1), np.stack([U[:, 0], 1 - U[:, 1]], 1)], 1)[T]; parts.setdefault(slot, []).append(Q); bpy.data.meshes.remove(me)
    todo = {g.name: g for g in (bpy.data.collections[t[0]] for t in THINGS)}; todo.update({g.name: g for g in (one_card(), one_chip(), ball(), button(), reel(), one_tile(), one_die(), puck(), tray(), ashtray())}); D = bpy.context.evaluated_depsgraph_get(); [SCENE.collection.children.link(g) for g in todo.values()]; [SCENE.collection.children.link(c) for c in chips]; bpy.context.view_layer.update(); D = bpy.context.evaluated_depsgraph_get(); total = 0
    for name, g in todo.items():
        parts = {}; gather(g, Matrix(), parts); S = []; Vs, Is, base = [], [], 0
        for slot, q in parts.items():
            q = np.concatenate(q).reshape(-1, 3, 8); f = np.cross(q[:, 1, :3] - q[:, 0, :3], q[:, 2, :3] - q[:, 0, :3]); q = q[np.linalg.norm(f, axis=1) > 1e-12]; f = np.cross(q[:, 1, :3] - q[:, 0, :3], q[:, 2, :3] - q[:, 0, :3]); w = (f * q[:, :, 3:6].sum(1)).sum(1) > 0; q[w] = q[w][:, ::-1]; v, i = np.unique(np.round(q.reshape(-1, 8), 5).astype('<f4'), axis=0, return_inverse=True); Vs.append(v); Is.append(i.reshape(-1) + base); base += len(v); S.append((slot, i.size))
        V, I = np.concatenate(Vs).astype('<f4'), np.concatenate(Is).astype('<i4'); assert np.isfinite(V).all(); total += I.size // 3
        with open(f'{OUT}/SM_Ca{name}.rmesh', 'wb') as f: f.write(b'RMSH' + struct.pack('<2i', len(V), len(S))); [f.write(s.encode().ljust(64, b'\0') + struct.pack('<i', c)) for s, c in S]; f.write(V.tobytes() + I.tobytes())
        models.append(dict(file='SM_Ca' + name, slots=[s for s, _ in S], triangles=I.size // 3, low=V[:, :3].min(0).round(3).tolist(), high=V[:, :3].max(0).round(3).tolist()))
    from PIL import Image
    for k in {q['art'] for q in LOOKS.values() if q['art']}: Image.open(os.path.join(ART, k + '.jpg')).convert('RGB').save(f'{OUT}/T_CaArt_{k}_C.png', compress_level=3)
    a = np.asarray(Image.open(os.path.join(ART, 'slot_reels.jpg')).convert('RGB'), 'f4') ** 2.2; n = len(a); r = n * 3 // 22; q = np.cumsum(np.concatenate([a[-r:], a, a[:r + 1]]), 0, dtype='f8'); Image.fromarray(np.uint8(np.clip(((q[2 * r + 1:][:n] - q[:n]) / (2 * r + 1)), 0, 255 ** 2.2) ** (1 / 2.2))).save(f'{OUT}/T_CaArt_slot_reels_fast_C.png', compress_level=3) # the reels as one sees them while they run: every picture drawn out along the way it goes
    json.dump(dict(models=models, looks=LOOKS, things=THINGS, lamps=LAMPS), open(f'{OUT}/casino_parts.json', 'w'), default=float); print(len(models), 'models,', total, 'triangles,', len(THINGS), 'things,', len(LAMPS), 'lamps'); [print('  %-14s %7d' % (m['file'][5:], m['triangles'])) for m in sorted(models, key=lambda m: -m['triangles'])[:9]]
if not PAINT: write(); sys.exit()

# ---- Pictures
G = {'Rotor': ROTOR, **{f'Chip{i}': c for i, c in enumerate(chips)}}
def things(game, x, z, turn, y=0):
    base = Matrix.Translation(B(x, y, z)) @ Matrix.Rotation(turn, 4, 'Z')
    for line in open(os.path.join(LIES, game + '.txt')):
        kind, face, px, py, pz, yaw, over, tilt = (float(v) for v in line.split()); kind, face = int(kind), int(face)
        if kind == 9: spin = px; continue
        if kind == 0: key = f'Card{min(face, 52)}'; make = lambda: card(min(face, 52))
        elif kind == 1: key = f'Chip{face}'; make = lambda: chip(face)
        else: key, make = {2: ('Button', button), 3: ('Ball', ball), 4: ('OneDie', one_die), 5: ('OnOff', puck)}[kind]
        if key not in G: G[key] = make()
        o = bpy.data.objects.new(key, None); o.instance_type = 'COLLECTION'; o.instance_collection = G[key]; SCENE.collection.objects.link(o); 
        if kind == 4: o.matrix_world = base @ Matrix.Translation(B(px, py + .0095, pz)) @ Matrix.Rotation(yaw, 4, 'Z') @ Matrix.Rotation(-tilt, 4, 'X') @ {1: Matrix(), 6: Matrix.Rotation(pi, 4, 'X'), 2: Matrix.Rotation(-pi / 2, 4, 'X'), 5: Matrix.Rotation(pi / 2, 4, 'X'), 3: Matrix.Rotation(-pi / 2, 4, 'Y'), 4: Matrix.Rotation(pi / 2, 4, 'Y')}[face]; continue
        if kind == 5: o.matrix_world = base @ Matrix.Translation(B(px, py + .007, pz)) @ Matrix.Rotation(0 if face else pi, 4, 'Y'); continue
        o.matrix_world = base @ Matrix.Translation(B(px, py + (.0003 if over > .5 else 0), pz)) @ Matrix.Rotation(yaw, 4, 'Z') @ (Matrix.Translation((0, .0444, 0)) @ Matrix.Rotation(-tilt, 4, 'X') @ Matrix.Translation((0, -.0444, 0)) if tilt else Matrix()) @ Matrix.Rotation(pi * over, 4, 'Y')
    if game == 'roulette': o = put(ROTOR, 0, 0); o.matrix_world = base @ Matrix.Translation(B(-1.02, 0, 0)) @ Matrix.Rotation(spin, 4, 'Z')
for t in ROOM['tables']: things(t['game'], t['x'], t['z'], radians(t['turn']), high_at(t['x'], t['z']))
def camera(eye, at, lens): c = bpy.data.cameras.new('C'); c.sensor_width = 36; c.lens = lens; c.dof.use_dof = True; c.dof.aperture_fstop = 5.6; c.dof.focus_distance = (Vector(at) - Vector(eye)).length; o = bpy.data.objects.new('C', c); o.location = B(*eye); o.rotation_euler = (Vector(B(*at)) - Vector(B(*eye))).to_track_quat('-Z', 'Y').to_euler(); SCENE.collection.objects.link(o); return o
world = bpy.data.worlds.new('W'); SCENE.world = world; world.use_nodes = True; nt = world.node_tree; back = nt.nodes['Background']; ramp = nt.nodes.new('ShaderNodeValToRGB'); sep = nt.nodes.new('ShaderNodeSeparateXYZ'); tc = nt.nodes.new('ShaderNodeTexCoord'); nt.links.new(tc.outputs['Generated'], sep.inputs[0]); nt.links.new(sep.outputs[2], ramp.inputs[0]); nt.links.new(ramp.outputs[0], back.inputs[0]); e = ramp.color_ramp.elements; e[0].color = (.30, .13, .075, 1); e[1].color = (.012, .022, .055, 1); e[1].position = .75; q = e.new(.16); q.color = (.085, .070, .105, 1) # an evening sky
Mat('Lot', (.030, .030, .032), .34, surf='Plaster', size=(1.1, 1.1), bump=3., own=False); flat('Ground', [(-90, -60), (-90, 120), (90, 120), (90, -60)], -LEVEL - .001, bpy_mat('Lot')) if any(v in ('outside', 'door', 'valet') for v in VIEWS) else None
w, h = (int(v) for v in OPT.get('size', '1280x720').split('x')); R = SCENE.render; R.engine = 'CYCLES'; C = SCENE.cycles; C.device = 'CPU'; C.samples = int(OPT.get('rays', 64)); C.use_denoising = True; C.max_bounces = 6; C.use_adaptive_sampling = True; C.sample_clamp_indirect = 4; R.resolution_x, R.resolution_y = w, h; SCENE.view_settings.view_transform = 'AgX'; SCENE.view_settings.look = 'AgX - Medium High Contrast'; SCENE.view_settings.exposure = float(OPT.get('light', .35)); R.image_settings.file_format = 'JPEG'; R.image_settings.quality = 92
for v in VIEWS:
    if v in ROOM['views']: eye, at, lens = ROOM['views'][v]; eye, at = ([q[0], q[1] - (LEVEL if v in ('outside', 'door', 'valet') else 0), q[2]] for q in (eye, at)); SCENE.camera = camera(eye, at, lens)
    else: px, pz, a = seats(v)[2]; f = PLACES[v]; to = {'blackjack': (.12, TOP, -.02), 'poker': (.22, TOP, .17), 'roulette': (-.05, TOP, .02)}[v]; SCENE.camera = camera(f(px + sin(a) * .22, TOP + .50, pz + cos(a) * .22), f(*to), 19 if v != 'roulette' else 16)
    R.filepath = os.path.join(OUT, f'casino_{v}.jpg'); bpy.ops.render.render(write_still=True)
