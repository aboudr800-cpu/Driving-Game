"""The GT2 RS's doors:  python tools/doors/gt2rs.py   (instead of build.py gt2rs)
Its door cards, the seals around the doors and the whole cabin are one welded piece, and so is the trim around the side windows. They hang together at only a few edges: `apart` in gt2rs.json lists the middles of those, and with them undone card, door seal, cabin and trims are pieces of their own, to be told apart by boxes as everywhere else."""
import json, numpy as np, build as B
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
d = json.load(open(f'{B.HERE}/gt2rs.json')); whole = B.pieces
def pieces(V, F, weld=5e3):
    L, lo, hi, cnt = whole(V, F, weld)
    for k, edges in [(k, a['edges']) for a in d['apart'] for k in np.where(cnt == a['tris'])[0]]:
        t = np.where(L == k)[0]; _, q = np.unique(np.round(V * weld).astype(int), axis=0, return_inverse=True); f = q.ravel()[F[t]]; n = len(t)
        P = V[F[t]]; E = np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), 1); at = np.concatenate([(P[:, a] + P[:, b]) / 2 for a, b in ((0, 1), (1, 2), (2, 0))]); own = np.tile(np.arange(n), 3); keep = np.ones(len(E), bool)
        for e in edges:
            for s in (1, -1): keep &= np.linalg.norm(at - np.array(e) * [s, 1, 1], axis=1) > .0008
        _, e = np.unique(E[keep], axis=0, return_inverse=True); m = connected_components(coo_matrix((np.ones(len(e)), (own[keep], n + e.ravel())), (n + e.max() + 1,) * 2), False)[1][:n]; _, m = np.unique(m, return_inverse=True); new = np.where(m == 0, k, len(cnt) + m - 1); L = L.copy(); L[t] = new; c = m.max() + 1
        l = np.stack([P[m == i].reshape(-1, 3).min(0) for i in range(c)]); h = np.stack([P[m == i].reshape(-1, 3).max(0) for i in range(c)]); lo, hi, cnt = np.vstack([lo, l[1:]]), np.vstack([hi, h[1:]]), np.r_[cnt, np.bincount(m)[1:]]; lo[k], hi[k], cnt[k] = l[0], h[0], (m == 0).sum()
    return L, lo, hi, cnt
B.pieces = pieces
if __name__ == '__main__':
    import write; write.car('gt2rs')
