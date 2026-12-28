"""Cuts a car's doors free:  python tools/doors/build.py <car>   (python with numpy, scipy, trimesh)
Reads tools/doors/<car>.json (plain numbers, see README.md there), src/models/<car>.bin and the car's body kits, and writes src/doors/<car>.bin and the car's line in src/doors/list.json.
The car's own files stay as they are: what is written down is which of their triangles go with which door, the few that had to be cut through, and what had to be made new."""
import os, sys, json, gzip, struct, math, re, numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
HERE = os.path.dirname(os.path.abspath(__file__)); SRC = os.path.join(HERE, '../../src'); SIDES = ('L', 'R')

def unpack(path):
    b = gzip.decompress(open(path, 'rb').read()); n = struct.unpack('<I', b[:4])[0]; return b, json.loads(b[4:4 + n]), 4 + n
def model(car):
    b, h, o = unpack(f'{SRC}/models/{car}.bin'); out = []
    for i, p in enumerate(h['parts']):
        k = p['verts']; raw = np.frombuffer(b, '<u2', k * 4, o + p['pos']).reshape(-1, 4)[:, :3]; nor = np.frombuffer(b, 'i1', k * 4, o + p['nor']).reshape(-1, 4)
        out.append(dict(i=i, group=p['group'], mat=p['mat'], V=np.array(p['lo']) + raw / 65535 * np.array(p['size']), F=np.frombuffer(b, '<u4' if p['wide'] else '<u2', p['tris'] * 3, o + p['idx']).reshape(-1, 3).astype(int), N=nor[:, :3] / 127., S=np.clip(nor[:, 3] / 127., 0, 1), U=np.frombuffer(b, '<f4', k * 2, o + p['uv']).reshape(-1, 2) if 'uv' in p else None))
    return h, out, (b, o)
def kit(name):
    b, h, o = unpack(f'{SRC}/kits/{name}.bin'); out = []
    for i, p in enumerate(h['parts']):
        k = p['verts']; raw = np.frombuffer(b, '<u2', k * 4, o + p['pos']).reshape(-1, 4); e = np.frombuffer(b, '<i2', k * 2, o + p['nor']).reshape(-1, 2) / 32767.; z = 1 - np.abs(e).sum(1); s = np.where(e < 0, -1., 1.); xy = np.where((z < 0)[:, None], (1 - np.abs(e[:, ::-1])) * s, e); N = np.column_stack([xy, z]); N /= np.linalg.norm(N, axis=1, keepdims=True)
        U = np.array(p['uvLo']) + np.frombuffer(b, '<u2', k * 2, o + p['uv']).reshape(-1, 2) / 65535 * np.array(p['uvSize']) if 'uv' in p else None
        out.append(dict(i=i, group=p.get('set') or 'kit', mat=p['mat'], V=np.array(p['lo']) + raw[:, :3] / 65535 * np.array(p['size']), F=np.frombuffer(b, '<u4' if p['wide'] else '<u2', p['tris'] * 3, o + p['idx']).reshape(-1, 3).astype(int), N=N, S=raw[:, 3] / 65535., U=U))
    gone = {}
    for c in h['cut']:
        if not c.get('set'): t = np.unpackbits(np.frombuffer(b, 'u1', (c['tris'] + 7) // 8, o + c['at']), bitorder='little')[:c['tris']].astype(bool); gone[c['part']] = gone.get(c['part'], False) | t
    return h, out, gone
def kits_of(car): t = open(f'{SRC}/kits/list.js').read(); return [k + far for k, c in re.findall(r"id: '(\w+)', car: '(\w+)'", t) if c == car for far in ('', '-far')]

# The loose pieces of a part: which one each triangle is in, and how far each reaches.
def pieces(V, F, weld=5e3):
    _, w = np.unique(np.round(V * weld).astype(int), axis=0, return_inverse=True); w = w.ravel(); m = w.max() + 1; f = w[F]; e = np.concatenate([f[:, [0, 1]], f[:, [1, 2]]]); lab = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (m, m)), False)[1]
    L = lab[f[:, 0]]; Q = np.zeros((m, 3)); Q[w] = V; lo = np.full((lab.max() + 1, 3), 9.); hi = -lo; np.minimum.at(lo, lab, Q); np.maximum.at(hi, lab, Q); return L, lo, hi, np.bincount(L, minlength=lab.max() + 1)
FLIP = np.array([-1., 1, 1])
def box(b, side):  # a box is [[x, y, z], [x, y, z]], null for no limit, written for the left side; the right one is its mirror picture
    lo = np.array([-9 if v is None else v for v in b[0]], float); hi = np.array([9 if v is None else v for v in b[1]], float); return (lo, hi) if side == 'L' else (np.array([-hi[0], lo[1], lo[2]]), np.array([-lo[0], hi[1], hi[2]]))
def fits(r, p, name):  # whether a rule is about this part at all
    if ('kit' in r) != bool(name) and ('kit' in r or any(k in r for k in ('part', 'mat', 'group'))): return False
    if 'kit' in r and not re.fullmatch(r['kit'], name): return False
    return ('part' not in r or p['i'] in np.atleast_1d(r['part'])) and ('mat' not in r or re.fullmatch(r['mat'], p['mat']) is not None) and ('group' not in r or re.fullmatch(r['group'], p['group']) is not None)
def rules(d, side, key): return [r for r in d.get(key, []) if r.get('side', side) == side]

def split(p, take, cuts, side, had):
    """Cuts through triangles. Whatever lies in the box `in` (triangles with all corners in it) and on the near side of every plane [nx, ny, nz, d] (n.p < d) goes with the door."""
    V, F, N, S, U = p['V'], p['F'], p['N'], p['S'], p['U']; gone = np.zeros(len(F), bool); out = {'door': [], 'body': []}
    for r in cuts:
        lo, hi = box(r['in'], side); T = V[F]; near = (((T >= lo) & (T <= hi)).all(2).all(1)) & ~gone & ~had; planes = [(np.array(q[:3]) * (FLIP if side == 'R' else 1), q[3]) for q in r['planes']]
        if not planes: take[near] = r.get('door', True); continue
        D = np.stack([T @ n - d for n, d in planes], 2); eps = 1e-5; inside = (D <= eps).all(2).all(1); outside = (D >= -eps).all(1).any(1) & ~inside; take[near & inside] = True; take[near & outside & r.get('clear', True)] = False
        for t in np.where(near & ~inside & ~outside)[0]:
            poly = [np.eye(3)[k] for k in range(3)]; rest = []; X = T[t]
            for n, d in planes:
                a, b, m = [], [], len(poly); h = [float(w @ X @ n - d) for w in poly]
                for k in range(m):
                    u, v, hu, hv = poly[k], poly[(k + 1) % m], h[k], h[(k + 1) % m]; (a if hu <= 0 else b).append(u)
                    if (hu <= 0) != (hv <= 0): c = u + (v - u) * hu / (hu - hv); a.append(c); b.append(c)
                if len(b) > 2: rest.append(b)
                poly = a
                if len(poly) < 3: break
            gone[t] = True; take[t] = False
            if len(poly) > 2: out['door'].append((t, poly))
            out['body'] += [(t, q) for q in rest]
    made = []
    for to, list_ in out.items():
        W, idx, src, ids = [], [], [], {}
        for t, poly in list_:
            c = []
            for w in poly: f = F[t]; key = (tuple(np.round(w @ V[f], 6)), tuple(np.round(w @ N[f], 2))); c.append(ids.setdefault(key, len(W))); (W.append((f, w)) if c[-1] == len(W) else None)
            for k in range(1, len(c) - 1):
                if len({c[0], c[k], c[k + 1]}) == 3: idx.append((c[0], c[k], c[k + 1])); src.append(t)
        if idx: g = lambda A: np.array([w @ A[f] for f, w in W]); made.append(dict(part=p['i'], mat=p['mat'], to=side if to == 'door' else 'body', V=g(V), N=g(N), S=g(S), U=None if U is None else g(U), F=np.array(idx), src=np.array(src)))
    return gone, made

def choose(d, parts, name='', vote=None):
    """For every part: which triangles go with which door, which were cut through, and what became of those. `vote`: for a body kit, see like()."""
    out, cut = [], []
    for p in parts:
        sel = {}; gone = np.zeros(len(p['F']), bool); L = None
        for side in SIDES:
            if side not in d['sides']: continue
            rs = [r for r in rules(d, side, 'pieces') if fits(r, p, name)]; cs = [r for r in rules(d, side, 'cuts') if fits(r, p, name) and ('kit' in r) == bool(name)]
            if not rs and not cs and not vote: continue
            if L is None: L, lo, hi, cnt = pieces(p['V'], p['F'])
            t = np.zeros(len(cnt), int); sure = np.zeros(len(cnt), bool)
            if vote: was, sure = vote(p, L, len(cnt)); t[was == SIDES.index(side) + 1] = 1
            for r in rs:
                m = (cnt >= r.get('tris', [0, 0])[0]) & (cnt <= r.get('tris', [0, 1e9])[1])
                for key, test in (('in', lambda a, b: ((lo >= a) & (hi <= b)).all(1)), ('hit', lambda a, b: ((hi >= a) & (lo <= b)).all(1)), ('mid', lambda a, b: (((lo + hi) / 2 >= a) & ((lo + hi) / 2 <= b)).all(1))):
                    if key in r: m &= test(*box(r[key], side))
                if 'kit' not in r: m &= ~sure
                t[m] = 2 if r['door'] == 'strap' else r['door']
            take = t[L] == 1; sel['strap' + side] = t[L] == 2
            if cs: g, made = split(p, take, cs, side, gone); gone |= g; cut += [{**m, 'name': name} for m in made]
            sel[side] = take & ~gone
        if any(s.any() for s in sel.values()) or gone.any(): out.append((p['i'], len(p['F']), {k: v for k, v in sel.items() if v.any()}, gone))
    return out, cut

def close(T, d, by=.1):  # which triangles lie near a door
    near = np.zeros(len(T), bool)
    for s in d['sides']: lo, hi = box(d.get('frame', [[-1.2, .1, -1.2], [-.4, 1.8, 1.1]]), s); near |= ((T.max(1) >= lo - by) & (T.min(1) <= hi + by)).all(1)
    return near
def like(d, parts, sel):
    """The painted panels of a kit are the car's own, smoothed and without what nobody sees, so a hidden edge can have fallen to pieces. Each piece goes where the car's own panel goes that it lies on."""
    from scipy.spatial import cKDTree
    by = {i: s for i, _, s, _ in sel}; C, W = [], []
    for p in parts:
        if p['group'] != 'body': continue
        T = p['V'][p['F']]; w = np.zeros(len(T), int)
        for k, s in enumerate(SIDES): w[by.get(p['i'], {}).get(s, np.zeros(len(T), bool))] = k + 1
        if not w.any(): continue
        k = close(T, d); T, w = T[k], w[k]; a = np.linalg.norm(np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]), axis=1) / 2; k = np.maximum(1, np.ceil(a * 2e5)).astype(int); t = np.repeat(np.arange(len(T)), k); r = np.random.default_rng(2).random((len(t), 2)); f = r.sum(1) > 1; r[f] = 1 - r[f]; C.append(T[t, 0] + (T[t, 1] - T[t, 0]) * r[:, :1] + (T[t, 2] - T[t, 0]) * r[:, 1:]); W.append(w[t])
    tree = cKDTree(np.concatenate(C)); W = np.concatenate(W)
    def vote(p, L, n):
        T = p['V'][p['F']]; a = np.linalg.norm(np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]), axis=1); far, at = tree.query(T.mean(1), distance_upper_bound=.004); at = np.minimum(at, len(W) - 1); on = far < .004; all_ = np.bincount(L, a, n) + 1e-12; got = np.stack([np.bincount(L, a * (on & (W[at] == k)), n) for k in range(3)]); best = got.argmax(0); sure = got.sum(0) > .6 * all_
        for k in np.where(sure & (best > 0) & (got.max(0) < .75 * got.sum(0)))[0]: print('  look here: a piece of kit part', p['i'], p['mat'], 'is only', round(float(got[best[k], k] / got[:, k].sum()), 2), 'door', T[L == k].min((0, 1)).round(2), T[L == k].max((0, 1)).round(2))
        return best, sure
    return vote

OWN = {'gt2rs': 'gt2rs', 'mclaren': 'up', 'svj': 'up'}  # cars that need a step of their own first (welded door cards, faces with two sides): the same command builds them too
if __name__ == '__main__':
    if sys.argv[1] in OWN: import subprocess; sys.exit(subprocess.call([sys.executable, f'{HERE}/{OWN[sys.argv[1]]}.py', sys.argv[1]]))
    import write; write.car(sys.argv[1])
