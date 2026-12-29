"""Turns the canyon's own scans, which the browser game has already (kit.bin and crags.bin in src/scenery/canyon: desert bushes, dry grass, boulders and crags, all from Poly Haven), into models for Unreal. A scan's holes and bumps come along.
    python tools/unreal/canyon_plants.py src/scenery/canyon unreal/Import/CanyonParts"""
import gzip, io, json, os, struct, sys, numpy as np
from PIL import Image
SRC, OUT = sys.argv[1:3]; os.makedirs(OUT, exist_ok=True)
KINDS = dict(Shrub=('shrub0', 'shrub1', 'shrub2', 'shrub3', 'shrub4', 'shrub5'), Fern=('shrub4', 'shrub2'), Grass=('tuft0', 'tuft1', 'tuft2'), Rock=('stone0', 'stone1', 'stone2', 'crag0', 'crag1'), Log=('snag',))
# The dry colours of a desert: (share of red, green, blue) for what came from greener places
TINT = dict(shrub_02=(1.06, .98, .80), shrub_03=(1.12, 1.0, .82), wild_rooibos_bush=(1.05, .98, .84), searsia_lucida=(.98, .96, .82), grass_medium_01=(1.55, 1.18, .74), namaqualand_boulder_02=(1.05, .92, .80), namaqualand_boulder_03=(1.05, .92, .80), namaqualand_boulder_06=(1.05, .92, .80), crag0=(1.04, .94, .84), crag1=(1.04, .94, .84))
def unpack(path):
    raw = gzip.decompress(open(path, 'rb').read()); n = struct.unpack('<I', raw[:4])[0]; return json.loads(raw[4:4 + n]), raw[4 + n:]
listed, mats, bad = [], {}, False
def surface(d, blob, name):
    if name in mats: return
    m = d['mats'][name]; pic = lambda i: Image.open(io.BytesIO(blob[d['images'][i][0]:d['images'][i][0] + d['images'][i][1]])); c = pic(m['map']).convert('RGBA'); a = np.asarray(c, 'f4'); rgb = np.clip(a[..., :3] * np.array(TINT.get(name, (1, 1, 1)), 'f4'), 0, 255); alpha = a[..., 3]; leaf = 'boulder' not in name and not name.startswith(('crag', 'dead'))
    if leaf and (alpha < 128).any():  # colour under the holes is that of the leaves round them, or their rims go dark from afar
        k = (alpha > 128)[..., None]; rgb = np.where(k, rgb, (rgb * k).sum((0, 1)) / max(k.sum(), 1))
    Image.fromarray(np.dstack([rgb, alpha]).astype('u1'), 'RGBA').save(f'{OUT}/T_{name}_C.png', compress_level=3); size = c.size
    n = np.asarray(pic(m['bump']).convert('RGB').resize(size)) if 'bump' in m else np.full((*size[::-1], 3), (128, 128, 255), 'u1'); Image.fromarray(np.dstack([n[..., 0], n[..., 1], np.full(size[::-1], int(m['rough'] * 255), 'u1'), np.full(size[::-1], 255, 'u1')]), 'RGBA').save(f'{OUT}/T_{name}_M.png', compress_level=3)
    mats[name] = dict(name=name, leaf=leaf, cut=leaf and bool((alpha < 128).mean() > .02))
turn = lambda v: np.stack([-v[:, 2], v[:, 0], v[:, 1]], 1)
for file in ('kit', 'crags'):
    d, blob = unpack(f'{SRC}/{file}.bin')
    for kind, groups in KINDS.items():
        for g in groups:
            p = next((q for q in d['parts'] if q['group'] == g), None)
            if not p: continue
            n, at = p['verts'], lambda key, t, w: np.frombuffer(blob, t, n * w, p[key]).reshape(n, w); P = turn(at('pos', '<u2', 4)[:, :3] / 65535. * p['size'] + p['lo']); N = turn(at('nor', 'i1', 4)[:, :3] / 127.); U = at('uv', '<f4', 2); I = np.frombuffer(blob, '<u4' if p['wide'] else '<u2', p['tris'] * 3, p['idx']).reshape(-1, 3).astype('<i4'); surface(d, blob, p['mat'])
            N = N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); P -= [*((P.min(0) + P.max(0)) / 2)[:2], P[:, 2].min()]; F = -np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]])  # the turned axes and a mirror: how plant_parts.py does it
            wrong = float(((F * N[I[:, 0]]).sum(1) < 0).mean())
            if wrong > .5: I = I[:, [0, 2, 1]]; wrong = 1 - wrong
            name = f'SM_canyon_{g}' + ('_low' if kind == 'Fern' else ''); V = np.concatenate([P, N, U], 1).astype('<f4'); bad |= wrong > .25 and not mats[p['mat']]['leaf']
            with open(f'{OUT}/{name}.rmesh', 'wb') as f: f.write(b'RMSH' + struct.pack('<2i', n, 1) + p['mat'].encode().ljust(64, b'\0') + struct.pack('<i', I.size)); f.write(V.tobytes()); f.write(I.tobytes())
            listed.append(dict(kind=kind, file=name, slots=[p['mat']])); print(f"{kind} {name}: {np.ptp(P, 0).round(2)} m, {p['tris']} triangles, {100 * wrong:.0f}% face against their normal{' (leaves, drawn from both sides)' if mats[p['mat']]['leaf'] else ' WRONG' if wrong > .25 else ''}")
json.dump(dict(models=listed, materials=list(mats.values())), open(f'{OUT}/parts.json', 'w'), indent=1); sys.exit(1 if bad else 0)
