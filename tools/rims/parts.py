from gen import *; import os, struct
def turn(m): return (m[0], m[1], -m[2], m[3])
def fillet(pts, seg=5):  # polyline with radii: (r, z, radius)
    out = []; n = len(pts)
    for i, (r, z, q) in enumerate(pts):
        if not q or i in (0, n - 1): out.append((r, z)); continue
        p = np.array([r, z]); a = np.array(pts[i - 1][:2]) - p; b = np.array(pts[i + 1][:2]) - p; la, lb = np.linalg.norm(a), np.linalg.norm(b); a /= la; b /= lb; th = np.arccos(np.clip(a @ b, -1, 1)); c = min(q / np.tan(th / 2), la * .49, lb * .49); q = c * np.tan(th / 2); m = (a + b) / np.linalg.norm(a + b); o = p + m * q / np.sin(th / 2); s, e = p + a * c - o, p + b * c - o; g = np.arccos(np.clip(s @ e / q / q, -1, 1))
        for t in np.linspace(0, 1, seg + 1): out.append(tuple(o + (s * np.sin((1 - t) * g) + e * np.sin(t * g)) / max(np.sin(g), 1e-9)))
    return np.array(out)
def lathe(prof, n=128, vscale=None, wrap=1.):  # returns P, I, N, UV (round, along)
    prof = np.asarray(prof); d = np.diff(prof, axis=0); L = np.linalg.norm(d, axis=1); nm = np.c_[d[:, 1], -d[:, 0]] / np.maximum(L, 1e-9)[:, None]; vn = np.zeros_like(prof); w = 1 / np.maximum(L, 1e-5); vn[:-1] += nm * w[:, None]; vn[1:] += nm * w[:, None]; vn /= np.maximum(np.linalg.norm(vn, axis=1, keepdims=True), 1e-9); S = np.r_[0, np.cumsum(L)]; S = S / S[-1] if vscale is None else S * vscale
    A = np.linspace(0, 2 * np.pi, n + 1); P, N, U = [], [], []
    for a, u in zip(A, np.linspace(0, wrap, n + 1)): P.append(np.c_[prof[:, 0] * np.sin(a), prof[:, 0] * np.cos(a), prof[:, 1]]); N.append(np.c_[vn[:, 0] * np.sin(a), vn[:, 0] * np.cos(a), vn[:, 1]]); U.append(np.c_[np.full(len(prof), u), S])
    m = len(prof); I = []
    for k in range(n):
        i = np.arange(m - 1) + k * m; I.append(np.c_[i, i + 1, i + m]); I.append(np.c_[i + 1, i + m + 1, i + m])
    return np.vstack(P), np.vstack(I), np.vstack(N), np.vstack(U)
def barrel(zl, W, face=.2445, step=None):
    # from the outer edge of the face: up the lip, round the flange, then back along the inside to the inner flange, and the outside again (hidden under the tyre)
    zi = zl - W; lip = [(face, zl - .034, 0), (face + .0012, zl - .0085, .003), (.2505, zl - .0022, .002), (.2625, zl, .0022), (.2672, zl - .0012, .0025), (.2674, zl - .0062, .002), (.262, zl - .0088, .002), (.2562, zl - .0125, .004), (.2545, zl - .030, .004)]
    if step: lip = step(zl) + lip[2:]
    out = lip + [(.2535, zl - .052, .006), (.2315, zl - .072, .010), (.2300, zl - .112, .010), (.2520, zl - .150, .012), (.2545, zi + .030, .004), (.2562, zi + .0125, .004), (.2674, zi + .0062, .002), (.2672, zi + .0010, .002), (.2600, zi, .002), (.2490, zi + .004, .003), (.2455, zi + .020, .006), (.2445, zl - .158, .012), (.2240, zl - .116, .010), (.2245, zl - .070, .010), (.2400, zl - .046, .006), (face - .002, zl - .036, 0)]
    return fillet(out, 4)
def tyre(zl, W, R=.345, rim=.2625, bulge=.009):
    zm = zl - W / 2; h = W / 2; o = h + bulge; sh = h - .004  # sidewall widest a little above half way; shoulder; tread with four grooves
    side = [(rim - .006, h - .004, 0), (rim + .0015, h + .0012, .0015), (rim + .007, h + .0052, .003), (rim + .010, h + .0050, .001), (rim + .0125, h + .0078, .0015), (rim + .030, o, .03), (rim + .052, o - .0012, .02), (R - .019, h + .0055, .008), (R - .0165, h + .0052, .001), (R - .0155, h + .0042, .001), (R - .006, h - .0045, .012), (R - .0012, h - .022, .02)]
    tread = []; gd, gw = .0068, .0048
    for g in (.078, .027, -.027, -.078): tread += [(R + (g and 0) - .0004, g + gw, .0008), (R - gd, g + gw * .72, .0012), (R - gd, g - gw * .72, .0012), (R - .0004, g - gw, .0008)]
    half = [(r, z, q) for r, z, q in side]; other = [(r, -z, q) for r, z, q in reversed(side)]; return [(r, z + zm, q) for r, z, q in half + tread + other], zm
def bolts(P0, n, r, off, z, size=.0048, h=.004, twelve=False):  # small bolts set in a ring
    prof = fillet([(size * 1.35, 0, 0), (size * 1.35, .0011, .0004), (size, .0013, .0003), (size, h, .0006), (size * .52, h, .0003), (size * .46, h - .0022, .0002), (0, h - .0024, 0)], 2); p, i, nn, _ = lathe(prof, 12); P, I, N = [], [], []
    for k in range(n): a = off + 2 * np.pi * k / n; P.append(p + [r * np.sin(a), r * np.cos(a), z]); I.append(i + k * len(p)); N.append(nn)
    return np.vstack(P), np.vstack(I), np.vstack(N), None
def cap(z, r=.0295): return lathe(fillet([(r + .0006, z - .004, 0), (r, z + .0026, .0012), (r - .003, z + .0032, .0006), (r - .0042, z + .0018, .0004), (r - .006, z + .0020, .0004), (0, z + .0032, 0)], 3), 64)
def disc(z, R=.196, r=.112, t=.034):  # rotor faces, with holes and vents from the picture; and the bell
    return lathe(fillet([(r, z + t / 2, 0), (R - .0012, z + t / 2, .0008), (R, z + t / 2 - .0012, .0004), (R, z - t / 2 + .0012, .0004), (R - .0012, z - t / 2, .0008), (r, z - t / 2, 0), (r, z + t / 2, 0)], 2), 120)
def bell(z, r=.112): return lathe(fillet([(r + .004, z - .004, 0), (r + .004, z + .004, .001), (r - .008, z + .006, .003), (r - .014, z + .020, .006), (.082, z + .040, .006), (.030, z + .042, .003), (.030, z + .02, 0)], 4), 90)
def box(x, y, z, a, b, c, q): X, Y, Z = np.abs(x) - a + q, np.abs(y) - b + q, np.abs(z) - c + q; return np.sqrt(np.maximum(X, 0) ** 2 + np.maximum(Y, 0) ** 2 + np.maximum(Z, 0) ** 2) + np.minimum(np.maximum(X, np.maximum(Y, Z)), 0) - q
def caliper(z, a0=37, r0=.124, r1=.2145, half=.060, R=.196, t=.034, turn=0, tris=9000):  # six pistons, cut from one block
    A0 = np.radians(a0); st = .0012
    def f(P):
        x, y, zz = P[..., 0], P[..., 1], P[..., 2] - z; r = np.hypot(x, y); a = np.arctan2(x, y); aa = np.abs(a); az = np.abs(zz); s = a * .165
        ends = (aa - A0) * r * .985 + .30 * np.maximum(r - .188, 0); low = r0 + .010 * sm(.35, .62, aa) - r; top = r - r1 + .006 * sm(.45, .7, aa)
        d = cham(cham(ends, low, .005, .001), top, .0045, .001); face = half - .0045 * sm(.40, .52, aa) - .010 * sm(.185, .212, r); d = cham(d, az - face, .0035, .0009)
        d = smax(d, -smax(r - (R + .0055), az - (t / 2 + .003), .0015), .0008)
        win = box(s, r - .206, zz, .043, .03, .0205, .006); d = smax(d, -win, .0014)                                     # over the pads it is open
        for q in (-.0145, .0145): d = smin(d, box(s - q, r - .2085, zz, .0036, .0042, half - .006, .0016), .0022)     # two bridges across
        rec = smax(np.abs(r - .1665) - .0105 - .0, np.abs(s) - .0365, .003); d = smax(d, -smax(rec, (face - .0018) - zz, .0006), .0005)  # a flat for the name
        for q in (-.0445, .0445): d = smin(d, smax(np.hypot(s - q, r - .150) - .0088, zz - face - .0022, .0012), .0025); d = smax(d, -smax(np.hypot(s - q, r - .150) - .0042, face - .0016 - zz, .0005), .0005)
        for q in (-.047, .047): d = smin(d, smax(np.hypot(s - q, r - .1985) - .0034, zz - face + .006, .0008), .0015)
        return d
    X = np.arange(-.145, .1451, st); Y = np.arange(.080, .220, st); Zs = np.arange(z - half - .006, z + half + .006, st); F = np.empty((len(X), len(Y), len(Zs)), np.float32); x, y = np.meshgrid(X, Y, indexing='ij')
    for k, q in enumerate(Zs): F[:, :, k] = f(np.stack([x, y, np.full_like(x, q)], -1))
    v, i, _, _ = marching_cubes(F, 0); V = np.c_[np.interp(v[:, 0], np.arange(len(X)), X), np.interp(v[:, 1], np.arange(len(Y)), Y), np.interp(v[:, 2], np.arange(len(Zs)), Zs)]
    m = pyfqmr.Simplify(); m.setMesh(V * 1000, i); m.simplify_mesh(target_count=tris, aggressiveness=5, verbose=0); V, i, _ = m.getMesh(); V = V / 1000
    def nor(q, e=.0003): n = np.stack([f(q + e * np.eye(3)[k]) - f(q - e * np.eye(3)[k]) for k in range(3)], 1); return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    def uv(q, n): u = np.c_[np.arctan2(q[:, 0], q[:, 1]) * .165 / .073 + .5, (np.hypot(q[:, 0], q[:, 1]) - .156) / .021]; u[(n[:, 2] < .95) | (q[:, 2] < z + half - .004)] = [-9, -9]; return u
    V, i, N, U = split(V, i, nor, uv, f); c, d = np.cos(turn), np.sin(turn); M = np.array([[c, -d, 0], [d, c, 0], [0, 0, 1]]); return V @ M, i, N @ M, U
def split(P, I, normals, uv=None, dist=None, smooth=28):
    # Every point is moved exactly onto the true surface. Then each corner takes its light from a little way inside its own face, and shares it only with neighbours that face nearly the same way: flats stay flat, edges stay crisp.
    if dist is not None:
        for _ in range(2): e = dist(P); k = np.abs(e) < .0006; P = P.copy(); P[k] -= e[k, None] * normals(P[k])
    c = I.ravel(); M = P[I].mean(1); n = normals((P[I] + .22 * (M[:, None] - P[I])).reshape(-1, 3)); fn = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); area = np.repeat(np.linalg.norm(fn, axis=1), 3); order = np.argsort(c, kind='stable'); co, no, w = c[order], n[order], np.sqrt(area[order]) + 1e-9; start = np.r_[0, np.flatnonzero(np.diff(co)) + 1, len(co)]; cnt = np.diff(start); grp = np.repeat(np.arange(len(cnt)), cnt); acc = no * w[:, None]; lim = np.cos(np.radians(smooth))
    for k in range(1, cnt.max()):
        a = np.arange(len(co) - k); ok = grp[a] == grp[a + k]; a = a[ok]; b = a + k; near = np.einsum('ij,ij->i', no[a], no[b]) > lim; a, b = a[near], b[near]; np.add.at(acc, a, no[b] * w[b, None]); np.add.at(acc, b, no[a] * w[a, None])
    acc /= np.maximum(np.linalg.norm(acc, axis=1, keepdims=True), 1e-12); n = np.empty_like(acc); n[order] = acc; key = np.c_[c, np.round(n * 120).astype(int)]; _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True); Q, m = P[c[first]], n[first]; return Q, inv.ravel().reshape(-1, 3), m, uv(Q, m) if uv else np.c_[np.arctan2(Q[:, 0], Q[:, 1]) / 2 / np.pi, np.hypot(Q[:, 0], Q[:, 1]) * 4]
def orient(P, I, N): # faces turned the way their normals point
    n = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); flip = np.einsum('ij,ij->i', n, N[I].mean(1)) < 0; I = I.copy(); I[flip] = I[flip][:, ::-1]; return I
def save(path, parts):
    head, blob = {}, b''
    for name, (P, I, N, U) in parts.items():
        I = orient(P, I, N)
        e = {'n': len(P), 't': len(I)}
        for k, a in (('P', P.astype('<f4')), ('N', N.astype('<f4')), ('U', None if U is None else U.astype('<f4')), ('I', I.astype('<u4'))):
            if a is not None: e[k] = len(blob); blob += a.tobytes()
        head[name] = e
    h = json.dumps(head).encode(); h += b' ' * (-len(h) % 4); open(path, 'wb').write(struct.pack('<I', len(h)) + h + blob); print(path, {k: v['t'] for k, v in head.items()}, round(len(blob) / 1e6, 1), 'MB')
def tyre3(zl, W, **k):  # outer wall, tread, inner wall apart, each with its own picture
    p, zm = tyre(zl, W, **k); p = fillet(p, 3); R = p[:, 0].max(); i = np.where(p[:, 0] > R - .0052)[0]; a, b = i[0], i[-1]; return turn(lathe(p[:a + 1], 160)), turn(lathe(p[a:b + 1], 160, wrap=48)), turn(lathe(p[b:], 128))
def disc3(z, R=.196, r=.112, t=.034):
    f = lathe([(r, z + t / 2), (R - .001, z + t / 2)], 120, wrap=12); f = (f[0], f[1], np.tile([0, 0, 1.], (len(f[0]), 1)), f[3]); g = lathe([(R - .001, z - t / 2), (r, z - t / 2)], 120, wrap=12); g = (g[0], g[1], np.tile([0, 0, -1.], (len(g[0]), 1)), g[3]); e = lathe(fillet([(R - .001, z + t / 2, 0), (R, z + t / 2 - .001, .0004), (R, z - t / 2 + .001, .0004), (R - .001, z - t / 2, 0)], 2), 120, wrap=72); return f, g, turn(e)

def lip3(zl, zo): return lambda _: [(.2245, zo - .020, 0), (.2262, zo + .0022, .0010), (.2350, zo + .0030, .0030), (.2374, zo + .0070, .0040), (.2440, zl - .0095, .004)]
def lock(z):  # centre lock: a big splined nut with a locking pin
    p, i, n, u = lathe(fillet([(.0400, z - .006, 0), (.0400, z + .0060, .0014), (.0365, z + .0085, .0014), (.0345, z + .0240, .0016), (.0290, z + .0252, .0012), (.0270, z + .0150, .001), (.0185, z + .0145, .001), (.0170, z + .0195, .0012), (0, z + .0200, 0)], 3), 96); a = np.arctan2(p[:, 0], p[:, 1]); k = (p[:, 2] > z + .0095) & (np.hypot(p[:, 0], p[:, 1]) > .0288); g = 1 - .085 * np.clip(np.cos(a * 12) * 3, -1, 1) * k; p = p.copy(); p[:, :2] *= g[:, None]; fn = np.cross(p[i[:, 1]] - p[i[:, 0]], p[i[:, 2]] - p[i[:, 0]]); vn = np.zeros_like(p); [np.add.at(vn, i[:, q], fn) for q in range(3)]; vn /= np.maximum(np.linalg.norm(vn, axis=1, keepdims=True), 1e-12); vn *= np.sign(np.einsum('ij,ij->i', vn, n))[:, None]; return p, i, vn, u
