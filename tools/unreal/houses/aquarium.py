"""The aquarium in the wall: a planted show tank with scanned driftwood, mossy stones, ferns and a lawn of grass, fine sand, moving-water light and light rays, and shoals of fish with fins one can see through.
    python aquarium.py PICTURE.jpg [width=1600 rays=128]
tank(x0, x1, y0, y1, z0, z1) builds one anywhere, the glass towards -y. Scans: Poly Haven (CC0); the big silver fish: Khronos sample BarramundiFish (Microsoft, CC0)."""
import sys; from kit import *; import kit
def graph(name):
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; L = t.links.new; N = lambda k: t.nodes.new('ShaderNode' + k)
    def F(op, *a):
        q = N('Math'); q.operation = op
        for i, v in enumerate(a):
            if isinstance(v, (int, float)): q.inputs[i].default_value = v
            else: L(v, q.inputs[i])
        return q.outputs[0]
    def ramp(v, *C, hard=False):
        r = N('ValToRGB'); e = r.color_ramp.elements; r.color_ramp.interpolation = 'CONSTANT' if hard else 'EASE'; e[0].position, e[0].color = C[0][0], (*C[0][1], 1); e[1].position, e[1].color = C[-1][0], (*C[-1][1], 1); [setattr(e.new(p), 'color', (*c, 1)) for p, c in C[1:-1]]; L(v, r.inputs[0]); return r.outputs[0]
    def mix(f, a, b):
        x = N('Mix'); x.data_type = 'RGBA'
        for v, i in ((f, 0), (a, 6), (b, 7)):
            if isinstance(v, (int, float)): x.inputs[i].default_value = v
            elif isinstance(v, tuple): x.inputs[i].default_value = (*v, 1)
            else: L(v, x.inputs[i])
        return x.outputs[2]
    return m, t, t.nodes['Principled BSDF'], L, N, F, ramp, mix
def skin(kind):
    """Scales, sheen and markings, by the fish's own measure: x along it from tail (-1) to nose (1), z up."""
    if 'Skin' + kind in bpy.data.materials: return bpy.data.materials['Skin' + kind]
    m, t, b, L, N, F, ramp, mix = graph('Skin' + kind); c = N('UVMap'); p = N('SeparateXYZ'); L(c.outputs[0], p.inputs[0]); x, z = p.outputs[0], p.outputs[1]; n = N('TexNoise'); n.inputs['Scale'].default_value = 5; n.inputs['Detail'].default_value = 4; L(c.outputs[0], n.inputs['Vector']); wob = F('MULTIPLY', F('SUBTRACT', n.outputs[0], .5), .16)
    if kind == 'neon':  # olive back, electric blue line, red behind, silver belly
        line = F('SUBTRACT', 1, F('MULTIPLY', F('ABSOLUTE', F('SUBTRACT', F('ADD', z, F('MULTIPLY', wob, .3)), .585)), 9)); blue = F('MULTIPLY', F('SUBTRACT', line, .15), 2.2); red = F('MULTIPLY', F('MULTIPLY', F('GREATER_THAN', .56, F('ADD', x, F('MULTIPLY', wob, .5))), F('GREATER_THAN', .545, z)), F('GREATER_THAN', z, .27)); base = ramp(z, (.2, (.62, .62, .58)), (.5, (.5, .5, .46)), (.68, (.10, .10, .045)), (.9, (.05, .055, .025))); q = mix(F('MINIMUM', F('MAXIMUM', blue, 0), 1), mix(red, base, (.62, .02, .015)), (.01, .36, .85)); L(q, b.inputs['Base Color']); e = mix(F('MINIMUM', F('MAXIMUM', blue, 0), 1), (0, 0, 0), (.0, .28, .8)); L(e, b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = .35
    elif kind == 'angel':  # silver, four soft black bars, a breath of gold on the back
        s = F('ADD', x, F('MULTIPLY', wob, .35)); bar = 0
        for a, w in ((.80, .022), (.60, .035), (.36, .04), (.10, .03)): bar = F('MAXIMUM', F('SUBTRACT', 1, F('POWER', F('DIVIDE', F('ABSOLUTE', F('SUBTRACT', s, a)), w), 4)), bar)
        q = mix(F('MULTIPLY', F('MINIMUM', F('MAXIMUM', bar, 0), 1), .93), ramp(z, (.1, (.33, .33, .31)), (.6, (.30, .27, .20)), (.95, (.24, .13, .035))), (.012, .012, .014)); L(q, b.inputs['Base Color'])
    else:  # discus: turquoise worm lines on red-brown
        v = N('Mapping'); v.inputs['Scale'].default_value = (1.1, 3.4, 1); L(c.outputs[0], v.inputs[0]); w = N('TexNoise'); w.inputs['Scale'].default_value = 3.1; w.inputs['Detail'].default_value = 1; w.inputs['Distortion'].default_value = 1.2; L(v.outputs[0], w.inputs['Vector']); k = F('ABSOLUTE', F('SUBTRACT', F('FRACT', F('MULTIPLY', w.outputs[0], 8)), .5)); base = (.34, .035, .008) if kind == 'discus' else (.62, .15, .012); bars = F('MULTIPLY', F('POWER', F('ABSOLUTE', F('SINE', F('MULTIPLY', x, 15.7))), 10), .55); base = mix(bars, base, (.05, .012, .006)); q = mix(F('MINIMUM', F('MAXIMUM', F('MULTIPLY', F('SUBTRACT', k, .27), 14), 0), 1), base, (.02, .36, .46) if kind == 'discus' else (.75, .42, .10)); L(q, b.inputs['Base Color'])
    sc = N('Mapping'); sc.inputs['Scale'].default_value = {'neon': (26, 13, 1), 'angel': (46, 46, 1)}.get(kind, (44, 44, 1)); L(c.outputs[0], sc.inputs[0]); vo = N('TexVoronoi'); vo.inputs['Randomness'].default_value = .25; vo.inputs['Scale'].default_value = 1; L(sc.outputs[0], vo.inputs['Vector']); bu = N('Bump'); bu.inputs['Strength'].default_value = .35; bu.inputs['Distance'].default_value = .0006; L(vo.outputs['Distance'], bu.inputs['Height']); L(bu.outputs[0], b.inputs['Normal']); b.inputs['Metallic'].default_value = .22 if kind in ('neon', 'angel') else .04; b.inputs['Roughness'].default_value = .3; b.inputs['Coat Weight'].default_value = .6; b.inputs['Coat Roughness'].default_value = .1; return m
def finskin(kind, color, clear=.6):
    """A fin: fine rays, clear between them, clearer towards the edge."""
    if 'Fin' + kind in bpy.data.materials: return bpy.data.materials['Fin' + kind]
    m, t, b, L, N, F, ramp, mix = graph('Fin' + kind); c = N('UVMap'); p = N('SeparateXYZ'); L(c.outputs[0], p.inputs[0]); ray = F('POWER', F('ABSOLUTE', F('SINE', F('MULTIPLY', p.outputs[0], 38))), 5); a = F('MULTIPLY', F('ADD', clear, F('MULTIPLY', ray, .4)), F('SUBTRACT', 1.1, F('MULTIPLY', p.outputs[1], .55))); b.inputs['Base Color'].default_value = (*color, 1); b.inputs['Roughness'].default_value = .4; L(a, b.inputs['Alpha']); b.inputs['Subsurface Weight'].default_value = .0; q = N('BsdfTranslucent'); q.inputs[0].default_value = (*color, 1); o = t.nodes['Material Output']; x = N('MixShader'); x.inputs[0].default_value = .35; tr = N('BsdfTransparent'); y = N('MixShader'); L(a, y.inputs[0]); L(tr.outputs[0], y.inputs[1]); L(q.outputs[0], y.inputs[2]); L(b.outputs[0], x.inputs[1]); L(y.outputs[0], x.inputs[2]); L(x.outputs[0], o.inputs[0]); return m
SHAPES = {  # along the fish from tail root to nose: where, back, belly, half its thickness; all in parts of its length
 'neon': dict(P=((-.62, .045, .045, .018), (-.45, .065, .07, .03), (-.2, .10, .115, .05), (.05, .125, .14, .062), (.3, .12, .13, .064), (.5, .095, .10, .058), (.64, .06, .062, .042), (.715, .026, .026, .02)), eye=(.53, .02, .036), fin=(.55, .5, .47), tail=((-.60, .03), (-.80, .16), (-.96, .22), (-.85, .06), (-.80, 0), (-.85, -.06), (-.96, -.22), (-.80, -.16), (-.60, -.03)), fins=(((.06, .115), (-.02, .27), (-.10, .25), (-.13, .105)), ((-.05, -.125), (-.12, -.24), (-.42, -.13), (-.44, -.07)), ((.22, -.12), (.12, -.24), (.10, -.13)))),
 'angel': dict(P=((-.42, .06, .06, .014), (-.3, .16, .16, .03), (-.1, .31, .32, .055), (.12, .37, .38, .07), (.32, .30, .31, .07), (.48, .18, .18, .055), (.58, .09, .085, .036), (.64, .03, .03, .016)), eye=(.47, .05, .036), fin=(.62, .60, .55), tail=((-.41, .05), (-.60, .16), (-.92, .30), (-.80, .10), (-.78, 0), (-.80, -.10), (-.92, -.30), (-.60, -.16), (-.41, -.05)), fins=(((.22, .34), (.0, .62), (-.30, .98), (-.36, .92), (-.24, .50), (-.36, .10)), ((.10, -.36), (-.06, -.64), (-.36, -1.02), (-.42, -.95), (-.28, -.50), (-.36, -.10)), ((.30, -.31), (.20, -.66), (.02, -1.0), (.10, -.62), (.22, -.34)))),
 'discus': dict(P=((-.46, .10, .10, .016), (-.42, .20, .20, .022), (-.32, .355, .355, .036), (-.13, .475, .475, .052), (.06, .50, .50, .062), (.25, .445, .44, .066), (.40, .325, .31, .062), (.51, .19, .17, .048), (.585, .085, .075, .030), (.615, .03, .03, .015)), eye=(.40, .085, .048), fin=(.62, .22, .08), tail=((-.45, .08), (-.60, .17), (-.77, .22), (-.80, 0), (-.77, -.22), (-.60, -.17), (-.45, -.08)), fins=(((.32, .39), (.10, .62), (-.20, .67), (-.47, .47), (-.46, .13), (-.30, .35)), ((.16, -.46), (-.04, -.64), (-.26, -.64), (-.48, -.43), (-.45, -.13), (-.30, -.35)), ((.32, -.38), (.22, -.76), (.16, -.45))))}
SHAPES['sun'] = SHAPES['discus'] | dict(fin=(.75, .34, .06)); MODELS = {}
def smooth(P, n):
    """Points along a curve through P (Catmull-Rom)."""
    P = [np.array(p, float) for p in P]; Q = [2 * P[0] - P[1]] + P + [2 * P[-1] - P[-2]]; out = []
    for s in np.linspace(0, len(P) - 1 - 1e-6, n): i = int(s); f = s - i; a, b, c, d = Q[i:i + 4]; out.append(.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f * f + (3 * b - a - 3 * c + d) * f ** 3))
    return out
def fish_model(kind, bend, detail=1):
    """One fish a metre long, bent as it swims. Made once for each bend and used again."""
    if (kind, bend) in MODELS: return MODELS[kind, bend]
    S = SHAPES[kind]; way = lambda x: .13 * bend * (max(0, .35 - x) ** 1.7); O = []; nx, nr = 40, 28; ring = np.linspace(0, 2 * np.pi, nr, endpoint=False); K = smooth(S['P'], nx); V, F, UV = [], [], []
    zmax = max(q[1] for q in S['P']); zmin = max(q[2] for q in S['P'])
    for x, up, dn, w in K:
        for a in ring: s, c = math.sin(a), math.cos(a); z = s * (up if s > 0 else dn); e = abs(c) ** .8 * (1 if c > 0 else -1); V.append((x, way(x) + e * max(w, .002), z)); UV.append(((x + .65) / 1.35, (z + zmin) / (zmax + zmin)))
    F = [(i * nr + j, i * nr + (j + 1) % nr, (i + 1) * nr + (j + 1) % nr, (i + 1) * nr + j) for i in range(nx - 1) for j in range(nr)] + [tuple(range(nr))[::-1], tuple(range((nx - 1) * nr, nx * nr))]
    def add(name, V, F, UV, m, soft=True):
        o = mesh(name, V, F, m, soft); u = o.data.uv_layers.new(name='UVMap').data
        for l in o.data.loops: u[l.index].uv = UV[l.vertex_index]
        O.append(o); return o
    add('body', V, F, UV, skin(kind)); fm = finskin(kind, S['fin'])
    def fin(P, thick=0, side=None):
        """A fan from its root to its edge, wavy as silk in water."""
        n = len(P); e = smooth(P, 30); c0 = np.array(P[0], float); c1 = np.array(P[-1], float); V, UV, F = [], [], []; m_ = 7
        for i, q in enumerate(e):
            f = i / (len(e) - 1); root = c0 + (c1 - c0) * f
            for j in range(m_): g = j / (m_ - 1); x, z = root + (q - root) * g; y = way(x) + .012 * g * math.sin(9 * f + 4 * g + bend * 3) * (1 if side is None else 0) + (side or 0) * (.035 + .10 * g); V.append((x, y, z)); UV.append((f, g))
        F = [(i * m_ + j, (i + 1) * m_ + j, (i + 1) * m_ + j + 1, i * m_ + j + 1) for i in range(len(e) - 1) for j in range(m_ - 1)]; add('fin', V, F, UV, fm)
    fin(S['tail']); [fin(f) for f in S['fins']]
    for s in (-1, 1):
        fin(((.34, .0), (.20, .05), (.10, -.03), (.16, -.09), (.33, -.045)), side=s); ex, ez, er = S['eye']; w = next(q[3] for q in K if q[0] >= ex)
        for r_, off, m in ((er, .55, mat('EyeRing' + kind, dict(neon=(.35, .5, .55), angel=(.55, .3, .05)).get(kind, (.6, .04, .01)), .15, .6, coat=1.)), (er * .62, .78, mat('Pupil', (.003, .003, .004), .04, coat=1.))):
            n, k = 20, 8; V = [(ex + r_ * math.sin(b) * math.cos(a), way(ex) + s * (w * .80 + r_ * (.45 * math.cos(b)) + (off - .55) * er * .6), ez + r_ * math.sin(b) * math.sin(a)) for b in np.linspace(.05, math.pi / 2, k) for a in np.linspace(0, 2 * math.pi, n, endpoint=False)]; F = [(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j) for i in range(k - 1) for j in range(n)] + [tuple(range(n))]; add('eye', V, F, [(0, 0)] * len(V), m)
    [setattr(o, 'hide_render', True) for o in O]; kit.CARS[f'fish{kind}{bend}'] = O; MODELS[kind, bend] = O; return O  # kept with the cars, so that nothing clears them away
def fish(kind, x, y, z, long, turn, pitch=0, bend=0):
    M = Matrix.Translation((x, y, z)) @ Matrix.Rotation(R(turn), 4, 'Z') @ Matrix.Rotation(R(-pitch), 4, 'Y') @ Matrix.Scale(long / 1.5, 4)
    for o in fish_model(kind, bend): c = bpy.data.objects.new('fish', o.data); bpy.context.scene.collection.objects.link(c); c.matrix_world = M
def ripple_light(x, y, z, power, size, color=(.78, .93, 1), angle=60, to=(0, 0, -1)):
    """A lamp through moving water: a net of bright lines on whatever it falls on, and rays in the water."""
    spot(x, y, z, power, to, angle, color, .012); l = bpy.context.scene.collection.objects[-1].data; l.use_nodes = True; t = l.node_tree; L = t.links.new; N = lambda k: t.nodes.new('ShaderNode' + k); e = next(n for n in t.nodes if n.type == 'EMISSION'); c = N('TexCoord'); w = N('TexNoise'); w.inputs['Scale'].default_value = size * .8; L(c.outputs['Normal'], w.inputs['Vector']); a = N('VectorMath'); a.operation = 'MULTIPLY_ADD'; L(w.outputs[1], a.inputs[0]); a.inputs[1].default_value = (.25,) * 3; L(c.outputs['Normal'], a.inputs[2]); v = N('TexVoronoi'); v.feature = 'DISTANCE_TO_EDGE'; v.inputs['Scale'].default_value = size; L(a.outputs[0], v.inputs['Vector']); r = N('MapRange'); r.inputs['From Max'].default_value = .16; r.inputs['To Min'].default_value = 3.4; r.inputs['To Max'].default_value = .42; r.interpolation_type = 'SMOOTHERSTEP'; L(v.outputs[0], r.inputs[0]); L(r.outputs[0], e.inputs[1])
def many(name, x, y, z, turn, scale, tilt=(0, 0), part=None): prop(name, x, y, z, turn, scale, part, tilt)
def driftwood(root, r, u, way, thick, long, m):
    """One old root: a gnarled trunk that forks again and again, furrowed along its grain, thin crooked tips."""
    V, F = [], []
    def limb(p, d, w, l, deep):
        n = max(10, int(l / u * 60)); k = 20 if deep < 2 else 12; ph = 50 * r.random(); base = len(V); a = Vector((d.y, -d.x, .3)).normalized(); d = d.normalized(); kids = []
        for i in range(n):
            f = i / (n - 1); d = (d + Vector((mn.noise(Vector((ph, f * 5, 0))), mn.noise(Vector((ph, f * 5, 9))) * .55, mn.noise(Vector((ph, f * 5, 18))) * .8)) * .26 / (n / 14)).normalized(); d.y -= max(0, p.y - way[1]) * .4 - max(0, way[0] - p.y) * .4; d.z -= max(0, p.z - way[2]) * .9; d.normalize(); p = p + d * l / (n - 1); p.y = min(max(p.y, way[0]), way[1]); s_ = d.cross(a).normalized(); a = s_.cross(d).normalized(); w_ = w * (1 - .72 * f ** 1.2) * (1 + (.55 * max(0, 1 - f * 5) if deep == 0 else .25 * max(0, 1 - f * 6))) * (1 + .22 * mn.noise(Vector((ph, f * 7, 4))))
            if i == n - 1: w_ *= .3
            for j in range(k): t = 6.28318 * j / k; q = 1 + .34 * mn.noise(Vector((math.cos(t) * 1.7 + ph, math.sin(t) * 1.7, f * 2.2 * l / u))) + .13 * mn.noise(Vector((math.cos(t) * 5 + ph, math.sin(t) * 5, f * 5 * l / u))); V.append(tuple(p + (a * math.cos(t) + s_ * math.sin(t)) * w_ * q))
            if deep < 3 and f > .22: kids.append((p.copy(), d.copy(), w_, f))
        F.extend((base + i * k + j, base + i * k + (j + 1) % k, base + (i + 1) * k + (j + 1) % k, base + (i + 1) * k + j) for i in range(n - 1) for j in range(k)); F.append(tuple(range(base + (n - 1) * k, base + n * k)))
        for q in range((4, 3, 2, 0)[deep]):
            if kids: P, D, W_, f = kids[int((q + .2 + .6 * r.random()) / (4, 3, 2, 1)[deep] * len(kids))]; e = Vector((r.gauss(0, 1), r.gauss(0, .45), r.gauss(.25, .7))).normalized(); limb(P - D * W_ * .5, D * .75 + e * .8, W_ * (.55 + .2 * r.random()), l * (.42 + .28 * r.random()), deep + 1)
    for d, w, l in thick: limb(Vector(root), Vector(d), w * u, l * u * long, 0)
    mesh('driftwood', V, F, m, True)
def tank(x0, x1, y0, y1, z0, z1, seed=7, full=1.):
    """Water, ground, wood, stones, plants, fish and light. y0: the glass."""
    r = random.Random(seed); W, D, H = x1 - x0, y1 - y0, z1 - z0; cx, u = (x0 + x1) / 2, H / 1.7; bk = mat('TankBlack', (.008, .008, .009), .35, coat=.4)
    deep, t, b, L, N, F, ramp, mix = graph('Deep'); g = N('NewGeometry'); p = N('SeparateXYZ'); L(g.outputs['Position'], p.inputs[0]); e = ramp(F('DIVIDE', F('SUBTRACT', p.outputs[2], z0), H), (0, (.001, .005, .008)), (.55, (.002, .015, .024)), (1, (.008, .06, .085))); L(e, b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = .9; b.inputs['Base Color'].default_value = (.002, .009, .014, 1); b.inputs['Roughness'].default_value = .6; box(x0, x1, y1 - .01, y1, z0, z1, deep, 0); [box(x, x + .01, y0, y1, z0, z1, deep, 0) for x in (x0, x1 - .01)]
    # the ground rises to the back in soft dunes
    slope = lambda x, y: z0 + u * (.012 + .30 * ((y - y0) / D) ** 1.3 + .10 * math.exp(-((x - x0 - W * .30) / (.20 * W)) ** 2) * ((y - y0) / D) + .012 * math.sin(x * 9 / u) * math.sin(y * 13 / u) + .006 * mn.noise(Vector((x * 14, y * 14, 0)))); nx, ny = 180, 40; V = [(x, y, slope(x, y)) for y in np.linspace(y0 + .004, y1, ny) for x in np.linspace(x0, x1, nx)]; mesh('ground', V, [(j * nx + i, j * nx + i + 1, (j + 1) * nx + i + 1, (j + 1) * nx + i) for j in range(ny - 1) for i in range(nx - 1)], mat('TankSand', (.62, .52, .38), .95, scan='dense_sand', size=.55, dull=.8, tint=(1.05, .95, .80), relief=.8), True); box(x0, x1, y0 + .003, y0 + .004, z0, z0 + .05 * u, mat('TankSand'), 0)
    place = lambda n, fx, fy, up, turn, s, tilt=(0, 0), part=None: many(n, x0 + W * fx, y0 + D * fy, slope(x0 + W * fx, y0 + D * fy) + up * u, turn, s * u, tilt, part)
    # wood that reaches out from the left, a second smaller piece at the right; stones at their feet
    wood = mat('Driftwood', (.12, .07, .04), .8, scan='bark_willow', size=.5, dull=.75, tint=(1.0, .74, .52), relief=.8); lim = (y0 + .10 * D, y0 + .72 * D, z0 + .80 * H)
    for fx, fy, k, limbs in ((.27, .52, 1., (((1, -.15, .75), .085, 1.25), ((-.45, .1, 1), .070, .85), ((.35, -.3, 1.), .060, 1.0), ((-1, -.3, .3), .05, .55))), (.86, .5, .62, (((-1, -.1, .8), .075, 1.1), ((.3, .1, 1), .06, .85), ((-.7, -.4, .25), .05, .7)))): x, y = x0 + W * fx, y0 + D * fy; driftwood((x, y, slope(x, y) - .02 * u), r, u, lim, limbs, k, wood)
    for i in range(26 if full else 10):
        side = r.random() < .68; fx = (.28 if side else .82) + (.13 if side else .08) * r.gauss(0, 1); fy = .25 + .6 * r.random(); place(r.choice(('rock_moss_set_01', 'rock_moss_set_02')), min(.97, max(.03, fx)), fy, -.03, 360 * r.random(), .10 + .20 * r.random() ** 2, part=r.randrange(5))
    # plants: ferns on wood and stones, a wood of stems at the back, a lawn in front that leaves a path of sand
    for i in range(int(80 * full)): a = r.random() < .66; fx = min(.98, max(.02, (.27 if a else .83) + (.12 if a else .07) * r.gauss(0, 1))); place('fern_02', fx, .3 + .6 * r.random(), .02 + .22 * r.random() * a, 360 * r.random(), .16 + .22 * r.random(), (30 * (r.random() - .5), 30 * (r.random() - .5)), r.randrange(4))
    for i in range(int(130 * full)):
        fx = .015 + .97 * r.random(); lane = abs(fx - .60) < .10
        if lane and r.random() < .75: continue
        place('shrub_04' if r.random() < .5 else 'fern_02', fx, .80 + .17 * r.random(), -.02, 360 * r.random(), (.45 + .5 * r.random()) * (.55 if .45 < fx < .75 else 1.), (16 * (r.random() - .5), 0), r.randrange(4))
    lawn(x0, x1, y0, y1, slope, u, r, int(42000 * full)); stems(x0, x1, y0, y1, slope, u, r, int(120 * full))
    # fish: a shoal of neons that all go one way, a few angels, discus, and one big silver one behind
    sx, sz = x0 + W * .60, z0 + H * .56
    for i in range(int(74 * full)): a, q = 2 * math.pi * r.random(), abs(r.gauss(0, .55)); fish('neon', sx + W * .19 * q * math.cos(a), y0 + D * (.2 + .5 * r.random()), sz + H * .15 * q * math.sin(a) + .06 * u * math.sin(a * 2), .080 * u * (.85 + .35 * r.random()), 180 + r.gauss(0, 13), r.gauss(0, 7), r.choice((-1, -.4, .4, 1)))
    for i, (fx, fy, fz, l, turn, bd) in enumerate(((.16, .30, .66, .21, 12, .5), (.235, .42, .78, .17, -8, -.5), (.42, .32, .73, .19, 170, .5), (.90, .4, .62, .2, 195, -.5), (.80, .55, .80, .16, 160, .5))): fish('angel', x0 + W * fx, y0 + D * fy, z0 + H * fz, l * u, turn, 4 - 3 * i, bd)
    for i, (k, fx, fy, fz, l, turn, bd) in enumerate((('discus', .655, .30, .24, .20, 8, .4), ('sun', .74, .16, .36, .19, 172, -.4), ('discus', .565, .18, .47, .17, 25, .4), ('sun', .52, .70, .27, .17, 15, .4))): fish(k, x0 + W * fx, y0 + D * fy, z0 + H * fz, l * u, turn, 0, bd)
    big = f'{SCANS}/models/BarramundiFish/BarramundiFish.glb'
    if os.path.exists(big):
        if 'big' not in kit.CARS: was = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=big); kit.CARS['big'] = [o for o in bpy.data.objects if o not in was]; [setattr(o, 'hide_render', True) for o in kit.CARS['big']]; bpy.context.view_layer.update()
        for fx, fy, fz, l, turn in ((.52, .70, .82, .36, 96), (.70, .75, .74, .32, 84), (.12, .72, .86, .33, 262)):
            for o in kit.CARS['big']:
                if o.type == 'MESH': c = bpy.data.objects.new('fish', o.data); bpy.context.scene.collection.objects.link(c); size = max(o.dimensions); c.matrix_world = Matrix.Translation((x0 + W * fx, y0 + D * fy, z0 + H * fz)) @ Matrix.Rotation(R(turn), 4, 'Z') @ Matrix.Scale(.8 * l * u / size, 4) @ o.matrix_world
    bub = mat('Bubble', (.7, .9, .95), .02, alpha=.35, spec=1.); f = .945
    for i in range(70): z = z0 + H * (.18 + .8 * r.random()); s = (.0025 + .004 * r.random()) * u * (.7 + z - z0); a = 6.28 * r.random(); w = .012 * u; bpy_ball(x0 + W * f + w * math.cos(a) * 2 * r.random(), y0 + D * .5 + w * math.sin(a), z, s, bub)
    # the top of the water, the lamps over it, a little blue in the water so that it has depth
    box(x0, x1, y0, y1, z1 - .012, z1 - .01, water('TankTop', (.3, .6, .66), .12, .25, glow=(.35, .8, .9), power=.14), 0)
    for i in range(3): ripple_light(x0 + W * (.2 + .3 * i), y0 + D * .42, z1 + .55 * u, 125 * u * u * W / 4.2, 17, to=(.10 * (1 - i), .05, -1), angle=74)
    lamp(cx, y0 + D * .35, z1 - .03, W * .96, D * .5, 7 * u * W, (.80, .95, 1)); lamp(cx, y0 - .0 + .03, z1 - .05, W * .96, .05, 9 * u * W, (.85, .95, 1), (0, .75, -1))
    v = bpy.data.materials.new('WaterDepth'); v.use_nodes = True; q = v.node_tree; q.nodes.clear(); o = q.nodes.new('ShaderNodeOutputMaterial'); s = q.nodes.new('ShaderNodeVolumeScatter'); s.inputs[0].default_value = (.45, .82, .9, 1); s.inputs['Density'].default_value = .07 / u; s.inputs['Anisotropy'].default_value = .55; q.links.new(s.outputs[0], o.inputs['Volume']); box(x0, x1, y0 + .002, y1, z0, z1 - .02, v, 0)
    mesh('front', [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], [(0, 1, 2, 3)], glass('TankGlass', (.93, .985, .97)))
def bpy_ball(x, y, z, r, m):
    if 'ball' not in kit.CARS: bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=10, radius=1); o = bpy.context.object; o.data.shade_smooth(); o.data.materials.append(m); o.hide_render = True; kit.CARS['ball'] = [o]
    c = bpy.data.objects.new('ball', kit.CARS['ball'][0].data); bpy.context.scene.collection.objects.link(c); c.matrix_world = Matrix.Translation((x, y, z)) @ Matrix.Diagonal((r, r, r * .8, 1))
def lawn(x0, x1, y0, y1, slope, u, r, n):
    """A low lawn of water grass as one mesh, thick at the sides, thinning out into a path of bare sand."""
    g, t, b, L, N, F, ramp, mix = graph('WaterGrass'); c = N('UVMap'); p = N('SeparateXYZ'); L(c.outputs[0], p.inputs[0]); L(mix(p.outputs[1], mix(p.outputs[0], (.018, .055, .006), (.045, .10, .010)), mix(p.outputs[0], (.10, .26, .02), (.22, .36, .05))), b.inputs['Base Color']); b.inputs['Roughness'].default_value = .5; b.inputs['Transmission Weight'].default_value = 0; V, Fc, UV = [], [], []; W, D = x1 - x0, y1 - y0
    while n > 0:
        n -= 1; fx, fy = r.random(), .02 + .80 * r.random(); path = abs(fx - .60 - .10 * math.sin(fy * 3)) / .11
        if path < 1 and r.random() > path ** 3: continue
        if mn.noise(Vector((fx * 7, fy * 4, 3))) < -.32: continue
        x, y = x0 + W * fx, y0 + D * fy; z = slope(x, y) - .002; h = u * (.022 + .035 * r.random() + .05 * fy); a = 6.283 * r.random(); lean = h * (.25 + .5 * r.random()); w = .0013 * u; dx, dy = math.cos(a), math.sin(a); tone = r.random(); j = len(V)
        for k in range(4): f = k / 3; q = w * (1 - .85 * f * f); px, py, pz = x + dx * lean * f * f, y + dy * lean * f * f, z + h * f; V += [(px - dy * q, py + dx * q, pz), (px + dy * q, py - dx * q, pz)]; UV += [(tone, f)] * 2
        Fc += [(j + 2 * k, j + 2 * k + 1, j + 2 * k + 3, j + 2 * k + 2) for k in range(3)]
    o = mesh('lawn', V, Fc, g, True); q = o.data.uv_layers.new(name='UVMap').data
    for l in o.data.loops: q[l.index].uv = UV[l.vertex_index]
def stems(x0, x1, y0, y1, slope, u, r, n):
    """Tall water plants at the back: ribbons of vallisneria that bend under the surface, and red-leaved stems."""
    M = {}
    for name, a, c in (('Ribbon', (.02, .075, .012), (.13, .30, .04)), ('RedStem', (.16, .018, .012), (.52, .085, .04))): g, t, b, L, N, F, ramp, mix = graph(name); p = N('SeparateXYZ'); k = N('UVMap'); L(k.outputs[0], p.inputs[0]); L(mix(p.outputs[1], a, c), b.inputs['Base Color']); b.inputs['Roughness'].default_value = .35; b.inputs['Coat Weight'].default_value = .2; M[name] = g
    W, D = x1 - x0, y1 - y0; Q = {k: ([], [], []) for k in M}
    for i in range(n):
        fx = .02 + .96 * r.random()
        if .47 < fx < .73: continue
        x, y = x0 + W * fx, y0 + D * (.78 + .18 * r.random()); z = slope(x, y); red = .10 < fx < .20 or .74 < fx < .80
        if not red:
            V, F, UV = Q['Ribbon']
            for _ in range(9):
                h = u * (.7 + .85 * r.random()); a = 6.283 * r.random(); w = u * (.006 + .004 * r.random()); px, py = x + .03 * u * math.cos(a), y + .03 * u * math.sin(a); j = len(V); ph = 6.28 * r.random(); m = 22
                for k in range(m): f = k / (m - 1); zz = min(h * f, 1.36 * u) ; over = max(0, h * f - 1.36 * u); sway = .05 * u * math.sin(ph + 3.2 * f) * f + over * .9 + .16 * u * f * f; qx = px + sway; V += [(qx, py - w, z + zz - .06 * over), (qx + .3 * w, py + w, z + zz - .06 * over)]; UV += [(0, f)] * 2
                F += [(j + 2 * k, j + 2 * k + 1, j + 2 * k + 3, j + 2 * k + 2) for k in range(m - 1)]
        else:
            V, F, UV = Q['RedStem']
            for _ in range(6):
                h = u * (.45 + .45 * r.random()); px, py = x + .06 * u * r.gauss(0, 1), y + .03 * u * r.gauss(0, 1); ph = 6.28 * r.random(); m = 40
                j = len(V)
                for k in range(16): f = k / 15; qx = px + .03 * u * math.sin(ph + 2 * f); V += [(qx - .003 * u, py, z + h * f), (qx + .003 * u, py, z + h * f)]; UV += [(0, .3)] * 2
                F += [(j + 2 * q, j + 2 * q + 1, j + 2 * q + 3, j + 2 * q + 2) for q in range(15)]
                for k in range(m):
                    f = (k + 1) / m; qx, qz = px + .03 * u * math.sin(ph + 2 * f), z + h * f; s = (.7 + .6 * r.random()) * u * (.075 * (1 - .4 * f) + .014) * (.7 if k > m - 4 else 1)
                    for e in range(4):
                        a = ph + k * .8 + e * 1.571 + .5 * r.random(); dx, dy = math.cos(a), math.sin(a); j = len(V)
                        for g_, w_, up in ((0, .1, 0), (.35, .30, .10), (.75, .24, .06), (1, .0, -.12)): V += [(qx + dx * s * g_ - dy * s * w_, py + dy * s * g_ + dx * s * w_, qz + s * (up + .22 * g_)), (qx + dx * s * g_ + dy * s * w_, py + dy * s * g_ - dx * s * w_, qz + s * (up + .22 * g_))]; UV += [(0, .25 + .75 * f)] * 2
                        F += [(j + 2 * q, j + 2 * q + 1, j + 2 * q + 3, j + 2 * q + 2) for q in range(3)]
    for k, (V, F, UV) in Q.items():
        if V:
            o = mesh(k, V, F, M[k], True); q = o.data.uv_layers.new(name='UVMap').data
            for l in o.data.loops: q[l.index].uv = UV[l.vertex_index]
if __name__ == '__main__':
    opt = dict(width=1600, rays=128); [opt.__setitem__(k, float(v)) for k, v in (a.split('=') for a in sys.argv[2:])]; fresh(); w = bpy.data.worlds.new('w'); bpy.context.scene.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[1].default_value = .02
    bk = mat('Black', (.012, .012, .013), .4, .5); wall = slabs('Stone'); box(-4, 4, -6, 0, -.1, 0, mat('Limestone', (.55, .51, .45), .3, scan='marble_01', size=3., dull=.5, mix=(.10, .24), relief=.1), 0); X, Z0, Z1 = 2.1, .62, 2.22
    [box(*q, wall, 0) for q in ((-4, 4, 0, .8, 0, Z0), (-4, 4, 0, .8, Z1, 2.9), (-4, -X, 0, .8, Z0, Z1), (X, 4, 0, .8, Z0, Z1))]; [box(*q, bk, .003) for q in ((-X - .03, X + .03, -.012, .02, Z0 - .03, Z0), (-X - .03, X + .03, -.012, .02, Z1, Z1 + .03), (-X - .03, -X, -.012, .02, Z0, Z1), (X, X + .03, -.012, .02, Z0, Z1))]; box(-4, 4, -6, .8, 2.9, 3, mat('DarkPanel', (.022, .022, .024), .55), 0)
    tank(-X, X, .02, .78, Z0, Z1); lamp(0, -.14, 2.88, 7, .06, 26, (1, .72, .44), (0, .1, -1)); prop('mid_century_lounge_chair', -1.95, -1.75, 0, 145) if opt.get('chair', 1) else None; W = int(opt['width']); picture(sys.argv[1], (opt.get('x', .35), opt.get('y', -3.4), opt.get('z', 1.38)), (opt.get('tx', 0), 0, opt.get('tz', 1.36)), opt.get('lens', 25), (W, W * 9 // 16), int(opt['rays']), opt.get('expo', .5), bounces=8, texture=1024)
