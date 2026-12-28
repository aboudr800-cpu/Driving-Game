"""Reads one of the game's cars (src/models/*.bin, the format is described in src/realCar.js) as plain arrays, and answers questions about its skin. Car(id) brings together the model, its sheet
(cars/<id>.json, written by measure.py) and its painted panels made fair (skin.py), which take up to a minute and are therefore kept in the work folder."""
import gzip, hashlib, json, os, re, struct, tempfile
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '../../..')); CARS = 'gt2rs gtd m4 mclaren nascar nismo rx7 svj trackhawk'.split()
WORK = os.environ.get('KITLAB_WORK') or os.path.join(tempfile.gettempdir(), 'kitlab'); os.makedirs(WORK, exist_ok=True) # everything that can be made again: fair panels, trial pictures
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def load(car):
    b = gzip.open(f'{ROOT}/src/models/{car}.bin').read(); n = struct.unpack('<I', b[:4])[0]; h = json.loads(b[4:4 + n]); o = 4 + n; parts = []
    for p in h['parts']:
        raw = np.frombuffer(b, np.uint16, p['verts'] * 4, o + p['pos']).reshape(-1, 4)[:, :3]; pos = np.array(p['lo']) + raw / 65535 * np.array(p['size'])
        nor = np.frombuffer(b, np.int8, p['verts'] * 4, o + p['nor']).reshape(-1, 4)[:, :3] / 127.
        idx = np.frombuffer(b, np.uint32 if p.get('wide') else np.uint16, p['tris'] * 3, o + p['idx']).reshape(-1, 3).astype(np.int64)
        parts.append(dict(group=p['group'], mat=p['mat'], pos=pos, nor=nor, idx=idx))
    return h, parts


def handling(car):
    """What src/cars.js says about the car and the models do not know: wheelbase, lock, name."""
    t = open(f'{ROOT}/src/cars.js').read(); t = t[t.index(f"id: '{car}'"):]; f = lambda k: float(re.search(k + r':\s*([\d.]+)', t).group(1)); return dict(name=re.search(r"name: '([^']+)'", t).group(1), wheelbase=f('wheelbase'), lock=f('steerLock'))


def islands(pos, idx, grain=2.5e-4):
    """Which connected piece every triangle belongs to, with vertices that lie on the same spot taken as one."""
    from scipy.sparse import coo_matrix; from scipy.sparse.csgraph import connected_components
    _, w = np.unique(np.round(pos / grain).astype(np.int64), axis=0, return_inverse=True); w = w.ravel(); t = w[idx]; n = w.max() + 1
    e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]]]); _, lab = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (n, n)), False); return lab[t[:, 0]]


def pieces(p, mirror=False):
    """The connected pieces of a part: (triangles, low corner, high corner) of each. mirror: those on the left are reported as if they lay on the right."""
    lab = np.unique(islands(p['pos'], p['idx']), return_inverse=True)[1]; o = np.argsort(lab, kind='stable'); at = np.r_[0, np.flatnonzero(np.diff(lab[o])) + 1]; c = p['pos'][p['idx'][o]]; lo, hi = np.minimum.reduceat(c.min(1), at), np.maximum.reduceat(c.max(1), at)
    if mirror: k = hi[:, 0] < 0; lo[k, 0], hi[k, 0] = -hi[k, 0], -lo[k, 0]
    return np.split(o, at[1:]), lo, hi


class Skin:
    """Surfaces to shoot rays at. P, N, I: points, directions, triangles; M: a number for every triangle, handed back with each hit."""
    def __init__(self, P, N, I, M=None):
        from embreex import rtcore_scene; from embreex.mesh_construction import TriangleMesh; self.P, self.N, self.I, self.M = P, N, I, np.zeros(len(I), int) if M is None else M; self.s = rtcore_scene.EmbreeScene(); TriangleMesh(self.s, P[I].astype(np.float32))
    def rays(self, o, d, far=9.):
        """First hits of many rays: places (nan where there is none), smooth directions that look against the ray, and the numbers (-1)."""
        o, d = np.broadcast_arrays(np.asarray(o, float).reshape(-1, 3), np.asarray(d, float).reshape(-1, 3)); h = self.s.run(o.astype(np.float32), d.astype(np.float32), np.broadcast_to(np.float32(far), len(o)).astype(np.float32), output=True); t = h['primID']; ok = t >= 0; P, m, M = np.full((len(o), 3), np.nan), np.full((len(o), 3), np.nan), np.full(len(o), -1)
        if ok.any():
            i = self.I[t[ok]]; a, b, c = self.P[i[:, 0]], self.P[i[:, 1]], self.P[i[:, 2]]; g = np.cross(b - a, c - a); e, q = d[ok], o[ok]; dn = (g * e).sum(1); r = ((a - q) * g).sum(1) / np.where(abs(dn) < 1e-15, 1e-15, dn); p = q + e * r[:, None]; P[ok] = p; M[ok] = self.M[t[ok]]
            if self.N is not None: u, v = (h[k][ok].astype(float)[:, None] for k in 'uv'); n = unit(self.N[i[:, 0]] * (1 - u - v) + self.N[i[:, 1]] * u + self.N[i[:, 2]] * v); m[ok] = np.where((n * e).sum(1)[:, None] > 0, -n, n)
        return P, m, M
    def ray(self, o, d, far=9.):
        p, n, m = self.rays([o], [d], far); return None if np.isnan(p[0, 0]) else (p[0], n[0], m[0])
    def near(self, Q, far=.05):
        """How far points lie from these surfaces (far + 1 where it is more than `far`)."""
        if not hasattr(self, 'tree'): import bpy; from mathutils.bvhtree import BVHTree; self.tree = BVHTree.FromPolygons(self.P.tolist(), self.I.tolist())
        return np.array([far + 1 if (h := self.tree.find_nearest(q, far))[0] is None else h[3] for q in np.asarray(Q).tolist()])
    def side(self, z, y, far=.5):
        """How far out the right side lies at places along the car and heights, not looking further in than `far`; nan where there is nothing."""
        z, y = np.ravel(z).astype(float), np.ravel(y).astype(float); z, y = np.broadcast_arrays(z, y); return self.rays(np.stack([0 * z + 1.6, y, z], 1), [[-1., 0, 0]], 1.6 - far)[0][:, 0]


def fuse(meshes):
    """Many (points, directions, triangles) as one, and which each triangle came from."""
    o = np.cumsum([0] + [len(m[0]) for m in meshes]); return np.concatenate([m[0] for m in meshes]), np.concatenate([m[1] for m in meshes]), np.concatenate([m[2] + a for m, a in zip(meshes, o)]), np.concatenate([np.full(len(m[2]), i) for i, m in enumerate(meshes)])


class Car:
    def __init__(self, id):
        self.id = id; self.head, self.parts = load(id); self.mats = self.head['mats']; self.sheet = json.load(open(f'{HERE}/cars/{id}.json')); self.PI = self.sheet['paint']['part']
    def role(self, p): return self.mats[p['mat']].get('role')
    def fair(self):
        """The painted panels made fair: points, directions, triangles, piece (largest first). Kept until skin.py, the model or the sheet's wishes for it change."""
        import skin; f = self.sheet['paint'].get('fair', {}); key = hashlib.sha1(open(f'{HERE}/skin.py', 'rb').read() + json.dumps(f, sort_keys=True).encode() + str(os.path.getsize(f'{ROOT}/src/models/{self.id}.bin')).encode()).hexdigest()[:10]; at = f'{WORK}/fair-{self.id}-{key}.npz'
        if not os.path.exists(at): p = self.parts[self.PI]; r = skin.panels(p['pos'], p['nor'], p['idx'], islands(p['pos'], p['idx']), **f); np.savez(at, P=r[0], N=r[1], I=r[2], L=r[3])
        z = np.load(at); return z['P'], z['N'], z['I'], z['L']
