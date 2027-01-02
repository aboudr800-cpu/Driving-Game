"""The little pictures of everything a house can be done up with, for the menu's page House: one for each choice in Homes/Home.cpp, each a corner of a room (or garage, or garden) with the thing itself in it.
    python samples.py FOLDER part[:choice] ...      makes FOLDER/T_Home_<part>_<choice>.jpg, or T_Look_<theme>.jpg for look[:theme]
    python samples.py FOLDER all 2/5                the second fifth of them all
Uses kit.py; scans from HouseScans (Poly Haven, CC0), cars from unreal/Import/Cars."""
import re, sys, tempfile, time; from kit import *; import kit
OUT = sys.argv[1]; HOME = open(ROOT + '/unreal/Source/ForARide/Homes/Home.cpp').read(); SIZE = (480, 320); FONT = os.environ.get('BARLOW')
if not FONT: # the game's own lettering, as Blender can read it
    try: from fontTools.ttLib import TTFont; import tempfile; FONT = os.path.join(tempfile.gettempdir(), 'ride_barlow.ttf'); _f = TTFont(ROOT + '/src/fonts/barlow-600.woff2'); _f.flavor = None; _f.save(FONT)
    except ImportError: FONT = FONT if FONT and os.path.exists(FONT) else None  # without brotli: the one unpacked before
PARTS = {m[1]: re.findall(r'\{"(\w+)", "[^"]+"\}', m[2]) for m in re.finditer(r'\{"(\w+)", "[^"]+", \{((?:\{"\w+", "[^"]+"\},? ?)+)\}\}', HOME)}
LOOKS = {m[1]: dict(w.split('=') for w in m[2].split()) for m in re.finditer(r'\{"(\w+)", "[^"]+", "[^"]+", Made\("([^"]*)"', HOME)}
CUPS = True; LAMPS = dict(warm=(1, .72, .44), soft=(1, .9, .78), day=(1, .96, .92))

# ---- what things are made of: the same names as in the game
def M(kind, id):
    f = {
     'stone': lambda: slabs('Stone'), 'travertine': lambda: slabs('Stone'), 'limestone': lambda: mat('Limestone', (.55, .51, .45), .3, scan='marble_01', size=3., dull=.5, tint=(1, .98, .97), mix=(.14, .3), relief=.1),
     'plaster': lambda: mat('Plaster', (.78, .755, .72), .9, bump=.10, bumpsize=9), 'white': lambda: mat('White', (.82, .81, .79), .6, bump=.04, bumpsize=60), 'greige': lambda: mat('Greige', (.40, .35, .295), .9, bump=.14, bumpsize=7),
     'concrete': lambda: mat('Concrete', (.5, .49, .47), .7, scan='concrete_wall_008', size=2.6, dull=.3, tint=(.95, .94, .93)), 'graphite': lambda: mat('Graphite', (.045, .048, .053), .55, bump=.05, bumpsize=80), 'olive': lambda: mat('Olive', (.075, .085, .045), .85, bump=.12, bumpsize=8), 'navy': lambda: mat('Navy', (.014, .026, .062), .7, bump=.05, bumpsize=70),
     'oak': lambda: mat('Oak', (.5, .36, .22), .45, scan='oak_veneer_01', size=1.6, dull=.8), 'walnut': lambda: mat('Walnut', (.2, .11, .06), .4, scan='american_walnut_veneer', size=1.6, dull=1.5, tint=(.80, .60, .46)), 'smoked': lambda: mat('Smoked', (.13, .09, .06), .45, scan='oak_veneer_01', size=1.6, dull=.6, tint=(.3, .25, .21)), 'ash': lambda: mat('Ash', (.03, .028, .027), .5, scan='black_oak_veneer', size=1.4, tint=(.7, .7, .7)), 'cedar': lambda: mat('Cedar', (.35, .19, .1), .6, scan='teak_veneer', size=1.8, tint=(.95, .82, .7)),
     'boards': lambda: planks('Boards', 'oak_veneer_01', (1.05, .95, .84), .9), 'walnutboards': lambda: planks('WalnutBoards', 'american_walnut_veneer', (.72, .54, .42), 1.5), 'herringbone': lambda: mat('Herring', (.4, .27, .16), .32, scan='herringbone_parquet', size=2., dull=.75, tint=(.95, .88, .8), relief=.2),
     'polished': lambda: mat('Polished', (.3, .3, .29), .12, coat=.4, scan='brushed_concrete', size=4, dull=.15, tint=(1., .99, .97), mix=(.06, .2), relief=.03), 'marble': lambda: veined('Marble', (.80, .79, .77), (.36, .36, .37)), 'calacatta': lambda: veined('Calacatta', (.84, .82, .79), (.42, .34, .25), .55), 'blackmarble': lambda: veined('BlackMarble', (.012, .012, .014), (.62, .6, .56), .35), 'nero': lambda: veined('BlackMarble', (.012, .012, .014), (.62, .6, .56), .35), 'green': lambda: veined('GreenMarble', (.012, .06, .038), (.30, .42, .34), .34),
     'terrazzo': terrazzo, 'steel': lambda: mat('Brushed', (.6, .6, .61), .28, 1., bump=.02, bumpsize=200), 'black': lambda: mat('Black', (.012, .012, .013), .4, .5), 'dark': lambda: mat('DarkPanel', (.022, .022, .024), .55),
     'epoxy': lambda: mat('Epoxy', (.16, .165, .17), .07, coat=.8, mix=(.04, .1)), 'glossblack': lambda: mat('GlossBlack', (.007, .007, .008), .05, coat=1.), 'glosswhite': lambda: mat('GlossWhite', (.78, .78, .78), .06, coat=1.), 'asphalt': lambda: mat('Asphalt', (.07, .07, .072), .7, scan='asphalt_02', size=2.2, tint=(.75, .75, .77)), 'checker': lambda: checks('Checker'), 'raw': lambda: mat('Raw', (.4, .37, .33), .95, scan='concrete_wall_008', size=1.6, dull=.6, tint=(.72, .67, .6), relief=1.2),
     'linen': lambda: mat('Linen', (.6, .56, .5), .95, scan='poly_wool_herringbone', size=.5, tint=(1.7, 1.6, 1.46)), 'cognac': lambda: mat('Cognac', (.33, .14, .05), .45, scan='brown_leather', size=.7, tint=(1.7, 1.4, 1.15)), 'blackleather': lambda: mat('BlackLeather', (.02, .02, .021), .38, scan='brown_leather', size=.7, dull=0, tint=(.16, .16, .17)), 'cream': lambda: mat('Cream', (.74, .69, .6), 1, scan='curly_teddy_natural', size=.45, dull=.5, tint=(1.35, 1.28, 1.18), relief=1.1), 'gray': lambda: mat('Gray', (.2, .2, .21), 1, scan='poly_wool_herringbone', size=.4, dull=0, tint=(.62, .63, .66)), 'velvet': lambda: velvet('Velvet', (.008, .045, .026)), 'red': lambda: mat('RedLeather', (.4, .012, .012), .36, scan='brown_leather', size=.7, dull=0, tint=(2.4, .1, .08)),
     'led': lambda: mat('Led', (0, 0, 0), glow=(1, .93, .84), power=12), 'warm': lambda: mat('Warm', (0, 0, 0), glow=(1, .62, .3), power=8), 'soft': lambda: mat('Soft', (0, 0, 0), glow=(1, .95, .9), power=5), 'grass': lambda: mat('Lawn', (.09, .15, .04), 1, scan='leafy_grass', size=1.6, dull=.8, tint=(.75, .95, .5)), 'gravel': lambda: mat('Gravel', (.55, .52, .47), 1, scan='gravel_floor', size=1.8, dull=.4, tint=(1.4, 1.36, 1.28)), 'sand': lambda: mat('Sand', (.55, .42, .28), 1, scan='coast_sand_rocks_02', size=2.6, dull=.7, tint=(1.15, 1.05, .9)), 'moss': lambda: mat('Moss', (.05, .12, .02), 1, scan='sparse_grass', size=1., dull=1.1, tint=(.7, 1.1, .4)),
    }; return f[kind if kind in f else id]()
def nodes(name):
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; return m, t, t.nodes['Principled BSDF'], t.links.new, lambda k: t.nodes.new('ShaderNode' + k)
def planks(name, scan, tint, dull, wide=.19, long=2.2):
    """Wide boards: every one its own piece of the veneer, a shade lighter or darker, with a thin shadow between them. They run away from the viewer."""
    if name in bpy.data.materials: return bpy.data.materials[name]
    m, t, b, L, N = nodes(name); g = N('NewGeometry'); p = N('SeparateXYZ'); L(g.outputs['Position'], p.inputs[0])
    def F(op, *a):
        q = N('Math'); q.operation = op
        for i, v in enumerate(a):
            if isinstance(v, (int, float)): q.inputs[i].default_value = v
            else: L(v, q.inputs[i])
        return q.outputs[0]
    u = F('DIVIDE', p.outputs[0], wide); row = F('FLOORED_MODULO', F('FLOOR', u), 12); v = F('FLOORED_MODULO', F('ADD', F('DIVIDE', p.outputs[1], long), F('MULTIPLY', row, .377)), 2); d = N('TexWhiteNoise'); c = N('CombineXYZ'); L(row, c.inputs[0]); L(F('FLOOR', v), c.inputs[1]); L(c.outputs[0], d.inputs[0]); k = N('SeparateColor'); L(d.outputs[1], k.inputs[0]); fx, fy = F('FRACT', u), F('FRACT', v)
    w = N('CombineXYZ'); L(F('ADD', F('MULTIPLY', p.outputs[0], .62), F('MULTIPLY', k.outputs[0], 7.)), w.inputs[0]); L(F('ADD', F('MULTIPLY', p.outputs[1], 3 / (2 * long)), F('MULTIPLY', k.outputs[1], 7.)), w.inputs[1]); i = N('TexImage'); folder = os.path.join(SCANS, 'tex', scan); i.image = bpy.data.images.load(next(os.path.join(folder, f) for f in os.listdir(folder) if f.startswith('diff')), check_existing=True); L(w.outputs[0], i.inputs[0]); h = N('HueSaturation'); h.inputs['Saturation'].default_value = dull; L(F('ADD', .78, F('MULTIPLY', k.outputs[2], .42)), h.inputs['Value']); L(i.outputs[0], h.inputs['Color'])
    gap = F('MAXIMUM', F('GREATER_THAN', F('ABSOLUTE', F('SUBTRACT', fx, .5)), .5 - .0016 / wide), F('GREATER_THAN', F('ABSOLUTE', F('SUBTRACT', fy, .5)), .5 - .0016 / long)); x = N('Mix'); x.data_type = 'RGBA'; x.blend_type = 'MULTIPLY'; x.inputs[0].default_value = 1; L(h.outputs[0], x.inputs[6]); x.inputs[7].default_value = (*tint, 1); y = N('Mix'); y.data_type = 'RGBA'; L(gap, y.inputs[0]); L(x.outputs[2], y.inputs[6]); y.inputs[7].default_value = (.02, .014, .01, 1); L(y.outputs[2], b.inputs['Base Color']); L(F('ADD', .26, F('MULTIPLY', k.outputs[1], .1)), b.inputs['Roughness']); return m
def veined(name, ground, vein, much=.45, size=1.1, lean=.7):
    """Polished marble: veins that all run one way, swell, thin out and vanish, finer ones between them, in soft clouds."""
    if name in bpy.data.materials: return bpy.data.materials[name]
    m, t, b, L, N = nodes(name); g = N('NewGeometry')
    def F(op, *a):
        q = N('Math'); q.operation = op
        for i, v in enumerate(a):
            if isinstance(v, (int, float)): q.inputs[i].default_value = v
            else: L(v, q.inputs[i])
        return q.outputs[0]
    def field(scale, detail, off, squash=1., rough=.55, bend=.0):
        k = N('Mapping'); k.vector_type = 'TEXTURE'; k.inputs['Rotation'].default_value = (lean, lean * .8, lean); k.inputs['Location'].default_value = (off, off * .7, 0); k.inputs['Scale'].default_value = (squash, 1, 1); L(g.outputs['Position'], k.inputs[0]); n = N('TexNoise'); n.inputs['Scale'].default_value = scale * size; n.inputs['Detail'].default_value = detail; n.inputs['Roughness'].default_value = rough; n.inputs['Distortion'].default_value = bend; L(k.outputs[0], n.inputs['Vector']); return n.outputs[0]
    all_ = 0
    for scale, w, p, off, sq in ((.55, .022, 1., 3., 2.6), (.95, .010, .75, 11., 2.2), (2.1, .008, .42, 23., 1.8)):
        ridge = F('ABSOLUTE', F('SUBTRACT', field(scale, 7, off, sq, .52, .5), .5)); wide = F('MULTIPLY', w, F('ADD', .25, F('MULTIPLY', F('MAXIMUM', F('SUBTRACT', field(1.3, 3, off + 40), .38), 0), 6))); r = N('MapRange'); r.interpolation_type = 'SMOOTHERSTEP'; L(ridge, r.inputs[0]); L(wide, r.inputs['From Max']); r.inputs['To Min'].default_value = 1; r.inputs['To Max'].default_value = 0; soft = N('MapRange'); soft.interpolation_type = 'SMOOTHERSTEP'; L(ridge, soft.inputs[0]); L(F('MULTIPLY', wide, 5), soft.inputs['From Max']); soft.inputs['To Min'].default_value = .34; soft.inputs['To Max'].default_value = 0
        there = N('MapRange'); there.interpolation_type = 'SMOOTHSTEP'; L(field(.8, 2, off + 70), there.inputs[0]); there.inputs['From Min'].default_value = .40; there.inputs['From Max'].default_value = .58; all_ = F('MAXIMUM', all_, F('MULTIPLY', F('MULTIPLY', F('MAXIMUM', r.outputs[0], soft.outputs[0]), there.outputs[0]), p))
    cloud = F('MULTIPLY', F('MAXIMUM', F('SUBTRACT', field(.8, 6, 5., 1.8), .47), 0), .9 if sum(ground) > 1 else .22); f = F('MINIMUM', F('MULTIPLY', F('ADD', F('MULTIPLY', all_, 2.1), cloud), much), 1); x = N('Mix'); x.data_type = 'RGBA'; L(f, x.inputs[0]); x.inputs[6].default_value = (*ground, 1); x.inputs[7].default_value = (*vein, 1); L(x.outputs[2], b.inputs['Base Color']); b.inputs['Roughness'].default_value = .09; b.inputs['Coat Weight'].default_value = .3; return m
def onyx():
    """Honey onyx lit from behind: thin wavering layers, from cream over amber to dark honey, and milky clouds."""
    if 'Onyx' in bpy.data.materials: return bpy.data.materials['Onyx']
    m, t, b, L, N = nodes('Onyx'); g = N('NewGeometry'); k = N('Mapping'); k.inputs['Rotation'].default_value = (0, .5, 0); k.inputs['Scale'].default_value = (.35, 1, 1); L(g.outputs['Position'], k.inputs[0]); n = N('TexNoise'); n.inputs['Scale'].default_value = .95; n.inputs['Detail'].default_value = 5; n.inputs['Roughness'].default_value = .42; n.inputs['Distortion'].default_value = .6; L(k.outputs[0], n.inputs['Vector']); w = N('Math'); w.operation = 'MULTIPLY'; w.inputs[1].default_value = 5.2; L(n.outputs[0], w.inputs[0]); f = N('Math'); f.operation = 'PINGPONG'; f.inputs[1].default_value = 1; L(w.outputs[0], f.inputs[0]); r = N('ValToRGB'); e = r.color_ramp.elements; e[0].position = 0; e[0].color = (.30, .10, .022, 1); e[1].position = 1; e[1].color = (.80, .56, .30, 1)
    for p, c in ((.10, (.62, .30, .09)), (.22, (.74, .44, .17)), (.27, (.40, .15, .035)), (.33, (.78, .50, .22)), (.55, (.70, .37, .12)), (.62, (.86, .68, .44)), (.68, (.60, .27, .07)), (.80, (.80, .52, .24))): q = e.new(p); q.color = (*c, 1)
    L(f.outputs[0], r.inputs[0]); h = N('TexNoise'); h.inputs['Scale'].default_value = 1.7; h.inputs['Detail'].default_value = 6; L(g.outputs['Position'], h.inputs['Vector']); v = N('MapRange'); v.inputs['From Min'].default_value = .3; v.inputs['From Max'].default_value = .7; v.inputs['To Min'].default_value = .35; v.inputs['To Max'].default_value = 1.; L(h.outputs[0], v.inputs[0]); L(r.outputs[0], b.inputs['Base Color']); L(r.outputs[0], b.inputs['Emission Color']); L(v.outputs[0], b.inputs['Emission Strength']); b.inputs['Roughness'].default_value = .08; b.inputs['Coat Weight'].default_value = .4; return m
def terrazzo():
    if 'Terrazzo' in bpy.data.materials: return bpy.data.materials['Terrazzo']
    m, t, b, L, N = nodes('Terrazzo'); g = N('NewGeometry'); v = N('TexVoronoi'); v.inputs['Scale'].default_value = 26; L(g.outputs['Position'], v.inputs['Vector']); r = N('ValToRGB'); e = r.color_ramp; e.interpolation = 'CONSTANT'; e.elements[0].color = (.70, .67, .62, 1); e.elements[1].position = .42; e.elements[1].color = (.33, .27, .22, 1)
    for p, c in ((.55, (.82, .8, .76)), (.72, (.18, .18, .19)), (.8, (.55, .33, .22)), (.9, (.62, .6, .56))): q = e.elements.new(p); q.color = (*c, 1)
    s = N('SeparateColor'); L(v.outputs['Color'], s.inputs[0]); L(s.outputs[0], r.inputs[0]); d = N('Math'); d.operation = 'LESS_THAN'; d.inputs[1].default_value = .46; L(v.outputs['Distance'], d.inputs[0]); x = N('Mix'); x.data_type = 'RGBA'; L(d.outputs[0], x.inputs[0]); x.inputs[6].default_value = (.70, .67, .62, 1); L(r.outputs[0], x.inputs[7]); L(x.outputs[2], b.inputs['Base Color']); b.inputs['Roughness'].default_value = .12; return m
def checks(name, a=(.75, .74, .72), b_=(.012, .012, .013), size=.6):
    if name in bpy.data.materials: return bpy.data.materials[name]
    m, t, b, L, N = nodes(name); g = N('NewGeometry'); c = N('TexChecker'); c.inputs['Scale'].default_value = 1 / size; p = N('VectorMath'); p.operation = 'ADD'; p.inputs[1].default_value = (.01, .01, .33); L(g.outputs['Position'], p.inputs[0]); L(p.outputs[0], c.inputs['Vector']); c.inputs[1].default_value = (*a, 1); c.inputs[2].default_value = (*b_, 1); L(c.outputs[0], b.inputs['Base Color']); b.inputs['Roughness'].default_value = .08; return m
def velvet(name, c): m = mat(name, c, .8, bump=.05, bumpsize=40); b = m.node_tree.nodes['Principled BSDF']; b.inputs['Sheen Weight'].default_value = .45; b.inputs['Sheen Tint'].default_value = (c[0] * 4 + .03, c[1] * 4 + .03, c[2] * 4 + .03, 1); b.inputs['Sheen Roughness'].default_value = .35; return m
def image(name, make, rough=.7, glow=0., across=None):
    """A picture drawn by PIL, laid flat: `across`: (x0, y0, x1, y1) it covers, seen from above; or the object's own faces by UV."""
    if name in bpy.data.materials: return bpy.data.materials[name]
    f = os.path.join(tempfile.gettempdir(), f'_{os.getpid()}_{name}.png'); make().save(f); m, t, b, L, N = nodes(name); i = N('TexImage'); i.image = bpy.data.images.load(f); i.image.pack(); os.remove(f); i.extension = 'EXTEND'; g = N('NewGeometry'); p = N('Mapping'); p.vector_type = 'POINT'; p.inputs['Location'].default_value = (-across[0] / (across[2] - across[0]), -across[1] / (across[3] - across[1]), 0); p.inputs['Scale'].default_value = (1 / (across[2] - across[0]), 1 / (across[3] - across[1]), 1)
    s = N('SeparateXYZ'); L(g.outputs['Position'], s.inputs[0]); c = N('CombineXYZ'); L(s.outputs[0], c.inputs[0]); L(s.outputs[1 if len(across) < 5 else 2], c.inputs[1]); L(c.outputs[0], p.inputs[0]); L(p.outputs[0], i.inputs[0]); L(i.outputs[0], b.inputs['Base Color']); b.inputs['Roughness'].default_value = rough
    if glow: L(i.outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = glow
    return m

# ---- the corners things stand in
def clean():
    keep = {o for L_ in kit.CARS.values() for o in L_} | {o for L_ in kit.PROPS.values() for o, _, _ in L_}
    for o in list(bpy.data.objects):
        if o not in keep and not o.hide_render: bpy.data.objects.remove(o, do_unlink=True)
    for B in (bpy.data.meshes, bpy.data.lights, bpy.data.cameras, bpy.data.curves): [B.remove(q) for q in list(B) if not q.users]
def air(c=(1, .9, .8), power=.25): w = bpy.data.worlds.new('w'); bpy.context.scene.world = w; w.use_nodes = True; g = w.node_tree.nodes['Background']; g.inputs[0].default_value = (*c, 1); g.inputs[1].default_value = power
def shoot(at, to, lens=35, ex=0., stop=0., rays=40): SHOT.update(at=at, to=to, lens=lens, exposure=ex, stop=stop, rays=rays)
SHOT = {}
def room(walls='plaster', floor='limestone', ceil=None, w=3.2, h=2.8, wash=130, fill=60, side=True, warm='warm'):
    """A wall washed from above, a floor, daylight from the left."""
    air(power=.18); W = M('raw' if walls == 'rough' else walls, walls); F = M(floor, floor); box(-w, w, 0, .1, 0, h, W, 0); box(-w, w, -6, 0, -.1, 0, F, 0)
    if walls in ('oak', 'walnut') : [box(x - .004, x + .004, -.002, .01, 0, h, M('black', ''), 0) for x in np.arange(-w, w, .8)]
    box(-w, w, -.30, 0, h, h + .1, M('dark', ''), 0) if ceil is None else box(-w, w, -6, .1, h, h + .1, ceil, 0); lamp(0, -.14, h - .03, w * 2, .06, wash, LAMPS[warm], (0, .12, -1)); lamp(-3.2, -3.4, 2.1, 2.2, 2.6, fill * 2.2, (.86, .92, 1), (1, .55, -.25)); lamp(2.2, -4.5, 2.7, 1.5, 1.5, fill * .7, LAMPS['soft'], (-.4, .7, -.8))
def table(x, y, z=0): prop('modern_coffee_table_01', x, y, z, 0)
def bay(floor='epoxy', walls='concrete', lights=True, which='sp3', paint=None, turn=140, at=(0, -.2), h=3.4, w=5.2):
    """A piece of garage with a car."""
    air((1, .97, .93), .06); box(-w, w, -7, 3., -.1, 0, M(floor, floor), 0); box(w, w + .1, -7, 3.1, 0, h, M(walls or 'graphite', walls), 0)
    if which and turn == 140: lamp(-1.6, -5.6, 2.9, 3., 1., 150, LAMPS['day'], (.35, 1, -.45))  # so that the nose is lit
    if walls: box(-w, w, 3., 3.1, 0, h, M(walls, walls), 0)
    if lights: box(-1.9, 1.9, -1.4, 1., h - .1, h - .06, M('soft', ''), 0); lamp(0, -.2, h - .14, 3.6, 2.2, 260, LAMPS['day'])
    if which: car(which, *at, 0, turn, paint)
SKYLINE = lambda: sky('qwantani_dusk_1_puresky.hdr', strength=.5, turn=40)

# ---- every part
def walls(c): room(c, wash=190); prop('modern_wooden_cabinet', .55, -.32, 0, 0); prop('ceramic_vase_02', .2, -.32, .62 if False else top('modern_wooden_cabinet'), 0); prop('potted_plant_04', -1.05, -.45, 0, 20); shoot((-.5, -3.9, 1.35), (-.1, 0, 1.05), 34, .35)
def top(name):
    L_ = kit.PROPS.get(name); return max(p[2] for _, _, b in L_ for p in b) - min(p[2] for _, _, b in L_ for p in b) if L_ else .6
def floor(c):
    c = {'oak': 'boards', 'walnut': 'walnutboards', 'concrete': 'polished'}.get(c, c); air(power=.12); box(-5, 5, -6, 4, -.1, 0, M(c, c), 0); box(-5, 5, 4, 4.1, 0, 3, M('plaster', ''), 0); box(-5, 5, 3.97, 4, 0, .1, M('white', ''), .004); [box(x, x + .06, 3.8, 3.99, 0, 3, M('black', ''), 0) for x in ()]
    box(-2.6, 2.6, 3.95, 3.99, .25, 2.7, mat('Window', (0, 0, 0), glow=(1, .93, .84), power=1.2), 0); [box(x - .03, x + .03, 3.9, 3.96, .2, 2.75, M('black', ''), 0) for x in (-2.6, -.87, .87, 2.6)]; lamp(0, 3.8, 1.5, 5, 2.3, 170, (1, .95, .88), (0, -1, -.35)); lamp(-3, -3, 2.6, 2, 2, 70, LAMPS['soft'], (.5, .5, -1)); prop('mid_century_lounge_chair', 1.35, 1.9, 0, -30); shoot((-1.2, -2.1, 1.0), (.25, 1.35, .15), 32, .1)
def ceiling(c):
    air(power=.2); h = 2.9; m = {'wood': lambda: mat('CeilWood', (.24, .13, .07), .5, scan='teak_veneer', size=2.2, dull=.66, tint=(.8, .72, .66)), 'white': lambda: M('white', ''), 'concrete': lambda: M('concrete', ''), 'black': lambda: M('dark', ''), 'slats': lambda: M('oak', ''), 'stars': lambda: mat('Night', (.004, .005, .012), .8)}[c](); box(-4, 4, -4, 4, h, h + .1, M('black', '') if c == 'slats' else m, 0); box(-4, 4, 4, 4.1, 0, h - .16, M('plaster', ''), 0); box(-4, -3.9, -4, 4, 0, h, M('plaster', ''), 0); lamp(0, 3.86, h - .1, 7.6, .08, 130, LAMPS['warm'], (0, -.7, 1)); lamp(-3.8, 0, h - .1, .08, 7, 90, LAMPS['warm'], (.7, 0, 1))
    if c == 'slats': [box(x, x + .045, -4, 3.9, h - .09, h, m, .003) for x in np.arange(-3.9, 4, .11)]
    if c == 'stars': r = random.Random(2); g = mat('Star', (0, 0, 0), glow=(.85, .92, 1), power=26); [disc(-3.7 + 7.4 * r.random(), -3 + 6.7 * r.random(), h - .006, 1.6e-3 + .0045 * r.random() ** 4, .004, g, 8) for _ in range(900)]
    if c == 'concrete': [box(-4, 4, y - .004, y + .004, h - .002, h + .01, M('black', ''), 0) for y in (-1.2, 0, 1.2, 2.4)]
    if c == 'wood': [box(x - .003, x + .003, -4, 4, h - .002, h + .01, M('black', ''), 0) for x in np.arange(-3.6, 4, .6)]
    if c != 'stars': [(disc(x, y, h - .5, .13, .2, mat('Brass', (.7, .45, .2), .25, 1.), 48), pipe([(x, y, h - .3), (x, y, h)], .006, M('black', '')), disc(x, y, h - .505, .11, .006, M('led', ''), 32), spot(x, y, h - .52, 60)) for x, y in ((-.5, 1.6), (.7, 1.6), (1.9, 1.6))]
    lamp(0, -3, .5, 6, 3, 110 if c != 'stars' else 20, LAMPS['soft'], (0, .4, 1)); shoot((-1.4, -2.6, 1.1), (.5, 2.4, 2.75), 26, .1 if c != 'stars' else 1.2)
def feature(c, W=3.2, H=2.8):
    room('plaster', 'limestone', w=W, wash=20 if c in ('onyx', 'aquarium', 'slats') else 170, fill=26); y = -.04
    if c == 'stone': box(-W, W, y, 0, 0, H, slabs('Rough', 1.6, .8), 0)
    elif c == 'slats': slats(-W, W, -.02, 0, H, M('walnut', ''), M('black', '')); [box(x, x + .02, -.09, -.07, 0, H, M('warm', ''), 0) for x in (-W / 2, W / 2)]; lamp(0, -.14, H - .04, 2 * W - .4, .05, 62 * W, LAMPS['warm'], (0, .1, -1))
    elif c == 'onyx':
        m = onyx(); box(-W, W, y, 0, 0, H, m, 0); [box(x - .003, x + .003, y - .003, y, 0, H, M('black', ''), 0) for x in np.arange(-W + 1.6, W - .1, 1.6)]
    elif c == 'marble': box(-W, W, y, 0, 0, H, M('calacatta', ''), 0); [box(x - .002, x + .002, y - .002, y, 0, H, M('dark', ''), 0) for x in np.arange(-W + 1.6, W - .1, 1.6)]
    elif c == 'bookshelf':
        r = random.Random(5); box(-W, W, -.04, 0, 0, H, M('walnut', ''), 0); [box(-W, W, -.34, 0, z, z + .035, M('walnut', ''), .003) for z in np.arange(0, H + .1, .4)]; [box(x - .02, x + .02, -.34, 0, 0, H, M('walnut', ''), .003) for x in np.arange(-W, W + .1, .8)]; ink = [(.35, .05, .04), (.05, .09, .16), (.62, .56, .45), (.06, .12, .08), (.03, .03, .03), (.45, .3, .15), (.7, .68, .64), (.3, .2, .12)]
        for z in np.arange(0, H - .38, .4):
            for x0 in np.arange(-W, W - .1, .8):
                x = x0 + .03; end = x0 + .77 - (r.random() < .5) * .3 * r.random(); box(x0 + .02, x0 + .78, -.03, -.02, z + .37, z + .385, M('warm', ''), 0)
                while x < end:  # sets that belong together, bands and titles on the spines, one that leans now and then
                    q, h_, t_, n = r.randrange(8), .19 + .12 * r.random(), .018 + .03 * r.random(), r.choice((1, 1, 1, 2, 4, 6)); d = .16 + .07 * r.random(); gold = mat('Gilt', (.62, .42, .16), .35, 1.) if q not in (2, 6) else mat('Ink', (.03, .03, .03), .6)
                    for _ in range(n):
                        if x + t_ > end: break
                        h = h_ + (0 if n > 2 else .01 * r.random()); z0 = z + .036; box(x, x + t_, -.06 - d, -.05, z0, z0 + h, mat(f'Book{q}', ink[q], .62, bump=.15, bumpsize=300), .003); y1 = -.06 - d; [box(x + .001, x + t_ - .001, y1 - .0006, y1 + .002, z0 + h * k, z0 + h * k + .0035, gold, 0) for k in ((.14, .82, .87) if q % 2 else (.10, .90))]
                        if t_ > .024 and r.random() < .3: box(x + t_ * .3, x + t_ * .7, y1 - .0006, y1 + .002, z0 + h * .32, z0 + h * (.40 + .05 * (q % 3)), gold, 0)
                        x += t_ + .0012
                    x += .001
                if x0 + .74 - end > .14 and r.random() < .8: prop(r.choice(('ceramic_vase_02', 'ceramic_vase_01', 'potted_plant_04')), (end + x0 + .77) / 2, -.2, z + .035, 360 * r.random(), .42)
    elif c == 'moss':
        lamp(0, -3.2, H - .1, 5, .6, 230, (1, .92, .82), (0, 1, -.35)); r = random.Random(3); nx, nz = int(131 * W), int(68 * H); lump = lambda x, z: .05 + .05 * mn.noise(Vector((x * 2.2, z * 2.2, 0))) + .055 * (1 - min(1, abs(mn.noise(Vector((x * 6, z * 6, 7))) * 2.2))) + .012 * mn.noise(Vector((x * 34, z * 34, 2))); V = [(x, -lump(x, z) * min(1, (H + .06 - z) * 2.2) - .02, z) for z in np.linspace(0, H, nz) for x in np.linspace(-W, W, nx)]; mesh('moss', V, [(j * nx + i, j * nx + i + 1, (j + 1) * nx + i + 1, (j + 1) * nx + i) for j in range(nz - 1) for i in range(nx - 1)], mat('MossBed', (.07, .14, .02), 1, bump=1., bumpsize=170, scan='sparse_grass', size=.45, dull=1.1, tint=(.42, 1.25, .30)), True)
        for _ in range(int(290 * W * H)):
            x, z = -W + .1 + (2 * W - .2) * r.random(), (H - .02) * r.random(); w = mn.noise(Vector((x * .9, z * 1.2, 5)))
            if w > .06: prop('fern_02', x, -.06, z, 360 * r.random(), .16 + .20 * r.random(), r.randrange(4), (62 + 30 * r.random(), 0))
            elif w < -.16: prop('shrub_04', x, -.07, z, 360 * r.random(), .30 + .3 * r.random(), None, (55 + 40 * r.random(), 0))
        [prop('calathea_orbifolia_01', -W + .3 + (2 * W - .6) * r.random(), -.08, .3 + 2.2 * r.random(), 0, .35 + .2 * r.random(), None, (50, 0)) for _ in range(10)]
    else:
        import aquarium; [box(*q, M('black', ''), .004) for q in ((-W, W, -.62, 0, 0, .5), (-W, W, -.62, 0, H - .6, H), (-W, -W + 1.1, -.62, 0, .5, H - .6), (W - 1.1, W, -.62, 0, .5, H - .6))]; aquarium.tank(-W + 1.1, W - 1.1, -.60, -.01, .5, H - .6, full=(W - 1.1) / (H - 1.1) / 1.235); shoot((-.5, -4.0, 1.35), (0, 0, 1.33), 30, .35, rays=90); return
    prop('modern_coffee_table_02', .7, -1.2, 0, 0)
    shoot((-.7, -4.1, 1.35), (0, 0, 1.3), 30, .25)
def counter(c):
    room('greige', 'limestone', wash=70, fill=55); m = {'concrete': lambda: M('concrete', ''), 'steel': lambda: M('steel', '')}.get(c, lambda: M(c, c))(); box(-1.2, 1.3, -1.9, -.95, .0, .9, M('smoked', ''), .003); box(-1.28, 1.38, -1.98, -.88, .88, .95, m, .006); box(1.3, 1.38, -1.98, -.88, 0, .9, m, .006); box(-3.2, 3.2, -.05, 0, .0, 1.45, m, 0); box(-3.2, 3.2, -.62, -.0, 0, .88, M('smoked', ''), .004); box(-3.2, 3.2, -.64, 0, .88, .92, m, .004); box(-3.2, 3.2, -.35, 0, 1.45, 2.3, M('smoked', ''), .004); box(-3.2, 3.2, -.3, -.28, 1.43, 1.45, M('warm', ''), 0); lamp(0, -.25, 1.42, 6, .1, 60, LAMPS['warm'])
    prop('ceramic_vase_03', -.75, -1.45, .95, 0, 1.); pipe([(.2, -1.1, .95), (.2, -1.1, 1.3), (.2, -1.14, 1.35), (.2, -1.32, 1.35), (.2, -1.35, 1.29)], .014, M('steel', '')); [(disc(x, -1.45, 1.75, .11, .16, mat('Brass', (.7, .45, .2), .25, 1.), 48), pipe([(x, -1.45, 1.9), (x, -1.45, 2.9)], .005, M('black', '')), spot(x, -1.45, 1.74, 75)) for x in (-.4, .7)]; shoot((-1.75, -3.6, 1.65), (.15, -1.1, .85), 33, .2)
def wood(c):
    m = {'white': lambda: M('white', ''), 'graphite': lambda: M('graphite', '')}.get(c, lambda: M(c, c))(); room('plaster', 'limestone', wash=60, fill=90)
    for i in range(6): x = -2.4 + i * .8; [box(x + .003, x + .797, -.62, -.6, a, b, m, .002) for a, b in ((.1, .86), (1.5, 2.7))] if i not in (0, 5) else box(x + .003, x + .797, -.62, -.6, .1, 2.7, m, .002); box(x + .74, x + .765, -.655, -.62, .55 if i not in (0, 5) else 1.1, .8 if i not in (0, 5) else 1.55, mat('Brass', (.7, .45, .2), .25, 1.), .003)
    box(-2.4, 2.4, -.6, 0, .1, 2.7, M('dark', ''), 0); box(-1.6, 1.6, -.64, -.0, .87, .92, M('calacatta', ''), .003); box(-1.6, 1.6, -.602, -.59, .92, 1.5, M('calacatta', ''), 0); box(-1.6, 1.6, -.61, -.6, 1.48, 1.5, M('warm', ''), 0); lamp(0, -.68, 1.47, 3.1, .06, 26, LAMPS['warm'], (0, .4, -1)); prop('ceramic_vase_04', .3, -.75 + .12, .92, 0); shoot((-1.3, -3.3, 1.45), (.1, -.5, 1.25), 34, .15)
def pillows(x, y, z, turn, m): [cushion(x + a - .22, x + a + .22, y - .07, y + .08, z, z + .42, m, .07) for a in (0,)]
def sofa_(c): m = {'black': 'blackleather', 'green': 'velvet'}.get(c, c); room('plaster', 'boards', wash=110, fill=75); box(-1.9, 1.9, -2.6, -.4, .001, .025, M('gray' if c in ('linen', 'cream') else 'linen', ''), .01); sofa(0, -1.45, 0, 2.7, 0, M(m, m)); prop('modern_coffee_table_02', .3, -2.35, .02, 0, .8); picture_on_wall(-.8, .8, -.02, 1.25, 2.2, M('black', ''), ((.75, .7, .62), (.35, .25, .17), (.05, .06, .08)), 3); prop('potted_plant_01', 1.85, -.75, 0, 40); shoot((-1.8, -4.3, 1.3), (.05, -1.05, .62), 36, .25)
def shell_seat(x, y, z, turn, m, back, frame):
    """A racing bucket on a stand: a shell lofted along the back's curve, deep at the hips and shoulders."""
    P = [(-.32, .30, .26, .05), (-.25, .27, .27, .11), (-.05, .22, .265, .15), (.12, .20, .26, .17), (.2, .26, .25, .17), (.24, .4, .25, .15), (.29, .6, .27, .15), (.33, .78, .28, .13), (.355, .9, .23, .08), (.37, 1.0, .15, .05), (.385, 1.12, .14, .045), (.395, 1.2, .11, .02)]; V, F = [], []; n = 13
    for k, (yy, zz, w, d) in enumerate(P):
        a = P[max(0, k - 1)]; b = P[min(len(P) - 1, k + 1)]; ty, tz = b[0] - a[0], b[1] - a[1]; l_ = math.hypot(ty, tz); ny, nz = -tz / l_, ty / l_
        for i in range(n): u = -1 + 2 * i / (n - 1); e = max(0, (abs(u) - .5) / .5) ** 1.6; V.append((w * (u * (1 - .1 * e)), yy + ny * d * e, zz + nz * d * e))
    for k in range(len(P) - 1): F += [(k * n + i, k * n + i + 1, (k + 1) * n + i + 1, (k + 1) * n + i) for i in range(n - 1)]
    T = Matrix.Translation((x, y, z)) @ Matrix.Rotation(R(turn), 4, 'Z'); O = []
    for off, q in ((0, back), (1, m)):
        o = mesh('seat', V, F, q, True); s = o.modifiers.new('s', 'SUBSURF'); s.levels = s.render_levels = 2; t_ = o.modifiers.new('t', 'SOLIDIFY'); t_.thickness = .02 if not off else .045; t_.offset = -1 if not off else 1; O.append(o)
    for s in (-1, 1): O += [pipe([(s * .2, -.28, .22), (s * .2, .2, .16), (s * .2, .26, -.112), (s * .2, -.34, -.112), (s * .2, -.28, .22)], .016, frame)]
    [setattr(o, 'matrix_world', T @ Matrix.Translation((0, 0, .12))) for o in O]
def chairs(c):
    room('greige', 'limestone', wash=100, fill=80); box(-1.7, 1.7, -2.4, -.5, .001, .02, M('linen', ''), .01)
    if c == 'lounge': [prop('mid_century_lounge_chair', x, -1.35, .02, t) for x, t in ((-.75, 25), (.75, -25))]
    elif c == 'shell': [prop('modern_arm_chair_01', x, -1.35, .02, t) for x, t in ((-.75, 25), (.75, -25))]
    elif c == 'bucket': [shell_seat(x, -1.35, .02, t, M('red', '') if x < 0 else M('blackleather', ''), M('glossblack', ''), M('steel', '')) for x, t in ((-.62, 22), (.62, -22))]
    else:
        for x, t in ((-.72, 25), (.72, -25)):
            m = M('steel', ''); O = []; f = lambda u, v: ((u * (.36 - .05 * v)), -.32 + .5 * min(v, 1) + (.14 * (v - 1) if v > 1 else 0), .42 - .05 * math.sin(min(v, 1) * 3.1) + (.52 * (v - 1) if v > 1 else 0) + .12 * abs(u) ** 2.4 * (1 if v < 1.2 else .3))
            for i in range(17): u = -1 + i / 8; O.append(pipe([f(u, v) for v in np.linspace(0, 2, 26)], .0032 if i not in (0, 16) else .007, m))
            for j in range(27): v = j / 13; O.append(pipe([f(u, v) for u in np.linspace(-1, 1, 16)], .0032 if j not in (0, 26) else .007, m))
            for s in (-1, 1): O.append(pipe([(s * .24, -.24, .39), (s * .29, -.3, .01), (s * .29, .28, .01), (s * .24, .12, .39)], .008, m))
            O.append(cushion(-.27, .27, -.27, .13, .41, .46, M('blackleather', ''), .03)); [setattr(o, 'matrix_world', Matrix.Translation((x, -1.35, .02)) @ Matrix.Rotation(R(t), 4, 'Z')) for o in O]
    prop('modern_coffee_table_01', 0, -1.95, .02, 0, .45) if c != 'bucket' else None; shoot((-.6, -4.2, 1.25), (0, -1.2, .52), 40, .3)
def persian():
    from PIL import Image, ImageDraw
    W, H = 1200, 800; i = Image.new('RGB', (W, H), (98, 18, 16)); d = ImageDraw.Draw(i); navy, cream, gold, rust = (16, 26, 52), (196, 172, 128), (168, 118, 48), (140, 44, 26); r = random.Random(1)
    def bloom(x, y, s, a, b, n=8):
        for k in range(n): t = 2 * math.pi * k / n; d.ellipse([x + math.cos(t) * s * .62 - s * .34, y + math.sin(t) * s * .62 - s * .34, x + math.cos(t) * s * .62 + s * .34, y + math.sin(t) * s * .62 + s * .34], fill=a, outline=b)
        d.ellipse([x - s * .34, y - s * .34, x + s * .34, y + s * .34], fill=b)
    for m, c in ((0, navy), (18, gold), (24, cream), (32, navy), (112, cream), (118, rust), (138, gold), (143, (98, 18, 16))): d.rectangle([m, m, W - m, H - m], fill=c)
    for x in range(72, W - 40, 88): bloom(x, 72, 24, rust, cream); bloom(x, H - 72, 24, rust, cream); bloom(x + 44, 72, 9, gold, cream, 5); bloom(x + 44, H - 72, 9, gold, cream, 5)
    for y in range(160, H - 130, 88): bloom(72, y, 24, rust, cream); bloom(W - 72, y, 24, rust, cream)
    for q in range(170, W // 2 + 1, 58):
        for y in range(170, H // 2 + 1, 58):
            s = 9 + 6 * ((q * 7 + y * 3) % 5) / 4; c = (navy, cream, gold)[(q // 58 + y // 58) % 3]
            for a, b in ((q, y), (W - q, y), (q, H - y), (W - q, H - y)): d.line([a - 28, b - 10, a, b, a + 26, b + 12], fill=(60, 50, 30), width=3); bloom(a, b, s, c, rust, 6)
    for k, c in ((1., navy), (.93, gold), (.88, navy), (.6, rust), (.55, cream), (.5, navy), (.28, gold)): a, b = 330 * k, 210 * k; P = [(W / 2 + a * math.cos(t) * (1 + .07 * math.cos(16 * t)), H / 2 + b * math.sin(t) * (1 + .07 * math.cos(16 * t))) for t in np.linspace(0, 2 * math.pi, 400)]; d.polygon(P, fill=c)
    for k in range(16): t = 2 * math.pi * k / 16; bloom(W / 2 + 245 * math.cos(t), H / 2 + 155 * math.sin(t), 21, cream, rust)
    bloom(W / 2, H / 2, 44, cream, rust); return woven(i)
def woven(i, much=1.):
    """Wool, not print: knots, bands where the dye ran out, a little faded and worn."""
    from PIL import ImageFilter
    a = np.asarray(i.filter(ImageFilter.GaussianBlur(1.6)), 'f4') / 255; g = np.random.default_rng(4); h, w, _ = a.shape; l = a.mean(-1, keepdims=True); a = l + (a - l) * (1 - .32 * much); band = np.interp(np.arange(h), np.linspace(0, h, 40), g.random(40)); a *= (.62 + .22 * band[:, None, None]) ; k = g.random((h // 4, w // 4, 1)).repeat(4, 0).repeat(4, 1); a *= .72 + .5 * k; a = a * .93 + .035 * np.array([1, .82, .6]); from PIL import Image; return Image.fromarray((np.clip(a, 0, 1) * 255).astype('u1'))
def trackrug():
    from PIL import Image, ImageDraw
    i = Image.new('RGB', (1200, 800), (26, 62, 34)); d = ImageDraw.Draw(i); P = [(200, 180), (520, 130), (700, 220), (640, 360), (760, 430), (980, 330), (1060, 470), (930, 650), (600, 640), (470, 520), (330, 560), (260, 680), (140, 590), (190, 430), (120, 300)]
    for _ in range(4): P = [q for a, b in zip(P, P[1:] + P[:1]) for q in ((a[0] * .75 + b[0] * .25, a[1] * .75 + b[1] * .25), (a[0] * .25 + b[0] * .75, a[1] * .25 + b[1] * .75))]
    for w, c in ((104, (200, 196, 186)), (92, (38, 38, 40))): [d.ellipse([x - w / 2, y - w / 2, x + w / 2, y + w / 2], fill=c) for a, b in zip(P, P[1:] + P[:1]) for x, y in [(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t) for t in np.linspace(0, 1, 6)]]
    for k in range(0, len(P), 6): a, b = P[k], P[(k + 3) % len(P)]; d.line([a, b], fill=(220, 214, 200), width=5)
    for a in range(5):
        for b in range(2): d.rectangle([330 + b * 16, 112 + a * 18, 346 + b * 16, 130 + a * 18], fill=(230, 226, 214) if (a + b) % 2 else (20, 20, 20))
    return woven(i, .35)
def stripes():
    from PIL import Image, ImageDraw
    i = Image.new('RGB', (1200, 800), (206, 200, 188)); d = ImageDraw.Draw(i); [d.polygon([(x, 0), (x + 46, 0), (x + 46 - 300, 800), (x - 300, 800)], fill=(18, 18, 19)) for x in range(0, 1600, 104)]; return woven(i, .35)
def rug(c):
    room('plaster', 'boards' if c != 'none' else 'herringbone', wash=60, fill=95); A = (-1.5, -2.75, 1.5, -.75)
    m = {'wool': lambda: mat('Wool', (.6, .55, .48), 1, scan='curly_teddy_natural', size=.55, dull=.4, tint=(1.05, 1, .93), relief=1.4), 'silk': lambda: velvet('Silk', (.3, .31, .33)), 'persian': lambda: image('Persian', persian, .95, 0, A), 'lines': lambda: image('Lines', stripes, .95, 0, A), 'track': lambda: image('TrackRug', trackrug, .95, 0, A)}.get(c)
    if m: box(A[0], A[2], A[1], A[3], .001, .05 if c == 'wool' else .022, m(), .01)
    prop('mid_century_lounge_chair', 1.35, -.75, .02, -38); prop('Ottoman_01', -1.25, -.75, .02, 15, .7); shoot((-.85, -4.2, 2.35), (.1, -1.55, .1), 35, .25)
def cloth_(x0, x1, y, z0, z1, m, folds=.13, deep=.05):
    n = int((x1 - x0) / .008); V = [(x0 + (x1 - x0) * i / n, y + deep * math.sin(i * .008 / folds * 2 * math.pi) * (.6 + .4 * math.sin(i * .05)) , z) for z in (z0, z1) for i in range(n + 1)]; mesh('cloth', V, [(i, i + 1, n + 2 + i, n + 1 + i) for i in range(n)], m, True)
def curtains(c):
    sky('qwantani_sunset_puresky.hdr', strength=.55 if c != 'dim' else .5, turn=100); box(-4, 4, -6, 0, -.1, 0, M('limestone', ''), 0); box(-4, 4, -6, .1, 2.8, 2.9, M('white', ''), 0); box(-4, -3.9, -6, 0, 0, 2.8, M('plaster', ''), 0); box(3.9, 4, -6, 0, 0, 2.8, M('plaster', ''), 0); box(-4, 4, -6.1, -6, 0, 2.8, M('plaster', ''), 0); box(-900, 900, .5, 1800, -14, -13.9, water('Sea', (.02, .05, .07), .5, 3.), 0); box(-6, 6, 0, 2.2, -.1, -.02, M('limestone', ''), 0); balustrade([(-6, 2.1), (6, 2.1)], 0, glass(), M('steel', ''))
    windows((-3.9, 0), (3.9, 0), 0, 2.8, 4, M('black', ''), glass() if c != 'dim' else glass('Dim', (.16, .19, .24)), .05, .09)
    if c in ('sheer', 'linen'):
        m, t, b, L, N = nodes('Cur' + c); o = t.nodes['Material Output']; q = N('BsdfTranslucent'); q.inputs[0].default_value = (.9, .87, .8, 1) if c == 'sheer' else (.62, .54, .43, 1); d = N('BsdfDiffuse'); d.inputs[0].default_value = q.inputs[0].default_value; x = N('MixShader'); x.inputs[0].default_value = .5; L(q.outputs[0], x.inputs[1]); L(d.outputs[0], x.inputs[2]); y = N('MixShader'); y.inputs[0].default_value = 0.72 if c == 'sheer' else 1; p = N('BsdfTransparent'); L(p.outputs[0], y.inputs[1]); L(x.outputs[0], y.inputs[2]); L(y.outputs[0], o.inputs[0]); cloth_(-3.8, 3.8 if c == 'sheer' else -1.3, -.2, .01, 2.78, m); cloth_(1.7, 3.8, -.2, .01, 2.78, m) if c == 'linen' else None
    if c == 'blinds': [box(-3.8, 3.8, -.16, -.11, z, z + .006, M('oak', ''), .001).rotation_euler.__setitem__(0, 0) for z in np.arange(.06, 2.76, .055)]; [box(x - .012, x + .012, -.165, -.162, 0, 2.78, M('white', ''), 0) for x in (-2.8, -.9, .9, 2.8)]
    prop('modern_arm_chair_01', 1.1, -1.4, 0, -20); lamp(0, -4.8, 2.7, 5, 1, 60, LAMPS['soft'], (0, .5, -1)); shoot((-1.3, -4.6, 1.45), (.2, 0, 1.2), 28, .55 if c != 'dim' else .6)
def framed(x0, x1, z0, z1, m): box(x0 - .03, x1 + .03, -.05, 0, z0 - .03, z1 + .03, M('black', ''), .003); box(x0, x1, -.056, -.045, z0, z1, m, 0)
def photo(name, src, A, gray=False, blue=False, crop=None):
    from PIL import Image, ImageOps, ImageFilter
    def make():
        i = Image.open(src).convert('RGBA'); g = Image.new('RGBA', i.size, (14, 40, 92, 255) if blue else (20, 20, 22, 255)); g.alpha_composite(i); i = g.convert('RGB')
        if blue: e = ImageOps.grayscale(i.filter(ImageFilter.GaussianBlur(1))).filter(ImageFilter.FIND_EDGES).point(lambda v: min(255, v * 5)); i = Image.composite(Image.new('RGB', i.size, (225, 236, 255)), Image.new('RGB', i.size, (14, 44, 98)), e)
        a = (A[2] - A[0]) / (A[3] - A[1]); w, h = i.size; i = ImageOps.pad(i, (900, int(900 / a)), color=(14, 44, 98)) if blue else ImageOps.fit(i, (900, int(900 / a))); return ImageOps.autocontrast(ImageOps.grayscale(i), 1).convert('RGB') if gray else i
    return image(name, make, .5, 0, (*A, 1))
def neon(text, x, z, size, color, y=-.06, power=7):
    c = bpy.data.curves.new('n', 'FONT'); c.body = text; c.size = size; c.align_x = 'CENTER'; c.fill_mode = 'NONE'; c.bevel_depth = size * .028
    if FONT: c.font = bpy.data.fonts.load(FONT, check_existing=True)
    c.materials.append(mat('Neon' + text, (0, 0, 0), glow=color, power=power)); o = bpy.data.objects.new('n', c); bpy.context.scene.collection.objects.link(o); o.location = (x, y, z); o.rotation_euler = (R(90), 0, 0); lamp(x, -.35, z + size * .3, 1.6, .4, 26, color, (0, 1, 0)); lamp(x, -.35, z + size * .3, 1.6, .4, 16, color, (0, -1, -.4)); return o
def lit(text, x, z, size, y=-.12, m=None):
    c = bpy.data.curves.new('n', 'FONT'); c.body = text; c.size = size; c.align_x = 'CENTER'; c.extrude = .02; c.bevel_depth = .003
    if FONT: c.font = bpy.data.fonts.load(FONT, check_existing=True)
    c.materials.append(m or M('steel', '')); o = bpy.data.objects.new('n', c); bpy.context.scene.collection.objects.link(o); o.location = (x, y, z); o.rotation_euler = (R(90), 0, 0); return o
PIC = ROOT + '/tools/unreal/pictures/'; OWN = [PIC + f'T_Scene_{n}.png' for n in ('Canyon', 'Dusk', 'Highway')]
def art(c):
    room('plaster' if c != 'neon' else 'graphite', 'boards', wash=170 if c != 'neon' else 14, fill=50 if c != 'neon' else 12)
    if c == 'abstract': picture_on_wall(-1.75, -.1, -.02, .95, 2.25, M('black', ''), ((.75, .7, .62), (.55, .3, .12), (.08, .1, .14)), 3); picture_on_wall(.25, 1.65, -.02, .95, 2.25, M('black', ''), ((.8, .76, .7), (.2, .3, .33), (.03, .04, .05)), 9)
    A = [(-2.05, 1.1, -.85, 2.1), (-.6, 1.1, .6, 2.1), (.85, 1.1, 2.05, 2.1)]
    if c in ('photos', 'black'): [framed(a[0], a[2], a[1], a[3], photo(f'Ph{c}{i}', OWN[i], a, c == 'black')) for i, a in enumerate(A)]
    if c == 'cars': [framed(a[0], a[2], a[1], a[3], photo(f'Ca{i}', PIC + f'T_Card_{n}.png', a, blue=True)) for i, (a, n) in enumerate(zip(A, ('sp3', 'gt2rs', 'svj')))]
    if c == 'neon': neon('OPEN LATE', -.75, 1.55, .46, (1, .08, .2)); pipe([(1.05 + .42 * math.cos(t), -.06, 1.65 + .42 * math.sin(t)) for t in np.linspace(0, 6.283, 48)[:-1]], .013, mat('NeonB', (0, 0, 0), glow=(.05, .5, 1), power=7), loop=True); [pipe([(1.05 + .08 * math.cos(t), -.06, 1.65 + .08 * math.sin(t)), (1.05 + .40 * math.cos(t), -.06, 1.65 + .40 * math.sin(t))], .011, mat('NeonB')) for t in np.linspace(0, 6.283, 6)[:-1] + .3]; lamp(1.05, -.4, 1.65, .8, .8, 30, (.1, .5, 1), (0, 1, 0))
    prop('modern_wooden_cabinet', 0, -.35, 0, 0); prop('ceramic_vase_01', -.5, -.35, top('modern_wooden_cabinet'), 0); shoot((-.35, -3.9, 1.4), (0, 0, 1.25), 32, .3 if c != 'neon' else .9)
def flames(x0, x1, y, z, h, seed=1, n=None):
    """Three sheets of flame one behind the other: tongues that thin out upwards, from almost white over orange to nothing."""
    for k in range(3):
        m, t, b, L, N = nodes(f'Flames{seed}{k}{h}{x0}'); o = t.nodes['Material Output']; g = N('NewGeometry'); p = N('SeparateXYZ'); L(g.outputs['Position'], p.inputs[0])
        def F(op, *a):
            q = N('Math'); q.operation = op
            for i, v in enumerate(a):
                if isinstance(v, (int, float)): q.inputs[i].default_value = v
                else: L(v, q.inputs[i])
            return q.outputs[0]
        up = F('DIVIDE', F('SUBTRACT', p.outputs[2], z), h); c = N('CombineXYZ'); L(F('MULTIPLY', p.outputs[0], 1 / h * 2.1), c.inputs[0]); L(F('MULTIPLY', up, .95), c.inputs[2]); c.inputs[1].default_value = seed * 3.1 + k * 7.7; w = N('TexNoise'); w.inputs['Scale'].default_value = 1.9; w.inputs['Detail'].default_value = 3; w.inputs['Distortion'].default_value = 1.1; L(c.outputs[0], w.inputs['Vector']); side = F('MINIMUM', F('DIVIDE', F('SUBTRACT', p.outputs[0], x0), .5 * h), F('DIVIDE', F('SUBTRACT', x1, p.outputs[0]), .5 * h)); hot = F('SUBTRACT', F('MULTIPLY', F('SUBTRACT', w.outputs[0], .30), 3.4), F('ADD', F('MULTIPLY', up, 1.25), F('MULTIPLY', F('MAXIMUM', F('SUBTRACT', 1, side), 0), .8)))
        r = N('ValToRGB'); e = r.color_ramp.elements; e[0].position = 0; e[0].color = (.0, 0, 0, 1); e[1].position = 1; e[1].color = (1, .62, .24, 1); [setattr(e.new(q), 'color', v) for q, v in ((.12, (.55, .07, .005, 1)), (.45, (1, .26, .03, 1)))]; L(hot, r.inputs[0]); em = N('Emission'); L(r.outputs[0], em.inputs[0]); em.inputs[1].default_value = 5.5; tr = N('BsdfTransparent'); x = N('MixShader'); mr = N('MapRange'); mr.inputs['From Max'].default_value = .3; mr.inputs['To Max'].default_value = .85; mr.interpolation_type = 'SMOOTHSTEP'; L(hot, mr.inputs[0]); L(mr.outputs[0], x.inputs[0]); L(tr.outputs[0], x.inputs[1]); L(em.outputs[0], x.inputs[2]); L(x.outputs[0], o.inputs[0]); mesh('flames', [(x0, y + k * .035, z), (x1, y + k * .035, z), (x1, y + k * .035, z + h * 1.5), (x0, y + k * .035, z + h * 1.5)], [(0, 1, 2, 3)], m)
def fire(c):
    room('concrete' if c != 'stone' else 'plaster', 'limestone', wash=70 if c != 'none' else 170, fill=26 if c != 'none' else 60); bk = M('black', '')
    if c == 'long': box(-1.9, 1.9, -.32, 0, 0, 2.8, slabs('Stone'), 0); box(-1.5, 1.5, -.33, -.31, .5, 1.0, mat('Soot', (.004, .004, .004), .9), 0); box(-1.52, 1.52, -.34, -.32, .46, .5, bk, .003); flames(-1.35, 1.35, -.36, .52, .3); lamp(0, -.42, .7, 2.8, .3, 34, (1, .42, .12), (0, -1, -.3))
    elif c == 'hanging':
        n, k = 64, 18; V = []; P = [(.02, 2.85), (.07, 2.84), (.07, 1.65), (.12, 1.55), (.42, 1.25), (.55, 1.0), (.55, .82), (.42, .62), (.2, .54), (.02, .53)]
        for a, z in P: V += [(a * math.cos(t), a * math.sin(t) - 1.1, z) for t in np.linspace(0, 2 * math.pi, n, endpoint=False)]
        F = [(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j) for i in range(len(P) - 1) for j in range(n) if not (3 < i < 6 and 40 < j < 56)]; o = mesh('stove', V, F, bk, True); o.modifiers.new('s', 'SOLIDIFY').thickness = -.012; flames(-.22, .22, -1.25, .68, .36, 2, 16); [pipe([(-.24, -1.2 + a, .66), (.24, -1.05 + a, .7)], .035, mat('Log', (.06, .035, .02), .9)) for a in (0, .1)]; lamp(0, -1.3, .8, .4, .3, 16, (1, .42, .12), (0, -1, -.2)); lamp(0, -1.1, .72, .3, .3, 12, (1, .42, .12), (0, 1, .3)); disc(0, -1.1, 0, .75, .02, M('blackmarble', ''))
    elif c == 'stone': m = slabs('Rough', 1.1, .45); [box(*q, m, 0) for q in ((-1.5, -.65, -.5, 0, 0, 2.8), (.65, 1.5, -.5, 0, 0, 2.8), (-.65, .65, -.5, 0, .95, 2.8))]; box(-.65, .65, -.08, 0, 0, .95, mat('Soot', (.004, .004, .004), .9), 0); box(-1.7, 1.7, -.75, 0, 0, .12, M('concrete', ''), .01); box(-1.65, 1.65, -.62, 0, 1.12, 1.24, M('walnut', ''), .01); flames(-.32, .32, -.26, .24, .48, 3, 22); [pipe([(-.38, -.32 + a, .19 + b), (.38, -.2 + a, .21 + b)], .055, mat('Log', (.06, .035, .02), .9)) for a, b in ((0, 0), (.12, 0), (.05, .08))]; lamp(0, -.4, .45, .8, .4, 30, (1, .42, .12), (0, -1, -.2))
    else: prop('modern_wooden_cabinet', 0, -.35, 0, 0)
    prop('modern_arm_chair_01', 1.45, -1.75, 0, -50) if c != 'none' else None; shoot((-.9, -3.9, 1.25), (0, -.3, .95 if c != 'none' else 1.15), 33, .35)
def palm(x, y, z, high=2.2, n=15, l=1.3, r_=.06, seed=1, leaf=(.035, .10, .025)):
    r = random.Random(seed); g = mat('Frond', leaf, .5, bump=.1, bumpsize=20); tk = mat('Trunk', (.2, .14, .09), .95, scan='rock_face_04', size=.7, dull=.6, tint=(.8, .65, .5)); b = .12 * high; T = lambda t: (x + b * t * t, y, z + high * t); pipe([T(t) for t in np.linspace(0, 1, 9)], r_, tk); [disc(*T(t)[:2], T(t)[2], r_ * 1.14, .02, tk, 20) for t in np.linspace(.05, 1, max(4, int(high / .11)))]; V, F = [], []; tx, ty, tz = T(1)
    for k in range(n):
        a = k * 2.399 + r.random() * .3; up = 1.15 - 1.35 * k / n; P = []; px, pz, e = 0, 0, up
        for i in range(53): P.append((px, pz)); px += l / 52 * math.cos(e); pz += l / 52 * math.sin(e); e -= .031 + .01 * r.random()
        ca, sa = math.cos(a), math.sin(a)
        for i in range(4, 53):
            q = i / 52; wl = l * .30 * math.sin(math.pi * min(1, .12 + q * .93)) + .02; (ax, az), (bx, bz) = P[i - 1], P[i]
            for s in (-1, 1):
                j = len(V); fwd = .55 * wl; dr = .22 * wl; V += [(tx + ca * o_ - sa * w_, ty + sa * o_ + ca * w_, tz + z_) for o_, w_, z_ in ((ax, 0, az), (ax * .5 + bx * .5, 0, az * .5 + bz * .5), (ax * .4 + bx * .6 + fwd * .5, s * wl * .5, bz + dr * .15), (bx + fwd, s * wl, bz - dr), (ax + fwd * .5, s * wl * .48, az + dr * .1))]; F.append((j, j + 1, j + 2, j + 3, j + 4))
    mesh('fronds', V, F, g)
def pot(x, y, r=.24, h=.42): disc(x, y, 0, r, h, M('graphite', '')); disc(x, y, h - .02, r * .92, .025, mat('Soil_', (.03, .02, .015), 1, bump=1, bumpsize=60))
def plants(c):
    room('plaster', 'boards', wash=130, fill=95)
    if c == 'few': prop('potted_plant_01', .9, -.6, 0, 30); prop('modern_wooden_cabinet', -.5, -.32, 0, 0); prop('potted_plant_04', -.7, -.32, top('modern_wooden_cabinet'), 0)
    if c == 'many': [(pot(x, y, .2, .32) if not n.startswith('potted') else None, prop(n, x, y, 0 if n.startswith('potted') else .30, t, s)) for n, x, y, t, s in (('fern_02', -1.5, -.6, 0, 1.1), ('potted_plant_01', -.7, -.55, 60, 1.05), ('calathea_orbifolia_01', .1, -.75, 0, 1.1), ('potted_plant_02', .8, -.5, 90, 1.1), ('anthurium_botany_01', .55, -1.35, 0, 1.), ('calathea_orbifolia_01', 1.6, -.55, 130, 1.2), ('potted_plant_01', -1.35, -1.4, 200, .8))]
    if c == 'olive': [(pot(x, -.8, .27, .45), prop('island_tree_02', x, -.8, .43, t, s)) for x, t, s in ((-.85, 0, .30), (.95, 120, .34))]
    if c == 'palms': [(pot(x, y, .25, .4), palm(x, y, .38, h, 13, .95, .045, s)) for x, y, h, s in ((-.9, -.8, 1.1, 2), (.85, -.7, 1.45, 5))]
    prop('mid_century_lounge_chair', .15 if c != 'many' else 1.3, -1.75, 0, 20) if c != 'many' else None; shoot((-.5, -4.3, 1.35), (0, -.4, 1.05), 34, .3)

# outside
import garden as G, aquarium as aquarium_
def ground(m, z=0): box(-30, 30, -30, 30, z - .1, z, m, 0)
SOIL = lambda: mat('Bed', (.05, .035, .025), 1, scan='leafy_grass', size=1.2, dull=.35, tint=(.45, .36, .28), relief=1.)
UNDER = lambda: mat('UnderTurf', (.045, .09, .015), 1)
def slab(q, m=None): box(*q, m or M('limestone', ''), .012)
def bed(x0, x1, y0, y1, r, n, kinds=('fern_02', 'calathea_orbifolia_01', 'shrub_03'), z=0):
    """A border: earth, and plants close together, the tall ones behind."""
    box(x0, x1, y0, y1, z - .05, z + .03, SOIL(), 0)
    for i in range(n): x, y = x0 + (x1 - x0) * r.random(), y0 + (y1 - y0) * r.random(); k = r.choice(kinds); f = (y - y0) / (y1 - y0); prop(k, x, y, z + .02, 360 * r.random(), {'fern_02': .55, 'calathea_orbifolia_01': .8, 'shrub_03': .8, 'shrub_01': .8, 'shrub_04': 1.2}.get(k, .8) * (.65 + .5 * r.random() + .35 * f), r.randrange(4) if k == 'fern_02' else None)
def front(c):
    sky('belfast_sunset_puresky.hdr', strength=.42, turn=-62); r = random.Random(4); m = {'stone': lambda: slabs('Stone'), 'white': lambda: M('plaster', ''), 'dark': lambda: M('graphite', ''), 'wood': lambda: M('cedar', ''), 'concrete': lambda: M('concrete', '')}[c](); bk = M('black', ''); ground(UNDER(), -.02)
    box(-6, -2.4, 0, 6, 0, 6.2, m, 0); box(2.6, 9, -.6, 6, 3.2, 6.2, m, 0); box(-2.4, 9, .3, 6, 2.95, 3.2, m, 0); box(-7, 10, -1.4, 6, 6.2, 6.5, m if c != 'wood' else M('white', ''), .01); windows((-2.4, .4), (9, .4), 0, 2.95, 6, bk, glass(), .06, .1); windows((-2.4, .4), (2.6, .4), 3.2, 6.2, 3, bk, glass(), .06, .1); box(3.2, 8.6, -.605, -.5, 3.6, 5.9, mat('NightGlass', (.01, .012, .016), .03, coat=1.), 0); windows((3.2, -.62), (8.6, -.62), 3.6, 5.9, 3, bk, glass(), .06, .06)
    if c == 'wood': [box(x - .004, x + .004, -.01, .02, 0, 6.2, bk, 0) for x in np.arange(-6, -2.4, .14)]; [box(x - .004, x + .004, -.61, -.58, a, b, bk, 0) for x in np.arange(2.6, 9, .14) for a, b in ((3.2, 3.6), (5.9, 6.2))]
    if c == 'dark': [box(x - .006, x + .006, -.012, .02, 0, 6.2, bk, 0) for x in np.arange(-6, -2.4, .6)]
    # the rooms behind the glass: lived in
    [box(-2.3, 9, 5.4, 5.5, z, z + 2.9, M('walnut', '') if not z else M('plaster', ''), 0) for z in (0, 3.2)]; [box(-2.4, 9, .5, 5.5, z, z + .04, M('boards', ''), 0) for z in (0, 3.2)]; [lamp(3, 3, z, 10, 4, 260, LAMPS['warm']) for z in (2.85, 6.1)]; sofa(1.2, 2.6, .04, 3., 0, M('linen', '')); prop('modern_coffee_table_02', 1.2, 1.5, .04, 0, .9); framed_ = lambda x0, x1, z0, z1: picture_on_wall(x0, x1, 5.36, z0, z1, bk, ((.5, .3, .15), (.7, .6, .5), (.12, .16, .2)), x0); framed_(.2, 2.4, 1.2, 2.4); framed_(-1.6, .4, 4.3, 5.6); prop('dining_table', 6, 2.6, .04, 0); [prop('modern_ceiling_lamp_01', x, 2.6, 2.95 - 1.1, 0, 1.) for x in (5.4, 6.6)] if False else None; prop('pachira_aquatica_01', -1.7, 1.7, .04, 0, .9); prop('mid_century_lounge_chair', 1.6, 2., 3.24, 200); prop('potted_plant_01', -1.6, 1.4, 3.24, 0, 1.2); [disc(x, 2.6, 2.1, .16, .02, M('soft', ''), 24) for x in (5.2, 6., 6.8)]
    # path of large slabs, lawn, borders with box balls and agaves, lamps low in the green
    P = M('limestone', ''); holes = [(1.9, 4.5, -14, -.2), (-7, 9.6, -1.75, .5)]; [slab((2.0, 4.4, -13.6 + i * 1.25, -12.45 + i * 1.25, -.05, .035), P) for i in range(10)]; box(-2.4, 9.6, -1.0, .4, -.05, .03, P, .01); G.turf(-9, 12, -10.6, -1.3, 5200, .05, holes, -10.6); bed(-6.4, -2.5, -1.7, -.05, r, 46); [G.ball(x, y, q) for x, y, q in ((-6.3, -1.9, .42), (-4.9, -1.75, .34), (-2.6, -1.8, .48), (5.2, -1.75, .36), (6.2, -1.7, .5), (7.7, -1.8, .4))]; [G.agave(x, y, .55, x) for x, y in ((-5.6, -1.8), (-3.7, -1.9), (5.7, -2.1), (7., -2.0))]
    [spot(x, -.75, .1, 60, (0, .35, 1), 70) for x in (-5.2, -3.4)]; [(box(x - .03, x + .03, y - .03, y + .03, 0, .42, bk, .004), lamp(x, y - .05, .4, .1, .1, 5, LAMPS['warm'], (0, -.3, -1))) for x in (1.7, 4.7) for y in (-9.6, -7.1, -4.6, -2.2)]; prop('island_tree_01', -7.6, -2.6, 0, 0, 1.15); prop('island_tree_02', 7.6, -4.4, 0, 60, .85); spot(7.2, -5.0, .1, 60, (.1, .2, 1), 80); [prop('island_tree_0%d' % (1 + i % 3), x, y, 0, 70 * i, q) for i, (x, y, q) in enumerate(((-12, 7, 2.2), (-9, 12, 2.4), (13, 9, 2.4), (17, 5, 2.), (-17, 9, 2.4)))]; shoot((-3.4, -12.2, 1.55), (1.3, 0, 2.6), 27, .75, rays=48)
def garden(c):
    r = random.Random(6); wall = {'japan': 'cedar', 'desert': 'greige'}.get(c, 'plaster'); sky('belfast_sunset_puresky.hdr', strength=.75, turn=-62); ground(SOIL() if c != 'japan' else M('gravel', ''), -.03); box(-9, 9, 5, 5.2, 0, 2.3, M(wall, ''), 0); box(-9, 9, 4.96, 5.24, 2.3, 2.36, M('limestone' if c != 'japan' else 'black', ''), .006); [spot(x, 4.55, .1, 60, (0, .2, 1), 80) for x in np.arange(-6, 7, 2)]
    [prop('island_tree_0%d' % (1 + i % 3), x, y, 0, 70 * i, q) for i, (x, y, q) in enumerate(((-7, 9, 2.1), (-1.5, 11, 2.2), (5., 9.5, 2.3), (10, 10, 2.2), (-12, 10, 2.3)))]; path = [(-.85 + .08 * math.sin(i), .75 + .08 * math.sin(i), -6 + i * 1.02, -5.08 + i * 1.02) for i in range(10)]; low = lambda x, y: (box(x - .03, x + .03, y - .03, y + .03, 0, .33, M('black', ''), .004), box(x - .026, x + .026, y - .026, y + .026, .33, .365, mat('PathGlow', (.8, .7, .55), .5, glow=(1, .78, .5), power=9), 0), box(x - .034, x + .034, y - .034, y + .034, .365, .385, M('black', ''), .003), [lamp(x + q, y, .345, .08, .08, 9, LAMPS['warm'], (q, 0, -.06)) for q in (-.05, .05)])
    if c in ('olive', 'palms', 'lawn'): [slab((*q, -.05, .045)) for q in path]; [low(x, y) for x in (-1.15, 1.05) for y in (-3.2, -.6, 2.)]
    if c == 'olive':
        G.pebbles(-7, 7, -5.4, 4.2, 150000, .013, G.PEB(), [(a, b, d - .0, e) for a, b, d, e in path]); [(prop('island_tree_0%d' % (1 + i % 2), x, y, 0, 70 * i, s), spot(x + .3, y - .8, .08, 45, (-.1, .4, 1), 70)) for i, (x, y, s) in enumerate(((-2.9, 1.3, .8), (3.0, .5, .95), (-4.6, 3.6, .85), (4.8, 3.2, .85)))]; bed(-6.5, 6.5, 4.15, 4.95, r, 60, ('shrub_03', 'shrub_01', 'fern_02')); [G.ball(x, y, q) for x, y, q in ((-2.1, .3, .34), (-1.75, 1.1, .24), (2.1, -.6, .36), (1.8, .4, .26), (-3.6, -.9, .42), (3.9, -1.5, .40), (2.2, 3.4, .5), (-2.2, 3.5, .45))]; [G.agave(x, y, s, x) for x, y, s in ((-2.7, -1.3, .5), (2.9, -2., .52), (3.4, 1.9, .6), (-3.5, 2.4, .6))]
    if c == 'lawn':
        box(-9, 9, -6, 5, -.04, -.005, UNDER(), 0); G.turf(-6.5, 6.5, -5.2, 4.2, 6500, .05, [(a, b, d, e) for a, b, d, e in path] + [(-6, -1.6, 3.2, 5), (1.5, 6, 3.2, 5)], -5.2); [G.hedge(*q) for q in ((-6, -1.55, 3.7, 4.6, 1.5), (1.45, 6, 3.7, 4.6, 1.5), (-6, -1.9, 2.9, 3.45, .75), (1.8, 6, 2.9, 3.45, .75))]; [(box(x - .32, x + .32, y - .32, y + .32, 0, .6, M('limestone', ''), .01), G.ball(x, y, .46, .95)) for x, y in ((-1.75, .9), (1.65, .9), (-1.75, -2.3), (1.65, -2.3))]; [prop('island_tree_01', x, 1.4, 0, t, .95) for x, t in ((-4.7, 40), (4.8, 190))]
    if c == 'desert':
        G.land(-9, 9, -6.5, 5, lambda x, y: .02 + .05 * np.sin(x * .9 + 1) * np.cos(y * .7) + .015 * np.sin(x * 5 + y * 3), mat('DesertSand', (.45, .33, .22), .95, scan='dense_sand', size=1.4, dull=.85, tint=(.80, .62, .46), relief=.7)); G.pebbles(-7, 7, -5.4, 4.8, 26000, .02, G.PEB()); [prop(n, x, y, z, t, s, p) for n, x, y, z, t, s, p in (('rock_moss_set_02', -1.3, .5, -.12, 0, .55, 4), ('rock_moss_set_02', 2.6, 1.2, -.15, 90, .6, 6), ('rock_moss_set_02', -3.7, 1.6, -.1, 200, .5, 2), ('rock_moss_set_02', .9, 2.6, -.1, 30, .5, 0), ('rock_moss_set_02', 1.5, -1.6, -.05, 130, .28, 3))]; prop('quiver_tree_02', 3.7, 3., 0, 40, 1.); prop('quiver_tree_01', -4.4, 3.4, 0, 0, .9)
        [G.cactus(x, y, q, q * 1.75, 24) for x, y, q in ((-.55, -.3, .30), (-.05, -.75, .21), (-.95, -1.05, .24), (2., -.35, .32), (2.65, -.8, .22), (-2.9, .2, .27), (.35, 1.4, .3))]; [G.cactus(x, y, q, h, 13) for x, y, q, h in ((-2.3, 2.7, .16, 2.5), (-1.95, 2.9, .13, 1.7), (-2.65, 3., .14, 2.0), (1.9, 3.3, .16, 2.8), (2.3, 3.5, .13, 1.9), (1.5, 3.55, .12, 1.4))]; [G.agave(x, y, s, x * 3) for x, y, s in ((-1.9, -1.4, .62), (1., -.1, .66), (3.7, .1, .75), (-3.9, -.6, .7), (.45, -2.3, .42), (3., -2., .5), (-.3, 3.4, .8))]
    if c == 'palms':
        box(-9, 9, -6, 5, -.04, -.005, UNDER(), 0); G.turf(-6.5, 6.5, -5.2, 3.4, 6500, .05, list(path), -5.2); [(palm(x, y, 0, h, 24, 2.1, .13, i), spot(x + .3, y - .7, .08, 70, (-.1, .3, 1), 70)) for i, (x, y, h) in enumerate(((-2.9, 2.6, 3.6), (2.7, 3., 4.4), (5., 1.2, 3.4), (-5.2, .8, 3.9)))]; bed(-6.5, -1.3, 3.1, 4.95, r, 70, ('calathea_orbifolia_01', 'fern_02', 'shrub_03')); bed(1.2, 6.5, 3.1, 4.95, r, 70, ('calathea_orbifolia_01', 'fern_02', 'shrub_03')); [prop('anthurium_botany_01', x, y, .02, x * 40, 1.3) for x, y in ((-1.9, 2.9), (1.9, 2.8), (-3.8, 2.9), (3.7, 2.7))]; [G.agave(x, y, s, x) for x, y, s in ((-1.75, 1.6, .5), (1.7, 1.5, .5), (-2.5, -1.4, .55), (2.6, -1.2, .6))]
    if c == 'japan':
        S = ((-2.1, .7, 1.05), (.75, -1.35, .55)); isle = lambda x, y: np.minimum(np.hypot((x - S[0][0]) / 1.25, y - S[0][1]) - S[0][2], np.hypot((x - S[1][0]) / 1.2, y - S[1][1]) - S[1][2]); moss = lambda x, y: np.clip(1 - np.hypot((x - 3.7) / 2.5, (y - 2.7) / 2.3) ** 2, 0, 1) + np.clip(1 - np.hypot((x + 5.) / 2.4, (y - 3.8) / 1.7) ** 2, 0, 1)
        def rake(x, y): d = isle(x, y); near = np.clip((1.35 - d) / .18, 0, 1); near = near * near * (3 - 2 * near); return .016 * (np.cos(d * 2 * np.pi / .15) * near + np.cos(y * 2 * np.pi / .15) * (1 - near))
        G.land(-7, 7, -5.6, 4.9, rake, mat('Raked', (.50, .47, .42), .9, scan='gravel_floor', size=.8, dull=.25, tint=(1.25, 1.2, 1.1), relief=.5), (1500, 1400)); mossy = green_ = G.green('MossTip', (.03, .07, .006), (.13, .20, .02), .9, .2); hill = lambda x, y: .34 * moss(x, y) ** .8 - .03; G.land(-7, 7, -1, 5, lambda x, y: np.where(moss(x, y) > 0, hill(x, y), -.2), mat('MossGround', (.045, .08, .012), 1), (500, 260)); n = 260000; x, y = -7 + 14 * G.g_.random(n), -1 + 6 * G.g_.random(n); k = moss(x, y) > .01; x, y = x[k], y[k]; G.blades(x, y, hill(x, y) - .004, .016 + .014 * G.g_.random(len(x)), np.full(len(x), .0035), mossy, .6, 2)
        [prop('rock_moss_set_01', x, y, z, t, s, p) for x, y, z, t, s, p in ((-2.5, .8, -.10, 20, .52, 3), (-1.5, .5, -.08, 130, .33, 0), (-2.1, .1, -.04, 250, .20, 4), (.75, -1.35, -.05, 60, .30, 1), (3.2, 1.2, .05, 200, .30, 2), (4.9, 1.5, .02, 80, .36, 5))]; G.tree(3.5, 2.7, 1.25, G.green('Maple', (.20, .012, .006), (.62, .075, .02), .5, .5), seed=5, z=.28); G.bamboo(-6.6, -3.1, 4.0, 4.85, 46, 3.4); [G.ball(x, y, q, z) for x, y, q, z in ((2.2, 2.2, .36, .42), (4.7, 2.9, .5, .5), (1.8, 3.4, .45, .4), (-4., 3.2, .42, .5))]; [slab((x - .3, x + .3, y - .24, y + .24, -.05, .06), M('concrete', '')) for x, y in ((1.9, -3.6), (2.3, -2.8), (2.2, -1.9), (2.7, -1.1), (2.6, -.2))]; spot(3.2, 1.6, .4, 40, (.05, .35, 1), 80)
        st = M('concrete', ''); X, Y, Z = 1.25, 1.9, .02; [box(X - a, X + a, Y - a, Y + a, Z + b, Z + d, st, .015) for a, b, d in ((.2, 0, .1), (.1, .1, .62), (.24, .62, .7), (.05, 1.2, 1.32))]; [box(X + i * .14 - .035, X + i * .14 + .035, Y + j * .14 - .035, Y + j * .14 + .035, Z + .7, Z + .98, st, .005) for i in (-1, 1) for j in (-1, 1)]; box(X - .11, X + .11, Y - .11, Y + .11, Z + .72, Z + .96, M('warm', ''), .01); mesh('roof', [(X - .36, Y - .36, Z + .98), (X + .36, Y - .36, Z + .98), (X + .36, Y + .36, Z + .98), (X - .36, Y + .36, Z + .98), (X, Y, Z + 1.24)], [(3, 2, 1, 0), (0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)], st); lamp(X, Y - .4, .8, .3, .3, 14, LAMPS['warm'], (0, -1, -.3))
    shoot((-.6, -6.2, 1.65), (.1, 1.6, 1.0 if c != 'palms' else 1.75), 28, .75, rays=48)
def pool(c):
    sky('qwantani_dusk_2_puresky.hdr', strength=.22, turn=60); r = random.Random(2); dark = c == 'dark'; deck = M('limestone', '') if not dark else mat('Slate', (.05, .052, .056), .5, scan='granite_tile', size=2.4, dull=.2, tint=(.5, .52, .56)); tile = G.mosaic('Tiles' + c, *(((.03, .035, .04), (.09, .10, .11)) if dark else ((.50, .68, .68), (.72, .84, .82)))); A = (-2.2, 2.2, -2.6, 4.2); ground(UNDER(), -1.7)
    [box(*q, -.3, .0, deck, 0) for q in ((-12, A[0] - .02, -8, 12), (A[1] + .02, 12, -8, 12), (A[0] - .02, A[1] + .02, -8, A[2] - .02), (A[0] - .02, A[1] + .02, A[3] + .02, 12))]; edge = M('travertine', '') if not dark else mat('Edge', (.03, .03, .033), .35); [box(*q, -.05, .035, edge, .012) for q in ((A[0] - .4, A[0] + .03, A[2] - .4, A[3] + .4), (A[1] - .03, A[1] + .4, A[2] - .4, A[3] + .4), (A[0] + .03, A[1] - .03, A[2] - .4, A[2] + .03), (A[0] + .03, A[1] - .03, A[3] - .03, A[3] + .4))]
    box(A[0], A[1], A[2], A[3], -1.6, -1.5, tile, 0); [box(*q, -1.6, -.04, tile, 0) for q in ((A[0] - .015, A[0], A[2], A[3]), (A[1], A[1] + .015, A[2], A[3]), (A[0], A[1], A[2] - .015, A[2]), (A[0], A[1], A[3], A[3] + .015))]; [box(A[0], A[1], A[3] - .4 * i, A[3], -1.5, -.4 - .36 * (i - 1), tile, 0) for i in (1, 2, 3)]
    tint = {'clear': (.70, .93, .92), 'blue': (.45, .78, .97), 'dark': (.62, .80, .80), 'color': (.80, .86, .97)}[c]; w, t, b, L, N = nodes('PoolTop' + c); o = t.nodes['Material Output']; f = N('Fresnel'); f.inputs[0].default_value = 1.33; g = N('BsdfGlossy'); g.inputs['Roughness'].default_value = .015; q = N('BsdfRefraction'); q.inputs['IOR'].default_value = 1.33; q.inputs['Roughness'].default_value = 0; q.inputs[0].default_value = (*tint, 1); see = N('BsdfTransparent'); see.inputs[0].default_value = (*tint, 1); lp = N('LightPath'); y = N('MixShader'); L(lp.outputs['Is Shadow Ray'], y.inputs[0]); L(q.outputs[0], y.inputs[1]); L(see.outputs[0], y.inputs[2]); x = N('MixShader'); L(f.outputs[0], x.inputs[0]); L(y.outputs[0], x.inputs[1]); L(g.outputs[0], x.inputs[2]); L(x.outputs[0], o.inputs[0])
    e = N('NewGeometry'); last = None
    for s_, d_ in ((2.2, .035), (6., .010)): n = N('TexNoise'); n.inputs['Scale'].default_value = s_; n.inputs['Detail'].default_value = 2; n.inputs['Distortion'].default_value = .8; u = N('Bump'); u.inputs['Strength'].default_value = .5; u.inputs['Distance'].default_value = d_; L(e.outputs['Position'], n.inputs['Vector']); L(n.outputs[0], u.inputs['Height']); L(last, u.inputs['Normal']) if last else None; last = u.outputs[0]
    [L(last, k.inputs['Normal']) for k in (f, g, q)]; mesh('top', [(A[0], A[2], -.09), (A[1], A[2], -.09), (A[1], A[3], -.09), (A[0], A[3], -.09)], [(0, 1, 2, 3)], w); K = {'clear': [(1, .90, .72)] * 3, 'blue': [(.03, .26, 1)] * 3, 'dark': [(1, .78, .5)] * 3, 'color': [(1, .06, .45), (.42, .10, 1), (.03, .45, 1)]}[c]
    for i, y in enumerate((-1.6, .6, 2.6)):
        for s in (-1, 1): o_ = disc(0, 0, 0, .10, .02, mat(f'Eye{c}{i}', (0, 0, 0), glow=K[i], power=9), 24); o_.matrix_world = Matrix.Translation((s * 2.185, y, -.75)) @ Matrix.Rotation(R(90), 4, 'Y'); lamp(s * 2.05, y, -.75, .3, .3, {'clear': 9, 'blue': 20, 'dark': 20, 'color': 18}[c], K[i], (-s, 0, -.15))
        aquarium_.ripple_light(0, y, -.12, {'clear': 26, 'blue': 36, 'dark': 60, 'color': 36}[c], 9, K[i], 165)
    back = slabs('Stone') if not dark else mat('Slate', (.05, .052, .056)); box(-9, 9, 7.2, 7.4, 0, 3, back, 0); box(-9, 9, 7.1, 7.2, 2.9, 2.93, M('warm', ''), 0); lamp(0, 7.05, 2.9, 14, .06, 110, LAMPS['warm'], (0, .1, -1)); box(-9, 9, 6.2, 7.2, 0, .32, edge, .01); bed(-8.8, 8.8, 6.3, 7.1, r, 130, ('calathea_orbifolia_01', 'fern_02', 'shrub_03'), .32); [G.agave(x, 6.5, .5, x, z=.34) for x in (-3.4, -.6, 2.3, 5.2)]
    for x in (3.35, 4.5): box(x - .38, x + .38, 1.6, 3.6, .14, .22, M('cedar', ''), .01); [box(x + a, x + a + .05, y, y + .05, 0, .14, M('black', ''), 0) for a in (-.36, .31) for y in (1.65, 3.5)]; cushion(x - .36, x + .36, 1.62, 2.9, .22, .33, M('linen', ''), .05); o_ = cushion(-.36, .36, 0, .75, 0, .11, M('linen', ''), .05); [setattr(q_, 'matrix_world', Matrix.Translation((x, 2.88, .24)) @ Matrix.Rotation(R(38), 4, 'X') @ q_.matrix_world) for q_ in ([o_] if o_ is not None and not isinstance(o_, (list, tuple)) else o_ or [])]
    prop('island_tree_02', -4.6, 4.6, 0, 0, .85); spot(-4.3, 3.7, .08, 45, (-.1, .4, 1), 70); prop('potted_plant_01', 5.6, 4.6, 0, 0, 1.2); [prop('island_tree_0%d' % (1 + i % 3), x, 11 + i % 2, 0, 80 * i, 2.2) for i, x in enumerate((-8, -2, 4, 9))]; shoot((-3.3, -5.4, 2.15), (.35, 1., -.25), 27, .85, rays=56)

# the garage
def gfloor(c):
    m = {'black': 'glossblack', 'white': 'glosswhite', 'concrete': 'polished', 'walnut': 'walnutboards'}.get(c, c); bay(m, 'graphite' if c in ('white', 'checker', 'marble') else 'concrete', which='sp3', paint=(.45, .01, .01)); [box(x - .05, x + .05, -6, 2.4, .001, .004, mat('Line', (.82, .82, .8), .6), 0) for x in (-1.9, 1.9)] if c == 'asphalt' else None; shoot((-3.3, -4.9, 1.45), (.15, -.2, .3), 34, .35)
def gwalls(c):
    m = {'stone': lambda: slabs('Stone'), 'black': lambda: M('graphite', ''), 'white': lambda: M('white', ''), 'plaster': lambda: M('raw', ''), 'concrete': lambda: M('concrete', '')}; bay('epoxy', None, which='gt3r', paint=(.5, .5, .5), turn=-90, at=(.4, .9)); w = 5.2
    if c == 'slats': slats(-w, w, 3., 0, 3.4, M('walnut', ''), M('black', ''))
    elif c == 'glass': windows((-w, 3), (w, 3), 0, 3.4, 5, M('black', ''), glass(), .05, .09); box(-w, w, 7, 7.1, 0, 3.4, M('walnut', ''), 0); box(-w, w, 3, 7, -.05, .0, M('boards', ''), 0); lamp(0, 5, 3.3, 8, 2.5, 260, LAMPS['warm']); prop('modern_wooden_cabinet', 1.6, 6.7, 0, 0); sofa(-1.4, 5.2, 0, 2.7, 0, M('cognac', '')); picture_on_wall(-2.2, -.6, 6.98, 1.2, 2.4, M('black', ''), ((.75, .7, .62), (.55, .3, .12), (.08, .1, .14)), 3)
    else: box(-w, w, 3., 3.1, 0, 3.4, m[c](), 0); [box(x - .008, x + .008, 2.99, 3.02, 0, 3.4, M('black', ''), 0) for x in np.arange(-w, w + .1, 1.3)] if c in ('black', 'white') else None
    if c != 'glass': box(-w, w, 2.86, 2.88, 3.34, 3.37, M('warm' if c in ('stone', 'slats') else 'led', ''), 0); lamp(0, 2.84, 3.3, 10, .06, 330, LAMPS['warm' if c in ('stone', 'slats', 'plaster') else 'day'], (0, .12, -1))
    shoot((-1.9, -5.2, 1.5), (.3, 2, 1.2), 28, .3)
def glights(c):
    h = 3.4; bay('glossblack', 'graphite', lights=False, which='sp3', paint=(.55, .55, .56)); box(-5.2, 5.2, -7, 3.1, h, h + .1, M('dark', ''), 0); g = mat('Tube', (0, 0, 0), glow=(1, .97, .94), power=9)
    if c == 'softbox': box(-2.3, 2.3, -1.5, 1.4, h - .16, h - .1, M('black', ''), .01); box(-2.2, 2.2, -1.4, 1.3, h - .17, h - .16, mat('Panel', (0, 0, 0), glow=(1, .97, .94), power=4), 0)
    elif c == 'hexagons':
        for i in range(-6, 7):
            for j in range(-6, 4): x, y = i * .9, j * 1.04 + (i % 2) * .52; pipe([(x + .56 * math.cos(R(60 * k)), y + .56 * math.sin(R(60 * k)), h - .06) for k in range(6)], .017, g, loop=True)
    elif c == 'lines': [box(x - .03, x + .03, -7, 2.9, h - .05, h - .01, mat('Tube2', (0, 0, 0), glow=(1, .97, .94), power=14), 0) for x in (-3.6, -2.2, -.75, .75, 2.2, 3.6)]
    elif c == 'rings': [pipe([(x + r * math.cos(t), -.2 + r * math.sin(t), h - z) for t in np.linspace(0, 6.283, 72)[:-1]], .03, mat('Tube2', (0, 0, 0), glow=(1, .97, .94), power=14), loop=True) for x, r, z in ((0, 1.9, .5), (0, 1.2, .8), (-3.9, 1.2, .5), (3.9, 1.2, .5))]
    elif c == 'spots': [(disc(x, y, h - .22, .06, .2, M('black', ''), 24), disc(x, y, h - .222, .05, .003, mat('Tube2', (0, 0, 0), glow=(1, .97, .94), power=14), 24), spot(x, y, h - .25, 260, (-x * .28, -y * .28, -1), 46, (1, .92, .82))) for x in (-2.6, -.9, .9, 2.6) for y in (-2.6, 1.)]; lamp(0, 2.8, 3.3, 9, .06, 50, LAMPS['warm'], (0, .12, -1))
    elif c == 'tubes': [(box(x - .75, x + .75, y - .09, y + .09, h - .36, h - .3, M('steel', ''), .004), [pipe([(x - .72, y + s * .045, h - .385), (x + .72, y + s * .045, h - .385)], .018, mat('Tube2', (0, 0, 0), glow=(1, .97, .94), power=14)) for s in (-1, 1)], [pipe([(x + s * .6, y, h - .3), (x + s * .6, y, h)], .005, M('black', '')) for s in (-1, 1)]) for x in (-3.3, -1.1, 1.1, 3.3) for y in (-2.2, -.2, 1.8)]
    else: [disc(x, y, .001, .05, .012, mat('Run', (0, 0, 0), glow=(.35, .7, 1), power=40), 20) for x in (-2., 2.) for y in np.arange(-6.6, 2.6, .55)]; [box(x - .02, x + .02, -7, 2.9, .001, .006, mat('Tube2', (0, 0, 0), glow=(1, .97, .94), power=9), 0) for x in (-1.75, 1.75)]; lamp(0, -.2, h - .1, 3, 2, 45, LAMPS['day'])
    lamp(0, -.2, h - .12, 5, 3.5, dict(softbox=230, hexagons=150, lines=160, rings=130, tubes=170).get(c, 1), LAMPS['day']); shoot((-3.1, -6.2, 1.3), (.1, 0, 1.55), 26, .35)
def gdoor(c):
    sky('belfast_sunset_puresky.hdr', strength=.3, turn=-62); box(-12, 12, -14, 0, -.1, 0, mat('Drive', (.2, .2, .2), .5, scan='granite_tile', size=2.4, dull=.2, tint=(.6, .6, .6), mix=(.15, .5)), 0); w = {'hidden': lambda: slabs('Stone')}.get(c, lambda: slabs('Stone'))(); [box(*q, w, 0) for q in ((-9, -2.7, 0, .4, 0, 4.3), (2.7, 9, 0, .4, 0, 4.3), (-2.7, 2.7, 0, .4, 3., 4.3))]; bk = M('black', '')
    if c == 'glass': windows((-2.7, .1), (2.7, .1), 0, 3, 4, bk, glass(), .06, .06); [box(-2.7, 2.7, .07, .13, z - .025, z + .025, bk, .003) for z in (.75, 1.5, 2.25)]; box(-5, 5, .4, 8, -.02, .001, M('epoxy', ''), 0); box(-5, 5, 8, 8.1, 0, 3.2, M('concrete', ''), 0); box(-2, 2, 2, 5, 3.05, 3.1, M('soft', ''), 0); lamp(0, 3.6, 3., 4, 3, 420, LAMPS['day']); car('sp3', 0, 3.4, 0, 20, (.45, .01, .01))
    elif c == 'black': box(-2.7, 2.7, .1, .2, 0, 3, M('graphite', ''), 0); [box(-2.7, 2.7, .09, .12, z - .008, z + .008, bk, 0) for z in np.arange(.5, 3, .5)]
    elif c == 'wood': [box(x + .004, x + .176, .08, .14, 0, 3, M('cedar', ''), .004) for x in np.arange(-2.7, 2.69, .18)]; box(-2.7, 2.7, .14, .2, 0, 3, bk, 0)
    else: box(-2.7, 2.7, .0, .4, 0, 3., w, 0); [box(*q, bk, 0) for q in ((-2.71, -2.69, -.003, .01, 0, 3), (2.69, 2.71, -.003, .01, 0, 3), (-2.7, 2.7, -.003, .01, 2.99, 3.01))]; box(-2.7, 2.7, -.004, .01, .0, .03, M('warm', ''), 0)
    box(-9, 9, -.12, -.1, 4.2, 4.23, M('warm', ''), 0); lamp(0, -.14, 4.18, 16, .05, 260, LAMPS['warm'], (0, .15, -1)); box(-9.5, 9.5, -1.3, 1, 4.3, 4.55, M('white', ''), .01); [spot(x, -.9, 4.25, 130, angle=60) for x in (-4, 0, 4)]; [(pot(x, -.7, .3, .55), prop('island_tree_02', x, -.7, .52, x * 40, .28)) for x in (-3.7, 3.7)]; shoot((-3.6, -9.6, 1.55), (.1, 0, 1.75), 32, .7)
def wheel(x, y, z, r=.33, m=None):
    """A wheel hung on the wall: tire and ten spokes."""
    n = 64; prof = [(.66, .0), (.70, -.10), (.92, -.12), (1., -.06), (1., .1)]; V = [(x + r * a * math.cos(t), y + r * b * 1.4, z + r * a * math.sin(t)) for a, b in prof for t in np.linspace(0, 6.2832, n, endpoint=False)]; mesh('tire', V, [(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j) for i in range(len(prof) - 1) for j in range(n)], mat('Rubber', (.016, .016, .017), .75), True); m = m or M('steel', ''); pipe([(x + r * .68 * math.cos(t), y - r * .13, z + r * .68 * math.sin(t)) for t in np.linspace(0, 6.283, 64)[:-1]], r * .025, m, loop=True)
    for k in range(10): a = R(36 * k); b = R(36 * k + 6); [pipe([(x + r * .1 * math.cos(a), y - r * .06, z + r * .1 * math.sin(a)), (x + r * .45 * math.cos(q), y - r * .11, z + r * .45 * math.sin(q)), (x + r * .67 * math.cos(q * 2 - a), y - r * .13, z + r * .67 * math.sin(q * 2 - a))], r * .026, m) for q in (b, 2 * a - b)]
    o = disc(0, 0, 0, r * .13, r * .08, m, 32); o.matrix_world = Matrix.Translation((x, y - r * .02, z)) @ Matrix.Rotation(R(90), 4, 'X'); mesh('back', [(x + r * .66 * math.cos(t), y + .02, z + r * .66 * math.sin(t)) for t in np.linspace(0, 6.2832, 40, endpoint=False)], [tuple(range(40))], mat('Deep', (.01, .01, .01), .8))
def engine(x, y, z):
    """A V8 on a stand: block, heads with red covers, headers, intake with eight trumpets, belt drive."""
    al = mat('Cast', (.42, .42, .43), .45, 1., bump=.15, bumpsize=90); red = mat('Wrinkle', (.42, .012, .01), .55, bump=.35, bumpsize=160); st = M('steel', ''); bk = M('black', ''); O = [box(-.26, .26, -.17, .17, .55, .82, al, .02), box(-.24, .24, -.13, .13, .42, .55, bk, .03)]
    for s in (-1, 1):
        for a, b, c_, d, q, rr in ((-.27, .27, -.085, .085, al, .012), (-.26, .26, -.075, .075, red, .03)): h0, h1 = (.0, .2) if q is al else (.2, .28); o = box(a, b, c_, d, h0, h1, q, rr); o.matrix_world = Matrix.Translation((0, s * .1, .76)) @ Matrix.Rotation(-s * R(45), 4, 'X'); O.append(o)
        for i in range(4): X = -.2 + i * .133; O.append(pipe([(X, s * .27, .86), (X, s * .36, .85), (X * .8 + .03, s * .40, .74), (X * .4 + .1, s * .38, .58), (.22, s * .36, .48)], .021, mat('Header', (.55, .4, .28), .3, 1.)))
        for i in range(4): X = -.2 + i * .133; o = disc(0, 0, 0, .037, .15, st, 32, .03); o.matrix_world = Matrix.Translation((X, s * .045, 1.0)) @ Matrix.Rotation(-s * R(12), 4, 'X'); O.append(o); d_ = disc(0, 0, .15, .047, .012, st, 32, .03); d_.matrix_world = o.matrix_world.copy(); O.append(d_)
    O.append(box(-.24, .24, -.1, .1, .93, 1.01, al, .02))
    for yy, zz, r_ in ((0, .6, .085), (0, .84, .06), (.15, .78, .055), (-.15, .74, .05)): o = disc(0, 0, 0, r_, .035, st, 40); o.matrix_world = Matrix.Translation((-.33, yy, zz)) @ Matrix.Rotation(R(90), 4, 'Y'); O.append(o)
    O.append(pipe([(-.312, .085, .6), (-.312, .2, .78), (-.312, .06, .9), (-.312, -.19, .78), (-.312, -.085, .58)], .011, mat('Rubber', (.016, .016, .017), .75), loop=True)); rd = mat('StandRed', (.4, .02, .015), .35, coat=.6); O += [pipe([(.27, 0, .66), (.5, 0, .66)], .045, rd), box(.46, .54, -.05, .05, .08, .9, rd, .01), box(-.35, .54, -.04, .04, .05, .12, rd, .01), box(.46, .54, -.42, .42, .05, .12, rd, .01)] + [disc(a, b, 0, .045, .05, mat('Rubber'), 24) for a, b in ((-.33, 0), (.5, .4), (.5, -.4))]
    [setattr(o, 'matrix_world', Matrix.Translation((x, y, z)) @ Matrix.Rotation(R(20), 4, 'Z') @ o.matrix_world) for o in O]
def rig(x, hide, picture_):
    """A race simulator as people build them: a frame of grooved aluminium, a bucket seat on slides, a wheel with buttons and paddles on its motor, pedals of steel, a wide curved screen."""
    al, bl, gr, ru, st = mat('Anodized', (.03, .031, .033), .42, .85), M('black', ''), mat('Groove', (.006, .006, .007), .7), mat('RigRubber', (.012, .012, .012), .85), M('steel', '')
    def rail(x0, x1, y0, y1, z0, z1):  # grooves along every face of it
        box(x0, x1, y0, y1, z0, z1, al, .003); d = [x1 - x0, y1 - y0, z1 - z0]; L_ = d.index(max(d)); o = [k for k in range(3) if k != L_]; lo, hi = [x0, y0, z0], [x1, y1, z1]
        for a_, b_ in (o, o[::-1]):
            for c_ in ([.5] if d[a_] < .06 else [.25, .75]):
                p, q = lo[:], hi[:]; m_ = lo[a_] + d[a_] * c_; p[a_], q[a_] = m_ - .004, m_ + .004; p[b_] -= .0008; q[b_] += .0008; p[L_] += .002; q[L_] -= .002; box(p[0], q[0], p[1], q[1], p[2], q[2], gr, 0)
    for s in (-1, 1):
        rail(x + s * .29 - .02, x + s * .29 + .02, -3.05, -1.38, .06, .14); rail(x + s * .29 - .02, x + s * .29 + .02, -1.98, -1.90, .14, .74); box(x + s * .315 - .004, x + s * .315 + .004, -2.06, -1.82, .09, .30, al, .002); [disc(x + s * .29, y, 0, .028, .03, ru, 24) for y in (-3.0, -1.45)]; [disc(x + s * .29, y, .03, .008, .03, st, 12) for y in (-3.0, -1.45)]
        for y, z in ((-2.03, .12), (-1.85, .12), (-1.94, .27)): o = disc(0, 0, 0, .008, .006, st, 6); o.matrix_world = Matrix.Translation((x + s * .319, y, z)) @ Matrix.Rotation(R(90 * s), 4, 'Y')
    [rail(x - .27, x + .27, y, y + .04, .06, .14) for y in (-3.0, -2.28, -1.46)]; [rail(x - .2 + k * .36, x - .16 + k * .36, -2.92, -2.24, .14, .16) for k in (0, 1)]; rail(x - .27, x + .27, -1.98, -1.90, .66, .74)
    shell_seat(x, -2.58, .10, 180, hide, M('glossblack', ''), bl)
    T_ = Matrix.Translation((x, -2.58, .22)) @ Matrix.Rotation(R(180), 4, 'Z'); O = [cushion(-.16, .16, -.22, .16, .275, .325, hide, .03), cushion(-.13, .13, .165, .225, .38, .58, hide, .025), cushion(-.10, .10, .275, .325, .93, 1.06, hide, .02)]; [setattr(o, 'matrix_world', T_ @ o.matrix_world) for o in O]
    for s in (-1, 1):  # the belts
        P = [(s * .075, .395, .86), (s * .078, .335, .82), (s * .08, .285, .66), (s * .07, .235, .5), (s * .05, .19, .41), (0, .12, .36)]; V = [(a + e * .024, b - .034, c) for a, b, c in P for e in (-1, 1)]; o = mesh('belt', V, [(2 * k, 2 * k + 1, 2 * k + 3, 2 * k + 2) for k in range(len(P) - 1)], mat('Belt', (.30, .008, .008) if x > 0 else (.02, .02, .02), .8), True); o.modifiers.new('t', 'SOLIDIFY').thickness = .003; o.matrix_world = T_
    o = disc(0, 0, 0, .03, .012, st, 24); o.matrix_world = T_ @ Matrix.Translation((0, .088, .36)) @ Matrix.Rotation(R(75), 4, 'X')
    # the wheel on its motor, leaning towards the driver
    W = Matrix.Translation((x, -1.98, .83)) @ Matrix.Rotation(R(-14), 4, 'X'); O = [box(-.075, .075, .08, .26, -.075, .075, al, .008), box(-.05, .05, -.0, .08, -.05, .05, bl, .01), *[box(-.078, .078, .10 + k * .02, .108 + k * .02, -.078, .078, gr, 0) for k in range(8)]]
    D_ = [(.143 * math.cos(t), -.03, max(-.088, .135 * math.sin(t))) for t in np.linspace(0, 2 * np.pi, 72, endpoint=False)]; O.append(pipe(D_, .0155, mat('Suede', (.014, .014, .015), .95), 16, True)); O += [pipe([(s * .143 * math.cos(t), -.03, .135 * math.sin(t)) for t in np.linspace(-.5, .5, 9)], .0185, M('blackleather', ''), 16) for s in (-1, 1)]
    O += [box(-.128, .128, -.032, -.014, -.045, .05, mat('CarbonPlate', (.018, .018, .02), .22, coat=1.), .006), box(-.045, .045, -.036, -.03, .008, .046, mat('SimDash', (.0, .0, .0), .3, glow=(.1, .5, 1), power=.7), 0), box(-.05, .05, -.034, -.031, .004, .050, bl, .002)]
    for k, (u, w, c_) in enumerate(((-.108, .03, (.6, .02, .02)), (-.108, .0, (.02, .25, .6)), (-.108, -.03, (.6, .5, .02)), (-.072, -.03, (.02, .4, .08)), (.108, .03, (.6, .5, .02)), (.108, .0, (.02, .4, .08)), (.108, -.03, (.6, .02, .02)), (.072, -.03, (.6, .6, .6)))): o = disc(0, 0, 0, .0075, .01, mat(f'Button{k}', c_, .35), 20); o.matrix_world = Matrix.Translation((u, -.031, w)) @ Matrix.Rotation(R(90), 4, 'X'); O.append(o)
    for u in (-.032, 0, .032): o = disc(0, 0, 0, .011, .016, al, 20); o.matrix_world = Matrix.Translation((u, -.031, -.03)) @ Matrix.Rotation(R(90), 4, 'X'); O.append(o)
    O += [box(-.045 + k * .0095, -.039 + k * .0095, -.036, -.031, .054, .060, mat(f'Shift{k // 4}', (0, 0, 0), .4, glow=((.05, 1, .1), (1, .7, .02), (1, .03, .02))[k // 4], power=3), 0) for k in range(10)]; O += [box(s * .10 - .028, s * .10 + .028, -.008, -.004, -.02, .055, mat('Paddle', (.4, .4, .42), .35, 1.), .002) for s in (-1, 1)]; [setattr(o, 'matrix_world', W @ o.matrix_world) for o in O]
    # pedals
    box(x - .22, x + .22, -1.72, -1.42, .14, .15, al, .002)
    for u, w, h in ((-.14, .05, .17), (0, .055, .18), (.13, .04, .22)): o = box(-w / 2, w / 2, -.006, .006, .0, h, st, .004); M_ = Matrix.Translation((x + u, -1.60, .17)) @ Matrix.Rotation(R(-22), 4, 'X'); o.matrix_world = M_; o = [box(-w / 2 + .006, w / 2 - .006, -.009, -.006, h * .35 + q * .018, h * .35 + q * .018 + .008, ru, 0) for q in range(int(h * .6 / .018))]; [setattr(k, 'matrix_world', M_) for k in o]; box(x + u - .018, x + u + .018, -1.60, -1.47, .15, .20, al, .003); o = disc(0, 0, 0, .014, .10, st, 20); o.matrix_world = Matrix.Translation((x + u, -1.48, .21)) @ Matrix.Rotation(R(90), 4, 'X')
    # the screen: 1.2 m wide, bent round the driver
    n, r_, half, z0, z1 = 40, 1.1, .56, .88, 1.34; f = lambda u, d: (x + (r_ + d) * math.sin(u * half), -2.18 + (r_ + d) * math.cos(u * half)); U = np.linspace(-1, 1, n + 1); A = (x - .62, z0, x + .62, z1); m = photo(f'Sim{x}', picture_, A); b = m.node_tree.nodes['Principled BSDF']; m.node_tree.links.new(b.inputs['Base Color'].links[0].from_socket, b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = 2.2
    strip = lambda d, a, c_, q, flip, name: mesh(name, [(*f(u, d), w) for u in U for w in (a, c_)], [((2 * k, 2 * k + 2, 2 * k + 3, 2 * k + 1) if not flip else (2 * k + 1, 2 * k + 3, 2 * k + 2, 2 * k)) for k in range(n)], q, True)
    strip(0, z0, z1, m, False, 'screen'); strip(-.002, z0 - .012, z0 + .004, bl, False, 'rim'); strip(-.002, z1 - .003, z1 + .007, bl, False, 'rim'); strip(.035, z0 - .012, z1 + .007, bl, True, 'back')
    for w, up_ in ((z0 - .012, False), (z1 + .007, True)): mesh('edge', [(*f(u, d), w) for u in U for d in (-.002, .035)], [((2 * k, 2 * k + 1, 2 * k + 3, 2 * k + 2) if up_ else (2 * k, 2 * k + 2, 2 * k + 3, 2 * k + 1))[::-1] for k in range(n)], bl, False)
    for s in (-1, 1): a, c_ = f(s, -.002), f(s, .035); mesh('edge', [(*a, z0 - .012), (*c_, z0 - .012), (*c_, z1 + .007), (*a, z1 + .007)], [(0, 1, 2, 3)[::-s]], bl)
    rail(x - .02, x + .02, -1.03, -.99, .06, 1.16); rail(x - .30, x + .30, -1.03, -.99, .02, .06); [rail(x + s * .29 - .02, x + s * .29 + .02, -1.35, -.75, .02, .06) for s in (-1, 1)]; box(x - .06, x + .06, -1.05, -1.03, 1.05, 1.17, bl, .003); lamp(x, -1.2, 1.1, 1., .4, 14, (.6, .75, 1), (0, -1, -.3))
def bench(c):
    air((1, .97, .93), .08); box(-4, 4, -6, 0, -.1, 0, M('epoxy', ''), 0); box(-4, 4, 0, .1, 0, 3, M('concrete', ''), 0); lamp(0, -2.2, 2.95, 4, 1.6, 230, LAMPS['day']); lamp(0, -.2, 2.9, 7, .06, 90, LAMPS['day'], (0, .1, -1)); body = {'steel': M('steel', ''), 'black': M('black', ''), 'red': mat('ToolRed', (.42, .012, .01), .25, coat=.8), 'engine': M('black', '')}.get(c); st = M('steel', '')
    if body:
        for i in range(5):
            a = -2.6 + i * 1.04
            if c == 'engine' and i in (2,): pass
            box(a + .006, a + 1.034, -.66, -.02, .1, .88, body, .008); [(box(a + .03, a + 1.01, -.675, -.655, .13 + k * .148, .265 + k * .148, body, .005), box(a + .16, a + .88, -.7, -.68, .235 + k * .148, .25 + k * .148, st if c != 'steel' else M('black', ''), .003)) for k in range(5)]
        box(-2.62, 2.62, -.7, 0, .88, .925, st if c != 'steel' else M('walnut', ''), .005); box(-2.6, 2.6, -.10, -.005, 1.1, 2.1, M('dark', ''), .004); box(-2.58, 2.58, -.106, -.10, 1.12, 2.08, M('black', '') if c != 'steel' else M('steel', ''), 0); box(-2.6, 2.6, -.16, -.13, 2.12, 2.14, M('led', ''), 0); box(-2.6, 2.6, -.17, -.005, 2.14, 2.155, M('dark', ''), .003); lamp(0, -.18, 2.1, 5, .05, 40, LAMPS['day'], (0, .2, -1))  # a wall's own boards, strips and glass reach out to .09
        holes = mat('PegHole', (.004, .004, .004), .9); V, F = [], []
        for i in range(103):
            for k in range(19): q = len(V); x, w = -2.55 + i * .05, 1.15 + k * .05; V += [(x + .005 * math.cos(t), -.1065, w + .005 * math.sin(t)) for t in np.linspace(0, 6.283, 7)[:-1]]; F.append(tuple(range(q, q + 6)))
        mesh('holes', V, F, holes)
        def hang(name, x, top, high, scale=1., turn=0): prop(name, x, -.134, top - high * scale, turn, scale); [pipe([(x + e * .012, -.10, top - .03 * scale), (x + e * .012, -.155, top - .03 * scale), (x + e * .012, -.16, top - .015 * scale)], .0022, st, 8) for e in (-1, 1)]
        [(lambda u, q: (prop('combination_wrench', u, -.112, 1.99 - .168 * q, 0, q, tilt=(90, 0)), pipe([(u, -.10, 1.965), (u, -.145, 1.965)], .003, st, 8)))(-2.46 + i * .092 + i * i * .0014, .42 + i * .062) for i in range(12)]; [hang('adjustable_wrench', -1.02 + i * .15, 1.98, .254, .8 + .22 * i) for i in range(4)]; [hang('cross_pein_hammer', -.22 + i * .19, 1.98, .3, (.85, 1., 1.15)[i]) for i in range(3)]; [hang('flathead_screwdriver', .52 + i * .075, 1.98, .261, .62 + .06 * i, 40 * i) for i in range(9)]
        for i in range(14): x = 1.36 + i * .078; r_ = .011 + .0011 * i; disc(x, -.135, 1.86, r_, .055, st, 24); disc(x, -.135, 1.915, r_ * .82, .012, M('black', ''), 24)  # sockets on their rail
        box(1.30, 2.44, -.165, -.105, 1.84, 1.86, M('dark', ''), .003); box(-2.5, 2.5, -.20, -.105, 1.36, 1.375, M('dark', ''), .003)
        for i in range(13): x = -2.35 + i * .125 + (.9 if i > 6 else 0); k = i % 4; disc(x, -.155, 1.375, .033, (.19, .15, .21, .17)[k], mat(f'Can{k}', ((.35, .01, .01), (.03, .06, .2), (.5, .5, .5), (.5, .3, .02))[k], .35), 32); disc(x, -.155, 1.375 + (.19, .15, .21, .17)[k], .022, .03, M('black', ''), 24)
        prop('metal_toolbox', -1.7, -.35, .925, 10); prop('bench_vice_01', 1.9, -.4, .925, 0); prop('Drill_01', .7, -.38, .925, 30)
    if c == 'engine': engine(.1, -1.75, 0)
    if c == 'wheels': f = [M('steel', ''), mat('Bronze', (.35, .19, .08), .3, 1.), M('black', ''), mat('Gold', (.75, .5, .16), .25, 1.)]; [wheel(-1.8 + i * .9, -.18, .75 + j * .84, .36, f[(i + j * 3) % 4]) for i in range(5) for j in range(3)]; [box(-2.4, 2.4, -.05, -.03, .3 + j * .84, .32 + j * .84, M('led', ''), 0) for j in range(3)]
    if c == 'none': pass
    shoot((-1.5, -4.1, 1.5), (.05, -.6, 1.0 if c != 'wheels' else 1.45), 33 if c != 'engine' else 36, .25)
def lounge(c):
    air((1, .97, .93), .08); box(-4, 4, -6, 0, -.1, 0, M('epoxy' if c != 'pool' else 'walnutboards', ''), 0); box(-4, 4, 0, .1, 0, 3, M('walnut' if c in ('leather', 'pool', 'trophies') else 'graphite', ''), 0); lamp(0, -.14, 2.95, 7, .06, 130 if c not in ('arcade', 'simulator') else 40, LAMPS['warm'], (0, .1, -1)); lamp(-2.5, -4.5, 2.9, 2, 2, 90 if c not in ('arcade', 'simulator') else 26, LAMPS['soft'], (.5, .7, -1)); bk = M('black', ''); st = M('steel', '')
    if c == 'leather':
        sofa(-.7, -1.75, 0, 2.4, 0, M('cognac', '')); prop('modern_coffee_table_02', -.5, -2.6, 0, 0, .75); box(1.2, 3.4, -1.2, -.7, 0, 1.05, M('smoked', ''), .005); box(1.1, 3.5, -1.3, -.65, 1.05, 1.1, M('nero', ''), .005); box(1.2, 3.4, -1.215, -1.2, .02, .04, M('warm', ''), 0); [prop('bar_chair_round_01', x, -1.6, 0, 0) for x in (1.6, 2.3, 3.)]; r = random.Random(2)
        for z in (1.35, 1.75, 2.15): box(1.1, 3.5, -.28, -.02, z, z + .03, M('smoked', ''), .003); box(1.1, 3.5, -.04, -.02, z + .03, z + .045, M('warm', ''), 0); [(lambda x, k: (disc(x, -.15, z + .03, .036, .2, mat(f'Bottle{k}', ((.28, .12, .02), (.02, .09, .03), (.5, .5, .5), (.35, .03, .02))[k], .06, coat=1.), 24), disc(x, -.15, z + .23, .013, .08, mat(f'Bottle{k}'), 16)))(1.2 + i * .115, r.randrange(4)) for i in range(20)]
    elif c == 'simulator':
        for x in (-1.2, 1.2): rig(x, M('red', '') if x < 0 else M('blackleather', ''), OWN[2 if x < 0 else 0])
        neon('RACE', 0, 2.05, .4, (1, .08, .05))
    elif c == 'pool':
        g = mat('Felt', (.01, .13, .16), 1, bump=.2, bumpsize=300); w = M('walnut', '') if False else M('smoked', ''); X0, X1, Y0, Y1 = -1.27, 1.27, -2.6, -1.3; box(X0, X1, Y0, Y1, .74, .79, g, 0); [box(*q, .72, .84, w, .015) for q in ((X0 - .14, X1 + .14, Y0 - .14, Y0), (X0 - .14, X1 + .14, Y1, Y1 + .14), (X0 - .14, X0, Y0, Y1), (X1, X1 + .14, Y0, Y1))]; [box(*q, .78, .825, g, .01) for q in ((X0 + .06, -.06, Y0, Y0 + .05), (.06, X1 - .06, Y0, Y0 + .05), (X0 + .06, -.06, Y1 - .05, Y1), (.06, X1 - .06, Y1 - .05, Y1), (X0, X0 + .05, Y0 + .06, Y1 - .06), (X1 - .05, X1, Y0 + .06, Y1 - .06))]; box(X0 - .05, X1 + .05, Y0 - .05, Y1 + .05, .5, .74, w, .02); [box(x - .09, x + .09, y - .09, y + .09, 0, .5, w, .02) for x in (X0 + .1, X1 - .1) for y in (Y0 + .1, Y1 - .1)]; [disc(x, y, .826, .06, .016, mat('Pocket', (.004, .004, .004), .9), 32) for x in (X0 + .01, 0, X1 - .01) for y in (Y0, Y1)]
        cs = [(.8, .55, .02), (.02, .06, .4), (.6, .02, .02), (.12, .02, .25), (.75, .2, .02), (.02, .2, .08), (.3, .03, .03), (.01, .01, .01)]; k = 0
        def ball(x, y, c_): bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=.03, location=(x, y, .82)); o = bpy.context.object; o.data.materials.append(mat(f'Ball{c_}', c_, .05, coat=1.)); o.data.shade_smooth()
        for i in range(5):
            for j in range(i + 1): ball(.45 + i * .053, -1.95 + (j - i / 2) * .061, cs[k % 8]); k += 1
        ball(-.6, -1.95, (.85, .83, .78)); pipe([(-1.7, -2.35, .92), (-.65, -1.98, .84)], .009, M('oak', '')); [(pipe([(x, -1.95, 1.75), (x, -1.95, 2.95)], .006, bk), disc(x, -1.95, 1.6, .2, .15, mat('Brass', (.7, .45, .2), .25, 1.), 48), disc(x, -1.95, 1.595, .18, .006, M('led', ''), 48), spot(x, -1.95, 1.58, 130, angle=110)) for x in (-.7, .0, .7)]; [pipe([(2.2 + i * .1, -.05, .5), (2.2 + i * .1, -.05, 1.95)], .01, M('oak', '')) for i in range(6)]
    elif c == 'arcade':
        for i, x in enumerate((-1.75, -.6, .55, 1.7)):
            k = ((1, .1, .45), (.05, .5, 1), (1, .55, .05), (.2, 1, .4))[i]; P = [(-.35, 0), (.35, 0), (.35, 1.95), (-.1, 1.95), (-.22, 1.72), (-.02, 1.6), (.06, 1.12), (-.36, .98), (-.4, .86), (-.3, .8)]; [mesh('side', [(x + s * .34 + e, -.75 + a, b) for e in (-.012, .012) for a, b in P], [tuple(range(10))[::-1], tuple(range(10, 20))] + [(j, (j + 1) % 10, 10 + (j + 1) % 10, 10 + j) for j in range(10)], mat(f'Side{i}', tuple(q * .25 for q in k), .3, coat=.5)) for s in (-1, 1)]; [pipe([(x + s * .355, -.75 + a, b) for a, b in P], .009, mat(f'Edge{i}', (0, 0, 0), glow=k, power=5), loop=True) for s in (-1, 1)]
            def quad(P2, m): mesh('q', [(x - .33, -.75 + P2[0][0], P2[0][1]), (x + .33, -.75 + P2[0][0], P2[0][1]), (x + .33, -.75 + P2[1][0], P2[1][1]), (x - .33, -.75 + P2[1][0], P2[1][1])], [(0, 1, 2, 3)], m)
            quad(((-.3, 0), (-.3, .8)), bk); quad(((-.3, .8), (-.4, .86)), bk); quad(((-.4, .86), (-.36, .98)), bk); quad(((-.36, .98), (.06, 1.12)), M('graphite', '')); quad(((-.22, 1.72), (-.1, 1.95)), mat(f'Head{i}', (0, 0, 0), glow=k, power=3.2)); quad(((-.22, 1.72), (-.02, 1.6)), bk)
            m = image(f'Game{i}', lambda: game(i), .2, 2.2, (x - .28, 1.16, x + .28, 1.58, 1)); quad(((.06, 1.12), (-.02, 1.6)), bk); mesh('scr', [(x - .28, -.75 + .045, 1.16), (x + .28, -.75 + .045, 1.16), (x + .28, -.75 - .025, 1.58), (x - .28, -.75 - .025, 1.58)], [(0, 1, 2, 3)], m); pipe([(x - .15, -.95, 1.04), (x - .15, -.97, 1.13)], .008, st); disc(x - .15, -.972, 1.125, .02, .035, mat('Knob', (.6, .01, .01), .2, coat=1.), 20); [disc(x + .02 + q * .065, -.95 + (q % 2) * .03, 1.052, .017, .012, mat(f'Btn{i}', k, .2, glow=k, power=1.2), 20) for q in range(4)]; lamp(x, -1.0, 1.4, .5, .4, 7, k, (0, -1, -.5))
    elif c == 'trophies':
        import cups; cups.shelves()
        for i, k in enumerate(cups.KINDS if CUPS else ()): # as they stand in somebody's house who has been at it for a while
            for j, m in enumerate(cups.METALS):
                if (i * 5 + j * 4) % 9 < 7 - 2 * j: was = set(bpy.data.objects); cups.cup(k, m); bpy.context.view_layer.update(); [setattr(o, 'matrix_world', Matrix.Translation((-2.3 + i * .575, -.18, .785 + .6 * j)) @ o.matrix_world) for o in set(bpy.data.objects) - was]
        prop('mid_century_lounge_chair', -1.2, -1.7, 0, 20); prop('mid_century_lounge_chair', 1.1, -1.7, 0, -25)
    else: lamp(0, -2, 2.9, 4, 2, 120, LAMPS['day'])
    shoot((-1.2, -5., 1.5) if c != 'trophies' else (-.6, -3.9, 1.5), (.1 if c != 'leather' else .7, -.9, 1.05 if c not in ('trophies',) else 1.3), 31, .3)
def game(i):
    from PIL import Image, ImageDraw
    im = Image.new('RGB', (280, 210), (4, 4, 14)); d = ImageDraw.Draw(im); r = random.Random(i)
    if i % 2 == 0:
        d.rectangle([0, 0, 280, 90], fill=(30, 10, 60)); d.ellipse([110, 40, 170, 100], fill=(255, 120, 40)); d.rectangle([0, 90, 280, 210], fill=(10, 60, 30)); d.polygon([(130, 90), (150, 90), (260, 210), (20, 210)], fill=(60, 60, 66)); [d.polygon([(139 - k * .25, 95 + k), (141 + k * .25, 95 + k), (142 + k * .3, 105 + k * 1.15), (138 - k * .3, 105 + k * 1.15)], fill=(240, 240, 230)) for k in range(0, 110, 26)]; d.rectangle([112, 165, 168, 188], fill=(220, 20, 30)); d.rectangle([120, 152, 160, 166], fill=(120, 200, 255))
    else:
        for a in range(8):
            for b in range(4): c = ((90, 255, 120), (255, 90, 200), (90, 200, 255), (255, 230, 80))[b]; d.rectangle([28 + a * 29, 28 + b * 24, 44 + a * 29, 40 + b * 24], fill=c); d.rectangle([24 + a * 29, 34 + b * 24, 48 + a * 29, 37 + b * 24], fill=c)
        d.polygon([(130, 190), (150, 190), (140, 172)], fill=(255, 255, 255)); [d.line([x, y, x, y + 8], fill=(255, 255, 90), width=2) for x, y in ((140, 150), (90, 140), (210, 156))]
    d.text((10, 6), 'SCORE 042860', fill=(255, 255, 255)); return im
def sign(c):
    air((1, .97, .93), .05); box(-4, 4, -6, 0, -.1, 0, M('epoxy', ''), 0); box(-4, 4, 0, .1, 0, 3, slabs('Stone') if c == 'name' else M('graphite', '') if c == 'neon' else M('concrete', ''), 0); lamp(0, -2.5, 2.9, 5, 2, 70 if c in ('name', 'neon') else 190, LAMPS['soft'])
    if c == 'name': lit('Cliffside', 0, 1.35, .75, -.1, M('steel', '')); lit('Cliffside', 0, 1.35, .75, -.05, mat('Halo', (0, 0, 0), glow=(1, .72, .42), power=22)); lamp(0, -.14, 2.95, 7, .06, 60, LAMPS['warm'], (0, .1, -1))
    if c == 'neon': neon('Cliffside', 0, 1.35, .75, (1, .25, .05))
    if c == 'route':
        from PIL import Image, ImageDraw, ImageFont
        F_ = lambda s: ImageFont.truetype(FONT, s) if FONT else ImageFont.load_default()
        def shield():
            i = Image.new('RGB', (600, 600), (228, 226, 218)); d = ImageDraw.Draw(i); P = [(300, 24), (400, 60), (520, 40), (575, 150), (545, 260), (560, 380), (470, 510), (300, 580), (130, 510), (40, 380), (55, 260), (25, 150), (80, 40), (200, 60)]; d.rectangle([0, 0, 600, 600], fill=(18, 18, 18)); d.polygon(P, fill=(232, 230, 222)); d.text((300, 175), 'US', font=F_(100), fill=(15, 15, 15), anchor='mm'); d.text((300, 370), '66', font=F_(300), fill=(15, 15, 15), anchor='mm'); return i
        def way(): i = Image.new('RGB', (1200, 500), (0, 78, 48)); d = ImageDraw.Draw(i); d.rounded_rectangle([16, 16, 1184, 484], 40, outline=(238, 240, 236), width=10); d.text((70, 160), 'Race Park', font=F_(150), fill=(240, 242, 238), anchor='lm'); d.text((70, 340), 'Casino', font=F_(150), fill=(240, 242, 238), anchor='lm'); d.text((1120, 160), '4', font=F_(150), fill=(240, 242, 238), anchor='rm'); d.text((1120, 340), '11', font=F_(150), fill=(240, 242, 238), anchor='rm'); return i
        A = (-.55, 1.12, 1.75, 2.08); box(A[0], A[2], -.05, -.02, A[1], A[3], image('Way', way, .35, 0, (*A, 1)), .02); A = (-1.75, 1.05, -.75, 2.05); box(A[0], A[2], -.05, -.02, A[1], A[3], image('Shield', shield, .35, 0, (*A, 1)), .05); lamp(0, -.14, 2.95, 7, .06, 70, LAMPS['warm'], (0, .1, -1))
    prop('metal_tool_chest', 1.7, -.4, 0, 0) if c == 'none' else None; car('sp3', -.4, -2.1, 0, 90, (.02, .022, .026)) if c != 'none' else None; shoot((-1.3, -5.6, 1.55), (.0, 0, 1.35), 31, .35 if c != 'neon' else .7)
def look(c):
    L_ = {**{k: v[0] for k, v in PARTS.items()}, **LOOKS[c]}; dusk = c == 'midnight'; ce = {'wood': 'cedar', 'slats': 'oak', 'black': 'dark', 'stars': 'dark'}.get(L_['ceiling'], L_['ceiling']); fl = {'oak': 'boards', 'walnut': 'walnutboards', 'concrete': 'polished'}.get(L_['floor'], L_['floor']); so = {'black': 'blackleather', 'green': 'velvet'}.get(L_['sofa'], L_['sofa'])
    f = L_['feature']; SHOT.clear(); feature(f)
    for o in list(bpy.data.objects):
        if not o.hide_render and (o.type == 'LIGHT' and o.location.y < -1 or o.name.startswith('modern_coffee_table_02')): bpy.data.objects.remove(o, do_unlink=True)
    box(-3.2, 3.2, -6, 0, .0, .004, M(fl, fl), 0); box(-3.2, 3.2, -6, .1, 2.78, 2.9, M(ce, ce), 0); box(3.18, 3.3, -6, 0, 0, 2.8, M(L_['walls'], L_['walls']), 0); lamp(-3.2, -3., 1.6, 2.6, 2.4, 60 if dusk else 200, (.6, .72, 1) if dusk else (1, .95, .88), (1, .4, -.2)); lamp(3.1, -3, 2.74, .06, 5.5, 60, LAMPS['warm'], (.1, 0, -1)); lamp(0, -3, 2.74, 3, 2, 26 if dusk else 60, LAMPS['warm'])
    sofa(.55, -1.75, 0, 2.7, 0, M(so, so)); rg = {'wool': 'cream', 'silk': 'gray', 'lines': 'gray'}.get(L_['rug'])
    if rg: box(-1.6, 2.4, -3.3, -1.0, .004, .03, M(rg, rg), .01)
    if L_['rug'] in ('persian', 'track'): A = (-1.4, -3.4, 2.2, -1.0); box(A[0], A[2], A[1], A[3], .004, .024, image('L' + L_['rug'], persian if L_['rug'] == 'persian' else trackrug, .95, 0, A), .01)
    prop('modern_coffee_table_02', .6, -2.7, .03, 0, .8); ch = L_['chairs']; shell_seat(-1.35, -2.2, .03, 60, M('red', ''), M('glossblack', ''), M('steel', '')) if ch == 'bucket' else prop('mid_century_lounge_chair' if ch == 'lounge' else 'modern_arm_chair_01', -1.35, -2.2, .03, 60)
    if L_['plants'] == 'many': pot(2.75, -.55, .26, .42); prop('calathea_orbifolia_01', 2.75, -.55, .40, 0, 1.2); prop('potted_plant_01', -2.4, -.8, 0, 0)
    elif L_['plants'] == 'few': prop('potted_plant_01', 2.6, -.9, 0, 0)
    shoot((-1.5, -5.3, 1.45), (.35, -.8, 1.05), 27, .55 if dusk else .3)

MAKE = dict(walls=walls, floor=floor, ceiling=ceiling, feature=feature, counter=counter, wood=wood, sofa=sofa_, chairs=chairs, rug=rug, curtains=curtains, art=art, fire=fire, plants=plants, front=front, garden=garden, pool=pool, gfloor=gfloor, gwalls=gwalls, glights=glights, gdoor=gdoor, bench=bench, lounge=lounge, sign=sign, look=look)
if __name__ == '__main__':
    ALL = [(p, c) for p, L_ in PARTS.items() for c in L_] + [('look', c) for c in LOOKS]; W = sys.argv[2:]
    if W[0] == 'all': a, b = map(int, W[1].split('/')) if len(W) > 1 else (1, 1); TODO = ALL[len(ALL) * (a - 1) // b: len(ALL) * a // b]
    elif W[0] == 'list': print(len(ALL), 'pictures;', 'parts without a maker:', [p for p in PARTS if p not in MAKE]); sys.exit()
    else: TODO = [(p, c) for w in W for p, c in ALL if w in (p, f'{p}:{c}')]
    fresh(); black_ = None
    for p, c in TODO:
        t = time.time(); clean(); SHOT.clear(); MAKE[p](c); q = os.path.join(OUT, f'T_Look_{c}.jpg' if p == 'look' else f'T_Home_{p}_{c}.jpg'); picture(q, SHOT['at'], SHOT['to'], SHOT['lens'], SIZE, SHOT['rays'], SHOT['exposure'], stop=SHOT['stop'], bounces=6, texture=1024); print(p, c, '%.0f s' % (time.time() - t), flush=True)
