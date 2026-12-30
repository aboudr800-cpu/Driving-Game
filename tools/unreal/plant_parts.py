"""Gets scanned trees, saplings, ferns, rocks, fallen trunks and stumps from Poly Haven (CC0), every needle a real shape, and makes them ready for Unreal: standing on 0, the old trees bare for their lower third.
    python tools/unreal/plant_parts.py unreal/Import/Plants unreal/Import/PlantParts [kind ...]        (about 2 GB is downloaded once; with "canyon" and unreal/Import/CanyonParts, after canyon_plants.py: the desert's bigger bushes; needs numpy and pillow. .rmesh is described in car_parts.py)"""
import json, os, re, struct, sys, urllib.request, numpy as np
from PIL import Image
SRC, OUT = sys.argv[1:3]; only = sys.argv[3:]; dry = 'canyon' in only; only = [k for k in only if k != 'canyon']; TYPES = {5121: 'u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}; SIZES = dict(SCALAR=1, VEC2=2, VEC3=3, VEC4=4)
# kind in RideForest: (model, which of its shapes, how much of its height is bare)
WANT = dict(Old=[('pine_tree_01', 'a', .38), ('pine_tree_01', 'b', .36), ('pine_tree_01', 'c', .40)], Tree=[('fir_tree_01', 'a', 0), ('fir_tree_01', 'b', 0), ('fir_tree_01', 'c', 0), ('fir_sapling_medium', 'a', 0), ('pine_sapling_medium', 'a', 0)], Young=[('fir_sapling_medium', 'b', 0), ('fir_sapling_medium', 'c', 0), ('pine_sapling_medium', 'b', 0), ('pine_sapling_medium', 'c', 0)], Fern=[('fern_02', 'a', 0), ('fern_02', 'b', 0), ('fern_02', 'c', 0), ('fern_02', 'd', 0)], Rock=[('rock_moss_set_01', f'rock0{k}', 0) for k in '1356'] + [('rock_moss_set_02', f'rock{k}', 0) for k in ('08', '13')] + [('boulder_01', '', 0)],
    Log=[('dead_tree_trunk', '', 0), ('dead_tree_trunk_02', '', 0)], Stump=[('tree_stump_01', '', 0), ('tree_stump_02', '', 0), ('root_cluster_01', '', 0)],
    Grass=[('grass_medium_01', k, 0) for k in ('large_a', 'large_b', 'large_c', 'mid_a', 'mid_c')] + [('grass_medium_02', k, 0) for k in 'bde'], Shrub=[('shrub_02', k, 0) for k in 'abcd'])
if dry: WANT = dict(Shrub=[('searsia_burchellii', 'small', 0), ('searsia_burchellii', 'medium', 0), ('didelta_spinosa', 'large', 0), ('didelta_spinosa', 'medium', 0)], Fern=[('didelta_spinosa', 'small', 0)])
TINT = dict(searsia_burchellii_leaves=(1.08, 1.0, .80), didelta_spinosa=(1.10, 1.0, .84)) if dry else {}  # greener places than ours
def get(url): return urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'asset-fetch/1.0'}), timeout=600)
def fetch(slug):
    d = f'{SRC}/{slug}'; os.makedirs(d, exist_ok=True); f = json.load(get('https://api.polyhaven.com/files/' + slug)) if not os.path.exists(d + '/done') else None
    if f:
        g = (f['gltf'].get('2k') or f['gltf']['1k'])['gltf']; todo = {os.path.basename(g['url']): g['url'], **{n: v['url'] for n, v in g['include'].items()}}
        for n, u in todo.items():
            p = os.path.join(d, n); os.makedirs(os.path.dirname(p), exist_ok=True)
            if os.path.exists(p): continue
            with get(u) as r, open(p + '.part', 'wb') as w:
                while b := r.read(1 << 22): w.write(b)
            os.replace(p + '.part', p)
        open(d + '/done', 'w').write(os.path.basename(g['url']))
    return d, json.load(open(os.path.join(d, open(d + '/done').read())))
def matrix(n):
    if 'matrix' in n: return np.array(n['matrix'], 'f8').reshape(4, 4).T
    x, y, z, w = n.get('rotation', (0, 0, 0, 1)); R = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]); m = np.eye(4); m[:3, :3] = R * np.array(n.get('scale', (1, 1, 1))); m[:3, 3] = n.get('translation', (0, 0, 0)); return m
turn = lambda v: np.stack([-v[:, 2], v[:, 0], v[:, 1]], 1); listed = []; mats = {}; rng = np.random.default_rng(4); bad = False; os.makedirs(OUT, exist_ok=True)
for kind, wants in WANT.items():
    if only and kind not in only: continue
    for slug, which, bare in wants:
        d, g = fetch(slug); bufs = [np.memmap(os.path.join(d, b['uri']), 'u1', 'r') for b in g['buffers']]; node = next(n for n in g['nodes'] if 'mesh' in n and (re.search(rf'_{which}(_LOD0)?$', n['name']) if which else n['name'] == slug))
        def read(i): a = g['accessors'][i]; v = g['bufferViews'][a['bufferView']]; t = np.dtype(TYPES[a['componentType']]); k = SIZES[a['type']]; assert v.get('byteStride', k * t.itemsize) == k * t.itemsize; o = v.get('byteOffset', 0) + a.get('byteOffset', 0); return np.frombuffer(bufs[v['buffer']][o:o + a['count'] * k * t.itemsize], t).reshape(-1, k)
        parts = []; M = matrix(node)
        for p in g['meshes'][node['mesh']]['primitives']:
            m = g['materials'][p['material']]; name = m['name']; at = p['attributes']; P = turn((read(at['POSITION']) @ M[:3, :3].T + M[:3, 3]).astype('f4')); N = turn((read(at['NORMAL']) @ np.linalg.inv(M[:3, :3])).astype('f4')); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); parts.append([name, P, N, read(at['TEXCOORD_0']) if 'TEXCOORD_0' in at else np.zeros((len(P), 2), 'f4'), read(p['indices']).reshape(-1, 3).astype('i4')])
            if name not in mats:
                pic = lambda ref: None if ref is None else os.path.join(d, g['images'][g['textures'][ref['index']]['source']]['uri']); b = m.get('pbrMetallicRoughness', {}); colour = Image.open(pic(b['baseColorTexture'])).convert('RGBA'); arm = b.get('metallicRoughnessTexture'); arm = Image.open(pic(arm)).convert('RGB') if arm else None; nor = m.get('normalTexture'); nor = Image.open(pic(nor)).convert('RGB') if nor else None
                n8 = np.asarray(nor.resize(colour.size)) if nor else np.full((*colour.size[::-1], 3), (128, 128, 255), 'u1'); r8 = np.asarray(arm.resize(colour.size)) if arm else np.full((*colour.size[::-1], 3), (255, 200, 0), 'u1'); colour = Image.fromarray((np.asarray(colour, 'f4') * (*TINT[name], 1)).clip(0, 255).astype('u1'), 'RGBA') if name in TINT else colour; colour.save(f'{OUT}/T_{name}_C.png', compress_level=3); Image.fromarray(np.dstack([n8[..., 0], 255 - n8[..., 1], r8[..., 1], r8[..., 0]]), 'RGBA').save(f'{OUT}/T_{name}_M.png', compress_level=3)  # slopes counted downwards, as Unreal does; roughness; shade
                alpha = np.asarray(colour)[..., 3]; mats[name] = dict(name=name, leaf=bool(re.search('twig|fern|leaf|leaves|needle|grass|shrub|didelta', name)), cut=bool((alpha < 128).mean() > .02))
        low, high = min(p[1][:, 2].min() for p in parts), max(p[1][:, 2].max() for p in parts); tall = high - low; solid = [p for p in parts if not mats[p[0]]['leaf']] or parts
        foot = np.concatenate([p[1][p[1][:, 2] < low + tall * (.03 if kind in ('Old', 'Tree', 'Young') else 1.)] for p in solid]); mid = (foot.min(0) + foot.max(0)) / 2 if kind in ('Fern', 'Rock', 'Log', 'Stump', 'Grass', 'Shrub') else np.median(foot, 0); off = np.array([mid[0], mid[1], low], 'f4'); before = after = 0
        for p in parts:
            p[1] = p[1] - off; T = p[4]; before += len(T)
            if bare and mats[p[0]]['leaf']: h = p[1][T, 2].mean(1) / tall; T = T[h > bare + .10 * (np.sin(np.arctan2(p[1][T[:, 0], 1], p[1][T[:, 0], 0]) * 3 + tall) * .5)]  # not all the way round at one height
            keep, back = np.unique(T, return_inverse=True); p[1:4] = [a[keep] for a in p[1:4]]; p[4] = back.reshape(-1, 3).astype('i4'); after += len(T)
        file = 'SM_' + 'canyon_' * dry + slug + (f'_{which}' if which else '') + (f'_{kind.lower()}' if bare else ''); V = np.concatenate([np.concatenate(p[1:4], 1) for p in parts]).astype('<f4'); base = np.cumsum([0] + [len(p[1]) for p in parts]); I = np.concatenate([p[4].ravel() + b for p, b in zip(parts, base)]).astype('<i4')
        with open(f'{OUT}/{file}.rmesh', 'wb') as f: f.write(b'RMSH' + struct.pack('<2i', len(V), len(parts))); [f.write(p[0].encode().ljust(64, b'\0') + struct.pack('<i', p[4].size)) for p in parts]; f.write(V.tobytes()); f.write(I.tobytes())
        J = I.reshape(-1, 3)[::97]; face = -np.cross(V[J[:, 1], :3] - V[J[:, 0], :3], V[J[:, 2], :3] - V[J[:, 0], :3]); wrong = float(((face * V[J[:, 0], 3:6]).sum(1) < 0).mean()); green = [p[1][p[4], 2].mean(1) / tall for p in parts if mats[p[0]]['leaf']]; first = float(np.percentile(np.concatenate(green), .5)) if green and kind in ('Old', 'Tree') else 0
        ok = wrong < .25 and abs(V[:, 2].min()) < 1e-3; bad |= not ok; listed.append(dict(kind=kind, file=file, slots=[p[0] for p in parts])); print(f'{kind} {file}: {tall:.1f} m, {after / 1e6:.2f} of {before / 1e6:.2f} million triangles, green from {100 * first:.0f}% of its height, {100 * wrong:.0f}% face against their normal{"" if ok else "  WRONG"}', flush=True)
if dry: old = json.load(open(f'{OUT}/parts.json')); listed = [m for m in old['models'] if m['file'] not in {x['file'] for x in listed}] + listed; mats = {**{m['name']: m for m in old['materials']}, **mats}
if only:  # the other kinds stay as they were
    old = json.load(open(f'{OUT}/parts.json')); listed = [m for m in old['models'] if m['kind'] not in only] + listed; mats = {**{m['name']: m for m in old['materials']}, **mats}
json.dump(dict(models=listed, materials=list(mats.values())), open(f'{OUT}/parts.json', 'w'), indent=1); sys.exit(1 if bad else 0)
