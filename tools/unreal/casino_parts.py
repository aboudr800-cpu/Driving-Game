"""Builds the casino's tables, chairs, cards, chips and the room round them, in Blender's own language, and paints pictures of it.
    pip install bpy numpy          (Python 3.13), or run it inside Blender 5
    python tools/unreal/casino_parts.py <folder of what lies on the tables, from unreal/Tests/Felt.cpp> <folder for the pictures> [name of a view ...] [size=1280x720] [rays=64]
Metres. The tables' own measure is that of Net/Felt.cpp (x right, y up, z towards the players) and so are all numbers here: change both. Blender's is x, -z, y."""
import bpy, json, math, os, sys
from math import sin, cos, pi, radians, hypot
HERE = os.path.dirname(os.path.abspath(__file__)); ART = os.path.join(HERE, 'casino'); ARGS = [a for a in sys.argv[1:] if '=' not in a]; OPT = dict(a.split('=') for a in sys.argv[1:] if '=' in a); LIES, OUT, VIEWS = ARGS[0], ARGS[1], ARGS[2:]
TOP = .92; B = lambda x, y, z: (x, -z, y); bpy.ops.wm.read_factory_settings(use_empty=True); SCENE = bpy.context.scene; PICS = {}

# ---- What things are made of
def pic(name):
    if name not in PICS: PICS[name] = bpy.data.images.load(os.path.join(ART, name + '.jpg'))
    return PICS[name]
class Mat:
    def __init__(s, name, color=(.5, .5, .5), rough=.5, metal=0., coat=0., sheen=0., image=None, spec=.5):
        s.m = bpy.data.materials.new(name); s.m.use_nodes = True; s.t = s.m.node_tree; s.p = s.t.nodes['Principled BSDF']; s.set('Roughness', rough); s.set('Metallic', metal); s.set('Coat Weight', coat); s.set('Coat Roughness', .12); s.set('Sheen Weight', sheen); s.set('Specular IOR Level', spec); s.set('Base Color', (*color, 1))
        if image: n = s.node('ShaderNodeTexImage'); n.image = pic(image); n.interpolation = 'Cubic'; s.t.links.new(n.outputs[0], s.p.inputs['Base Color']); s.img = n
    def set(s, k, v): s.p.inputs[k].default_value = v
    def node(s, kind, **k):
        n = s.t.nodes.new(kind)
        for a, v in k.items(): n.inputs[a.replace('_', ' ')].default_value = v
        return n
    def link(s, a, b): s.t.links.new(a, b); return s
    def where(s, scale=(1, 1, 1), kind='Object'): c = s.node('ShaderNodeTexCoord'); m = s.node('ShaderNodeMapping'); m.inputs['Scale'].default_value = scale; s.link(c.outputs[kind], m.inputs[0]); return m.outputs[0]
    def bump(s, out, strength, far): b = s.node('ShaderNodeBump', Strength=strength, Distance=far); s.link(out, b.inputs['Height']).link(b.outputs[0], s.p.inputs['Normal']); return s
    def ramp(s, out, stops, to='Base Color'):
        r = s.t.nodes.new('ShaderNodeValToRGB'); e = r.color_ramp.elements; e[0].position, e[0].color = stops[0][0], (*stops[0][1], 1); e[1].position, e[1].color = stops[-1][0], (*stops[-1][1], 1)
        for p, c in stops[1:-1]: q = e.new(p); q.color = (*c, 1)
        s.link(out, r.inputs[0]).link(r.outputs[0], s.p.inputs[to]); return r
def cloth(name, image=None, color=(.1, .1, .1), fine=2600, deep=.0005):
    m = Mat(name, color, .92, sheen=.35, image=image, spec=.2); n = m.node('ShaderNodeTexNoise', Scale=fine, Detail=2.); m.link(m.where(), n.inputs['Vector']); m.bump(n.outputs[0], .35, deep); return m
def leather(name, color):
    m = Mat(name, color, .42, coat=.12); v = m.node('ShaderNodeTexVoronoi', Scale=420.); m.link(m.where(), v.inputs['Vector']); m.bump(v.outputs[0], .22, .0006); n = m.node('ShaderNodeTexNoise', Scale=9., Detail=4.); m.link(m.where(), n.inputs['Vector']); m.ramp(n.outputs[0], [(.3, (.34,) * 3), (.7, (.52,) * 3)], 'Roughness'); return m
def wood(name, dark, mid, light, along=(2.2, 30, 30), coat=.55):
    m = Mat(name, mid, .34, coat=coat); w = m.where(along); a = m.node('ShaderNodeTexNoise', Scale=1.3, Detail=9., Roughness=.62, Distortion=.9); m.link(w, a.inputs['Vector']); m.ramp(a.outputs[0], [(.32, dark), (.5, mid), (.7, light)]); f = m.node('ShaderNodeTexNoise', Scale=9., Detail=3.); m.link(w, f.inputs['Vector']); m.bump(f.outputs[0], .08, .0006); return m
WALNUT = wood('Walnut', (.030, .012, .006), (.085, .036, .016), (.17, .078, .034)); PANEL = wood('Panel', (.07, .030, .014), (.15, .068, .031), (.25, .125, .060), (18, 18, 1.4), .3); BRASS = Mat('Brass', (.86, .60, .27), .2, 1.); STEEL = Mat('Steel', (.75, .75, .76), .22, 1.); HIDE = leather('Hide', (.028, .016, .012)); SEAT = leather('Seat', (.115, .018, .020)); BLACK = Mat('Black', (.012, .012, .013), .25, coat=.4)
FELTS = {k: cloth('Felt_' + k, 'felt_' + k) for k in ('blackjack', 'poker', 'roulette')}; CARD = Mat('Card', rough=.33, image='cards', coat=.25); CHIP = Mat('Chip', rough=.42, image='chips', coat=.06); RING = Mat('Ring', rough=.3, image='wheel_numbers', coat=.5); IVORY = Mat('Ivory', (.9, .87, .8), .16, coat=.6); PLASTER = Mat('Plaster', (.60, .49, .35), .8); CEIL = Mat('Ceiling', (.30, .25, .19), .85); CARPET = cloth('Carpet', 'carpet', fine=700, deep=.004)
def glow(name, color, power): m = Mat(name, color); m.set('Emission Color', (*color, 1)); m.set('Emission Strength', power); return m
SHADE = glow('Shade', (1., .74, .42), 2.2); COVE = glow('Cove', (1., .70, .40), 11.)

# ---- Shapes. Points are given in the table's measure.
def mesh(name, P, F, mat, uv=None, smooth=True, group=None):
    me = bpy.data.meshes.new(name); me.from_pydata([B(*p) for p in P], [], F); me.materials.append(mat.m)
    if uv: l = me.uv_layers.new(); [setattr(l.data[i], 'uv', uv(me.loops[i].vertex_index, f.index)) for f in me.polygons for i in f.loop_indices]
    if smooth: me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
    me.validate(); me.update(); o = bpy.data.objects.new(name, me); (group or SCENE.collection).objects.link(o); return o
def bevel(o, w, n=3, angle=35):
    m = o.modifiers.new('b', 'BEVEL'); m.width = w; m.segments = n; m.limit_method = 'ANGLE'; m.angle_limit = radians(angle); m.harden_normals = False; return o
def lathe(name, prof, mat, at=(0, 0, 0), n=64, group=None, closed=False):
    """prof: (radius, height) from below to above."""
    P = [(at[0] + r * sin(2 * pi * i / n), at[1] + y, at[2] + r * cos(2 * pi * i / n)) for i in range(n) for r, y in prof]; k = len(prof); F = [(i * k + j, (i + 1) % n * k + j, (i + 1) % n * k + j + 1, i * k + j + 1) for i in range(n) for j in range(k - 1)]; return mesh(name, P, F, mat, group=group)
def sweep(name, path, prof, mat, closed=False, group=None, crisp=None):
    """prof: (outwards, height), carried along the path of (x, z), which runs so that outside is on its right seen from above."""
    n, k = len(path), len(prof); P = []
    for i, (x, z) in enumerate(path):
        a, b = (path[(i - 1) % n], path[(i + 1) % n]) if closed else (path[max(0, i - 1)], path[min(n - 1, i + 1)]); dx, dz = b[0] - a[0], b[1] - a[1]; l = hypot(dx, dz) or 1; nx, nz = dz / l, -dx / l; P += [(x + nx * o, y, z + nz * o) for o, y in prof]
    m = n if closed else n - 1; F = [(i * k + j, i * k + (j + 1) % k, (i + 1) % n * k + (j + 1) % k, (i + 1) % n * k + j) for i in range(m) for j in range(k)]
    if not closed: F += [tuple(range(k))[::-1], tuple((n - 1) * k + j for j in range(k))]
    o = mesh(name, P, F, mat, group=group)
    if crisp: bevel(o, crisp)
    import bmesh; b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.recalc_face_normals(b, faces=b.faces); b.to_mesh(o.data); b.free(); return o
def box(name, mid, size, mat, w=.004, group=None, turn=0, smooth=True):
    x, y, z = (v / 2 for v in size); c, s = cos(turn), sin(turn); P = [(mid[0] + a * x * c + e * z * s, mid[1] + b * y, mid[2] - a * x * s + e * z * c) for a in (-1, 1) for b in (-1, 1) for e in (-1, 1)]; o = mesh(name, P, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], mat, group=group, smooth=smooth); return bevel(o, w) if w else o
def flat(name, path, y, mat, uv=None, group=None): return mesh(name, [(x, y, z) for x, z in path], [tuple(range(len(path)))], mat, uv and (lambda v, f: uv(path[v][0], path[v][1])), False, group)
def group(name): g = bpy.data.collections.new(name); return g
def put(g, x, z, turn=0, y=0): o = bpy.data.objects.new(g.name, None); o.instance_type = 'COLLECTION'; o.instance_collection = g; o.location = B(x, y, z); o.rotation_euler = (0, 0, turn); SCENE.collection.objects.link(o); return o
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
    from collections import defaultdict; cols = [Mat('PocketGreen', (.01, .16, .05), .3, coat=.4), Mat('PocketRed', (.36, .008, .012), .3, coat=.4), Mat('PocketBlack', (.010, .010, .011), .3, coat=.4)]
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

# ---- Where everything stands in the room: x, z, turned by
ROOM = json.load(open(os.path.join(ART, 'room.json'))); from mathutils import Matrix, Vector
def things(game, x, z, turn, G):
    base = Matrix.Translation(B(x, 0, z)) @ Matrix.Rotation(turn, 4, 'Z')
    for line in open(os.path.join(LIES, game + '.txt')):
        kind, face, px, py, pz, yaw, over, tilt = (float(v) for v in line.split()); kind, face = int(kind), int(face)
        if kind == 9: spin = px; continue
        if kind == 0: key = f'Card{face if face < 52 else 52}'; make = lambda: card(min(face, 52))
        elif kind == 1: key = f'Chip{face}'; make = lambda: chip(face)
        else: key, make = ('Button', button) if kind == 2 else ('Ball', ball)
        if key not in G: G[key] = make()
        o = bpy.data.objects.new(key, None); o.instance_type = 'COLLECTION'; o.instance_collection = G[key]; SCENE.collection.objects.link(o); M = base @ Matrix.Translation(B(px, py + (.0003 if over > .5 else 0), pz)) @ Matrix.Rotation(yaw, 4, 'Z') @ (Matrix.Translation((0, .0444, 0)) @ Matrix.Rotation(-tilt, 4, 'X') @ Matrix.Translation((0, -.0444, 0)) if tilt else Matrix()) @ Matrix.Rotation(pi * over, 4, 'Y'); o.matrix_world = M
    if game == 'roulette': M = base @ Matrix.Translation(B(-1.02, 0, 0)) @ Matrix.Rotation(spin, 4, 'Z'); o = put(G['Rotor'], 0, 0); o.matrix_world = M
def seats(game):
    if game == 'blackjack': e = [(sin(radians(a)), -.42 + cos(radians(a)), radians(a)) for a in (66, 39.6, 13.2, -13.2, -39.6, -66)]
    elif game == 'poker': e = [(x := sin(radians(a)) * 1.22, z := cos(radians(a)) * .62, math.atan2(x / 1.22 ** 2, z / .62 ** 2)) for a in (125, 75, 25, -25, -75, -125)]
    else: e = [(1.05, .62, 0), (.55, .62, 0), (.05, .62, 0), (-.45, .62, 0), (1.42, .02, pi / 2), (.78, -.58, pi)]
    return [(x, z, a) for x, z, a in e]
def lamp(x, y, z, power, size, color=(1., .80, .56), spot=None, aim=None):
    d = bpy.data.lights.new('L', 'SPOT' if spot else 'AREA'); d.energy = power; d.color = color
    if spot: d.spot_size = radians(spot); d.spot_blend = .7; d.shadow_soft_size = size
    else: d.size = size
    o = bpy.data.objects.new('L', d); o.location = B(x, y, z); SCENE.collection.objects.link(o)
    if aim: o.rotation_euler = (Vector(B(*aim)) - Vector(o.location)).to_track_quat('-Z', 'Y').to_euler()
    return o
POWER = {'blackjack': 30, 'poker': 15, 'roulette': 22}
def pendant(G, x, z, long, turn, game): # a long lamp of brass and glass over a table
    if 'Pendant%.1f' % long not in G:
        g = G['Pendant%.1f' % long] = group('Pendant'); n = 3 if long > 1.3 else 2
        box('Bar', (0, 2.34, 0), (long, .022, .022), BRASS, .006, g); [box('Rod', (d * long * .36, 2.95, 0), (.010, 1.2, .010), BRASS, 0, g) for d in (-1, 1)]
        for i in range(n): c = (i - (n - 1) / 2) * long / n; lathe('Hood', [(.185, 2.09), (.190, 2.092), (.172, 2.16), (.115, 2.245), (.045, 2.285), (.030, 2.33), (.0, 2.335)], BLACK, (c, 0, 0), 48, g); lathe('HoodRim', [(.184, 2.086), (.192, 2.088), (.192, 2.096), (.184, 2.098)], BRASS, (c, 0, 0), 48, g); lathe('Bulb', [(0, 2.135), (.05, 2.14), (.075, 2.165), (.06, 2.20), (0, 2.21)], SHADE, (c, 0, 0), 32, g); lathe('Within', [(.180, 2.098), (.166, 2.16), (.110, 2.238), (.04, 2.278)], BRASS, (c, 0, 0), 48, g)
    put(G['Pendant%.1f' % long], x, z, turn); n = 3 if long > 1.3 else 2
    for i in range(n): c = (i - (n - 1) / 2) * long / n; lamp(x + c * cos(turn), 2.08, z - c * sin(turn), POWER[game], .09, spot=128, aim=(x + c * cos(turn), 0, z - c * sin(turn)))
def room():
    W, D, H = ROOM['wide'], ROOM['deep'], ROOM['high']; x0, x1, z0, z1 = -W / 2, W / 2, -D / 2, D / 2; flat('Floor', [(x0, z0), (x0, z1), (x1, z1), (x1, z0)], 0, CARPET, lambda x, z: (x / 1.05, z / 1.05)); flat('Ceil', [(x0, z0), (x1, z0), (x1, z1), (x0, z1)], H, CEIL)
    path = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
    def wall(a, b, inward):
        L = hypot(b[0] - a[0], b[1] - a[1]); t = math.atan2(-(b[1] - a[1]), b[0] - a[0]); at = lambda s, o=0: (a[0] + cos(t) * s + inward[0] * o, a[1] - sin(t) * s + inward[1] * o); m = at(L / 2, -.05); box('Wall', (m[0], H / 2, m[1]), (L, H, .1), PLASTER, 0, turn=t)
        n = round(L / 1.35); w = L / n
        for s, y, h, o, mat, e in ((L / 2, .075, .15, .02, WALNUT, .006), (L / 2, 1.16, .07, .03, WALNUT, .012), (L / 2, H - .10, .20, .06, WALNUT, .02), (L / 2, H - .22, .03, .08, BRASS, .006)): p = at(s, o / 2); box('Moulding', (p[0], y, p[1]), (L, h, o), mat, e, turn=t)
        p = at(L / 2, .006); box('Wainscot', (p[0], .62, p[1]), (L, 1.05, .012), PANEL, 0, turn=t)
        for i in range(n):
            c = (i + .5) * w; p = at(c, .014)
            for (px, py, pw, ph) in ((0, .24, w - .22, .035), (0, 1.02, w - .22, .035), (-(w - .24) / 2, .63, .035, .80), ((w - .24) / 2, .63, .035, .80)): q = at(c + px, .020); box('Panel', (q[0], py, q[1]), (pw, ph, .024), WALNUT, .008, turn=t)
            for (px, py, pw, ph) in ((0, 1.42, w - .26, .028), (0, H - .46, w - .26, .028), (-(w - .28) / 2, (H + .96) / 2, .028, H - 1.88), ((w - .28) / 2, (H + .96) / 2, .028, H - 1.88)): q = at(c + px, .010); box('Frame', (q[0], py, q[1]), (pw, ph, .020), PLASTER, .007, turn=t)
            if i % 2 == 0: q = at(i * w if i else w * .02 + .1, .05); box('SconcePlate', (q[0], 1.98, q[1]), (.07, .26, .03), BRASS, .008, turn=t); q = at(i * w if i else w * .02 + .1, .13); lathe('SconceShade', [(.055, 1.96), (.085, 2.16)], SHADE, (q[0], 0, q[1]), 32); lathe('SconceCup', [(0, 1.92), (.03, 1.925), (.058, 1.96)], BRASS, (q[0], 0, q[1]), 32); lamp(q[0], 2.24, q[1], 16, .14, aim=(q[0], 4, q[1])); 
    for i in range(nx := ROOM['coffers'][0]): [lamp(x0 + W * (i + .5) / nx, H - .3, z0 + D * (j + .5) / ROOM['coffers'][1], 15, 1.6, (1., .78, .54)) for j in range(ROOM['coffers'][1])] # what the coves throw down
    wall((x0, z0), (x1, z0), (0, 1)); wall((x1, z0), (x1, z1), (-1, 0)); wall((x1, z1), (x0, z1), (0, -1)); wall((x0, z1), (x0, z0), (1, 0))
    nx, nz = ROOM['coffers']; bw = .26 # beams that divide the ceiling into deep squares, with a hidden light round each
    for i in range(nx + 1): box('Beam', (x0 + W * i / nx, H - .13, 0), (bw, .26, D), WALNUT, .02)
    for j in range(nz + 1): box('Beam', (0, H - .131, z0 + D * j / nz), (W, .262, bw), WALNUT, .02)
    for i in range(nx):
        for j in range(nz):
            cx, cz, w, d = x0 + W * (i + .5) / nx, z0 + D * (j + .5) / nz, W / nx - bw, D / nz - bw
            for a, b, l, k in ((0, -d / 2 + .02, w, .012), (0, d / 2 - .02, w, .012)): box('Cove', (cx + a, H - .06, cz + b), (l, .012, k), COVE, 0)
            for a in (-w / 2 + .02, w / 2 - .02): box('Cove', (cx + a, H - .06, cz), (.012, .012, d), COVE, 0)
def camera(eye, at, lens): c = bpy.data.cameras.new('C'); c.sensor_width = 36; c.lens = lens; c.dof.use_dof = True; c.dof.aperture_fstop = 5.6; c.dof.focus_distance = (Vector(at) - Vector(eye)).length; o = bpy.data.objects.new('C', c); o.location = B(*eye); o.rotation_euler = (Vector(B(*at)) - Vector(B(*eye))).to_track_quat('-Z', 'Y').to_euler(); SCENE.collection.objects.link(o); return o

G = {'Rotor': rotor(), 'Chair': chair()}; TABLES = {'blackjack': blackjack(), 'poker': poker(), 'roulette': roulette()}; shoe(TABLES['blackjack'], .70, -.34, radians(-28)); discard(TABLES['blackjack'], -.66, -.30); chips = [G.setdefault(f'Chip{i}', chip(i)) for i in range(10)]
for c in range(9): # the dealer's chips, on their sides in the tray
    for k in range(2 * 13): o = put(chips[[2, 3, 3, 4, 4, 5, 6, 7, 1][c]], 0, 0); SCENE.collection.objects.unlink(o); TABLES['blackjack'].objects.link(o); o.matrix_world = Matrix.Translation(B(-.26 + c * .065, TOP + .015, -.530 + k * .0034)) @ Matrix.Rotation(radians(90), 4, 'X') @ Matrix.Rotation(k * 1.7, 4, 'Z')
room(); world = bpy.data.worlds.new('W'); SCENE.world = world; world.use_nodes = True; world.node_tree.nodes['Background'].inputs[0].default_value = (.05, .036, .025, 1)
PLACES = {}
for t in ROOM['tables']:
    x, z, turn, game = t['x'], t['z'], radians(t['turn']), t['game']; put(TABLES[game], x, z, turn); things(game, x, z, turn, G); pendant(G, x + ({'roulette': .1, 'blackjack': 0}.get(game, 0)) * cos(turn), z, {'blackjack': 1.2, 'poker': 1.5, 'roulette': 2.1}[game], turn, game); world_of = lambda px, py, pz, x=x, z=z, turn=turn: (x + px * cos(turn) + pz * sin(turn), py, z - px * sin(turn) + pz * cos(turn)); PLACES.setdefault(game, world_of)
    for i, (px, pz, a) in enumerate(seats(game)):
        if i == 2 and PLACES[game] is world_of and any(v.startswith(game) for v in VIEWS): continue # whoever looks sits here
        fx, fz = -sin(a), -cos(a); cx, _, cz = world_of(px - fx * .42, 0, pz - fz * .42); put(G['Chair'], cx, cz, turn + a + (.10 * sin(i * 7.3)))
w, h = (int(v) for v in OPT.get('size', '1280x720').split('x')); R = SCENE.render; R.engine = 'CYCLES'; SCENE.cycles.device = 'CPU'; SCENE.cycles.samples = int(OPT.get('rays', 64)); SCENE.cycles.use_denoising = True; SCENE.cycles.max_bounces = 6; SCENE.cycles.use_adaptive_sampling = True; SCENE.cycles.sample_clamp_indirect = 4; R.resolution_x, R.resolution_y = w, h; SCENE.view_settings.view_transform = 'AgX'; SCENE.view_settings.look = 'AgX - Medium High Contrast'; SCENE.view_settings.exposure = float(OPT.get('light', .35)); R.image_settings.file_format = 'JPEG'; R.image_settings.quality = 92
for v in VIEWS:
    if v == 'room': SCENE.camera = camera(ROOM['eye'], ROOM['look'], 22)
    else: px, pz, a = seats(v)[2]; f = PLACES[v]; to = {'blackjack': (.12, TOP, -.02), 'poker': (.05, TOP, .10), 'roulette': (-.05, TOP, .02)}[v]; SCENE.camera = camera(f(px + sin(a) * .22, TOP + .50, pz + cos(a) * .22), f(*to), 19 if v != 'roulette' else 16)
    R.filepath = os.path.join(OUT, f'casino_{v}.jpg'); bpy.ops.render.render(write_still=True)
