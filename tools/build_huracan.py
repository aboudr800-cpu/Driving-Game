"""Makes src/models/huracan.bin. Run with Blender, which brings all it needs:
    blender -b --factory-startup --python tools/build_huracan.py -- huracan_with_kit.glb huracan_stock.glb src/models/huracan.bin
then adjust_cars.py huracan src/models/huracan.bin, which puts the wipers together.
The two files are the same car with and without its twin-turbo kit. The format is the one build_cars.py describes, with two groups more: `stock`, the rear bumper
and what hangs on it, and `twin`, the turbos, cooler, pipes and gearbox that are drawn in its place. Wipers, mirrors and the driver's window are parted here too.
"""
import bpy, bmesh, gzip, json, math, os, struct, sys, tempfile
import numpy as np
from collections import defaultdict

turbo, stock, out = sys.argv[-3:]; EDGE = .12; FRONT, REAR = np.array([-1.176, .329]), np.array([1.444, .350])  # the hubs in the file: y, z
def head_of(p): raw = open(p, 'rb').read(); n = struct.unpack('<I', raw[12:16])[0]; return json.loads(raw[20:20 + n]), raw[28 + n:]
gltf, blob = head_of(turbo); NAMES = {n['name'] for n in gltf['nodes'] if 'mesh' in n}

# The file's front wheels stand 21 mm lower than its rear ones. The whole car is tipped until they are level, as the game sets it on level wheels.
tip = math.atan2(REAR[1] - FRONT[1], REAR[0] - FRONT[0]); C, S = math.cos(tip), math.sin(tip); BASE = float(np.hypot(*(REAR - FRONT))); HUB = .3484
def place(P, point=True):
    x, y, z = P[..., 0], P[..., 1], P[..., 2]
    if point: y, z = y - REAR[0], z - REAR[1]
    y, z = y * C + z * S, z * C - y * S
    return np.stack([-x, z + HUB, y + BASE / 2] if point else [-x, z, y], -1)

THIN = {'kit_chrome': .2, 'kit_steel': .2, 'kit_silicone_black': .16, 'kit_heat_shield': .25, 'kit_heat_tinted_steel': .4, 'kit_diff_case': .5, 'kit_filter_media': .35, 'kit_soot': .2, 'kit_diff_machined': .6, 'kit_anodised_black': .5}
def tris(o):
    me = o.data; mat = me.materials[0].name if me.materials else ''; ratio = THIN.get(mat, 1)
    if ratio < 1:  # weld, thin out, and work the shading out again
        bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-5); bm.to_mesh(me); bm.free()
        for a in ('custom_normal', 'sharp_face', 'sharp_edge'):
            if a in me.attributes: me.attributes.remove(me.attributes[a])
        m = o.modifiers.new('d', 'DECIMATE'); m.ratio = ratio; me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); me.polygons.foreach_set('use_smooth', [True] * len(me.polygons)); me.set_sharp_from_angle(angle=math.radians(38))
    me.calc_loop_triangles(); T = len(me.loop_triangles); L = np.empty(T * 3, int); me.loop_triangles.foreach_get('loops', L); V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', V); V = V.reshape(-1, 3)
    vi = np.empty(len(me.loops), int); me.loops.foreach_get('vertex_index', vi); N = np.empty(len(me.loops) * 3); me.corner_normals.foreach_get('vector', N); N = N.reshape(-1, 3); M = np.array(o.matrix_world); R = M[:3, :3]
    P = V[vi[L]] @ R.T + M[:3, 3]; N = N[L] @ np.linalg.inv(R); N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-12; U = np.zeros((len(me.loops), 2))
    if me.uv_layers: u = np.empty(len(me.loops) * 2); me.uv_layers[0].uv.foreach_get('vector', u); U = u.reshape(-1, 2)
    P, N, U = place(P).reshape(-1, 3, 3), place(N, False).reshape(-1, 3, 3), U[L].reshape(-1, 3, 2); mi = np.empty(T, int); me.loop_triangles.foreach_get('material_index', mi)
    if np.linalg.det(R) < 0: P, N, U = P[:, ::-1], N[:, ::-1], U[:, ::-1]
    return P, N, U, mi, [m.name for m in me.materials]

def pieces(P, fine=4):
    """Connected pieces of a triangle soup: a label for each triangle."""
    _, k = np.unique(np.round(P.reshape(-1, 3), fine), axis=0, return_inverse=True); k = k.reshape(-1, 3); lab = np.arange(k.max() + 1)
    while True:
        m = lab[k].min(1); new = lab.copy()
        for j in range(3): np.minimum.at(new, k[:, j], m)
        new = new[new]
        if (new == lab).all(): return lab[k[:, 0]]
        lab = new
def lumps(P):
    lab = pieces(P); order = np.argsort(lab, kind='stable'); cut = np.where(np.diff(lab[order]))[0] + 1; return np.split(order, cut)

def short(n):
    for a, b in (('Rim127A', 'Rim'), ('TireBlur', 'Tyre'), ('BrakeDisc', 'Disc'), ('CalliperGloss', 'Calliper'), ('CalliperBadge', 'CalliperBadge')):
        if a in n: return b
    return n.split('2021')[-1].replace('_Material1', '') if n.startswith('EVOL') else n.replace('_orange_pearl', '')

raws = []
def gather(path, keep, group):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=path)
    for o in [o for o in bpy.context.scene.objects if o.type == 'MESH' and keep(o.name)]:
        P, N, U, mi, ms = tris(o); g = group(o.name)
        for k in np.unique(mi): raws.append((g, o.name, ms[k], P[mi == k], N[mi == k], U[mi == k]))
twins = NAMES - {n['name'] for n in head_of(stock)[0]['nodes'] if 'mesh' in n}
gather(stock, lambda n: n not in NAMES, lambda n: 'stock'); gather(turbo, lambda n: True, lambda n: 'twin' if n in twins else 'body')

G = defaultdict(list)
def add(g, mat, P, N, U, k=slice(None)): G[g, mat].append((P[k], N[k], U[k]))
tyre = {}
for g, n, m, P, N, U in raws:  # the tyres say where the wheels are
    if 'TireBlur' in m and P[..., 0].mean() < 0: tyre['F' if P[..., 2].mean() < 0 else 'R'] = (P.reshape(-1, 3).min(0), P.reshape(-1, 3).max(0))
centre = {k + e: (tyre[e][0] + tyre[e][1]) / 2 for e in 'FR' for k in ('wheel', 'caliper')}
ring = np.concatenate([P.reshape(-1, 3) for g, n, m, P, N, U in raws if m == 'hq_leather_wheel']); at = ring.mean(0); axis = np.linalg.eigh(np.cov((ring - at).T))[1][:, 0]; axis *= np.sign(axis[2]); at[0] = (ring[:, 0].min() + ring[:, 0].max()) / 2; axis[0] = 0; axis /= np.linalg.norm(axis); centre['steering'] = at
extra = {}  # wipers, mirrors and the window: group -> [(material, P, N, U)]
def part(g, mat, P, N, U, k): extra.setdefault(g, []).append((mat, P[k], N[k], U[k]))
arms = [[], []]; interior = []
for g, n, m, P, N, U in raws:
    s = short(m); mid = P.reshape(-1, 3).mean(0)
    if n.startswith('polySurface'):
        if mid[0] < 0: add(('caliper' if s.startswith('Calliper') else 'wheel') + ('F' if mid[2] < 0 else 'R'), s, P, N, U)
        continue
    if s == 'hq_window_glass':
        for q in lumps(P):
            lo, hi = P[q].reshape(-1, 3).min(0), P[q].reshape(-1, 3).max(0)
            if 'WindowInside' in n and not (.45 < lo[2] < .5 and hi[2] < .6): continue  # a second skin inside every pane; only the one behind the seats is a pane of its own
            if lo[1] < .6: add(g, 'hq_headlamp_lens', P, N, U, q)
            elif hi[0] < -.55 and lo[1] < .8 and hi[2] < .3 and lo[2] < -.5 and hi[2] > 0: part('window', s, P, N, U, q)
            else: add(g, s, P, N, U, q)
        continue
    if s == 'hq_mirror':
        for q in lumps(P): part('mirror' + ('0' if P[q][..., 0].mean() < -.5 else '2' if P[q][..., 0].mean() > .5 else '1'), 'Mirror', P, N, U, q)
        continue
    if s == 'emiss':
        k = P[..., 1].mean(1) > .69; add(g, 'Dials', P, N, U, k); add(g, 'Screen', P, N, U, ~k); continue
    if s == 'hq_gloss_black' and g == 'body' and 'Coloured' in n:
        for q in lumps(P):
            lo, hi = P[q].reshape(-1, 3).min(0), P[q].reshape(-1, 3).max(0)
            if lo[1] > .74 and hi[1] < .86 and lo[2] > -1.56 and hi[2] < -1.2 and hi[0] - lo[0] > .2: i = int(hi[0] > .4); part(f'wiper{i}', 'Wiper', P, N, U, q); arms[i].append(P[q].reshape(-1, 3))
            else: add(g, s, P, N, U, q)
        continue
    if n.startswith('Interior'): interior.append((g, s, P, N, U)); continue
    if n.startswith(('Kit0_Coloured', 'Wing0a')) and s in ('hq_textured_trim', 'hq_gloss_black'): s = 'Trim'  # the trim outside takes a colour of its own in the Garage, the cabin's does not
    add(g, s, P, N, U)
# The cabin is one mesh of loose pieces: those that lie within the steering wheel turn with it. The paddles stand on the column, as in the real car.
P = np.concatenate([t[2] for t in interior]); lab = pieces(P); lo = np.full((lab.max() + 1, 2), 9.); hi = np.full((lab.max() + 1, 2), -9.); d = P - at; along = d @ axis; rad = np.linalg.norm(d - along[..., None] * axis, axis=2)
for j in range(3): np.minimum.at(lo[:, 0], lab, along[:, j]); np.maximum.at(hi[:, 0], lab, along[:, j]); np.maximum.at(hi[:, 1], lab, rad[:, j])
turns = (hi[lab, 1] < .2) & (lo[lab, 0] > -.1) & ((lo[lab, 0] + hi[lab, 0]) / 2 > -.045) & (hi[lab, 0] < .09); i = 0
for g, s, p, N, U in interior:
    k = turns[i:i + len(p)]; i += len(p)
    add('steering', s, p, N, U, k); add(g, s, p, N, U, ~k)

ROLE = {'hq_paint': 'paint', 'hq_window_glass': 'glass', 'hq_headlamp_lens': 'lens', 'hq_tail_led': 'brake', 'Rim': 'rim', 'hq_leather_orange': 'trim', 'Interior_C1': 'trim', 'Dials': 'cluster', 'Screen': 'screen', 'Mirror': 'mirror'}
FIX = {'Wiper': dict(color=[.012, .012, .013], metal=0, rough=.5), 'Trim': dict(color=[.01, .01, .011], metal=0, rough=.36), 'Mirror': dict(color=[.8, .8, .8], metal=1, rough=0), 'LightA': dict(metal=.4, rough=.22), 'hq_drl_white': dict(metal=0, rough=.2, glow=[1.3, 1.35, 1.45]), 'hq_tail_led': dict(metal=0, rough=.25, glow=[0, 0, 0]),
       'hq_tail_red_lens': dict(color=[.16, .004, .004], alpha=.5, metal=0, rough=.04), 'Tyre': dict(metal=0, rough=.88), 'Disc': dict(metal=.8, rough=.32), 'Interior_C2': dict(metal=.3, rough=.5), 'InteriorA': dict(metal=.1, rough=.5)}
FINE = {'InteriorA': 2048}; TILES = {'hq_plastic_n': 512, 'hq_cast_n': 512, 'kit_cast_n': 512, 'hq_suede_n': 512, 'hq_carpet_n': 512, 'hq_leather_n': 1024}  # grain that repeats every few centimetres is fine enough in a small picture
MATS = {short(m['name']): m for m in gltf['materials']}; MATS['Trim'] = MATS['hq_textured_trim']; other, more = head_of(stock); FAR = 10000  # what only the car without the kit wears comes from its own file: its pictures are counted from FAR on
def afar(o): return {k: v + FAR if k == 'index' else afar(v) for k, v in o.items()} if isinstance(o, dict) else o
for m in other['materials']: MATS.setdefault(short(m['name']), afar(m))
source = lambda i: (lambda g, b: (g['images'][g['textures'][i % FAR]['source']], g, b))(*((other, more) if i >= FAR else (gltf, blob)))
images, data, parts, mats = [], [], [], {}; TMP = tempfile.mkdtemp(); loaded = {}
def picture(i):
    """One of the file's pictures, untouched: Blender image and its pixels, top row last."""
    if i not in loaded:
        im, g, b = source(i); v = g['bufferViews'][im['bufferView']]; p = os.path.join(TMP, f'{i}.' + im['mimeType'][6:]); open(p, 'wb').write(b[v.get('byteOffset', 0):v.get('byteOffset', 0) + v['byteLength']])
        b = bpy.data.images.load(p); b.colorspace_settings.name = 'Non-Color'; b.alpha_mode = 'CHANNEL_PACKED'; a = np.empty(b.size[0] * b.size[1] * 4, np.float32); b.pixels.foreach_get(a); loaded[i] = b, a.reshape(b.size[1], b.size[0], 4)
    return loaded[i]
def image(i, alpha=False, quality=84, most=1024):
    a = picture(i)[1]; h, w = a.shape[:2]; k = max(1, math.ceil(max(h, w) / most))
    if k > 1: a = a[:h // k * k, :w // k * k].reshape(h // k, k, w // k, k, 4).mean((1, 3))
    b = bpy.data.images.new('out', a.shape[1], a.shape[0], alpha=bool(alpha)); b.colorspace_settings.name = 'Non-Color'; b.alpha_mode = 'CHANNEL_PACKED'; b.pixels.foreach_set(np.ascontiguousarray(a, np.float32).ravel()); p = os.path.join(TMP, 'out.webp'); b.file_format = 'WEBP'; b.save(filepath=p, quality=quality); bpy.data.images.remove(b); raw = open(p, 'rb').read(); assert raw[8:12] == b'WEBP'
    if raw not in images: images.append(raw)
    return images.index(raw)
linear = lambda v: np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4)
def material(name):
    m = MATS.get(name, {}); p = m.get('pbrMetallicRoughness', {}); x = m.get('extensions', {}); r = {}; role = ROLE.get(name); c = list(p.get('baseColorFactor', [1, 1, 1, 1])); metal, rough = p.get('metallicFactor', 1), p.get('roughnessFactor', 1); see = m.get('alphaMode', 'OPAQUE') != 'OPAQUE'
    if see and c[3] < .97: r['alpha'] = c[3]
    if 'metallicRoughnessTexture' in p: q = picture(p['metallicRoughnessTexture']['index'])[1].reshape(-1, 4).mean(0); rough *= q[1]; metal *= q[2]
    if x.get('KHR_materials_clearcoat', {}).get('clearcoatFactor', 0) > .45: r['coat'] = 1
    if x.get('KHR_materials_specular', {}).get('specularFactor', 1) < .2: r['dull'] = 1
    t, n = p.get('baseColorTexture'), m.get('normalTexture')
    if t and role not in ('cluster', 'screen', 'paint', 'glass', 'lens'):
        a = picture(t['index'])[1]; cut = see and np.ptp(a[..., 3]) >= .08
        if not cut and a[..., :3].std((0, 1)).max() < .006: c[:3] = (np.array(c[:3]) * linear(a[..., :3].mean((0, 1)))).tolist()  # one flat colour
        else: r.update(map=image(t['index'], cut, most=FINE.get(name, 1024)), repeat=[1, 1]); r.update(cut=1) if cut else None
    if n and role not in ('cluster', 'screen', 'paint', 'glass', 'lens') and picture(n['index'])[1][..., :2].std((0, 1)).max() > .006: r.update(bump=image(n['index'], quality=80 if name.startswith(('hq_', 'kit_')) else 88, most=TILES.get(source(n['index'])[0].get('name'), 1024)), bumpRepeat=[1, 1], bumpBy=round(n.get('scale', 1), 2))
    r.update(color=[round(float(v), 4) for v in c[:3]], metal=round(float(metal), 3), rough=round(float(rough), 3))
    if role: r['role'] = role
    r.update(FIX.get(name, {})); return r

def split(P, N, U, most):
    """Cuts long triangles in half until every edge is short enough to carry smooth baked shading."""
    done = []
    for _ in range(12):
        E = np.linalg.norm(P - np.roll(P, -1, 1), axis=2); k = E.argmax(1); big = E.max(1) > most; done.append((P[~big], N[~big], U[~big]))
        if not big.any(): break
        k = k[big]; ix = (k[:, None] + np.arange(3)) % 3; r = np.arange(len(k))[:, None]; P, N, U = P[big][r, ix], N[big][r, ix], U[big][r, ix]
        half = lambda A: (lambda m: (np.stack([A[:, 0], m, A[:, 2]], 1), np.stack([m, A[:, 1], A[:, 2]], 1)))((A[:, 0] + A[:, 1]) / 2); P, N, U = (np.concatenate(half(A)) for A in (P, N, U))
    return tuple(np.concatenate([d[i] for d in done]) for i in range(3))
SEE = ('glass', 'lens', 'cluster', 'screen'); keys = [k for k in sorted(G) if k[0] in ('body', 'steering', 'stock', 'twin') and sum(len(t[0]) for t in G[k])]
for k in keys: G[k] = [split(*(np.concatenate([t[i] for t in G[k]]) for i in range(3)), EDGE)]
AO = {}
def bake(groups, wanted):
    """Soft shadowing where surfaces meet, baked by Cycles into every corner of every triangle, with only these groups there."""
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    solid = [k for k in keys if k[0] in groups and ROLE.get(k[1]) not in SEE]; P = np.concatenate([G[k][0][0] for k in solid]); N = np.concatenate([G[k][0][1] for k in solid]); T = len(P); P = np.stack([P[..., 0], -P[..., 2], P[..., 1]], -1); N = np.stack([N[..., 0], -N[..., 2], N[..., 1]], -1)
    me = bpy.data.meshes.new('all'); me.vertices.add(T * 3); me.vertices.foreach_set('co', P.reshape(-1)); me.loops.add(T * 3); me.loops.foreach_set('vertex_index', np.arange(T * 3)); me.polygons.add(T); me.polygons.foreach_set('loop_start', np.arange(T) * 3); me.update(calc_edges=True); me.normals_split_custom_set(N.reshape(-1, 3).tolist())
    me.color_attributes.new('ao', 'FLOAT_COLOR', 'CORNER'); me.color_attributes.active_color_index = 0; o = bpy.data.objects.new('all', me); sc = bpy.context.scene; sc.collection.objects.link(o); bpy.context.view_layer.objects.active = o; o.select_set(True); me.materials.append(bpy.data.materials.new('m'))
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 48; sc.world = sc.world or bpy.data.worlds.new('w'); sc.world.light_settings.distance = .7; bpy.ops.object.bake(type='AO', target='VERTEX_COLORS'); a = np.empty(T * 12, np.float32); me.color_attributes['ao'].data.foreach_get('color', a); a = a.reshape(-1, 4)[:, 0]
    _, inv = np.unique(np.concatenate([np.round(P.reshape(-1, 3) * 2000), np.round(N.reshape(-1, 3) * 4)], 1), axis=0, return_inverse=True); inv = inv.ravel(); a = (np.bincount(inv, a) / np.bincount(inv))[inv]; i = 0  # same spot, same shade
    for k in solid:
        n = len(G[k][0][0]) * 3
        if k[0] in wanted: AO[k] = a[i:i + n]
        i += n
    print('@ shading', groups, T, 'triangles, mean', round(float(a.mean()), 3))
bake(('body', 'steering', 'stock'), ('body', 'steering', 'stock')); bake(('body', 'steering', 'twin'), ('twin',))
for g, l in extra.items():
    for mat, P, N, U in l: G[g, mat].append((P, N, U))

end = 0
def put(a):
    global end
    b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = end; end += len(b); data.append(b); return o
for (g, mat), l in sorted(G.items()):
    P, N, U = (np.concatenate([t[i] for t in l]) for i in range(3))
    if not len(P): continue
    if mat not in mats: mats[mat] = material(mat)
    x = (P - centre.get(g, 0)).reshape(-1, 3); q = N.reshape(-1, 3); u = U.reshape(-1, 2).copy(); shade = AO.get((g, mat), np.ones(len(x))); role = mats[mat].get('role')
    if role in ('cluster', 'screen'): lo, hi = x.min(0), x.max(0); u = np.stack([(x[:, 0] - lo[0]) / (hi[0] - lo[0]), (x[:, 1] - lo[1]) / (hi[1] - lo[1])], 1); print('@', role, 'size', hi - lo)  # flat 0-1 picture coordinates, so the game can draw on them
    else: u[:, 1] = 1 - u[:, 1]; u -= np.floor(u.reshape(-1, 3, 2).min(1)).repeat(3, 0)  # Blender counts up from the bottom of a picture
    lo, hi = x.min(0), x.max(0); size = np.maximum(hi - lo, 1e-6); rows = np.concatenate([np.round((x - lo) / size * 65535), np.round(q * 126), np.round(u * 4096), np.round(shade * 31)[:, None]], 1).astype(np.int64)
    rows, inv = np.unique(rows, axis=0, return_inverse=True); inv = inv.reshape(-1, 3); inv = inv[(inv[:, 0] != inv[:, 1]) & (inv[:, 1] != inv[:, 2]) & (inv[:, 0] != inv[:, 2])]; p = dict(group=g, mat=mat, lo=[float(v) for v in lo], size=[float(v) for v in size], verts=len(rows), tris=len(inv))
    p['pos'] = put(np.concatenate([rows[:, :3], np.zeros((len(rows), 1), int)], 1).astype('<u2')); p['nor'] = put(np.concatenate([rows[:, 3:6], np.minimum(127, rows[:, 8:9] * 4 + 3)], 1).astype('i1'))
    if 'map' in mats[mat] or 'bump' in mats[mat] or role in ('cluster', 'screen'): p['uv'] = put((rows[:, 6:8] / 4096).astype('<f4'))
    p['wide'] = len(rows) > 65535; p['idx'] = put(inv.astype('<u4' if p['wide'] else '<u2')); parts.append(p)

# The windscreen, as a gentle curve over x and the distance s up the slope, and the arms that sweep it. What this finds of the arms is only a start: adjust_cars.py puts them together and works these numbers out again.
P = max((t[0][q] for t in G['body', 'hq_window_glass'] for q in lumps(t[0]) if t[0][q][..., 2].min() < -1.2), key=len).reshape(-1, 3); a, b = P.min(0), P.max(0); T = np.array([0, b[1] - a[1], b[2] - a[2]]); T /= np.linalg.norm(T); Q = np.array([0, T[2], -T[1]]); terms = lambda x, s: np.stack([x * 0 + 1, x * x, s, s * s, x * x * s, x ** 4], -1)
curve = np.linalg.lstsq(terms(P[:, 0], P @ T), P @ Q, rcond=None)[0]; s = P @ T; screen = dict(up=[float(T[1]), float(T[2])], curve=[float(c) for c in curve], s=[float(s.min()), float(s.max())]); wipers = []
for i, way in ((0, -1), (1, 1)):
    P = np.concatenate(arms[i]); x, s = P[:, 0], P @ T; blade = max(arms[i], key=lambda q: np.ptp(q[:, 0])); arm = sorted(arms[i], key=lambda q: np.ptp(q[:, 0]))[-2]; foot = arm[way * arm[:, 0] < (way * arm[:, 0]).min() + .03]; pivot = (foot.min(0) + foot.max(0)) / 2; pv = np.array([pivot[0], pivot @ T])
    B = np.stack([blade[:, 0], blade @ T], 1); m = B.mean(0); d = np.linalg.svd(B - m, full_matrices=False)[2][0]; d *= np.sign(d[0]) * way; far = (B - m) @ d; m = m + d * (far.min() + far.max()) / 2; miss = float(d[0] * (m - pv)[1] - d[1] * (m - pv)[0]); r = np.hypot(*(B - pv).T); rise = blade @ Q - terms(blade[:, 0], blade @ T) @ curve
    wipers.append(dict(pivot=[float(q) for q in pv], angle=float(np.arctan2(d[1], d[0]) % (2 * np.pi) if way < 0 else np.arctan2(d[1], d[0])), miss=miss, reach=[float(r.min()), float(r.max())], low=float(rise.min()), sweep=1.45 * way)); print('@ wiper', i, wipers[-1])
# The driver's window: a straight line just under its bottom edge, and how far it slides along its own slope until its top is below that.
P = np.concatenate([t[0] for t in G['window', 'hq_window_glass']]).reshape(-1, 3); lo, hi = P.min(0), P.max(0); z = np.linspace(lo[2], hi[2], 16); low = [(P[k][:, 1].min(), (a + b) / 2) for a, b in zip(z, z[1:]) for k in [(P[:, 2] >= a) & (P[:, 2] <= b)] if k.any()]; y, zz = np.array([q for q in low if q[0] < lo[1] + .5 * (hi[1] - lo[1])]).T
b, a = np.polyfit(zz, y, 1); a += min(0, (P[:, 1] - a - b * P[:, 2]).min()); top = float((P[:, 1] - a - b * P[:, 2]).max()); window = dict(sill=[float(a), float(b)], slide=[float(-top * np.polyfit(P[:, 1], P[:, 0], 1)[0]), -top - .004]); print('@ window', window)

pics = []
for b in images: pics.append([end, len(b)]); b += b'\0' * (-len(b) % 4); data.append(b); end += len(b)
ends = {e: dict(lean=0., axle=0., radius=float((hi[2] - lo[2]) / 2), width=float(hi[0] - lo[0]), x=float(-(hi[0] + lo[0]) / 2)) for e, (lo, hi) in tyre.items()}
head = json.dumps(dict(parts=parts, mats=mats, images=pics, steering=dict(at=[float(v) for v in at], axis=[float(v) for v in axis]), front=ends['F'], rear=ends['R'], screen=screen, wipers=wipers, window=window), separators=(',', ':')).encode(); head += b' ' * (-(len(head) + 4) % 4)
open(out, 'wb').write(gzip.compress(struct.pack('<I', len(head)) + head + b''.join(data), 9, mtime=0)); count = defaultdict(int)
for p in parts: count[p['group']] += p['tris']
print('@ huracan wheelbase', round(BASE, 3), 'tris', dict(count), 'parts', len(parts), 'pics', [p[1] // 1024 for p in pics], 'bytes', os.path.getsize(out)); print('@', at, axis, ends)
