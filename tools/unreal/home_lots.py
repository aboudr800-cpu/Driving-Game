"""Puts the players' houses on the maps: twelve lots of each kind. The glass houses stand on the cliffs along the canyon's coast road, the towers in a street of their own across the highway from the casino, on the big map the custom car shops in the street behind that, the estates along the hill road at the race park. Grades the land, opens the rails where a drive leaves the road, and writes where every house stands.
    python tools/unreal/home_lots.py <canyon|highway|racepark|world> <map.ride> <map.ride to write> [picture.png]
Before city_layout.py, which keeps the town off the lots, and after casino_lot.py and race_park.py. A map that has them already is left as it is. unreal/Data/homes.txt: map, kind, lot, x, y, z and yaw of the house's own middle (its measure: houses/plan.py); the lines of the other maps stay. The big map (world) has the canyon's glass houses and the race park's estates with their land already and gets the towers beside its own highway, on level ground that tools/world/level.py names; the lines of all three kinds are written for it too. Lines that begin with street are paving: map, 'street', x, z, dx, dz, half along, half wide, height at its beginning and end; post: a street lamp, map, 'post', x, z, height, and the way it leans."""
import os, struct, sys, numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'world'))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'houses')); from plan import KINDS
MAP, FROM, TO = sys.argv[1:4]; PICTURE = sys.argv[4] if len(sys.argv) > 4 else None; WHERE = 'unreal/Data/homes.txt'; KIND = dict(canyon='glass', highway='tower', racepark='estate', world='tower')[MAP]; G = -5.4; SHOPS = dict(from_road=226., lower=5.4, ends=196.)
b = open(FROM, 'rb').read(); H = list(struct.unpack('<16i', b[:64])); F = struct.unpack('<8f', b[64:96]); n, L, N, Tn, Sq = H[2:7]
if H[13] == 12: print('the houses are there already'); (FROM != TO) and open(TO, 'wb').write(b); sys.exit()
o = 96; roads = np.frombuffer(b, dtype=[('i', '<i4', 3), ('f', '<f4', 5)], count=L, offset=o); raw = b[o:o + 32 * L]; o += 32 * L; P = np.frombuffer(b, dtype=[('f', '<f4', 9), ('b', 'u1', 4)], count=n, offset=o).copy(); o += 40 * n; things = b[o:o + 24 * H[7] + 36 * H[8]]; o += len(things); C = np.frombuffer(b, '<u2', N * N, o).reshape(N, N) * float(F[2]) + F[1]; C0 = C.copy(); o += 2 * N * N
head = np.frombuffer(b, dtype=[('k', '<i4', 2), ('l', '<f4')], count=Tn, offset=o); o += 12 * Tn; e = Sq + 1; T = np.frombuffer(b, '<u2', Tn * e * e, o).reshape(Tn, e, e) / 100. + head['l'][:, None, None]; tail = b[o + 2 * Tn * e * e:]; f = P['f'].astype(float); SIZE, TILE = F[0], F[3]; cell = SIZE / N; tiles = {tuple(map(int, k)): t for k, t in zip(head['k'], T)}; first = set(tiles)
def coarse(x, z, M=C0): u, v = np.clip((x + SIZE / 2) / cell - .5, 0, N - 1.001), np.clip((z + SIZE / 2) / cell - .5, 0, N - 1.001); i, j = u.astype(int), v.astype(int); u, v = u - i, v - j; return (M[j, i] * (1 - u) + M[j, i + 1] * u) * (1 - v) + (M[j + 1, i] * (1 - u) + M[j + 1, i + 1] * u) * v

# ---- where. Each: x, y, z, yaw; the drive meets the road at road point `at`, on side s
sites, streets, open_, away = [], [], [], []
if MAP == 'canyon':  # road point and side: found by going along the whole coast for level ground above the sea, with a hundred metres between two houses and none near a lookout: 2543 stood in the view of Bluff Point
    for i in (73, 235, 955, 1567, 1669, 1963, 2061, 2171, 2227, 2261 + 32, 2307 + 36, 372): sites.append(i)
    found = []
    for i in sites:
        x, y, z, dx, dz = f[i, :5]; m = np.array([dz, -dx]); u = np.array([m[1], -m[0]]); at = np.array([x, z]) + m * (f[i, 6] + 14.6) + u * 62; found.append((*at, y, np.arctan2(m[0], m[1]))); open_.append((i, 2, -1))
elif MAP in ('highway', 'world'):  # a street 80 m beside the road, on the side the casino is not on; half the towers on either side of it
    X_, Z_ = (240, 6006) if MAP == 'highway' else np.array(__import__('level').LEVEL['Tower Street'][:2]) * 1000 - (18048, 10496); n = n if MAP == 'highway' else int(roads['i'][0][1]); i = int(np.hypot(f[:n, 0] - X_, f[:n, 2] - Z_).argmin()); x, y, z, dx, dz = f[i, :5]; d = np.array([dx, dz]); m = np.array([dz, -dx]); c = np.array([x, z]); Q = lambda a, w: c + d * a + m * w; W = 85.; found = []
    streets.append((*Q(0, W), *d, 172 if MAP == 'highway' else SHOPS['ends'] + 5.2, 7.2, y, y))
    for a0, a1, k in ((285, 160, 'in'), (-160, -285, 'out')):  # leaving and joining: the traffic on this side goes the other way, from + to -
        p, q = (Q(a0, 12.), Q(a1, W)) if k == 'in' else (Q(a0, W), Q(a1, 12.)); g = (q - p) / np.hypot(*(q - p)); j = i + int(round((a0 if k == 'in' else a1) / 4)); 
        if MAP == 'highway': streets.append((*((p + q) / 2), *g, np.hypot(*(q - p)) / 2 + 4, 5.2, y, y))
        else:  # the highway leans here: the first third of the way takes up the difference, so that all beside the houses is level
            r = float(f[j, 1] - 17 * f[j, 5]); m_ = p + (q - p) * (.3 if k == 'in' else .7)
            for u, v, yu, yv in ((p, m_, r, y), (m_, q, y, y)) if k == 'in' else ((p, m_, y, y), (m_, q, y, r)): u, v = (u - g * 4 if u is p else u), (v + g * 4 if v is q else v); streets.append((*((u + v) / 2), *g, np.hypot(*(v - u)) / 2, 5.2, yu, yv))
        open_.append((j % n, 11, -1))
    if MAP == 'world':  # Workshop Street behind the towers, lower down the slope: the players' custom car shops, and a way to it from both ends of Tower Street
        V, low = SHOPS['from_road'], y - SHOPS['lower']; late = [(*Q(0, V), *d, SHOPS['ends'] + 5.2, 7.2, low, low)]
        for a in (-SHOPS['ends'], SHOPS['ends']): late += [(*Q(a, (u + v) / 2), *m, (v - u) / 2, 5.2, yu, yv) for u, v, yu, yv in ((W, W + 9, y, y), (W + 9, V - 9, y, low), (V - 9, V, low, low))]
        shops = [(*Q(-150 + 60 * k + 2 * s, V + s * 41.2), low, np.arctan2(m[0] * s, m[1] * s) + np.pi) for s in (-1, 1) for k in range(6)]
    for s in (-1, 1):
        for k in range(6): mm = m * s; at = Q(-125 + 50 * k + (3.5 * s), W + s * (7 + 25.2)); found.append((*at, y, np.arctan2(mm[0], mm[1])))
else:
    r = roads['i'][-1]; q = f[r[0]:r[0] + r[1]]; found = []
    for s in (-1, 1):
        for k in range(6): i = int(np.hypot(q[:, 0] - (-960 + 96 * k + (41.5 * s)), q[:, 2] - 330).argmin()); x, y, z, dx, dz = q[i, :5]; m = np.array([-dz, dx]) * s; u = -np.array([m[1], -m[0]]); at = np.array([x, z]) + m * (q[i, 6] + 44.4) - u * 41.5; found.append((*at, y, np.arctan2(m[0], m[1]) + np.pi)); open_.append((r[0] + i, 3, s))
if MAP == 'world': streets += late
plan = KINDS[KIND](); lines = [l.split() for l in plan.out]; box = lambda w: [[float(v) for v in l[1:]] for l in lines if l[0] == w]; keep = box('keep')[0]; drives = box('drive'); towers = len(found); KEEP = {}
if MAP == 'world': yard = next([float(v) for v in l.split()[1:]] for l in KINDS['shop']().out if l.startswith('keep')); found += shops; KEEP = {tuple(s): yard for s in shops}
keep_of = lambda s: KEEP.get(tuple(s), keep)
def soft(a, b_, x): t = np.clip((x - a) / (b_ - a), 0, 1); return t * t * (3 - 2 * t)
def out_of(q, X, Z): return np.hypot(np.maximum(np.maximum(q[0] - X, X - q[1]), 0), np.maximum(np.maximum(q[2] - Z, Z - q[3]), 0))
moved = [0., 0.]
def graded(X, Z, Y, site):
    """The land round one house, in its own measure."""
    x, z, y, yaw = site; c, s = np.cos(yaw), np.sin(yaw); dx, dz = X - x, Z - z; hx, hz = dx * c - dz * s, dx * s + dz * c; h = Y - y; new = h
    if KIND == 'glass':
        lot = [keep[0], keep[1], -14, 12.2]; q = out_of(lot, hx, hz); new = np.clip(h, -.12 - .5 * np.maximum(q - 1, 0), -.12 + .45 * q)
        d = np.maximum(hz - 14, 0); side = np.maximum(np.maximum(-21 - hx, hx - 28), 0); new = np.where(hz > 12.2, np.maximum(np.minimum(np.minimum(h, new), G - .7 - .12 * d + .6 * side), -.12 - 1.3 * np.maximum(q - 1, 0) + np.where(side > 0, 0, G - .6)), new)  # the view: what stands before the garage's glass goes, the cliff itself stays as it is
        new = np.where((hx > -22.6) & (hx < 11.6) & (hz > -8.6) & (hz < 13.8), G - .35, new); on = (hx <= -22.6) & (hx > -58) & (hz > -3.3) & (hz < 7.3); t = np.clip((hx + 57) / 36, 0, 1); k = 1 / .82; t = np.where(t < .18, k * t * t / .36, np.where(t > .82, 1 - k * (1 - t) ** 2 / .36, k * (t - .09))); new = np.where(on, G * t - .3, new); new = np.where((hx > 5) & (hx < 25.6) & (hz > 7) & (hz < 15), np.minimum(new, -1.9), new)  # and the pool
    else: q = out_of(keep_of(site), hx, hz); new = np.clip(h, -.12 - .4 * np.maximum(q - 1, 0), -.12 + .35 * q)
    q = out_of(keep_of(site), hx, hz); k = soft(60, 95, q); return y + new * (1 - k) + h * k, np.minimum(1, k)
def paved(X, Z, Y):
    for x, z, dx, dz, A, B_, y0, y1 in streets: a, w = (X - x) * dx + (Z - z) * dz, (Z - z) * dx - (X - x) * dz; q = np.hypot(np.maximum(np.abs(a) - A, 0), np.maximum(np.abs(w) - B_ - 2, 0)); lvl = y0 + (y1 - y0) * np.clip(a / (2 * A) + .5, 0, 1) - .12; k = soft(40, 70, q); Y = np.clip(Y, lvl - .4 * q, lvl + .35 * q) * (1 - k) + Y * k
    return Y
from scipy.spatial import cKDTree
tree = cKDTree(f[:, [0, 2]])
def new(X, Z, Y):
    D, k = tree.query(np.stack([X.ravel(), Z.ravel()], 1), distance_upper_bound=60); D = D.reshape(X.shape); k = np.minimum(k.reshape(X.shape), n - 1); shoulder = soft(f[k, 6] + 2.2, f[k, 6] + .8, D) if KIND != 'tower' else soft(19, 16.6, D) if MAP == 'highway' else soft(16.9, 16.1, D); Y0 = Y; Y = paved(X, Z, Y); s_ = [out_of(keep_of(s), *(lambda dx, dz, c, s: (dx * c - dz * s, dx * s + dz * c))(X - s[0], Z - s[1], np.cos(s[3]), np.sin(s[3]))) for s in near_]; order = np.argsort([float(q.min()) for q in s_])[::-1] if s_ else []
    if len(s_):  # between two houses each has its half
        S = np.stack(s_); mine = S.argmin(0); G_ = np.stack([graded(X, Z, Y, s)[0] for s in near_]); w = 1 / (S + .15) ** 3; g_ = (G_ * w).sum(0) / w.sum(0); inside = S.min(0) <= 0; Y = np.where(inside, np.take_along_axis(G_, mine[None], 0)[0], g_)
    Y = Y * (1 - shoulder) + Y0 * shoulder; moved[0] = min(moved[0], float((Y - Y0).min())); moved[1] = max(moved[1], float((Y - Y0).max())); return Y
R = max(np.hypot(a, c) for q in (keep, *KEEP.values()) for a in q[:2] for c in q[2:]) + 100; g = np.arange(e) * TILE / Sq; todo = set()
for x, z, *_ in found:
    for i in range(int((x - R) // TILE), int((x + R) // TILE) + 1): todo |= {(i, j) for j in range(int((z - R) // TILE), int((z + R) // TILE) + 1)}
for x, z, dx, dz, A, *_ in streets if MAP == 'world' else []: todo |= {(int((x + dx * t + a) // TILE), int((z + dz * t + c) // TILE)) for t in np.arange(-A, A + 1, 8) for a in (-30, 0, 30) for c in (-30, 0, 30)}
inner = R - 100 + 12
for k in sorted(todo):
    X, Z = np.meshgrid(k[0] * TILE + g, k[1] * TILE + g); near_ = [s for s in found if abs(s[0] - X.mean()) < R + 46 and abs(s[1] - Z.mean()) < R + 46]
    if k not in tiles:
        if not any(abs(s[0] - X.mean()) < inner + 32 and abs(s[1] - Z.mean()) < inner + 32 for s in near_): continue
        tiles[k] = coarse(X, Z)
        for (di, dj), mine, theirs in (((-1, 0), np.s_[:, 0], np.s_[:, -1]), ((1, 0), np.s_[:, -1], np.s_[:, 0]), ((0, -1), np.s_[0], np.s_[-1]), ((0, 1), np.s_[-1], np.s_[0])):
            if (q := (k[0] + di, k[1] + dj)) in first: tiles[k][mine] = tiles[q][theirs]
    tiles[k] = new(X, Z, tiles[k])
c_ = (np.arange(N) + .5) * cell - SIZE / 2; done = np.zeros((N, N), bool)
for x, z, *_ in found:
    I, J = np.nonzero(np.abs(c_ - z) < R)[0], np.nonzero(np.abs(c_ - x) < R)[0]; X, Z = np.meshgrid(c_[J], c_[I]); near_ = [s for s in found if np.hypot(s[0] - x, s[1] - z) < 2 * R]; V = new(X, Z, C0[np.ix_(I, J)]); D = np.stack([np.hypot(X - s[0], Z - s[1]) for s in near_]); w = D.argmin(0) == [s[:2] for s in near_].index((x, z)); q = C[np.ix_(I, J)]; q[w] = V[w]; C[np.ix_(I, J)] = q
# ---- the rails open where a drive leaves the road
for i, w, s in open_:
    for k in range(-w, w + 1): j = (i + k) % n; P['b'][j, 1 if s < 0 else 2] = 0; P['f'][j, 7 if s < 0 else 8] = P['f'][j, 7 if s < 0 else 8] if MAP in ('world', 'highway') else 1e6  # a highway is paved as far as its edge says, and only a guard that stands stops a car
if MAP == 'racepark': r = roads['i'][-1]; P['f'][r[0] + 60:r[0] + r[1], 7:9] = 1e6
H[13] = 12; H[5] = len(tiles); ks = sorted(tiles); T = np.stack([tiles[k] for k in ks]); low = (T.min((1, 2)) - .01).astype('<f4'); hd = np.zeros(len(ks), dtype=head.dtype); hd['k'] = ks; hd['l'] = low; C = np.clip(np.round((C - F[1]) / F[2]), 0, 65535).astype('<u2')
open(TO, 'wb').write(struct.pack('<16i', *H) + b[64:96] + raw + P.tobytes() + things + C.tobytes() + hd.tobytes() + np.clip(np.round((T - low[:, None, None]) * 100), 0, 65535).astype('<u2').tobytes() + tail)
if MAP == 'world':  # the houses that came with the land of the maps there were
    for m, at, up in (('canyon', (5824, 15232), 0.), ('racepark', (31040, 9536), 20.)): away += [f'world {l[1]} {l[2]} {float(l[3]) + at[0] - 18048:.3f} {float(l[4]) + up:.3f} {float(l[5]) + at[1] - 10496:.3f} {l[6]}' for l in (l.split() for l in open(WHERE)) if l[0] == m and l[1] != 'street']
old = [l for l in open(WHERE).read().splitlines() if l.split()[0] != MAP] if os.path.exists(WHERE) else []
posts = []  # the lamps along the streets, where no drive and no other street runs; city_layout.py puts them there and the game's walls go by them too
if MAP == 'world':
    inn = lambda q, x, z, more: (lambda a, w: abs(a) < q[4] + more and abs(w) < q[5] + more)((x - q[0]) * q[2] + (z - q[1]) * q[3], (z - q[1]) * q[2] - (x - q[0]) * q[3]); ways = {False: drives, True: [[float(v) for v in l.split()[1:]] for l in KINDS['shop']().out if l.startswith('drive')]}
    for i, q in enumerate(streets):
        if q[5] < 6: continue
        for a in np.arange(-q[4] + 10, q[4] - 5, 30):
            for s in (-1, 1):
                x, z = q[0] + q[2] * a - q[3] * s * (q[5] - .35), q[1] + q[3] * a + q[2] * s * (q[5] - .35); hit = any(j != i and inn(o, x, z, 1.5) for j, o in enumerate(streets)) or any(w[0] - 1.5 < (x - f_[0]) * np.cos(f_[3]) - (z - f_[1]) * np.sin(f_[3]) < w[1] + 1.5 and w[2] - 1.5 < (x - f_[0]) * np.sin(f_[3]) + (z - f_[1]) * np.cos(f_[3]) < w[3] + 1.5 for f_ in found for w in ways[tuple(f_) in KEEP])
                if not hit: posts.append((x, z, q[6], -s * -q[3], -s * q[2]))
mine = [f"{MAP} {KIND if k < towers else 'shop'} {k % 12} {x:.3f} {y:.3f} {z:.3f} {np.remainder(yaw + np.pi, 2 * np.pi) - np.pi:.6f}" for k, (x, z, y, yaw) in enumerate(found)] + away + [f'{MAP} street ' + ' '.join('%.4f' % q for q in s) for s in streets] + [f'{MAP} post ' + ' '.join('%.3f' % v for v in q) for q in posts]; open(WHERE, 'w').write('\n'.join(sorted(old + mine, key=lambda l: ['canyon', 'highway', 'racepark', 'world'].index(l.split()[0]))) + '\n')
print(MAP, len(found), KIND, 'houses; dug %.1f m, filled %.1f m;' % (-moved[0], moved[1]), len(tiles) - len(first), 'new squares of land'); d_ = min(np.hypot(a[0] - c[0], a[1] - c[1]) for i, a in enumerate(found) for c in found[:i]); print('nearest two %.0f m apart' % d_)
if PICTURE:
    from PIL import Image, ImageDraw; far = [s for s in found]; tw = 460; im = Image.new('RGB', (tw * 4, tw * 3))
    def land(X, Z): Y = coarse(X, Z, np.asarray(C) * float(F[2]) + F[1]); i, j = np.floor(X / TILE).astype(int), np.floor(Z / TILE).astype(int); [Y.__setitem__(m, T[ks.index(k)][np.clip(np.round((Z[m] - k[1] * TILE) * Sq / TILE).astype(int), 0, Sq), np.clip(np.round((X[m] - k[0] * TILE) * Sq / TILE).astype(int), 0, Sq)]) for k in set(zip(i.ravel().tolist(), j.ravel().tolist())) if k in tiles for m in [(i == k[0]) & (j == k[1])]]; return Y
    for k, (x, z, y, yaw) in enumerate(far):
        a = np.linspace(-115, 115, tw); X, Z = np.meshgrid(x + a, z + a); Y = land(X, Z); gy, gx = np.gradient(Y, a[1] - a[0]); sh = np.clip(.62 - .5 * gx - .5 * gy, .1, 1.2); col = np.where((Y < 0)[..., None], (70, 110, 140), (120, 135, 90)) * sh[..., None]; D, i = tree.query(np.stack([X.ravel(), Z.ravel()], 1)); col[(D.reshape(X.shape) < f[i, 6].reshape(X.shape))] = (60, 60, 64); t = Image.fromarray(np.clip(col, 0, 255).astype('u1')); dr = ImageDraw.Draw(t); c, s = np.cos(yaw), np.sin(yaw); W_ = lambda hx, hz: tuple((np.array([hx * c + hz * s, hz * c - hx * s]) + 115) * tw / 230)
        for q in drives: dr.polygon([W_(q[0], q[2]), W_(q[1], q[2]), W_(q[1], q[3]), W_(q[0], q[3])], fill=(90, 90, 95) if q[4] >= -.1 and q[5] >= -.1 else (150, 120, 90))
        for l in lines:
            if l[0] == 'wall': X_, Z_, ux, uz, A, B_, *_ = map(float, l[1:]); dr.polygon([W_(X_ + i * A, Z_ + j * B_) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))], fill=(230, 226, 215))
        dr.text((8, 8), f'{k}  {y:.0f} m', fill='white'); im.paste(t, (tw * (k % 4), tw * (k // 4)))
    im.save(PICTURE)
