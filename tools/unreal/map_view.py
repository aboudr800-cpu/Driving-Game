"""Stands somewhere in the forest map and takes a picture: the real land, lake and roads, scanned trees on every slope, a photographed sky.
    python tools/unreal/map_view.py <map folder> <scans folder> <picture.png> [name=value ...]
The map folder comes from tools/forest_land.py and forest_roads.py. Places are given as on the overhead picture (0 to 1100 across, 0 to 1100 down).
at=x,y where the camera is; up= metres above the ground (or high= above the lake); to=x,y,height what it looks at; sunrel= degrees from the view to the sun (left is minus);
open= metres of cleared view ahead; car=road name,metres along it; trees=0 for bare land; dry run: grid=.4 width=640 samples=12."""
import sys, os, json, math, glob, random, numpy as np, bpy
from scipy import ndimage as nd
from scipy.spatial import cKDTree
from mathutils import Vector
MAP, SCANS, OUT = sys.argv[1:4]
opt = dict(at='735.6,219.6', up=2., high=0., to='330,560,0', width=1280, samples=48, fov=40., sunrel=-60., hdri='kloofendal_38d_partly_cloudy_puresky_4k.hdr', sky=1., exposure=.8, open=350., trees=1, grid=1., air=13000., mist=.3, car='', model='car.glb', reach=6500., texture=2048, seed=3)
for a in sys.argv[4:]: k, v = a.split('=', 1); opt[k] = type(opt[k])(v)
rng = np.random.default_rng(opt['seed']); SIZE = 12288.; H = np.load(MAP + '/land.npz')['h'].astype('f'); CELL = SIZE / len(H); metres = lambda v: v * SIZE / 1100 - SIZE / 2
pick = lambda g, x, z, order=1: nd.map_coordinates(g, [(z + SIZE / 2) / CELL - .5, (x + SIZE / 2) / CELL - .5], order=order, mode='nearest'); smooth = lambda v: v * v * (3 - 2 * v); step = lambda a, b, v: smooth(np.clip((v - a) / (b - a), 0, 1))
def noise(x, z, size, seed, octaves=4):
    out, amp = 0, 1; g = np.random.default_rng(seed).random((256, 256)).astype('f')
    for o in range(octaves): out = out + amp * (nd.map_coordinates(g, [(z / size + 31.7 * o) % 256, (x / size + 17.3 * o) % 256], order=1, mode='grid-wrap') - .5); amp *= .5; size /= 2.03
    return out * 1.6

# ---- the roads, and the land cut and filled to carry them. Bridges leave it alone.
roads = dict(np.load(MAP + '/roads.npz')); line = np.concatenate(list(roads.values())); line = line[line[:, 3] == 0]; near_road = cKDTree(line[:, :2]); some = line[::6]; near_some = cKDTree(some[:, :2]); decks = np.concatenate(list(roads.values())); decks = decks[decks[:, 3] > 0]; near_deck = cKDTree(decks[:, :2]) if len(decks) else None
gz, gx = np.gradient(nd.gaussian_filter(H, 2.), CELL); STEEP = np.hypot(gx, gz)
def crags(x, z):  # broken faces, ledges and gullies where the slope is too steep to hold soil
    s = step(.62, 1.1, pick(STEEP, x, z)); w = 26 * noise(x, z, 150, 13); out = 0
    for size, tall, seed in ((210, 52, 18), (74, 30, 14), (31, 12, 15), (12, 4.2, 16), (4.6, 1.3, 17)): out = out + tall * (.55 - 1.9 * np.abs(noise(x + w, z - w, size, seed, 2)))
    return s * out
def ground(x, z, r):
    h = pick(H, x, z); h = h + crags(x, z); fine = np.clip(1 - r / 1500, 0, 1); h = h + fine * step(1, 5, h) * (noise(x, z, 5., 9) * .9 + noise(x, z, 1.1, 10) * .22); d, i = near_road.query(np.stack([x, z], -1), workers=-1, distance_upper_bound=140); on = np.isfinite(d); g = h.copy(); q = line[np.minimum(i, len(line) - 1), 2]
    # Every stretch within reach has its say, the nearest the last word, so that the land between two legs of a hairpin suits both.
    fall, rise = lambda e: -.12 - .75 * e - (e / 22) ** 4, lambda e: -.12 + 1.15 * e + (e / 22) ** 4; e = np.clip(d - 5.6 - .006 * r, 0, None)
    j = np.nonzero(d < 75)[0]
    if len(j):
        D_, I = near_some.query(np.stack([x, z], -1)[j], k=20, workers=-1, distance_upper_bound=95); w = np.isfinite(D_); E = np.clip(D_ - 5.6 - .006 * r[j, None], 0, None); Q = some[np.minimum(I, len(some) - 1), 2]; a = np.where(w, Q + fall(E), -1e9).max(1); b = np.where(w, Q + rise(E), 1e9).min(1); mid = (a + b) / 2; g[j] = np.clip(h[j], np.where(a > b, mid, a), np.where(a > b, mid, b))
    g[on] = np.clip(g[on], q[on] + fall(e[on]), q[on] + rise(e[on])); d = np.where(on, d, 1e3)
    if near_deck is not None:  # a bridge: room beneath it and beside it, and no trees up through it
        u, i = near_deck.query(np.stack([x, z], -1), workers=-1, distance_upper_bound=60); v = np.isfinite(u); e = np.clip(u[v] - 6, 0, None); g[v] = np.minimum(g[v], decks[i[v], 2] - 2.1 + 1.15 * e + (e / 22) ** 4); d = np.minimum(d, np.minimum(u, 1e3) + 2)
    return g, d

# ---- the camera, and the land laid out in rings round it so that every picture point gets its share of detail
ax, az = (metres(float(v)) for v in opt['at'].split(',')); tx, tz, th = (float(v) for v in opt['to'].split(',')); tx, tz = metres(tx), metres(tz); base = float(ground(np.array([ax]), np.array([az]), np.zeros(1))[0][0]); eye = Vector((ax, -az, opt['high'] or max(base, 0) + opt['up'])); look = Vector((tx, -tz, th)); ahead = (look - eye).normalized(); face = math.atan2(ahead.y, ahead.x)
wide = math.radians(opt['fov']) * 16 / 9 * .62; g_ = opt['grid']; turns = np.r_[np.linspace(-wide, wide, int(1700 * g_)), np.linspace(wide, 2 * math.pi - wide, int(260 * g_) + 2)[1:-1]]; rings = np.geomspace(1.2, 11500, int(1700 * g_)); R, T = np.meshgrid(rings, turns + face); X, Z = ax + R * np.cos(T), az - R * np.sin(T); shape = X.shape
G, D = ground(X.ravel(), Z.ravel(), R.ravel()); G = G.reshape(shape); D = D.reshape(shape); n, m = shape; print('eye', [round(v) for v in eye], 'land', G.size, flush=True)
bpy.ops.wm.read_factory_settings(use_empty=True); scene = bpy.context.scene
def mesh(name, co, faces, mat, **data):
    me = bpy.data.meshes.new(name); me.vertices.add(len(co)); me.vertices.foreach_set('co', np.asarray(co, 'f').ravel()); f = np.asarray(faces, 'i'); me.loops.add(f.size); me.loops.foreach_set('vertex_index', f.ravel()); me.polygons.add(len(f)); me.polygons.foreach_set('loop_start', np.arange(len(f)) * 4); me.polygons.foreach_set('use_smooth', np.ones(len(f), bool))
    for k, v in data.items(): me.attributes.new(k, 'FLOAT', 'POINT').data.foreach_set('value', np.asarray(v, 'f').ravel())
    me.update(calc_edges=True); me.materials.append(mat); o = bpy.data.objects.new(name, me); scene.collection.objects.link(o); return o

# ---- light: the photographed sky, turned to put its sun where it is wanted
img = bpy.data.images.load(os.path.abspath(f'{SCANS}/hdri/{opt["hdri"]}')); iw, ih = img.size; px = np.empty(iw * ih * 4, 'f'); img.pixels.foreach_get(px); px = px.reshape(ih, iw, 4)[..., :3]; j, i = np.unravel_index(px.sum(2).argmax(), (ih, iw)); sun_at = -((i + .5) / iw - .5) * 2 * math.pi; high = ((j + .5) / ih - .5) * math.pi; toward = face - math.radians(opt['sunrel']); SUN = (math.cos(high) * math.cos(toward), math.cos(high) * math.sin(toward), math.sin(high))
rim = px[ih // 2 + 8:ih // 2 + 60]; rim = np.median(rim.reshape(-1, 3), 0) * opt['sky']; print('sun', round(math.degrees(high)), 'up; rim of the sky', rim.round(2), flush=True)
world = bpy.data.worlds.new('sky'); scene.world = world; world.use_nodes = True; t = world.node_tree; e = t.nodes.new('ShaderNodeTexEnvironment'); e.image = img; mp = t.nodes.new('ShaderNodeMapping'); tc = t.nodes.new('ShaderNodeTexCoord'); bg = t.nodes['Background']; mp.inputs['Rotation'].default_value = (0, 0, sun_at - toward); t.links.new(tc.outputs['Generated'], mp.inputs['Vector']); t.links.new(mp.outputs[0], e.inputs[0]); t.links.new(e.outputs[0], bg.inputs[0]); bg.inputs[1].default_value = opt['sky']

# ---- materials, each ending in the air between it and the eye: thin everywhere, thicker low over the water, brighter towards the sun
class Mat:
    def __init__(self, name=None, m=None):
        self.m = m or bpy.data.materials.new(name); self.m.use_nodes = True; self.t = self.m.node_tree
        if not m: self.t.nodes.clear()
    def add(self, kind, props=None, **ins):
        n = self.t.nodes.new('ShaderNode' + kind)
        for k, v in (props or {}).items(): setattr(n, k, v)
        for k, v in ins.items(): self.put(n, k, v)
        return n
    def put(self, n, k, v):
        s = n.inputs[int(k[1:]) if k[0] == 'i' and k[1:].isdigit() else k.replace('_', ' ')]
        if isinstance(v, bpy.types.NodeSocket): self.t.links.new(v, s)
        else: s.default_value = v
    def math(self, op, a, b=0.): return self.add('Math', dict(operation=op), i0=a, i1=b).outputs[0]
    def mix(self, f, a, b, how='MIX'): return self.add('Mix', dict(data_type='RGBA', blend_type=how), i0=f, i6=a, i7=b).outputs[2]
    def step(self, v, a, b, lo=0., hi=1.): return self.add('MapRange', dict(interpolation_type='SMOOTHSTEP'), i0=v, i1=a, i2=b, i3=lo, i4=hi).outputs[0]
    def noise(self, at, scale, detail=4.): return self.add('TexNoise', None, Vector=at, Scale=scale, Detail=detail).outputs[0]
    def attr(self, name): return self.add('Attribute', dict(attribute_name=name)).outputs['Fac']
    def scan(self, name, at, size, part='diff', box=False):
        f = next(p for p in (f'{SCANS}/tex/{name}/{part}.{e}' for e in ('jpg', 'png')) if os.path.exists(p)); i = bpy.data.images.load(os.path.abspath(f), check_existing=True); i.colorspace_settings.name = 'sRGB' if part == 'diff' else 'Non-Color'
        return self.add('TexImage', dict(image=i, projection='BOX' if box else 'FLAT', projection_blend=.3 if box else 0), Vector=self.add('Mapping', None, Vector=at, Scale=(1 / size,) * 3).outputs[0]).outputs[0]
    def finish(self, shader, alpha=None):
        geo = self.add('NewGeometry'); d = self.add('CameraData').outputs['View Distance']; z = self.add('SeparateXYZ', None, Vector=geo.outputs['Position']).outputs[2]; depth = 0.
        for scale, dense in ((900., 1 / opt['air']), (38., opt['mist'] / 1000)):  # how much air lies on the way, exactly, for air that thins out with height
            a, b = math.exp(-max(eye.z, 0) / scale), self.math('EXPONENT', self.math('DIVIDE', self.math('MAXIMUM', z, 0.), -scale)); dz = self.math('DIVIDE', self.math('SUBTRACT', z, eye.z + .013), scale); mean = self.math('DIVIDE', self.math('SUBTRACT', a, b), dz); depth = self.math('ADD', self.math('MULTIPLY', self.math('MULTIPLY', d, dense), self.math('MAXIMUM', mean, 0.)), depth)
        f = self.math('SUBTRACT', 1., self.math('EXPONENT', self.math('MULTIPLY', depth, -1.))); path = self.add('LightPath'); f = self.math('MULTIPLY', f, self.math('MAXIMUM', path.outputs['Is Camera Ray'], path.outputs['Is Glossy Ray']))
        c = self.math('MULTIPLY', self.add('VectorMath', dict(operation='DOT_PRODUCT'), i0=geo.outputs['Incoming'], i1=SUN).outputs['Value'], -1.); glow = self.math('POWER', self.math('MAXIMUM', c, 0.), 6.); col = self.mix(glow, (*(rim * (.74, .84, 1.)), 1), (*(rim * (1.5, 1.38, 1.2)), 1))
        out = self.add('MixShader', None, i0=f, i1=shader, i2=self.add('Emission', None, Color=col).outputs[0]).outputs[0]
        if alpha is not None: out = self.add('MixShader', None, i0=alpha, i1=self.add('BsdfTransparent').outputs[0], i2=out).outputs[0]
        for o in [o for o in self.t.nodes if o.type == 'OUTPUT_MATERIAL']: self.t.nodes.remove(o)
        self.put(self.add('OutputMaterial'), 'Surface', out); return self.m
def land():
    n = Mat('land'); geo = n.add('NewGeometry'); at = geo.outputs['Position']; up = n.add('SeparateXYZ', None, Vector=geo.outputs['Normal']).outputs[2]; z = n.add('SeparateXYZ', None, Vector=at).outputs[2]; big, mid = n.noise(at, .012), n.noise(at, .11, 6.)
    rock = n.mix(.5, n.scan('rock_face_03', at, 9., box=True), n.scan('marble_cliff_05', at, 47., box=True)); rock = n.mix(.75, rock, n.mix(big, (.17, .17, .168, 1), (.42, .405, .38, 1)), 'MULTIPLY'); streak = n.noise(n.add('Mapping', None, Vector=at, Scale=(.09, .09, .012)).outputs[0], 1., 9.); rock = n.add('HueSaturation', None, Saturation=.6, Value=.95, Color=n.mix(n.step(streak, .5, .75, 0., .38), rock, (.05, .048, .045, 1))).outputs[0]
    grass = n.mix(n.step(mid, .35, .65), n.scan('sparse_grass', at, 3.7), n.scan('withered_grass', at, 4.3)); grass = n.mix(1., grass, (.30, .37, .19, 1), 'MULTIPLY'); floor = n.mix(1., n.scan('forest_ground_04', at, 2.9), (.5, .45, .36, 1), 'MULTIPLY'); soil = n.step(n.noise(at, .55, 7.), .42, .6); grass = n.mix(n.math('MULTIPLY', soil, .75), grass, n.mix(1., n.scan('dry_ground_rocks', at, 2.4), (.3, .26, .2, 1), 'MULTIPLY')); earth = n.mix(n.attr('wood'), grass, floor); earth = n.mix(n.attr('far'), earth, n.mix(mid, (.012, .022, .01, 1), (.035, .05, .02, 1)))
    shore = n.mix(1., n.add('HueSaturation', None, Saturation=.35, Value=1.1, Color=n.scan('gravel_floor_02', at, 2.6)).outputs[0], (.26, .25, .235, 1), 'MULTIPLY'); shore = n.mix(n.step(n.math('ADD', z, n.math('MULTIPLY', mid, .3)), .5, .22), shore, n.mix(1., shore, (.35, .36, .36, 1), 'MULTIPLY')); stone = n.step(n.math('ADD', up, n.math('MULTIPLY', n.math('SUBTRACT', mid, .5), .35)), .80, .70); col = n.mix(stone, earth, rock); col = n.mix(n.math('MAXIMUM', n.step(n.math('ADD', z, mid), 2.3, 1.5), n.attr('verge')), col, shore)
    bump = n.math('ADD', n.scan('rock_face_03', at, 9., 'disp', True), n.math('MULTIPLY', n.noise(at, .06, 12.), 9.)); return n.finish(n.add('BsdfPrincipled', None, Base_Color=col, Roughness=.9, Normal=n.add('Bump', None, Strength=.5, Distance=.5, Height=bump).outputs[0]).outputs[0])
def lake():
    n = Mat('lake'); at = n.add('NewGeometry').outputs['Position']; d = n.add('CameraData').outputs['View Distance']; wind = n.step(n.noise(at, .004, 5.), .4, .62, .25, 1.); wave = n.math('ADD', n.noise(n.add('Mapping', None, Vector=at, Scale=(1., .45, 1)).outputs[0], .9, 5.), n.math('MULTIPLY', n.noise(at, .16, 3.), 2.))
    return n.finish(n.add('BsdfPrincipled', None, Base_Color=(.008, .022, .024, 1), Roughness=n.math('ADD', .03, n.math('MULTIPLY', wind, n.step(d, 200., 3000., 0., .13))), IOR=1.33, Normal=n.add('Bump', None, Strength=n.math('MULTIPLY', wind, .22), Distance=.25, Height=wave).outputs[0]).outputs[0])
def road():
    n = Mat('road'); x = n.attr('across'); at = n.add('NewGeometry').outputs['Position']; a = n.math('ABSOLUTE', x); base = n.mix(.75, n.scan('asphalt_02', at, 2.6), n.mix(n.noise(at, .3, 6.), (.45, .45, .45, 1), (.85, .84, .82, 1)), 'MULTIPLY')
    stripe = lambda c, w: n.step(n.math('ABSOLUTE', n.math('SUBTRACT', a, c)), w + .015, w - .015); base = n.mix(stripe(.13, .055), base, (.62, .36, .03, 1)); base = n.mix(stripe(3.25, .06), base, (.66, .66, .63, 1)); base = n.mix(n.step(n.math('ADD', a, n.math('MULTIPLY', n.noise(at, 1.5, 6.), .5)), 3.8, 3.95), base, n.add('HueSaturation', None, Saturation=.35, Value=.5, Color=n.scan('gravel_floor_02', at, 2.6)).outputs[0]); return n.finish(n.add('BsdfPrincipled', None, Base_Color=base, Roughness=.75).outputs[0])

# ---- where trees stand: everywhere but on bare rock, by the water, on the road and in the odd clearing
def woods(x, z, h, d): return step(1.28, .95, pick(STEEP, x, z) + .3 * noise(x, z, 90, 5)) * step(1.6, 3.5, h) * step(12, 17, d + 2 * noise(x, z, 9, 6)) * step(830, 640, h + 120 * noise(x, z, 260, 7)) * step(-.8, -.66, noise(x, z, 210, 8))
W = woods(X.ravel(), Z.ravel(), G.ravel(), D.ravel()).reshape(shape); a = np.arange(n)[:, None]; b = np.arange(m - 1)[None]; q = np.stack([a * m + b, a * m + b + 1, (a + 1) % n * m + b + 1, (a + 1) % n * m + b], -1).reshape(-1, 4)[:, ::-1]
mesh('land', np.stack([X, -Z, G], -1).reshape(-1, 3), q, land(), wood=W, far=W * step(opt['reach'] * .85, opt['reach'], R) * (opt['trees'] > 0) + W * (not opt['trees']), verge=step(6.8, 5.2, D + .8 * noise(X.ravel(), Z.ravel(), 2.3, 12).reshape(shape)))
k = 15000; mesh('lake', [(-k, -k, 0), (k, -k, 0), (k, k, 0), (-k, k, 0)], [(0, 1, 2, 3)], lake()); tar = road()
concrete = Mat('concrete'); at_ = concrete.add('NewGeometry').outputs['Position']; concrete = concrete.finish(concrete.add('BsdfPrincipled', None, Base_Color=concrete.mix(concrete.noise(at_, .7, 8.), (.16, .155, .145, 1), (.36, .35, .33, 1)), Roughness=.85).outputs[0])
def ribbon(name, co, mat, **data): n, c = co.shape[:2]; a = np.arange(n - 1)[:, None]; b = np.arange(c - 1)[None]; return mesh(name, co.reshape(-1, 3), np.stack([a * c + b, a * c + b + 1, a * c + c + b + 1, a * c + c + b], -1).reshape(-1, 4)[:, ::-1], mat, **data)
for name, p in roads.items():
    if name == 'Timber Loop': p = np.concatenate([p, p[:1]])
    f = np.gradient(p[:, :2], axis=0); f /= np.linalg.norm(f, axis=1, keepdims=True); r = np.hypot(p[:, 0] - ax, p[:, 1] - az)[:, None]
    def side(q, s, lift, k=slice(None)): s, lift = np.array(s, float), np.array(lift, float); return np.stack([q[:, :1] - f[k][:, 1:] * s, -(q[:, 1:2] + f[k][:, :1] * s), q[:, 2:3] + lift + r[k] * .0006], -1)
    s = (-4.4, -3.6, 0, 3.6, 4.4); ribbon(name, side(p, s, (-.14, 0, .07, 0, -.14)), tar, across=np.broadcast_to(np.array(s), (len(p), 5)))
    cut = np.flatnonzero(np.diff(np.r_[0, p[:, 3] > 0, 0]))
    for i, j in zip(cut[::2], cut[1::2]):
        k = slice(max(i - 3, 0), min(j + 3, len(p))); q = p[k]; ribbon('bridge', side(q, (4.3, 4.3, 4.65, 4.65, 3.2, -3.2, -4.65, -4.65, -4.3, -4.3), (-.1, .85, .85, -.75, -1.7, -1.7, -.75, .85, .85, -.1), k), concrete)
        for u in range(k.start + 14, k.stop - 8, 15):  # piers every 30 m
            x_, z_, top = p[u, :3]; foot = float(pick(H, np.array([x_]), np.array([z_]))[0]) - 3
            if top - foot < 6: continue
            c_, n_ = f[u], np.array((-f[u][1], f[u][0])); ring = np.array([(x_ + c_[0] * a + n_[0] * b, -(z_ + c_[1] * a + n_[1] * b)) for a, b in ((-.7, -2.6), (.7, -2.6), (.7, 2.6), (-.7, 2.6), (-.7, -2.6))]); ribbon('pier', np.stack([np.column_stack([ring, np.full(5, h_)]) for h_ in (foot, top - 1.6)]), concrete)

# ---- the trees themselves
def bank(model, names):
    with bpy.data.libraries.load(f'{SCANS}/models/{model}/{model}.blend') as (a, b): b.objects = [k for k in names if k in a.objects]
    for o in b.objects: o.parent = None; o.matrix_world.identity(); o.location = (0, 0, 0); o.rotation_euler = (0, 0, 0); o.scale = (1, 1, 1)
    return list(b.objects)
done = set()
def leaf(o, light, color=1.):
    for m in o.data.materials:
        if not m or m.name in done: continue
        done.add(m.name); p = next((x for x in m.node_tree.nodes if x.type == 'BSDF_PRINCIPLED'), None)
        if not p: continue
        n = Mat(m=m); l = p.inputs['Base Color'].links; al = p.inputs['Alpha'].links; al = al[0].from_socket if al else None
        if l:
            who = n.add('ObjectInfo').outputs['Random']; c = l[0].from_socket; h = n.add('HueSaturation', None, Hue=n.step(who, 0., 1., .478, .512), Saturation=n.step(n.math('FRACT', n.math('MULTIPLY', who, 7.)), 0., 1., .75 * color, 1.05 * color), Value=n.step(n.math('FRACT', n.math('MULTIPLY', who, 13.)), 0., 1., *light), Color=c); n.put(p, 'Base Color', h.outputs[0])
        for q in list(p.inputs['Alpha'].links): m.node_tree.links.remove(q)
        p.inputs['Alpha'].default_value = 1.; n.finish(p.outputs[0], al)
def scatter(o, at, turn, size, light=(1.5, 2.6), color=1.):
    leaf(o, light, color); me = bpy.data.meshes.new('places'); me.vertices.add(len(at)); me.vertices.foreach_set('co', at.astype('f').ravel()); me.attributes.new('turn', 'FLOAT_VECTOR', 'POINT').data.foreach_set('vector', turn.astype('f').ravel()); me.attributes.new('size', 'FLOAT', 'POINT').data.foreach_set('value', size.astype('f')); host = bpy.data.objects.new('places ' + o.name, me); scene.collection.objects.link(host)
    g = bpy.data.node_groups.new('stand', 'GeometryNodeTree'); [g.interface.new_socket('Geometry', in_out=w, socket_type='NodeSocketGeometry') for w in ('INPUT', 'OUTPUT')]; N = g.nodes.new; i, u, s, info = N('NodeGroupInput'), N('NodeGroupOutput'), N('GeometryNodeInstanceOnPoints'), N('GeometryNodeObjectInfo'); info.inputs['Object'].default_value = o; info.inputs['As Instance'].default_value = True
    for name, kind, to in (('turn', 'FLOAT_VECTOR', 'Rotation'), ('size', 'FLOAT', 'Scale')): a = N('GeometryNodeInputNamedAttribute'); a.data_type = kind; a.inputs['Name'].default_value = name; g.links.new(next(x for x in a.outputs if x.enabled), s.inputs[to])
    g.links.new(i.outputs[0], s.inputs['Points']); g.links.new(info.outputs['Geometry'], s.inputs['Instance']); g.links.new(s.outputs[0], u.inputs[0]); host.modifiers.new('stand', 'NODES').node_group = g
if opt['trees']:
    rise = np.maximum.accumulate((G - eye.z) / R, axis=1); spread = []
    for gap, r0, r1, grow in ((4.7, 0, 900, 1.), (7.2, 900, 2600, 1.22), (9.5, 2600, opt['reach'], 1.5)):
        c = np.arange(-r1, r1, gap); u, v = (w.ravel() for w in np.meshgrid(c, c)); u = u + rng.uniform(-.48, .48, u.size) * gap; v = v + rng.uniform(-.48, .48, v.size) * gap; r = np.hypot(u, v); off = (np.arctan2(-v, u) - face + math.pi) % (2 * math.pi) - math.pi; ok = (r >= r0) & (r < r1) & ((np.abs(off) < wide * 1.02) | (r < 160)); u, v, r, off = u[ok], v[ok], r[ok], off[ok]; x, z = ax + u, az + v; h, d = ground(x, z, r); ok = rng.random(len(x)) < woods(x, z, h, d); ok &= r > 5
        size = (rng.normal(1.45, .28, len(x)).clip(.7, 2.1)) * grow; size = size * (.5 + .5 * step(16, 46, d)); top = (h + 17 * size - eye.z) / np.maximum(r, 1); seen = np.abs(off) < wide; col = np.clip(((off + wide) / (2 * wide) * (int(1700 * g_) - 1)).astype(int), 0, int(1700 * g_) - 1); row = np.clip(np.searchsorted(rings, r * .97) - 1, 0, m - 1); ok &= ~seen | (top > rise[col, row] - .004) | (r < 200)
        ok &= ~(seen & (r < opt['open']) & (top > math.tan(math.asin(ahead.z)) - .10)); spread.append(np.stack([x, -z, h - .25, size, r], 1)[ok])
    P = np.concatenate(spread); print('trees', [len(s) for s in spread], flush=True)
    fine = bank('fir_tree_01', [f'fir_tree_01_{c}_LOD1' for c in 'abc']) + bank('pine_tree_01', ['pine_tree_01_a_LOD1', 'pine_tree_01_c_LOD1']); rough = bank('fir_tree_01', [f'fir_tree_01_{c}_LOD2' for c in 'abc']) + bank('pine_tree_01', ['pine_tree_01_b_LOD2', 'pine_tree_01_c_LOD2']); stand = noise(P[:, 0], P[:, 1], 160, 11) + rng.normal(0, .25, len(P)); kind = np.where(stand > .28, rng.integers(3, 5, len(P)), rng.integers(0, 3, len(P)))
    for objs, pick_ in ((fine, P[:, 4] < 220), (rough, P[:, 4] >= 220)):
        for k, o in enumerate(objs):
            s = P[pick_ & (kind == k)]
            if len(s): scatter(o, s[:, :3], np.stack([rng.normal(0, .025, len(s)), rng.normal(0, .025, len(s)), rng.uniform(0, 6.28, len(s))], 1), s[:, 3])

    # Scanned rock faces let into every slope too steep for soil, leaning as the slope leans.
    for gap, r0, r1, lo, hi, end in ((8.5, 0, 700, 1.3, 2.8, 1), (15, 700, 2400, 2.6, 5., 2), (30, 2400, 8000, 5., 11., 3)):
        c = np.arange(-r1, r1, gap); u, v = (w.ravel() + rng.uniform(-.5, .5, w.size) * gap for w in np.meshgrid(c, c)); r = np.hypot(u, v); off = (np.arctan2(-v, u) - face + math.pi) % (2 * math.pi) - math.pi; ok = (r >= r0) & (r < r1) & (np.abs(off) < wide * 1.02); x, z, r = ax + u[ok], az + v[ok], r[ok]; sx, sz = pick(gx, x, z), pick(gz, x, z); sl = np.hypot(sx, sz); ok = sl + .25 * noise(x, z, 60, 23) > .92; x, z, r, sx, sz, sl = (w[ok] for w in (x, z, r, sx, sz, sl)); h, d = ground(x, z, r); size = lo + (hi - lo) * rng.random(len(x)) ** 1.6; ok = (h > 3) & (d > 9 + 4.6 * size); x, z, sx, sz, sl, h, size = (w[ok] for w in (x, z, sx, sz, sl, h, size))
        l = np.sqrt(1 + sl ** 2); N = np.stack([-sx, sz, np.ones_like(sx)], 1) / l[:, None]; T_ = np.stack([sx / sl, -sz / sl, sl], 1) / l[:, None]; broad = rng.random(len(x)) < .5; at = np.stack([x, -z, h], 1) - T_ * np.where(broad, 3.2, 2.1)[:, None] * size[:, None] - N * (.7 * size)[:, None]; turn = np.stack([.5 - np.arcsin(N[:, 2]) + rng.normal(0, .1, len(x)), rng.normal(0, .12, len(x)), np.arctan2(N[:, 0], -N[:, 1]) + rng.normal(0, .3, len(x))], 1)
        for k, name in enumerate(('namaqualand_cliff_01', 'namaqualand_cliff_02')):
            j = broad == k; o = bank(name, [f'{name}_LOD{end}'])[0]
            if j.any(): scatter(o, at[j], turn[j], size[j], (.42, .72), .38)
        print('rock faces', len(x), flush=True)
    # Close by, what grows and lies under them: stones along the water and the slopes, ferns, grass and young firs.
    c = np.arange(-150, 150, .8); u, v = (w.ravel() + rng.uniform(-.4, .4, w.size) for w in np.meshgrid(c, c)); r = np.hypot(u, v); off = (np.arctan2(-v, u) - face + math.pi) % (2 * math.pi) - math.pi; ok = (r < 150) & (r > 3) & (np.abs(off) < wide); u, v, r = u[ok], v[ok], r[ok]; x, z = ax + u, az + v; h, d = ground(x, z, r); w = woods(x, z, h, d); shore = step(-.25, .1, h) * step(2., .9, h); lot = rng.random(len(x)); patch = noise(x, z, 14, 19)
    def big(model, end, k): return sorted((o for o in bank(model, names(model)) if o.type == 'MESH' and o.name.split('.')[0].endswith(end)), key=lambda o: -max(o.dimensions))[:k]
    def names(model):
        with bpy.data.libraries.load(f'{SCANS}/models/{model}/{model}.blend') as (a, b): return list(a.objects)
    stones = sum((big(f'namaqualand_boulder_0{k}', '_LOD2', 1) for k in (2, 4, 6)), []) + big('rock_moss_set_01', '', 6)
    for objs, where, lo, hi, light in ((stones, lot < .42 * shore * step(-.35, .3, patch) + .008 * w, .06, .85, (.42, .75)), (big('fern_02', '', 4), (lot > .5) & (lot < .5 + .22 * w * step(-.1, .3, patch)), .8, 1.7, (.9, 1.5)), (big('grass_medium_01', '_LOD1', 6) + big('grass_medium_02', '_LOD1', 6), (lot > .55) & (lot < .55 + .45 * step(.6, 1.5, h) * step(5.5, 7, d) * step(.45, -.1, patch)), 1., 2.2, (.7, 1.2)), (big('fir_sapling_medium', '_LOD1', 3), (lot > .45) & (lot < .45 + .012 * w), .25, .7, (1.3, 2.2))):
        at = np.stack([x, -z, h - .04], 1)[where]; kind = rng.integers(0, len(objs), len(at)); size = lo + (hi - lo) * rng.random(len(at)) ** 2
        for k, o in enumerate(objs):
            j = kind == k
            if j.any(): scatter(o, at[j], np.stack([0 * size[j], 0 * size[j], rng.uniform(0, 6.28, j.sum())], 1), size[j], light)
        print(objs[0].name, len(objs), 'kinds', len(at), flush=True)

if opt['car']:
    name, far = opt['car'].split(','); p = roads[name]; i = int(abs(float(far)) / 2) % (len(p) - 1); f = (p[i + 1, :3] - p[i - 1, :3]) * (1 if float(far) >= 0 else -1); f, climb = f[:2] / np.hypot(*f[:2]), f[2] / np.hypot(*f[:2]); c = p[i]; was = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=os.path.abspath(opt['model'])); new = [o for o in bpy.data.objects if o not in was]; whole = bpy.data.objects.new('car', None); scene.collection.objects.link(whole)
    for o in new:
        if o.parent is None: o.parent = whole
    whole.location = (c[0] - f[1] * 1.75, -(c[1] + f[0] * 1.75), c[2] + .5 + .0006 * math.hypot(c[0] - ax, c[1] - az)); whole.rotation_euler = (math.atan(climb), 0, math.atan2(-f[0], -f[1])); print('car', [round(v) for v in whole.location], round((whole.location - eye).length), 'm off')
    for m in bpy.data.materials:
        if m.name.split('.')[0] == 'paint' and m.node_tree: I = next(x for x in m.node_tree.nodes if x.type == 'BSDF_PRINCIPLED').inputs; [m.node_tree.links.remove(l) for l in list(I['Base Color'].links)]; I['Base Color'].default_value = (.004, .005, .006, 1); I['Roughness'].default_value = .25; I['Coat Weight'].default_value = 1.
cam = bpy.data.cameras.new('cam'); co = bpy.data.objects.new('cam', cam); scene.collection.objects.link(co); scene.camera = co; cam.sensor_fit = 'VERTICAL'; cam.angle = math.radians(opt['fov']); cam.clip_end = 60000; co.location = eye; co.rotation_euler = (look - eye).to_track_quat('-Z', 'Y').to_euler()
r = scene.render; r.engine = 'CYCLES'; r.resolution_x = opt['width']; r.resolution_y = opt['width'] * 9 // 16; c = scene.cycles; c.samples = opt['samples']; c.use_adaptive_sampling = True; c.adaptive_threshold = .02; c.use_denoising = True; c.denoiser = 'OPENIMAGEDENOISE'; c.max_bounces = 5; c.transparent_max_bounces = 32; c.sample_clamp_indirect = 6; r.use_simplify = True; c.texture_limit_render = str(opt['texture'])
scene.view_settings.view_transform = 'AgX'; scene.view_settings.look = 'AgX - Medium High Contrast'; scene.view_settings.exposure = opt['exposure']; r.filepath = os.path.abspath(OUT); r.image_settings.color_mode = 'RGB'; bpy.ops.render.render(write_still=True)
