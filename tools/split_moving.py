"""Cuts the wipers and the mirror glass out of a finished car model so the game can move and light them on their own,
and measures the windscreen so the blades can follow its curve. Run after build_cars.py: split_moving.py <m4|svj|trackhawk|mclaren|gt2rs|nismo|rx7|nascar|gtd> <model.bin>
Needs numpy and scipy."""
import gzip, json, struct, sys, numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

car, path = sys.argv[1:]; raw = gzip.open(path).read(); n = struct.unpack('<I', raw[:4])[0]; head = json.loads(raw[4:4 + n]); data = bytearray(raw[4 + n:])
if 'wipers' in head: sys.exit('already split')
SPEC = {
    'm4': dict(metal=['Coloured_Material_004'], box=[(-.75, .86, -1.02), (.8, 1.02, -.70)], glass='glasswindshiled', second=lambda a, b: a[0] > -.2 and a[1] < .925 or a[0] > .15 and not .20 < a[0] < .24,
               skip=lambda a, b: abs(a[0] + b[0]) > 1.1 and b[2] < -.92, sweep=[1.5, 1.4], pivots=[(-.517, .896, -.925), (-.09, .903, -.965)]),
    'svj': dict(metal=['CSR2_Coloured', 'CSR2_Coloured_0', 'SVJLOGO_8'], box=[(-.7, .66, -1.63), (.8, .80, -1.24)], glass='GLASS2', second=lambda a, b: a[0] > .15 or a[0] > -.24 and a[1] < .70, skip=lambda a, b: False, sweep=[1.36, 1.5], pivots=None),
    'trackhawk': dict(metal=['Coloured_Material'], box=[(-.8, 1.02, -1.35), (.8, 1.3, -.7)], glass='Window_Material', second=lambda a, b: a[0] > .2 or a[0] > -.1 and a[1] < 1.18, skip=lambda a, b: False, sweep=[1.5, 1.4], pivots=[(-.622, 1.133, -1.072), (-.066, 1.152, -1.165)]),
    # One long blade. Its arm lies across the whole foot of the glass.
    'mclaren': dict(metal=['rain_wap'], box=[(-.6, .6, -1.6), (.6, .85, -1.2)], glass='ext_black_44', second=lambda a, b: False, skip=lambda a, b: False, sweep=[1.62, 1.62], pivots=[(-.395, .727, -1.405)] * 2),
    'gt2rs': dict(metal=['Coloured'], box=[(-.68, .80, -1.075), (.7, .95, -.66)], glass='GlassMtl', second=lambda a, b: a[0] > -.15 and not (.06 < a[0] < .11 and a[2] > -.96), skip=lambda a, b: b[1] < .832 or b[2] < -1.04 or a[0] > .665,  # the bonnet's hinges and the washer jets
                  sweep=[1.5, 1.42], pivots=[(-.613, .845, -.845), (-.112, .85, -1.04)]),
    # Right-hand drive: the arms turn about their right ends and sweep the other way.
    'nismo': dict(metal=['Meshesunderbody1Mtl'], box=[(-.7, .86, -1.0), (.62, .95, -.79)], glass='Mesheswindows1Mtl', second=lambda a, b: a[0] < -.1, skip=lambda a, b: False, sweep=[-1.5, -1.42], pivots=[(.562, .885, -.873), (.058, .892, -.983)]),
    'rx7': dict(metal=['WiperA', 'WiperB'], box=[(-.8, .6, -1.0), (.8, .9, -.4)], glass='ext_glass_tint', second=lambda a, b: False, skip=lambda a, b: False, sweep=[-1.5, -1.45], pivots=[(.535, .725, -.700), (.014, .725, -.812)]),
    # One blade, on the driver's side.
    'nascar': dict(metal=['WiperA'], box=[(-.6, .85, -1.1), (.3, 1.1, -.6)], glass='Glass', second=lambda a, b: False, skip=lambda a, b: False, sweep=[1.85, 1.85], pivots=[(-.5, .938, -.8425)] * 2),
    'gtd': dict(metal=['WiperA', 'WiperB'], box=[(-.7, .85, -1.0), (.8, 1.05, -.6)], glass='glass', second=lambda a, b: False, skip=lambda a, b: False, sweep=[1.5, 1.42], pivots=[(-.618, .915, -.818), (-.068, .92, -.922)]),
}[car]; way = np.sign(SPEC['sweep'][0])
# Mirror glass by place, left, middle, right: material, box, and which way it looks (0 when the file has it inside out).
SIDE = lambda m, lo, hi: [(m, lo, hi, 1), None, (m, (-hi[0], *lo[1:]), (-lo[0], *hi[1:]), 1)]
GLASS = {'m4': SIDE('Coloured_Material_004', (-1.1, .9, -.45), (-.8, 1.1, -.3)), 'trackhawk': SIDE('Coloured_Material', (-1.12, 1.1, -.62), (-.87, 1.4, -.45)), 'gt2rs': SIDE('Spiegels', (-1., .86, -.33), (-.82, 1., -.24)), 'mclaren': [None, ('ext_black_28', (-.2, .95, -.6), (.2, 1.1, -.4), 0), None]}.get(car)
if car == 'm4': GLASS[1] = ('Coloured_Material_004', (-.13, 1.15, -.295), (.13, 1.225, -.25), 0)
if car == 'gt2rs': GLASS[1] = ('Spiegels', (-.12, 1.1, -.29), (.11, 1.18, -.2), 1)
if car == 'trackhawk': GLASS[1] = ('InteriorA_Material', (-.2, 1.4, -.5), (.2, 1.56, -.3), 1)
def put(a): at = len(data); data.extend(a.tobytes()); data.extend(b'\0' * (-len(data) % 4)); return at
def verts(p): return np.frombuffer(bytes(data[p['pos']:p['pos'] + p['verts'] * 8]), '<u2').reshape(-1, 4)
def place(p): return verts(p)[:, :3] / 65535 * np.array(p['size']) + p['lo']
def index(p): return np.frombuffer(bytes(data[p['idx']:p['idx'] + p['tris'] * (12 if p['wide'] else 6)]), '<u4' if p['wide'] else '<u2').reshape(-1, 3).astype(np.int64)
def pieces(v, t):  # separate lumps of a mesh
    _, w = np.unique(np.round(v * 2000).astype(int), axis=0, return_inverse=True); q = w.ravel()[t]; k = q.max() + 1; e = np.concatenate([q[:, :2], q[:, 1:]])
    l = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (k, k)), False)[1][q[:, 0]]; return [np.where(l == i)[0] for i in np.unique(l)]
def facing(v, t): P = v[t]; c = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); a = np.linalg.norm(c, axis=1); return c / (a[:, None] + 1e-15), a / 2
new = []
def take(p, k, group, mat=None):  # moves triangles into a part of their own
    t = index(p); used, inv = np.unique(t[k], return_inverse=True); q = dict(group=group, mat=mat or p['mat'], lo=p['lo'], size=p['size'], verts=len(used), tris=len(k), wide=False)
    q['pos'] = put(verts(p)[used]); q['nor'] = put(np.frombuffer(bytes(data[p['nor']:p['nor'] + p['verts'] * 4]), 'i1').reshape(-1, 4)[used])
    if 'uv' in p: q['uv'] = put(np.frombuffer(bytes(data[p['uv']:p['uv'] + p['verts'] * 8]), '<f4').reshape(-1, 2)[used])
    q['idx'] = put(inv.reshape(-1, 3).astype('<u2')); new.append(q)
def drop(p, k): t = np.delete(index(p), k, 0); a = t.astype('<u4' if p['wide'] else '<u2').tobytes(); data[p['idx']:p['idx'] + len(a)] = a; p['tris'] = len(t)

body = [p for p in head['parts'] if p['group'] == 'body']
# The windscreen, as a gentle curve over x and the distance s up the slope.
for p in body:
    if p['mat'] != SPEC['glass']: continue
    v, t = place(p), index(p)
    for q in pieces(v, t):
        P = v[t[q]].reshape(-1, 3); a, b = P.min(0), P.max(0)
        if b[0] - a[0] > 1.2 and a[2] < -.7:
            T = np.array([0, b[1] - a[1], b[2] - a[2]]); T /= np.linalg.norm(T); N = np.array([0, T[2], -T[1]]); terms = lambda x, s: np.stack([x * 0 + 1, x * x, s, s * s, x * x * s, x ** 4], -1)
            C = np.linalg.lstsq(terms(P[:, 0], P @ T), P @ N, rcond=None)[0]; s = P @ T; head['screen'] = dict(up=[float(T[1]), float(T[2])], curve=[float(c) for c in C], s=[float(s.min()), float(s.max())])
# Wipers.
got = [[], []]
for p in body:
    if p['mat'] not in SPEC['metal']: continue
    v, t = place(p), index(p); sets = [[], []]
    for q in pieces(v, t):
        P = v[t[q]].reshape(-1, 3); a, b = P.min(0), P.max(0)
        if (a > SPEC['box'][0]).all() and (b < SPEC['box'][1]).all() and not SPEC['skip'](a, b): i = int(p['mat'] == 'WiperB' or SPEC['second'](a, b)); sets[i].append(q); got[i].append(P)
    for i in (0, 1):
        if sets[i]: take(p, np.concatenate(sets[i]), f'wiper{i}')
    k = np.concatenate([np.array([], int)] + sets[0] + sets[1])
    if len(k): drop(p, k)
head['wipers'] = []
for i in (0, 1):
    if not got[i]: head['wipers'].append({**head['wipers'][0], 'reach': [99., 99.]}); continue  # a car with a single wiper
    P = np.concatenate(got[i]); x, s = P[:, 0], P @ T; base = P[x < x.min() + .045]; pivot = np.array(SPEC['pivots'][i]) if SPEC['pivots'] else (base.min(0) + base.max(0)) / 2; pv = np.array([pivot[0], pivot @ T])
    blade = max((q for q in got[i]), key=lambda q: np.ptp(q[:, 0]) * ((way * q[:, 0]).max() > (way * x).max() - .06)); B = np.stack([blade[:, 0], blade @ T], 1); m = B.mean(0); d = np.linalg.svd(B - m, full_matrices=False)[2][0]; d *= np.sign(d[0]) * way
    along = (B - m) @ d; m = m + d * (along.min() + along.max()) / 2; miss = float(d[0] * (m - pv)[1] - d[1] * (m - pv)[0]); r = np.hypot(*(B - pv).T); rise = (P @ N - terms(x, s) @ C); low = float(rise[(way * x > (way * blade[:, 0]).min()) & (way * x > (way * x).min() + .15)].min())
    head['wipers'].append(dict(pivot=[float(q) for q in pv], angle=float(np.arctan2(d[1], d[0]) % (2 * np.pi) if way < 0 else np.arctan2(d[1], d[0])), miss=miss, reach=[float(r.min()), float(r.max())], low=low, sweep=SPEC['sweep'][i])); print('wiper', i, head['wipers'][-1])
# Mirror glass: left, middle, right.
for p in body:
    v, t = place(p), index(p)
    if p['mat'] == {'svj': 'Mirror', 'mclaren': 'mirror', 'nismo': 'Mirror', 'rx7': 'mirror', 'nascar': 'Mirror', 'gtd': 'Mirror'}.get(car):
        if car == 'nismo':
            x = v[t][..., 0].mean(1); [take(p, np.where(k)[0], f'mirror{i}', 'Mirror') for i, k in enumerate((x < -.5, np.abs(x) <= .5, x > .5))]
        else:
            for q in pieces(v, t): x = v[t[q]][..., 0].mean(); take(p, q, 'mirror' + ('0' if x < -.5 else '2' if x > .5 else '1'), 'Mirror')
        p['tris'] = 0
    if GLASS and any(g and g[0] == p['mat'] for g in GLASS):
        c = v[t].mean(1); u, a = facing(v, t); gone = []
        for i, g in enumerate(GLASS):
            if not g or g[0] != p['mat']: continue
            mat, lo, hi, way = g
            k = np.where(((c > lo) & (c < hi)).all(1) & ((u[:, 2] if way else np.abs(u[:, 2])) > .8))[0]; best = max((k[q] for q in pieces(v, t[k])), key=lambda q: a[q].sum() + (0 if way else c[q, 2].mean() * .1)); print('mirror', i, len(best), a[best].sum().round(4)); take(p, best, f'mirror{i}', 'Mirror'); gone.append(best)
        drop(p, np.concatenate(gone)); head['mats']['Mirror'] = dict(color=[.8, .8, .8], metal=1, rough=0)
if 'Mirror' not in head['mats']: head['mats']['Mirror'] = dict(color=[.8, .8, .8], metal=1, rough=0)
head['mats']['Mirror']['role'] = 'mirror'; head['parts'] = [p for p in head['parts'] if p['tris']] + new
h = json.dumps(head, separators=(',', ':')).encode(); h += b' ' * (-(len(h) + 4) % 4); open(path, 'wb').write(gzip.compress(struct.pack('<I', len(h)) + h + bytes(data), 9, mtime=0))
