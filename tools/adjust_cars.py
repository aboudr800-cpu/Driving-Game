"""Last touches to a finished car model, run after split_moving.py: adjust_cars.py <m4|svj|trackhawk|mclaren|gt2rs|nismo|rx7|gtd|huracan> <model.bin>
Makes the driver's window a part of its own so it can be opened, and on the Trackhawk puts two loose pieces of the
steering wheel and one of the wipers with the parts they belong to. On the Huracan, run after build_huracan.py, it only puts the wipers together. Needs numpy and scipy."""
import gzip, json, struct, sys, numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

car, path = sys.argv[1:]; raw = gzip.open(path).read(); n = struct.unpack('<I', raw[:4])[0]; head = json.loads(raw[4:4 + n]); data = bytearray(raw[4 + n:])
def put(a): at = len(data); data.extend(a.tobytes()); data.extend(b'\0' * (-len(data) % 4)); return at
def verts(p): return np.frombuffer(bytes(data[p['pos']:p['pos'] + p['verts'] * 8]), '<u2').reshape(-1, 4)
def place(p): return verts(p)[:, :3] / 65535 * np.array(p['size']) + p['lo']
def index(p): return np.frombuffer(bytes(data[p['idx']:p['idx'] + p['tris'] * (12 if p['wide'] else 6)]), '<u4' if p['wide'] else '<u2').reshape(-1, 3).astype(np.int64)
def behind_display():
    """The lip of the Trackhawk's old middle dial reaches a few mm through the display laid over it, at the top of the rev ring: goes behind it."""
    for p in head['parts']:
        if p['group'] != 'body' or p['mat'] != 'InteriorA_Material': continue
        v = place(p); face = -.5928 - .2906 * (v[:, 1] - 1.1051); k = (abs(v[:, 0] + .397) < .075) & (v[:, 1] > 1.1) & (v[:, 1] < 1.2085) & (v[:, 2] > face - .0025) & (v[:, 2] < face + .012); u = verts(p).copy()
        u[k, 2] = np.round((face[k] - .0025 - p['lo'][2]) / p['size'][2] * 65535); data[p['pos']:p['pos'] + p['verts'] * 8] = u.astype('<u2').tobytes(); print('dial lip', int(k.sum()))

def save(): h = json.dumps(head, separators=(',', ':')).encode(); h += b' ' * (-(len(h) + 4) % 4); open(path, 'wb').write(gzip.compress(struct.pack('<I', len(h)) + h + bytes(data), 9, mtime=0))
if 'window' in head and car == 'trackhawk': behind_display(); save(); sys.exit()  # a model finished before this was found
if 'window' in head and car != 'huracan': sys.exit('already adjusted')
def pieces(v, t):
    _, w = np.unique(np.round(v * 2000).astype(int), axis=0, return_inverse=True); q = w.ravel()[t]; k = q.max() + 1; e = np.concatenate([q[:, :2], q[:, 1:]])
    l = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (k, k)), False)[1][q[:, 0]]; return [np.where(l == i)[0] for i in np.unique(l)]
new = []
def move(group, mat, to, lo, hi, about=(0, 0, 0)):  # the loose pieces of one part that lie wholly inside a box
    got = []
    for p in head['parts']:
        if p['group'] != group or p['mat'] != mat: continue
        v, t = place(p), index(p); k = [q for q in pieces(v, t) if (v[t[q]].reshape(-1, 3) > lo).all() and (v[t[q]].reshape(-1, 3) < hi).all()]
        if not k: continue
        k = np.concatenate(k); used, inv = np.unique(t[k], return_inverse=True); got.append(v[used])
        q = dict(group=to, mat=p['mat'], lo=[float(a - b) for a, b in zip(p['lo'], about)], size=p['size'], verts=len(used), tris=len(k), wide=False); q['pos'] = put(verts(p)[used]); q['nor'] = put(np.frombuffer(bytes(data[p['nor']:p['nor'] + p['verts'] * 4]), 'i1').reshape(-1, 4)[used])
        if 'uv' in p: q['uv'] = put(np.frombuffer(bytes(data[p['uv']:p['uv'] + p['verts'] * 8]), '<f4').reshape(-1, 2)[used])
        q['idx'] = put(inv.reshape(-1, 3).astype('<u2')); new.append(q); rest = np.delete(t, k, 0); a = rest.astype('<u4' if p['wide'] else '<u2').tobytes(); data[p['idx']:p['idx'] + len(a)] = a; p['tris'] = len(rest); print(group, mat, '->', to, len(k), 'triangles')
    assert got, (group, mat, lo); return np.concatenate(got)

if car == 'huracan':
    # Its two arms lie side by side and both turn about their left ends. build_huracan.py finds only their long pieces and takes the right one's foot for the left one's.
    if any(p['group'] == 'wiper1' and p['lo'][0] < 0 for p in head['parts']): sys.exit('already adjusted')
    move('wiper0', 'Wiper', 'wiper1', (0, .76, -1.53), (.26, .81, -1.455)); move('body', 'hq_gloss_black', 'wiper0', (-.531, .74, -1.4895), (.387, .815, -1.41)); move('body', 'hq_gloss_black', 'wiper1', (-.136, .74, -1.54), (.77, .845, -1.23))
    for q in new: q['mat'] = 'Wiper'
    up = np.array([0, *head['screen']['up']]); out = np.array([0, up[2], -up[1]]); C = head['screen']['curve']; bulge = lambda x, s: np.stack([x * 0 + 1, x * x, s, s * s, x * x * s, x ** 4], -1) @ C; head['wipers'] = []
    for g, spindle, sweep in (('wiper0', (-.528, .770, -1.466), 1.5), ('wiper1', (-.131, .751, -1.517), 1.42)):
        P = max((v[t[q]].reshape(-1, 3) for p in head['parts'] if p['group'] == g and p['tris'] for v, t in [(place(p), index(p))] for q in pieces(v, t) if len(q) == 26), key=lambda P: np.ptp(P[:, 0]))  # the blade
        pv = np.array([spindle[0], np.dot(spindle, up)]); B = np.stack([P[:, 0], P @ up], 1); m = B.mean(0); d = np.linalg.svd(B - m, full_matrices=False)[2][0]; d *= np.sign(d[0]); far = (B - m) @ d; m = m + d * (far.min() + far.max()) / 2; r = np.hypot(*(B - pv).T); rise = P @ out - bulge(*B.T)
        head['wipers'].append(dict(pivot=[float(q) for q in pv], angle=float(np.arctan2(d[1], d[0])), miss=float(d[0] * (m - pv)[1] - d[1] * (m - pv)[0]), reach=[float(r.min()), float(r.max())], low=float(rise.min()), sweep=sweep)); print(g, head['wipers'][-1])
    head['parts'] = [p for p in head['parts'] if p['tris']] + new; save(); sys.exit()

glass = {'m4': ('glasswindshiled', (-.80, .9, -.45), (-.58, 1.3, .66)), 'svj': ('GLASS2', (-.86, .66, -.80), (-.59, 1.0, .20)), 'trackhawk': ('Window_Material', (-.84, 1.14, -.62), (-.67, 1.6, .29)), 'mclaren': ('ext_black_44', (-.78, .77, -.83), (-.5, 1.1, .23)), 'gt2rs': ('GlassMtl', (-.78, .85, -.42), (-.55, 1.23, .60)), 'nismo': ('Mesheswindows1Mtl', (.55, .85, -.5), (.8, 1.3, .47)), 'rx7': ('ext_glass_tint', (.5, .7, -.3), (.8, 1.1, .8)), 'gtd': ('glass', (-.82, .9, -.45), (-.6, 1.3, .8))}[car]
P = move('body', glass[0], 'window', *glass[1:]); lo, hi = P.min(0), P.max(0)
# The sill: a straight line just under the bottom edge. The glass slides along its own slope until its top is below that line.
z = np.linspace(lo[2], hi[2], 16); low = [(P[(P[:, 2] >= a) & (P[:, 2] <= b)][:, 1].min(), (a + b) / 2) for a, b in zip(z, z[1:]) if ((P[:, 2] >= a) & (P[:, 2] <= b)).any()]; mid = [q for q in low if q[0] < lo[1] + .5 * (hi[1] - lo[1])]
y, zz = np.array(mid).T; b, a = np.polyfit(zz, y, 1); a += min(0, (P[:, 1] - a - b * P[:, 2]).min()); top = float((P[:, 1] - a - b * P[:, 2]).max()); s = np.polyfit(P[:, 1], P[:, 0], 1)[0]
head['window'] = dict(sill=[float(a), float(b)], slide=[float(-top * s), -top - .004]); print(head['window'])
if car == 'trackhawk':
    at = np.array(head['steering']['at']); move('body', 'InteriorA_Material', 'steering', at + (-.16, -.17, .015), at + (.16, -.08, .09), at)
    move('wiper0', 'Coloured_Material', 'wiper1', (0, 1.17, -1.18), (.03, 1.21, -1.14))
    behind_display()
if car == 'gt2rs': at = np.array(head['steering']['at']); move('body', 'wire_141007058', 'steering', at - .06, at + .06, at)  # the crest in the middle of the wheel
if car == 'mclaren':  # the housing behind the gauges reaches through their screen
    for p in head['parts']:
        if p['group'] != 'body' or p['mat'] != 'ext_black': continue
        v, t = place(p), index(p); u = verts(p).copy()
        for q in pieces(v, t):
            k = np.unique(t[q]); c = v[k]
            if len(q) == 1064 and c[:, 2].min() < -1.1 and c[:, 2].max() > -.83 and c[:, 0].max() < -.15: u[k, 2] = np.minimum(u[k, 2], round((-.85 - p['lo'][2]) / p['size'][2] * 65535)); print('gauge housing', len(k))
        data[p['pos']:p['pos'] + p['verts'] * 8] = u.astype('<u2').tobytes()
head['parts'] = [p for p in head['parts'] if p['tris']] + new; save()
