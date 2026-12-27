"""Turns one multi-million-triangle tree into the close-up version drawn beside the road: a trunk measured off the scan, its own branches as
thin tubes, and every tuft of needles or leaves as a small folded picture of a real twig, standing where the scan's needles stand.
Run in Blender's Python, one tree at a time:
    python -I tools/grow_trees.py tree.gltf object outdir name tufts seed
Writes name.bin: a JSON head (length first), then for `leaf` and for `trunk`: positions (int16 x4, the last is openness), normals (int8 x4), uv (uint16 x2), indices (uint16).
"""
import bpy, json, math, struct, sys, gzip
import numpy as np
from PIL import Image
from scipy import ndimage
from scipy.cluster.vq import kmeans2
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

src, obj, out, name, K, seed = sys.argv[-6:]; K, seed = int(K), int(seed); rnd = np.random.default_rng(seed); fir = 'fir' in obj
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=src); sc = bpy.context.scene
o = next(o for o in sc.objects if o.type == 'MESH' and o.name.startswith(obj)); m = o.data; kinds = [x.name for x in m.materials]
def read(col, key, n, k=1, t=np.float32): a = np.empty(n * k, t); col.foreach_get(key, a); return a.reshape(n, k) if k > 1 else a
V = read(m.vertices, 'co', len(m.vertices), 3); W = np.array(o.matrix_world); V = V @ W[:3, :3].T + W[:3, 3]; nf = len(m.polygons)
L = read(m.loops, 'vertex_index', len(m.loops), 1, np.int32).reshape(nf, 3); MI = read(m.polygons, 'material_index', nf, 1, np.int32); UV = read(m.uv_layers[0].data, 'uv', len(m.loops), 2).reshape(nf, 3, 2)
base = V[V[:, 2] < V[:, 2].min() + .06 * np.ptp(V[:, 2])]; V -= [np.median(base[:, 0]), np.median(base[:, 1]), 0]; tall = float(V[:, 2].max()); unit = lambda v: v / (np.linalg.norm(v, axis=-1, keepdims=True) + 1e-9)
is_ = lambda *s: np.isin(MI, [i for i, k in enumerate(kinds) if any(x in k for x in s)])
def pieces(sel):
    f = np.where(sel)[0]; q = np.unique((V[L[f]].reshape(-1, 3) * 5000).round().astype(np.int64), axis=0, return_inverse=True)[1].ravel().reshape(-1, 3); n = q.max() + 1
    p = connected_components(coo_matrix((np.ones(len(q) * 2), (np.r_[q[:, 0], q[:, 1]], np.r_[q[:, 1], q[:, 2]])), (n, n)), directed=False)[1][q[:, 0]]; order = np.argsort(p, kind='stable'); return [f[x] for x in np.split(order, np.cumsum(np.bincount(p))[:-1]) if len(x)]

A = dict(leaf=[], trunk=[]) # each piece: positions, normals, uv, openness, triangles
def add(to, P, N, U, D, I): A[to].append((np.asarray(P, float), np.asarray(N, float), np.asarray(U, float), np.broadcast_to(np.asarray(D, float), len(P)), np.asarray(I, int)))
def tube(to, C, R, sides, uv, D):
    """A tube through the points C; uv(j, i) gives the picture's place."""
    C = np.asarray(C); T = unit(np.gradient(C, axis=0)); side = unit(np.cross(T, [0, 0, 1.] if abs(T[0][2]) < .9 else [1., 0, 0])); up = np.cross(side, T); a = np.linspace(0, 2 * math.pi, sides + 1); P, N, U, I = [], [], [], []
    for i in range(len(C)):
        for j in range(sides + 1): d = side[i] * math.cos(a[j]) + up[i] * math.sin(a[j]); P.append(C[i] + d * R[i]); N.append(d); U.append(uv(j / sides, i))
    for i in range(len(C) - 1):
        for j in range(sides): q = i * (sides + 1) + j; s = q + sides + 1; I += [[q, q + 1, s + 1], [q, s + 1, s]]
    add(to, P, N, U, D, I)

# --- The wood ---
wood = pieces(is_('trunk') if is_('trunk').any() else is_('branches') & ~is_('dead')); big = max(wood, key=len); T = V[L[big]].reshape(-1, 3); top = T[:, 2].max()
if fir:
    S = 14; z = -.05; rings = []
    while z < top * .985:
        h = max(.02, .006 * tall); near = T[np.abs(T[:, 2] - z) < h]
        while len(near) < 40 and h < tall * .06: h *= 1.5; near = T[np.abs(T[:, 2] - z) < h]
        c = np.median(near[:, :2], 0); d = near[:, :2] - c; r = np.hypot(*d.T); a = (np.arctan2(d[:, 1], d[:, 0]) / (2 * math.pi) * S).round().astype(int) % S; R = np.array([np.median(r[a == k]) if (a == k).any() else np.median(r) for k in range(S)]); R = np.minimum(R, np.median(R) * 1.9); R = (R * 2 + np.roll(R, 1) + np.roll(R, -1)) / 4; rings.append((c, z, R)); z += max(.05 + z * .22 if z < 1.5 else .45, tall / 26 if z > 2 else 0)
    P, N, U, D, I = [], [], [], [], []; v = 0; last = None; mid = np.median(rings[len(rings) // 4][2])
    around = max(1, round(2 * math.pi * mid / .75))
    for i, (c, z, R) in enumerate(rings):
        r = R.mean(); v += 0 if last is None else (z - last) * around / (2 * math.pi * max(r, mid * .5)); last = z
        for j in range(S + 1): t = j / S * 2 * math.pi; P.append([c[0] + math.cos(t) * R[j % S], c[1] + math.sin(t) * R[j % S], z]); N.append([math.cos(t), math.sin(t), .1]); U.append([j / S * around, v]); D.append(.55 + .45 * max(0, 1 - z / tall * 2.5))
    for i in range(len(rings) - 1):
        for j in range(S): q = i * (S + 1) + j; s = q + S + 1; I += [[q, q + 1, s + 1], [q, s + 1, s]]
    add('trunk', P, N, U, D, I)
else: # a crooked trunk keeps its own shape and its own picture
    g = bpy.data.meshes.new('t'); q, back = np.unique((T * 5000).round().astype(np.int64), axis=0, return_inverse=True); back = back.ravel(); g.from_pydata((q / 5000).tolist(), [], back.reshape(-1, 3).tolist(), shade_flat=False); keep = [p.index for p in g.polygons]
    u = g.uv_layers.new(name='u'); u.data.foreach_set('uv', UV[big].astype(np.float32).ravel()[:len(g.loops) * 2]); e = bpy.data.objects.new('t', g); sc.collection.objects.link(e); d = e.modifiers.new('d', 'DECIMATE'); d.ratio = 2600 / len(g.polygons); r = e.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); r.calc_loop_triangles(); uv = r.uv_layers[0].data; P, N, U = [], [], []
    for t in r.loop_triangles:
        for l, x in zip(t.loops, t.vertices): P.append(r.vertices[x].co[:]); N.append(r.vertices[x].normal[:]); U.append([uv[l].uv[0], 1 - uv[l].uv[1]])
    add('trunk', P, N, U, .8, np.arange(len(P)).reshape(-1, 3))
zs = np.linspace(0, top, 40); cen = np.array([np.median(T[np.abs(T[:, 2] - z) < top / 25][:, :2], 0) for z in zs]); axis = lambda P: np.stack([np.interp(P[..., 2], zs, cen[:, k]) for k in (0, 1)], -1)
leafy = is_('twig', 'leaves'); C = V[L[leafy]].mean(1); some = C[rnd.choice(len(C), min(len(C), 70000), False)]; hs = np.linspace(0, tall, 30); crown = np.array([np.percentile(np.hypot(*(some[np.abs(some[:, 2] - h) < tall / 18][:, :2] - axis(some[np.abs(some[:, 2] - h) < tall / 18])).T), 92) if (np.abs(some[:, 2] - h) < tall / 18).sum() > 20 else .3 for h in hs])
def openness(P): P = np.asarray(P); r = np.hypot(*(P[..., :2] - axis(P)).T); return np.clip(.18 + .82 * (r / np.interp(P[..., 2], hs, crown)) ** 1.3 + .25 * (P[..., 2] / tall) ** 3, 0, 1)
others = [p for p in wood if p is not big and len(p) > 8] + pieces(is_('dead')) if is_('dead').any() else [p for p in wood if p is not big and len(p) > 8]
others += pieces(is_('bark') if is_('bark').any() else is_('branches') & ~is_('trunk')) if is_('trunk').any() else []; strip = .118
for p in others:
    P = V[L[p]].reshape(-1, 3); c = P.mean(0); w = np.linalg.svd(P - c, full_matrices=False)[2][0]; t = (P - c) @ w; long = np.ptp(t)
    if long < (.35 if fir else .22): continue
    n = 2 + (long > .5) + (long > 1.1) + (long > 1.9); e = np.linspace(t.min(), t.max(), n); w_ = long / n * .45; Q, R = [], []
    for x in e: s = P[np.abs(t - x) < w_]; s = s if len(s) else P[[np.abs(t - x).argmin()]]; Q.append(np.median(s, 0)); d = s - Q[-1]; R.append(np.median(np.linalg.norm(d - np.outer(d @ w, w), axis=1)))
    Q[0], Q[-1] = P[t.argmin()], P[t.argmax()]; inner = np.hypot(*(np.array(Q)[:, :2] - axis(np.array(Q))).T)
    if inner[0] > inner[-1]: Q, R = Q[::-1], R[::-1]
    R = np.clip(np.array(R) * (.62 if fir else 1), .004, .024 if fir else .05); R = np.minimum.accumulate(R); R[-1] = max(.0025, R[-1] * .5); tube('leaf' if fir else 'trunk', Q, R, 4 if long > 1 else 3, (lambda j, i: [.004 + strip * j, i * long / n * .8 % 1 if n < 3 else i / n]) if fir else (lambda j, i: [.03 + .2 * j, .05 + .5 * i / n]), float(np.clip(openness(c), .3, 1)))

# --- The twigs' pictures, cut out of the scan's own sheet ---
import os; tex = os.path.join(os.path.dirname(src), 'textures'); f = next(x for x in sorted(os.listdir(tex)) if x.split('.')[0].endswith('_alpha')); al = np.array(Image.open(f'{tex}/{f}')).astype(float); al = al if al.ndim == 2 else al[..., 0]; al /= al.max(); n = len(al)
if fir:
    lab, k = ndimage.label(ndimage.binary_dilation(al > .4, iterations=4)); boxes = [(b[1].start / n, b[0].start / n, b[1].stop / n, b[0].stop / n) for b in ndimage.find_objects(lab) if b[1].start > .15 * n and b[0].stop < .84 * n and b[0].stop - b[0].start > .2 * n]
else: # single leaves lie in rows; one whole twig stands in the middle
    boxes = [(.548, .03, .848, .665)]
print('@', name, len(boxes), 'pictures', [[round(x, 3) for x in b] for b in boxes], flush=True)

# --- Every tuft ---
if fir:
    mid, tag = kmeans2(some, K, minit='points', seed=seed, iter=14); G = [some[tag == k] for k in range(K)]
else:
    G = [V[L[p]].reshape(-1, 3) for p in pieces(leafy) if len(p) > 100]; print('@ sprays', len(G), 'of', len(pieces(leafy)))
    if len(G) > K: G = [G[i] for i in rnd.choice(len(G), K, False)]
for g in G:
    if len(g) < 6: continue
    c = g.mean(0); u, s, w = np.linalg.svd(g - c, full_matrices=False); out_ = c * [1, 1, 0] - [*axis(c), 0]; r = np.linalg.norm(out_); out_ = out_ / (r + 1e-6); d = w[0]
    want = unit(out_ + [0, 0, .25 + .9 * max(0, c[2] / tall - .75) * 4 * fir]); d = d * (1 if d @ want > 0 else -1)
    if fir: d = unit(d * (s[0] / s[1] - .9) + want * .6)
    side = unit(np.cross(d, [0, 0, 1.])); up = np.cross(side, d); roll = rnd.normal(0, .55); side, up = side * math.cos(roll) + up * math.sin(roll), up * math.cos(roll) - side * math.sin(roll)
    x, y = (g - c) @ d, (g - c) @ side; a, b = np.percentile(x, [3, 97]); long = np.clip((b - a) * (1.75 if fir else 1.3), .42 if fir else .12, 1.25); bx = boxes[rnd.integers(len(boxes))]; wide = long * (bx[2] - bx[0]) / (bx[3] - bx[1]) * (1.3 if fir else 1.25); start = c + d * (b - long * (.9 if fir else .97)); flip = rnd.random() < .5
    fold, droop = .32, .1; P, N, U, I = [], [], [], []
    for i in range(2):
        t = i
        for j in (-1, 0, 1): p = start + d * long * t + side * j * wide / 2 + up * ((abs(j) * fold * wide / 2) * (1 if fir else -1) - droop * long * t * t); P.append(p); q = p - [*axis(p), 0]; q[2] = 0; N.append(unit(unit(q + 1e-6) * .8 + up * .5 * np.sign(up[2] + 1e-6) + [0, 0, .35] - side * j * .25)); h = (j * (-1 if flip else 1) + 1) / 2; U.append([bx[0] + (bx[2] - bx[0]) * h, bx[3] - (bx[3] - bx[1]) * t])
    I = [[0, 1, 4], [0, 4, 3], [1, 2, 5], [1, 5, 4]]
    if fir: # needles stand out all round the twig: a second picture stands across the first
        e = boxes[rnd.integers(len(boxes))]; w2 = long * (e[2] - e[0]) / (e[3] - e[1]) * 1.05
        for i, j in ((0, -1), (0, 1), (1, 1), (1, -1)): p = start + d * long * i * .94 + (up * .93 + side * .37) * j * w2 / 2 - up * droop * long * i; P.append(p); q = p - [*axis(p), 0]; q[2] = 0; N.append(unit(unit(q + 1e-6) * .8 + side * .2 + [0, 0, .35 + .3 * j])); U.append([e[0] + (e[2] - e[0]) * (j + 1) / 2, e[3] - (e[3] - e[1]) * i])
        I += [[6, 7, 8], [6, 8, 9]]
    add('leaf', P, N, U, openness(np.array(P)), I)

head = dict(tall=round(tall, 3), parts={}); blob = b''; turn = lambda v: np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1)
for k, l in A.items():
    P, N, U, D = (np.concatenate([x[i] for x in l]) for i in range(4)); at = np.cumsum([0] + [len(x[0]) for x in l]); I = np.concatenate([x[4] + a for x, a in zip(l, at)])
    q, first, back = np.unique(np.c_[turn(P).round(4), U.round(4), turn(N).round(2)], axis=0, return_index=True, return_inverse=True); P, N, U, D, I = P[first], N[first], U[first], D[first], back.ravel()[I]; assert len(P) < 65536, len(P)
    big_ = float(np.abs(P).max()); lo, hi = U.min(0), U.max(0); head['parts'][k] = dict(verts=len(P), tris=len(I), scale=big_, uv=[*lo.round(6).tolist(), *(hi - lo).round(6).tolist()]); pos = np.c_[turn(P) / big_ * 32767, D * 32767].round().astype('<i2'); nor = np.c_[turn(unit(N)) * 127, np.zeros(len(N))].round().astype('i1'); uv = ((U - lo) / (hi - lo) * 65535).round().astype('<u2')
    blob += pos.tobytes() + nor.tobytes() + uv.tobytes() + I.astype('<u2').tobytes() + (b'\0\0' if len(I) % 2 else b''); print('@', k, len(P), 'corners', len(I), 'triangles', flush=True)
h = json.dumps(head).encode(); h += b' ' * (-len(h) % 4); b = gzip.compress(struct.pack('<I', len(h)) + h + blob, 9); open(f'{out}/{name}.bin', 'wb').write(b); print('@ done', name, len(b), 'bytes', flush=True)
