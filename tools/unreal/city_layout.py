"""Lays out the streets and houses of the canyon's town or the highway's city, from the lots export_city.mjs lists and the houses city_parts.py has built.
    python tools/unreal/city_layout.py <plain.ride> <with city.ride to write> unreal/Import/City <canyon|highway|world>        (world: the big map; its lots come from tools/world/city.py)
Writes the ground of the streets as SM_<Map>Street_*.rmesh, <map>_city.json for unreal_city.py, and the houses' walls into the map file, so that cars cannot drive through them. Metres; x east, z south, y up."""
import json, os, struct, sys, numpy as np
FROM, TO, DIR, MAP = sys.argv[1:5]; b = open(FROM, 'rb').read(); H = list(struct.unpack('<16i', b[:64])); F = struct.unpack('<8f', b[64:96]); n, L, N, Tn, Sq = H[2:7]; o = 96 + 32 * L; P = np.frombuffer(b, dtype=[('f', '<f4', 9), ('b', 'u1', 4)], count=n, offset=o); o += n * 40; so = o; o += H[7] * 24; po = o; o += H[8] * 36; C = np.frombuffer(b, '<u2', N * N, o).reshape(N, N) * float(F[2]) + F[1]; o += 2 * N * N
head = np.frombuffer(b, dtype=[('k', '<i4', 2), ('l', '<f4')], count=Tn, offset=o); o += 12 * Tn; e = Sq + 1; T = np.frombuffer(b, '<u2', Tn * e * e, o).reshape(Tn, e, e) / 100. + head['l'][:, None, None]; f = P['f']; SIZE, TILE = F[0], F[3]; k0 = head['k'].min(0) - 1; k1 = head['k'].max(0) + 2; At = np.full(tuple(k1 - k0), -1); At[tuple((head['k'] - k0).T)] = np.arange(Tn); rng = np.random.default_rng(41)
def land(x, z):
    """Heights as the car feels them."""
    x, z = np.asarray(x, 'f8'), np.asarray(z, 'f8'); c = SIZE / N; u, v = np.clip((x + SIZE / 2) / c - .5, 0, N - 1.001), np.clip((z + SIZE / 2) / c - .5, 0, N - 1.001); i, j = u.astype(int), v.astype(int); u, v = u - i, v - j; Y = (C[j, i] * (1 - u) + C[j, i + 1] * u) * (1 - v) + (C[j + 1, i] * (1 - u) + C[j + 1, i + 1] * u) * v
    a, d = np.floor(x / TILE).astype(int), np.floor(z / TILE).astype(int); ok = (a >= k0[0]) & (a < k1[0]) & (d >= k0[1]) & (d < k1[1]); t = np.where(ok, At[np.clip(a - k0[0], 0, At.shape[0] - 1), np.clip(d - k0[1], 0, At.shape[1] - 1)], -1); g = TILE / Sq; u, v = np.clip((x - a * TILE) / g, 0, Sq - 1e-6), np.clip((z - d * TILE) / g, 0, Sq - 1e-6); i, j = u.astype(int), v.astype(int); u, v = u - i, v - j; q = np.maximum(t, 0)
    return np.where(t >= 0, (T[q, j, i] * (1 - u) + T[q, j, i + 1] * u) * (1 - v) + (T[q, j + 1, i] * (1 - u) + T[q, j + 1, i + 1] * u) * v, Y)
from scipy.spatial import cKDTree
road = np.repeat(f[:, [0, 2]], 1, 0); near = cKDTree(road); half = f[:, 6]
def outside(x, z):
    """Metres from the asphalt of the closest road; the way from it; its point."""
    x, z = np.asarray(x, 'f8'), np.asarray(z, 'f8'); s, i = near.query(np.stack([x, z], -1)); d = f[i][..., [3, 4]]; w = np.stack([x - f[i, 0], z - f[i, 2]], -1); lat = w[..., 1] * d[..., 0] - w[..., 0] * d[..., 1]; lon = (w * d).sum(-1); far = np.abs(lon) > 6; return np.where(far, s, np.abs(lat)) - half[i], np.stack([-d[..., 1], d[..., 0]], -1) * np.sign(lat)[..., None], i
D = json.load(open(f'{DIR}/{MAP}_lots.json')); CITY = json.load(open(f'{DIR}/city.json'))['models']; lots = np.array(D['lots']); G = 46.; key = lambda x, z: (int(round(x / G * 1000)) , z)
x0, z0 = lots[:, 0].min(), lots[:, 1].min(); I, J = np.round((lots[:, 0] - x0) / G).astype(int), np.round((lots[:, 1] - z0) / G).astype(int); W, Z_ = I.max() + 1, J.max() + 1; town, tall, sa, sb = (np.zeros((W, Z_)) for _ in range(4)); sa[:], sb[:] = -1, -1; town[I, J], tall[I, J] = lots[:, 4], lots[:, 5]; fa = int(lots[I == 0][0, 2]); fb = int(lots[J == 0][0, 3]); on = (town > .45)
A, B = (np.arange(W) + fa) % 5, (np.arange(Z_) + fb) % 4; KERB, WALL, NEAR = 6., 10.4, 8.; WAYS = [[int(g[0]), 0, g[2]] for g in D['gates']] + D.get('ways', []); BIG = MAP in ('highway', 'world'); homely = np.zeros((W, Z_), bool)
if MAP == 'world': homely[I, J] = lots[:, 6] > 0
g_ = np.linspace(-23, 23, 9); ii, jj = np.nonzero(on); hh = land(x0 + ii[:, None, None] * G + g_[None, :, None], z0 + jj[:, None, None] * G + g_[None, None, :]); steep = np.maximum(np.abs(np.diff(hh, axis=1)).max((1, 2)), np.abs(np.diff(hh, axis=2)).max((1, 2))) / (g_[1] - g_[0]); on[ii[steep > .11], jj[steep > .11]] = False  # no streets on hillsides
for _ in range(2): on &= sum(np.roll(on, s, a) for s in (-1, 1) for a in (0, 1)) >= 2  # no lonely corners
for k in range(H[8]):  # nothing on a rest area or a station
    q = struct.unpack('<9f', b[po + 36 * k:po + 36 * k + 36]); X_, Z_2 = np.meshgrid(x0 + np.arange(W) * G, z0 + np.arange(Z_) * G, indexing='ij'); on &= np.hypot(np.maximum(np.abs(X_ - q[0]) - 23, 0), np.maximum(np.abs(Z_2 - q[1]) - 23, 0)) > max(q[5], q[6]) + 9
if H[13] and os.path.exists('unreal/Data/homes.txt'):  # nor where the players' houses stand (home_lots.py)
    sys.path.insert(0, 'tools/unreal/houses'); from plan import KINDS; X_, Z_2 = np.meshgrid(x0 + np.arange(W) * G, z0 + np.arange(Z_) * G, indexing='ij')
    for l in (l.split() for l in open('unreal/Data/homes.txt')):
        if l[0] != MAP: continue
        if l[1] == 'street': x_, z_, dx, dz, A_, B_ = map(float, l[2:8]); u_, v_ = (X_ - x_) * dx + (Z_2 - z_) * dz, (Z_2 - z_) * dx - (X_ - x_) * dz; on &= np.hypot(np.maximum(np.abs(u_) - A_, 0), np.maximum(np.abs(v_) - B_, 0)) > 34
        elif l[1] != 'post': x_, _, z_, yaw = map(float, l[3:7]); q = [float(t) for t in next(o for o in KINDS[l[1]]().out if o.startswith('keep')).split()[1:]]; u_, v_ = (X_ - x_) * np.cos(yaw) - (Z_2 - z_) * np.sin(yaw), (X_ - x_) * np.sin(yaw) + (Z_2 - z_) * np.cos(yaw); on &= np.hypot(np.maximum(np.maximum(q[0] - u_, u_ - q[1]), 0), np.maximum(np.maximum(q[2] - v_, v_ - q[3]), 0)) > 34
centre = lambda i, j: (x0 + i * G, z0 + j * G); print(MAP, int(on.sum()), 'squares of town')

# ---- the ground: streets, kerbs, pavements and yards, a sheet of quads that follows the land
soup = {}
def quads(slot, P_, N_, U_):
    P_, U_ = np.asarray(P_, 'f8').reshape(-1, 4, 3), np.asarray(U_, 'f8').reshape(-1, 4, 2); N_ = np.broadcast_to(np.asarray(N_, 'f8'), (len(P_), 3)); m = P_.mean(1); c = np.floor(m[:, 0] / 460).astype(int) * 1000 + np.floor(m[:, 1] / 368).astype(int); wrong = (np.cross(P_[:, 1] - P_[:, 0], P_[:, 2] - P_[:, 0]) * N_).sum(1) > 0; P_, U_ = P_.copy(), U_.copy(); P_[wrong] = P_[wrong][:, ::-1]; U_[wrong] = U_[wrong][:, ::-1]
    for k in np.unique(c): s = c == k; soup.setdefault(int(k), {}).setdefault(slot, []).append((P_[s], N_[s], U_[s]))
def lines(first, count, phase, every, fine):
    """Where the sheet is cut along one axis, and what each strip is: 0 street, 1 pavement, 2 yard."""
    at, kind = [], []
    for i in range(count):
        c = first + i * G; inner = [-23., -WALL, -KERB, -3., 0., 3., KERB, WALL, 23.] if phase[i] == 0 else [-23., -11.5, 0., 11.5, 23.]; cuts = []
        for a, d in zip(inner[:-1], inner[1:]): m = max(1, int(np.ceil((d - a) / fine))); cuts += list(a + (d - a) * np.arange(m) / m)
        for q in cuts: at.append(c + q); kind.append((0 if abs(q + .01) < KERB and q > -KERB - .001 else 1 if -WALL - .001 <= q < WALL - .001 else 2) if phase[i] == 0 else 2)
    return np.array(at + [first + (count - .5) * G]), np.array(kind)
X, KX = lines(x0, W, A, 5, 5.8); Z, KZ = lines(z0, Z_, B, 4, 5.8); cx, cz = np.clip(((X[:-1] + X[1:]) / 2 - x0 + 23) // G, 0, W - 1).astype(int), np.clip(((Z[:-1] + Z[1:]) / 2 - z0 + 23) // G, 0, Z_ - 1).astype(int); use = on[np.ix_(cx, cz)]; VX, VZ = np.meshgrid(X, Z, indexing='ij'); need = np.zeros(VX.shape, bool)
for a in (0, 1):
    for c in (0, 1): need[a:need.shape[0] - 1 + a, c:need.shape[1] - 1 + c] |= use
far = np.full(VX.shape, 1e3); way = np.zeros(VX.shape + (2,)); far[need], way[need], _ = outside(VX[need], VZ[need]); far[~need] = 1e3; gate = np.zeros(VX.shape, bool)
for g, ax, c in WAYS:  # where a street comes out onto a road
    M_, at_ = (VX, f[g, 2]) if ax == 0 else (VZ, f[g, 0]); s = [slice(*np.searchsorted(q, [c - 7, c + 7])) for q in (X, Z)]; s[1 - ax] = slice(*np.searchsorted((Z, X)[ax], [at_ - 60, at_ + 60])); s = tuple(s); gate[s] |= np.abs(M_[s] - c) < KERB + .01
keep = np.where(gate, .15, NEAR); corner = lambda M: np.stack([M[:-1, :-1], M[1:, :-1], M[1:, 1:], M[:-1, 1:]], -1); ok = corner(far >= keep); use &= ok.any(-1); push = need & (far < keep) & (far > -40) & ~gate; VX, VZ = VX.copy(), VZ.copy(); VX[push] += way[push][:, 0] * (keep - far)[push]; VZ[push] += way[push][:, 1] * (keep - far)[push]; use &= corner(np.where(push, 0, 1)).sum(-1) >= 1; use &= ~((corner(far) < -2).any(-1))
# Where two roads meet, two corners of a piece may be pushed away from different roads: it folds over, is drawn out to a splinter or still lies too close. Such pieces stay out.
cX, cZ = corner(VX), corner(VZ); turn_ = lambda a, b, c: (cX[..., b] - cX[..., a]) * (cZ[..., c] - cZ[..., a]) - (cZ[..., b] - cZ[..., a]) * (cX[..., c] - cX[..., a]); bent = use & corner(push).any(-1); bent &= (np.minimum.reduce([turn_(0, 1, 2), turn_(0, 2, 3), turn_(1, 2, 3), turn_(0, 1, 3)]) < -.05) | (np.maximum(turn_(0, 1, 2), 0) + np.maximum(turn_(0, 2, 3), 0) < .3); again = np.full(VX.shape, 1e3); again[push] = outside(VX[push], VZ[push])[0]; bent |= use & (corner(again) < min(keep.max(), NEAR) - 1.5).any(-1)
for a in range(4): bent |= use & corner(push).any(-1) & (np.hypot(cX[..., a] - cX[..., a - 1], cZ[..., a] - cZ[..., a - 1]) > 15)
print(int(bent.sum()), 'bent pieces left out')  # of what is drawn: the trees on the lawns are dealt out over all pieces and stay where they are
ST = np.where((KX[:, None] == 0) | (KZ[None] == 0), 0, np.where((KX[:, None] == 1) | (KZ[None] == 1), 1, 2)); LIFT = np.array([.0, .15, .13]); Y = np.zeros(VX.shape); Y[need] = land(VX[need], VZ[need]) + np.where(far[need] < 11, .03, 0); a, c = np.nonzero(use); kind = ST[a, c]; block = rng.integers(0, 3, (W // 5 + 2, Z_ // 4 + 2))[(cx[a] + fa) // 5, (cz[c] + fb) // 4]; name = np.where(kind == 0, 'Street', np.where(kind == 1, 'Walk', np.where((block == 0) | homely[cx[a], cz[c]], 'Grass', 'Lot')))
pt = lambda i, j, up: np.stack([VX[i, j], VZ[i, j], Y[i, j] + up], -1); up = LIFT[kind]; Q = np.stack([pt(a, c, up), pt(a + 1, c, up), pt(a + 1, c + 1, up), pt(a, c + 1, up)], 1); nn = np.cross(Q[:, 1] - Q[:, 0], Q[:, 3] - Q[:, 0]); nn /= np.linalg.norm(nn, axis=1, keepdims=True).clip(1e-9); nn *= np.sign(nn[:, 2:]).clip(-1, 1) + (nn[:, 2:] == 0)
for s in ('Street', 'Walk', 'Grass', 'Lot'): m = (name == s) & ~bent[a, c]; quads(s, Q[m], nn[m], Q[m][..., :2])
full = np.full((use.shape[0] + 2, use.shape[1] + 2), -.55); full[1:-1, 1:-1] = np.where(use & ~bent, LIFT[ST], -.55)  # steps: kerbs, and an apron where the sheet ends
for ax in (0, 1):
    lo, hi = (full[:-1, 1:-1], full[1:, 1:-1]) if ax == 0 else (full[1:-1, :-1], full[1:-1, 1:]); i, j = np.nonzero(np.abs(lo - hi) > .05); d0, d1 = lo[i, j], hi[i, j]; m0, m1 = np.minimum(d0, d1), np.maximum(d0, d1); i2, j2 = (i, j + 1) if ax == 0 else (i + 1, j); q = np.stack([pt(i, j, m0), pt(i2, j2, m0), pt(i2, j2, m1), pt(i, j, m1)], 1); w = np.where(d0 > d1, 1., -1.); nr = np.zeros((len(i), 3)); nr[:, ax] = w; along = np.linalg.norm(q[:, 1] - q[:, 0], axis=1); z_ = np.zeros(len(i)); quads('Kerb', q, nr, np.stack([np.stack([z_, z_], -1), np.stack([along, z_], -1), np.stack([along, m0 - m1], -1), np.stack([z_, m0 - m1], -1)], 1))
# The streets in front of the players' towers and shops (home_lots.py): asphalt, pavements flush with it where a drive may cross, a yellow double line, lamps. The lots' own drives lie a little higher
OWN = [l.split() for l in open('unreal/Data/homes.txt')] if H[13] and os.path.exists('unreal/Data/homes.txt') else []; own = [tuple(map(float, l[2:])) for l in OWN if l[:2] == [MAP, 'street']]; own_posts = [tuple(map(float, l[2:])) for l in OWN if l[:2] == [MAP, 'post']]
for i, (x_, z_, dx, dz, A_, B_, h0, h1) in enumerate(own):
    m = max(1, int(np.ceil(2 * A_ / 3))); cut = np.linspace(-A_, A_, m + 1); edge = B_ - 1.8 if B_ > 6 else B_; strips = [('Lot', -edge, edge, -.02)] + ([('Walk', s * edge, s * B_, -.018) for s in (-1, 1)] if B_ > 6 else []) + [('Yellow', s * .1, s * .22, -.014) for s in (-1, 1)]
    for a0, a1 in zip(cut[:-1], cut[1:]):
        mid = (a0 + a1) / 2; hit = lambda w, more: any(j != i and abs((x_ + dx * mid - dz * w - q[0]) * q[2] + (z_ + dz * mid + dx * w - q[1]) * q[3]) < q[4] + more and abs((z_ + dz * mid + dx * w - q[1]) * q[2] - (x_ + dx * mid - dz * w - q[0]) * q[3]) < min(q[5], 5.4) + more for j, q in enumerate(own))
        for slot, w0, w1, up_ in strips:
            if slot != 'Lot' and hit((w0 + w1) / 2, 1.5 if slot == 'Yellow' else .8): continue
            h_ = lambda a: h0 + (h1 - h0) * (a / (2 * A_) + .5) + up_ - (.0015 * (i % 4) if slot == 'Lot' else 0); quads(slot, [[(x_ + dx * a - dz * w, z_ + dz * a + dx * w, h_(a)) for a, w in ((a0, w0), (a1, w0), (a1, w1), (a0, w1))]], (0, 0, 1), [[(a, w) for a, w in ((a0, w0), (a1, w0), (a1, w1), (a0, w1))]])
# What stands on the pavements. The lines and crossings are in the streets' material, which knows where they run.
isn = lambda x, z: on[np.clip(((np.asarray(x) - x0 + 23) // G).astype(int), 0, W - 1), np.clip(((np.asarray(z) - z0 + 23) // G).astype(int), 0, Z_ - 1)]
xs, zs = x0 + np.nonzero(A == 0)[0] * G, z0 + np.nonzero(B == 0)[0] * G; props = []; cross = [(x, z) for x in xs for z in zs if isn(x, z) and outside(x, z)[0] > 26]
def clear(x, z, m=NEAR + 1): x, z = np.asarray(x, 'f8'), np.asarray(z, 'f8'); return isn(x, z) & (outside(x, z)[0] > m)
for lineof, along, ax in ((xs, Z, 0), (zs, X, 1)):
    others = zs if ax == 0 else xs
    for c in lineof:
        for s in (-1, 1):  # lamps, trees and what else stands on a pavement
            t = np.arange(along[0] + 9 + 7 * s, along[-1], 27.); t = t[np.min(np.abs(t[:, None] - others[None]), 1) > 12]; e_ = s * (KERB + .75); x, z = (np.full(len(t), c + e_), t) if ax == 0 else (t, np.full(len(t), c + e_)); m = clear(x, z); turn = (180 if s > 0 else 0) if ax == 0 else (270 if s > 0 else 90); [props.append(('StreetLamp', px, pz, turn)) for px, pz in zip(x[m], z[m])]
            t = np.arange(along[0] + 22 + 5 * s, along[-1], 27.) + rng.uniform(-3, 3, len(np.arange(along[0] + 22 + 5 * s, along[-1], 27.))); t = t[np.min(np.abs(t[:, None] - others[None]), 1) > 16]; x, z = (np.full(len(t), c + e_), t) if ax == 0 else (t, np.full(len(t), c + e_)); m = clear(x, z); r = rng.random(len(t)); [props.append((('Hydrant' if q < .13 else 'Bin' if q < .4 else 'Bench' if q < .55 else 'Planter'), px, pz, turn)) for px, pz, q in zip(x[m], z[m], r[m]) if q < .86]
for x, z in cross:
    if tall[int((x - x0 + 23) // G), int((z - z0 + 23) // G)] > .05: [props.append(('TrafficGo' if t % 180 else 'TrafficLight', x + i * (KERB + .8), z + j * (KERB + .8), t)) for i, j, t in ((-1, -1, 180), (1, 1, 0), (1, -1, 270), (-1, 1, 90)) if clear(x + i * 6.8, z + j * 6.8)]

# ---- houses along every street, side by side, their fronts to it
kinds = {'Low': [], 'Mid': [], 'High': [], 'Home': []}; [kinds[next(k for k in kinds if m['file'].startswith('SM_City_' + k))].append(i) for i, m in enumerate(CITY)]; put, solids = [], []
def row(x, z, dx, dz, L, turn):
    """Fills L metres of building line from x, z on; dx, dz: which way it runs."""
    t = 0.; last = -1; run = []; ix, iz = -np.sin(np.radians(turn)) * 0 + np.cos(np.radians(turn)), np.sin(np.radians(turn))
    def wall():
        # Houses that touch are one smooth wall to the street, so that nothing catches where two meet; the deeper ones reach on behind it.
        if not run: return
        a, e, d_ = run[0][0], run[-1][1], min(r[2] for r in run); u = np.cos(np.radians(turn)), np.sin(np.radians(turn)); solids.append((x + dx * (a + e) / 2 + ix * d_ / 2, z + dz * (a + e) / 2 + iz * d_ / 2, *u, d_ / 2 + .15, (e - a) / 2 + .1))
        for b0, b1, d1 in run:
            if d1 > d_ + .05: solids.append((x + dx * (b0 + b1) / 2 + ix * d1 / 2, z + dz * (b0 + b1) / 2 + iz * d1 / 2, *u, d1 / 2 + .15, (b1 - b0) / 2 + .1))
        run.clear()
    while t < L - 12:
        px, pz = x + dx * (t + 12), z + dz * (t + 12); i, j = int(np.clip((px - x0 + 23) // G, 0, W - 1)), int(np.clip((pz - z0 + 23) // G, 0, Z_ - 1)); c = tall[i, j]; r = rng.random(); k = 'High' if c > .25 and r < .10 + c * .62 else 'Mid' if r < (.22 + c if c > .02 else .10) + (.35 if c > .25 else 0) else 'Low'; fits = [q for q in kinds[k] if CITY[q]['w'] <= L - t and q != last and (c > .06 or CITY[q]['floors'] < 6 or k != 'Low' or rng.random() < .3)] or [q for q in kinds['Low'] if CITY[q]['w'] <= L - t]
        if not fits: break
        q = int(rng.choice(fits)); last = q; w, d = CITY[q]['w'], CITY[q]['d']; t += 0 if k == 'Low' and rng.random() < .75 else rng.uniform(1.5, 5.); mx, mz = x + dx * (t + w / 2) + ix * d / 2, z + dz * (t + w / 2) + iz * d / 2; u = [(mx + s * dx * w / 2 + v * ix * d / 2, mz + s * dz * w / 2 + v * iz * d / 2) for s in (-1, 1) for v in (-1, 0, 1)]; ux, uz = np.array(u).T; t += w
        if t > L + 1: break
        if not (isn(ux, uz).all() and (outside(ux, uz)[0] > 13).all()): continue
        if rng.random() < .07: continue  # a gap: a yard, a car park
        put.append((q, mx, mz, float(np.max(land(ux[[0, 3]], uz[[0, 3]]))) + .15, turn))
        if run and t - w - run[-1][1] > .6: wall()
        run.append((t - w, t, d))
    wall()
yard, HS = [], 6.8  # drives and garden paths; how far a family house stands behind the pavement
def strip(slot, p, i_, e_, u0, u1, vs, hs):
    """A paved strip across the front garden, from v to v at the heights hs."""
    c_ = lambda u, v, h: (p[0] + i_[0] * v + e_[0] * u, p[1] + i_[1] * v + e_[1] * u, h); quads(slot, [[c_(u0, v0, h0), c_(u1, v0, h0), c_(u1, v1, h1), c_(u0, v1, h1)] for v0, v1, h0, h1 in zip(vs[:-1], vs[1:], hs[:-1], hs[1:])], (0, 0, 1), [[(u0, v0), (u1, v0), (u1, v1), (u0, v1)] for v0, v1 in zip(vs[:-1], vs[1:])])
    for u in (u0, u1): s_ = np.sign(u - (u0 + u1) / 2); quads(slot, [[c_(u, v0, h0), c_(u, v1, h1), c_(u, v1, h1 - (.12 if slot == 'Walk' else 1.2)), c_(u, v0, h0 - .12)] for v0, v1, h0, h1 in zip(vs[:-1], vs[1:], hs[:-1], hs[1:])], (e_[0] * s_, e_[1] * s_, 0), [[(v0, 0), (v1, 0), (v1, .1), (v0, .1)] for v0, v1 in zip(vs[:-1], vs[1:])])
def homes(x, z, dx, dz, L, turn):
    """Family houses along L metres of building line, each on a lot of its own: a drive to its garage, a path to its door, a mailbox, shrubs along its front, a fenced back garden, now and then a pool."""
    t = rng.uniform(1, 4); last = -1; a = np.radians(turn); i_, e_ = (np.cos(a), np.sin(a)), (-np.sin(a), np.cos(a)); T_ = lambda *q: tuple(round(float(v), 3) for v in q)
    while True:
        q = int(rng.choice([k for k in kinds['Home'] if k != last])); M = CITY[q]; lw = M['w'] + rng.uniform(5.5, 9.); last = q
        if t + lw > L: break
        t0 = t
        p = (x + dx * (t + lw / 2), z + dz * (t + lw / 2)); t += lw; at = lambda u, v: (p[0] + i_[0] * v + e_[0] * u, p[1] + i_[1] * v + e_[1] * u); g_ = lambda u, v: land(*at(u, v)); mid = HS - M['front']; back = mid + M['d'] / 2; deep = 35.; w2 = lw / 2; du, dv, dw = M['drive']; gv = HS + dv
        U_, V_ = np.meshgrid([-w2, 0, w2], [-3., 6., 14., 24., deep]); X_, Z_2 = at(U_, V_)
        if not isn(X_, Z_2).all() or outside(X_, Z_2)[0].min() < 13: t = t0 + 5; continue
        y = float(g_(du, gv - .4)) + .15; U_, V_ = np.meshgrid(np.linspace(-M['w'] / 2, M['w'] / 2, 5), np.linspace(HS, back, 4)); h_ = g_(U_, V_) + .13
        y0 = y; y = max(y, float(h_.max()) - .22)  # a lot that rises: the drive climbs to it
        if y > y0 + 1. or h_.min() < y - 1.35: t = t0 + 5; continue
        put.append((q, *at(0, mid), y, turn)); f0 = M['front']; c_ = (M['d'] / 2 + f0) / 2; solids.append((*at(0, mid + c_), *i_, (M['d'] / 2 - f0) / 2, M['w'] / 2))
        vs = np.r_[-(WALL - KERB), -(WALL - KERB) + .7, np.linspace(-2.2, gv, 6)]; hs = np.r_[float(g_(du, vs[0])) + .02, g_(du, vs[1:]) + .175]; hs[-1] = y + .02; hs[-3] += (y - y0) * .33; hs[-2] += (y - y0) * .8; strip('Drive', p, i_, e_, du - dw / 2 - .25, du + dw / 2 + .25, vs, hs); solid_ = lambda u, v, A_, B_, ax=i_: solids.append((*at(u, v), *ax, A_, B_))
        vs = np.linspace(0, HS - .6 if M['front'] < -M['d'] / 2 - 1 else mid - M['d'] / 2 - 1.8, 5); strip('Walk', p, i_, e_, M['door'] - .6, M['door'] + .6, vs, g_(M['door'], vs) + .165); thing = lambda name, u, v, more=0.: props.append((name, *at(u, v), (turn + more) % 360))
        s_ = -1 if du > M['door'] else 1; mu = du + s_ * (dw / 2 + .9); thing('Mailbox', mu, -(WALL - KERB) + .55)
        for u in np.arange(-M['w'] / 2 + .6, M['w'] / 2 - .5, 1.05):  # shrubs at the foot of the house
            if abs(u - M['door']) > 1.7 and abs(u - du) > dw / 2 + .9 and rng.random() < .8: gx, gz = at(u, HS - .55); yard.append([3 + int(rng.integers(0, 4)), *T_(gx, float(land(gx, gz)) + .1, gz), round(float(rng.uniform(0, 360)), 1), round(float(rng.uniform(.55, .85)), 3)])
        if rng.random() < .7: u = rng.uniform(1.5, w2 - 1.) * s_; u = u if abs(u - M['door']) > 2 else u + 2.4 * s_; gx, gz = at(np.clip(u, -w2 + 1, w2 - 1), 2.6); abs(u - du) > dw / 2 + 1.6 and (yard.append([int(rng.integers(0, 3)), *T_(gx, float(land(gx, gz)) + .1, gz), round(float(rng.uniform(0, 360)), 1), round(float(rng.uniform(.34, .5)), 3)]), solids.append((gx, gz, 1., 0., .16, .16)))
        r = rng.random()
        if r < .16: n_ = int((lw - 1) / 2.4); [thing('HomePicket', u, .5) for u in (np.arange(n_) - (n_ - 1) / 2) * 2.4 if abs(u - du) > dw / 2 + 1.5 and abs(u - M['door']) > 1.9]
        if rng.random() < .75:  # a fence of boards round the garden behind
            n_ = int((deep - back + 3) / 2.4); v0 = back - 3.; m_ = int(lw / 2.4); [thing('HomeFence', e * (w2 - .15), v0 + 1.2 + k * 2.4, 90. * e) for e in (-1, 1) for k in range(n_)]; [solid_(e * (w2 - .15), v0 + n_ * 1.2, n_ * 1.2, .06) for e in (-1, 1)]; [thing('HomeFence', (k - (m_ - 1) / 2) * 2.4, v0 + n_ * 2.4, 180) for k in range(m_)]; solid_(0, v0 + n_ * 2.4, .06, w2)
            for e in (-1, 1): k_ = int((w2 - M['w'] / 2) / 2.4 + .5); [thing('HomeFence', e * (w2 - 1.2 - k * 2.4), v0) for k in range(k_)]
        if lw > 21 and rng.random() < .28 and abs(np.ptp(g_(np.array([-4., 4., -4., 4.]), back + np.array([5., 5., 13., 13.])))) < .5: thing('HomePool', 0, back + 9.2, 90); solid_(0, back + 9.2, 3.6, 5.7)
        if rng.random() < .2: thing('HomeBasket', du - s_ * (dw / 2 + 1.), gv - 5., 90. * s_)
        if rng.random() < .5:  # somebody is home
            for c in ([-1.25, 1.25] if dw > 4 and rng.random() < .4 else [rng.choice([-1.2, 1.2]) if dw > 4 else 0.]):
                k = str(rng.choice(body, p=odds)); L_, W_ = CARS[k]['length'], CARS[k]['width']; yaw = turn + (180 if rng.random() < .3 else 0) + rng.normal(0, 1.); b_ = np.radians(yaw); w = L_ * .3; v = gv - L_ / 2 - .9; px, pz = at(du + c, v); sg = 1 if abs(yaw - turn) < 90 else -1; h0, h1 = np.interp([v - w, v + w], np.r_[-3.7, np.linspace(-2.2, gv, 6)], hs[1:]); parked.append([k, *T_(px, (h0 + h1) / 2, pz), round(yaw, 2), round(float(np.degrees(np.arctan2((h1 - h0) * sg, 2 * w))), 2), 0.]); solids.append((px, pz, np.cos(b_), np.sin(b_), L_ / 2, W_ / 2))
CARS = {m['file'][7:]: m for m in json.load(open(f'{DIR}/cars.json'))['models']}; share = dict(compact=8, coupe=7, hatch=11, minivan=7, offroad=6, pickup=10, sedan=20, sport=4, suv=13, wagon=7, van=4, taxi=3, service=1); parked = []; body = list(share); odds = np.array([share[k] for k in body], float); odds /= odds.sum()
for sx in np.r_[xs[0] - 230, xs]:
    for sz in np.r_[zs[0] - 184, zs]:
        if not isn(np.array([sx + 40, sx + 115, sx + 190] * 2), np.array([sz + 40] * 3 + [sz + 144] * 3)).any(): continue
        if homely[np.clip(((np.array([sx + 40, sx + 115, sx + 190]) - x0 + 23) // G).astype(int), 0, W - 1), int(np.clip((sz + 92 - z0 + 23) // G, 0, Z_ - 1))].sum() >= 2: [homes(*q) for q in ((sx + WALL, sz + WALL + .5, 0, 1, 184 - 2 * WALL - 1, 0), (sx + 230 - WALL, sz + WALL + .5, 0, 1, 184 - 2 * WALL - 1, 180), (sx + 47, sz + WALL, 1, 0, 230 - 94, 90), (sx + 47, sz + 184 - WALL, 1, 0, 230 - 94, 270))]; continue
        row(sx + WALL, sz + WALL + .5, 0, 1, 184 - 2 * WALL - 1, 0); row(sx + 230 - WALL, sz + WALL + .5, 0, 1, 184 - 2 * WALL - 1, 180); row(sx + 47, sz + WALL, 1, 0, 230 - 94, 90); row(sx + 47, sz + 184 - WALL, 1, 0, 230 - 94, 270)
# ---- cars parked along the kerbs, on the side their lane runs, leaning with the street; beside the highway only where one can see them
for lineof, along, ax in ((xs, Z, 0), (zs, X, 1)):
    others = zs if ax == 0 else xs
    for c in lineof:
        for s in (-1, 1):
            t = np.arange(along[0] + 3, along[-1], 6.3); t = t[(np.min(np.abs(t[:, None] - others[None]), 1) > 19) & (rng.random(len(t)) < .30)]; t = t + rng.uniform(-.5, .5, len(t)); e_ = np.full(len(t), c + s * (KERB - 1.22)) + rng.normal(0, .06, len(t)); x, z = (e_, t) if ax == 0 else (t, e_); m = clear(x, z, 14)
            if BIG: m &= outside(x, z)[0] < 420
            for px, pz in zip(x[m], z[m]):
                k = str(rng.choice(body, p=odds)); L_, W_ = CARS[k]['length'], CARS[k]['width']; yaw = ((270 if s > 0 else 90) if ax == 0 else (0 if s > 0 else 180)) + rng.normal(0, .8); a = np.radians(yaw); d, r_ = np.array([np.cos(a), np.sin(a)]), np.array([-np.sin(a), np.cos(a)]); w = L_ * .3; h = land(px + np.array([d[0], -d[0], 0, 0]) * w + np.array([0, 0, r_[0], -r_[0]]) * .8, pz + np.array([d[1], -d[1], 0, 0]) * w + np.array([0, 0, r_[1], -r_[1]]) * .8)
                parked.append([k, round(float(px), 3), round(float(h.mean()), 3), round(float(pz), 3), round(yaw, 2), round(float(np.degrees(np.arctan2(h[0] - h[1], 2 * w))), 2), round(float(-np.degrees(np.arctan2(h[2] - h[3], 1.6))), 2)]); solids.append((px, pz, d[0], d[1], L_ / 2, W_ / 2))
if BIG: props = [p for p in props if outside(p[1], p[2])[0] < 420]
props += [('StreetLamp', x, z, float(np.degrees(np.arctan2(lz, lx))), y) for x, z, y, lx, lz in own_posts]
# ---- the highway's rest area: a shop with a lit terrace, rows of bays, tall lamps, and people's cars. u runs along the road, v away from it, from the middle of the paving
photos, lights = {}, []
def rest(q, name='Bayside', second=None):
    x_, z_, dx, dz, h, r, _, side, _ = q; n_ = np.array([-dz, dx]) * side; at = lambda u, v: (x_ + dx * u + n_[0] * v, z_ + dz * u + n_[1] * v); way = float(np.degrees(np.arctan2(n_[1], n_[0]))); g_ = np.random.default_rng(5)
    def put_(name, u, v, turn=0., up=0., solid=None):
        px, pz = at(u, v); props.append((name, px, pz, way + turn, h + up))
        if solid: a = np.radians(way + turn); solids.append((px, pz, np.cos(a), np.sin(a), *solid))
    def lamp(u, v, up, power, reach): px, pz = at(u, v); lights.append([round(px, 2), round(h + up, 2), round(pz, 2), power, reach])
    put_('RestHouse', 0, 53, 0, 0, (7.2, 18.2)); [put_(f'Vending{k % 3}', -16.6 + k * 1.12, 45.4, 0, .15, (.4, .5)) for k in range(6)]; [put_('Bench', u, 41.2, 180, .15) for u in (-6, 1.5, 9, 15)]; [put_('Planter', u, 40.6, 90, .15, (1., .5)) for u in (-21, -10, 5.2, 12, 21)]; [put_('Bin', u, 45.2, 0, .15) for u in (-9.6, 10.5)]; put_('Hydrant', 23.2, 44, 180, 0)
    for v0, ends in ((36.3, 1), (21.2, 0), (15.8, 0), (.7, 0), (-4.7, 0)):  # rows of bays; cars back to back in the double ones
        m = 13 if abs(v0) > 30 else 17
        for k in range(-m, m + 1): put_('Bay', k * 3., v0, 0, .004)
        for k in range(-m, m):
            if g_.random() < (.30 if v0 > 10 else .12) and not (v0 > 30 and -4 < k < 5):
                kind_ = str(g_.choice(['sport', 'coupe', 'sedan', 'hatch', 'wagon', 'offroad', 'suv'], p=[.32, .24, .18, .1, .06, .05, .05])); u, v = k * 3. + 1.5 + g_.normal(0, .08), v0 + g_.normal(0, .15); px, pz = at(u, v); yaw = way + (180 if g_.random() < .5 else 0) + g_.normal(0, 1.2); a = np.radians(yaw); L_, W_ = CARS[kind_]['length'], CARS[kind_]['width']; parked.append([kind_, round(px, 3), round(h, 3), round(pz, 3), round(yaw, 2), 0., 0.]); solids.append((px, pz, np.cos(a), np.sin(a), L_ / 2, W_ / 2))
    for v0 in (18.5, -2.0):
        for u in (-42, -21, 0, 21, 42): put_('LotLamp', u + 3 * (v0 > 0), v0, 90, 0, (.42, .42)); [lamp(u + 3 * (v0 > 0), v0 + e * 1.9, 9.7, 1., 26.) for e in (-1, 1)]
    [lamp(u, 43.5, 4.2, .35, 11.) for u in (-15, -9, -3, 3, 9, 15)]; lamp(-13.8, 44.3, 1.5, .10, 6.)
    in_ = lambda u, v: False  # the casino's forecourt beside it (casino_lot.py)
    if second:
        w_ = np.array(second[:2]) - (x_, z_); cu, cv, A_, D_ = float(w_ @ (dx, dz)), float(w_ @ n_), second[5], second[6]; in_ = lambda u, v: np.hypot(max(abs(u - cu) - (A_ - D_), 0), v - cv) < D_ + .3
        for v0 in (3.5, -1.9, -17., -22.4):
            for e in (-1, 1):
                for k in range(3, 14): put_('Bay', cu + e * k * 3., cv + v0, 0, .004)
                for k in range(4, 13):
                    if g_.random() < (.12 if v0 > 0 else .26) and not 6 <= k <= 9:  # the first row is left to friends; those four of every row to the valet (Net/Valet), who drives straight through
                        kind_ = str(g_.choice(['sport', 'coupe', 'sedan', 'suv'], p=[.45, .3, .15, .1])); px, pz = at(cu + e * (k * 3. + 1.5) + g_.normal(0, .08), cv + v0 + g_.normal(0, .15)); yaw = way + (180 if g_.random() < .5 else 0) + g_.normal(0, 1.); a = np.radians(yaw); L_, W_ = CARS[kind_]['length'], CARS[kind_]['width']; parked.append([kind_, round(px, 3), round(h, 3), round(pz, 3), round(yaw, 2), 0., 0.]); solids.append((px, pz, np.cos(a), np.sin(a), L_ / 2, W_ / 2))
        for v0 in (.8, -19.7):
            for u in (-33, -15, 15, 33): put_('LotLamp', cu + u, cv + v0, 90, 0, (.42, .42)); [lamp(cu + u, cv + v0 + e * 1.9, 9.7, 1., 26.) for e in (-1, 1)]
        for k in range(round((4 * (A_ - D_) + 2 * np.pi * (D_ + .2)) / 4.)):  # its own guard rail
            t = k * 4.; L_ = 2 * (A_ - D_); B_ = np.pi * (D_ + .2); q_ = t % (L_ + B_); e = 1 if t < L_ + B_ else -1; a = max(q_ - L_, 0) / (D_ + .2); u, v = cu + e * (min(q_, L_) - L_ / 2 + (D_ + .2) * np.sin(a)), cv + e * (D_ + .2) * np.cos(a); px, pz = at(u, v)
            if outside(px, pz)[0] > 1.6 and np.hypot(u, v) > 80.5: put_('PadRail', u, v, -side * np.degrees(a + (0 if e > 0 else np.pi)))
    for k in range(126):  # a guard rail round it all, open towards the road
        a = 2 * np.pi * k / 126; u, v = 80.2 * np.sin(a), 80.2 * np.cos(a); px, pz = at(u, v)
        if outside(px, pz)[0] > 1.6 and not in_(u, v): put_('PadRail', u, v, -side * np.degrees(a))
    def photo(name, car, face, eye, look): a = np.radians(way - side * face); (px, pz), (ex, ez), (lx, lz) = at(*car), at(*eye[:2]), at(*look[:2]); photos[name] = dict(park=[px, pz, float(np.arctan2(-np.cos(a), -np.sin(a)))], eye=[ex, ez, h + eye[2], lx, lz, h + look[2]])
    if second: photo('Casino', (cu - 3., cv + 9.5), 90, (cu - 19., cv - 5., 1.3), (cu + 3., cv + 20., 3.6))
    photo(name + ' Rest Area', (1.5, 31.5), 78, (-7.6, 22.0, 1.15), (4.0, 40, 2.3)); name == 'Bayside' and photo('Bayside Skyline', (24, -30), 60, (33.5, -36.5, 1.1), (-6, -22, 4.6))
if BIG:
    yards = [struct.unpack('<9f', b[po + 36 * k:po + 36 * k + 36]) for k in range(H[8])]; rests = [q for q in yards if q[5] == q[6] == 80]; list_ = f'{DIR}/../StopParts/{MAP}_stops.json'; names = ['Bayside', 'Race Park', 'West Hills', 'Lakeside', 'Mountain View']  # in the order of tools/world/stops.py
    for name_, q in zip(names, rests): rest(q, name_, next((c for c in yards if (c[5], c[6]) == (58, 46) and np.hypot(c[0] - q[0], c[1] - q[1]) < 200), None))
    was = json.load(open(list_)) if MAP == 'world' else dict(things=[], photos={}); was['photos'].update(photos); json.dump(was, open(list_, 'w'), **(dict(indent=0) if MAP == 'world' else {}))
# ---- what grows on the lawns: pines with room to stand, and shrubs in groups
green = []
def grow():
    g = np.random.default_rng(77); at = Q[name == 'Grass'].mean(1); n = len(at); boxes = np.array(solids, 'f8').reshape(-1, 6); tree_ = cKDTree(boxes[:, :2])
    def free(x, z, room):
        ok_ = np.ones(len(x), bool); hit = tree_.query_ball_point(np.stack([x, z], -1), room + 26)
        for i, h in enumerate(hit):
            if h: w = np.array([x[i], z[i]]) - boxes[h, :2]; u = boxes[h, 2:4]; ok_[i] = not ((np.abs((w * u).sum(-1)) < boxes[h, 4] + room) & (np.abs(w[:, 0] * -u[:, 1] + w[:, 1] * u[:, 0]) < boxes[h, 5] + room)).any()
        return ok_
    wood = np.array([heap_(p[0] / 90, p[1] / 90) for p in at]) if n else np.zeros(0); some = g.random(n) < (.028 + .10 * (wood > .55)) * BIG; x, z = at[some, 0] + g.uniform(-2.4, 2.4, some.sum()), at[some, 1] + g.uniform(-2.4, 2.4, some.sum()); m = free(x, z, 2.6) & (outside(x, z)[0] > 12); x, z = x[m], z[m]
    for a_, c_, y in zip(x, z, land(x, z)): green.append([int(g.integers(0, 3)), round(float(a_), 2), round(float(y) + .1, 3), round(float(c_), 2), round(float(g.uniform(0, 360)), 1), round(float(g.uniform(.42, .74)), 3)]); solids.append((float(a_), float(c_), 1., 0., .16, .16))
    some = np.nonzero(g.random(n) < .045)[0]; k_ = np.repeat(some, g.integers(2, 6, len(some))); x, z = at[k_, 0] + g.normal(0, 1.5, len(k_)), at[k_, 1] + g.normal(0, 1.5, len(k_)); m = free(x, z, .7) & (outside(x, z)[0] > 10) & (np.abs(x - at[k_, 0]) < 2.6) & (np.abs(z - at[k_, 1]) < 2.6); x, z = x[m], z[m]
    for a_, c_, y in zip(x, z, land(x, z)): green.append([3 + int(g.integers(0, 4)), round(float(a_), 2), round(float(y) + .1, 3), round(float(c_), 2), round(float(g.uniform(0, 360)), 1), round(float(g.uniform(.7, 1.25)), 3)])
def heap_(x, z):
    """A smooth number between 0 and 1 that says where trees stand close."""
    i, j = np.floor(x), np.floor(z); u, v = x - i, z - j; r = lambda a, c: np.modf(np.abs(np.sin(a * 127.1 + c * 311.7) * 43758.5))[0]; u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v); return (r(i, j) * (1 - u) + r(i + 1, j) * u) * (1 - v) + (r(i, j + 1) * (1 - u) + r(i + 1, j + 1) * u) * v
grow(); green += yard; listed = []
for k, slots in soup.items():
    mid = np.array([(k // 1000) * 460 + 230., 0, 0]) if 0 else None; ps = [(s, np.concatenate([q[0] for q in v]), np.concatenate([q[1] for q in v]), np.concatenate([q[2] for q in v])) for s, v in slots.items()]; o_ = np.array([*np.round(ps[0][1].reshape(-1, 3)[:, :2].mean(0) / 64) * 64, 0.]); V = np.concatenate([np.c_[(p - o_).reshape(-1, 3), np.repeat(q, 4, 0), (u - (o_[:2] if s != 'Kerb' else 0)).reshape(-1, 2)] for s, p, q, u in ps]).astype('<f4'); I_ = []; base = 0
    for s, p, q, u in ps: r = base + np.arange(len(p))[:, None] * 4; I_.append(np.concatenate([r + [0, 1, 2], r + [0, 2, 3]], 1)); base += len(p) * 4
    nm = f'{MAP.title()}Street_{len(listed)}'; listed.append(dict(file='SM_' + nm, slots=[s for s, *_ in ps], at=[float(v) for v in o_]))
    data = b'RMSH' + struct.pack('<2i', len(V), len(ps)) + b''.join(s.encode().ljust(64, b'\0') + struct.pack('<i', len(p) * 6) for s, p, *_ in ps) + V.tobytes() + np.concatenate(I_).astype('<i4').tobytes(); path = f'{DIR}/SM_{nm}.rmesh'
    if not os.path.exists(path) or open(path, 'rb').read() != data: open(path, 'wb').write(data)
used = sorted({p[0] for p in put}); json.dump(dict(cross=[float(xs[0]), float(zs[0])], streets=listed, houses=[CITY[q]['file'] for q in used], put=[[used.index(q), *(round(float(v), 3) for v in r)] for q, *r in put], cars=parked, green=green, lamps=lights, props=[[a_, round(float(x), 2), round(float(y[0]) if y else float(land(x, z)) + .15, 3), round(float(z), 2), t] for a_, x, z, t, *y in props]), open(f'{DIR}/{MAP}_city.json', 'w'))
assert H[9] == H[10] == 0, 'this file has a town already'; S_ = np.array(solids, '<f4').reshape(-1, 6); H[7] += len(S_); H[9], H[10] = int(W), int(Z_); open(f'{DIR}/{MAP}_origins.txt', 'w').write('\n'.join('%g %g' % tuple(q['at'][:2]) for q in listed)); P = P.copy(); [P['b'].__setitem__((slice(max(0, g - 4), g + 5), slice(1, 3)), 0) for g, *_ in WAYS if MAP == 'world']  # no rail across the end of a street
open(TO, 'wb').write(struct.pack('<16i', *H) + b[64:96 + 32 * L] + P.tobytes() + b[so:po] + S_.tobytes() + b[po:] + struct.pack('<3f', x0 - 23, z0 - 23, G) + (on * (1 + 2 * (A[:, None] == 0) + 4 * (B[None] == 0))).T.astype('u1').tobytes()); import collections; print(len(put), 'houses', dict(collections.Counter(CITY[p[0]]['file'][8:11] for p in put)), len(props), 'things on the pavements', len(parked), 'cars', sum(q[0] < 3 for q in green), 'trees and', sum(q[0] > 2 for q in green), 'shrubs on the lawns', len(cross), 'crossings', len(listed), 'pieces of street,', sum(len(p) * 2 for v in soup.values() for s in v.values() for p, *_ in s), 'triangles')
