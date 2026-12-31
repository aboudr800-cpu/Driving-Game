"""Everything that grows round the houses, made as whole meshes so that thousands of leaves stay light: mown lawn, clipped hedges and box balls, agaves, cactus, bamboo, a red maple, moss, raked gravel, and pool water over mosaic."""
from kit import *; import aquarium
g_ = np.random.default_rng(12)
def green(name, low, high, rough=.5, through=.35):
    """A leaf: every one its own shade, lit through from behind."""
    if name in bpy.data.materials: return bpy.data.materials[name]
    m, t, b, L, N, F, ramp, mix = aquarium.graph(name); c = N('UVMap'); p = N('SeparateXYZ'); L(c.outputs[0], p.inputs[0]); q = mix(F('ADD', F('MULTIPLY', p.outputs[0], .65), F('MULTIPLY', p.outputs[1], .35)), low, high); L(q, b.inputs['Base Color']); b.inputs['Roughness'].default_value = rough; x = N('MixShader'); x.inputs[0].default_value = through; y = N('BsdfTranslucent'); L(q, y.inputs[0]); o = t.nodes['Material Output']; L(b.outputs[0], x.inputs[1]); L(y.outputs[0], x.inputs[2]); L(x.outputs[0], o.inputs[0]); return m
def sheet(name, V, F, UV, m, soft=True):
    """A mesh of many equal pieces, straight from arrays."""
    d = bpy.data.meshes.new(name); V, F, UV = np.asarray(V, 'f4'), np.asarray(F, 'i4'), np.asarray(UV, 'f4'); k = F.shape[1]; d.vertices.add(len(V)); d.vertices.foreach_set('co', V.ravel()); d.loops.add(F.size); d.loops.foreach_set('vertex_index', F.ravel()); d.polygons.add(len(F)); d.polygons.foreach_set('loop_start', np.arange(0, F.size, k)); d.update(calc_edges=True); u = d.uv_layers.new(name='UVMap'); u.data.foreach_set('uv', UV[F.ravel()].ravel()); d.materials.append(m)
    if soft: d.shade_smooth()
    o = bpy.data.objects.new(name, d); bpy.context.scene.collection.objects.link(o); return o
def blades(x, y, z, h, w, m, lean=.5, rows=3):
    """One blade of grass at every point."""
    n = len(x); a = g_.random(n) * 6.283; dx, dy = np.cos(a), np.sin(a); l = h * lean * (.4 + g_.random(n)); tone = g_.random(n); V, UV = [], []
    for k in range(rows + 1):
        f = k / rows; q = w * (1 - .88 * f * f); px, py, pz = x + dx * l * f * f, y + dy * l * f * f, z + h * f
        for s in (-1, 1): V.append(np.stack([px - s * dy * q, py + s * dx * q, pz], -1)); UV.append(np.stack([tone, np.full(n, f)], -1))
    V = np.stack(V, 1).reshape(-1, 3); UV = np.stack(UV, 1).reshape(-1, 2); b = np.arange(n)[:, None] * (rows + 1) * 2; F = np.concatenate([b + np.array([[2 * k, 2 * k + 1, 2 * k + 3, 2 * k + 2]]) for k in range(rows)]); return sheet('blades', V, F, UV, m)
GRASS = lambda: green('Turf', (.05, .115, .014), (.17, .31, .04))
def turf(x0, x1, y0, y1, many=9000, high=.05, holes=(), near=None, land=None):
    """Mown lawn: `many` blades on a square metre close by, fewer far off. holes: places without (x0 x1 y0 y1)."""
    n = int((x1 - x0) * (y1 - y0) * many); x, y = x0 + (x1 - x0) * g_.random(n), y0 + (y1 - y0) * g_.random(n); ok = np.ones(n, bool)
    if near is not None: ok &= g_.random(n) < np.clip(1.25 - (y - near) / 14, .3, 1)
    for a, b, c, d in holes: ok &= ~((x > a) & (x < b) & (y > c) & (y < d))
    x, y = x[ok], y[ok]; z = land(x, y) if land else 0 * x; h = high * (.55 + .6 * g_.random(len(x))); blades(x, y, z, h, .0022 + .0012 * g_.random(len(x)), GRASS())
def leaves(P, D, size, m, shape=.42):
    """A pointed, folded leaf at every point P, turned towards D with some disorder."""
    n = len(P); D = D + g_.normal(0, .55, (n, 3)); D /= np.linalg.norm(D, axis=1, keepdims=True) + 1e-9; T = np.cross(D, g_.normal(0, 1, (n, 3))); T /= np.linalg.norm(T, axis=1, keepdims=True) + 1e-9; S = np.cross(D, T); s = (size * (.6 + .8 * g_.random(n)))[:, None]; tone = g_.random(n); V = np.stack([P, P + T * s * .45 + S * s * shape * .5 - D * s * .06, P + T * s, P + T * s * .45 - S * s * shape * .5 - D * s * .06], 1).reshape(-1, 3); UV = np.stack([np.stack([tone, np.full(n, f)], -1) for f in (0, .5, 1, .5)], 1).reshape(-1, 2); b = np.arange(n)[:, None] * 4; return sheet('leaves', V, b + np.array([[0, 1, 2, 3]]), UV, m, False)
BOX = lambda: green('BoxLeaf', (.03, .075, .012), (.12, .23, .03), .4, .25)
def hedge(x0, x1, y0, y1, z1, z0=0., many=5200, size=.034):
    """A clipped hedge: dark inside, thick with small leaves at every face."""
    box(x0 + .05, x1 - .05, y0 + .05, y1 - .05, z0, z1 - .05, mat('HedgeDark', (.008, .014, .004), 1), 0); P, D = [], []; a, b, h = x1 - x0, y1 - y0, z1 - z0
    for area, axis, at in ((b * h, 0, x0), (b * h, 0, x1), (a * h, 1, y0), (a * b, 2, z1)): n = int(area * many); q = np.stack([x0 + a * g_.random(n), y0 + b * g_.random(n), z0 + h * g_.random(n)], -1); d = np.zeros((n, 3)); s = 1 if at in (x1, z1) and axis != 1 else -1; d[:, axis] = s; q[:, axis] = at - s * .07 * g_.random(n) ** 1.5 + .012 * np.sin(q[:, (axis + 1) % 3] * 9) * np.cos(q[:, (axis + 2) % 3] * 7); P.append(q); D.append(d)
    leaves(np.concatenate(P), np.concatenate(D), size, BOX())
def ball(x, y, r, z=None, many=9000, m=None, size=.03):
    """A clipped ball of box."""
    n = int(many * r * r * 7); d = g_.normal(0, 1, (n, 3)); d /= np.linalg.norm(d, axis=1, keepdims=True); c = np.array([x, y, r * .82 if z is None else z]); p = c + d * (r * (1 - .10 * g_.random(n) ** 1.5))[:, None]; k = p[:, 2] > 0; leaves(p[k], d[k], size, m or BOX()); bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=r * .88, location=c); bpy.context.object.data.materials.append(mat('HedgeDark', (.008, .014, .004), 1))
def agave(x, y, s=.5, turn=0, m=None, z=0, n=34):
    """A rosette of thick, grooved, pointed leaves."""
    m = m or green('Agave', (.06, .115, .09), (.20, .29, .235), .5, .05); V, F, UV = [], [], []; r = random.Random(int(x * 97 + y * 31)); K = 12
    for i in range(n):
        a = turn + i * 2.39996; f = i / (n - 1); up = .12 + 1.32 * f ** .8; l = s * (1.05 - .35 * f) * (.9 + .2 * r.random()); w = s * .135 * (1 - .35 * f); j = len(V); tone = .3 + .6 * r.random(); px, pz = s * .05 * (1 - f), z + s * .07; ca, sa = math.cos(a), math.sin(a)
        for k in range(K):
            q = k / (K - 1); e = up - .55 * q * (1 - f * .7) + .5 * q * q * (1 - f * .5); px += math.cos(e) * l / K; pz += math.sin(e) * l / K; b = w * (.62 + 1.1 * q - .55 * q * q) * (1 - q ** 3.2) + .001
            for c, d in ((-1, .30), (-.55, .02), (0, -.06), (.55, .02), (1, .30)): V.append((x + ca * (px - math.sin(e) * d * b) - sa * c * b, y + sa * (px - math.sin(e) * d * b) + ca * c * b, pz + math.cos(e) * d * b)); UV.append((tone, q))
        F += [(j + k * 5 + c, j + k * 5 + c + 1, j + k * 5 + c + 6, j + k * 5 + c + 5) for k in range(K - 1) for c in range(4)]
    sheet('agave', V, F, UV, m)
def cactus(x, y, r, h, ribs=22, m=None, z=0):
    """Ribbed: a round golden barrel (h about 2 r) or a tall column; tufts of spines along every rib."""
    m = m or green('Cactus', (.035, .085, .03), (.09, .17, .06), .5, 0.); n, k = ribs * 6, 34; V, F, UV, P, D = [], [], [], [], []
    for i in range(k):
        f = i / (k - 1); tall = h > 3 * r; q = min(1, math.sqrt(max(0, 1 - max(0, (f * h - (h - r)) / r) ** 2))) if tall else math.sin(math.pi * (.10 + .895 * f)) ** .72; zz = z + (h * f if tall else h * .5 * (1 - math.cos(math.pi * f)) * .98)
        for j in range(n):
            a = 6.28318 * j / n; c = abs(math.sin(a * ribs / 2)) ** .8; w = r * q * (1 - .17 * c); V.append((x + w * math.cos(a), y + w * math.sin(a), zz)); UV.append((.75 - .6 * c, .3))
            if j % 6 == 0 and i % (1 if not tall else 1) == 0 and i > 1: P += [V[-1]] * 7; D += [(math.cos(a) * max(q, .2), math.sin(a) * max(q, .2), .25 + (f if not tall else 0) * .8)] * 7
    F = [(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j) for i in range(k - 1) for j in range(n)]; sheet('cactus', V, F, UV, m); P, D = np.array(P), np.array(D); D = D + g_.normal(0, .5, D.shape); D /= np.linalg.norm(D, axis=1, keepdims=True); S = np.cross(D, (0, 0, 1.)) * .0011; T = P + D * (.022 + .022 * g_.random(len(P)))[:, None]; V = np.stack([P - S, P + S, T], 1).reshape(-1, 3); sheet('spines', V, np.arange(len(V)).reshape(-1, 3), np.zeros((len(V), 2)), mat('Spine', (.62, .46, .20), .5), False)
def bamboo(x0, x1, y0, y1, n, high=4.):
    """Canes with their knots, and hanging sprays of narrow leaves."""
    r = random.Random(8); m = mat('Cane', (.13, .19, .035), .35, coat=.3); V, F, P = [], [], []
    for _ in range(n):
        x, y, h, w = x0 + (x1 - x0) * r.random(), y0 + (y1 - y0) * r.random(), high * (.75 + .4 * r.random()), .016 + .014 * r.random(); lx, ly = .10 * r.gauss(0, 1), .10 * r.gauss(0, 1); j = len(V); rows = []; knots = int(h / .27)
        for i in range(knots): rows += [(i * .27, 1), (i * .27 + .245, .97), (i * .27 + .255, 1.16), (i * .27 + .265, 1.16)]
        for z, q in rows: f = z / h; V += [(x + lx * f * f * h + w * q * (1 - .5 * f) * math.cos(a), y + ly * f * f * h + w * q * (1 - .5 * f) * math.sin(a), z) for a in np.linspace(0, 6.283, 9)[:-1]]
        F += [(j + i * 8 + k, j + i * 8 + (k + 1) % 8, j + (i + 1) * 8 + (k + 1) % 8, j + (i + 1) * 8 + k) for i in range(len(rows) - 1) for k in range(8)]
        for i in range(2, knots):
            f = i * .27 / h
            for _ in range(3): a = 6.283 * r.random(); l = .5 * r.random() + .1; P += [(x + lx * f * f * h + math.cos(a) * l * q, y + ly * f * f * h + math.sin(a) * l * q, i * .27 + .18 * l - .25 * l * q * q) for q in np.random.default_rng(i).random(16)]
    mesh('canes', V, F, m, True); P = np.array(P); leaves(P + g_.normal(0, .03, P.shape), np.tile((0, 0, 1.), (len(P), 1)), .13, green('BambooLeaf', (.035, .085, .012), (.14, .24, .035)), .17)
def tree(x, y, s, m, bark=None, seed=3, many=26000, size=.075, z=0, shape=.75):
    """A small garden tree, a maple by default: a forked trunk and layered clouds of leaves round its twigs."""
    r = random.Random(seed); was = set(bpy.data.objects); aquarium.driftwood((x, y, z - .05), r, s, (y - 1.6 * s, y + 1.6 * s, z + 2.15 * s), (((.25, .05, 1), .060, 1.7), ((-.6, .2, 1), .045, 1.35), ((.75, -.3, .9), .040, 1.3), ((-.3, -.45, 1), .035, 1.2)), 1., bark or mat('MapleBark', (.12, .09, .07), .9, scan='bark_willow', size=.6, dull=.4, tint=(.8, .72, .66), relief=.6)); o = next(o for o in bpy.data.objects if o not in was); V = np.empty(len(o.data.vertices) * 3, 'f4'); o.data.vertices.foreach_get('co', V); V = V.reshape(-1, 3); T = V[V[:, 2] > z + .95 * s]; P = T[g_.integers(0, len(T), many)] + g_.normal(0, 1, (many, 3)) * (.17 * s, .17 * s, .055 * s); leaves(P, np.tile((0, 0, 1.), (many, 1)), size * s, m, shape); return o
def land(x0, x1, y0, y1, height, m, n=(500, 300)):
    """Ground as a grid of heights."""
    X, Y = np.meshgrid(np.linspace(x0, x1, n[0]), np.linspace(y0, y1, n[1])); V = np.stack([X, Y, height(X, Y)], -1).reshape(-1, 3); i, j = np.meshgrid(np.arange(n[1] - 1), np.arange(n[0] - 1), indexing='ij'); k = (i * n[0] + j).ravel(); return sheet('land', V, np.stack([k, k + 1, k + n[0] + 1, k + n[0]], -1), np.zeros((len(V), 2)), m)
def pebbles(x0, x1, y0, y1, n, size, m, holes=()):
    """Loose stones, every one a small flattened lump."""
    x, y = x0 + (x1 - x0) * g_.random(n), y0 + (y1 - y0) * g_.random(n); ok = np.ones(n, bool)
    for a, b, c, d in holes: ok &= ~((x > a) & (x < b) & (y > c) & (y < d))
    x, y = x[ok], y[ok]; n = len(x); s = size * (.5 + g_.random(n) ** 2 * 1.1); a = g_.random(n) * 6.283; k = 7; V, UV = [], []; tone = g_.random(n); sx = .75 + .5 * g_.random(n)
    for h, w in ((0, .85), (.38, 1.), (.72, .62)):
        for j in range(k): t = 6.28318 * j / k; q = s * w * (.88 + .24 * g_.random(n)); u, v = np.cos(t) * q * sx, np.sin(t) * q; V.append(np.stack([x + u * np.cos(a) - v * np.sin(a), y + u * np.sin(a) + v * np.cos(a), s * h * .75], -1)); UV.append(np.stack([tone, tone], -1))
    V = np.stack(V, 1).reshape(-1, 3); UV = np.stack(UV, 1).reshape(-1, 2); b = np.arange(n)[:, None] * 3 * k; q = [[i * k + j, i * k + (j + 1) % k, (i + 1) * k + (j + 1) % k, (i + 1) * k + j] for i in range(2) for j in range(k)]; F = np.concatenate([b + np.array([e]) for e in q] + [b + np.array([[2 * k, 2 * k + 2, 2 * k + 4, 2 * k + 5]]), b + np.array([[2 * k, 2 * k + 1, 2 * k + 2, 2 * k + 2]])[:, [0, 1, 2, 3]] * 1]) if False else np.concatenate([b + np.array([e]) for e in q] + [b + 2 * k + np.array([[0, 1, 2, 3]]), b + 2 * k + np.array([[0, 3, 4, 5]])]); return sheet('pebbles', V, F, UV, m)
PEB = lambda: green('Pebble', (.16, .135, .105), (.50, .45, .38), .85, 0.)
def mosaic(name, a, b_, size=.05, power=0., glow=None):
    """Small glass tiles, every one a little different."""
    m, t, b, L, N, F, ramp, mix = aquarium.graph(name); g = N('NewGeometry'); s = N('VectorMath'); s.operation = 'ADD'; s.inputs[1].default_value = (.013,) * 3; L(g.outputs['Position'], s.inputs[0]); p = N('SeparateXYZ'); L(s.outputs[0], p.inputs[0]); q = [F('DIVIDE', p.outputs[i], size) for i in range(3)]; c = N('CombineXYZ'); [L(F('FLOOR', q[i]), c.inputs[i]) for i in range(3)]; w = N('TexWhiteNoise'); L(c.outputs[0], w.inputs[0]); n = N('SeparateXYZ'); L(g.outputs['Normal'], n.inputs[0]); gap = 0
    for i in range(3): line = F('GREATER_THAN', F('ABSOLUTE', F('SUBTRACT', F('FRACT', q[i]), .5)), .465); gap = F('MAXIMUM', gap, F('MULTIPLY', line, F('LESS_THAN', F('ABSOLUTE', n.outputs[i]), .5)))
    L(mix(F('MULTIPLY', gap, .7), mix(w.outputs[0], a, b_), (.75, .78, .76) if sum(a) > .5 else (.03, .035, .035)), b.inputs['Base Color']); b.inputs['Roughness'].default_value = .25; return m
