"""What had to be made new for a door: edges, panels that close a hole, hinges. Every shape is a few plain numbers in the car's file under "made", for the left side; the right one is its mirror picture.
loft: a sheet between lines of points (`rows`). cap: a lid with a rim over a closed line (`loop`), its floor `deep` metres further in. bar: a round rod along `points`. plate: a flat outline (`loop`) of a thickness with softened edges.
`to`: door or body; `mat`: a material of the car; `out`: roughly where its front looks; `shade`: how much of the sky it sees, 0 to 1."""
import numpy as np, build as B
norm = lambda v: v / (np.linalg.norm(v, axis=-1, keepdims=True) + 1e-12)
def along(P, n):  # n points at even steps along a line
    P = np.array(P, float); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; t = np.linspace(0, s[-1], n); return np.stack([np.interp(t, s, P[:, k]) for k in range(3)], 1)
def finish(V, F, out=None, crease=40):  # corners split where the surface turns by more than `crease` degrees, and the winding made to look `out`
    V, F = np.array(V, float), np.array(F, int); F = F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]; n = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); a = np.linalg.norm(n, axis=1); F, n = F[a > 1e-10], n[a > 1e-10]
    if out is not None and (n @ np.array(out, float)).sum() < 0: F, n = F[:, ::-1], -n
    u = norm(n); at = {}; [at.setdefault(v, []).append(t) for t, f in enumerate(F) for v in f]; c = np.cos(np.radians(crease)); P, N, G, had = [], [], [], {}
    for t, f in enumerate(F):
        g = []
        for v in f: m = norm(sum(n[k] for k in at[v] if u[k] @ u[t] > c)); key = (v, *np.round(m, 2)); had.setdefault(key, len(P)); (P.append(V[v]), N.append(m)) if had[key] == len(P) else None; g.append(had[key])
        G.append(g)
    return np.array(P), np.array(N), np.array(G)
def ears(Q):  # triangles for a flat outline
    left = list(range(len(Q))); out = []; cr = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]); area = sum(Q[i][0] * Q[(i + 1) % len(Q)][1] - Q[(i + 1) % len(Q)][0] * Q[i][1] for i in left); s = 1 if area > 0 else -1
    while len(left) > 3:
        best = None
        for k in range(len(left)):
            i, j, l = left[k - 1], left[k], left[(k + 1) % len(left)]; h = s * cr(Q[i], Q[j], Q[l])
            if h <= 1e-12 or any(s * cr(Q[i], Q[j], Q[q]) > -1e-12 and s * cr(Q[j], Q[l], Q[q]) > -1e-12 and s * cr(Q[l], Q[i], Q[q]) > -1e-12 for q in left if q not in (i, j, l)): continue
            q = h / (np.sum((np.array(Q[i]) - Q[l]) ** 2) + 1e-12)
            if best is None or q > best[0]: best = (q, k, (i, j, l))
        if best is None: break
        out.append(best[2]); left.pop(best[1])
    return out + [tuple(left)] if len(left) == 3 else out
def frame(P, out): c = P.mean(0); _, _, w = np.linalg.svd(P - c); n = w[2] * (1 if w[2] @ np.array(out, float) >= 0 else -1); return c, w[0], np.cross(n, w[0]), n
def inset(Q, d):  # an outline drawn in by d
    n = len(Q); s = 1 if sum(Q[i][0] * Q[(i + 1) % n][1] - Q[(i + 1) % n][0] * Q[i][1] for i in range(n)) > 0 else -1; o = []
    for i in range(n): a, b = norm(Q[i] - Q[i - 1]), norm(Q[(i + 1) % n] - Q[i]); m = np.array([-a[1] - b[1], a[0] + b[0]]) * s; m = norm(m); o.append(Q[i] + m * min(2 * d, d / max(.3, m @ (np.array([-a[1], a[0]]) * s))))
    return np.array(o)
def grid(rows): w = len(rows[0]); return np.concatenate(rows), [t for i in range(len(rows) - 1) for j in range(w - 1) for a in [i * w + j] for t in ((a, a + 1, a + w + 1), (a, a + w + 1, a + w))]
def shape(m):
    k = m['kind']; out = m.get('out')
    if k == 'loft': R = [along(r, m.get('n', 16)) for r in m['rows']]; V, F = grid(R); return finish(V, F, out, m.get('crease', 40))
    if k == 'cap':
        P = np.array(m['loop'], float); c, u, v, n = frame(P, out); Q = np.stack([(P - c) @ u, (P - c) @ v], 1); I = inset(Q, m.get('rim', .003)); back = lambda q, src: c + np.outer(q[:, 0], u) + np.outer(q[:, 1], v) + np.outer((src - c) @ n, n); w = len(P); d = np.array(m['deep'], float); J = inset(I, .0015)
        rings = [P, back(I, P), back(I, P) + d * .85, back(J, P) + d]; V = np.concatenate(rings); F = [t for r in range(3) for j in range(w) for a, b in [(r * w + j, r * w + (j + 1) % w)] for t in ((a, b, b + w), (a, b + w, a + w))]; F += [tuple(3 * w + i for i in t) for t in ears(J)]; return finish(V, F, out, m.get('crease', 50))
    if k == 'plate':
        P = np.array(m['loop'], float); c, u, v, n = frame(P, out); Q = np.stack([(P - c) @ u, (P - c) @ v], 1); s = m.get('soft', .001); I = inset(Q, s); w = len(P); at = lambda q, z: c + np.outer(q[:, 0], u) + np.outer(q[:, 1], v) + n * z; V = np.concatenate([at(Q, -m['thick']), at(Q, -s), at(I, 0)]); F = [t for r in range(2) for j in range(w) for a, b in [(r * w + j, r * w + (j + 1) % w)] for t in ((a, b, b + w), (a, b + w, a + w))]; F += [tuple(2 * w + i for i in t) for t in ears(I)]; return finish(V, F, out, 35)
    if k == 'bar':
        P = np.array(m['points'], float); S = m.get('sides', 14); t = norm(np.gradient(P, axis=0)); e = norm(np.cross(t[0], [0, 1, 0] if abs(t[0][1]) < .9 else [1, 0, 0])); rows = []
        for i, p in enumerate(P): e = norm(e - t[i] * (e @ t[i])); f = np.cross(t[i], e); a = np.linspace(0, 2 * np.pi, S + 1); rows.append(p + np.outer(np.cos(a), e) * m['r'] + np.outer(np.sin(a), f) * m['r'])
        V, F = grid(rows); w = S + 1
        for r, q in ((0, P[0]), (len(P) - 1, P[-1])): V = np.concatenate([V, [q]]); F += [(len(V) - 1, r * w + j, r * w + j + 1) for j in range(S)]
        V, N, G = finish(V, F, None, 40); mid = P[np.argmin(((V[:, None] - P) ** 2).sum(2), 1)]; bad = ((V - mid) * N).sum(1).mean() < 0; return (V, -N, G[:, ::-1]) if bad else (V, N, G)
    raise ValueError(k)
def make(d, parts, sel, cut):
    made = []
    for m in d.get('made', []):
        for side in d['sides']:
            if m.get('side', side) != side: continue
            V, N, F = shape(m)
            if side == 'R': V, N, F = V * B.FLIP, N * B.FLIP, F[:, ::-1]
            made.append(dict(mat=m['mat'], to=side if m['to'] == 'door' else 'body', V=V, N=N, S=np.full(len(V), m.get('shade', .6)), U=np.tile(np.array(m['uv'], float), (len(V), 1)) if 'uv' in m else None, F=F))
    return made
