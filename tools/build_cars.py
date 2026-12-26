"""Turns the downloaded car models (see CREDITS.md) into the small files in src/models. Run inside Blender's Python:
    python -I tools/build_cars.py m4|svj model.glb out.bin
Output: gzip of [uint32 header length][JSON header][data]. Units are metres; the nose points to -Z, and the
origin is on the ground halfway between the axles. Groups: body, steering, wheel (left side) and caliper.
"""
import bpy, bmesh, gzip, io, json, math, struct, sys
import numpy as np
from collections import defaultdict
from PIL import Image

car, src, out = sys.argv[-3:]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)
raw = open(src, 'rb').read(); n = struct.unpack('<I', raw[12:16])[0]; gltf = json.loads(raw[20:20 + n]); blob = raw[28 + n:]

CONF = {
    'm4': dict(wheelbase=2.857, ratio={}, roles={'Material_692': 'paint', 'Material_1548': 'cluster', 'Material_1522': 'screen', 'Material_699': 'glass', 'Material_775': 'lens',
               'Material_739': 'brake', 'Material_740': 'brake', 'Material_753': 'rim', 'Material_776': 'head', 'Material_161': 'head'}),
    'svj': dict(wheelbase=2.7, roles={'Body': 'paint', 'Display': 'cluster', 'Window_Glass': 'glass', 'Glass_Lights': 'lens', 'Front_Light_Lens': 'lens', 'Red_Lights': 'brake', 'Front_Light': 'head', 'Hubcap': 'rim'},
                ratio={'Wheels_Carbon': .1, 'Wheels_Hubcap': .13, 'Wheels_Wheel': .1, 'Tires_Tires_0': .035, 'Tires_Tires 2': .25, 'Taillights_Red': .13, 'Taillights_Chrome': .13, 'Taillights_Alu': .25,
                       'Body_Carbon': .42, 'Motor': .4, 'Brake disk': .25, 'Headlights_': .6, 'EngineHood_Carbon': .7, 'Interior_Interior': .85}),
}[car]

def tris(o):
    """World-space triangles of one object: positions, normals and UVs per corner."""
    ratio = next((r for k, r in CONF['ratio'].items() if o.name.startswith(k)), 1); me = o.data
    if car == 'svj':  # weld, thin out, and work the shading out again
        bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-5 / max(o.matrix_world.to_scale())); bm.to_mesh(me); bm.free()
        for a in ('custom_normal', 'sharp_face', 'sharp_edge'):
            if a in me.attributes: me.attributes.remove(me.attributes[a])
        if ratio < 1:
            m = o.modifiers.new('d', 'DECIMATE'); m.ratio = ratio; me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        me.polygons.foreach_set('use_smooth', [True] * len(me.polygons)); me.set_sharp_from_angle(angle=math.radians(38))
    me.calc_loop_triangles(); T = len(me.loop_triangles); L = np.empty(T * 3, int); me.loop_triangles.foreach_get('loops', L)
    V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', V); V = V.reshape(-1, 3)
    vi = np.empty(len(me.loops), int); me.loops.foreach_get('vertex_index', vi); N = np.empty(len(me.loops) * 3); me.corner_normals.foreach_get('vector', N); N = N.reshape(-1, 3)
    M = np.array(o.matrix_world); R = M[:3, :3]
    P = V[vi[L]] @ R.T + M[:3, 3]; N = N[L] @ np.linalg.inv(R); N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-12
    U = np.zeros((len(me.loops), 2))
    if me.uv_layers: u = np.empty(len(me.loops) * 2); me.uv_layers[0].uv.foreach_get('vector', u); U = u.reshape(-1, 2)
    P, N, U = P.reshape(-1, 3, 3), N.reshape(-1, 3, 3), U[L].reshape(-1, 3, 2)
    if np.linalg.det(R) < 0: P, N, U = P[:, ::-1], N[:, ::-1], U[:, ::-1]
    return P, N, U

def pieces(P):
    """Connected pieces of a triangle soup: a label for each triangle."""
    _, k = np.unique(np.round(P.reshape(-1, 3), 5), axis=0, return_inverse=True); k = k.reshape(-1, 3); lab = np.arange(k.max() + 1)
    while True:
        m = lab[k].min(1); new = lab.copy()
        for j in range(3): np.minimum.at(new, k[:, j], m)
        new = new[new]
        if (new == lab).all(): return lab[k[:, 0]]
        lab = new

G = defaultdict(list); raws = []  # (group, material) -> triangles
for o in [o for o in bpy.context.scene.objects if o.type == 'MESH']:
    raws.append((o.name, o.data.materials[0].name.split('.')[0], *tris(o)))
box = lambda t: (np.concatenate(t).reshape(-1, 3).min(0), np.concatenate(t).reshape(-1, 3).max(0))
mid = lambda t: np.mean(box(t), 0)

if car == 'm4':
    front, rear = mid([r[2] for r in raws if r[0].startswith('tire07')]), mid([r[2] for r in raws if r[0].startswith('tire009')])
    spin = ('Rim001', 'brake disc001', 'tire008', 'tire009'); drop = ('Rim', 'brake disc', 'tire0', 'Brake', 'plds')
    for name, mat, P, N, U in raws:
        g = 'wheel' if name.startswith(spin) else 'caliper' if name.startswith('Brake001') else 'steering' if name.startswith('Steering') else None if name.startswith(drop) else 'body'
        if g: G[g, mat].append((P, N, U))
else:
    tyre = [r[2] for r in raws if r[0].startswith('Tires')]; q = lambda P, s: P[(P[:, :, 0].mean(1) > 0) & (P[:, :, 1].mean(1) * s > 0)]
    front, rear = mid([q(P, -1) for P in tyre]), mid([q(P, 1) for P in tyre])
    for name, mat, P, N, U in raws:
        c = P.mean(1)
        if name.startswith(('Wheels', 'Tires', 'Brake')):
            k = (c[:, 0] > 0) & (c[:, 1] > 0); cal = name.startswith('Brake_'); mat = 'Caliper' if cal and mat == 'Body' else mat
            G['caliper' if cal else 'wheel', mat].append((P[k], N[k], U[k])); continue
        if name.startswith('Interior'):  # the steering wheel is fused into the cabin: pick out its loose pieces
            lab = pieces(P); k = np.zeros(len(P), bool)
            for l in np.unique(lab[(np.abs(c - [.303, -.33, .6]) < [.17, .1, .16]).all(1)]):
                lo, hi = box([P[lab == l]]); k |= (lab == l) & bool((lo > [.15, -.397, .46]).all() and (hi < [.455, -.25, .76]).all())
            G['steering', mat].append((P[k], N[k], U[k])); P, N, U = P[~k], N[~k], U[~k]
        G['body', mat].append((P, N, U))

S = CONF['wheelbase'] / (rear[1] - front[1]); origin = np.array([0, (rear[1] + front[1]) / 2, 0])
turn = lambda V: np.stack([-V[..., 0], V[..., 2], V[..., 1]], -1)  # to three.js axes, nose to -Z
hub = rear
W = np.concatenate([t[0].reshape(-1, 3) for (g, m), l in G.items() if g == 'steering' for t in l]); wc = (W.min(0) + W.max(0)) / 2
rimpts = W[np.linalg.norm(W - wc, axis=1) > .8 * np.linalg.norm(W - wc, axis=1).max()]; rc = rimpts.mean(0); axis = turn(np.linalg.svd(rimpts - rc, full_matrices=False)[2][2])
if axis[2] < 0: axis = -axis  # towards the driver
centre = {'body': origin, 'steering': rc, 'wheel': hub, 'caliper': hub}

MATS = {m['name'].replace(' #', '_').replace(' ', '_'): m for m in gltf['materials']}
images, data, parts, mats = [], [], [], {}
def image(i):
    im = gltf['images'][gltf['textures'][i]['source']]; v = gltf['bufferViews'][im['bufferView']]; p = Image.open(io.BytesIO(blob[v.get('byteOffset', 0):v.get('byteOffset', 0) + v['byteLength']])).convert('RGB')
    if max(p.size) > 1024 or (car == 'svj' and im.get('name') != 'Image_9'): p.thumbnail((1024, 1024))
    b = io.BytesIO(); p.save(b, 'JPEG', quality=88); b = b.getvalue()
    if b not in images: images.append(b)
    return images.index(b)
def material(name):
    m = MATS.get(name, {}); p = m.get('pbrMetallicRoughness', {}); x = m.get('extensions', {}); r = {}
    c = p.get('baseColorFactor', [1, 1, 1, 1]); r['color'] = [round(v, 4) for v in c[:3]]; r['metal'] = round(p.get('metallicFactor', 1), 3); r['rough'] = round(p.get('roughnessFactor', 1), 3)
    if m.get('alphaMode') == 'BLEND': r['alpha'] = c[3]
    if 'emissiveFactor' in m: r['glow'] = [round(v * min(3, x.get('KHR_materials_emissive_strength', {}).get('emissiveStrength', 1)), 3) for v in m['emissiveFactor']]
    if 'KHR_materials_clearcoat' in x: r['coat'] = 1
    if x.get('KHR_materials_specular', {}).get('specularFactor', 1) < .2: r['dull'] = 1
    t = p.get('baseColorTexture')
    if t: r['map'] = image(t['index']); r['repeat'] = t.get('extensions', {}).get('KHR_texture_transform', {}).get('scale', [1, 1])
    if name in CONF['roles']: r['role'] = CONF['roles'][name]
    if name == 'Caliper': r = {'color': [.55, .4, .0], 'metal': .2, 'rough': .35, 'coat': 1}
    return r

at = 0
def put(a):
    global at
    b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; at += len(b); data.append(b); return o
for (g, mat), l in sorted(G.items()):
    P, N, U = (np.concatenate([t[i] for t in l]) for i in range(3))
    if not len(P): continue
    mats.setdefault(mat, material(mat)); X = turn((P - centre[g]) * S).reshape(-1, 3); Q = turn(N).reshape(-1, 3); U = U.reshape(-1, 2); role = mats[mat].get('role')
    if role == 'cluster' or role == 'screen':  # flat 0-1 picture coordinates, so the game can draw on them
        if role == 'cluster' and car == 'svj':  # its centre screen shares the material
            k = X[:, 0].reshape(-1, 3).mean(1) > -.12; k3 = np.repeat(k, 3); mats['Centre'] = {**mats[mat], 'role': 'screen'}; sets = [(mat, ~k3), ('Centre', k3)]
        else: sets = [(mat, np.ones(len(X), bool))]
    else: sets = [(mat, np.ones(len(X), bool))]
    for mt, k in sets:
        x, q, u = X[k], Q[k], U[k].copy()
        if role in ('cluster', 'screen'):
            lo, hi = x.min(0), x.max(0); u = np.stack([(x[:, 0] - lo[0]) / (hi[0] - lo[0]), (x[:, 1] - lo[1]) / (hi[1] - lo[1])], 1)
        else: u[:, 1] = 1 - u[:, 1]  # Blender counts up from the bottom of a picture
        lo, hi = x.min(0), x.max(0); size = np.maximum(hi - lo, 1e-6)
        rows = np.concatenate([np.round((x - lo) / size * 65535), np.round(q * 126), np.round(u * 4096)], 1).astype(np.int64)
        rows, inv = np.unique(rows, axis=0, return_inverse=True); inv = inv.reshape(-1, 3); inv = inv[(inv[:, 0] != inv[:, 1]) & (inv[:, 1] != inv[:, 2]) & (inv[:, 0] != inv[:, 2])]
        part = dict(group=g, mat=mt, lo=[float(v) for v in lo], size=[float(v) for v in size], verts=len(rows), tris=len(inv))
        part['pos'] = put(np.concatenate([rows[:, :3], np.zeros((len(rows), 1), int)], 1).astype('<u2')); part['nor'] = put(np.concatenate([rows[:, 3:6], np.zeros((len(rows), 1), int)], 1).astype('i1'))
        if 'map' in mats[mt] or role in ('cluster', 'screen'): part['uv'] = put((rows[:, 6:] / 4096).astype('<f4'))
        part['wide'] = len(rows) > 65535; part['idx'] = put(inv.astype('<u4' if part['wide'] else '<u2')); parts.append(part)
pics = []
for b in images: pics.append([at, len(b)]); data.append(b + b'\0' * (-len(b) % 4)); at += len(b) + (-len(b) % 4)
tb = box([t[0] for (g, m), l in G.items() if g == 'wheel' for t in l])
head = json.dumps(dict(parts=parts, mats=mats, images=pics, steering=dict(at=[float(v) for v in turn((rc - origin) * S)], axis=[float(v) for v in axis]),
    wheel=dict(radius=float((tb[1][2] - tb[0][2]) / 2 * S), width=float((tb[1][0] - tb[0][0]) * S), x=float(hub[0] * S))), separators=(',', ':')).encode(); head += b' ' * (-(len(head) + 4) % 4)
open(out, 'wb').write(gzip.compress(struct.pack('<I', len(head)) + head + b''.join(data), 9, mtime=0))
print('@', car, 'scale', round(S, 4), 'tris', {g: sum(p['tris'] for p in parts if p['group'] == g) for g in centre}, 'parts', len(parts), 'pics', [p[1] // 1024 for p in pics], 'bytes', len(open(out, 'rb').read()))
print('@', json.loads(head)['steering'], json.loads(head)['wheel'])
