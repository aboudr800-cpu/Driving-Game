"""Turns one multi-million-triangle fir into a light 3D tree made of its own boughs. Every bough is found by its wood, from the trunk to the
tip. A few dozen typical ones are photographed from above, from the side and from the tip, and each real bough becomes three crossed
pictures of the one most like it, standing exactly where it grew, round a trunk of real geometry.
Run in Blender's Python, one tree at a time:
    python -I tools/bake_boughs.py tree.gltf object outdir name pictured_boughs picture_size seed
Writes name.webp (colour and shape), name_n.webp (which way each needle faces) and name.json (the mesh, Y up; `lite` is a lighter set of triangles).
"""
import bpy, json, math, mathutils, os, sys
import numpy as np
from PIL import Image
from scipy.cluster.vq import kmeans2
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

src, obj, out, name, K, size, seed = sys.argv[-7:]; K, size, seed = int(K), int(size), int(seed); rnd = np.random.default_rng(seed)
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=src); sc = bpy.context.scene
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; b = w.node_tree.nodes['Background'].inputs; b[0].default_value = (1, 1, 1, 1); b[1].default_value = 1
sc.render.engine = 'CYCLES'; c = sc.cycles; c.samples = 20; c.use_denoising = False; c.max_bounces = 4; c.transparent_max_bounces = 24; sc.render.film_transparent = True; sc.render.use_persistent_data = True; sc.view_settings.view_transform = 'Standard'
cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); cam.data.type = 'ORTHO'; sc.collection.objects.link(cam); sc.camera = cam
o = next(o for o in sc.objects if o.type == 'MESH' and o.name.startswith(obj)); m = o.data; mats = list(m.materials); kinds = [x.name for x in mats]
def read(col, key, n, k=1, t=np.float32): a = np.empty(n * k, t); col.foreach_get(key, a); return a.reshape(n, k) if k > 1 else a
V = read(m.vertices, 'co', len(m.vertices), 3); W = np.array(o.matrix_world); V = V @ W[:3, :3].T + W[:3, 3]; nf = len(m.polygons)
L = read(m.loops, 'vertex_index', len(m.loops), 1, np.int32).reshape(nf, 3); MI = read(m.polygons, 'material_index', nf, 1, np.int32)
UV = {u.name: read(u.data, 'uv', len(m.loops), 2).reshape(nf, 3, 2) for u in m.uv_layers}
CA = {a.name: (a.domain, read(a.data, 'color', len(a.data), 4)) for a in m.color_attributes}
base = V[V[:, 2] < V[:, 2].min() + .06 * np.ptp(V[:, 2])]; V -= [np.median(base[:, 0]), np.median(base[:, 1]), 0]; tall = float(V[:, 2].max())
for e in [e for e in sc.objects if e is not cam]: bpy.data.objects.remove(e) # its neighbours in the file would get into the pictures

# Loose parts: the trunk, the wood of each bough, and single twigs. Each belongs to the nearest bough.
q = np.unique((V * 2000).round().astype(np.int64), axis=0, return_inverse=True)[1].ravel(); F = q[L]; n = q.max() + 1
part = connected_components(coo_matrix((np.ones(len(F) * 2), (np.r_[F[:, 0], F[:, 1]], np.r_[F[:, 1], F[:, 2]])), (n, n)), directed=False)[1][F[:, 0]]
is_wood = np.array([('bark' in k or 'trunk' in k or k.endswith('branches')) and 'dead' not in k for k in kinds])[MI]; dead = np.array(['dead' in k for k in kinds])[MI]
stem_mat = np.array(['trunk' in k for k in kinds])[MI]; trunk = np.bincount(part[stem_mat if stem_mat.any() else is_wood]).argmax(); T = V[L[part == trunk]].reshape(-1, 3); top = T[:, 2].max()
zs = np.linspace(0, top, 40); cen = np.array([np.median(T[np.abs(T[:, 2] - z) < top / 25][:, :2], 0) if (np.abs(T[:, 2] - z) < top / 25).sum() > 5 else [np.nan] * 2 for z in zs]); ok = ~np.isnan(cen[:, 0])
axis = lambda z: np.stack([np.interp(z, zs[ok], cen[ok, k]) for k in (0, 1)], -1); radius = lambda P: np.hypot(*(P[:, :2] - axis(P[:, 2])).T)
boughs, roots, pts, own = [], [], [], []
for i in np.unique(part[is_wood & (part != trunk)]):
    P = V[L[part == i]].reshape(-1, 3); r = radius(P); a, e = P[r.argmin()], P[r.argmax()]; long = np.linalg.norm(e - a)
    if r.min() < .22 and long > .3: near = P[np.abs((P - a) @ (e - a) / long - long / 2) < long * .12]; roots.append((a, near.mean(0) if len(near) else (a + e) / 2, e)); pts.append(P); own.append(np.full(len(P), len(boughs))); boughs.append(i)
tree = cKDTree(np.concatenate(pts)); own = np.concatenate(own); mid = np.stack([np.bincount(part, weights=V[L].mean(1)[:, k]) / np.maximum(1, np.bincount(part)) for k in range(3)], 1); belongs = own[tree.query(mid)[1]]
tag = belongs[part]; tag[(part == trunk) | dead] = -1; print('@', name, nf, 'triangles', len(boughs), 'boughs, tall', round(tall, 1), flush=True)

# Each bough's own frame: out along the wood, sideways, and up off it.
frames = []
for k, (a, h, e) in enumerate(roots):
    P = V[L[tag == k]].reshape(-1, 3)
    if len(P) < 200: frames.append(None); continue
    x = e - a; x /= np.linalg.norm(x); s = np.cross([0, 0, 1], x); s /= np.linalg.norm(s) + 1e-9; u = np.cross(x, s); q = (P - a) @ np.stack([x, s, u], 1); lo, hi = np.percentile(q, .4, 0), np.percentile(q, 99.6, 0); lo[0] = max(lo[0], -.1); frames.append(dict(a=a, x=x, s=s, u=u, lo=lo, hi=hi, bend=float((h - a) @ u), n=len(P)))
good = [k for k, f in enumerate(frames) if f]; feature = lambda f: np.r_[np.log(f['hi'][0]) * 1.6, np.log(f['hi'][1] - f['lo'][1]), np.log(f['hi'][2] - f['lo'][2]) * .7, np.log(f['n']) * .5]
X = np.array([feature(frames[k]) for k in good]); cent, lab = kmeans2(X, K, minit='++', seed=seed, iter=40); chosen = sorted({good[int((((X - cent[j]) ** 2).sum(1) - .15 * X[:, 3] + 9 * (lab != j)).argmin())] for j in range(K) if (lab == j).any()}); CX = np.array([feature(frames[k]) for k in chosen])

def piece(sel):
    f = np.where(sel)[0]; n = len(f); g = bpy.data.meshes.new('p'); g.vertices.add(n * 3); g.vertices.foreach_set('co', V[L[f]].astype(np.float32).ravel()); g.loops.add(n * 3); g.loops.foreach_set('vertex_index', np.arange(n * 3, dtype=np.int32)); g.polygons.add(n); g.polygons.foreach_set('loop_start', np.arange(0, n * 3, 3, dtype=np.int32))
    for x in mats: g.materials.append(x)
    g.polygons.foreach_set('material_index', MI[f])
    for k, a in UV.items(): g.uv_layers.new(name=k).data.foreach_set('uv', a[f].ravel())
    for k, (dom, a) in CA.items(): v = a[L[f]] if dom == 'POINT' else a.reshape(nf, 3, 4)[f]; g.color_attributes.new(k, 'FLOAT_COLOR', 'CORNER').data.foreach_set('color', v.astype(np.float32).ravel())
    g.update(); e = bpy.data.objects.new('p', g); sc.collection.objects.link(e); e.visible_camera = False; e.hide_render = True; return e
parts = {k: piece(tag == k) for k in chosen}
# Three pictures of each: from above (out to the right), from the side (out to the right), from the tip.
shots = []
for k in chosen:
    f = frames[k]; lo, hi = f['lo'], f['hi']; at = lambda x, s, u: f['a'] + f['x'] * x + f['s'] * s + f['u'] * u; M = (lo + hi) / 2; H = (hi - lo) / 2 * 1.03
    shots += [(k, at(*M), f['x'], f['s'], f['u'], H[0], H[1]), (k, at(*M), f['x'], f['u'], -f['s'], H[0], H[2]), (k, at(*M), f['s'], f['u'], f['x'], H[1], H[2])]
# Pack them in rows, tallest first, as large as the sheet allows.
def pack(scale):
    place, x, y, row = {}, 4, 4, 0
    for i in sorted(range(len(shots)), key=lambda i: -shots[i][6]):
        rx, ry = max(8, round(shots[i][5] * 2 * scale)), max(8, round(shots[i][6] * 2 * scale))
        if x + rx + 4 > size: x, y, row = 4, y + row + 8, 0
        place[i] = (x, y, rx, ry); x += rx + 8; row = max(row, ry)
    return place, y + row + 4
strip = size // 8; lo, hi = 10., 4000.
for _ in range(40): s = (lo + hi) / 2; lo, hi = (s, hi) if pack(s)[1] < size - strip and max(p[2] for p in pack(s)[0].values()) < size - 8 else (lo, s)
place = pack(lo)[0]; print('@ pictures', len(shots), round(lo), 'pixels a metre', flush=True)
def photograph():
    sheet = np.zeros((size, size, 4), np.float32); last = None
    for i, (k, mid_, right, up, back, a, b_) in enumerate(shots):
        if last is not parts[k]:
            if last: last.visible_camera = False; last.hide_render = True
            last = parts[k]; last.visible_camera = True; last.hide_render = False
        x, y, rx, ry = place[i]; M = mathutils.Matrix([[*r, 0] for r in np.stack([right, up, back], 1)] + [[0, 0, 0, 1]]); M.translation = mathutils.Vector(mid_ + back * 60); cam.matrix_world = M; cam.data.clip_start = 1; cam.data.clip_end = 200; cam.data.ortho_scale = 2 * max(a, b_)
        sc.render.resolution_x, sc.render.resolution_y = rx, ry; sc.render.filepath = f'{out}/_{name}.png'; bpy.ops.render.render(write_still=True); sheet[y:y + ry, x:x + rx] = np.array(Image.open(sc.render.filepath).convert('RGBA'))
    last.visible_camera = False; last.hide_render = True; return sheet
def bleed(a, empty):
    """Spread the needle colours into the clear parts, so edges never show a dark or light rim."""
    rgb, k = a[..., :3] * (a[..., 3:] / 255), a[..., 3:] / 255; tot, wt = rgb.copy(), k.copy(); h, w_ = k.shape[:2]; f = 1
    while f < 64:
        f *= 2; H, W_ = h // f, w_ // f; r = rgb.reshape(H, f, W_, f, 3).sum((1, 3)); q = k.reshape(H, f, W_, f, 1).sum((1, 3)); m_ = np.where(wt < 1e-3)[0:2]
        tot[m_] += r[m_[0] // f, m_[1] // f] * 1e-4; wt[m_] += q[m_[0] // f, m_[1] // f] * 1e-4
    a[..., :3] = np.where(k > .98, a[..., :3], np.where(wt > 1e-7, tot / np.maximum(wt, 1e-9), empty)); return np.clip(a, 0, 255)
colour = photograph()
folder = os.path.join(os.path.dirname(src), 'textures'); names = [x for x in sorted(os.listdir(folder)) if 'diff' in x and ('trunk' in x or 'branch' in x or 'bark' in x)]; want = 'bark' if 'tree' in obj else 'branches'; f = [x for x in names if want in x] or names
colour[size - strip:, :strip] = 255; colour[size - strip:, :strip, :3] = np.array(Image.open(f'{folder}/{f[0]}').convert('RGB').resize((strip, strip), Image.LANCZOS)) # the bark, bottom left
for x in mats: # and again with every needle painted by the direction it faces, as the camera sees it
    t = x.node_tree; p = next(q for q in t.nodes if q.type == 'BSDF_PRINCIPLED'); end = next(q for q in t.nodes if q.type == 'OUTPUT_MATERIAL'); g = t.nodes.new('ShaderNodeNewGeometry'); v = t.nodes.new('ShaderNodeVectorTransform'); v.vector_type = 'NORMAL'; v.convert_from = 'WORLD'; v.convert_to = 'CAMERA'
    h = t.nodes.new('ShaderNodeVectorMath'); h.operation = 'MULTIPLY_ADD'; h.inputs[1].default_value = h.inputs[2].default_value = (.5, .5, .5); e = t.nodes.new('ShaderNodeEmission'); clear = t.nodes.new('ShaderNodeBsdfTransparent'); mix = t.nodes.new('ShaderNodeMixShader')
    t.links.new(g.outputs['Normal'], v.inputs[0]); t.links.new(v.outputs[0], h.inputs[0]); t.links.new(h.outputs[0], e.inputs[0]); a = p.inputs['Alpha']; mix.inputs[0].default_value = a.default_value
    if a.is_linked: t.links.new(a.links[0].from_socket, mix.inputs[0])
    t.links.new(clear.outputs[0], mix.inputs[1]); t.links.new(e.outputs[0], mix.inputs[2]); t.links.new(mix.outputs[0], end.inputs['Surface'])
sc.view_settings.view_transform = 'Raw'; c.samples = 6; c.max_bounces = 0; turned = photograph(); turned[size - strip:, :strip] = [128, 128, 255, 255]
Image.fromarray(bleed(colour, 40).astype(np.uint8)).save(f'{out}/{name}.webp', quality=80, method=6, exact=True); q = bleed(turned, 128)[..., :3]; q[..., 2] = 128; Image.fromarray(q.astype(np.uint8)).resize((size // 2, size // 2), Image.LANCZOS).save(f'{out}/{name}_n.webp', quality=74, method=6)

pos, nor, uv, ix, lite, deep = [], [], [], [], [], []; turn = lambda v: [round(float(v[0]), 3), round(float(v[2]), 3), round(float(-v[1]), 3)]
def corner(p, u, v, i, shade):
    x, y, rx, ry = place[i]; a = axis(p[2]); d = np.array([p[0] - a[0], p[1] - a[1], 0]); d /= np.linalg.norm(d) + .12; d = d + [0, 0, .45]; pos.append(turn(p)); nor.append(turn(d / np.linalg.norm(d))); uv.append([round((x + rx * u) / size, 5), round((y + ry * (1 - v)) / size, 5)]); deep.append(round(shade, 2))
for k in good:
    f = frames[k]; j = int(((CX - feature(f)) ** 2).sum(1).argmin()); g = frames[chosen[j]]; lo, hi = f['lo'], f['hi']; M = (lo + hi) / 2; H = (hi - lo) / 2 * 1.03; at = lambda x, s, u: f['a'] + f['x'] * x + f['s'] * s + f['u'] * u; flip = rnd.random() < .5; first = 3 * j
    x0, x1 = M[0] - H[0], M[0] + H[0]; s0 = len(pos); in_, out_ = .35, 1.
    for t in (0, .5, 1): # from above: bent along the wood
        for v in (0, 1): corner(at(x0 + (x1 - x0) * t, (M[1] - H[1] + 2 * H[1] * v), f['bend'] if t == .5 else 0), t, 1 - v if flip else v, first, in_ + (out_ - in_) * t ** .7)
    for r in (0, 2): a, b_, e, d = s0 + r, s0 + r + 1, s0 + r + 2, s0 + r + 3; ix += [a, e, d, a, d, b_]
    s1 = len(pos)
    for x, u, v in ((x0, 0, 0), (x1, 1, 0), (x1, 1, 1), (x0, 0, 1)): corner(at(x, 0, M[2] - H[2] + 2 * H[2] * v), u, v, first + 1, in_ + (out_ - in_) * u ** .7)
    side = [s1, s1 + 1, s1 + 2, s1, s1 + 2, s1 + 3]; s2 = len(pos)
    for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)): corner(at(x0 + (x1 - x0) * .68, M[1] - H[1] + 2 * H[1] * u, M[2] - H[2] + 2 * H[2] * v), 1 - u if flip else u, v, first + 2, .85)
    end = [s2, s2 + 1, s2 + 2, s2, s2 + 2, s2 + 3]; ix += side + end; lite += side + end
leaves = len(pos); z, rings = 0., []
while True:
    near = T[np.abs(T[:, 2] - z) < .02 * tall]
    if len(near) < 12 or z > top * .97: break
    x, y = axis(z); r = max(.012, float(np.percentile(np.hypot(near[:, 0] - x, near[:, 1] - y), 60))); rings.append((x, y, z, r)); z += max(.25 if z < 1 else tall / 14, 5 * r if z >= 1 else 0)
# The scans swell into a mound of earth at the foot: a smooth flare instead.
low = next(r for x, y, z, r in rings if z > 1.2); rings = [(x, y, z, low * (1 + .55 * (1 - z / 1.2) ** 2) if z < 1.2 else r) for x, y, z, r in rings]
N = 9; e = strip / size
for (x, y, z, r), (x2, y2, z2, r2) in zip(rings, rings[1:]):
    s = len(pos)
    for j in range(N + 1):
        t = j / N * 2 * math.pi; d = [math.cos(t), math.sin(t), 0]
        for X_, Y_, Z_, R, q in ((x, y, z, r, .98), (x2, y2, z2, r2, .02)): pos.append(turn([X_ + d[0] * R, Y_ + d[1] * R, Z_])); nor.append(turn(d)); uv.append([round(e * (.02 + .96 * j / N), 5), round(1 - e + e * q, 5)]); deep.append(round(.5 + .4 * max(0, 1 - Z_ / tall * 3), 2))
    for j in range(N): q = s + j * 2; new = [q, q + 2, q + 3, q, q + 3, q + 1]; ix += new; lite += new
json.dump(dict(tall=round(tall, 3), leaves=leaves, bark=round(e, 5), pos=pos, nor=nor, uv=uv, deep=deep, ix=ix, lite=lite), open(f'{out}/{name}.json', 'w'), separators=(',', ':')); print('@ done', name, len(ix) // 3, 'and', len(lite) // 3, 'triangles', [os.path.getsize(f'{out}/{name}{e}') for e in ('.webp', '_n.webp', '.json')], flush=True)
