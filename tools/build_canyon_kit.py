"""Packs the canyon map's scenery: photo textures into src/scenery/canyon/*.webp, and plants, boulders, the stone tunnel mouth and the
petrol station into src/scenery/canyon/kit.bin. Free scans from Poly Haven (see CREDITS.md); the rest is modelled here.
    python -I tools/build_canyon_kit.py polyhaven_dir out_dir [textures|models]
Same file layout as kit.bin (tools/build_kit.py). Metres; in the game X is right, Y up and -Z forward."""
import bpy, bmesh, gzip, io, json, math, mathutils, os, sys
import numpy as np
from PIL import Image
ph, out = sys.argv[-3:-1] if sys.argv[-1] in ('textures', 'models') else sys.argv[-2:]; only = sys.argv[-1]
Image.MAX_IMAGE_PIXELS = None; os.makedirs(out, exist_ok=True)

if only != 'models':
    for name, n, size in (('crag', 'rock_face_03', 4096), ('strata', 'cliff_side', 4096), ('scrub', 'rocks_ground_08', 2048), ('dirt', 'dry_ground_rocks', 2048), ('gravel', 'rocky_trail', 2048), ('masonry', 'broken_wall', 4096)):
        t = lambda m: Image.open(f'{ph}/tex/{n}_{m}.jpg'); t('diff').convert('RGB').resize((size, size), Image.LANCZOS).save(f'{out}/{name}.webp', quality=82, method=6)
        half = size if size < 4096 else 2048; N = t('nor').convert('RGB').resize((half, half), Image.LANCZOS).split(); D = t('disp').convert('L').resize((half, half), Image.LANCZOS); a = np.asarray(D, np.float32); lo, hi = np.percentile(a, [1, 99]); D = Image.fromarray(np.clip((a - lo) / max(hi - lo, 1) * 255, 0, 255).astype(np.uint8))
        Image.merge('RGB', (N[0], N[1], D)).save(f'{out}/{name}_n.webp', quality=84, method=6)  # red and green: which way the surface leans; blue: how high it stands
        print('@', name)
    if only == 'textures': sys.exit()

images, names, parts, mats, data, at = [], {}, [], {}, [], 0
def picture(name, im, size, quality=84):
    im = im.convert('RGBA' if 'A' in im.getbands() else 'RGB'); im = im.resize((size, size), Image.LANCZOS); b = io.BytesIO(); im.save(b, 'WEBP', quality=quality, method=6, exact=True); images.append(b.getvalue()); names[name] = len(images) - 1; return names[name]
def material(name, **k): mats[name] = dict(color=[1, 1, 1], metal=0, rough=.8) | k
def put(a):
    global at
    b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; at += len(b); data.append(b); return o
def add(group, mat, P, N, U, shade):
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

# Plants: the scanned leaves and twigs as they are. Leaves face outwards from the middle of the bush, so light falls on it as one round thing.
for group, folder, node in (('shrub0', 'shrub_02', 'shrub_02_b'), ('shrub1', 'shrub_02', 'shrub_02_d'), ('shrub2', 'shrub_03', 'shrub_03_a'), ('shrub3', 'shrub_03', 'shrub_03_c'), ('shrub4', 'wild_rooibos_bush', 'wild_rooibos_bush_c'), ('shrub5', 'searsia_lucida', 'searsia_lucida_g_LOD0'), ('tuft0', 'grass_medium_01', 'grass_medium_01_tall_a_LOD0'), ('tuft1', 'grass_medium_01', 'grass_medium_01_tall_b_LOD0'), ('tuft2', 'grass_medium_01', 'grass_medium_01_mid_b_LOD0')):
    clear(); bpy.ops.import_scene.gltf(filepath=f'{ph}/m/{folder}/{folder}.gltf'); o = next(o for o in bpy.context.scene.objects if o.type == 'MESH' and o.name == node); P, N, U = soup(o); V = P.reshape(-1, 3); mid = (V.min(0) + V.max(0)) / 2; P = P - np.array([mid[0], mid[1], V[:, 2].min()]); tall = P[..., 2].max(); wide = np.abs(P[..., :2]).max()
    out_ = P - np.array([0, 0, tall * .25]); out_ /= np.linalg.norm(out_, axis=-1, keepdims=True) + 1e-6; N = N / (np.linalg.norm(N, axis=-1, keepdims=True) + 1e-9); N = np.where((N * out_).sum(-1, keepdims=True) < 0, -N, N) * .35 + out_ * .65; U[..., 1] = 1 - U[..., 1]
    if folder not in mats:
        c = Image.open(f'{ph}/m/{folder}/textures/{folder}_diff_1k.jpg').convert('RGB'); a = Image.open(f'{ph}/{folder}_alpha.png').convert('L').resize(c.size); x = np.asarray(c, np.float32); m = np.asarray(a, np.float32)[..., None] / 255  # colour runs on past the edge of each leaf, so no dark rim shows
        from scipy import ndimage as nd
        for s in (2, 6, 20): b = nd.gaussian_filter(x * m, (s, s, 0)); w = nd.gaussian_filter(m, (s, s, 0)); x = np.where(m > .5, x, np.where(w > .02, b / np.maximum(w, 1e-3), x)); m = np.maximum(m, (w > .02) * .51)
        c = Image.fromarray(np.clip(x, 0, 255).astype(np.uint8)); c.putalpha(a); material(folder, map=picture(folder, c, 1024), rough=1)
    deep = np.clip(.35 + .65 * np.linalg.norm(P * np.array([1, 1, 1.2]), axis=-1) / (max(wide, tall) + 1e-6), 0, 1); add(group, folder, P, N, U, deep); print('@', group, len(P), 'triangles', round(float(wide * 2), 2), 'x', round(float(tall), 2), 'm')

def prefab(group, folder, faces, size):
    clear(); bpy.ops.import_scene.gltf(filepath=f'{ph}/m/{folder}/{folder}.gltf'); o = next(o for o in bpy.context.scene.objects if o.type == 'MESH'); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4); bm.to_mesh(o.data); bm.free()
    for a in ('custom_normal', 'sharp_face', 'sharp_edge'):
        if a in o.data.attributes: o.data.attributes.remove(o.data.attributes[a])
    n = len(o.data.polygons); o.data.polygons.foreach_set('use_smooth', [True] * n); m = o.modifiers.new('d', 'DECIMATE'); m.ratio = faces / n; P, N, U = soup(o); V = P.reshape(-1, 3); P = P - np.array([*(V.min(0) + V.max(0))[:2] / 2, V[:, 2].min()]); U[..., 1] = 1 - U[..., 1]
    if folder not in mats: t = lambda k: Image.open(f'{ph}/m/{folder}/textures/' + next(f for f in os.listdir(f'{ph}/m/{folder}/textures') if k in f)); material(folder, map=picture(folder, t('_diff'), size), bump=picture(folder + '_n', t('_nor'), size), rough=.95)
    add(group, folder, P, N, U, np.ones(P.shape[:2])); print('@', group, len(P), 'triangles', np.ptp(V, axis=0).round(2))
for k, f in enumerate(('namaqualand_boulder_02', 'namaqualand_boulder_03', 'namaqualand_boulder_06')): prefab(f'stone{k}', f, 1800, 1024); prefab(f'stone{k}~far', f, 160, 1024)
prefab('snag', 'dead_tree_trunk', 1500, 1024)
clear()

# Things modelled here, with soft shading baked in where parts meet.
made = []
def solid(mat, bevel=.01):
    def take(bm):
        me = bpy.data.meshes.new('x'); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new('x', me); bpy.context.scene.collection.objects.link(o); made.append((mat, o))
        if bevel: m = o.modifiers.new('b', 'BEVEL'); m.width = bevel; m.segments = 2; m.limit_method = 'ANGLE'
        me.polygons.foreach_set('use_smooth', [True] * len(me.polygons)); me.set_sharp_from_angle(angle=math.radians(35)); return o
    return take
def box(mat, x, y, z, w, d, h, bevel=.01, tilt=0): bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1); bmesh.ops.scale(bm, vec=(w, d, h), verts=bm.verts); bmesh.ops.rotate(bm, cent=(0, 0, 0), matrix=mathutils.Matrix.Rotation(tilt, 3, 'Y'), verts=bm.verts); bmesh.ops.translate(bm, vec=(x, y, z), verts=bm.verts); return solid(mat, bevel)(bm)
def tube(mat, line, r, sides=12):
    bm = bmesh.new(); rings = []; line = [mathutils.Vector(p) for p in line]; r = r if isinstance(r, (list, tuple)) else [r] * len(line)
    for i, p in enumerate(line):
        d = (line[min(i + 1, len(line) - 1)] - line[max(i - 1, 0)]).normalized(); q = d.to_track_quat('Z', 'X'); rings.append([bm.verts.new(p + q @ mathutils.Vector((math.cos(a) * r[i], math.sin(a) * r[i], 0))) for a in np.arange(sides) * 2 * math.pi / sides])
    for a, b in zip(rings, rings[1:]):
        for k in range(sides): bm.faces.new((a[k], a[(k + 1) % sides], b[(k + 1) % sides], b[k]))
    for e in (rings[0], rings[-1]): bm.faces.new(e)
    return solid(mat, 0)(bm)
def finish(group, tile=3, far=1.5):
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 32; sc.world = sc.world or bpy.data.worlds.new('w'); sc.world.light_settings.distance = far; by = {}
    for mat, o in made: me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); o.modifiers.clear(); o.data = me; me.materials.clear(); me.materials.append(bpy.data.materials.new('m')); me.color_attributes.new('ao', 'FLOAT_COLOR', 'CORNER'); me.color_attributes.active_color_index = 0
    for o in bpy.context.scene.objects: o.select_set(False)
    for mat, o in made: o.select_set(True)
    bpy.context.view_layer.objects.active = made[0][1]; bpy.ops.object.bake(type='AO', target='VERTEX_COLORS')
    for mat, o in made:
        P, N, _ = soup(o); me = o.data; a = np.empty(len(me.loops) * 4, np.float32); me.color_attributes['ao'].data.foreach_get('color', a); L = np.empty(len(me.loop_triangles) * 3, int); me.loop_triangles.foreach_get('loops', L); a = a.reshape(-1, 4)[L, 0]
        f = np.abs(np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])).argmax(1)[:, None, None]; U = np.where(f == 0, P[..., [1, 2]], np.where(f == 1, P[..., [0, 2]], P[..., [0, 1]])) / tile; by.setdefault(mat, []).append((P, N, U, a.reshape(-1, 3)))
    n = 0
    for mat, l in by.items(): add(group, mat, *(np.concatenate([t[i] for t in l]) for i in range(4))); n += sum(len(t[0]) for t in l)
    print('@', group, n, 'triangles'); made.clear(); clear()

for n, k in dict(steel=dict(color=[.42, .44, .45], metal=.7, rough=.45), dark=dict(color=[.03, .03, .033], metal=.3, rough=.6), glow=dict(color=[1, .96, .88], glow=[3, 2.8, 2.4], rough=1), concrete=dict(color=[.5, .49, .46], rough=.95), masonry=dict(rough=.95), white=dict(color=[.74, .74, .72], rough=.45), band=dict(color=[.55, .05, .035], rough=.35), glass=dict(color=[.03, .04, .045], rough=.06, metal=.2), inside=dict(color=[.8, .72, .58], glow=[1.1, .95, .72], rough=1), orange=dict(color=[.9, .22, .03], rough=.6), yellow=dict(color=[.8, .5, .03], rough=.5), stucco=dict(color=[.52, .45, .35], rough=.95), screen=dict(color=[.1, .16, .2], glow=[.25, .42, .5], rough=.3)).items(): material(n, **k)

# A tunnel mouth of rough stone: a wall with an arched opening, a ring of cut stones round it, a coping on top and a wall sloping down each side.
W, R0, R1, SPRING = 13.2, 7.75, 4.6, 3.2; rnd = np.random.default_rng(4)
arch = lambda g, n=36: [(-(R0 + g), -1.5)] + [(-math.cos(a) * (R0 + g), SPRING + math.sin(a) * (R1 + g)) for a in np.linspace(0, math.pi, n)] + [(R0 + g, -1.5)]
def wall(y0, y1, inner, outer):
    bm = bmesh.new(); n = len(inner); F = [[bm.verts.new((x, y, z)) for x, z in inner] for y in (y0, y1)]; G = [[bm.verts.new((x, y, z)) for x, z in outer] for y in (y0, y1)]
    for k in range(n - 1): bm.faces.new((F[0][k], F[0][k + 1], G[0][k + 1], G[0][k])); bm.faces.new((F[1][k], F[1][k + 1], G[1][k + 1], G[1][k])); bm.faces.new((F[0][k], F[0][k + 1], F[1][k + 1], F[1][k])); bm.faces.new((G[0][k], G[0][k + 1], G[1][k + 1], G[1][k]))
    for k in (0, n - 1): bm.faces.new((F[0][k], G[0][k], G[1][k], F[1][k]))
    return bm
TOP = 10.6; A = arch(.02); n = len(A); outer = [(-W, -1.5)] + [(x, z) for x, z in [(np.clip(-W + (k - 1) / (n - 3) * 2 * W, -W, W), TOP) for k in range(1, n - 1)]] + [(W, -1.5)]
solid('masonry', 0)(wall(-1.2, 1.6, A, outer))
S_ = 27  # cut stones round the arch, each a little different
for k in range(S_):
    a0, a1 = [math.pi * (k + e) / S_ for e in (.012, .988)]; bm = bmesh.new(); d = .95 + .16 * (k % 2) + rnd.uniform(-.04, .04); y0, y1 = -1.42 - rnd.uniform(0, .09), .4; P = [(-math.cos(a) * (R0 + g - .06), SPRING + math.sin(a) * (R1 + g - .06)) for a, g in ((a0, 0), (a1, 0), (a1, d), (a0, d))]; f = [[bm.verts.new((x, y, z)) for x, z in P] for y in (y0, y1)]
    bm.faces.new(f[0]); bm.faces.new(f[1]); [bm.faces.new((f[0][j], f[0][(j + 1) % 4], f[1][(j + 1) % 4], f[1][j])) for j in range(4)]; solid('masonry', .05)(bm)
for s in (-1, 1):
    z = -1.4
    while z < SPRING - .1: h = min(rnd.uniform(.55, .8), SPRING - z); box('masonry', s * (R0 + .45), -.5, z + h / 2, 1.0 + .2 * rnd.random(), 1.8 + .12 * rnd.random(), h - .03, .05); z += h
x = -W - .2
while x < W: w = min(rnd.uniform(1.1, 1.9), W + .2 - x); box('masonry', x + w / 2, .1, TOP + .22 + rnd.uniform(-.02, .02), w - .03, 3.2 + rnd.uniform(-.06, .06), .5, .06); x += w
finish('mouth', 4, 3)

# The stone parapet beside a drop: one stretch 3 m long, of big rough blocks under a flat cap.
z = 0
for row, h in enumerate((.36, .33)):
    x = -1.5 + (0 if row else -.0)
    while x < 1.49: w = min(rnd.uniform(.45, .85), 1.5 - x); w = 1.5 - x if 1.5 - x - w < .3 else w; box('masonry', 0, x + w / 2, z + h / 2 - .1, .46 + rnd.uniform(-.03, .05), w - .02, h - .015, .04); x += w
    z += h
for k in range(2): box('masonry', 0, -.75 + 1.5 * k, .67, .56, 1.48, .16, .03)
finish('parapet', 2.5)

tube('orange', [(0, 0, -.3), (0, 0, 1.15)], .045, 10); tube('white', [(0, 0, .82), (0, 0, 1.0)], .048, 10); tube('orange', [(0, 0, 1.15), (0, 0, 1.17)], [.045, .02], 10); finish('marker')
box('steel', 0, 0, .33, .12, .1, .9, .006); box('steel', -.09, 0, .62, .1, .12, .3, .006); finish('railpost')

head = dict(images=[], names=names, mats=mats, parts=parts, trees={}); blob = b''.join(data); o = len(blob)
for im in images: im += b'\0' * (-len(im) % 4); head['images'].append([o, len(im)]); data.append(im); o += len(im)
j = json.dumps(head).encode(); j += b' ' * (-len(j) % 4); z = gzip.compress(len(j).to_bytes(4, 'little') + j + b''.join(data), 9, mtime=0); open(f'{out}/kit.bin', 'wb').write(z); print('@ kit', round(len(z) / 1e6, 1), 'MB')
