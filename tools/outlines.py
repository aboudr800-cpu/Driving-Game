"""Measures how every vehicle looks from above and writes src/outlines.js, which the collisions use. outlines.py <src folder>
Each outline is the right half of the body without its mirrors, front to back, in metres. Needs numpy and scipy."""
import gzip, json, struct, sys, numpy as np
from scipy.spatial import ConvexHull
src = sys.argv[1]; FORGIVE = .035  # drawn a little inside the real skin, so a pass that looks clean is clean
def load(f): raw = gzip.open(f).read(); n = struct.unpack('<I', raw[:4])[0]; return json.loads(raw[4:4 + n]), raw[4 + n:]
def verts(d, p): return np.frombuffer(d[p['pos']:p['pos'] + p['verts'] * 8], '<u2').reshape(-1, 4)[:, :3] / 65535 * np.array(p['size']) + p['lo']
def used(d, p): i = np.frombuffer(d[p['idx']:p['idx'] + p['tris'] * (12 if p.get('wide') else 6)], '<u4' if p.get('wide') else '<u2'); return np.unique(i)
def outline(P):
    q = np.stack([np.abs(P[:, 0]), P[:, 2]], 1); q = np.concatenate([q, q * (-1, 1)]); h = q[ConvexHull(q).vertices]; h = h[h[:, 0] >= 0]; h = h[np.argsort(h[:, 1] + h[:, 0] * 1e-6)]
    while len(h) > 8:  # drop the corner that matters least
        c = [abs(np.linalg.det([h[i + 1] - h[i - 1], h[i] - h[i - 1]])) for i in range(1, len(h) - 1)]; h = np.delete(h, int(np.argmin(c)) + 1, 0)
    mid = (h[:, 1].min() + h[:, 1].max()) / 2; half = h[:, 1].max() - mid; h = np.stack([np.maximum(h[:, 0] - FORGIVE, 0), mid + (h[:, 1] - mid) * (1 - FORGIVE / half)], 1)
    return [[round(float(x), 3), round(float(z), 3)] for x, z in h]
out = {}
for car, top in (('m4', .8), ('svj', .62), ('huracan', .7), ('trackhawk', 1.0), ('mclaren', .62), ('gt2rs', .8), ('nismo', .5), ('rx7', .72), ('nascar', .85), ('gtd', .85), ('charger', .85), ('explorer', 1.1), ('viper', .72)):
    h, d = load(f'{src}/models/{car}.bin'); P = np.concatenate([verts(d, p)[used(d, p)] for p in h['parts'] if p['group'] == 'body' and p['tris']]); out[car] = outline(P[(P[:, 1] < top) & (P[:, 1] > .12)])
h, d = load(f'{src}/scenery/traffic.bin')
for m in [m for m in h['models'] if '~' not in m['name']]: P = verts(d, m)[used(d, m)]; out[m['name']] = outline(P[P[:, 1] < (3.9 if m['name'] == 'trailer' else 1.1 if m['height'] > 2 else 1 if m['height'] > 1.7 else .78)])
open(f'{src}/outlines.js', 'w').write('// The shape of every vehicle seen from above, made by tools/outlines.py: the right half without mirrors, front to back, as [x, z] in metres.\nexport const OUTLINES = ' + json.dumps(out, separators=(', ', ': ')).replace(']], ', ']],\n  ').replace('{', '{\n  ', 1).replace(']]}', ']],\n}') + ';\n')
