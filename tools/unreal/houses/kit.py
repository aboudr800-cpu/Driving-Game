"""What the houses are built from: boxes, glass walls, lamps, lifts, materials and light, for Blender (bpy). The three houses and their pictures use it.
Measures in metres, z up. Scans (Poly Haven, all CC0) are read from the folder SCANS when they are there; without them plain materials stand in."""
import bpy, math, os, random, struct, numpy as np
from mathutils import Vector, Matrix, noise as mn
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../..')); SCANS = os.environ.get('SCANS', os.path.join(ROOT, 'unreal/Import/HouseScans')); CASINO = ROOT + '/unreal/Import/Casino/'
rnd = random.Random(4); R = math.radians

def fresh():
    bpy.ops.wm.read_factory_settings(use_empty=True); return bpy.context.scene

# ---- materials
def mat(name, color=(.5, .5, .5), rough=.5, metal=0., glow=None, power=0., scan=None, size=2., tint=None, bump=.0, bumpsize=8., coat=0., alpha=1., spec=.5, mix=None, turn=0, dull=None, relief=.55):
    """`scan`: a folder name in SCANS, or a casino picture. `size`: metres that one picture covers. `mix`: (low, high) roughness that varies in clouds."""
    if name in bpy.data.materials: return bpy.data.materials[name]
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; b = t.nodes['Principled BSDF']; L = t.links; b.inputs['Base Color'].default_value = (*color, 1); b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
    b.inputs['Coat Weight'].default_value = coat; b.inputs['Coat Roughness'].default_value = .04; b.inputs['Specular IOR Level'].default_value = spec; b.inputs['Alpha'].default_value = alpha
    if glow: b.inputs['Emission Color'].default_value = (*glow, 1); b.inputs['Emission Strength'].default_value = power
    geo = t.nodes.new('ShaderNodeNewGeometry'); mp = t.nodes.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value = (1 / size,) * 3; mp.inputs['Rotation'].default_value = tuple(R(turn * k) for k in ((0, 0, 1) if not isinstance(turn, tuple) else (1,) * 3)) if not isinstance(turn, tuple) else tuple(R(k) for k in turn)
    pos = t.nodes.new('ShaderNodeTexCoord'); L.new(geo.outputs['Position'], mp.inputs['Vector']); last = None
    def pic(path, plain=True):
        n = t.nodes.new('ShaderNodeTexImage'); n.image = bpy.data.images.load(path, check_existing=True); n.projection = 'BOX'; n.projection_blend = .12
        if plain: n.image.colorspace_settings.name = 'Non-Color'
        L.new(mp.outputs[0], n.inputs[0]); return n
    if scan:
        d = os.path.join(SCANS, 'tex', scan); have = {os.path.splitext(f)[0]: os.path.join(d, f) for f in os.listdir(d)} if os.path.isdir(d) else {}
        if not have and os.path.exists(CASINO + scan + '_C.png'): have = dict(diff=CASINO + scan + '_C.png')
        if 'diff' in have:
            c = pic(have['diff'], False).outputs[0]
            if tint or dull:
                h = t.nodes.new('ShaderNodeHueSaturation'); h.inputs['Saturation'].default_value = dull if dull is not None else 1; L.new(c, h.inputs['Color']); c = h.outputs[0]
                if tint: x = t.nodes.new('ShaderNodeMix'); x.data_type = 'RGBA'; x.blend_type = 'MULTIPLY'; x.inputs[0].default_value = 1; L.new(c, x.inputs[6]); x.inputs[7].default_value = (*tint, 1); c = x.outputs[2]
            L.new(c, b.inputs['Base Color'])
        if 'rough' in have and mix is None: g = pic(have['rough']); k = t.nodes.new('ShaderNodeMath'); k.operation = 'MULTIPLY'; k.inputs[1].default_value = rough * 2; L.new(g.outputs[0], k.inputs[0]); L.new(k.outputs[0], b.inputs['Roughness'])
        if 'disp' in have: g = pic(have['disp']); u = t.nodes.new('ShaderNodeBump'); u.inputs['Strength'].default_value = relief; u.inputs['Distance'].default_value = .02 * size; L.new(g.outputs[0], u.inputs['Height']); L.new(u.outputs[0], b.inputs['Normal']); last = u
    if mix or bump:
        n = t.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value = bumpsize; n.inputs['Detail'].default_value = 6; L.new(geo.outputs['Position'], n.inputs['Vector'])
        if mix: g = t.nodes.new('ShaderNodeMapRange'); g.inputs['From Min'].default_value = .35; g.inputs['From Max'].default_value = .65; g.inputs['To Min'].default_value, g.inputs['To Max'].default_value = mix; L.new(n.outputs[0], g.inputs[0]); L.new(g.outputs[0], b.inputs['Roughness'])
        if bump:
            u = t.nodes.new('ShaderNodeBump'); u.inputs['Strength'].default_value = bump; u.inputs['Distance'].default_value = .01; L.new(n.outputs[0], u.inputs['Height'])
            if last: L.new(last.outputs[0], u.inputs['Normal'])
            L.new(u.outputs[0], b.inputs['Normal'])
    m['tile'] = size if scan else 1.5; return m

def slabs(name, wide=2.4, high=1.2, dark=(.33, .25, .17), mid=(.56, .47, .36), light=(.72, .65, .54), rough=.5, joint=.006):
    """Large honed travertine slabs with thin shadow joints. The stone runs in level bands with small open pores, and every slab is cut from another part of the block, so nothing repeats."""
    if name in bpy.data.materials: return bpy.data.materials[name]
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; b = t.nodes['Principled BSDF']; L = t.links.new; N = lambda k: t.nodes.new('ShaderNode' + k)
    def M(op, *a):
        q = N('Math'); q.operation = op
        for i, v in enumerate(a):
            if isinstance(v, (int, float)): q.inputs[i].default_value = v
            else: L(v, q.inputs[i])
        return q.outputs[0]
    def V(*a):
        q = N('CombineXYZ')
        for i, v in enumerate(a):
            if isinstance(v, (int, float)): q.inputs[i].default_value = v
            else: L(v, q.inputs[i])
        return q.outputs[0]
    def noise(v, detail=5, bend=0., rough=.55): q = N('TexNoise'); q.inputs['Scale'].default_value = 1; q.inputs['Detail'].default_value = detail; q.inputs['Roughness'].default_value = rough; q.inputs['Distortion'].default_value = bend; L(v, q.inputs['Vector']); return q.outputs[0]
    g = N('NewGeometry'); p = N('SeparateXYZ'); L(g.outputs['Position'], p.inputs[0]); n = N('SeparateXYZ'); L(g.outputs['True Normal'], n.inputs[0]); ax, ay, az = (M('GREATER_THAN', M('ABSOLUTE', n.outputs[i]), .7) for i in range(3)); x, y, z = p.outputs
    u = M('ADD', M('MULTIPLY', x, M('SUBTRACT', 1, ax)), M('MULTIPLY', y, ax)); v = M('ADD', M('MULTIPLY', z, M('SUBTRACT', 1, az)), M('MULTIPLY', y, az)); a, c = M('DIVIDE', u, wide), M('DIVIDE', M('ADD', v, .02), high); w = N('TexWhiteNoise'); L(V(M('FLOOR', a), M('FLOOR', c), ax), w.inputs[0]); r = M('MULTIPLY', w.outputs[0], 173.)
    wave = M('MULTIPLY', noise(V(M('MULTIPLY', u, .7), M('MULTIPLY', v, .9), r), 3), .35); vv = M('ADD', v, wave)
    broad = noise(V(M('MULTIPLY', u, .22), M('MULTIPLY', vv, 5.), r), 6, .3); fine = noise(V(M('MULTIPLY', u, .9), M('MULTIPLY', vv, 34.), r), 5, .2, .65); grain = noise(V(M('MULTIPLY', u, 60), M('MULTIPLY', v, 60), r), 3); pore = noise(V(M('MULTIPLY', u, 11), M('MULTIPLY', vv, 62.), r), 3, .4); band = noise(V(M('MULTIPLY', u, .3), M('MULTIPLY', vv, 9.), M('ADD', r, 40)), 3)
    tone = M('ADD', M('ADD', M('MULTIPLY', broad, .62), M('MULTIPLY', fine, .3)), M('MULTIPLY', grain, .08)); ramp = N('ValToRGB'); e = ramp.color_ramp.elements; e[0].position = .36; e[0].color = (*dark, 1); e[1].position = .64; e[1].color = (*light, 1); k = e.new(.49); k.color = (*mid, 1); L(tone, ramp.inputs[0])
    hole = N('MapRange'); hole.inputs[1].default_value = .60; hole.inputs[2].default_value = .67; L(M('MULTIPLY', pore, M('ADD', .72, M('MULTIPLY', band, .56))), hole.inputs[0]); fa, fc = M('FRACT', a), M('FRACT', c); gap = M('MAXIMUM', M('LESS_THAN', M('MULTIPLY', M('MINIMUM', fa, M('SUBTRACT', 1, fa)), wide), joint / 2), M('LESS_THAN', M('MULTIPLY', M('MINIMUM', fc, M('SUBTRACT', 1, fc)), high), joint / 2))
    shade = M('MULTIPLY', M('MULTIPLY', M('ADD', .9, M('MULTIPLY', w.outputs[0], .2)), M('SUBTRACT', 1, M('MULTIPLY', hole.outputs[0], .42))), M('SUBTRACT', 1, M('MULTIPLY', gap, .86))); s = N('Vector' + 'Math'); s.operation = 'SCALE'; L(ramp.outputs[0], s.inputs[0]); L(shade, s.inputs['Scale']); L(s.outputs[0], b.inputs['Base Color'])
    L(M('ADD', rough - .06, M('ADD', M('MULTIPLY', fine, .16), M('MULTIPLY', hole.outputs[0], .3))), b.inputs['Roughness']); h = M('SUBTRACT', M('ADD', M('MULTIPLY', fine, .12), M('MULTIPLY', grain, .05)), M('ADD', M('MULTIPLY', hole.outputs[0], .5), M('MULTIPLY', gap, 1.6))); q = N('Bump'); q.inputs['Strength'].default_value = .7; q.inputs['Distance'].default_value = .004; L(h, q.inputs['Height']); L(q.outputs[0], b.inputs['Normal']); m['tile'] = (wide * 3, high * 4); return m

def glass(name='Glass', tint=(.93, .97, .96), rough=0.):
    """Window glass one can see and light through: a thin sheet, so it neither bends the view nor throws a black shadow."""
    if name in bpy.data.materials: return bpy.data.materials[name]
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; t.nodes.clear(); o = t.nodes.new('ShaderNodeOutputMaterial'); f = t.nodes.new('ShaderNodeFresnel'); w = t.nodes.new('ShaderNodeMapRange'); w.inputs[3].default_value = 1.5; w.inputs[4].default_value = 1 / 1.5; t.links.new(t.nodes.new('ShaderNodeNewGeometry').outputs['Backfacing'], w.inputs[0]); t.links.new(w.outputs[0], f.inputs[0]); a = t.nodes.new('ShaderNodeBsdfTransparent') # the same from behind: else a slanting view would be a black mirror
    a.inputs[0].default_value = (*tint, 1); g = t.nodes.new('ShaderNodeBsdfGlossy'); g.inputs['Roughness'].default_value = rough; x = t.nodes.new('ShaderNodeMixShader')
    p = t.nodes.new('ShaderNodeLightPath'); k = t.nodes.new('ShaderNodeMath'); k.operation = 'MULTIPLY'; q = t.nodes.new('ShaderNodeMath'); q.operation = 'SUBTRACT'; q.inputs[0].default_value = 1; t.links.new(p.outputs['Is Shadow Ray'], q.inputs[1]); t.links.new(f.outputs[0], k.inputs[0]); t.links.new(q.outputs[0], k.inputs[1])
    t.links.new(k.outputs[0], x.inputs[0]); t.links.new(a.outputs[0], x.inputs[1]); t.links.new(g.outputs[0], x.inputs[2]); t.links.new(x.outputs[0], o.inputs[0]); return m

def poolside(name, base=(.1, .42, .5), power=1., back=(-13.6, -8.3)):
    """The walls of a lit pool seen through the water: small tiles, the net of light that waves throw, and blue that deepens with the distance."""
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; b = t.nodes['Principled BSDF']; L = t.links.new; N = lambda k: t.nodes.new('ShaderNode' + k)
    def M(op, *a):
        q = N('Math'); q.operation = op
        for i, v in enumerate(a):
            if isinstance(v, (int, float)): q.inputs[i].default_value = v
            else: L(v, q.inputs[i])
        return q.outputs[0]
    g = N('NewGeometry'); p = N('SeparateXYZ'); L(g.outputs['Position'], p.inputs[0]); w = N('TexNoise'); w.inputs['Scale'].default_value = 1.3; L(g.outputs['Position'], w.inputs['Vector']); v = N('VectorMath'); v.operation = 'MULTIPLY_ADD'; L(w.outputs[1], v.inputs[0]); v.inputs[1].default_value = (.9, .9, .9); L(g.outputs['Position'], v.inputs[2]); net = 0
    for size in (1.7, 3.1): c = N('TexVoronoi'); c.feature = 'DISTANCE_TO_EDGE'; c.inputs['Scale'].default_value = size; L(v.outputs[0], c.inputs['Vector']); net = M('ADD', M('EXPONENT', M('MULTIPLY', c.outputs[0], -16.)), net)
    line = M('MAXIMUM', M('LESS_THAN', M('FRACT', M('MULTIPLY', p.outputs[0], 6.)), .05), M('LESS_THAN', M('FRACT', M('MULTIPLY', p.outputs[2], 6.)), .05)); deep = M('DIVIDE', M('SUBTRACT', p.outputs[1], back[0]), back[1] - back[0]); s = M('MULTIPLY', M('MULTIPLY', M('ADD', .3, M('MULTIPLY', net, .55)), M('SUBTRACT', 1, M('MULTIPLY', line, .3))), M('MULTIPLY', M('SUBTRACT', 1.1, M('MULTIPLY', deep, .7)), M('ADD', 1.15, M('MULTIPLY', p.outputs[2], .32)))); b.inputs['Base Color'].default_value = (*base, 1); b.inputs['Emission Color'].default_value = (*base, 1); L(M('MULTIPLY', s, power), b.inputs['Emission Strength']); return m

def picture_on_wall(x0, x1, y, z0, z1, frame, colors, seed=0):
    """A large painting in a thin frame: broad washes of paint."""
    m = bpy.data.materials.new('Painting'); m.use_nodes = True; t = m.node_tree; b = t.nodes['Principled BSDF']; c = t.nodes.new('ShaderNodeTexCoord'); a = t.nodes.new('ShaderNodeMapping'); a.inputs['Scale'].default_value = (.42, 1, 1.25); a.inputs['Location'].default_value = (seed, seed * 2, 0); a.inputs['Rotation'].default_value = (0, .35, 0); n = t.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value = .8; n.inputs['Detail'].default_value = 7; n.inputs['Distortion'].default_value = 1.6; r = t.nodes.new('ShaderNodeValToRGB'); e = r.color_ramp.elements; e[0].position = .33; e[1].position = .67; e[0].color = (*colors[0], 1); e[1].color = (*colors[-1], 1)
    for i, q in enumerate(colors[1:-1]): k = e.new(.33 + .34 * (i + 1) / (len(colors) - 1)); k.color = (*q, 1)
    t.links.new(c.outputs['Object'], a.inputs[0]); t.links.new(a.outputs[0], n.inputs['Vector']); t.links.new(n.outputs[0], r.inputs[0]); t.links.new(r.outputs[0], b.inputs['Base Color']); b.inputs['Roughness'].default_value = .75; box(x0, x1, y - .05, y, z0, z1, frame, .004); box(x0 + .025, x1 - .025, y - .056, y - .045, z0 + .025, z1 - .025, m, 0)

def water(name='Pool', deep=(.02, .16, .2), wave=.12, size=1.6, rough=.0, glow=None, power=0):
    if name in bpy.data.materials: return bpy.data.materials[name]
    m = mat(name, deep, rough, spec=.5, glow=glow, power=power); t = m.node_tree; b = t.nodes['Principled BSDF']; g = t.nodes.new('ShaderNodeNewGeometry'); last = None
    for s, w in ((size, wave), (size * .28, wave * .35)):
        n = t.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value = 1 / s; n.inputs['Detail'].default_value = 5; n.inputs['Distortion'].default_value = .6; t.links.new(g.outputs['Position'], n.inputs['Vector']); u = t.nodes.new('ShaderNodeBump'); u.inputs['Strength'].default_value = 1; u.inputs['Distance'].default_value = w * s; t.links.new(n.outputs[0], u.inputs['Height'])
        if last: t.links.new(last.outputs[0], u.inputs['Normal'])
        last = u
    t.links.new(last.outputs[0], b.inputs['Normal']); return m

# ---- shapes
def mesh(name, V, F, m, smooth=False, uv=None):
    me = bpy.data.meshes.new(name); me.from_pydata([tuple(map(float, v)) for v in V], [], [tuple(int(i) for i in f) for f in F]); me.materials.append(m); me.update(); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    if smooth: me.shade_smooth()
    return o
def box(x0, x1, y0, y1, z0, z1, m, round_=.006, turn=None, name='box'):
    V = [(x, y, z) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]; o = mesh(name, V, [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)], m)
    if turn: c = Vector(((x0 + x1) / 2, (y0 + y1) / 2, 0)); o.data.transform(Matrix.Translation(c) @ Matrix.Rotation(R(turn), 4, 'Z') @ Matrix.Translation(-c))
    if round_:
        b = o.modifiers.new('b', 'BEVEL'); b.width = min(round_, .45 * min(abs(x1 - x0), abs(y1 - y0), abs(z1 - z0))); b.segments = 3 if round_ > .02 else 2; b.harden_normals = True; o.data.shade_smooth()
    return o
def cushion(x0, x1, y0, y1, z0, z1, m, r=.06): 
    o = box(x0, x1, y0, y1, z0, z1, m, r); o.modifiers['b'].segments = 5; return o
def disc(x, y, z, r, h, m, n=96, inner=0., name='disc'):
    a = np.linspace(0, 2 * np.pi, n, endpoint=False); c, s = np.cos(a), np.sin(a)
    if inner: V = [(x + q * c[i], y + q * s[i], w) for w in (z, z + h) for q in (inner, r) for i in range(n)]; I = lambda w, q, i: (w * 2 + q) * n + i % n; F = [f for i in range(n) for f in ((I(1, 0, i), I(1, 1, i), I(1, 1, i + 1), I(1, 0, i + 1)), (I(0, 1, i), I(0, 1, i + 1), I(1, 1, i + 1), I(1, 1, i)), (I(0, 0, i + 1), I(0, 0, i), I(1, 0, i), I(1, 0, i + 1)), (I(0, 0, i), I(0, 0, i + 1), I(0, 1, i + 1), I(0, 1, i)))]
    else: V = [(x + r * c[i], y + r * s[i], w) for w in (z, z + h) for i in range(n)]; F = [tuple(range(n))[::-1], tuple(range(n, 2 * n))] + [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)]
    o = mesh(name, V, F, m)
    for p in o.data.polygons: p.use_smooth = abs(p.normal.z) < .5  # round at the side, sharp at the rim
    return o
def shade(x, y, z, r, h, top=.78, color=(1, .80, .56), power=3.2):
    """A lamp shade of linen with the light behind it: open above and below, a hem at both rims, brightest at the height of the bulb."""
    a = np.linspace(0, 2 * np.pi, 72, endpoint=False); n = len(a); K = np.linspace(0, 1, 7); cloth = [mat(f'Shade{i}', (.62, .55, .45), .95, glow=color, power=power * q) for i, q in enumerate((.62, .9, 1., .9, .7, .5))]
    for i in range(6):  # a little of the light is caught before it reaches the rims
        R_ = [r * (1 - (1 - top) * k) for k in K[i:i + 2]]; Z_ = [z + h * k for k in K[i:i + 2]]; V = [(x + (q - w) * math.cos(t), y + (q - w) * math.sin(t), u) for w in (0, .003) for q, u in zip(R_, Z_) for t in a]; F = [(j, (j + 1) % n, n + (j + 1) % n, n + j) for j in range(n)] + [(2 * n + (j + 1) % n, 2 * n + j, 3 * n + j, 3 * n + (j + 1) % n) for j in range(n)]; mesh('shade', V, F, cloth[i], True)
    hem = mat('ShadeHem', (.30, .26, .21), .9); [pipe([(x + (r * (1 - (1 - top) * k) + .001) * math.cos(t), y + (r * (1 - (1 - top) * k) + .001) * math.sin(t), z + h * k) for t in a[::2]], .003, hem, 8, True) for k in (0, 1)]
    disc(x, y, z + h * .30, .028, h * .34, mat('Bulb', (1, .9, .75), .5, glow=(1, .84, .62), power=9), 24); disc(x, y, z + h * .18, .016, h * .12, mat('ShadeBrass', (.6, .42, .2), .3, 1.), 24)
def pipe(P, r, m, n=12, loop=False):
    cu = bpy.data.curves.new('pipe', 'CURVE'); cu.dimensions = '3D'; cu.bevel_depth = r; cu.bevel_resolution = n // 4; cu.use_fill_caps = True; s = cu.splines.new('POLY'); s.points.add(len(P) - 1); s.use_cyclic_u = loop
    for q, p in zip(s.points, P): q.co = (*p, 1)
    cu.materials.append(m); o = bpy.data.objects.new('pipe', cu); bpy.context.scene.collection.objects.link(o); return o
def lamp(x, y, z, sx, sy, power, color=(1, .86, .7), way=(0, 0, -1), seen=False, spread=170):
    l = bpy.data.lights.new('area', 'AREA'); l.shape = 'RECTANGLE'; l.size, l.size_y = sx, sy; l.energy = power; l.color = color; l.spread = R(spread); o = bpy.data.objects.new('area', l); o.location = (x, y, z); o.rotation_euler = Vector(way).to_track_quat('-Z', 'Y').to_euler(); o.visible_camera = seen; bpy.context.scene.collection.objects.link(o); return o
def spot(x, y, z, power, to=(0, 0, -1), angle=50, color=(1, .84, .66), size=.03):
    l = bpy.data.lights.new('spot', 'SPOT'); l.energy = power; l.color = color; l.spot_size = R(angle); l.spot_blend = .7; l.shadow_soft_size = size; o = bpy.data.objects.new('spot', l); o.location = (x, y, z); o.rotation_euler = Vector(to).to_track_quat('-Z', 'Y').to_euler(); o.visible_camera = False; bpy.context.scene.collection.objects.link(o); return o
def windows(a, b, z0, z1, n, frame, pane, thick=.05, deep=.09, rail=True):
    """A glass wall from a to b (x, y) with n panes between slim posts."""
    a, b = Vector((*a, 0)), Vector((*b, 0)); d = (b - a); l = d.length; d /= l; t = Matrix.Translation(a) @ Matrix.Rotation(math.atan2(d.y, d.x), 4, 'Z'); O = [box(-thick / 2 + i * l / n, thick / 2 + i * l / n, -deep / 2, deep / 2, z0, z1, frame, .004) for i in range(n + 1)] + [box(0, l, -deep / 2, deep / 2, z, z + thick, frame, .004) for z in ((z0, z1 - thick) if rail else (z0,))]
    O.append(mesh('pane', [(0, 0, z0), (l, 0, z0), (l, 0, z1), (0, 0, z1)], [(0, 1, 2, 3)], pane))
    for o in O: o.data.transform(t)
    return O
def balustrade(P, z, pane, rail, h=1.08):
    for a, b in zip(P, P[1:]): windows(a, b, z, z + h, max(1, round(math.dist(a, b) / 2.4)), rail, pane, .012, .012, False); pipe([(*a, z + h), (*b, z + h)], .018, rail)
def slats(x0, x1, y, z0, z1, m, back, step=.075, wide=.04, deep=.045, face=-1):
    """A wall of upright wooden slats before a dark back, as one mesh. `face`: which way along y it looks."""
    box(x0, x1, min(y, y - face * .02), max(y, y - face * .02), z0, z1, back, 0); V, F = [], []
    for i in range(int((x1 - x0) / step)):
        a = x0 + i * step + .015; k = len(V); q = y + face * deep; V += [(x, w, z) for z in (z0, z1) for w in (y, q) for x in (a, a + wide)]; F += [tuple(k + j for j in f) for f in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5))]
    return mesh('slats', V, F, m)

# ---- cars, from the glb files that cars_glb.py and unpack.mjs made
CARS = {}
def car(which, x, y, z, turn, paint=None, flake=.35):
    """turn: degrees; at 0 the nose looks to -y."""
    if which not in CARS: was = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=f'{ROOT}/unreal/Import/Cars/{which}.glb'); CARS[which] = [o for o in bpy.data.objects if o not in was]; [setattr(o, 'hide_render', True) for o in CARS[which]]
    M = Matrix.Translation((x, y, z)) @ Matrix.Rotation(R(turn), 4, 'Z'); own = None
    if paint:
        own = mat(f'Paint{paint}{flake}', paint, .32, .35 if flake else 0, coat=1.)
    for o in CARS[which]:
        if o.type != 'MESH': continue
        c = o.copy(); c.hide_render = False; bpy.context.scene.collection.objects.link(c); c.parent = None; c.matrix_world = M @ o.matrix_world
        if own:
            for s in c.material_slots:
                if s.material and s.material.name.split('.')[0] in ('Carpaint', 'Body'): s.link = 'OBJECT'; s.material = own

# ---- what stands in a garage
def turntable(x, y, z, r, steel, top, light):
    disc(x, y, z, r, .03, top, 128); disc(x, y, z, r + .05, .034, steel, 128, r); disc(x, y, z, r + .13, .012, light, 128, r + .09)
def four_post(x, y, z, turn, steel, dark, up=1.95, l=5.0, w=2.75):
    O = []
    for i in (-1, 1):
        for j in (-1, 1): O += [box(i * w / 2 - .06, i * w / 2 + .06, j * l / 2 - .07, j * l / 2 + .07, 0, up + .35, dark, .008), box(i * w / 2 - .13, i * w / 2 + .13, j * l / 2 - .14, j * l / 2 + .14, 0, .015, dark, .003)]
        O += [box(i * .78 - .25, i * .78 + .25, -l / 2 + .05, l / 2 - .05, up - .11, up, steel, .01)]
    for j in (-1, 1): O.append(box(-w / 2 + .05, w / 2 - .05, j * l / 2 - .06, j * l / 2 + .06, up - .16, up - .03, dark, .008))
    for o in O: o.data.transform(Matrix.Translation((x, y, z)) @ Matrix.Rotation(R(turn), 4, 'Z'))
def two_post(x, y, z, turn, dark, accent, up=1.2, w=3.1):
    O = []
    for i in (-1, 1):
        O += [box(i * w / 2 - .12, i * w / 2 + .12, -.15, .15, 0, 3.1, dark, .02), box(i * w / 2 - .2, i * w / 2 + .2, -.26, .26, 0, .02, dark, .004), box(i * w / 2 - i * .13 - .07, i * w / 2 - i * .13 + .07, -.17, .17, up - .2, up + .45, accent, .012)]
        for j in (-1, 1): a = box(-.05, .05, 0, 1.25, up - .13, up - .04, accent, .01); a.data.transform(Matrix.Translation((i * (w / 2 - .17), 0, 0)) @ Matrix.Rotation(math.atan2(i * .9, j * .85), 4, 'Z')); O.append(a)
    for o in O: o.data.transform(Matrix.Translation((x, y, z)) @ Matrix.Rotation(R(turn), 4, 'Z'))

# ---- light, camera, picture
def sky(hdri=None, sun=(4, 200), strength=1., turn=0, sunpower=1., haze=1., seen=1., rich=1.):
    """seen: how bright the sky itself looks in the picture, apart from the light it gives, as a photographer's graded filter does; rich: how strong its colors are there."""
    w = bpy.data.worlds.new('w'); bpy.context.scene.world = w; w.use_nodes = True; t = w.node_tree; g = t.nodes['Background']; g.inputs[1].default_value = strength; path = hdri and os.path.join(SCANS, 'hdri', hdri)
    if path and os.path.exists(path): e = t.nodes.new('ShaderNodeTexEnvironment'); e.image = bpy.data.images.load(path); c = t.nodes.new('ShaderNodeTexCoord'); m = t.nodes.new('ShaderNodeMapping'); m.inputs['Rotation'].default_value = (0, 0, R(turn)); t.links.new(c.outputs['Generated'], m.inputs[0]); t.links.new(m.outputs[0], e.inputs[0]); t.links.new(e.outputs[0], g.inputs[0])
    if path and os.path.exists(path):
        if seen != 1 or rich != 1: h = t.nodes.new('ShaderNodeHueSaturation'); h.inputs['Saturation'].default_value = rich; t.links.new(e.outputs[0], h.inputs['Color']); b = t.nodes.new('ShaderNodeBackground'); b.inputs[1].default_value = strength * seen; t.links.new(h.outputs[0], b.inputs[0]); p = t.nodes.new('ShaderNodeLightPath'); x = t.nodes.new('ShaderNodeMixShader'); t.links.new(p.outputs['Is Camera Ray'], x.inputs[0]); t.links.new(g.outputs[0], x.inputs[1]); t.links.new(b.outputs[0], x.inputs[2]); t.links.new(x.outputs[0], t.nodes['World Output'].inputs[0])
        return
    s = t.nodes.new('ShaderNodeTexSky'); s.sky_type = next(k for k in ('MULTIPLE_SCATTERING', 'NISHITA') if k in s.bl_rna.properties['sky_type'].enum_items.keys()); s.sun_elevation = R(sun[0]); s.sun_rotation = R(sun[1]); s.sun_intensity = sunpower; s.sun_disc = sun[0] > 0
    if hasattr(s, 'aerosol_density'): s.aerosol_density = haze
    t.links.new(s.outputs[0], g.inputs[0])
def picture(path, at, to, lens=24, size=(1600, 900), rays=128, exposure=0., look='AgX - Medium High Contrast', far=None, stop=0., shift=0., bounces=8, texture=2048):
    s = bpy.context.scene; c = bpy.data.cameras.new('c'); o = bpy.data.objects.new('c', c); s.collection.objects.link(o); a, b = Vector(at), Vector(to); o.location = a; o.rotation_euler = (b - a).to_track_quat('-Z', 'Y').to_euler(); c.lens = lens; c.clip_start = .05; c.clip_end = 20000; c.shift_y = shift; s.camera = o
    if stop: c.dof.use_dof = True; c.dof.focus_distance = far or (b - a).length; c.dof.aperture_fstop = stop
    r = s.render; r.engine = 'CYCLES'; r.resolution_x, r.resolution_y = size; y = s.cycles; y.device = 'CPU'; y.samples = rays; y.use_adaptive_sampling = True; y.adaptive_threshold = .02; y.use_denoising = True; y.denoiser = 'OPENIMAGEDENOISE'; y.max_bounces = bounces; y.transparent_max_bounces = 24; y.sample_clamp_indirect = 6; y.caustics_reflective = y.caustics_refractive = False; y.use_light_tree = True; r.use_simplify = True; y.texture_limit_render = str(texture)
    v = s.view_settings; v.view_transform = 'AgX'; v.look = look; v.exposure = exposure; r.image_settings.file_format = 'JPEG' if path.endswith('jpg') else 'PNG'; r.image_settings.quality = 94; r.filepath = path; bpy.ops.render.render(write_still=True)

# ---- scanned things
PROPS = {}
def scanned(name):
    if name not in PROPS:
        path = f'{SCANS}/models/{name}/{name}.gltf'
        if not os.path.exists(path): PROPS[name] = []; print('missing', name)
        else:
            was = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=path); new = [o for o in bpy.data.objects if o not in was]; bpy.context.view_layer.update(); PROPS[name] = [(o, o.matrix_world.copy(), [o.matrix_world @ Vector(c) for c in o.bound_box]) for o in new if o.type == 'MESH' and 'Icosphere' not in o.name]
            for o in new: o.hide_render = True
            for o in new: [m.__setitem__('scan', True) for m in (o.data.materials if o.type == 'MESH' else ()) if m]  # its picture lies on it as it was photographed; without this mark the export lays it on flat, by the metre, and a chair wears scraps of its own leather
    return PROPS[name]
def prop(name, x, y, z, turn=0, scale=1., part=None, tilt=(0, 0), sink=0.):
    """A scanned model, stood on its foot. `part`: only one of its pieces (a number), for models that hold several plants side by side."""
    L = scanned(name)
    if not L: return
    if part is not None: L = [L[part % len(L)]]
    B = [p for _, _, b in L for p in b]; a = [min(p[i] for p in B) for i in range(3)]; b = [max(p[i] for p in B) for i in range(3)]; M = Matrix.Translation((x, y, z - sink)) @ Matrix.Rotation(R(turn), 4, 'Z') @ Matrix.Rotation(R(tilt[0]), 4, 'X') @ Matrix.Rotation(R(tilt[1]), 4, 'Y') @ Matrix.Scale(scale, 4) @ Matrix.Translation((-(a[0] + b[0]) / 2, -(a[1] + b[1]) / 2, -a[2]))
    for o, w, _ in L: c = bpy.data.objects.new(name, o.data); bpy.context.scene.collection.objects.link(c); c.matrix_world = M @ w

def sofa(x, y, z, l, turn, m, base=None, deep=.95):
    base = base or mat('DarkPanel', (.022, .022, .024), .55)
    O = [box(-l / 2, l / 2, 0, deep, .1, .16, base, .01), cushion(-l / 2, l / 2, deep - .22, deep, .16, .74, m, .09)] + [cushion(-l / 2 + i * l / round(l / .95), -l / 2 + (i + 1) * l / round(l / .95) - .012, .0, deep - .2, .16, .43, m, .07) for i in range(round(l / .95))] + [cushion(-l / 2 + i * l / round(l / .95) + .05, -l / 2 + (i + 1) * l / round(l / .95) - .06, deep - .42, deep - .2, .42, .82, m, .1) for i in range(round(l / .95))]
    for o in O: o.data.transform(Matrix.Translation((x, y, z)) @ Matrix.Rotation(R(turn), 4, 'Z'))

def facade(name, wide, high, rib, sill, lit, floors, frame, pane, lights, power=.85, band=0):
    """A tower's skin by night: frames and dark glass that mirrors the sky, rooms lit one by one or a floor at a time, brighter under their ceilings, and the haze of the city growing with the distance."""
    if name in bpy.data.materials: return bpy.data.materials[name]
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; b = t.nodes['Principled BSDF']; L = t.links.new; N = lambda k: t.nodes.new('ShaderNode' + k)
    def M(op, *a):
        q = N('Math'); q.operation = op
        for i, v in enumerate(a):
            if isinstance(v, (int, float)): q.inputs[i].default_value = v
            else: L(v, q.inputs[i])
        return q.outputs[0]
    def V(*a):
        q = N('CombineXYZ')
        for i, v in enumerate(a):
            if isinstance(v, (int, float)): q.inputs[i].default_value = v
            else: L(v, q.inputs[i])
        return q.outputs[0]
    def dice(*a): q = N('TexWhiteNoise'); L(V(*a), q.inputs[0]); s = N('SeparateColor'); L(q.outputs[1], s.inputs[0]); return q.outputs[0], s.outputs[1], s.outputs[2]
    g = N('NewGeometry'); p = N('SeparateXYZ'); L(g.outputs['Position'], p.inputs[0]); n = N('SeparateXYZ'); L(g.outputs['True Normal'], n.inputs[0]); o = M('MULTIPLY', N('ObjectInfo').outputs['Random'], 999); face = M('FLOOR', M('ADD', M('MULTIPLY', M('ADD', n.outputs[0], M('MULTIPLY', n.outputs[1], 2.3)), 9), .5))
    u = M('DIVIDE', M('SUBTRACT', M('MULTIPLY', p.outputs[1], n.outputs[0]), M('MULTIPLY', p.outputs[0], n.outputs[1])), wide); v = M('DIVIDE', p.outputs[2], high); fu, fv, iu, iv = M('FRACT', u), M('FRACT', v), M('FLOOR', u), M('FLOOR', v); wall = M('LESS_THAN', M('ABSOLUTE', n.outputs[2]), .5)
    hole = M('MULTIPLY', M('MULTIPLY', M('GREATER_THAN', M('MINIMUM', fu, M('SUBTRACT', 1, fu)), rib), M('GREATER_THAN', fv, sill)), M('MULTIPLY', M('LESS_THAN', fv, .93), wall)); plant = M('GREATER_THAN', M('MODULO', M('ADD', iv, M('FLOOR', M('MULTIPLY', o, .031))), 19), 1.5) if band == 0 else 1
    a, a1, a2 = dice(iu, iv, M('ADD', o, face)); c, c1, c2 = dice(M('FLOOR', M('DIVIDE', u, 6)), iv, M('ADD', o, face)); f, f1, f2 = dice(iv, o, 7); on = M('MAXIMUM', M('MULTIPLY', M('LESS_THAN', a, lit), M('LESS_THAN', c, .62)), M('MULTIPLY', M('LESS_THAN', f, floors), M('LESS_THAN', a, .86))); room = M('MULTIPLY', M('ADD', .35, M('MULTIPLY', M('POWER', fv, 2), .9)), M('ADD', .12, M('MULTIPLY', a2, M('ADD', .35, M('MULTIPLY', c2, .8)))))
    ramp = N('ValToRGB'); e = ramp.color_ramp.elements; e[0].color = (*lights[0], 1); e[1].color = (*lights[2], 1); k = e.new(.6); k.color = (*lights[1], 1); L(M('ADD', M('MULTIPLY', c1, .7), M('MULTIPLY', a1, .3)), ramp.inputs[0]); q = N('Mix'); q.data_type = 'RGBA'; q.inputs[6].default_value = (*frame, 1); q.inputs[7].default_value = (*pane, 1); L(hole, q.inputs[0]); L(q.outputs[2], b.inputs['Base Color']); L(M('SUBTRACT', .55, M('MULTIPLY', hole, .47)), b.inputs['Roughness']); b.inputs['Specular IOR Level'].default_value = .8
    L(ramp.outputs[0], b.inputs['Emission Color']); L(M('MULTIPLY', M('MULTIPLY', M('MULTIPLY', on, hole), plant), M('MULTIPLY', room, power * 2)), b.inputs['Emission Strength'])
    d = N('CameraData'); h = N('Emission'); h.inputs[0].default_value = (.125, .15, .22, 1); L(M('ADD', .1, M('MULTIPLY', M('EXPONENT', M('MULTIPLY', M('ADD', p.outputs[2], 170), -.016)), .3)), h.inputs[1]); x = N('MixShader'); L(M('SUBTRACT', 1, M('EXPONENT', M('DIVIDE', d.outputs[2], -2300.))), x.inputs[0]); L(b.outputs[0], x.inputs[1]); L(h.outputs[0], x.inputs[2]); L(x.outputs[0], t.nodes['Material Output'].inputs[0]); return m

def city(low=-170., near=170, far=2600, keep=None, seed=5):
    """A city by night to look out on: glass towers, stone towers with steps, round and cut-off ones, homes with balconies, streets that glow."""
    r = random.Random(seed); W, C, O = (1, .62, .32), (1, .82, .6), (.8, .9, 1); S = [facade('Curtain', 1.5, 3.9, .045, .16, .2, .14, (.05, .06, .075), (.02, .03, .042), (W, C, O)), facade('Bands', 3., 3.8, .02, .42, .24, .16, (.13, .14, .15), (.02, .026, .034), (C, O, O)), facade('Stone', 2.7, 3.7, .27, .3, .36, .03, (.25, .21, .17), (.02, .022, .028), (W, C, O)), facade('Ribs', 1.9, 3.8, .2, .1, .26, .08, (.2, .2, .2), (.015, .02, .03), (W, C, O)), facade('Homes', 4.4, 3.2, .1, .3, .4, .0, (.17, .165, .16), (.02, .026, .034), (W, W, C), .6, 1)]
    red = mat('Beacon', glow=(1, .05, .02), power=24); crown = mat('Crown', glow=(1, .78, .52), power=2.2); cold = mat('CrownCold', glow=(.6, .8, 1), power=1.8); roof = mat('Roof', (.05, .05, .055), .8); slab = mat('Slab', (.2, .195, .19), .7); black = mat('Black', (.012, .012, .013), .38, .6); block = 74
    def ring(kind, a, b):
        if kind == 'round': return [(a * math.cos(q * math.pi / 14), b * math.sin(q * math.pi / 14)) for q in range(28)]
        if kind == 'cut': c = min(a, b) * .32; return [(a, -b + c), (a, b - c), (a - c, b), (-a + c, b), (-a, b - c), (-a, -b + c), (-a + c, -b), (a - c, -b)]
        if kind == 'notch': c = min(a, b) * .2; return [(a, -b + c), (a, b - c), (a - c, b - c), (a - c, b), (-a + c, b), (-a + c, b - c), (-a, b - c), (-a, -b + c), (-a + c, -b + c), (-a + c, -b), (a - c, -b), (a - c, -b + c)]
        return [(a, -b), (a, b), (-a, b), (-a, -b)]
    def part(x, y, P, z0, z1, m, top=1., slope=0.): n = len(P); a = max(abs(p[0]) for p in P); return mesh('tower', [(x + px, y + py, z0) for px, py in P] + [(x + px * top, y + py * top, z1 + slope * px / a) for px, py in P], [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [tuple(range(n, 2 * n))], m)
    def tower(x, y, a, b, h, close):
        q = r.random(); tall = h > 105; z = low + h; m = S[r.choice((0, 0, 1, 3, 2)) if tall else r.choice((1, 2, 2, 4, 4, 0))]; kind = r.choice(('box', 'box', 'cut', 'notch', 'round')) if tall else r.choice(('box', 'box', 'box', 'notch')); P = ring(kind, a, b); part(x, y, ring('box', a * 1.12, b * 1.12), low, low + 14 + 8 * r.random(), S[1])
        if tall and q < .36:  # steps
            f, k = 0, 1.
            for u, w in ((.5 + .15 * r.random(), .82), (.82, .62), (1., .4)): Q = [(p * k, s * k) for p, s in P]; part(x, y, Q, low + h * f, low + h * u, m); part(x, y, [(p * 1.015, s * 1.015) for p, s in Q], low + h * u - .9, low + h * u + .9, slab); f = u; k = w
            tip = k / .4 * .5
        elif tall and q < .56: part(x, y, P, low, z, m, .72 + .16 * r.random()); tip = .4
        elif tall and q < .72: e = a * (.7 + r.random()); part(x, y, P, low, z - e, m, 1, e); tip = 0
        else: part(x, y, P, low, z, m); part(x, y, [(p * 1.02, s * 1.02) for p, s in P], z - .4, z + 1.1, slab); tip = .55
        if m is S[4] and close: [part(x, y, [(p * 1.07, s * 1.07) for p, s in P], low + f * 3.2 + 1.0, low + f * 3.2 + 1.25, slab) for f in range(5, int(h / 3.2))]
        if tip: part(x, y, ring('box', a * tip, b * tip), z, z + 4 + 5 * r.random(), roof)
        if close and tip: [part(x + a * (r.random() - .5), y + b * (r.random() - .5), ring('box', 1.2 + r.random(), 1.2 + r.random()), z, z + 2 + 2 * r.random(), slab) for _ in range(4)]
        if tall and r.random() < .33: part(x, y, [(p * (.42 if tip == .5 else .9 if q < .56 else 1.02), s * (.42 if tip == .5 else .9 if q < .56 else 1.02)) for p, s in P], z - (3.4 if tip else 2 * a + 4), z - (2.6 if tip else 2 * a + 3.2), r.choice((crown, cold)))
        if h > 170 and tip: part(x, y, ring('round', .7, .7), z + 4, z + 26 + 20 * r.random(), black, .2); part(x, y, ring('round', .5, .5), z + 26, z + 27, red)
        elif tall: part(x, y, ring('round', .35, .35), z + 9, z + 9.7, red) if tip else None
    for i in range(-36, 37):
        for j in range(-36, 37):
            one = r.random() < .3
            for a, c_ in (((0, 0),) if one else ((-17, -17), (17, -17), (-17, 17), (17, 17))):
                x, y = i * block + a, j * block + c_; d = math.hypot(x, y)
                if d < near or d > far or (keep and not keep(x, y)) or r.random() < .08: continue
                core = math.exp(-((x - 130) ** 2 + (y + 620) ** 2) / 400 ** 2) + .5 * math.exp(-((x + 700) ** 2 + (y + 900) ** 2) / 300 ** 2); h = 16 + 38 * r.random() ** 1.4 + core * (30 + 235 * r.random() ** 1.9) * (1.15 if one else .85); h = min(h, -low * (.5 + .3 * r.random())) if d < 420 else h; k = (17 + 5 * r.random()) if one else 10.5 + 4 * r.random(); tower(x, y, k, k * (.7 + .4 * r.random()) if one else 10.5 + 4 * r.random(), h, d < 900)
    st = mat('Street', (.02, .02, .022), .6, glow=(1, .56, .25), power=.35); mesh('ground', [(-far, -far, low), (far, -far, low), (far, far, low), (-far, far, low)], [(0, 1, 2, 3)], mat('Ground', (.02, .02, .022), .7)); warm = mat('Tail', glow=(1, .08, .03), power=16); head = mat('Head', glow=(1, .9, .75), power=22)
    for i in range(-22, 23):
        c_ = i * block + block / 2
        for A in (0, 1):
            f = lambda a, b_: (a, b_) if A else (b_, a); P = [f(c_ - 7, -1700), f(c_ + 7, -1700), f(c_ + 7, 1700), f(c_ - 7, 1700)]; mesh('street', [(*q_, low + .3) for q_ in P], [(0, 1, 2, 3)], st); V, F, V2, F2 = [], [], [], []
            for k in range(150):
                z = -1700 + 3400 * r.random()
                for vv, ff, o_ in ((V, F, -3), (V2, F2, 3)): z += 9; n_ = len(vv); vv += [(*f(c_ + o_ + dx, z + dy), low + 1.4) for dx, dy in ((-.9, -.7), (.9, -.7), (.9, .7), (-.9, .7))]; ff.append((n_, n_ + 1, n_ + 2, n_ + 3))
            mesh('tails', V, F, warm); mesh('heads', V2, F2, head)
