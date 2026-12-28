"""Reads the car's own model (src/models/*.bin, the format is described in src/realCar.js) as plain arrays, and answers questions about its skin."""
import gzip, json, os, struct
import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../..'))


def load(car='mclaren'):
    b = gzip.open(f'{ROOT}/src/models/{car}.bin').read(); n = struct.unpack('<I', b[:4])[0]; h = json.loads(b[4:4 + n]); o = 4 + n; parts = []
    for p in h['parts']:
        raw = np.frombuffer(b, np.uint16, p['verts'] * 4, o + p['pos']).reshape(-1, 4)[:, :3]; pos = np.array(p['lo']) + raw / 65535 * np.array(p['size'])
        nor = np.frombuffer(b, np.int8, p['verts'] * 4, o + p['nor']).reshape(-1, 4)[:, :3] / 127.
        idx = np.frombuffer(b, np.uint32 if p.get('wide') else np.uint16, p['tris'] * 3, o + p['idx']).reshape(-1, 3).astype(np.int64)
        parts.append(dict(group=p['group'], mat=p['mat'], pos=pos, nor=nor, idx=idx))
    return h, parts


def islands(pos, idx, grain=2.5e-4):
    """Which connected piece every triangle belongs to, with vertices that lie on the same spot taken as one."""
    from scipy.sparse import coo_matrix; from scipy.sparse.csgraph import connected_components
    _, w = np.unique(np.round(pos / grain).astype(np.int64), axis=0, return_inverse=True); w = w.ravel(); t = w[idx]; n = w.max() + 1
    e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]]]); _, lab = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (n, n)), False); return lab[t[:, 0]]


def own_skin(parts, at='/tmp/claude-0/s/958587818758/scratchpad/w/updraft/build/skin.npz'):
    """The car's painted panels made fair (skin.py). That takes half a minute, so the result is kept: delete the file after changing skin.py."""
    import skin
    if not os.path.exists(at): p = [p for p in parts if p['mat'] == 'ext_black_39'][0]; r = skin.panels(p['pos'], p['nor'], p['idx'], islands(p['pos'], p['idx'])); np.savez(at, P=r[0], N=r[1], I=r[2], L=r[3])
    z = np.load(at); return z['P'], z['N'], z['I'], z['L']


def soup(parts, want):
    """All wanted parts as one mesh: positions, normals, triangles."""
    P, N, I, M, n = [], [], [], [], 0
    for k, p in enumerate(parts):
        t = want(p)
        if t is None or t is False: continue
        idx = p['idx'] if t is True else p['idx'][t]; P.append(p['pos']); N.append(p['nor']); I.append(idx + n); M.append(np.full(len(idx), k)); n += len(p['pos'])
    return np.concatenate(P), np.concatenate(N), np.concatenate(I), np.concatenate(M)


class Skin:
    """The body as something to shoot rays at."""
    def __init__(self, P, N, I, M):
        from mathutils.bvhtree import BVHTree; self.P, self.N, self.I, self.M = P, N, I, M; self.tree = BVHTree.FromPolygons(P.tolist(), I.tolist())
    def ray(self, o, d, far=9.):
        """First hit: (place, smooth normal, part) or None."""
        p, n, i, t = self.tree.ray_cast(o, d, far)
        if p is None: return None
        p = np.array(p); a, b, c = self.P[self.I[i]]; v0, v1, v2 = b - a, c - a, p - a; d00, d01, d11, d20, d21 = v0 @ v0, v0 @ v1, v1 @ v1, v2 @ v0, v2 @ v1; w = d00 * d11 - d01 * d01 or 1e-12; v = (d11 * d20 - d01 * d21) / w; u = (d00 * d21 - d01 * d20) / w
        m = (1 - v - u) * self.N[self.I[i, 0]] + v * self.N[self.I[i, 1]] + u * self.N[self.I[i, 2]]; m /= np.linalg.norm(m) or 1; m = m if m @ np.array(d) < 0 else -m; return p, m, self.M[i]
    def near(self, p, far=9.):
        q, n, i, t = self.tree.find_nearest(p, far); return None if q is None else (np.array(q), np.array(n), t)
