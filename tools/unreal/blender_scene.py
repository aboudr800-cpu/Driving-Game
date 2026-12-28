"""Rebuilds an exported stretch of road in Blender with scanned plants, rock and ground, and takes a picture of it with real light.
    python tools/unreal/blender_scene.py <export folder> <scans folder> <picture.png> [name=value ...]
The export folder comes from export_stretch.mjs and export_car.cjs. The scans folder holds Poly Haven files (all CC0): models/<name>/<name>.blend,
tex/<name>/{diff,nor,rough,disp}.* and hdri/*.hdr. Options: at (road point of the car), width, samples, hour, save=file.blend.
"""
import bpy, json, math, os, random, sys, warnings
import numpy as np
from mathutils import Vector, Matrix, Euler
warnings.filterwarnings('ignore')

SRC, SCANS, OUT = sys.argv[1:4]
opt = dict(at=10680, width=1280, samples=96, hour=15, save='', hdri='kloofendal_38d_partly_cloudy_puresky_4k.hdr', near=95, exposure=1.1, sky=1, shutter=0, grass=42000, texture=2048, cliffs=1, more=1, forest=0, fog=0, sunrel=999, view='chase', film='', first=0, last=0, every=1, paint='', wet=0, cracks=1, fov=48)
for a in sys.argv[4:]: k, v = a.split('=', 1); opt[k] = v if isinstance(opt[k], str) else type(opt[k])(float(v))
bpy.ops.wm.read_factory_settings(use_empty=True); scene = bpy.context.scene; rnd = random.Random(7)
st = json.load(open(f'{SRC}/stretch.json')); plants = json.load(open(f'{SRC}/plants.json'))
B = lambda x, y, z: Vector((x, -z, y))  # the game's y is up, Blender's z is

def load(name):
    was = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=f'{SRC}/{name}.glb'); return [o for o in bpy.data.objects if o not in was]

# ---- materials
class Nodes:
    def __init__(self, name):
        self.m = bpy.data.materials.new(name); self.m.use_nodes = True; self.t = self.m.node_tree; self.t.nodes.clear()
    def add(self, kind, props=None, **ins):
        n = self.t.nodes.new('ShaderNode' + kind)
        for k, v in (props or {}).items(): setattr(n, k, v)
        for k, v in ins.items(): self.put(n, k.replace('_', ' '), v)
        return n
    def put(self, n, key, v):
        s = n.inputs[int(key[1:])] if key[0] == 'i' and key[1:].isdigit() else n.inputs[key]
        if isinstance(v, bpy.types.NodeSocket): self.t.links.new(v, s)
        else: s.default_value = v
    def math(self, op, a, b=0., clamp=False): return self.add('Math', dict(operation=op, use_clamp=clamp), i0=a, i1=b).outputs[0]
    def mix(self, f, a, b, how='MIX'):
        n = self.add('Mix', dict(data_type='RGBA', blend_type=how)); self.put(n, 'i0', f); self.put(n, 'i6', a); self.put(n, 'i7', b); return n.outputs[2]
    def blend(self, f, a, b): return self.add('Mix', dict(data_type='FLOAT'), i0=f, i2=a, i3=b).outputs[0]
    def step(self, v, a, b, lo=0., hi=1.): return self.add('MapRange', dict(interpolation_type='SMOOTHSTEP'), Value=v, From_Min=a, From_Max=b, To_Min=lo, To_Max=hi).outputs[0]
    def noise(self, at, scale, detail=4., rough=.55): return self.add('TexNoise', None, Vector=at, Scale=scale, Detail=detail, Roughness=rough).outputs[0]
    def scan(self, name, at, size, turn=0., box=False):
        """The pictures of one scanned surface, laid out over `size` metres."""
        v = self.add('Mapping', None, Vector=at, Scale=(1 / size,) * 3, Rotation=(0, 0, turn)).outputs[0]; out = {}
        for part in ('diff', 'rough', 'disp', 'nor'):
            f = next((p for p in (f'{SCANS}/tex/{name}/{part}.{e}' for e in ('jpg', 'png')) if os.path.exists(p)), None)
            if not f: continue
            i = bpy.data.images.load(f, check_existing=True); i.colorspace_settings.name = 'sRGB' if part == 'diff' else 'Non-Color'
            out[part] = self.add('TexImage', dict(image=i, projection='BOX' if box else 'FLAT', projection_blend=.35 if box else 0), Vector=v).outputs[0]
        return out
    def finish(self, shader, height=None, haze=True, depth=0.):
        out = self.add('OutputMaterial')
        if haze:  # air between here and far hills; the same on every surface
            d = self.add('CameraData').outputs['View Distance']; f = self.math('SUBTRACT', 1., self.math('EXPONENT', self.math('DIVIDE', d, -HAZE)))
            shader = self.add('MixShader', None, i0=f, i1=shader, i2=self.add('Emission', None, Color=(.42, .56, .78, 1), Strength=AIR).outputs[0]).outputs[0]
        self.put(out, 'Surface', shader)
        if height is not None and depth: self.put(out, 'Displacement', self.add('Displacement', None, Height=height, Midlevel=.5, Scale=depth).outputs[0]); self.m.displacement_method = 'BOTH'
        return self.m
HAZE, AIR = (1e9, 0.) if opt['fog'] else (11000., .75)

def land(near):
    n = Nodes('land' + ('-near' if near else '')); geo = n.add('NewGeometry'); at = geo.outputs['Position']; flat = n.add('SeparateXYZ', None, Vector=geo.outputs['Normal']).outputs[2]
    col = n.add('Attribute', dict(attribute_name='Color')); rgb = n.add('SeparateColor', None, Color=col.outputs['Color']); wood, bush, red = rgb.outputs[0], rgb.outputs[1], rgb.outputs[2]; edge = col.outputs['Alpha']
    big, mid, small = n.noise(at, .02), n.noise(at, .13), n.noise(at, 1.1)
    # Bare rock on steep ground, from two scans at two sizes so that neither repeats.
    a, b = n.scan('rock_face_03', at, 7.5, box=True), n.scan('marble_cliff_05', at, 17., .7, box=True); c = n.scan('rock_face_03', at, 61., 1.9, box=True); k = n.step(mid, .4, .6)
    rock = n.mix(k, a['diff'], n.mix(1., b['diff'], (.72, .62, .52, 1), 'MULTIPLY')); rock = n.mix(.35, rock, c['diff'], 'OVERLAY'); rock = n.mix(.7, rock, n.mix(big, (.5, .48, .46, 1), (.98, .93, .86, 1)), 'MULTIPLY')
    runs = n.noise(n.add('Mapping', None, Vector=at, Scale=(.55, .55, .045)).outputs[0], 1., 7., .62); rock = n.mix(n.step(runs, .52, .72, 0., .62), rock, (.1, .092, .085, 1)); rock = n.add('HueSaturation', None, Saturation=.85, Value=.74, Color=rock).outputs[0]  # rain has left dark runs down the face
    rockh = n.blend(k, a['disp'], b['disp'])
    # Earth: stones and dry soil, needles under trees, thin dry grass between.
    s, f, g = n.scan('dry_ground_rocks', at, 3.1), n.scan('forest_ground_04', at, 2.7, .5), n.scan('rocky_gravel', at, 2.3, 1.1); w = n.scan('sparse_grass', at, 3.4, 2.2)
    grow = n.step(n.math('ADD', bush, n.math('MULTIPLY', n.math('SUBTRACT', small, .5), .9)), .35, .8); tree = n.step(n.math('ADD', wood, n.math('MULTIPLY', n.math('SUBTRACT', mid, .5), .8)), .3, .6)
    earth = n.mix(tree, n.mix(grow, s['diff'], w['diff']), f['diff']); earthh = n.blend(tree, n.blend(grow, s['disp'], w['disp']), f['disp'])
    side = n.step(n.math('ADD', edge, n.math('MULTIPLY', n.math('SUBTRACT', small, .5), .22)), .76, .9); earth = n.mix(side, earth, g['diff']); earthh = n.blend(side, earthh, g['disp'])
    earth = n.mix(.35, earth, n.mix(big, (.55, .5, .42, 1), (1., .97, .9, 1)), 'MULTIPLY')
    if not near:  # trees and bushes too far off to stand there one by one
        spots = n.add('TexVoronoi', None, Vector=at, Scale=.16).outputs[0]; cover = n.math('MULTIPLY', n.step(n.math('ADD', wood, n.math('MULTIPLY', bush, .45)), .15, .75), n.step(spots, .62, .3)); earth = n.mix(n.math('MULTIPLY', cover, .85), earth, (.028, .042, .018, 1))
    if opt['forest']:
        q, u = n.scan('forest_leaves_02', at, 2.2, .8), n.scan('forrest_ground_01', at, 3.3, 2.); k2 = n.step(n.noise(at, .6, 6.), .4, .6); earth = n.mix(.8, n.mix(k2, q['diff'], u['diff']), (.62, .44, .29, 1), 'MULTIPLY'); earthh = n.blend(k2, q['disp'], u['disp'])
    ledge = n.math('ADD', flat, n.math('MULTIPLY', n.math('SUBTRACT', n.blend(.5, mid, rockh), .5), .35)); steep = n.step(ledge, .86, .7)
    base, h = n.mix(steep, earth, rock), n.blend(steep, n.math('MULTIPLY', earthh, .16), rockh)
    bump = n.add('Bump', None, Strength=.75, Distance=.5 if near else 1.2, Height=h).outputs[0]
    return n.finish(n.add('BsdfPrincipled', None, Base_Color=base, Roughness=.93, Normal=bump).outputs[0], n.blend(steep, .5, n.blend(.4, rockh, n.noise(at, .5, 8.))) if near else None, depth=.9 if near else 0)

def road():
    n = Nodes('road'); uv = n.add('UVMap').outputs[0]; x = n.add('SeparateXYZ', None, Vector=uv).outputs[0]; at = n.add('NewGeometry').outputs['Position']; lane, half = st['lane'], st['half']
    a, b = n.scan('asphalt_02', uv, 2.6), n.scan('worn_asphalt', uv, 3.3, .02); old = n.step(n.noise(at, .11, 6.), .44, .6); base, h, r = n.mix(old, a['diff'], b['diff']), n.blend(old, a['disp'], b['disp']), n.blend(old, a['rough'], b['rough'])
    base = n.mix(.9, base, n.mix(n.noise(at, .35, 5.), (.46, .455, .45, 1), (.74, .73, .71, 1)), 'MULTIPLY')
    away = n.math('ABSOLUTE', n.math('SUBTRACT', n.math('ABSOLUTE', n.math('SUBTRACT', n.math('ABSOLUTE', x), lane)), .8)); track = n.math('MULTIPLY', n.step(away, .42, .04), n.blend(.5, 1., n.noise(at, .25))); base = n.mix(n.math('MULTIPLY', track, .3), base, (.035, .035, .037, 1)); r = n.math('SUBTRACT', r, n.math('MULTIPLY', track, .14))
    cr = n.add('TexVoronoi', dict(feature='DISTANCE_TO_EDGE'), Vector=n.add('VectorMath', dict(operation='ADD'), i0=at, i1=n.add('TexNoise', None, Vector=at, Scale=1.3, Detail=6.).outputs[1]).outputs[0], Scale=.34).outputs[0]
    crack = n.math('MULTIPLY', n.math('MULTIPLY', n.step(cr, .010, .003), n.step(n.noise(at, .07, 3.), .5, .58)), opt['cracks']); base = n.mix(n.math('MULTIPLY', crack, .85), base, (.012, .012, .013, 1)); h = n.math('SUBTRACT', h, n.math('MULTIPLY', crack, .5))
    if opt['wet']: damp = n.math('MULTIPLY', n.step(n.noise(at, .3, 5.), .25, .7, .45, 1.), opt['wet']); base = n.mix(damp, base, n.mix(1., base, (.42, .43, .46, 1), 'MULTIPLY')); r = n.blend(damp, r, n.math('SUBTRACT', .34, n.math('MULTIPLY', track, .12)))
    g = n.scan('forest_leaves_02' if opt['forest'] else 'rocky_gravel', at, 2.3, 1.1); out = n.math('ADD', n.math('SUBTRACT', n.math('ABSOLUTE', x), half), n.math('MULTIPLY', n.math('SUBTRACT', n.noise(at, 1.6, 8., .7), .5), 1.1)); dust = n.math('MULTIPLY', n.step(out, -.9, .1), n.step(g['disp'], .35, .6)); dirt = n.math('MAXIMUM', n.step(out, -.05, .03), n.math('MULTIPLY', dust, .75))
    base, h = n.mix(dirt, base, g['diff']), n.blend(dirt, h, n.math('ADD', g['disp'], .3))
    return n.finish(n.add('BsdfPrincipled', None, Base_Color=base, Roughness=r, Normal=n.add('Bump', None, Strength=.8, Distance=.012, Height=h).outputs[0]).outputs[0])

def paint(name, tone):
    n = Nodes(name); uv = n.add('UVMap').outputs[0]; at = n.add('NewGeometry').outputs['Position']; a = n.scan('asphalt_02', uv, 2.6)
    worn = n.math('ADD', n.math('MULTIPLY', a['disp'], .55), n.math('MULTIPLY', n.noise(at, 3.2, 9., .75), .75)); hole = n.step(worn, .80, .90); base = n.mix(.55, tone, n.mix(n.noise(at, 5., 8., .7), (.42, .42, .42, 1), (1, 1, 1, 1)), 'MULTIPLY')
    return n.finish(n.add('MixShader', None, i0=hole, i1=n.add('BsdfPrincipled', None, Base_Color=base, Roughness=.62, Normal=n.add('Bump', None, Strength=.6, Distance=.008, Height=a['disp']).outputs[0]).outputs[0], i2=n.add('BsdfTransparent').outputs[0]).outputs[0])

# ---- the place itself
ground = {k: load(k) for k in ('land-near', 'land-mid', 'land-far')}; surface = load('road'); lines = load('lines')
for k, objs in ground.items():
    for o in objs:
        if o.type != 'MESH': continue
        o.data.materials.clear(); o.data.materials.append(land(k == 'land-near'))
for o in surface:
    if o.type == 'MESH': o.data.materials.clear(); o.data.materials.append(road())
for o in lines:
    if o.type == 'MESH':
        mats = {'yellow': paint('yellow', (.78, .40, .03, 1)), 'white': paint('white', (.78, .78, .75, 1))}
        for s in o.material_slots: s.material = mats['yellow' if 'yellow' in s.material.name else 'white']
        o.data.transform(Matrix.Translation((0, 0, .002)))

if os.path.exists(f'{SRC}/walls.glb'):
    n = Nodes('wall'); uv = n.add('UVMap').outputs[0]; a = n.scan('stone_wall', uv, 2.4); at = n.add('NewGeometry').outputs['Position']; tone = n.mix(.6, n.add('HueSaturation', None, Saturation=.45, Value=1.25, Color=a['diff']).outputs[0], n.mix(n.noise(at, .7, 6.), (.5, .48, .45, 1), (1, .98, .94, 1)), 'MULTIPLY')
    m = n.finish(n.add('BsdfPrincipled', None, Base_Color=tone, Roughness=.9, Normal=n.add('Bump', None, Strength=1., Distance=.12, Height=a['disp']).outputs[0]).outputs[0], None)
    for o in load('walls'):
        if o.type == 'MESH': o.data.materials.clear(); o.data.materials.append(m)

x, y, z, dx, dz, bank = st['track'][opt['at'] - st['start']]; ahead, right = Vector((dx, -dz, 0)), Vector((-dz, -dx, 0)); lat = st['lane']; spot = B(x, y, z) + right * lat; spot.z += lat * bank
eye = spot - ahead * 6.6 - right * 3.1 + Vector((0, 0, 1.19)); look = spot - right * 1.6 + ahead * 4 + Vector((0, 0, 1.19))
if opt['view'] == 'verge':  # from the left edge of the road, some way behind the car
    q = st['track'][opt['at'] - 5 - st['start']]; e, f = B(*q[:3]), Vector((q[3], -q[4], 0)); eye = e - Vector((-q[4], -q[3], 0)) * (st['half'] + .75) + Vector((0, 0, 1.02)); look = eye + f * 20 + Vector((-q[4], -q[3], 0)) * 3.7 + Vector((0, 0, 1.0))

# ---- plants: the game's own places, with whole scans standing in them
bank_ = {}
def scan(model, names):
    f = f'{SCANS}/models/{model}/{model}.blend'; need = [k for k in names if k not in bank_]
    if need:
        with bpy.data.libraries.load(f) as (a, b): b.objects = [k for k in need if k in a.objects]
        for o in b.objects: o.parent = None; bank_[o.name] = o.data
    return [bank_[k] for k in names]
def tall(me): v = np.empty(len(me.vertices) * 3, 'f'); me.vertices.foreach_get('co', v); v = v.reshape(-1, 3); return v[:, 2].max() - max(0, v[:, 2].min())
heights = {}
place = bpy.data.collections.new('plants'); scene.collection.children.link(place); count = 0
def stand(me, at, turn, size, high=None, tilt=0.):
    global count
    if high: heights.setdefault(me.name, tall(me)); size = high * size / heights[me.name]
    o = bpy.data.objects.new(me.name, me); o.location = at; o.rotation_euler = (rnd.uniform(-tilt, tilt), rnd.uniform(-tilt, tilt), turn); o.scale = (size,) * 3; place.objects.link(o); count += 1
def far(p): return (p - eye).length
view = lambda p, margin=.0: (p - eye).normalized().dot(ahead) > margin or far(p) < 45  # what stands behind the camera still throws shadows close by
KINDS = dict(fir_a=(('pine_tree_01', ['pine_tree_01_a_LOD1', 'pine_tree_01_c_LOD1']), ('pine_tree_01', ['pine_tree_01_b_LOD2', 'pine_tree_01_c_LOD2']), 20.), fir_b=(('fir_tree_01', ['fir_tree_01_b_LOD0', 'fir_tree_01_c_LOD0']), ('fir_tree_01', ['fir_tree_01_b_LOD1', 'fir_tree_01_c_LOD1']), 16.), fir_young=(('fir_sapling_medium', [f'fir_sapling_medium_{c}_LOD0' for c in 'bc']), ('fir_sapling_medium', ['fir_sapling_medium_a_LOD1', 'fir_sapling_medium_b_LOD1']), 8.), tree_round=(('tree_small_02', ['tree_small_02_LOD1']), ('tree_small_02', ['tree_small_02_LOD1']), 5.))
def tree(kind, p, a, s): near_, far_, high = KINDS[kind]; stand(rnd.choice(scan(*(near_ if far(p) < opt['near'] else far_))), p, a, s, high, .03)
for kind in KINDS:
    for px, py, pz, a, s in plants[kind]:
        p = B(px, py, pz)
        if view(p): tree(kind, p, a, s)

def corners(o):
    """Every corner of a mesh, as the scene has it: place, the way it faces, and its colour."""
    me, n = o.data, len(o.data.vertices); co, no = np.empty(n * 3, 'f'), np.empty(n * 3, 'f'); me.vertices.foreach_get('co', co); me.vertices.foreach_get('normal', no); R = np.array(o.matrix_world.to_3x3())
    layer = me.color_attributes.active_color or me.color_attributes[0]; ca = np.empty(len(layer.data) * 4, 'f'); layer.data.foreach_get('color', ca); ca = ca.reshape(-1, 4)
    if layer.domain == 'CORNER': li = np.empty(len(me.loops), 'i'); me.loops.foreach_get('vertex_index', li); t = np.zeros((n, 4), 'f'); t[li] = ca; ca = t
    layer.name = 'Color'; return co.reshape(-1, 3) @ R.T + np.array(o.matrix_world.translation), no.reshape(-1, 3) @ R.T, ca
bpy.context.view_layer.update(); lands = {k: corners(next(o for o in ground[k] if o.type == 'MESH')) for k in ground}; g = np.random.default_rng(3); E3, A3 = np.array(eye), np.array(ahead)
def around(k, reach, front=-.05): co, no, ca = lands[k]; d = np.linalg.norm(co - E3, axis=1); f = (co - E3) @ A3 / np.maximum(d, 1e-3); return co, no, ca, d, (d < reach) & ((f > front) | (d < 30))
def clumps(co, size, seed): from mathutils import noise as N; return np.array([N.noise(Vector((x / size + seed, y / size, 0))) for x, y in co[:, :2]])
def spread(idx, co, gap, most):  # no two closer than `gap`
    cells, out = {}, []
    for i in g.permutation(idx):
        c = tuple(np.floor(co[i] / gap).astype(int))
        if any((np.linalg.norm(co[i] - co[q]) < gap) for a in (-1, 0, 1) for b in (-1, 0, 1) for e in (-1, 0, 1) for q in cells.get((c[0] + a, c[1] + b, c[2] + e), ())): continue
        cells.setdefault(c, []).append(i); out.append(i)
        if len(out) >= most: break
    return out

if opt['cliffs']:  # scanned rock faces let into the steep ground, so that its outline breaks up like real rock
    done = 0
    for k, reach, gap, big in (('land-near', 170, 3.6, 1.), ('land-mid', 520, 10., 2.4)):
        co, no, ca, d, ok = around(k, reach); ok &= (no[:, 2] < .78) & (ca[:, 3] < .84)
        if k == 'land-mid': ok &= d > 120
        for i in spread(np.nonzero(ok)[0], co, gap, 1500):
            N = Vector(no[i]); wide = rnd.random() < .55; me = scan('namaqualand_cliff_02' if wide else 'namaqualand_cliff_01', [f'namaqualand_cliff_0{2 if wide else 1}_LOD{0 if d[i] < 45 else 1 if d[i] < 110 else 2}'])[0]
            o = bpy.data.objects.new('cliff', me); size = big * rnd.uniform(.55, 1.05) * (.62 if wide else 1.05); flat = Vector((N.x, N.y, 0)).normalized(); lean = math.asin(max(-1, min(1, N.z))) - .42  # the scans lean back a little by themselves
            m = Matrix.Rotation(math.atan2(flat.x, -flat.y) + rnd.uniform(-.35, .35), 4, 'Z') @ Matrix.Rotation(-lean + rnd.uniform(-.12, .12), 4, 'X') @ Matrix.Rotation(rnd.uniform(-.25, .25), 4, 'Y'); o.matrix_world = Matrix.Translation(Vector(co[i]) - N * (rnd.uniform(-.25, .3) if d[i] < 60 else rnd.uniform(-.1, .75)) * size * (.6 if ca[i, 3] > .6 else 1) - Vector((0, 0, 2.3 * size))) @ m @ Matrix.Diagonal((size * rnd.choice((-1, 1)), size, size, 1)); place.objects.link(o); done += 1
    print('cliff pieces:', done)
if opt['forest']:
    KINDS['fir_a'] = (('pine_tree_01', ['pine_tree_01_a_LOD1', 'pine_tree_01_b_LOD1', 'pine_tree_01_c_LOD1']), ('pine_tree_01', ['pine_tree_01_a_LOD2', 'pine_tree_01_c_LOD2']), 25.); opt['near'] = 45
    for k, reach, gap, most in (('land-near', 170, 3.1, 1500), ('land-mid', 520, 5.5, 2600)):
        co, no, ca, d, ok = around(k, reach, -.3); ok &= (no[:, 2] > .6) & (ca[:, 3] < .8 if k == 'land-near' else ca[:, 3] < .2) & (d > 5)
        if k == 'land-mid': ok &= d > 100
        for i in spread(np.nonzero(ok)[0], co, gap, most): kind = rnd.choices(('fir_a', 'fir_b', 'fir_young'), (6, 2.4, 2.6))[0]; tree(kind, Vector(co[i]) - Vector((0, 0, .15)), rnd.uniform(0, 6.28), rnd.uniform(.72, 1.25))
elif opt['more']:  # thicker growth than the browser could draw
    for k, reach, gap, most in (('land-near', 200, 4.4, 420), ('land-mid', 650, 8., 1500)):
        co, no, ca, d, ok = around(k, reach); ok &= (no[:, 2] > .76) & (ca[:, 3] < .3)
        if k == 'land-mid': ok &= d > 90
        idx = np.nonzero(ok)[0]; idx = idx[clumps(co[idx], 38, 5) + .55 * ca[idx, 0] > .12]
        for i in spread(idx, co, gap, most): tree(rnd.choices(('fir_a', 'fir_b', 'fir_young', 'tree_round'), (5, 3, 2.5, .6))[0], Vector(co[i]) - Vector((0, 0, .15)), rnd.uniform(0, 6.28), rnd.uniform(.6, 1.2))
    for k, reach, gap, most in (('land-near', 150, 1.5, 3200), ('land-mid', 420, 4., 3000)):
        co, no, ca, d, ok = around(k, reach); ok &= (no[:, 2] > .62) & (ca[:, 3] < .8)
        if k == 'land-mid': ok &= d > 90
        idx = np.nonzero(ok)[0]; idx = idx[clumps(co[idx], 9, 1) + .5 * ca[idx, 1] > .22]
        for i in spread(idx, co, gap, most): stand(rnd.choice(scan('searsia_burchellii', [f'searsia_burchellii_{c}_LOD{0 if d[i] < 30 else 2}' for c in ('small', 'medium')])), Vector(co[i]) - Vector((0, 0, .08)), rnd.uniform(0, 6.28), rnd.uniform(.5, 1.7), 1., .1)
for px, py, pz, a, s in plants['bush']:
    p = B(px, py, pz); d = far(p)
    if d < 420 and view(p): stand(rnd.choice(scan('searsia_burchellii', [f'searsia_burchellii_{k}_LOD{0 if d < 40 else 2}' for k in ('small', 'medium', 'large')])), p, a, s * .62, 1., .08)
shrubs = [('searsia_lucida', f'searsia_lucida_{k}_LOD0', .75) for k in 'cdefg'] + [('shrub_02', f'shrub_02_{k}_LOD0', .6) for k in 'abcd'] + [('wild_rooibos_bush', f'wild_rooibos_bush_{k}', .5) for k in 'abcde']
for k in range(6):
    for px, py, pz, a, s in plants[f'shrub{k}']:
        p = B(px, py, pz)
        if far(p) < 130 and view(p): model, name, high = shrubs[(k * 3 + rnd.randrange(3)) % len(shrubs)]; stand(scan(model, [name])[0], p, a, rnd.uniform(.7, 1.35), high, .1)
stones = [('namaqualand_boulder_02', 'namaqualand_boulder_02_LOD0'), ('namaqualand_boulder_03', 'namaqualand_boulder_03_LOD0'), ('namaqualand_boulder_05', 'namaqualand_boulder_05_LOD0')] + [('rock_moss_set_01', f'rock_moss_set_01_rock0{k}') for k in range(1, 7)]
for k in range(3):
    for px, py, pz, a, s in plants[f'stone{k}']:
        p = B(px, py, pz)
        if far(p) < 220 and view(p): model, name = rnd.choice(stones); stand(scan(model, [name])[0], p - Vector((0, 0, .1)), a, .22 * s + .08, None, .5)

# Grass and pebbles by the thousand, close to the camera only.
co, no, ca, d, ok = around('land-near', 75, .1); fwd = (co - E3) @ A3; ok &= (no[:, 2] > .78) & (ca[:, 3] < .86); idx = np.nonzero(ok)[0]
if len(idx) and not opt['forest']:
    p = 1 / (4 + d[idx]) ** 1.1 * (.15 + ca[idx, 1]) * np.where(ca[idx, 3] > .78, .2, 1) * np.clip(clumps(co[idx], 3.5, 2) + .35, .03, 1); pick = g.choice(idx, opt['grass'], p=p / p.sum()); tufts = scan('grass_medium_02', [f'grass_medium_02_{k}' for k in 'abcde'])
    for i in pick: stand(rnd.choice(tufts), Vector(co[i]) + Vector((rnd.uniform(-.3, .3), rnd.uniform(-.3, .3), -.02)), rnd.uniform(0, 6.28), rnd.uniform(.45, 1.15), None, .15)
    ok = (d < 45) & (fwd > 0) & (ca[:, 3] > .7) & (ca[:, 3] < .985) & (no[:, 2] > .7); idx = np.nonzero(ok)[0]; pebbles = scan('namaqualand_stones_01', [f'namaqualand_stones_01_{k}_LOD1' for k in 'abcde'])
    if len(idx):
        for i in g.choice(idx, 5000): stand(rnd.choice(pebbles), Vector(co[i]) + Vector((rnd.uniform(-.3, .3), rnd.uniform(-.3, .3), .02)), rnd.uniform(0, 6.28), rnd.uniform(.15, .8), None, 3.)
print('standing:', count)

# ---- needles, twigs and bark lying on the ground, every one a real shape, thickest off the road and straying over its edge
def litter(name, many, wide, seed, twigs):
    g = np.random.default_rng(seed); V, F, C = [], [], []; tones = np.array([(.23, .105, .035), (.16, .07, .024), (.30, .16, .06), (.10, .05, .02), (.33, .21, .09), (.055, .032, .018), (.17, .15, .04)])
    def strip(at, a, long, w, curl, rise, tone, seg=4):
        n = len(V); p = np.array(at, float); q = a; h = np.array((-math.sin(a), math.cos(a), 0))
        for k in range(seg + 1):
            t = k / seg; lift = math.sin(t * math.pi) * rise[0] + t * rise[1]; side = np.array((-math.sin(q), math.cos(q), .35 * math.sin(k + seed))) * w * (1 - .75 * t * t) / 2; c = p + (0, 0, lift); V.extend((c - side, c + side)); C.extend((tone * (.75 + .5 * t),) * 2); p = p + np.array((math.cos(q), math.sin(q), 0)) * long / seg; q += curl / seg
            if k: F.append((n + 2 * k - 2, n + 2 * k - 1, n + 2 * k + 1, n + 2 * k))
    for _ in range(many):
        rr, a = wide * math.sqrt(g.random()) / 2, g.random() * 6.283; at = (rr * math.cos(a), rr * math.sin(a), g.random() ** 2 * .022 + .001); tone = tones[g.choice(7, p=(.28, .22, .16, .14, .08, .08, .04))] * g.uniform(.7, 1.25)
        strip(at, g.random() * 6.283, g.uniform(.04, .13), g.uniform(.002, .0065), g.normal(0, 1.5), (g.uniform(0, .014), g.normal(0, .009)), tone)
    for _ in range(twigs):
        a = g.random() * 6.283; at = np.array((*g.uniform(-wide / 2, wide / 2, 2), g.uniform(.004, .02))); L = g.uniform(.1, .3); strip(at, a, L, g.uniform(.004, .008), g.normal(0, .8), (.02, 0), np.array((.045, .034, .026)), 6)
        for _ in range(3): t = g.uniform(.2, .8); strip(at + np.array((math.cos(a), math.sin(a), 0)) * L * t + (0, 0, .015), a + g.choice((-1, 1)) * g.uniform(.5, 1.1), L * .35, .003, g.normal(0, .8), (.01, .015), np.array((.05, .038, .03)), 3)
    me = bpy.data.meshes.new(name); me.from_pydata([tuple(v) for v in V], [], F); at = me.color_attributes.new('tone', 'FLOAT_COLOR', 'POINT'); at.data.foreach_set('color', np.c_[np.array(C), np.ones(len(C))].astype('f').ravel()); me.materials.append(NEEDLE); return me
if opt['forest']:
    n = Nodes('needle'); tone = n.add('Attribute', dict(attribute_name='tone')).outputs['Color']; tone = n.mix(.55, tone, n.mix(n.add('ObjectInfo').outputs['Random'], (.55, .5, .46, 1), (1.25, 1.1, .95, 1)), 'MULTIPLY'); d_ = n.add('BsdfPrincipled', None, Base_Color=tone, Roughness=.62).outputs[0]; NEEDLE = n.finish(n.add('MixShader', None, i0=.22, i1=d_, i2=n.add('BsdfTranslucent', None, Color=tone).outputs[0]).outputs[0])
    thick = [litter(f'litter{k}', 1500, 1.3, k, 3) for k in range(5)]; thin = [litter(f'stray{k}', 150, 1.1, 20 + k, 1) for k in range(6)]; few = [litter(f'few{k}', 16, 1.2, 40 + k, k % 2) for k in range(5)]
    from mathutils.bvhtree import BVHTree
    trees_ = []
    for o in (*ground['land-near'], *surface):
        if o.type == 'MESH': v = [o.matrix_world @ q.co for q in o.data.vertices] if len(o.data.vertices) < 2e5 else None; co = lands['land-near'][0] if v is None else v; trees_.append(BVHTree.FromPolygons(co.tolist() if v is None else v, [tuple(p.vertices) for p in o.data.polygons]))
    from mathutils import noise as N
    def lay(me, s_, lat, size):
        t = st['track']; i = int(s_); u = s_ - i; p, q = t[i], t[i + 1]; x = p[0] + (q[0] - p[0]) * u - p[4] * lat; z = p[2] + (q[2] - p[2]) * u + p[3] * lat; top = max((h for h in (b.ray_cast(Vector((x, -z, p[1] + 30)), Vector((0, 0, -1))) for b in trees_) if h[0]), key=lambda h: h[0].z, default=None)
        if top is None: return
        nn = top[1] if top[1].z > 0 else -top[1]; o = bpy.data.objects.new(me.name, me); o.matrix_world = Matrix.Translation(top[0] + Vector((0, 0, .004))) @ nn.to_track_quat('Z', 'Y').to_matrix().to_4x4() @ Matrix.Rotation(rnd.uniform(0, 6.28), 4, 'Z') @ Matrix.Diagonal((size, size, size * rnd.uniform(.7, 1.6), 1)); place.objects.link(o)
    here = opt['at'] - 6 - st['start']; half, gap = st['half'], st['gap']; laid = 0
    for side in (-1, 1):
        for a, b, step in ((-2, 14, .42), (14, 40, .8), (40, 100, 1.7)):  # metres ahead
            m = a
            while m < b:
                s_ = here + m / gap; m += step * .9; wander = N.noise(Vector((s_ * gap * .16, side * 9., 0))) * 1.1 + N.noise(Vector((s_ * gap * .7, side * 5., 3))) * .45; edge_ = half - .42 + wander * .9
                if s_ + 2 > len(st['track']) or s_ < 1: continue
                lat = edge_
                while lat < half + (13 if b < 90 else 9): lay(rnd.choice(thick), s_ + rnd.uniform(-.1, .1), side * (lat + rnd.uniform(0, step)), rnd.uniform(.9, 1.3) * (1.6 if step > 1 else 1)); laid += 1; lat += step
                for _ in range(6): lay(rnd.choice(thin), s_ + rnd.uniform(-.15, .15), side * (edge_ + .25 - abs(rnd.gauss(0, .75))), rnd.uniform(.7, 1.15)); laid += 1
                for _ in range(2): lay(rnd.choice(few), s_, side * (edge_ - rnd.uniform(.2, 2.4)), 1.); laid += 1
    for k in range(260): m = rnd.uniform(1, 60); lay(rnd.choice(scan('dry_branches_medium_01', [f'dry_branches_medium_01_{c}' for c in 'abc']) + scan('bark_debris_01', [f'bark_debris_01_{c}_LOD2' for c in 'abcd'])), here + m / gap, rnd.choice((-1, 1)) * (half + rnd.uniform(.4, 11)), rnd.uniform(.5, 1.3))
    for k in range(150): m = rnd.uniform(3, 90); lay(rnd.choice(scan('fern_02', [f'fern_02_{c}' for c in 'abcd'])), here + m / gap, rnd.choice((-1, 1)) * (half + rnd.uniform(3.2, 14)), rnd.uniform(.5, 1.2))
    print('litter patches:', laid)

# ---- the car, from the game's own model, with proper paint and glass
car = load('car'); roots = [o for o in car if o.parent is None]; pose = Matrix.Translation(spot + Vector((0, 0, .44))) @ Matrix.Rotation(math.atan2(-ahead.x, ahead.y), 4, 'Z') @ Matrix.Rotation(-math.atan(bank), 4, 'Y')
whole = bpy.data.objects.new('whole car', None); scene.collection.objects.link(whole); bpy.context.view_layer.update()
hubs, spins = [], []  # each wheel turns round the middle of its rim
for o in car:
    if o.type == 'MESH' and any(m.material and m.material.name.startswith('Rims') for m in o.material_slots): c = sum((o.matrix_world @ Vector(b) for b in o.bound_box), Vector()) / 8; (all((c - h).length > .4 for h in hubs) and hubs.append(c))
for h in hubs:
    e = bpy.data.objects.new('hub', None); scene.collection.objects.link(e); e.parent = whole; e.location = h; spins.append(e); bpy.context.view_layer.update()
    for o in car:
        if o.type != 'MESH' or o.parent in spins: continue
        c = sum((o.matrix_world @ Vector(b) for b in o.bound_box), Vector()) / 8
        if abs(c.y - h.y) < .05 and abs(c.z - h.z) < .05 and abs(c.x - h.x) < .3: m = o.matrix_world.copy(); o.parent = e; o.matrix_parent_inverse = Matrix.Identity(4); o.matrix_basis = Matrix.Translation(-h) @ m
for o in roots: o.parent = o.parent or whole
whole.matrix_world = pose; roots = [whole]; print('wheels:', len(hubs))
def drive(m):
    """Where the car is `m` metres further along its lane."""
    t = st['track']; s_ = opt['at'] - st['start'] + m / st['gap']; i = int(math.floor(s_)); u = s_ - i; a, b = t[i], t[i + 1]; q = [a[k] + (b[k] - a[k]) * u for k in range(6)]; f, rr = Vector((q[3], -q[4], 0)).normalized(), Vector((-q[4], -q[3], 0)).normalized(); climb = (b[1] - a[1]) / st['gap']
    p = B(*q[:3]) + rr * st['lane']; p.z += st['lane'] * q[5]; return Matrix.Translation(p + Vector((0, 0, .44))) @ Matrix.Rotation(math.atan2(-f.x, f.y), 4, 'Z') @ Matrix.Rotation(math.atan(climb), 4, 'X') @ Matrix.Rotation(-math.atan(q[5]), 4, 'Y'), p, f, rr
for m in {s.material for o in car if o.type == 'MESH' for s in o.material_slots if s.material}:
    p = next((n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None); name = m.name.split('.')[0]
    if not p: continue
    I = p.inputs
    if name == 'paint':
        flake = m.node_tree.nodes.new('ShaderNodeTexVoronoi'); flake.inputs['Scale'].default_value = 900; geo = m.node_tree.nodes.new('ShaderNodeTexCoord'); m.node_tree.links.new(geo.outputs['Object'], flake.inputs['Vector']); nm = m.node_tree.nodes.new('ShaderNodeBump'); nm.inputs['Strength'].default_value = .04; nm.inputs['Distance'].default_value = .001; m.node_tree.links.new(flake.outputs[1], nm.inputs['Height']); m.node_tree.links.new(nm.outputs[0], I['Normal'])
        I['Metallic'].default_value = .5; I['Base Color'].default_value = tuple(v ** 1.35 for v in I['Base Color'].default_value[:3]) + (1,); I['Roughness'].default_value = .32; I['Coat Weight'].default_value = 1; I['Coat Roughness'].default_value = .015; I['Coat IOR'].default_value = 1.55
    if name == 'paint' and opt['paint']: I['Base Color'].default_value = tuple((int(opt['paint'][k:k + 2], 16) / 255) ** 2.2 for k in (0, 2, 4)) + (1,)
    if name in ('Achterlicht_wit', 'brake', 'GlassRedMtl', 'Lights') and opt['fog']: I['Emission Color'].default_value = (1, .02, .008, 1); I['Emission Strength'].default_value = 5 if name in ('brake', 'Achterlicht_wit') else .25
    if name == 'glass':
        for k in ('Base Color', 'Alpha', 'Roughness', 'Metallic'):
            for l in list(I[k].links): m.node_tree.links.remove(l)
        I['Base Color'].default_value = (.006, .008, .009, 1); I['Alpha'].default_value = .62; I['Roughness'].default_value = .01; I['Metallic'].default_value = 0; I['Coat Weight'].default_value = 1; I['Coat Roughness'].default_value = .0

# ---- light: a photographed sky, turned so that its sun stands where the game's does
h = (opt['hour'] - 12) * math.pi / 12; LAT, DEC = math.radians(36), math.radians(10); sun = Vector((-math.cos(DEC) * math.sin(h), 0, 0)); sz = -(math.cos(LAT) * math.sin(DEC) - math.sin(LAT) * math.cos(DEC) * math.cos(h)); sun = Vector((sun.x, -sz, math.sin(LAT) * math.sin(DEC) + math.cos(LAT) * math.cos(DEC) * math.cos(h)))
img = bpy.data.images.load(f'{SCANS}/hdri/{opt["hdri"]}'); W, H = img.size; px = np.empty(W * H * 4, 'f'); img.pixels.foreach_get(px); lum = px.reshape(H, W, 4)[:, :, :3].sum(2); j, i = np.unravel_index(lum.argmax(), lum.shape); az = -((i + .5) / W - .5) * 2 * math.pi  # where the picture's sun is, measured from +x
print('sky: sun at', round((j + .5) / H * 180 - 90, 1), 'degrees up, brightest', float(lum.max()), '; game sun', round(math.degrees(math.asin(sun.normalized().z)), 1))
world = bpy.data.worlds.new('sky'); scene.world = world; world.use_nodes = True; t = world.node_tree; e = t.nodes.new('ShaderNodeTexEnvironment'); e.image = img; mp = t.nodes.new('ShaderNodeMapping'); tc = t.nodes.new('ShaderNodeTexCoord'); bg = t.nodes['Background']
# Mapping turns the direction looked up, so by the difference between the two suns.
toward = math.atan2(ahead.y, ahead.x) - math.radians(opt['sunrel']) if opt['sunrel'] < 999 else math.atan2(sun.y, sun.x); mp.inputs['Rotation'].default_value = (0, 0, az - toward); t.links.new(tc.outputs['Generated'], mp.inputs['Vector']); t.links.new(mp.outputs[0], e.inputs[0]); t.links.new(e.outputs[0], bg.inputs[0]); bg.inputs[1].default_value = opt['sky']

if opt['fog']:  # air that catches the light; `fog` is how many metres until two thirds of it is lost
    bpy.ops.mesh.primitive_cube_add(size=1, location=(eye.x, eye.y, eye.z + 40)); box = bpy.context.object; box.scale = (1100, 1100, 130); v = bpy.data.materials.new('air'); v.use_nodes = True; v.node_tree.nodes.clear(); q = v.node_tree.nodes.new('ShaderNodeVolumePrincipled'); q.inputs['Density'].default_value = 1 / opt['fog']; q.inputs['Anisotropy'].default_value = .55; q.inputs['Color'].default_value = (.93, .96, 1, 1); u = v.node_tree.nodes.new('ShaderNodeOutputMaterial'); v.node_tree.links.new(q.outputs[0], u.inputs['Volume']); box.data.materials.append(v); scene.cycles.volume_bounces = 1

# ---- camera and picture
cam = bpy.data.cameras.new('cam'); co_ = bpy.data.objects.new('cam', cam); scene.collection.objects.link(co_); scene.camera = co_; cam.sensor_fit = 'VERTICAL'; cam.angle = math.radians(opt['fov']); cam.clip_end = 40000; co_.location = eye; co_.rotation_euler = (look - eye).to_track_quat('-Z', 'Y').to_euler()
cam.dof.use_dof = True; cam.dof.focus_distance = 6.5; cam.dof.aperture_fstop = 11
if opt['shutter']:  # both move forward together: the car stays sharp and the road streams past
    for o in [co_, *roots]:
        at = o.location.copy()
        for f, k in ((0, -1), (2, 1)): o.location = at + ahead * .5 * k; o.keyframe_insert('location', frame=f)
        o.location = at
    scene.frame_set(1); scene.render.use_motion_blur = True; scene.render.motion_blur_shutter = opt['shutter']
r = scene.render; r.engine = 'CYCLES'; r.resolution_x = opt['width']; r.resolution_y = opt['width'] * 9 // 16; c = scene.cycles; c.samples = opt['samples']; c.use_adaptive_sampling = True; c.adaptive_threshold = .03; c.use_denoising = True; c.denoiser = 'OPENIMAGEDENOISE'; c.max_bounces = 7; c.transparent_max_bounces = 24; c.sample_clamp_indirect = 8; r.use_persistent_data = False
r.use_simplify = True; c.texture_limit_render = str(opt['texture'])
scene.view_settings.view_transform = 'AgX'; scene.view_settings.look = 'AgX - Medium High Contrast'; scene.view_settings.exposure = opt['exposure']
if opt['film']:
    # Moving pictures at 24 a second, one file each in the folder OUT. pass: a fixed camera, the car goes by; only what is near it is drawn, to be laid over
    # a picture of the empty road (frame 0). chase: behind the car. edge: slowly along the needles at the road's edge.
    from bpy_extras.object_utils import world_to_camera_view as seen
    os.makedirs(OUT, exist_ok=True); r.use_persistent_data = True; r.use_motion_blur = True; r.motion_blur_shutter = .5; pace = dict(chase=21., edge=0.).get(opt['film'], 17.) / 24; start = dict(chase=-4.).get(opt['film'], -13.); radius = .363
    prefs = bpy.context.preferences.edit; prefs.keyframe_new_interpolation_type = 'LINEAR'; co_.rotation_mode = whole.rotation_mode = 'QUATERNION'; was = None
    for f in range(opt['first'] - 2, opt['last'] + 3):
        m = start + pace * f; at, p, fw, rr = drive(m); whole.matrix_world = at; whole.keyframe_insert('location', frame=f); whole.keyframe_insert('rotation_quaternion', frame=f)
        for e in spins: e.rotation_euler = (-m / radius, 0, 0); e.keyframe_insert('rotation_euler', frame=f)
        if opt['film'] == 'chase': u = f / 24; back = drive(m - 6.4 + .5 * u); e_ = back[1] - back[3] * (1.7 - .5 * u) + Vector((0, 0, .78 + .012 * math.sin(f * 1.9))); to = drive(m + 5)[1] - rr * .9 + Vector((0, 0, .95)); q = (to - e_).to_track_quat('-Z', 'Y')
        elif opt['film'] == 'edge': u = f / 24; w = drive(-13 + .55 * u); e_ = w[1] - w[3] * (st['lane'] + 3.95) + Vector((0, 0, .2 + .05 * u)); q = (w[1] + w[2] * 7 - w[3] * (st['lane'] + 2.6) + Vector((0, 0, .3 + .16 * u)) - e_).to_track_quat('-Z', 'Y'); cam.angle = math.radians(34); cam.dof.focus_distance = 1.5; cam.dof.aperture_fstop = 2.8
        else: continue
        if was: q.make_compatible(was)
        was = q.copy(); co_.location = e_; co_.rotation_quaternion = q; co_.keyframe_insert('location', frame=f); co_.keyframe_insert('rotation_quaternion', frame=f)
    if opt['film'] == 'pass': co_.rotation_quaternion = (look - eye).to_track_quat('-Z', 'Y')
    everything = [whole, *whole.children_recursive]
    for f in range(opt['first'], opt['last'] + 1, opt['every']):
        path = os.path.abspath(f'{OUT}/{f:04d}.png')
        if os.path.exists(path): continue
        scene.frame_set(f); empty = opt['film'] == 'edge' or opt['film'] == 'pass' and f == 0; r.use_border = False; c.samples = opt['samples'] * (3 if opt['film'] == 'pass' and not f else 1)
        for o in everything: o.hide_render = empty
        if opt['film'] == 'pass' and f:
            pts = []
            for g_ in (f - 1, f, f + 1):
                at = drive(start + pace * g_)[0]
                for X in (-1.1, 1.1):
                    for Y in (-2.5, 2.5):
                        for Z in (-.5, 1.): pts.append(seen(scene, co_, at @ Vector((X, Y, Z))))
            pts = [q for q in pts if q.z > .2]
            if not pts: continue
            x0, x1, y0, y1 = min(q.x for q in pts), max(q.x for q in pts), min(q.y for q in pts), max(q.y for q in pts); w, h = x1 - x0, y1 - y0; x0, x1, y0, y1 = max(0, x0 - .35 * w - .02), min(1, x1 + .35 * w + .02), max(0, y0 - .75 * h - .02), min(1, y1 + .4 * h + .02)
            if x1 <= x0 or y1 <= y0: continue
            r.use_border = True; r.use_crop_to_border = False; r.border_min_x, r.border_max_x, r.border_min_y, r.border_max_y = x0, x1, y0, y1; json.dump([x0, x1, y0, y1], open(path[:-3] + 'json', 'w'))
        r.filepath = path; r.image_settings.color_mode = 'RGB'; bpy.ops.render.render(write_still=True)
else: r.filepath = os.path.abspath(OUT); bpy.ops.render.render(write_still=True)
if opt['save']: bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(opt['save']))
