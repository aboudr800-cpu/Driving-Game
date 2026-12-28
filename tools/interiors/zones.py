"""Which part of a cabin is which: zones.py [car ...]
Reads src/models/<car>.bin and picks.json, writes src/interiors/<car>.bin for src/interior.js.
A cabin's meshes are cut into patches: triangles that hang together without a sharp crease between them, as the
upholsterer's panels do. picks.json names one spot on a patch for each patch that matters (its twin on the other side of
the car is found by itself) and the zone it belongs to; the narrow strips between two named patches join the one they
touch most. A pick marked 'one' has no twin; 'off' is a sheet of lettering made for a black seat, lying on it: it goes when the seat gets another cover. Whole materials and corners of a texture can be given a zone too (MATS, UVS below). Needs numpy, scipy and pillow."""
import gzip, io, json, os, struct, sys, numpy as np
from PIL import Image
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..', '..'); OUT = os.path.join(ROOT, 'src', 'interiors')
ZONES = ['keep', 'main', 'insert', 'dash', 'wheel', 'carpet', 'roof', 'trim', 'belts', 'stitch']  # the order is the number in the files; src/interior.js has the same list
Z = {k: i for i, k in enumerate(ZONES)}
SKIP = ('wheel', 'caliper', 'kit', 'wing')

# Materials that are one zone all over.
MATS = {
    'm4': {'Carbon1_Material1': 'keep'},
    'svj': {'SVJLOGO_34': 'main', 'PAINTLEATHER': 'insert', 'Custom_Trim1.001': 'stitch', 'CSR2_InteriorA.003': 'stitch', 'SVJLOGO_56': 'carpet', 'SVJLOGO_68:steering': 'wheel', 'SVJLOGO_15:steering': 'wheel', 'SVJLOGO_69:steering': 'wheel', 'SVJLOGO_14': 'main', 'SVJLOGO_13': 'dash', 'SVJLOGO_24': 'insert'},
    'trackhawk': {'InteriorTillingColourZoneA_Material': 'insert', 'InteriorTillingA_Material:steering': 'wheel', 'Carbon1_Material1:steering': 'keep', 'Grille4A_Material': 'trim'},
    'mclaren': {'ext_black_7': 'belts'},
    'gt2rs': {'Carbon2:steering': 'keep', 'color2': 'insert', 'color2_o': 'stitch', 'Alcantara': 'wheel', 'Carbon2': 'trim', 'Coloured': 'keep'},
    'nismo': {'Suede': 'insert', 'Carpet': 'carpet', 'Liner': 'roof', 'SeatShell': 'keep', 'Dash': 'dash', 'Hide': 'main', 'Hide:steering': 'wheel', 'Panel': 'main'},
    'rx7': {'int_carpet_pattern': 'carpet', 'int_vs_seat_leather': 'insert', 'int_belt': 'belts', 'int_carpet_rim': 'stitch', 'plastics:steering': 'wheel', 'carbonblack:steering': 'wheel'},
    'nascar': {'Material_4084_0': 'main', 'Material_4084': 'insert', 'Carbon_Fiber': 'dash', 'black_trim:steering': 'wheel', 'black_trim_0': 'belts', 'Inside_frame_baked': 'roof', 'inside_frame_details': 'keep'},
    'gtd': {'Material.022': 'main', 'Material.011': 'insert', 'Material.011:steering': 'wheel', 'Material.022:steering': 'wheel', 'Material.009': 'carpet', 'CarbonIn': 'trim', 'CarbonIn:steering': 'keep'},
}
# Where one patch runs from one zone into another without a crease: material, zone it has, zone it gets, and where (x sideways, y up, z back, n which way it faces). 'whole': patches are never cut, their middle decides.
PLATE = [(-.432, .41), (-.53, .495), (-.525, .555), (-.592, .56), (-.615, .485), (-.497, .385), (-.44, .395)]
def inside(a, b, shape): hit = np.zeros(len(a), bool); [np.logical_xor(hit, ((v > b) != (q > b)) & (a < (p - u) * (b - v) / (q - v + 1e-12) + u), out=hit) for (u, v), (p, q) in zip(shape, shape[1:] + shape[:1])]; return hit
CUTS = {
    'gt2rs': [('color2', 'insert', 'roof', lambda x, y, z, n: (y > .8) & ((x > .4) | (y > 1.1)), 'whole'), ('color2', 'insert', 'keep', lambda x, y, z, n: (x < .1) & (z < -.18)), ('interior', 'main', 'dash', lambda x, y, z, n: (x > .6) & (y > .8) & (z < .5))],
    'nismo': [('Panel', 'main', 'dash', lambda x, y, z, n: (x < .3) & (z < .3))],
    'mclaren': [('ext_black', 'roof', 'keep', lambda x, y, z, n: y < .62), ('ext_black', 'dash', 'roof', lambda x, y, z, n: (y > SEAMS['mclaren'][3]) & (z > -.75))], 'trackhawk': [('InteriorA_Material', 'roof', 'keep', lambda x, y, z, n: y < SEAMS['trackhawk'][3])],
    'nascar': [('Inside_frame_baked', 'roof', 'carpet', lambda x, y, z, n: (y < .4) & (np.abs(n[:, 1]) > .8)), ('black_trim_0', 'belts', 'keep', lambda x, y, z, n: (z < -.1) & (y > .86) | (z > .9))],
    'svj': [('SVJLOGO_13', 'dash', 'roof', lambda x, y, z, n: (y > .757) & ((x > .625) | (y > .85)) | (x > .68) & (y > .6) & (z < -.3) & (n[:, 1] < .62) & ~((x > .74) & (z < -1) & (n[:, 1] > .3))), ('SVJLOGO_13', 'dash', 'roof', lambda x, y, z, n: (x > .5) & (y > .6) & (z > 0), 'whole'), ('SVJLOGO_13', 'roof', 'carpet', lambda x, y, z, n: (y < .5) & (z < .15) & (x > .5)), ('SVJLOGO_13', 'dash', 'carpet', lambda x, y, z, n: (x > .5) & (y < .5)), ('SVJLOGO_13', 'carpet', 'keep', lambda x, y, z, n: (x > .7) & (y > .4) & (z < -.1)),
            ('SVJLOGO_15', 'main', 'keep', lambda x, y, z, n: (x > .6) & inside(z, y, PLATE))],  # the switch plate in the doors
    'gtd': [('Material.011', 'insert', 'dash', lambda x, y, z, n: (z < -.3) & (y < 1)), ('Material.011', 'insert', 'roof', lambda x, y, z, n: (y > .97) | (x > .6) | (z > .62)), ('Material.011', 'roof', 'keep', lambda x, y, z, n: y < SEAMS['gtd'][3])],
}
# Where such a line crosses open cloth, as on the 765LT's doors, the seam is drawn by the shader along a level line instead of along the edges of triangles: material, zone below, zone above, how high.
SEAMS = {'gtd': ('Material.011', 'keep', 'roof', .62, lambda x, y, z: np.abs(x) > .4), 'mclaren': ('ext_black', 'dash', 'roof', .845, lambda x, y, z: (z > -.75) & (x**2 > .2)), 'trackhawk': ('InteriorA_Material', 'keep', 'roof', .92, lambda x, y, z: z > -9)}
# Ribbons narrower than this (metres) are piping, whatever their material says.
PIPING = {'nismo': [('Suede', .013)]}
# Materials whose picture is a fabric of its own, repeated all over: it makes way for the one the player picks, instead of showing through.
CLOTHS = {'m4': ['Carbon1_Material1'], 'svj': ['SVJLOGO_13', 'SVJLOGO_15', 'SVJLOGO_34', 'SVJLOGO_56', 'SVJLOGO_68', 'SVJLOGO_69', 'Custom_Trim1.001', 'CSR2_InteriorA.003'], 'trackhawk': ['InteriorTillingA_Material', 'Grille4A_Material'], 'mclaren': ['ext_black_7'], 'gt2rs': ['Carbon2'],
          'rx7': ['int_vs_seat_leather', 'int_carpet_pattern', 'plastics', 'carbonblack', 'int_belt'], 'nascar': ['Material_4084_0', 'Material_4084'], 'gtd': ['Material.022', 'Material.011', 'Material.009', 'CarbonIn', 'Material.039']}
# Boxes of a texture that are one zone wherever they are used: material, (u0, v0, u1, v1), zone. 'thread' marks rows of drawn stitches: what is bright in them is thread, the rest is the panel's own.
ALL = (0, 0, 1, 1)
UVS = {
    'm4': [('InteriorA_Material1', (0, .835, 1, .878), 'thread'), ('InteriorA_Material1', (0, .925, 1, 1), 'stitch')],
    'trackhawk': [('InteriorA_Material', (0, .82, 1, 1), 'thread')], 'gt2rs': [('interior', (0, 0, 1, .1), 'thread')],
    'gtd': [('Material.038', ALL, 'thread'), ('Material.024', ALL, 'thread')], 'mclaren': [('ext_black_13', ALL, 'thread')], 'rx7': [('int_shroud_stitch', ALL, 'thread')],
}

class Part: pass
def load(car):
    raw = gzip.open(os.path.join(ROOT, 'src', 'models', car + '.bin')).read(); n = struct.unpack('<I', raw[:4])[0]; h = json.loads(raw[4:4 + n]); d = raw[4 + n:]; parts = []
    for i, p in enumerate(h['parts']):
        if p['group'].startswith(SKIP): continue
        q = Part(); q.i, q.mat, q.group, q.m = i, p['mat'], p['group'], h['mats'][p['mat']]
        q.v = np.frombuffer(d, '<u2', p['verts'] * 4, p['pos']).reshape(-1, 4)[:, :3] / 65535 * np.array(p['size']) + p['lo']; q.v = q.v + (np.array(h['steering']['at']) if q.group == 'steering' else 0)
        q.t = np.frombuffer(d, '<u4' if p.get('wide') else '<u2', p['tris'] * 3, p['idx']).reshape(-1, 3).astype(np.int64); q.uv = np.frombuffer(d, '<f4', p['verts'] * 2, p['uv']).reshape(-1, 2) if 'uv' in p else None; q.n = np.frombuffer(d, 'i1', p['verts'] * 4, p['nor']).reshape(-1, 4); q.shade = q.n[:, 3]; q.n = q.n[:, :3] / 127
        parts.append(q)
    return h, parts, [Image.open(io.BytesIO(d[a:a + k])) for a, k in h['images']]

def weld(v): return np.unique(np.round(v * 4000).astype(np.int64), axis=0, return_inverse=True)[1].ravel()
def area(v, t): return np.linalg.norm(np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]), axis=1) / 2
def flat(v, t): n = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]); return n / (np.linalg.norm(n, axis=1)[:, None] + 1e-15)
def edges(v, t):  # pairs of triangles that share an edge, and how long it is
    q = weld(v)[t]; c = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]); e = np.sort(np.concatenate([q[:, [0, 1]], q[:, [1, 2]], q[:, [2, 0]]]), 1); f = np.tile(np.arange(len(t)), 3); k = e[:, 0] * (q.max() + 1) + e[:, 1]; o = np.argsort(k, kind='stable'); k, f, c = k[o], f[o], c[o]
    s = np.where(k[1:] == k[:-1])[0]; a, b, l = f[s], f[s + 1], np.linalg.norm(v[c[s, 0]] - v[c[s, 1]], axis=1); m = a != b; return a[m], b[m], l[m]
def groups(n, a, b): return connected_components(coo_matrix((np.ones(len(a)), (a, b)), (n, n)), False)[1]
def patches(p, deg=30):
    p.a, p.b, p.l = edges(p.v, p.t); p.f = flat(p.v, p.t); p.area = area(p.v, p.t); thin = p.area < 1e-9; m = (np.abs(np.einsum('ij,ij->i', p.f[p.a], p.f[p.b])) > np.cos(np.radians(deg))) | thin[p.a] | thin[p.b]
    p.patch = groups(len(p.t), p.a[m], p.b[m]); p.size = np.bincount(p.patch, p.area)

LUMP = np.array([[a, b, 1 - a - b] for a in (.08, .3, .55, .8) for b in (.08, .3, .55, .8) if a + b < .95])
def texels(p, pics):  # the picture's colour (sRGB, 0..1) at a dozen places in every triangle
    if p.uv is None or 'map' not in p.m: return np.ones((len(p.t), len(LUMP), 3))
    im = np.asarray(pics[p.m['map']].convert('RGB')) / 255; H, W = im.shape[:2]; q = np.einsum('kj,ijc->ikc', LUMP, p.uv[p.t]) * p.m['repeat']; return im[np.floor(q[..., 1] % 1 * H).astype(int) % H, np.floor(q[..., 0] % 1 * W).astype(int) % W]

def zoned(car, h, parts, picks, say=print):
    """Gives every part .zone (a number per triangle) and .thread (whether drawn stitches run over it)."""
    trees = {}
    for p in parts:
        patches(p); own = MATS.get(car, {}); own = 'keep' if p.m.get('role') in ('screen', 'cluster', 'mirror', 'paint', 'glass') else own.get(f'{p.mat}:{p.group}', own.get(p.mat)); p.zone = np.full(len(p.t), Z[own or 'keep']); p.set = np.full(len(p.t), own is not None); p.thread = np.zeros(len(p.t), bool); p.off = np.zeros(len(p.t), bool); trees[p.i] = cKDTree(p.v[p.t].mean(1))
    def find(mat, at, group):  # the triangle nearest to a spot
        best = (9, None, None)
        for p in parts:
            if p.mat != mat or p.group != group: continue
            c = p.v[p.t]; d, k = trees[p.i].query(at, 24); k = np.atleast_1d(k)[np.isfinite(np.atleast_1d(d))]; 
            big = np.where(p.area > .002)[0]; k = np.unique(np.concatenate([k, big])); r = distance(np.array(at), c[k]); j = r.argmin()
            if r[j] < best[0]: best = (r[j], p, k[j])
        return best
    for p in parts: n = len(p.size); c = p.v[p.t].mean(1) * p.area[:, None]; p.mid = np.stack([np.bincount(p.patch, c[:, k], n) for k in range(3)], 1) / np.maximum(p.size, 1e-12)[:, None]; p.ext = extent(p)
    for zone, mat, group, at, how in picks:
        d, p, k = find(mat, at, group)
        if p is None or d > .004: say(f'{car}: nothing at {mat} {at}'); continue
        i = p.patch[k]; m = p.patch == i; p.zone[m] = Z[zone] if p.m.get('role') not in ('screen', 'cluster', 'mirror', 'paint', 'glass') else 0; p.set[m] = True; p.off[m] = how == 'off'; at = p.mid[i] * [-1, 1, 1]; size = p.size[i]
        if how in ('one', 'off') or abs(at[0]) < .02: continue
        best = min(((.3 * np.linalg.norm(q.mid[j] - at) + np.linalg.norm(q.ext[j] - p.ext[i]) + .5 * abs(np.log(q.size[j] / size)) * size ** .5, q.i, j, q) for q in parts if q.mat == mat and q.group == group for j in np.where((q.size > size * .6) & (q.size < size * 1.7) & (np.linalg.norm(q.mid - at, axis=1) < .14))[0]), default=None)  # above all it has the same shape: one seat may stand further back than the other
        if best is None: say(f'{car}: no twin for the {zone} at {[round(float(x), 2) for x in at]} ({size:.3f} m2)'); continue
        _, _, j, q = best; m = q.patch == j; q.zone[m] = Z[zone]; q.set[m] = True
    for mat, (u0, v0, u1, v1), zone in UVS.get(car, []):
        for p in parts:
            if p.mat != mat: continue
            q = p.uv[p.t].mean(1) % 1; m = (q[:, 0] >= u0) & (q[:, 0] <= u1) & (q[:, 1] >= v0) & (q[:, 1] <= v1)
            if zone == 'thread': p.thread |= m
            else: p.zone[m] = Z[zone]; p.set[m] = True
    for mat, wide in PIPING.get(car, []):
        for p in parts:
            if p.mat == mat: n = len(p.size); full = np.array([np.linalg.norm(np.ptp(p.v[p.t[p.patch == i]].reshape(-1, 3), 0)) for i in range(n)]); m = (p.size / np.maximum(full, 1e-6) < wide)[p.patch] & ~p.off; p.zone[m] = Z['stitch']
    for mat, old, new, where, *whole in CUTS.get(car, []):
        for p in parts:
            if p.mat == mat: c = p.mid[p.patch] if whole else p.v[p.t].mean(1); p.zone[(p.zone == Z[old]) & where(np.abs(c[:, 0]), c[:, 1], c[:, 2], p.f)] = Z[new]
    for p in parts:  # the strips between
        for _ in range(6):
            free = ~p.set & (p.size[p.patch] < .012); a, b = np.concatenate([p.a, p.b]), np.concatenate([p.b, p.a]); l = np.tile(p.l, 2); m = free[a] & (p.patch[a] != p.patch[b]); 
            if not m.any(): break
            n = p.patch.max() + 1; whole = np.bincount(p.patch[a[m]], l[m], n); votes = np.zeros((n, len(ZONES))); s = m & p.set[b]; np.add.at(votes, (p.patch[a[s]], p.zone[b[s]]), l[s]); best = votes.argmax(1); won = votes[np.arange(n), best] > .34 * np.maximum(whole, 1e-9); won &= whole > 0; won[p.patch[p.set]] = False
            t = won[p.patch] & free
            if not t.any(): break
            p.zone[t] = best[p.patch[t]]; p.set[t] = True
        for _ in range(3):  # and what is left of them round a seat's cushions
            free = ~p.set & (p.size[p.patch] < .005); a, b = np.concatenate([p.a, p.b]), np.concatenate([p.b, p.a]); m = free[a] & p.set[b] & np.isin(p.zone[b], [Z['main'], Z['insert'], Z['stitch']]); n = p.patch.max() + 1; votes = np.zeros((n, len(ZONES))); np.add.at(votes, (p.patch[a[m]], p.zone[b[m]]), np.tile(p.l, 2)[m]); votes[:, Z['stitch']] *= .01
            near = (np.abs(p.mid[:, 0]) > .1) & (np.abs(p.mid[:, 0]) < .62) & (p.mid[:, 2] > -.15); won = (votes.max(1) > 0) & near; won[p.patch[p.set]] = False; t = won[p.patch] & free; p.zone[t] = votes.argmax(1)[p.patch[t]]; p.set[t] = True
    threads(parts)

def extent(p): n = len(p.size); k, c = np.repeat(p.patch, 3), p.v[p.t].reshape(-1, 3); a = np.full((n, 3), 9.); b = -a; np.minimum.at(a, k, c); np.maximum.at(b, k, c); return b - a

def distance(q, T):  # from a point to triangles
    a, b, c = T[:, 0], T[:, 1], T[:, 2]; ab, ac = b - a, c - a; n = np.cross(ab, ac); A = np.einsum('ij,ij->i', n, n) + 1e-24; w = q - a; v = np.einsum('ij,ij->i', np.cross(w, ac), n) / A; u = np.einsum('ij,ij->i', np.cross(ab, w), n) / A; inn = (v >= 0) & (u >= 0) & (u + v <= 1); out = np.abs(np.einsum('ij,ij->i', w, n)) / np.sqrt(A)
    def seg(p, d): t = np.clip(np.einsum('ij,ij->i', q - p, d) / (np.einsum('ij,ij->i', d, d) + 1e-24), 0, 1); return np.linalg.norm(q - p - d * t[:, None], axis=1)
    return np.where(inn, out, np.minimum(np.minimum(seg(a, ab), seg(a, ac)), seg(b, c - b)))

def threads(parts):  # a strip that carries nothing but thread lies on some panel: it takes that panel's zone, so that the ground between the stitches is the panel's colour
    c, z = [np.concatenate(a) for a in zip(*[(p.v[p.t[m]].reshape(-1, 3), np.repeat(p.zone[m], 3)) for p in parts for m in [(p.zone > 0) & ~p.thread & (p.zone < Z['belts'])] if m.any()])]; tree = cKDTree(c)
    for p in parts:
        for i in np.unique(p.patch[p.thread & ~p.set]): m = (p.patch == i) & p.thread & ~p.set; d, k = tree.query(p.v[p.t[m]].reshape(-1, 3)); ok = d < .03; p.zone[m] = np.bincount(z[k[ok]]).argmax() if ok.any() else 0

def lifted(parts):  # such a sheet shaded the seat under it when the shadows were baked. Where it goes, that dark patch goes too: middle, radius, and how light the seat is just around it
    out = []
    for p in parts:
        for i in np.unique(p.patch[p.off]):
            c = p.v[p.t[p.patch == i]].reshape(-1, 3); at = c.mean(0); size = np.linalg.norm(c - at, axis=1).max(); best = (9, None)
            for q in parts:
                k = np.unique(q.t[(q.zone == Z['main']) & ~q.off]); d = np.linalg.norm(q.v[k] - at, axis=1)
                if len(k) and (d < size * 1.5).any() and d.min() < best[0]: best = (d.min(), q.shade[k[(d > size * 1.2) & (d < size * 2.2)]])
            if best[1] is not None and len(best[1]): out.append([*(round(float(x), 3) for x in at), round(float(size), 3), int(np.percentile(best[1], 75))])
    return out

def unlike(car, parts, say):  # a list of the panels whose twin on the other side is something else: nearly always a pick that is missing
    for p in parts:
        if not (p.zone > 0).any(): continue
        n = len(p.size); full = np.zeros((n, len(ZONES))); np.add.at(full, (p.patch, p.zone), p.area + 1e-12); full /= full.sum(1)[:, None]; done = set()
        for i in np.where(p.size > .005)[0]:
            at = p.mid[i] * [-1, 1, 1]; off = np.linalg.norm(p.mid - at, axis=1); d = .25 * off + np.linalg.norm(p.ext - p.ext[i], axis=1) + .5 * abs(np.log(np.maximum(p.size, 1e-9) / p.size[i])) * p.size[i] ** .5; d[off > .13] = 9; j = int(d.argmin()); done.add(i)
            if abs(at[0]) > .02 and d[j] < .06 and j not in done and np.abs(full[i] - full[j]).sum() > .5: say(f'{car}: {p.mat} at {p.mid[i].round(2).tolist()} is {ZONES[full[i].argmax()]}, its twin {ZONES[full[j].argmax()]}')

LUMA = np.array([.2126, .7152, .0722])
def tones(p, pics):  # how light the plain ground of every patch is (sRGB, 0 to 255): what the new colour is laid over; and which patches show nothing but that ground: no icon, no metal
    c = texels(p, pics); top = c.max(2); c = c @ LUMA; out = np.zeros(len(p.t)); plain = np.ones(len(p.t), bool); _, one = np.unique(p.patch * len(ZONES) + p.zone, return_inverse=True); o = np.argsort(one, kind='stable'); ends = np.searchsorted(one[o], np.arange(one.max() + 2))
    for i in np.unique(one[p.zone > 0]):
        k = o[ends[i]:ends[i + 1]]; v, w = c[k].ravel(), np.repeat(p.area[k] + 1e-12, c.shape[1]); j = np.argsort(v); out[k] = v[j][np.searchsorted(np.cumsum(w[j]), w.sum() * (.5 if not p.m['baked'] else .9))]; plain[k] = (top[k].ravel() > .3 + out[k[0]]).mean() < .004
    return np.clip(np.round(out * 255), 1, 255), plain

def build(car, say=print):
    h, parts, pics = load(car); picks = json.load(open(os.path.join(HERE, 'picks.json'))).get(car, []); zoned(car, h, parts, picks, say); unlike(car, parts, say); blob = b''; head = {'v': 1, 'zones': ZONES, 'parts': [], **({'seam': [Z[SEAMS[car][1]], Z[SEAMS[car][2]], SEAMS[car][3]]} if car in SEAMS else {}), 'lift': lifted(parts)}; seen = np.zeros(len(ZONES))
    for p in parts:
        if not (p.zone > 0).any() and not p.thread.any(): continue
        p.m['baked'] = p.mat == 'Inside_frame_baked'; cloth = p.mat in CLOTHS.get(car, []); a = (p.zone | p.thread * 16 | (cloth and 32) | (p.m['baked'] and 64)).astype(np.uint8); a[p.zone == 0] &= 16 + 15; t, plain = tones(p, pics); t = t.astype(np.uint8); mid = np.abs(p.mid[p.patch]); y = p.v[p.t][:, :, 1]; seam = SEAMS.get(car); across = np.zeros(len(p.t), bool) if not seam or p.mat != seam[0] else (y.min(1) < seam[3]) & (y.max(1) > seam[3]) & seam[4](*p.v[p.t].mean(1).T) & np.isin(p.zone, [Z[seam[1]], Z[seam[2]]]) & np.isin(p.patch, p.patch[p.zone == Z[seam[2]]]) & np.isin(p.patch, p.patch[p.zone == Z[seam[1]]]); more = (plain | (((mid[:, 0] > .6) | (mid[:, 0] < .13)) & (car != 'trackhawk') | (mid[:, 0] > .68)) * 2 | across * 4 | p.off * 8).astype(np.uint8); t[p.thread] = 33 # stitches are drawn on black
        head['parts'].append({'part': p.i, 'tris': len(p.t), 'at': len(blob)}); blob += a.tobytes() + t.tobytes() + more.tobytes(); seen += np.bincount(p.zone, p.area, len(ZONES)); seen[Z['stitch']] += p.area[p.thread].sum()
    j = json.dumps(head, separators=(',', ':')).encode(); j += b' ' * (-len(j) % 4); os.makedirs(OUT, exist_ok=True); f = os.path.join(OUT, car + '.bin')
    with open(f, 'wb') as o: o.write(gzip.compress(struct.pack('<I', len(j)) + j + blob, 9, mtime=0))
    say(f'{car}: {os.path.getsize(f)} bytes, ' + ', '.join(f'{k} {a:.2f}' for k, a in zip(ZONES, seen) if k != 'keep' and a > 0) + ' m2')

if __name__ == '__main__':
    for car in sys.argv[1:] or ['m4', 'svj', 'trackhawk', 'mclaren', 'gt2rs', 'nismo', 'rx7', 'nascar', 'gtd']: build(car)
