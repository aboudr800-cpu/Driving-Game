"""For the two cars whose doors swing up:  python tools/doors/up.py <mclaren|svj>   (instead of build.py <car>)
Same rules, same files. One thing on top: their models show many faces of the frame and of the seals from the back once a door is open, faces that nobody could see with the doors shut and that the game does not draw.
"backs" in the car's json asks for them: from the eyes listed there, with the doors at the angles listed there, everything seen from behind gets a twin that looks the other way, in the same material, going with the same door or staying with the body."""
import sys, math, numpy as np, build as B, shapes
from collections import defaultdict
rot = lambda a, t: (lambda K: np.eye(3) + math.sin(t) * K + (1 - math.cos(t)) * K @ K)((lambda a: np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]]))(np.array(a, float) / np.linalg.norm(a)))
def pose(d, side, deg): m = d['move']; f = np.array([1. if side == 'L' else -1, 1, 1]); M = rot(m['axis'], math.radians(deg)); M = M * f[:, None] * f; H = np.array(m['hinge']) * f; return M, H - M @ H + np.array(m.get('slide', [0, 0, 0])) * f * deg / m['open']
def other(V, N, F):  # the same corners seen from behind: a hair further back, looking the other way (by the triangles, as some of the models' normals point inwards)
    g = np.zeros_like(V); n = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); [np.add.at(g, F[:, i], n) for i in range(3)]; g /= np.linalg.norm(g, axis=1, keepdims=True) + 1e-15; return V - g * .00015, -N * np.where((N * g).sum(1) < 0, -1., 1.)[:, None]
def layers(d, parts, sel, cut, made):  # every loose bit of the car with what it moves with
    by = {i: (s, g) for i, _, s, g in sel}
    for p in parts:
        if p['group'] not in ('body', 'window'): continue
        s, g = by.get(p['i'], ({}, np.zeros(len(p['F']), bool))); rest = ~g
        for to in B.SIDES:
            if to in s: yield p, p['F'][s[to] & rest], to; rest = rest & ~s[to]
        yield p, p['F'][rest], 'body'
    for m in cut + made: yield m, m['F'], m['to']
def backs(d, parts, sel, cut, made, given=None):
    import bpy; from mathutils import Vector; from mathutils.bvhtree import BVHTree
    q = d['backs']; L = [(p, F, to) for p, F, to in (given or layers(d, parts, sel, cut, made)) if len(F)]; glass = lambda p: p['mat'] in d.get('clear', []) or 'glass' in p['mat'].lower(); L = [l for l in L if not glass(l[0])]; seen = defaultdict(set); n = q.get('rays', 150)
    for deg in q['at']:
        VV, FF, own, o = [], [], [], 0
        for k, (p, F, to) in enumerate(L):
            V = p['V']
            if to in B.SIDES: M, c = pose(d, to, deg); V = V @ M.T + c
            VV.append(V); FF.append(F + o); own += [(k, t) for t in range(len(F))]; o += len(V)
        VV, FF = np.concatenate(VV), np.concatenate(FF); tree = BVHTree.FromPolygons(VV.tolist(), FF.tolist()); T = VV[FF]; N = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
        for side in d['sides']:
            lo, hi = B.box(d['frame'], side); f = np.array([1. if side == 'L' else -1, 1, 1]); M, c = pose(d, side, deg)
            for e in q['eyes']:
                e = np.array(e) * f; aims = []
                for with_door in (False, True):
                    g = np.stack(np.meshgrid([.25, .75], np.linspace(0, 1, n), np.linspace(0, 1, n), indexing='ij'), -1).reshape(-1, 3) * (hi - lo) + lo; aims.append(g @ M.T + c if with_door else g)
                D = np.concatenate(aims) - e; E = Vector(e.tolist())
                for v in D.tolist():
                    h = tree.ray_cast(E, v)
                    if h[2] is not None and N[h[2]] @ v > 0: k, t = own[h[2]]; seen[k].add(t)
    if given: return [(L[k], sorted(ts)) for k, ts in seen.items()]
    out = []
    for k, ts in seen.items():
        p, F, to = L[k]; F = F[sorted(ts)]; c = p['V'][F].mean(1); ok = np.zeros(len(F), bool)
        for side in d['sides']: lo, hi = B.box(d['frame'], side); ok |= ((c > lo) & (c < hi)).all(1)
        if not ok.any(): continue
        u, i = np.unique(F[ok], return_inverse=True); i = i.reshape(-1, 3); W, M_ = other(p['V'][u], p['N'][u], i); i = i[:, ::-1]; out.append(dict(mat=p['mat'], to=to, V=W, N=M_, S=p['S'][u], U=None if p['U'] is None else p['U'][u], F=i.reshape(-1, 3)))
    same = defaultdict(list); [same[m['mat'], m['to'], m['U'] is None].append(m) for m in out]; join = lambda ms, k: np.concatenate([m[k] for m in ms])
    return [dict(mat=a, to=b, V=join(ms, 'V'), N=join(ms, 'N'), S=join(ms, 'S'), U=None if n else join(ms, 'U'), F=np.concatenate([m['F'] + o for m, o in zip(ms, np.cumsum([0] + [len(m['V']) for m in ms]))])) for (a, b, n), ms in same.items()]
# A part whose loose pieces hang together at a few edges only ("apart": the middles of those edges, left side): with them undone they are pieces of their own again, as in gt2rs.py.
whole = B.pieces; apart = []
def pieces(V, F, weld=5e3):
    from scipy.sparse import coo_matrix; from scipy.sparse.csgraph import connected_components
    L, lo, hi, cnt = whole(V, F, weld)
    for k, edges in [(k, a['edges']) for a in apart for k in np.where(cnt == a['tris'])[0]]:
        t = np.where(L == k)[0]; _, q = np.unique(np.round(V * weld).astype(int), axis=0, return_inverse=True); f = q.ravel()[F[t]]; n = len(t); P = V[F[t]]
        E = np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), 1); at = np.concatenate([(P[:, a] + P[:, b]) / 2 for a, b in ((0, 1), (1, 2), (2, 0))]); own = np.tile(np.arange(n), 3); keep = E[:, 0] != E[:, 1]
        for e in edges:
            for s in (1, -1): keep &= np.linalg.norm(at - np.array(e) * [s, 1, 1], axis=1) > .0012
        _, e = np.unique(E[keep], axis=0, return_inverse=True); m = connected_components(coo_matrix((np.ones(len(e)), (own[keep], n + e.ravel())), (n + e.max() + 1,) * 2), False)[1][:n]; _, m = np.unique(m, return_inverse=True); c = m.max() + 1; new = np.where(m == 0, k, len(cnt) + m - 1); L = L.copy(); L[t] = new
        l, h = np.full((c, 3), 9.), np.full((c, 3), -9.); [np.minimum.at(l, m, P[:, i]) for i in range(3)]; [np.maximum.at(h, m, P[:, i]) for i in range(3)]; lo, hi, cnt = np.vstack([lo, l[1:]]), np.vstack([hi, h[1:]]), np.r_[cnt, np.bincount(m)[1:]]; lo[k], hi[k], cnt[k] = l[0], h[0], (m == 0).sum()
    return L, lo, hi, cnt
B.pieces = pieces
def ready(car): import json; apart[:] = json.load(open(f'{B.HERE}/{car}.json')).get('apart', [])
plain = shapes.make
def make(d, parts, sel, cut):
    d = {**d, 'made': [m for m in d.get('made', []) if not m['kind'].startswith('needs')]}  # that line is there to stop build.py, which would leave half a door behind
    made = plain({**d, 'made': [m for m in d.get('made', []) if m['to'] != 'strap']}, parts, sel, cut)
    for m in plain({**d, 'made': [{**m, 'to': 'door'} for m in d.get('made', []) if m['to'] == 'strap']}, parts, sel, cut): made.append({**m, 'to': 'strap' + m['to']})
    return made + (backs(d, parts, sel, cut, made) if 'backs' in d else [])
shapes.make = make
# The same for a body kit: its triangles that show their backs are taken out and put back with both sides, which the files can say already.
simple = B.choose; own = {}
def choose(d, parts, name='', *more, **named):
    out, cut = simple(d, parts, name, *more, **named)
    if not name: own.update(d=d, parts=parts, sel=out, cut=cut); return out, cut
    if 'backs' not in d or name.endswith('-far'): return out, cut
    gone = B.kit(name)[2]; L = []
    for p, F, to in layers(d, own['parts'], own['sel'], [], []):
        if p['i'] in gone: h = {f.tobytes() for f in p['F'][gone[p['i']]]}; F = F[[f.tobytes() not in h for f in F]] if len(F) else F
        L.append((p, F, to))
    by = {i: (s, g) for i, _, s, g in out}; ids = {}
    for p in parts:
        if p['group'] not in ('kit', 'wing'): continue
        s, g = by.get(p['i'], ({}, np.zeros(len(p['F']), bool))); rest = ~g
        for to in (*B.SIDES, 'body'):
            t = s.get(to, np.zeros(len(g), bool)) & rest if to != 'body' else rest; rest = rest & ~t; ids[len(L)] = np.where(t)[0]; L.append((p, p['F'][t], to))
    n0 = len(L); L += [(m, m['F'], m['to']) for m in cut]; at = [k for k in range(len(L)) if len(L[k][1])]; found = backs(d, None, None, None, None, L); two = 0
    where = {(id(L[k][0]), L[k][2]): k for k in at if k in ids or k >= n0}
    for (p, F, to), ts in found:
        k = where.get((id(p), to))
        if k is None: continue
        c = p['V'][F[ts]].mean(1); ok = np.zeros(len(ts), bool)
        for side in d['sides']: lo, hi = B.box(d['frame'], side); ok |= ((c > lo) & (c < hi)).all(1)
        ts = np.array(ts)[ok]
        if not len(ts): continue
        two += len(ts)
        if k >= n0: m = p; W, M_ = other(m['V'], m['N'], m['F']); m['V'], m['N'], m['S'] = np.vstack([m['V'], W]), np.vstack([m['N'], M_]), np.r_[m['S'], m['S']]; m['U'] = None if m['U'] is None else np.vstack([m['U'], m['U']]); m['F'], m['src'] = np.vstack([m['F'], m['F'][ts][:, ::-1] + len(m['V']) // 2]), np.r_[m['src'], m['src'][ts]]; continue
        f = p['F'][ids[k][ts]]; u, i = np.unique(f, return_inverse=True); i = i.reshape(-1, 3); g = lambda A: np.concatenate([A[u], A[u]])
        cut.append(dict(part=p['i'], mat=p['mat'], to=to, V=np.vstack([p['V'][u], other(p['V'][u], p['N'][u], i)[0]]), N=np.vstack([p['N'][u], other(p['V'][u], p['N'][u], i)[1]]), S=g(p['S']), U=None if p['U'] is None else g(p['U']), F=np.vstack([i, i[:, ::-1] + len(u)]), src=np.r_[ids[k][ts], ids[k][ts]], name=name))
        s, w = by.get(p['i'], ({}, np.zeros(len(p['F']), bool))); w = w.copy(); w[ids[k][ts]] = True; s = {q: v & ~w for q, v in s.items()}; by[p['i']] = (s, w)
    n = {p['i']: len(p['F']) for p in parts}; print(name, two, 'of its triangles made two-sided'); return [(i, n[i], s, g) for i, (s, g) in sorted(by.items())], cut
B.choose = choose
if __name__ == '__main__':
    ready(sys.argv[1]); import write; light = write.light; none = (np.zeros(0, int), np.zeros(0))
    class Lit(dict): get = lambda self, k, other=None: dict.get(self, k, none if isinstance(k, tuple) else other)  # a new piece that gets no light at all has no entry
    write.light = lambda *a: Lit(light(*a)); write.car(sys.argv[1])
