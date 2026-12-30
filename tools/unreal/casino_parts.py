"""Builds the casino in Blender's own language: tables, chairs, wheel, cards and chips, the hall with its bar and cash desk, the way in, and the house from outside. Paints pictures of it, and writes it for Unreal.
    pip install bpy numpy          (Python 3.13), or run it inside Blender 5
    python tools/unreal/casino_parts.py paint <folder of what lies on the tables, from unreal/Tests/Felt.cpp> <folder for the pictures> [blackjack roulette poker room bar door outside ...] [size=1280x720] [rays=64]
    python tools/unreal/casino_parts.py write unreal/Import/Casino        .rmesh files (see car_parts.py), casino_parts.json: what each is made of, what stands where, every lamp
After casino_surfaces.py. Metres. casino/room.json is the plan. The tables' own measure is that of Net/Felt.cpp (x right, y up, z towards the players), the house's own is the same with z towards the road, and so are all numbers here: change both. Blender's is x, -z, y; an .rmesh has -z ahead, x to the right, y up."""
import bpy, bmesh, json, math, os, random, struct, sys, numpy as np
from math import sin, cos, pi, radians, hypot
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
PLASTER = Mat('Plaster', (.62, .51, .37), .52, surf='Plaster', size=(1.5, 1.5)); DAMASK = Mat('Damask', (.085, .020, .026), .5, surf='Cloth', size=(.06, .06), sheen=.3); CEIL = Mat('Ceiling', (.36, .30, .23), .55, surf='Plaster', size=(1.5, 1.5)); CARPET = Mat('Carpet', (1, 1, 1), .5, art='carpet', surf='Pile', size=(.22 / 1.05, .22 / 1.05), sheen=.3, own=False); CARPET.m.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value = .97; RUNNER = Mat('Runner', (.20, .012, .018), .97, surf='Pile', size=(.22, .22), sheen=.3, own=False)
FELTS = {k: Mat('Felt_' + k, (1, 1, 1), .93, art='felt_' + k, surf='Cloth', size=q, sheen=.35, own=False, spec=.2) for k, q in dict(blackjack=(.025, .039), poker=(.024, .0444), roulette=(.02, .043)).items()}; CARD = Mat('Card', (1, 1, 1), .33, art='cards', coat=.25); CHIP = Mat('Chip', (1, 1, 1), .42, art='chips', coat=.06); RING = Mat('Ring', (1, 1, 1), .3, art='wheel_numbers', coat=.5); PAINTINGS = Mat('Paintings', (1, 1, 1), .6, art='paintings'); IVORY = Mat('Ivory', (.9, .87, .8), .16, coat=.6)
POCKETS = [Mat('PocketGreen', (.01, .16, .05), .3, coat=.4), Mat('PocketRed', (.36, .008, .012), .3, coat=.4), Mat('PocketBlack', (.010, .010, .011), .3, coat=.4)]
SHADE = Mat('Shade', (1., .74, .42), glow=2.2); COVE = Mat('Cove', (1., .70, .40), glow=9.); BULB = Mat('Bulb', (1., .72, .38), glow=26.); LETTER = Mat('Letter', (1., .62, .28), glow=5.); CRYSTAL = Mat('Crystal', (1., .86, .66), .05, glow=1.3, coat=1.); PANE = Mat('Pane', (.85, .9, .88), .02, glass=True); LEAF = Mat('Leaf', (.045, .085, .022), .5, leaf=True); SOIL = Mat('Soil', (.03, .02, .013), .95)
DRINKS = [Mat('Drink%d' % i, c, .06, coat=1.) for i, c in enumerate(((.10, .030, .004), (.008, .030, .010), (.17, .17, .15), (.040, .006, .004), (.22, .10, .014)))]; LABEL = Mat('Label', (.72, .66, .52), .7)

# ---- Shapes. Points are given in the measure of the table or the house. Without a picture place of its own, a face takes it from its metres, the grain along the longest side
def mesh(name, P, F, mat, uv=None, smooth=True, group=None, Q=None, grain=None):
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
def stand(g, x, z, turn=0, y=0, tag=None): THINGS.append([g.name, x, y, z, turn, tag]); return put(g, x, z, turn, y) # a thing of the house, for the picture and for Unreal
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
    g = group('Roulette'); path = rounded(-1.47, 1.40, -.60, .62, .16); flat('Felt', path[::-1], TOP, FELTS['roulette'], lambda x, z: ((x + 1.5) / 3, 1 - (z + .7) / 1.4), g); sweep('Rail', path, [(o * .82, y) for o, y in PAD], HIDE, True, g); sweep('Trim', path, [(.070, TOP - .046), (.098, TOP - .046), (.101, TOP - .053), (.098, TOP - .060), (.070, TOP - .060)], BRASS, True, g)
    sweep('Apron', path, [(-.02, TOP - .060), (.082, TOP - .060), (.076, TOP - .085), (.055, TOP - .100), (.050, TOP - .185), (.036, TOP - .200), (-.02, TOP - .200)], WALNUT, True, g); flat('Under', path, TOP - .19, WALNUT, group=g)
    for x in (-.98, 0, .95): pedestal(g, x, 0, .165)
    X = -1.02; lathe('Bowl', [(.36, TOP), (.408, TOP + .002), (.417, TOP + .030), (.417, TOP + .086), (.411, TOP + .096), (.400, TOP + .098), (.393, TOP + .092), (.391, TOP + .072), (.380, TOP + .064), (.352, TOP + .043), (.336, TOP + .032), (.334, TOP + .002)], WALNUT, (X, 0, 0), 128, g); lathe('BowlRim', [(.3905, TOP + .0725), (.3915, TOP + .078), (.3895, TOP + .0835)], BRASS, (X, 0, 0), 128, g)
    for i in range(8): # the diamonds the ball strikes
        a = 2 * pi * i / 8; r, t = .363, (.018, .006) if i % 2 else (.006, .018); c, s = cos(a), sin(a); at = lambda u, v, h: (X + s * (r + v) + c * u, TOP + .0515 + v * .75 + h, c * (r + v) - s * u); mesh('Diamond', [at(-t[0], 0, 0), at(0, -t[1], 0), at(t[0], 0, 0), at(0, t[1], 0), at(0, 0, .007)], [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)], BRASS, group=g, smooth=False)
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
    g = group('Chair'); s = box('Seat', (0, .645, 0), (.47, .10, .46), SEAT, .04, g); s.modifiers['b'].segments = 6; box('Frame', (0, .585, 0), (.45, .04, .44), WALNUT, .008, g); P = []; n = 14; rows = 9
    for sg in (0, 1): # the back: bent round whoever sits there, thicker in the middle
        for j in range(rows):
            v = j / (rows - 1); y = .70 + .43 * v
            for i in range(n + 1): u = i / n * 2 - 1; w = .235 * (1 + .06 * v); thick = .036 * (1 - abs(u) ** 6 * .8) * (1 - abs(2 * v - 1) ** 8 * .8); lift = -.035 * u * u * v ** 3; P.append((u * w, y + lift, .215 + .06 * v - .065 * u * u + (thick if sg else -thick)))
    k = n + 1; h = rows * k; F = [(a, a + 1, a + k + 1, a + k) for j in range(rows - 1) for i in range(n) for a in [j * k + i]] + [(h + a, h + a + k, h + a + k + 1, h + a + 1) for j in range(rows - 1) for i in range(n) for a in [j * k + i]]; edge = [i for i in range(n)] + [j * k + n for j in range(rows - 1)] + [(rows - 1) * k + i for i in range(n, 0, -1)] + [j * k for j in range(rows - 1, 0, -1)]; F += [(edge[i], h + edge[i], h + edge[(i + 1) % len(edge)], edge[(i + 1) % len(edge)]) for i in range(len(edge))]; o = mesh('BackRest', P, F, SEAT, group=g); m = o.modifiers.new('s', 'SUBSURF'); m.levels = m.render_levels = 1
    for x in (-1, 1):
        for z in (-1, 1): q = [(.188 * x + a, .57, .182 * z + b) for a, b in ((-.019, -.019), (.019, -.019), (.019, .019), (-.019, .019))] + [(.225 * x + a, 0, .220 * z + b) for a, b in ((-.012, -.012), (.012, -.012), (.012, .012), (-.012, .012))]; bevel(mesh('Leg', q, [(0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)], WALNUT, group=g), .003); lathe('Cap', [(.018, 0), (.018, .035), (.016, .038)], BRASS, (.224 * x, 0, .219 * z), 20, g)
        box('Post', (.205 * x, .72, .200), (.028, .27, .024), WALNUT, .006, g); box('Rung', (.212 * x, .24, 0), (.016, .022, .40), WALNUT, .004, g)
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
    mesh('Face', [(x, .0002, z) for x, z in path], [tuple(range(n))[::-1]], Mat('CardFace', art='cards'), lambda v, f: (face(1)(v, f)[0], 1 - face(1)(v, f)[1]), False, g); mesh('Back', [(x, 0, z) for x, z in path], [tuple(range(n))], Mat('CardBack', art='cards'), lambda v, f: (face(-1)(v, f)[0], 1 - face(-1)(v, f)[1]), False, g); mesh('Edge', [(x, y, z) for y in (.0002, 0) for x, z in path], [(j, (j + 1) % n, n + (j + 1) % n, n + j) for j in range(n)], IVORY, None, False, g); return g
def one_chip():
    g = group('OneChip'); r, h, n = .0195, .0033, 40; ring = lambda a, y: [(a * sin(2 * pi * j / n), y, a * cos(2 * pi * j / n)) for j in range(n)]
    for name, y, s in (('Top', h, 1), ('Under', 0, -1)): P = ring(r * .985, y); mesh(name, P, [tuple(range(n)) if s > 0 else tuple(range(n))[::-1]], Mat('ChipFace', art='chips') if s > 0 else bpy_mat('ChipFace'), lambda v, f, P=P, s=s: (.5 + s * P[v][0] / r * .497, 1 - (.5 + P[v][2] / r * .497)), False, g)
    P = ring(r * .985, 0) + ring(r, h * .15) + ring(r, h * .85) + ring(r * .985, h); mesh('Ring', P, [(k * n + j, k * n + (j + 1) % n, (k + 1) * n + (j + 1) % n, (k + 1) * n + j) for k in range(3) for j in range(n)], Mat('ChipRing', art='chips'), lambda v, f: ((n if v % n == 0 and f % n == n - 1 else v % n) / n, 1 - (.12 + .76 * (v // n) / 3)), True, g); return g
class bpy_mat: # a material that has been made already
    def __init__(s, name): s.name, s.m = name, bpy.data.materials[name]

# ---- The house
HX0, HX1, HZ0, HZ1 = ROOM['hall']; FX0, FX1, FZ0, FZ1 = ROOM['foyer']; HIGH = ROOM['high']; ARCH = ROOM['arch']; LEVEL = ROOM['floor']
def lamp(kind, x, y, z, power, size, color=(1., .80, .56), cone=0, aim=None, shadow=False, far=8., long=0):
    """kind: spot, area or point. power: watts, as Blender counts them; unreal_casino.py makes candela of them."""
    LAMPS.append(dict(kind=kind, at=[x, y, z], power=power, size=size, color=color, cone=cone, aim=aim, shadow=shadow, far=far, long=long))
    if not PAINT: return
    d = bpy.data.lights.new('L', kind.upper()); d.energy = power; d.color = color
    if kind == 'spot': d.spot_size = radians(cone); d.spot_blend = .7; d.shadow_soft_size = size
    elif kind == 'point': d.shadow_soft_size = size
    else:
        d.size = size
        if long: d.shape = 'RECTANGLE'; d.size_y = long
    o = bpy.data.objects.new('L', d); o.location = B(x, y, z); SCENE.collection.objects.link(o); o.visible_camera = o.visible_glossy = kind != 'area'
    if aim: o.rotation_euler = (Vector(B(*aim)) - Vector(o.location)).to_track_quat('-Z', 'Y').to_euler()
def pendant(long): # a long lamp of brass and glass over a table
    g = group('Pendant%d' % round(long * 10)); n = 3 if long > 1.3 else 2; box('Bar', (0, 2.34, 0), (long, .022, .022), BRASS, .006, g); [box('Rod', (d * long * .36, (2.35 + HIGH - .02) / 2, 0), (.010, HIGH - 2.37, .010), BRASS, 0, g) for d in (-1, 1)]; [lathe('Rose', [(0, HIGH - .06), (.05, HIGH - .055), (.06, HIGH - .02), (.06, HIGH)], BRASS, (d * long * .36, 0, 0), 32, g) for d in (-1, 1)]
    for i in range(n): c = (i - (n - 1) / 2) * long / n; lathe('Hood', [(.185, 2.09), (.190, 2.092), (.172, 2.16), (.115, 2.245), (.045, 2.285), (.030, 2.33), (.0, 2.335)], BLACK, (c, 0, 0), 48, g); lathe('HoodRim', [(.184, 2.086), (.192, 2.088), (.192, 2.096), (.184, 2.098)], BRASS, (c, 0, 0), 48, g); lathe('Bulb', [(0, 2.135), (.05, 2.14), (.075, 2.165), (.06, 2.20), (0, 2.21)], SHADE, (c, 0, 0), 32, g); lathe('Within', [(.180, 2.098), (.166, 2.16), (.110, 2.238), (.04, 2.278)], BRASS, (c, 0, 0), 48, g)
    return g
def wall(g, a, b, inward, high=HIGH, pictures=(), sconces=True, upper=None):
    """A wall from a to b: walnut panels below, framed plaster above, lamps between. pictures: which panels have one."""
    L = hypot(b[0] - a[0], b[1] - a[1]); t = math.atan2(-(b[1] - a[1]), b[0] - a[0]); at = lambda s, o=0: (a[0] + cos(t) * s + inward[0] * o, a[1] - sin(t) * s + inward[1] * o); n = max(1, round(L / 1.35)); w = L / n
    def piece(s, y, l, h, o, d, mat, e=.006, grain=None): p = at(s, o); box('W', (p[0], y, p[1]), (l, h, d), mat, e, g, t, grain)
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
            q = [at(c + e * Hx / 2, .022) for e in (-1, 1)]; third = (i + round(a[0])) % 3; mesh('Picture', [(q[0][0], my - Hy / 2, q[0][1]), (q[1][0], my - Hy / 2, q[1][1]), (q[1][0], my + Hy / 2, q[1][1]), (q[0][0], my + Hy / 2, q[0][1])], [(0, 1, 2, 3)] if (cos(t) * inward[1] + sin(t) * inward[0]) > 0 else [(3, 2, 1, 0)], PAINTINGS, lambda v, f: ((third + ((v in (1, 2)) if (cos(t) * inward[1] + sin(t) * inward[0]) > 0 else (v in (0, 3)))) / 3, float(v > 1)), False, g); p = at(c, .16); tube('PictureLamp', [(p[0] - cos(t) * .16, my + Hy / 2 + .13, p[1] + sin(t) * .16), (p[0] + cos(t) * .16, my + Hy / 2 + .13, p[1] - sin(t) * .16)], .016, BRASS, 12, g)
        if sconces and i and i % 2 == 0: q = at(i * w, .035); box('SconcePlate', (q[0], 2.02, q[1]), (.07, .30, .03), BRASS, .008, g, t); q = at(i * w, .12); lathe('SconceShade', [(.050, 1.99), (.082, 2.21)], SHADE, (q[0], 0, q[1]), 32, g); lathe('SconceCup', [(0, 1.93), (.022, 1.935), (.054, 1.985), (.052, 1.995)], BRASS, (q[0], 0, q[1]), 32, g); lamp('area', q[0], 2.26, q[1], 9, .13, aim=(q[0], 5, q[1]), far=3.)
def ceiling(name, x0, x1, z0, z1, nx, nz, bw=.28, deep=.36, power=20):
    g = group(name); H = HIGH; flat('Ceil', [(x0, z0), (x1, z0), (x1, z1), (x0, z1)], H, CEIL, group=g); W, D = x1 - x0, z1 - z0
    for i in range(nx + 1): box('Beam', (x0 + W * i / nx, H - deep / 2, (z0 + z1) / 2), (bw, deep, D), WALNUT, .02, g); box('BeamLine', (x0 + W * i / nx, H - deep - .004, (z0 + z1) / 2), (.05, .012, D), BRASS, .004, g)
    for j in range(nz + 1): box('Beam', ((x0 + x1) / 2, H - deep / 2 - .001, z0 + D * j / nz), (W, deep + .002, bw), WALNUT, .02, g)
    for i in range(nx):
        for j in range(nz):
            cx, cz, w, d = x0 + W * (i + .5) / nx, z0 + D * (j + .5) / nz, W / nx - bw, D / nz - bw
            for a, b, l, k in ((0, -d / 2 + .07, w, .10), (0, d / 2 - .07, w, .10), (-w / 2 + .07, 0, .10, d), (w / 2 - .07, 0, .10, d)): box('Ledge', (cx + a, H - .20, cz + b), (l, .05, k), WALNUT, .008, g)
            for a, b, l, k in ((0, -d / 2 + .05, w - .1, .03), (0, d / 2 - .05, w - .1, .03), (-w / 2 + .05, 0, .03, d - .1), (w / 2 - .05, 0, .03, d - .1)): box('Cove', (cx + a, H - .168, cz + b), (l, .012, k), COVE, 0, g)
            lamp('area', cx, H - .42, cz, power, 1.7, (1., .79, .56), aim=(cx, 0, cz), far=7.)
    return g
def letters(g, text, x, y, z, size, deep, face, side, font, spacing=1.08):
    c = bpy.data.curves.new('Text', 'FONT'); c.body = text; c.font = bpy.data.fonts.load(font, check_existing=True); c.size = size; c.extrude = deep / 2; c.bevel_depth = size * .006; c.align_x = 'CENTER'; c.space_character = spacing; o = bpy.data.objects.new('Text', c); SCENE.collection.objects.link(o); bpy.context.view_layer.update(); me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); bpy.data.objects.remove(o); V = [v.co.copy() for v in me.vertices]; front = [p for p in me.polygons if p.normal.z > .9]; rest = [p for p in me.polygons if p.normal.z <= .9]
    for faces, mat in ((front, face), (rest, side)): used = sorted({i for p in faces for i in p.vertices}); at = {i: k for k, i in enumerate(used)}; mesh('Letters', [(x + V[i].x, y + V[i].y, z + V[i].z) for i in used], [tuple(at[i] for i in p.vertices) for p in faces], mat, None, False, g)
def stool():
    g = group('BarStool'); lathe('Base', [(0, 0), (.215, 0), (.220, .012), (.10, .035), (.030, .055), (.026, .30), (.026, .66), (.05, .69), (0, .69)], BRASS, n=48, group=g); lathe('Rest', [(.150, .268), (.160, .275), (.160, .285), (.150, .292)], BRASS, n=48, group=g); [tube('Spoke', [(0, .28, 0), (.15 * sin(a), .28, .15 * cos(a))], .007, BRASS, 8, g) for a in (.3, .3 + 2.09, .3 + 4.19)]; lathe('Cushion', [(0, .69), (.17, .69), (.196, .712), (.204, .745), (.196, .782), (.160, .802), (0, .810)], SEAT, n=48, group=g); lathe('Band', [(.196, .690), (.206, .696), (.206, .710), (.196, .716)], BRASS, n=48, group=g); return g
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
def chandelier():
    g = group('Chandelier'); H = HIGH; tube('Rod', [(0, H - .34, 0), (0, H - 1.0, 0)], .012, BRASS, 12, g)
    for R, y, l in ((.62, H - 1.02, .34), (.44, H - 1.22, .36), (.26, H - 1.42, .38)):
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
        c = X - h + (i + .5) * w; box('MirrorPane', (c, 2.32, z + .02), (w - .18, 2.60, .012), MIRROR, 0, k); box('BayGlow', (c, 3.60, z + .10), (w - .24, .014, .05), COVE, 0, k); lamp('area', c, 3.5, z + .22, 12, w - .5, (1., .72, .42), aim=(c, 0, z + .25), far=3.5, long=.1)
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
    b = ROOM['cage']; X, Z, h = b['x'], b['z'], b['half']; g = group('Cage'); box('Desk', (X, .52, Z), (2 * h, 1.04, .40), PANEL, .01, g, 0, 1); box('DeskTop', (X, 1.065, Z), (2 * h + .1, .05, .56), NERO, .012, g); box('Head', (X, 2.62, Z), (2 * h + .1, .50, .34), WALNUT, .02, g); box('HeadLine', (X, 2.36, Z - .02), (2 * h + .12, .03, .36), BRASS, .006, g); box('Behind', (X, 1.8, 5.93), (2 * h, 1.6, .02), DAMASK, 0, g); box('Up', (X, 3.6, Z + .2), (2 * h + .1, 1.6, .06), PLASTER, 0, g); n = 4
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
                q_ = at(s, -.26); piece(s, .70, gap * .8, .02, -.26, .10, COVE, 0); lamp('spot', q_[0], .78, q_[1], 260, .05, (1., .68, .36), cone=74, aim=(q_[0] - out[0] * .10, 7, q_[1] - out[1] * .10), far=7.)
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
    f = group('HallFloor'); a, b = .55, .06; s = 1.05; flat('Floor', [(HX0, HZ0), (HX0, HZ1), (HX1, HZ1), (HX1, HZ0)], 0, CARPET, lambda x, z: (x / s, -z / s), f); [box('Border', q, r, NERO, 0, f) for q, r in (((0, .002, HZ0 + 1.0), (HX1 - HX0, .006, 2.0)),)]; [box('BorderLine', (0, .004, HZ0 + 2.0), (HX1 - HX0, .008, .03), BRASS, 0, f)]; box('Threshold', (0, .003, HZ1 + .12), (2 * ARCH, .008, .5), NERO, 0, f)
    gs = [group('HallWall' + k) for k in ('Back', 'Right', 'FrontR', 'FrontL', 'Left')]; wall(gs[0], (HX0, HZ0), (HX1, HZ0), (0, 1), pictures=(1, 13)); wall(gs[1], (HX1, HZ0), (HX1, HZ1), (-1, 0), pictures=(2, 7)); wall(gs[2], (HX1, HZ1), (ARCH, HZ1), (0, -1), pictures=(2,)); wall(gs[3], (-ARCH, HZ1), (HX0, HZ1), (0, -1), sconces=False); wall(gs[4], (HX0, HZ1), (HX0, HZ0), (1, 0), pictures=(3, 8))
    a = group('Arch'); box('Over', (0, 3.85, HZ1 + .13), (2 * ARCH + .4, 1.1, .30), PLASTER, 0, a); box('OverLine', (0, 3.30, HZ1 + .13), (2 * ARCH + .1, .06, .40), BRASS, .01, a); box('OverWood', (0, 3.42, HZ1 + .13), (2 * ARCH + .3, .20, .37), WALNUT, .02, a); [box('ArchPost', (e * (ARCH + .02), 1.68, HZ1 + .13), (.30, 3.36, .40), WALNUT, .02, a, 0, 1) for e in (-1, 1)]; [box('ArchLine', (e * (ARCH - .134), 1.68, HZ1 + .13), (.012, 3.2, .05), BRASS, .003, a) for e in (-1, 1)]; return [f, *gs, a]

FONT = os.path.join(bpy.app.tempdir, 'barlow.ttf')
from fontTools.ttLib import TTFont
_f = TTFont(os.path.join(ROOT, 'src', 'fonts', 'barlow-700.woff2') if os.path.exists(os.path.join(ROOT, 'src', 'fonts', 'barlow-700.woff2')) else os.path.join(ROOT, 'src', 'fonts', 'barlow-600.woff2')); _f.flavor = None; _f.save(FONT)
def seats(game):
    if game == 'blackjack': e = [(sin(radians(a)), -.42 + cos(radians(a)), radians(a)) for a in (66, 39.6, 13.2, -13.2, -39.6, -66)]
    elif game == 'poker': e = [(x := sin(radians(a)) * 1.22, z := cos(radians(a)) * .62, math.atan2(x / 1.22 ** 2, z / .62 ** 2)) for a in (125, 75, 25, -25, -75, -125)]
    else: e = [(1.05, .62, 0), (.55, .62, 0), (.05, .62, 0), (-.45, .62, 0), (1.42, .02, pi / 2), (.78, -.58, pi)]
    return e
TABLES = {'blackjack': blackjack(), 'poker': poker(), 'roulette': roulette()}; shoe(TABLES['blackjack'], .70, -.34, radians(-28)); discard(TABLES['blackjack'], -.66, -.30); ROTOR, CHAIR = rotor(), chair(); PLACES = {}; chips = [chip(i) for i in range(10)]
for c in range(9): # the dealer's chips, on their sides in the tray
    for k in range(2 * 13): o = put(chips[[2, 3, 3, 4, 4, 5, 6, 7, 1][c]], 0, 0, into=TABLES['blackjack']); o.matrix_world = Matrix.Translation(B(-.26 + c * .065, TOP + .015, -.530 + k * .0034)) @ Matrix.Rotation(radians(90), 4, 'X') @ Matrix.Rotation(k * 1.7, 4, 'Z')
for g in hall() + [ceiling('HallCeiling', HX0, HX1, HZ0, HZ1, *ROOM['coffers']), foyer(), ceiling('FoyerCeiling', FX0, FX1, HZ1 + .28, FZ1 + .4, 2, 1, power=14), *bar(), cage(), outside(), canopy()]: stand(g, 0, 0)
frame, glass, leaf, leafglass = front(); stand(frame, 0, 0); stand(glass, 0, 0)
for e in (-1, 1): [stand(q, e * ROOM['door'] / 2 - e * .0, ROOM['doors_z'] - .07, pi if e > 0 else 0, tag='CasinoDoor%d' % (e > 0)) for q in (leaf, leafglass)]
for t in ROOM['tables']:
    x, z, turn, game = t['x'], t['z'], radians(t['turn']), t['game']; stand(TABLES[game], x, z, turn); long = {'blackjack': 1.2, 'poker': 1.5, 'roulette': 2.1}[game]; name = 'Pendant%d' % round(long * 10); c_ = .1 if game == 'roulette' else 0; px, pz = x + c_ * cos(turn), z - c_ * sin(turn); stand(pendant(long), px, pz, turn); n = 3 if long > 1.3 else 2
    for i in range(n): c = (i - (n - 1) / 2) * long / n; lamp('spot', px + c * cos(turn), 2.08, pz - c * sin(turn), {'blackjack': 30, 'poker': 17, 'roulette': 22}[game], .09, cone=128, aim=(px + c * cos(turn), 0, pz - c * sin(turn)), shadow=True, far=6.)
    world_of = lambda px, py, pz, x=x, z=z, turn=turn: (x + px * cos(turn) + pz * sin(turn), py, z - px * sin(turn) + pz * cos(turn)); PLACES[game] = world_of; stand(ROTOR, *world_of(-1.02, 0, 0)[::2], turn, tag='CasinoRotor') if game == 'roulette' and not PAINT else None
    for i, (sx, sz, a) in enumerate(seats(game)): cx, _, cz = world_of(sx + sin(a) * .42, 0, sz + cos(a) * .42); THINGS.append([CHAIR.name, cx, 0, cz, turn + a, None]); PAINT and not (i == 2 and game in VIEWS) and put(CHAIR, cx, cz, turn + a + .10 * sin(i * 7.3))
st = stool(); b_ = ROOM['bar']; [stand(st, b_['x'] - 3.3 + i * 1.1, b_['z'] + .82) for i in range(7)]; ac, lt = armchair(), low_table(); [stand(ac, x, z, radians(180 + t)) for x, z, t in ROOM['lounge']]; stand(lt, *ROOM['low']); stand(chandelier(), 0, (HZ1 + FZ1) / 2); lamp('point', 0, HIGH - 1.3, (HZ1 + FZ1) / 2, 46, .3, (1., .78, .52), far=7.)
cone, hedge = topiary('Topiary', 'cone'), topiary('Hedge', 'hedge'); [stand(cone, e * 3.0, 12.0, e, LEVEL) for e in (-1, 1)]; [stand(hedge, e * x, 12.0, 0, LEVEL) for e in (-1, 1) for x in (4.9, 7.8)]; [stand(cone, x, z, x) for x, z in ((9.2, 5.2), (-9.3, 3.0), (-9.2, -4.4), (9.2, -4.4))]

# ---- For Unreal
def write():
    D = bpy.context.evaluated_depsgraph_get(); os.makedirs(OUT, exist_ok=True); models = []
    def gather(g, M, parts):
        for o in g.objects:
            if o.type == 'EMPTY': gather(o.instance_collection, M @ (o.matrix_world if o.matrix_world != Matrix() else o.matrix_basis), parts); continue
            e = o.evaluated_get(D); me = bpy.data.meshes.new_from_object(e, depsgraph=D); X = np.array(M @ o.matrix_basis); me.calc_loop_triangles(); n = len(me.loops); V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', V); V = V.reshape(-1, 3) @ X[:3, :3].T + X[:3, 3]; N = np.empty(n * 3); me.corner_normals.foreach_get('vector', N); N = N.reshape(-1, 3) @ np.linalg.inv(X[:3, :3]); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); U = np.empty(n * 2); me.uv_layers[0].data.foreach_get('uv', U); U = U.reshape(-1, 2); L = np.empty(n, 'i4'); me.loops.foreach_get('vertex_index', L); T = np.empty(len(me.loop_triangles) * 3, 'i4'); me.loop_triangles.foreach_get('loops', T); slot = me.materials[0].name; P = V[L]
            Q = np.concatenate([np.stack([P[:, 1], P[:, 0], P[:, 2]], 1), np.stack([N[:, 1], N[:, 0], N[:, 2]], 1), np.stack([U[:, 0], 1 - U[:, 1]], 1)], 1)[T]; parts.setdefault(slot, []).append(Q); bpy.data.meshes.remove(me)
    todo = {g.name: g for g in (bpy.data.collections[t[0]] for t in THINGS)}; todo.update({g.name: g for g in (one_card(), one_chip(), ball(), button())}); D = bpy.context.evaluated_depsgraph_get(); [SCENE.collection.children.link(g) for g in todo.values()]; [SCENE.collection.children.link(c) for c in chips]; bpy.context.view_layer.update(); D = bpy.context.evaluated_depsgraph_get(); total = 0
    for name, g in todo.items():
        parts = {}; gather(g, Matrix(), parts); S = []; Vs, Is, base = [], [], 0
        for slot, q in parts.items():
            q = np.concatenate(q).reshape(-1, 3, 8); f = np.cross(q[:, 1, :3] - q[:, 0, :3], q[:, 2, :3] - q[:, 0, :3]); q = q[np.linalg.norm(f, axis=1) > 1e-12]; f = np.cross(q[:, 1, :3] - q[:, 0, :3], q[:, 2, :3] - q[:, 0, :3]); w = (f * q[:, :, 3:6].sum(1)).sum(1) > 0; q[w] = q[w][:, ::-1]; v, i = np.unique(np.round(q.reshape(-1, 8), 5).astype('<f4'), axis=0, return_inverse=True); Vs.append(v); Is.append(i.reshape(-1) + base); base += len(v); S.append((slot, i.size))
        V, I = np.concatenate(Vs).astype('<f4'), np.concatenate(Is).astype('<i4'); assert np.isfinite(V).all(); total += I.size // 3
        with open(f'{OUT}/SM_Ca{name}.rmesh', 'wb') as f: f.write(b'RMSH' + struct.pack('<2i', len(V), len(S))); [f.write(s.encode().ljust(64, b'\0') + struct.pack('<i', c)) for s, c in S]; f.write(V.tobytes() + I.tobytes())
        models.append(dict(file='SM_Ca' + name, slots=[s for s, _ in S], triangles=I.size // 3, low=V[:, :3].min(0).round(3).tolist(), high=V[:, :3].max(0).round(3).tolist()))
    from PIL import Image
    for k in {q['art'] for q in LOOKS.values() if q['art']}: Image.open(os.path.join(ART, k + '.jpg')).convert('RGB').save(f'{OUT}/T_CaArt_{k}_C.png', compress_level=3)
    json.dump(dict(models=models, looks=LOOKS, things=THINGS, lamps=LAMPS), open(f'{OUT}/casino_parts.json', 'w'), default=float); print(len(models), 'models,', total, 'triangles,', len(THINGS), 'things,', len(LAMPS), 'lamps'); [print('  %-14s %7d' % (m['file'][5:], m['triangles'])) for m in sorted(models, key=lambda m: -m['triangles'])[:9]]
if not PAINT: write(); sys.exit()

# ---- Pictures
G = {'Rotor': ROTOR, **{f'Chip{i}': c for i, c in enumerate(chips)}}
def things(game, x, z, turn):
    base = Matrix.Translation(B(x, 0, z)) @ Matrix.Rotation(turn, 4, 'Z')
    for line in open(os.path.join(LIES, game + '.txt')):
        kind, face, px, py, pz, yaw, over, tilt = (float(v) for v in line.split()); kind, face = int(kind), int(face)
        if kind == 9: spin = px; continue
        if kind == 0: key = f'Card{min(face, 52)}'; make = lambda: card(min(face, 52))
        elif kind == 1: key = f'Chip{face}'; make = lambda: chip(face)
        else: key, make = ('Button', button) if kind == 2 else ('Ball', ball)
        if key not in G: G[key] = make()
        o = bpy.data.objects.new(key, None); o.instance_type = 'COLLECTION'; o.instance_collection = G[key]; SCENE.collection.objects.link(o); o.matrix_world = base @ Matrix.Translation(B(px, py + (.0003 if over > .5 else 0), pz)) @ Matrix.Rotation(yaw, 4, 'Z') @ (Matrix.Translation((0, .0444, 0)) @ Matrix.Rotation(-tilt, 4, 'X') @ Matrix.Translation((0, -.0444, 0)) if tilt else Matrix()) @ Matrix.Rotation(pi * over, 4, 'Y')
    if game == 'roulette': o = put(ROTOR, 0, 0); o.matrix_world = base @ Matrix.Translation(B(-1.02, 0, 0)) @ Matrix.Rotation(spin, 4, 'Z')
for t in ROOM['tables']: things(t['game'], t['x'], t['z'], radians(t['turn']))
def camera(eye, at, lens): c = bpy.data.cameras.new('C'); c.sensor_width = 36; c.lens = lens; c.dof.use_dof = True; c.dof.aperture_fstop = 5.6; c.dof.focus_distance = (Vector(at) - Vector(eye)).length; o = bpy.data.objects.new('C', c); o.location = B(*eye); o.rotation_euler = (Vector(B(*at)) - Vector(B(*eye))).to_track_quat('-Z', 'Y').to_euler(); SCENE.collection.objects.link(o); return o
world = bpy.data.worlds.new('W'); SCENE.world = world; world.use_nodes = True; nt = world.node_tree; back = nt.nodes['Background']; ramp = nt.nodes.new('ShaderNodeValToRGB'); sep = nt.nodes.new('ShaderNodeSeparateXYZ'); tc = nt.nodes.new('ShaderNodeTexCoord'); nt.links.new(tc.outputs['Generated'], sep.inputs[0]); nt.links.new(sep.outputs[2], ramp.inputs[0]); nt.links.new(ramp.outputs[0], back.inputs[0]); e = ramp.color_ramp.elements; e[0].color = (.30, .13, .075, 1); e[1].color = (.012, .022, .055, 1); e[1].position = .75; q = e.new(.16); q.color = (.085, .070, .105, 1) # an evening sky
Mat('Lot', (.030, .030, .032), .34, surf='Plaster', size=(1.1, 1.1), bump=3., own=False); flat('Ground', [(-90, -60), (-90, 120), (90, 120), (90, -60)], -LEVEL * 0 - .001, bpy_mat('Lot')) if any(v in ('outside', 'door') for v in VIEWS) else None
if any(v in ('outside', 'door') for v in VIEWS): # the hall lies as high above the forecourt as its step
    for o in list(SCENE.collection.objects):
        if o.type == 'EMPTY' and o.instance_collection.name in {g for g in ('HallFloor', 'HallWallBack', 'HallWallRight', 'HallWallFrontR', 'HallWallFrontL', 'HallWallLeft', 'Arch', 'HallCeiling', 'FoyerCeiling', 'Foyer', 'Bar', 'BackBar', 'Cage', 'FrontFrame', 'FrontGlass', 'Leaf', 'LeafGlass', 'Chandelier', 'Blackjack', 'Poker', 'Roulette', 'Chair', 'BarStool')}: o.location.z += LEVEL
w, h = (int(v) for v in OPT.get('size', '1280x720').split('x')); R = SCENE.render; R.engine = 'CYCLES'; C = SCENE.cycles; C.device = 'CPU'; C.samples = int(OPT.get('rays', 64)); C.use_denoising = True; C.max_bounces = 6; C.use_adaptive_sampling = True; C.sample_clamp_indirect = 4; R.resolution_x, R.resolution_y = w, h; SCENE.view_settings.view_transform = 'AgX'; SCENE.view_settings.look = 'AgX - Medium High Contrast'; SCENE.view_settings.exposure = float(OPT.get('light', .35)); R.image_settings.file_format = 'JPEG'; R.image_settings.quality = 92
for v in VIEWS:
    if v in ROOM['views']: eye, at, lens = ROOM['views'][v]; SCENE.camera = camera(eye, at, lens)
    else: px, pz, a = seats(v)[2]; f = PLACES[v]; to = {'blackjack': (.12, TOP, -.02), 'poker': (.22, TOP, .17), 'roulette': (-.05, TOP, .02)}[v]; SCENE.camera = camera(f(px + sin(a) * .22, TOP + .50, pz + cos(a) * .22), f(*to), 19 if v != 'roulette' else 16)
    R.filepath = os.path.join(OUT, f'casino_{v}.jpg'); bpy.ops.render.render(write_still=True)
