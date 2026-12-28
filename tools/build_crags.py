"""Packs scanned cliff faces into src/scenery/canyon/crags.bin, close-up and far versions. Free scans from Poly Haven (see CREDITS.md), fetched by tools/unreal/fetch_scans.py.
    python tools/build_crags.py <scans folder> <out.bin>
Same file layout as kit.bin (tools/build_kit.py). Each face looks along +Z in the game and stands on its foot, middle at 0, one unit a metre."""
import sys, os, io, json, gzip, glob, numpy as np, bpy, bmesh
from PIL import Image
SCANS, OUT = sys.argv[1:3]; images, mats, parts, data, at = [], {}, [], [], 0
def put(a):
    global at
    b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; at += len(b); data.append(b); return o
def picture(path, size, quality):
    if path.endswith('.exr'): i = bpy.data.images.load(os.path.abspath(path)); i.colorspace_settings.name = 'Non-Color'; w, h = i.size; a = np.empty(w * h * 4, 'f'); i.pixels.foreach_get(a); im = Image.fromarray((a.reshape(h, w, 4)[::-1, :, :3].clip(0, 1) * 255 + .5).astype('u1'))
    else: im = Image.open(path).convert('RGB')
    b = io.BytesIO(); im.resize((size, size), Image.LANCZOS).save(b, 'WEBP', quality=quality, method=6); images.append(b.getvalue()); return len(images) - 1
def add(group, mat, o, faces):
    me = o.data.copy(); q = bpy.data.objects.new(group, me); bpy.context.scene.collection.objects.link(q); bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4); bm.to_mesh(me); bm.free()
    for a in ('custom_normal', 'sharp_face', 'sharp_edge'):
        if a in me.attributes: me.attributes.remove(me.attributes[a])
    me.polygons.foreach_set('use_smooth', [True] * len(me.polygons)); m = q.modifiers.new('d', 'DECIMATE'); m.ratio = faces / sum(len(p.vertices) - 2 for p in me.polygons); me = q.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); me.calc_loop_triangles(); n = len(me.loop_triangles)
    L = np.empty(n * 3, int); me.loop_triangles.foreach_get('loops', L); V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', V); vi = np.empty(len(me.loops), int); me.loops.foreach_get('vertex_index', vi); N = np.empty(len(me.loops) * 3); me.corner_normals.foreach_get('vector', N); U = np.empty(len(me.loops) * 2); me.uv_layers[0].uv.foreach_get('vector', U)
    P, N, U = V.reshape(-1, 3)[vi[L]], N.reshape(-1, 3)[L], U.reshape(-1, 2)[L]; U[:, 1] = 1 - U[:, 1]; v = P; P = P - np.array([(v[:, 0].min() + v[:, 0].max()) / 2, 0, v[:, 2].min()]); turn = lambda V: np.stack([V[:, 0], V[:, 2], -V[:, 1]], -1); P, N = turn(P), turn(N)  # the scans look along -Y, which becomes +Z
    lo, hi = P.min(0), P.max(0); size = np.maximum(hi - lo, 1e-6); hollow = np.clip(.45 + .55 * (P[:, 2] - lo[2]) / size[2] * 1.6, 0, 1)
    rows = np.concatenate([np.round((P - lo) / size * 65535), np.round(N * 126), np.round(U * 8192), np.round(hollow[:, None] * 31)], 1).astype(np.int64); rows, inv = np.unique(rows, axis=0, return_inverse=True); inv = inv.reshape(-1, 3)
    p = dict(group=group, mat=mat, lo=lo.tolist(), size=size.tolist(), verts=len(rows), tris=len(inv), wide=len(rows) > 65535); p['pos'] = put(np.concatenate([rows[:, :3], np.zeros((len(rows), 1), int)], 1).astype('<u2')); p['nor'] = put(np.concatenate([rows[:, 3:6], np.minimum(127, rows[:, 8:9] * 4 + 3)], 1).astype('i1')); p['uv'] = put((rows[:, 6:8] / 8192).astype('<f4')); p['idx'] = put(inv.astype('<u4' if p['wide'] else '<u2')); parts.append(p); print('@', group, len(inv), 'triangles', len(rows), 'corners', lo.round(1), hi.round(1))
bpy.ops.wm.read_factory_settings(use_empty=True)
for k, (name, near, far) in enumerate((('namaqualand_cliff_01', 5200, 700), ('namaqualand_cliff_02', 9000, 1300))):
    with bpy.data.libraries.load(f'{SCANS}/models/{name}/{name}.blend') as (a, b): b.objects = [f'{name}_LOD2']
    o = b.objects[0]; t = lambda w: next(f for f in sorted(glob.glob(f'{SCANS}/models/{name}/textures/*')) if w in os.path.basename(f)); mats[f'crag{k}'] = dict(color=[1, 1, 1], metal=0, rough=.93, map=picture(t('_diff'), 2048, 80), bump=picture(t('_nor'), 2048, 84)); add(f'crag{k}', f'crag{k}', o, near); add(f'crag{k}~far', f'crag{k}', o, far)
spots = []
for b in images: spots.append([put(np.frombuffer(b, 'u1')), len(b)])
head = json.dumps(dict(images=spots, mats=mats, parts=parts)).encode(); head += b' ' * (-(len(head) + 4) % 4); raw = len(head).to_bytes(4, 'little') + head + b''.join(data); open(OUT, 'wb').write(gzip.compress(raw, 9)); print(OUT, os.path.getsize(OUT) // 1024, 'KB')
