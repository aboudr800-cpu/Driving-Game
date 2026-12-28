# The brake calipers of the rim kit, cut from one block as a distance to a surface and packed into src/rims/caliper.bin.
#   python tools/rims/bake_caliper.py [out.bin]
# Rim space: z out of the car, the middle of the disc at z = 0, the block standing at twelve o'clock; the kit turns it to where it sits. Front: six pistons, rear: four, each a bigger bore at the trailing end.
# The last `mark[1]` faces are the mark on the front; `flipped` are the ones to show instead of them on the right side of a car.
# File: gzip of [u32 header length][JSON][blobs], like the rims. pos: Uint16 x4 (x, y, z, what it is made of: 0 painted block, 1 pad and its plate, 2 steel), nor: Int16 x2 octahedral, idx and far: Uint16.
import gzip, json, os, struct, sys
import numpy as np, pyfqmr
from skimage.measure import marching_cubes
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '../../src/rims/caliper.bin')
sm = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
def smin(a, b, k): h = np.clip(.5 + .5 * (b - a) / k, 0, 1); return b * (1 - h) + a * h - k * h * (1 - h)
smax = lambda a, b, k: -smin(-a, -b, k)
def cham(a, b, c, k=.0006): return smax(smax(a, b, k), (a + b + c) * .70710678, k)
def box(x, y, z, a, b, c, q): X, Y, Z = np.abs(x) - a + q, np.abs(y) - b + q, np.abs(z) - c + q; return np.sqrt(np.maximum(X, 0) ** 2 + np.maximum(Y, 0) ** 2 + np.maximum(Z, 0) ** 2) + np.minimum(np.maximum(X, np.maximum(Y, Z)), 0) - q
RM, T, R = .165, .034, .196  # middle of the pads, thickness and radius of the disc
ENDS = {  # half its angle, half its depth, outer radius, bores (place along the arc, radius), half the window
    'front': dict(a0=.640, half=.056, r1=.2145, bores=((-.058, .0180), (0., .0198), (.058, .0212)), win=.046),
    'rear': dict(a0=.455, half=.052, r1=.2125, bores=((-.033, .0178), (.034, .0198)), win=.029)}
def rnd(a, b, r): u, v = np.maximum(a + r, 0), np.maximum(b + r, 0); return np.minimum(np.maximum(a, b), -r) + np.sqrt(u * u + v * v)  # two faces meeting in a true rounding
def seat(e): return e['half'] - (.40 * e['a0'] - .070) * RM * .325 - .0050  # how high the sunk bolts sit
bolt_at = lambda e: e['a0'] - .088  # and where, along the arc
def block(e):
    A0, half, r1, win = e['a0'], e['half'], e['r1'], e['win']; six = len(e['bores']) > 2
    def f(P):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]; r = np.hypot(x, y); a = np.arctan2(x, y); aa = np.abs(a); az = np.abs(z); s = a * RM; t = aa / A0
        ends = (aa - A0) * r * .97 + .30 * np.maximum(r - .184, 0) + .24 * np.maximum(.158 - r, 0)
        low = .1400 - r
        for q, w in e['bores']: low = smin(low, np.hypot(s - q, r - .1590) - (w + .0050), .0085)          # the lower edge swells round every bore, so the pistons can be counted from outside
        top = r - r1 + .007 * sm(.50, 1., t)
        d = rnd(rnd(ends, low, .0060), top, .0050)
        front = az - half; up = front * .809 + (r - .1835) * .588; side = front * .951 + (aa - .60 * A0) * RM * .309; down = front * .866 + (.1555 - r) * .5   # flats, as a mill leaves them: the front, one falling away to the rim's barrel, one to each end, one to the pistons
        d = rnd(d, smax(smax(smax(front, up, .0070), side, .0080), down, .0070), .0030)   # as a casting has them: no edge of it sharp, and the flats run over into one another
        d = smax(d, -smax(r - (R + .0050), az - (T / 2 + .0030), .0015), .0010)                          # the slot the disc runs in
        d = smax(d, -box(s, r - .209, z, win, .030, .0270, .006), .0022)                                 # open over the pads
        for q in ((-.0165, .0165) if six else (0.,)): d = smin(d, box(s - q, r - .2035, z, .0050, .0046, half - .020, .0022), .0040)     # bridges
        for q in (-1, 1):  # the bolts that hold it to the hub carrier are sunk, each in a round boss of its own
            c = np.hypot((a - q * bolt_at(e)) * RM, r - .1680); d = smin(d, rnd(c - .0104, az - seat(e) - .0058, .0014), .0030); d = rnd(d, -rnd(c - .0071, seat(e) - az, .0008), .0008)
        return d
    return f
def mesh(f, lo, hi, st, tris):
    G = [np.arange(a, b + st, st) for a, b in zip(lo, hi)]; F = np.empty([len(g) for g in G], np.float32); x, y = np.meshgrid(G[0], G[1], indexing='ij')
    for k, q in enumerate(G[2]): F[:, :, k] = f(np.stack([x, y, np.full_like(x, q)], -1))
    v, i, _, _ = marching_cubes(F, 0); V = np.stack([np.interp(v[:, k], np.arange(len(G[k])), G[k]) for k in range(3)], 1); return V, i
def fewer(V, I, n, hard=5): m = pyfqmr.Simplify(); m.setMesh(V * 1000, I); m.simplify_mesh(target_count=n, aggressiveness=hard, verbose=0); V, I, _ = m.getMesh(); return V / 1000, I
def light(P, I, f, smooth=30):  # onto the true surface, then flats stay flat and edges crisp: each corner is lit from a little inside its own face, and the bigger faces have the bigger say
    def nor(q, e=.0003): n = np.stack([f(q + e * np.eye(3)[k]) - f(q - e * np.eye(3)[k]) for k in range(3)], 1); return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    for _ in range(2): e = f(P); k = np.abs(e) < .0006; P = P.copy(); P[k] -= e[k, None] * nor(P[k])
    c = I.ravel(); M = P[I].mean(1); n = nor((P[I] + .22 * (M[:, None] - P[I])).reshape(-1, 3)); fn = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); w0 = np.repeat(np.linalg.norm(fn, axis=1), 3) + 1e-12
    o = np.argsort(c, kind='stable'); co, no, w = c[o], n[o], w0[o]; start = np.r_[0, np.flatnonzero(np.diff(co)) + 1, len(co)]; cnt = np.diff(start); grp = np.repeat(np.arange(len(cnt)), cnt); acc = no * w[:, None]; lim = np.cos(np.radians(smooth))
    for k in range(1, cnt.max()): a = np.arange(len(co) - k); a = a[grp[a] == grp[a + k]]; b = a + k; near = np.einsum('ij,ij->i', no[a], no[b]) > lim; a, b = a[near], b[near]; np.add.at(acc, a, no[b] * w[b, None]); np.add.at(acc, b, no[a] * w[a, None])
    acc /= np.maximum(np.linalg.norm(acc, axis=1, keepdims=True), 1e-12); m = np.empty_like(acc); m[o] = acc; key = np.c_[c, np.round(m * 60).astype(int)]; _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True); return P[c[first]], inv.ravel().reshape(-1, 3), m[first]
def simple(f, lo, hi, st, tris): V, I = mesh(f, lo, hi, st, tris); V, I = fewer(V, I, tris); return light(V, I, f)
def build(name, e):
    f = block(e); A0, half, win = e['a0'], e['half'], e['win']; X = .2145 * np.sin(A0 + .03); lo, hi = (-X, .100, -half - .004), (X, .219, half + .004); V, I = mesh(f, lo, hi, .0010, 0); near = light(*fewer(V, I, 8600 if name == 'front' else 7000), f, 34)
    span = max(abs(q) + w for q, w in e['bores']) + .004
    def pads(P): x, y, z = P[..., 0], P[..., 1], P[..., 2]; r = np.hypot(x, y); s = np.arctan2(x, y) * RM; az = np.abs(z); return cham(cham(np.abs(s) - span, np.abs(r - .1655) - .0275, .004), np.abs(az - (T / 2 + .0088)) - .0084, .0012)
    pd = simple(pads, (-.13, .10, -.05), (.13, .21, .05), .0016, 420); parts = [(near, 0), (pd, 1)]
    def pin(q):  # the pins the pads hang on, and the nipples for bleeding
        c = np.array([RM * 0 + .2035 * np.sin(q / RM), .2035 * np.cos(q / RM)]); return lambda P: cham(np.hypot(P[..., 0] - c[0], P[..., 1] - c[1]) - .0026, np.abs(P[..., 2]) - (.0335), .0006)
    for q in ((-win * .74, win * .74) if name == 'front' else (-win * .62, win * .62)): g = pin(q); c = (.2035 * np.sin(q / RM), .2035 * np.cos(q / RM)); parts.append((simple(g, (c[0] - .005, c[1] - .005, -.037), (c[0] + .005, c[1] + .005, .037), .0009, 110), 2))
    for q in (-1, 1):  # socket bolts in the sunk holes
        w = q * bolt_at(e); c = (.168 * np.sin(w), .168 * np.cos(w)); top = seat(e) + .0042
        g = lambda P: smax(rnd(np.hypot(P[..., 0] - c[0], P[..., 1] - c[1]) - .0050, P[..., 2] - top, .0008), -smax(np.hypot(P[..., 0] - c[0], P[..., 1] - c[1]) - .0025, top - .0030 - P[..., 2], .0004), .0004); g2 = lambda P: np.maximum(g(P), top - .008 - P[..., 2]); parts.append((simple(g2, (c[0] - .006, c[1] - .006, top - .0095), (c[0] + .006, c[1] + .006, top + .002), .0005, 220), 2))
    def tube(pts, w):  # a bent pipe through points (angle, radius, z)
        P3 = np.array([(r * np.sin(a), r * np.cos(a), z) for a, r, z in pts]); C = np.vstack([P3[0], *[np.outer((1 - t) ** 2, (P3[k - 1] + P3[k]) / 2) + np.outer(2 * t * (1 - t), P3[k]) + np.outer(t * t, (P3[k] + P3[k + 1]) / 2) for k in range(1, len(P3) - 1) for t in (np.linspace(0, 1, 7),)], P3[-1]]); C = C[np.r_[True, np.linalg.norm(np.diff(C, axis=0), axis=1) > 1e-6]]
        T = np.gradient(C, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True); U = np.cross(T, [0, 0, 1.]); bad = np.linalg.norm(U, axis=1) < .3; U[bad] = np.cross(T[bad], [1., 0, 0]); u = U[0] / np.linalg.norm(U[0]); R_, m = [], 9
        for t in T: u = u - t * (u @ t); u /= np.linalg.norm(u); R_.append((u, np.cross(t, u)))
        g = np.linspace(0, 2 * np.pi, m, endpoint=False); N = np.vstack([np.outer(np.cos(g), u) + np.outer(np.sin(g), v) for u, v in R_]); i = np.arange(m); j = (i + 1) % m; I = np.vstack([np.vstack([np.c_[k * m + i, k * m + j, k * m + m + j], np.c_[k * m + i, k * m + m + j, k * m + m + i]]) for k in range(len(C) - 1)]); return np.repeat(C, m, 0) + N * w, I, N
    o = -1 if name == 'front' else 1; z0 = half * .62; parts.append((tube([(o * (A0 - .020), .1880, z0), (o * (A0 + .034), .1875, z0), (o * (A0 + .046), .1870, z0 * .5), (o * (A0 + .046), .1870, -z0 * .5), (o * (A0 + .034), .1875, -z0), (o * (A0 - .020), .1880, -z0)], .0021), 2))   # the pipe that carries the fluid round from one half to the other
    for q in ((A0, 1), (A0, -1)):  # and the screws to bleed it, one for each half, on the other end
        a = -o * (q[0] + .012); c = np.array([.1905 * np.sin(a), .1905 * np.cos(a)]); t = np.array([np.cos(a), -np.sin(a)]) * -o; w = q[1] * half * .52
        def nipple(P): u = (P[..., 0] - c[0]) * t[0] + (P[..., 1] - c[1]) * t[1]; v = np.hypot((P[..., 0] - c[0]) * t[1] - (P[..., 1] - c[1]) * t[0], P[..., 2] - w); return np.minimum(cham(v - .0040, np.abs(u - .0005) - .0028, .0006), cham(v - .0024, np.abs(u - .0035) - .0065, .0008))
        parts.append((simple(nipple, (c[0] - .013, c[1] - .013, w - .006), (c[0] + .013, c[1] + .013, w + .006), .0006, 260), 2))
    marks = []
    for flip in (1, -1):  # our mark: three strokes on the front. Twice, as the right side of a car is a mirror image of the left and would show it the wrong way round
        for q in (-1, 0, 1):
            def stroke(P): x, y, z = P[..., 0], P[..., 1], P[..., 2]; r = np.hypot(x, y); w = np.arctan2(x, y) * RM; return rnd(rnd(np.abs(w - q * .0066 - (r - .1695) * .42 * flip) - .0020, np.abs(r - .1695) - (.0068 - .0016 * abs(q)), .0004), np.abs(z - half) - .0006, .0003)
            marks.append((simple(stroke, (q * .0066 - .010, .158, half - .0015), (q * .0066 + .010, .181, half + .0015), .0004, 60), 2))
    parts += marks
    P, N, K, F, b = [], [], [], [], 0
    for (p, i, n), k in parts:
        t = np.cross(p[i[:, 1]] - p[i[:, 0]], p[i[:, 2]] - p[i[:, 0]]); bad = np.einsum('ij,ij->i', t, n[i].mean(1)) < 0; i = i.copy(); i[bad] = i[bad][:, ::-1]; P.append(p); N.append(n); K.append(np.full(len(p), k)); F.append(i + b); b += len(p)
    F, flipped = F[:-3], np.vstack(F[-3:])
    P, N, K, F = np.vstack(P), np.vstack(N), np.concatenate(K), np.vstack(F)
    # from afar: a coarse block of points of its own, at the end of the same list
    W, J = mesh(f, lo, hi, .0040, 0); q, i = fewer(W, J, 420, 9); fn = np.cross(q[i[:, 1]] - q[i[:, 0]], q[i[:, 2]] - q[i[:, 0]]); q, i, n = light(q, i, f, 40); k = np.minimum(1, (e['r1'] - .0002) / np.hypot(q[:, 0], q[:, 1])); q[:, 0] *= k; q[:, 1] *= k; far = i + len(P); P, N, K = np.vstack([P, q]), np.vstack([N, n]), np.concatenate([K, np.zeros(len(q), int)]); assert len(P) < 65536
    t = np.cross(P[far[:, 1]] - P[far[:, 0]], P[far[:, 2]] - P[far[:, 0]]); bad = np.einsum('ij,ij->i', t, N[far].mean(1)) < 0; far[bad] = far[bad][:, ::-1]; return P, N, K, F, far, flipped, sum(len(q[0][1]) for q in marks[:3])
def octa(n): n = n / np.abs(n).sum(1, keepdims=True); f = n[:, :2].copy(); k = n[:, 2] < 0; f[k] = (1 - np.abs(n[k][:, [1, 0]])) * np.where(n[k][:, :2] >= 0, 1, -1); return np.round(np.clip(f, -1, 1) * 32767).astype('<i2')
head, blob = {'v': 1}, b''
def put(a):
    global blob; at = len(blob); b = a.tobytes(); blob += b + b'\0' * (-len(b) % 4); return at
for name, e in ENDS.items():
    P, N, K, F, far, flipped, m = build(name, e); lo, size = P.min(0), np.ptp(P, 0); u = np.c_[np.round((P - lo) / size * 65535), K].astype('<u2'); head[name] = dict(verts=len(P), tris=len(F), farTris=len(far), lo=[round(float(v), 7) for v in lo], size=[round(float(v), 7) for v in size], pos=put(u), nor=put(octa(N)), idx=put(F.astype('<u2')), far=put(far.astype('<u2')), mark=[len(F) - m, m], flipped=put(flipped.astype('<u2')), flippedTris=len(flipped)); print(name, len(P), 'points', len(F), 'faces', len(far), 'from afar', 'reaches', round(float(np.hypot(P[:, 0], P[:, 1]).max()), 4), 'half depth', round(float(np.abs(P[:, 2]).max()), 4), flush=True)
h = json.dumps(head).encode(); h += b' ' * (-len(h) % 4); os.makedirs(os.path.dirname(OUT), exist_ok=True); open(OUT, 'wb').write(gzip.compress(struct.pack('<I', len(h)) + h + blob, 9, mtime=0)); print(OUT, os.path.getsize(OUT), 'bytes')
