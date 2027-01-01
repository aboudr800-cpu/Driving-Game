"""The workshop's tires as meshes, worked out here for the wheels cars come with (car_parts.py). The same sums as BuildTire in Wheels/WheelShape.cpp, with the same numbers out of Wheels/Fit.inc: change both. In the wheel's own measure: x right as seen from outside, y up, z out of the car, metres. tools/unreal/match_tires.sh holds them against each other."""
import math, os, re, sys, numpy as np
INC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'unreal', 'Source', 'ForARide', 'Wheels'); FINE = 220; TAU = 2 * math.pi
def kinds():
    read = lambda t: eval(re.sub(r'(?<![\w.])(\d+)\.(?!\d)', r'\1.0', t.replace('{', '[').replace('}', ']')), {})
    rows = re.findall(r'^(\{.*\}),\s*$', re.search(r'#ifdef FIT_TIRES\n(.*?)#endif', open(f'{INC}/Fit.inc').read(), re.S)[1], re.M); rows.append(re.search(r'static const TireKind Slick(\{.*?\});', open(f'{INC}/WheelShape.cpp').read())[1])
    return {k[0]: dict(zip(('id', 'brand', 'shape', 'D', 'S', 'P', 'N', 'skew', 'grooves', 'slots', 'cut', 'L', 'bulge', 'stretchy', 'size'), k)) for k in map(read, [re.sub(r'0x[0-9a-f]+', lambda m: str(int(m[0], 16)), r) for r in rows])}
mix = lambda a, b, t: a + (b - a) * t
def soft(a, b, x): t = min(1., max(0., (x - a) / (b - a))); return t * t * (3 - 2 * t)
def outline(k, R, rim, width, rimw, st=0.):
    lean_, round_, crown_, belly, drop = k['shape']; W = width / 2; wall = R - rim - .0118; small = min(1., wall / .06); rnd = round_ / 1000 * (1 + .9 * st) * small; zf = rimw / 2 - .0006; rf = rim + .0118; full = soft(-.012, .007, W - zf) * (1 - .55 * st)
    lean = lean_ / 1000 * (1 + 1.1 * st) * mix(1, 1.15, 1 - small); zc = max(.05, W - lean); rc = R - crown_ / 1000; ry = rc - rf; zm = mix(zf + (zc - zf) * belly + .0035, W, full); rm = rf + ry * (belly + .03 * full); slope = (zc - zf) / ry
    ax, ay = zm - zc, rm - rc; q = math.hypot(ax, ay); ax /= q; ay /= q; rr = min(rnd, q * .72); sx = zc + ax * rr; sy = rc + ay * rr; ez = zc - rr * 1.1; crown = lambda z: R - crown_ / 1000 * abs(z / zc) ** 2.6; er = crown(ez); es = 2.6 * crown_ / 1000 / zc * (ez / zc) ** 1.6; Z, Q = [], []
    def curve(x0, y0, tx0, ty0, x1, y1, tx1, ty1, m):
        for i in range(m): t = i / m; t2 = t * t; t3 = t2 * t; a = 2 * t3 - 3 * t2 + 1; b = t3 - 2 * t2 + t; c = 3 * t2 - 2 * t3; e = t3 - t2; Z.append(x0 * a + tx0 * b + x1 * c + tx1 * e); Q.append(y0 * a + ty0 * b + y1 * c + ty1 * e)
    h1 = rm - rf; h2 = math.hypot(sx - zm, sy - rm); t0 = mix(slope * h1, max(.9 * h1, 2.2 * (zm - zf)), full); tm = slope * (1 - full); c2 = rr * 1.72; curve(zf, rf, t0, h1 * mix(1, .9, full), zm, rm, tm * h1, h1, 60); curve(zm, rm, tm * h2, h2, sx, sy, -ax * h2, -ay * h2, 40); curve(sx, sy, -ax * c2, -ay * c2, ez, er, -c2, es * c2, 50)
    for i in range(FINE - 149): z = ez * (1 - i / (FINE - 150)); Z.append(z); Q.append(crown(z))
    S = [0.]
    for i in range(1, FINE + 1): S.append(S[-1] + math.hypot(Z[i] - Z[i - 1], Q[i] - Q[i - 1]))
    i = 100; rb = R - drop / 1000 * min(1., small * 1.05)
    while Q[i] < rb and i < 150: i += 1
    dr = Q[i] - Q[i - 1]; t = (rb - Q[i - 1]) / (dr or 1); return Z, Q, S, S[i - 1] + (S[i] - S[i - 1]) * min(1., max(0., t)), S[FINE]
def spot(o, s):
    Z, R, S = o[:3]; i = 1
    while i < FINE and S[i] < s: i += 1
    a = i - 1; p = a - 1 if a else 0; q = min(FINE, i + 1); h = (S[i] - S[a]) or 1e-9; t = max(0., (s - S[a]) / h); dz = mix(Z[i] - Z[p], Z[q] - Z[a], t); dr = mix(R[i] - R[p], R[q] - R[a], t); l = math.hypot(dz, dr) or 1; return mix(Z[a], Z[i], t), mix(R[a], R[i], t), dr / l, -dz / l
def leans(k, x):
    P = k['skew']; i = 1
    while i < len(P) - 1 and P[i][0] < x: i += 1
    def s(j): a, b = P[j - 1 if j else 0], P[min(len(P) - 1, j + 1)]; return (b[1] - a[1]) / (b[0] - a[0])
    h = P[i][0] - P[i - 1][0]; t = min(1., max(0., (x - P[i - 1][0]) / h)); q = 1 - t; return P[i - 1][1] * q * q * (1 + 2 * t) + P[i][1] * t * t * (3 - 2 * t) + h * t * q * (s(i - 1) * q - s(i) * t)
def plan(k, per_step=210):
    half = k['P'] // 2; pick = (1, 1.13, 1, .89, .89, 1, 1.13, 1.13, .89); w = [1 if k['N'] > 2 else pick[(i * 7 + (i >> 2)) % 9] for i in range(half)]; H = [0.]
    for x in w: H.append(H[-1] + x / sum(w))
    H[-1] = 1.
    if k['slots']: c0, cw = k['cut']; e = .012; marks = [(c0, 0), (c0 + e, 1), (c0 + cw - e, 1), (c0 + cw, 0)]
    else: per = 2 if k['P'] > 60 else 3; marks = [(i / per, 0) for i in range(per)]
    if k['slots']:
        out = []
        for j, (a, d) in enumerate(marks): b = marks[j + 1][0] if j + 1 < len(marks) else marks[0][0] + 1; more = math.ceil(1 if (b - a) * k['P'] < .02 else (b - a) * per_step / k['P']); deep = 1 if d and marks[(j + 1) % len(marks)][1] else 0; out += [(a, d)] + [(a + (b - a) * (i + 1) / more, deep) for i in range(more - 1)]
        marks = out
    col = [(p + m[0], m[1]) for p in range(k['P']) for m in marks] + [(k['P'] + marks[0][0], marks[0][1])]
    at = [0, 3, 7, 11, 15, 19, 23, 28, 34, k['D'] / 2]; at += [k['D'] - x for x in at if k['D'] - x not in at]; rows = [(x, 0) for x in at]; g3 = []
    for c, w_, d in k['grooves']: a, b = c - w_ / 2, c + w_ / 2; i = min(1.1, w_ * .22); g3.append((a, b)); rows = [r for r in rows if r[0] < a - 2 or r[0] > b + 2] + [(a, 0), (a + i, d), (b - i, d), (b, 0)]
    def cut(x):
        m = 0
        for a, b, d, fa, fb in k['slots']:
            if a - 1e-6 <= x <= b + 1e-6: m = max(m, d * (min(1., (x - a) / fa) if fa else 1) * (min(1., (b - x) / fb) if fb else 1))
        return m
    for a, b, d, fa, fb in k['slots']:
        for x in (a, a + fa, b - fb, b):
            if all(abs(r[0] - x) >= .8 for r in rows): rows.append((x, 0))
    for q in g3 + [(k['D'] - 30, k['D'])]:
        p = 30
        for h in g3:
            if h[1] < q[0] - 1: p = max(p, h[1])
        if q[0] - p > 18: rows.append(((q[0] + p) / 2, 0))
    rows = [(x, d, max(d, cut(x)) if cut(x) else d, leans(k, x)) for x, d in sorted(rows, key=lambda r: r[0])]
    L = k['L']; wr = {0, 1.5, 3, L - 4, L - 1.5, L}; x = 5.
    while x < L - 4: wr.add(x); x += 3.6
    for a, b, h, s in k['bulge']: wr |= {x for x in (a, a + s / 2, a + s, b - s, b - s / 2, b) if 0 < x < L}
    for s in k['stretchy']: wr |= set(s)
    l = sorted(wr); wall = [(-2, 0), (-1, 0)] + [(x, max([0] + [h * soft(a, a + s, x) * soft(b, b - s, x) for a, b, h, s in k['bulge']])) for i, x in enumerate(l) if not i or x - l[i - 1] > .3] + [(L + 1, 0)]; return rows, col, H, wall
def grid(rows, cols, flip, skip=1):
    r = np.array(rows); a = (r[:-1, None] * cols + np.arange(0, cols - 1, skip)[None]).ravel(); q = (r[1:, None] * cols + np.arange(0, cols - 1, skip)[None]).ravel(); b, s = a + skip, q + skip
    return np.stack([a, b, q, b, s, q] if flip else [a, q, b, b, q, s], 1).reshape(-1, 3)
def tire(k, R, rim, width, rimw, st=0., round_=192):
    """side, tread, back: each (places, slopes, uv, triangles)"""
    o = outline(k, R, rim, width, rimw, st); border, total = o[3:]; rows, col, H, wall = plan(k); S, D, L = k['S'], k['D'], k['L']; curved = min((total - border) * .45, S / 1000 * min(1.15, (total - border) / .145)); flat = 2 * (total - border - curved); half = k['P'] // 2
    along = lambda x: x / S * curved if x < S else curved + flat + (x - D + S) / S * curved if x > D - S else curved + (x - S) / (D - 2 * S) * flat
    col = np.array(col); H = np.array(H); P, N, U = [], [], []
    for x, d, c, lean in rows:
        at = border + along(x); over = at > total; z, r, nz, nr = spot(o, 2 * total - at if over else at); f = -1 if over else 1; nz *= f; dp = np.where(col[:, 1] > 0, c, d) / 1000; q = col[:, 0] + lean + k['P']; h = np.floor(q / half); y = q - h * half; i = np.minimum(half - 1, np.floor(y).astype(int)); ang = (h + H[i] + (H[i + 1] - H[i]) * (y - i)) / 2 * TAU
        X, Y = np.sin(ang), np.cos(ang); ra = r - nr * dp; P.append(np.stack([X * ra, Y * ra, z * f - nz * dp], 1)); N.append(np.stack([X * nr, Y * nr, np.full_like(X, nz)], 1)); U.append(np.stack([(col[:, 0] + lean) / k['N'], np.full_like(X, x / D)], 1))
    tread = (np.concatenate(P), np.concatenate(N), np.concatenate(U), grid(range(len(rows)), len(col), True))
    whole = border * 1000; blank = sum(b - a for a, b in k['stretchy']); g = whole / L if whole < L else min(1.3, 1 + (whole / L - 1) * .75); more = (whole - L * g) / blank; where = lambda x: (x * g + sum(min(b - a, max(0., x - a)) * more for a, b in k['stretchy'])) / 1000; z, r = [], []
    for x, up in wall:
        if x == -2: z.append(rimw / 2 - .007); r.append(rim + .001); continue
        if x == -1: z.append(rimw / 2 - .0012); r.append(rim + .0065); continue
        if x > L: a = spot(o, border + .0022); z.append(a[0] - a[2] * .0008); r.append(a[1] - a[3] * .0008); continue
        a = spot(o, where(x)); z.append(a[0] + a[2] * up / 1000); r.append(a[1] + a[3] * up / 1000)
        if z[-1] > rimw / 2: r[-1] = max(r[-1], rim + .0130)
    m = len(wall); P, N, U = [], [], []; c = np.arange(round_ + 1) / round_; X, Y = np.sin(c * TAU), np.cos(c * TAU)
    for i in range(m):
        a, b = max(0, i - 1), min(m - 1, i + 1); nz, nq = r[b] - r[a], z[a] - z[b]
        if i >= m - 2: nz, nq = spot(o, border)[2:]
        l = math.hypot(nz, nq) or 1; nz /= l; nq /= l; P.append(np.stack([X * r[i], Y * r[i], np.full_like(X, z[i])], 1)); N.append(np.stack([X * nq, Y * nq, np.full_like(X, nz)], 1)); U.append(np.stack([c * 2, np.full_like(X, wall[i][0] / L)], 1))
    P, N, U = map(np.concatenate, (P, N, U)); away = np.array([1, 1, -1]); few = [i for i in range(m) if i < 3 or i > m - 4 or i % 2]; return dict(side=(P, N, U, grid(range(m), round_ + 1, True)), tread=tread, back=(P * away, N * away, U.copy(), grid(few, round_ + 1, False, 2)))
def size(kind, R, rim, width):  # as TireSize writes it
    rn = lambda x: int(math.floor(x + .5)); w = max(145, rn((width * 1000 - 5) / 10) * 10 + 5); r = rn(rim * 2 / .0254); a = max(20, rn((R - rim) * 1000 / w * 20) * 5)
    if kind == 'track': return f'{rn(w / 10.) * 10}/{rn(R * 200) * 10}-{r}'
    if kind == 'slick': return f'{R * 2 / .0254:.1f}/{rn(width / .0254 * 2) / 2.:.1f}-{r}'
    return f'{w}/{a} ZR{r} ({rn(137.548 * math.log10(w) + 76.014 * math.log10(a) + 61.13 * math.log10(r) - 430.631)}Y) XL'
# The wheels cars come with: kind of tire; for each axle how wide the tire stands (half), where the edge of the rim's own lip is (radius, and how far out from the middle of the tire), where that middle is from the hub, and what the size on the wall says (rim in inches, width of the rim in inches). Measured on the models once they stand straight.
STOCK = dict(m4=('street', (.147, .2660, .140, .033, 20, 10.5), (.147, .2660, .140, .033, 20, 10.5)), svj=('semi', (.1310, .2712, .1335, -.002, 20, 9), (.1860, .2866, .1895, -.001, 21, 13)), trackhawk=('street', (.1535, .2735, .1510, .003, 20, 11), (.1535, .2735, .1510, .003, 20, 11)), mclaren=('semi', (.1300, .2649, .1220, 0, 20, 9), (.1565, .2792, .1510, 0, 21, 11)),
    gt2rs=('semi', (.1385, .2755, .1330, .001, 20, 9.5), (.1675, .2870, .1600, .002, 21, 12)), nismo=('semi', (.1470, .2470, .1450, .001, 18, 10.5), (.1470, .2470, .1450, .001, 18, 10.5)), rx7=('street', (.1385, .2630, .1400, -.002, 20, 9.5), (.1590, .2625, .1620, -.001, 20, 11)), nascar=('slick', (.1650, .2097, .1290, 0, 15, 12), (.1650, .2097, .1290, 0, 15, 12)),
    gtd=('semi', (.1695, .2750, .1630, 0, 20, 12), (.1795, .2750, .1710, 0, 20, 13)), huracan=('semi', (.1330, .2815, .1275, 0, 20, 9), (.1460, .2815, .1405, 0, 20, 11)), sp3=('semi', (.1355, .2740, .1250, 0, 20, 9), (.1785, .2735, .1600, 0, 21, 12.5)), gt3r=('slick', (.1625, .2505, .1605, 0, 18, 12.5), (.2020, .2510, .2005, 0, 18, 13.5)))
def straight(P, T, by=None):
    """Where a wheel really turns: the turn that lays its axle along y, and what it stands off it. P: places, x forward, y right, z up; T: triangles of the rim, every slope of which points at the axle; by: places of something round, to find the middle."""
    a = P[T]; n = np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]); A = np.linalg.norm(n, axis=1); ok = A > 1e-10; n = n[ok] / A[ok, None]; p = a[ok].mean(1); A = A[ok] / 2; d = np.array([0, 1., 0]); c = np.zeros(3); s = .004
    for _ in range(60):
        m = np.cross(p - c, n); e = m @ d; w = A / (1 + (e / s) ** 2); J = np.stack([m[:, 0], m[:, 2], -np.cross([1, 0, 0], n) @ d, -np.cross([0, 0, 1], n) @ d], 1); x = np.linalg.solve(J.T @ (J * w[:, None]) + 1e-9 * np.eye(4), -J.T @ (w * e)); d = d + [x[0], 0, x[1]]; d /= np.linalg.norm(d); c = c + [x[2], 0, x[3]]; s = max(.0008, s * .85)
    v = np.cross(d, [0, 1, 0]); K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]]); M = np.eye(3) + K + K @ K / (1 + d[1]); Q = (P if by is None else by) @ M.T; r = np.hypot(Q[:, 0], Q[:, 2]); t = np.arctan2(Q[:, 2], Q[:, 0]); k = (t / TAU * 36).astype(int) % 36; far = np.array([r[k == i].max() if (k == i).any() else np.nan for i in range(36)]); mid = (np.arange(36) + .5) / 36 * TAU; ok = ~np.isnan(far); off = np.linalg.lstsq(np.c_[np.ones(36), np.cos(mid), np.sin(mid)][ok], far[ok], rcond=None)[0][1:] if ok.sum() > 30 else np.zeros(2); return M, np.array([off[0], 0, off[1]]), math.degrees(math.acos(min(1., d[1])))
def stock(cid, corner, R):
    """The tire of a car's own wheel, about its hub as car_parts.py has it: [(part, (places, slopes, uv, triangles))], and what the size on its wall says."""
    k = kinds()[STOCK[cid][0]]; half, lip, out, mid, inch, wide = STOCK[cid][1 + (corner[0] == 'R')]; t = tire(k, R, lip - .0128, half * 2, (out - .0015) * 2, round_=144); side = 1 if corner[1] == 'R' else -1; to = lambda v: np.stack([v[:, 0] * side, v[:, 2] * side, v[:, 1]], 1); made = []
    for part in ('side', 'tread', 'back'):
        P, N, U, T = t[part]; P, N = to(P), to(N); P[:, 1] += mid * side; F = -np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); T = T if (F * N[T[:, 0]]).sum() > 0 else T[:, ::-1]; made.append(('tread' if part == 'tread' else 'wall', (P.astype('f4'), N.astype('f4'), U.astype('f4'), T.astype('i8'))))
    return made, k, size(k['id'], R, inch * .0127, (wide * .0254) + .033)
