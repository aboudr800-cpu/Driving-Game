"""Turns one multi-million-triangle tree into a light 3D tree. The crown is cut into clusters of branches; each cluster is photographed
from outside and from the side, and the two pictures stand crossed where the branches grew, round a trunk of real geometry.
Run in Blender's Python, one tree at a time:
    python -I tools/bake_trees3d.py tree.gltf object outdir name clusters picture_size seed
Writes name.webp (colour and shape), name_n.webp (which way each leaf faces: right, up) and name.json (the mesh, Y up).
"""
import bpy, json, math, mathutils, os, sys
import numpy as np
from PIL import Image
from scipy.cluster.vq import kmeans2

src, obj, out, name, K, size, seed = sys.argv[-7:]; K, size, seed = int(K), int(size), int(seed)
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=src); sc = bpy.context.scene
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; b = w.node_tree.nodes['Background'].inputs; b[0].default_value = (1, 1, 1, 1); b[1].default_value = 1
sc.render.engine = 'CYCLES'; c = sc.cycles; c.samples = 14; c.use_denoising = False; c.max_bounces = 3; c.transparent_max_bounces = 24; sc.render.film_transparent = True; sc.render.use_persistent_data = True; sc.view_settings.view_transform = 'Standard'
cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); cam.data.type = 'ORTHO'; sc.collection.objects.link(cam); sc.camera = cam
o = next(o for o in sc.objects if o.type == 'MESH' and o.name.startswith(obj)); m = o.data; mats = list(m.materials)
def read(col, key, n, k=1, t=np.float32): a = np.empty(n * k, t); col.foreach_get(key, a); return a.reshape(n, k) if k > 1 else a
V = read(m.vertices, 'co', len(m.vertices), 3); W = np.array(o.matrix_world); V = V @ W[:3, :3].T + W[:3, 3]; nf = len(m.polygons)
L = read(m.loops, 'vertex_index', len(m.loops), 1, np.int32).reshape(nf, 3); MI = read(m.polygons, 'material_index', nf, 1, np.int32)
UV = {u.name: read(u.data, 'uv', len(m.loops), 2).reshape(nf, 3, 2) for u in m.uv_layers}
CA = {a.name: (a.domain, read(a.data, 'color', len(a.data), 4)) for a in m.color_attributes}
base = V[V[:, 2] < V[:, 2].min() + .06 * np.ptp(V[:, 2])]; V -= [np.median(base[:, 0]), np.median(base[:, 1]), 0]; tall = float(V[:, 2].max()); C = V[L].mean(1)
kinds = [x.name for x in mats]; is_ = lambda s: np.isin(MI, [i for i, k in enumerate(kinds) if s(k)])
stem = is_(lambda k: 'trunk' in k)
if not stem.any() and 'fir' in obj: stem = is_(lambda k: k.endswith('branches')) & (np.hypot(C[:, 0], C[:, 1]) < .012 * tall * (1.15 - C[:, 2] / tall) + .03)
straight = 'fir' in obj; rnd = np.random.default_rng(seed); rest = np.where(~stem)[0]; some = C[rnd.choice(rest, min(40000, len(rest)), False)]
weight = np.array([1, 1, 1.25 if straight else 1]); mid, _ = kmeans2(some * weight, K, minit='++', seed=seed, iter=30)
tag = np.full(nf, -1); 
for a in range(0, len(rest), 200000): q = rest[a:a + 200000]; tag[q] = ((C[q][:, None] * weight - mid[None]) ** 2).sum(2).argmin(1)
if not straight and stem.any(): tag[stem] = K # a crooked trunk is a cluster of its own
bpy.data.objects.remove(o)

def piece(sel):
    f = np.where(sel)[0]; n = len(f); g = bpy.data.meshes.new('p'); g.vertices.add(n * 3); g.vertices.foreach_set('co', V[L[f]].astype(np.float32).ravel()); g.loops.add(n * 3); g.loops.foreach_set('vertex_index', np.arange(n * 3, dtype=np.int32)); g.polygons.add(n); g.polygons.foreach_set('loop_start', np.arange(0, n * 3, 3, dtype=np.int32))
    for x in mats: g.materials.append(x)
    g.polygons.foreach_set('material_index', MI[f])
    for k, a in UV.items(): g.uv_layers.new(name=k).data.foreach_set('uv', a[f].ravel())
    for k, (dom, a) in CA.items(): v = a[L[f]] if dom == 'POINT' else a.reshape(nf, 3, 4)[f]; g.color_attributes.new(k, 'FLOAT_COLOR', 'CORNER').data.foreach_set('color', v.astype(np.float32).ravel())
    g.update(); e = bpy.data.objects.new('p', g); sc.collection.objects.link(e); e.visible_camera = False; return e
parts = {k: piece(tag == k) for k in np.unique(tag)}; crown = np.array([0, 0, tall * (.45 if straight else .62)])
cards = [] # cluster, middle, right, up, back, half width, half height
for k in parts:
    if k < 0: continue
    P = V[L[tag == k]].reshape(-1, 3); P = P[rnd.choice(len(P), min(len(P), 60000), False)]; c0 = (np.percentile(P, 2, 0) + np.percentile(P, 98, 0)) / 2
    away = c0 * [1, 1, 0]; away = away / np.linalg.norm(away) if np.linalg.norm(away) > .04 * tall else np.array([math.cos(k), math.sin(k), 0])
    if k == K: views = [np.array([math.cos(t), math.sin(t), 0]) for t in (0, math.pi / 3, 2 * math.pi / 3)]
    else: a = away + [0, 0, .3 + .5 * max(0, c0[2] / tall - .6)]; views = [a / np.linalg.norm(a), np.cross(away, [0, 0, 1])]
    for back in views:
        right = np.cross([0, 0, 1], back); right /= np.linalg.norm(right); up = np.cross(back, right); x, y = (P - c0) @ right, (P - c0) @ up; x0, x1, y0, y1 = *np.percentile(x, [.2, 99.8]), *np.percentile(y, [.2, 99.8])
        cards.append((k, c0 + right * (x0 + x1) / 2 + up * (y0 + y1) / 2, right, up, back, (x1 - x0) / 2 * 1.04, (y1 - y0) / 2 * 1.04))
n = math.ceil(math.sqrt(len(cards) + 1)); cell = size // n; room = 3; shot = cell - 2 * room; print('@', name, nf, 'triangles', len(cards), 'cards', cell, 'pixels each', flush=True)

def photograph():
    sheet = np.zeros((size, size, 4), np.float32); last = None
    for i, (k, mid_, right, up, back, a, b_) in enumerate(cards):
        if last is not parts[k]:
            if last: last.visible_camera = False
            last = parts[k]; last.visible_camera = True
        M = mathutils.Matrix([[*r, 0] for r in np.stack([right, up, back], 1)] + [[0, 0, 0, 1]]); M.translation = mathutils.Vector(mid_ + back * 60); cam.matrix_world = M; cam.data.clip_start = 1; cam.data.clip_end = 200
        big = max(a, b_); rx, ry = (shot, max(8, round(shot * b_ / a))) if a > b_ else (max(8, round(shot * a / b_)), shot); cam.data.ortho_scale = 2 * big
        sc.render.resolution_x, sc.render.resolution_y = rx, ry; sc.render.filepath = f'{out}/_{name}.png'; bpy.ops.render.render(write_still=True)
        im = np.array(Image.open(sc.render.filepath).convert('RGBA')).astype(np.float32); X, Y = i % n * cell + room, i // n * cell + room; sheet[Y:Y + ry, X:X + rx] = im; boxes[i] = (X, Y, rx, ry)
    last.visible_camera = False; return sheet
def bleed(a):
    """Spread the leaf colours into the clear parts, so edges never show a dark or light rim."""
    rgb, k = a[..., :3] * (a[..., 3:] / 255), a[..., 3:] / 255; tot, wt = rgb.copy(), k.copy(); h, w_ = k.shape[:2]; f = 1
    while f < 64:
        f *= 2; H, W_ = h // f, w_ // f; r = rgb.reshape(H, f, W_, f, 3).sum((1, 3)); q = k.reshape(H, f, W_, f, 1).sum((1, 3)); m_ = np.where(wt < 1e-3)[0:2]
        tot[m_] += r[m_[0] // f, m_[1] // f] * 1e-4; wt[m_] += q[m_[0] // f, m_[1] // f] * 1e-4
    a[..., :3] = np.where(k > .98, a[..., :3], np.where(wt > 1e-7, tot / np.maximum(wt, 1e-9), 128 if a is turned else 40)); return np.clip(a, 0, 255)
boxes, turned = {}, None; colour = photograph()
bark = os.path.join(os.path.dirname(src), 'textures'); f = [x for x in sorted(os.listdir(bark)) if 'diff' in x and ('trunk' in x or 'branch' in x or 'bark' in x)]; X, Y = (n - 1) * cell, (n - 1) * cell
if straight: # the last square holds bark
    want = f'trunk_{obj[-1]}' if 'tree' in obj else 'branches'; f = [x for x in f if want in x] or f; im = np.array(Image.open(f'{bark}/{f[0]}').convert('RGB').resize((cell, cell), Image.LANCZOS)).astype(np.float32); colour[Y:Y + cell, X:X + cell, :3] = im * .62; colour[Y:Y + cell, X:X + cell, 3] = 255
# The second set: every leaf painted with the direction it faces, as seen by the camera.
for x in mats:
    t = x.node_tree; p = next(q for q in t.nodes if q.type == 'BSDF_PRINCIPLED'); end = next(q for q in t.nodes if q.type == 'OUTPUT_MATERIAL'); g = t.nodes.new('ShaderNodeNewGeometry'); v = t.nodes.new('ShaderNodeVectorTransform'); v.vector_type = 'NORMAL'; v.convert_from = 'WORLD'; v.convert_to = 'CAMERA'
    h = t.nodes.new('ShaderNodeVectorMath'); h.operation = 'MULTIPLY_ADD'; h.inputs[1].default_value = h.inputs[2].default_value = (.5, .5, .5); e = t.nodes.new('ShaderNodeEmission'); clear = t.nodes.new('ShaderNodeBsdfTransparent'); mix = t.nodes.new('ShaderNodeMixShader')
    t.links.new(g.outputs['Normal'], v.inputs[0]); t.links.new(v.outputs[0], h.inputs[0]); t.links.new(h.outputs[0], e.inputs[0]); a = p.inputs['Alpha']; mix.inputs[0].default_value = a.default_value
    if a.is_linked: t.links.new(a.links[0].from_socket, mix.inputs[0])
    t.links.new(clear.outputs[0], mix.inputs[1]); t.links.new(e.outputs[0], mix.inputs[2]); t.links.new(mix.outputs[0], end.inputs['Surface'])
sc.view_settings.view_transform = 'Raw'; c.samples = 6; c.max_bounces = 0; turned = photograph(); turned[Y:Y + cell, X:X + cell] = [128, 128, 255, 255]
Image.fromarray(bleed(colour).astype(np.uint8)).save(f'{out}/{name}.webp', quality=78, method=6, exact=True); q = bleed(turned)[..., :3]; q[..., 2] = 128; Image.fromarray(q.astype(np.uint8)).resize((size // 2, size // 2), Image.LANCZOS).save(f'{out}/{name}_n.webp', quality=74, method=6)

pos, nor, uv, ix = [], [], [], []; turn = lambda v: [round(float(v[0]), 4), round(float(v[2]), 4), round(float(-v[1]), 4)]
for i, (k, mid_, right, up, back, a, b_) in enumerate(cards):
    X_, Y_, rx, ry = boxes[i]; s = len(pos)
    for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1)): p = mid_ + right * a * u + up * b_ * v; d = p - crown; d[2] *= .55 if straight else 1; d = d / (np.linalg.norm(d) + 1e-6) + [0, 0, .35]; pos.append(turn(p)); nor.append(turn(d / np.linalg.norm(d))); uv.append([round((X_ + rx * (u + 1) / 2) / size, 5), round((Y_ + ry * (1 - v) / 2) / size, 5)])
    ix += [s, s + 1, s + 2, s, s + 2, s + 3]
if straight:
    P = V[L[stem]].reshape(-1, 3); z = 0.; rings = []
    while True:
        near = P[np.abs(P[:, 2] - z) < .02 * tall]
        if len(near) < 20 or z > tall * .97: break
        x, y = np.median(near[:, 0]), np.median(near[:, 1]); r = max(.012, float(np.percentile(np.hypot(near[:, 0] - x, near[:, 1] - y), 70))); rings.append((x, y, z, r)); z += max(tall / 14, 5 * r)
    N = 7; a = (n - 1) * cell / size + .004; b_ = cell / size - .008
    for (x, y, z, r), (x2, y2, z2, r2) in zip(rings, rings[1:]):
        s = len(pos)
        for j in range(N + 1):
            t = j / N * 2 * math.pi; d = [math.cos(t), math.sin(t), 0]
            for X_, Y_, Z_, R, v in ((x, y, z, r, 1), (x2, y2, z2, r2, 0)): pos.append(turn([X_ + d[0] * R, Y_ + d[1] * R, Z_])); nor.append(turn(d)); uv.append([round(a + b_ * j / N, 5), round(a + b_ * v, 5)])
        for j in range(N): q = s + j * 2; ix += [q, q + 2, q + 3, q, q + 3, q + 1]
json.dump(dict(tall=tall, cards=len(cards), **(dict(bark=round((n - 1) * cell / size, 5)) if straight else {}), pos=pos, nor=nor, uv=uv, ix=ix), open(f'{out}/{name}.json', 'w'), separators=(',', ':')); print('@ done', name, len(ix) // 3, 'triangles', [os.path.getsize(f'{out}/{name}{e}') for e in ('.webp', '_n.webp', '.json')], flush=True)
