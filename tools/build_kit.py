"""Packs the highway scenery into src/scenery/kit.bin: free prefabs and photo textures (see CREDITS.md), plus road hardware
modelled here. Run inside Blender's Python:
    python -I tools/build_kit.py polyhaven_dir facade_zip_dir tree_card_dir out.bin
Same file layout as the cars (tools/build_cars.py). Metres; in the game X is right, Y up and -Z forward.
"""
import bpy, bmesh, glob, gzip, io, json, math, mathutils, struct, sys, zipfile
import numpy as np
from PIL import Image

ph, acg, cards, out = sys.argv[-4:]
images, names, parts, mats, data, at = [], {}, [], {}, [], 0
def picture(name, im, size=1024, quality=84):
    im = im.convert('RGBA' if 'A' in im.getbands() else 'RGB'); im.thumbnail((size, size)) if im.size[0] == im.size[1] else None
    b = io.BytesIO(); im.save(b, 'WEBP', quality=quality, method=6, exact=True); images.append(b.getvalue()); names[name] = len(images) - 1; return names[name]
tex = lambda n, m: Image.open(f'{ph}/tex/{n}_{m}.jpg')
def pair(name, n, size=1024): picture(name, tex(n, 'Diffuse'), size); picture(name + '_n', tex(n, 'nor_gl').convert('RGB'), size, 80)
pair('asphalt', 'asphalt_04'); pair('grass', 'leafy_grass'); pair('floor', 'forest_ground_04', 512); pair('rock', 'aerial_rocks_02'); pair('concrete', 'concrete_layers_02', 512)
c = np.array(Image.open(f'{cards}/canopy.png').convert('RGB')).astype(np.float32) # overlap shifted copies until the forest closes up
for dx, dy in ((317, 141), (150, 611), (690, 377), (467, 803)): r = np.roll(np.rot90(c, dx % 4), (dx, dy), (0, 1)); c = np.where(r.sum(2, keepdims=True) > c.sum(2, keepdims=True), r, c)
picture('canopy', Image.fromarray(np.clip(c * 1.25, 0, 255).astype(np.uint8)))
trees = {}
for f in sorted(f'{cards}/{n}.json' for n in ('fir', 'small', 'young', 'bush')):
    for k, v in json.load(open(f)).items(): trees[k] = v; im = Image.open(f'{cards}/{k}.png'); picture(k, im.resize((1024, 512)) if k.startswith('bush') else im, 2048, 78)
# Two facade sheets, colours and night-time light, eight buildings each 1024 square in one 4096x2048 picture.
FACADES = ['006', '018A', '019A', '020A', '021A', '023A', '025A', '001']; A, Bk = Image.new('RGB', (4096, 2048)), Image.new('RGB', (2048, 1024))
for i, f in enumerate(FACADES):
    z = zipfile.ZipFile(f'{acg}/F{f}.zip'); get = lambda k: next((Image.open(io.BytesIO(z.read(n))).convert('RGB') for n in z.namelist() if n.endswith(f'_{k}.jpg')), None)
    A.paste(get('Color'), (i % 4 * 1024, i // 4 * 1024)); R, M = get('Roughness').resize((512, 512)).getchannel(0), get('Metalness'); M = M.resize((512, 512)).getchannel(0) if M else Image.new('L', (512, 512)); E = get('Emission'); E = E.resize((512, 512)).convert('L') if E else Image.new('L', (512, 512))
    Bk.paste(Image.merge('RGB', (E, R, M)), (i % 4 * 512, i // 4 * 512))
picture('facade', A, 4096, 74); picture('facade_m', Bk, 4096, 74)

def material(name, **k): mats[name] = dict(color=[1, 1, 1], metal=0, rough=.8) | k
material('steel', color=[.42, .44, .45], metal=.7, rough=.45); material('dark', color=[.03, .03, .033], metal=.3, rough=.6); material('glow', color=[1, .96, .88], glow=[3, 2.8, 2.4], rough=1)
material('concrete', color=[.95, .95, .92], map=names['concrete'], bump=names['concrete_n'], rough=.95); material('green', color=[.02, .4, .13], rough=.4, glow=[.02, .5, .16]); material('red', color=[.6, .02, .02], rough=.4)

def put(a):
    global at
    b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; at += len(b); data.append(b); return o
def add(group, mat, P, N, U, shade):
    """P, N: triangles in Blender axes."""
    turn = lambda V: np.stack([V[..., 0], V[..., 2], -V[..., 1]], -1); x, q = turn(P).reshape(-1, 3), turn(N).reshape(-1, 3); q = q / (np.linalg.norm(q, axis=1, keepdims=True) + 1e-9); u = U.reshape(-1, 2)
    lo, hi = x.min(0), x.max(0); size = np.maximum(hi - lo, 1e-6)
    rows = np.concatenate([np.round((x - lo) / size * 65535), np.round(q * 126), np.round(u * 4096), np.round(shade.reshape(-1, 1) * 31)], 1).astype(np.int64); rows, inv = np.unique(rows, axis=0, return_inverse=True); inv = inv.reshape(-1, 3)
    p = dict(group=group, mat=mat, lo=lo.tolist(), size=size.tolist(), verts=len(rows), tris=len(inv), wide=len(rows) > 65535)
    p['pos'] = put(np.concatenate([rows[:, :3], np.zeros((len(rows), 1), int)], 1).astype('<u2')); p['nor'] = put(np.concatenate([rows[:, 3:6], np.minimum(127, rows[:, 8:9] * 4 + 3)], 1).astype('i1'))
    p['uv'] = put((rows[:, 6:8] / 4096).astype('<f4')); p['idx'] = put(inv.astype('<u4' if p['wide'] else '<u2')); parts.append(p)

def soup(o):
    me = o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); me.calc_loop_triangles(); T = len(me.loop_triangles); L = np.empty(T * 3, int); me.loop_triangles.foreach_get('loops', L); V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', V)
    vi = np.empty(len(me.loops), int); me.loops.foreach_get('vertex_index', vi); N = np.empty(len(me.loops) * 3); me.corner_normals.foreach_get('vector', N); U = np.zeros(len(me.loops) * 2)
    if me.uv_layers: me.uv_layers[0].uv.foreach_get('vector', U)
    M = np.array(o.matrix_world); P = V.reshape(-1, 3)[vi[L]] @ M[:3, :3].T + M[:3, 3]; N = N.reshape(-1, 3)[L] @ np.linalg.inv(M[:3, :3]); return P.reshape(-1, 3, 3), N.reshape(-1, 3, 3), U.reshape(-1, 2)[L].reshape(-1, 3, 2)

def clear():
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)

# Prefabs: thinned out, keeping their own scanned pictures.
def prefab(group, folder, pick=None, faces=600, size=512, spin=0):
    clear(); bpy.ops.import_scene.gltf(filepath=f'{ph}/{folder}/{folder}.gltf'); g = json.load(open(f'{ph}/{folder}/{folder}.gltf')); pic = lambda t: Image.open(f"{ph}/{folder}/{g['images'][g['textures'][t['index']]['source']]['uri']}")
    for o in [o for o in bpy.context.scene.objects if o.type == 'MESH' and (not pick or o.name.startswith(pick))]:
        n = len(o.data.polygons); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4); bm.to_mesh(o.data); bm.free()
        for a in ('custom_normal', 'sharp_face', 'sharp_edge'):
            if a in o.data.attributes: o.data.attributes.remove(o.data.attributes[a])
        o.data.polygons.foreach_set('use_smooth', [True] * n if len(o.data.polygons) == n else [True] * len(o.data.polygons))
        if n > faces: m = o.modifiers.new('d', 'DECIMATE'); m.ratio = faces / n
        P, N, U = soup(o); m = next(m for m in g['materials'] if m['name'] == o.data.materials[0].name.split('.')[0]); p = m['pbrMetallicRoughness']; key = f"{folder}:{m['name']}"
        if key not in mats: material(key, map=picture(key, pic(p['baseColorTexture']).convert('RGB'), size), bump=picture(key + '_n', pic(m['normalTexture']).convert('RGB'), size), rough=.9)
        U[..., 1] = 1 - U[..., 1]; add(group, key, P, N, U, np.ones(P.shape[:2])); print('@', group, len(P), 'triangles')
prefab('median', 'concrete_road_barrier_02', faces=700); prefab('stripes', 'concrete_road_barrier', faces=900); prefab('cliff', 'rock_face_02', faces=1500, size=1024); prefab('boulder', 'namaqualand_boulder_05', faces=700)

# Road hardware.
made = []
def solid(mat, bevel=.01):
    def take(bm):
        me = bpy.data.meshes.new('x'); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new('x', me); bpy.context.scene.collection.objects.link(o); made.append((mat, o))
        if bevel: m = o.modifiers.new('b', 'BEVEL'); m.width = bevel; m.segments = 1; m.limit_method = 'ANGLE'
        me.polygons.foreach_set('use_smooth', [True] * len(me.polygons)); me.set_sharp_from_angle(angle=math.radians(35)); return o
    return take
def box(mat, x, y, z, w, d, h, bevel=.01, tilt=0): bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1); bmesh.ops.scale(bm, vec=(w, d, h), verts=bm.verts); bmesh.ops.rotate(bm, cent=(0, 0, 0), matrix=mathutils.Matrix.Rotation(tilt, 3, 'Y'), verts=bm.verts); bmesh.ops.translate(bm, vec=(x, y, z), verts=bm.verts); return solid(mat, bevel)(bm)
def tube(mat, line, r, sides=10):
    """A pipe along a list of points; r may be one number or one per point."""
    bm = bmesh.new(); rings = []; line = [mathutils.Vector(p) for p in line]; r = r if isinstance(r, (list, tuple)) else [r] * len(line)
    for i, p in enumerate(line):
        d = (line[min(i + 1, len(line) - 1)] - line[max(i - 1, 0)]).normalized(); q = d.to_track_quat('Z', 'X'); rings.append([bm.verts.new(p + q @ mathutils.Vector((math.cos(a) * r[i], math.sin(a) * r[i], 0))) for a in np.arange(sides) * 2 * math.pi / sides])
    for a, b in zip(rings, rings[1:]):
        for k in range(sides): bm.faces.new((a[k], a[(k + 1) % sides], b[(k + 1) % sides], b[k]))
    for e in (rings[0], rings[-1]): bm.faces.new(e)
    return solid(mat, 0)(bm)
def finish(group, ground=True):
    """Bakes soft shading where parts meet, then stores the piece."""
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 48; sc.world = sc.world or bpy.data.worlds.new('w'); sc.world.light_settings.distance = 1.5; by = {}
    for mat, o in made:
        me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); o.modifiers.clear(); o.data = me; me.materials.clear(); me.materials.append(bpy.data.materials.new('m')); me.color_attributes.new('ao', 'FLOAT_COLOR', 'CORNER'); me.color_attributes.active_color_index = 0
    for o in bpy.context.scene.objects: o.select_set(False)
    for mat, o in made: o.select_set(True)
    bpy.context.view_layer.objects.active = made[0][1]; bpy.ops.object.bake(type='AO', target='VERTEX_COLORS')
    for mat, o in made:
        P, N, _ = soup(o); me = o.data; a = np.empty(len(me.loops) * 4, np.float32); me.color_attributes['ao'].data.foreach_get('color', a); L = np.empty(len(me.loop_triangles) * 3, int); me.loop_triangles.foreach_get('loops', L); a = a.reshape(-1, 4)[L, 0]
        f = np.abs(np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])).argmax(1)[:, None, None]; U = np.where(f == 0, P[..., [1, 2]], np.where(f == 1, P[..., [0, 2]], P[..., [0, 1]])) / 3; U -= np.floor(U.reshape(-1, 2).min(0)); by.setdefault(mat, []).append((P, N, U, a.reshape(-1, 3)))
    n = 0
    for mat, l in by.items(): add(group, mat, *(np.concatenate([t[i] for t in l]) for i in range(4))); n += sum(len(t[0]) for t in l)
    print('@', group, n, 'triangles'); made.clear(); clear()
clear()

# Double-armed lamp for the middle of the road, 11 m tall.
box('steel', 0, 0, .95, .42, .42, .06); tube('steel', [(0, 0, .9), (0, 0, 4), (0, 0, 10.4)], [.13, .11, .075], 12)
for s in (-1, 1): tube('steel', [(0, 0, 10.2), (s * .5, 0, 10.72), (s * 1.4, 0, 11), (s * 3.2, 0, 11.12)], [.06, .055, .05, .045], 8); box('dark', s * 3.7, 0, 11.13, 1.05, .34, .1, .03); box('glow', s * 3.75, 0, 11.07, .8, .26, .03, 0)
finish('lamp')
# Guardrail post.
box('steel', 0, 0, .33, .12, .1, .9, .006); box('steel', -.09, 0, .62, .1, .12, .3, .006); finish('post')
# Sign gantry over one side of the road: posts, two trusses and braces.
for x in (.1, 17.2):
    for y in (-.35, .35): tube('steel', [(x, y, 0), (x, y, 7.6)], .11, 10)
    for z in np.arange(.8, 7, 1.2): tube('steel', [(x, -.35, z), (x, .35, z + .6)], .035, 6)
    box('concrete', x, 0, .1, .7, 1.4, .5, .03)
for y in (-.35, .35):
    for z in (6.4, 7.5): tube('steel', [(.1, y, z), (17.2, y, z)], .07, 8)
    for k in range(12): x = .1 + k * 1.425; tube('steel', [(x, y, 6.4), (x + .7125, y, 7.5), (x + 1.425, y, 6.4)], .032, 6)
for k in range(13): x = .1 + k * 1.425; tube('steel', [(x, -.35, 7.5), (x, .35, 7.5)], .03, 6)
finish('gantry')
# Jet fan that hangs from a tunnel roof, pointing along the road.
bm = bmesh.new(); prof = [(-1.9, .56), (-1.75, .62), (-1.0, .62), (-.95, .6), (.95, .6), (1.0, .62), (1.75, .62), (1.9, .56), (1.9, .5), (-1.9, .5)]; ring = [[bm.verts.new((math.cos(a) * r, y, math.sin(a) * r)) for a in np.arange(28) * 2 * math.pi / 28] for y, r in prof]
for a, b in zip(ring, ring[1:] + ring[:1]):
    for k in range(28): bm.faces.new((a[k], a[(k + 1) % 28], b[(k + 1) % 28], b[k]))
solid('steel', 0)(bm)
for a in np.arange(8) * math.pi / 4: box('dark', math.cos(a) * .27, 0, math.sin(a) * .27, .42, .04, .16, 0, -a)
tube('dark', [(0, -.5, 0), (0, .5, 0)], .13, 12)
for y in (-1.2, 1.2):
    for x in (-.45, .45): tube('steel', [(x, y, .42), (x * 1.15, y, 1.25)], .025, 6)
finish('fan')
# Tunnel wall light, and the emergency phone and exit sign.
box('dark', 0, 0, 0, .3, 1.5, .14, .02); box('glow', 0, 0, -.075, .2, 1.36, .02, 0); finish('light')
box('red', 0, 0, 1.35, .12, .8, 1.5, .02); box('glow', -.08, 0, 2.3, .28, .9, .34, .01); box('steel', -.02, 0, 1.3, .14, .5, .7, .01); finish('phone')
box('green', 0, 0, 2.6, .1, 1.1, .5, .01); finish('exit')
# Bridge pier: a flared head as wide as the road and a one-metre slice of column to stretch.
bm = bmesh.new(); shape = [(-15.2, 0), (15.2, 0), (15.2, -1.1), (5.2, -3.4), (-5.2, -3.4), (-15.2, -1.1)]; f = [[bm.verts.new((x, y, z)) for x, z in shape] for y in (-1.3, 1.3)]; bm.faces.new(f[0]); bm.faces.new(f[1][::-1])
for k in range(6): bm.faces.new((f[0][k], f[0][(k + 1) % 6], f[1][(k + 1) % 6], f[1][k]))
solid('concrete', .12)(bm); finish('pier'); box('concrete', 0, 0, .5, 8.4, 2.4, 1, 0); finish('column')
# Tunnel mouth: a concrete face with two arched openings, a hood ring round each and a coping on top.
arch = lambda g, n=24: [(8.15 - (7.75 + g), -1)] + [(8.15 - math.cos(a) * (7.75 + g), 3.2 + math.sin(a) * (4.6 + g)) for a in np.linspace(0, math.pi, n)] + [(8.15 + 7.75 + g, -1)]
face = box('concrete', 0, -.6, 6, 44, 1.2, 15, .08); face.modifiers.clear()
for s in (-1, 1):
    bm = bmesh.new(); pts = [(s * x, z) for x, z in arch(0)]; f = [[bm.verts.new((x, y, z)) for x, z in pts] for y in (-3, 3)]; bm.faces.new(f[0]); bm.faces.new(f[1][::-1]); n = len(pts)
    for k in range(n): bm.faces.new((f[0][k], f[0][(k + 1) % n], f[1][(k + 1) % n], f[1][k]))
    c = solid('dark', 0)(bm); made.pop(); m = face.modifiers.new('cut', 'BOOLEAN'); m.object = c; m.operation = 'DIFFERENCE'; m.solver = 'EXACT'; c.hide_render = True
    bm = bmesh.new(); a, b = arch(0), arch(.55); rings = [[bm.verts.new((s * x, y, z)) for x, z in p] for p, y in ((a, 0), (a, -2.2), (b, -2.2), (b, 0))]
    for p, q in zip(rings, rings[1:]):
        for k in range(len(p) - 1): bm.faces.new((p[k], p[k + 1], q[k + 1], q[k]))
    solid('concrete', 0)(bm)
box('concrete', 0, -.75, 13.6, 45, 1.8, .7, .06); finish('portal')

pics = []
for b in images: pics.append([at, len(b)]); data.append(b + b'\0' * (-len(b) % 4)); at += len(b) + (-len(b) % 4)
head = json.dumps(dict(parts=parts, mats=mats, images=pics, names=names, trees=trees), separators=(',', ':')).encode(); head += b' ' * (-(len(head) + 4) % 4)
open(out, 'wb').write(gzip.compress(struct.pack('<I', len(head)) + head + b''.join(data), 9, mtime=0)); print('@ bytes', len(open(out, 'rb').read()), {k: pics[v][1] // 1024 for k, v in names.items()})
