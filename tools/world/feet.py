"""Gives everything that stands beside a road or round a parking place ground under its feet. Where two pieces of land made by different scripts met, some of it had fallen away: the wall of Bluff Point hung five metres up in the air, and the rail of Lookout Road stood over a hole of eight.
    python tools/world/feet.py <world.ride, read and written again> <world_stops.json, the same>
Only ever raises land, and never over a road. What is in order already is left as it is, to the centimetre, so it may run twice."""
import json, os, struct, sys, numpy as np
from scipy.spatial import cKDTree
FILE, LIST = sys.argv[1:3]; b = bytearray(open(FILE, 'rb').read()); H = struct.unpack('<16i', b[:64]); F = struct.unpack('<8f', b[64:96]); n, L, N, Tn, Sq = H[2:7]; o = 96 + 32 * L; e = Sq + 1; SIZE = F[0]; g = F[3] / Sq
P = np.frombuffer(bytes(b), dtype=[('f', '<f4', 9), ('b', 'u1', 4)], count=n, offset=o); f = P['f'].astype(float); kind, guard = P['b'][:, 0], P['b'][:, 1:3]; o += n * 40; o += H[7] * 24
Y = np.frombuffer(bytes(b), '<f4', H[8] * 9, o).reshape(-1, 9).astype(float); o += H[8] * 36; co = o; C = np.frombuffer(bytes(b), '<u2', N * N, o).reshape(N, N).copy(); o += 2 * N * N; head = np.frombuffer(bytes(b), dtype=[('k', '<i4', 2), ('l', '<f4')], count=Tn, offset=o); o += 12 * Tn; to = o
T = np.frombuffer(bytes(b), '<u2', Tn * e * e, o).reshape(Tn, e, e).copy(); at = {tuple(k): i for i, k in enumerate(head['k'])}
def land(x, z):
    i, j = np.floor(x / F[3]).astype(int), np.floor(z / F[3]).astype(int); u, v = (x - i * F[3]) / g, (z - j * F[3]) / g; a, c = np.minimum(u.astype(int), Sq - 1), np.minimum(v.astype(int), Sq - 1); u -= a; v -= c; k = np.array([at.get(q, -1) for q in zip(i, j)]); Q = lambda p, q: T[k, c + q, a + p] * .01 + head['l'][k]; return np.where(k < 0, np.nan, (Q(0, 0) * (1 - u) + Q(1, 0) * u) * (1 - v) + (Q(0, 1) * (1 - u) + Q(1, 1) * u) * v)
# ---- what wants ground: (x, z, height of the ground, how far round it is level, how steep it may fall away from there)
want = []; ground = kind == 0
side = np.minimum(f[:, 7:9], f[:, 6:7] + 1.4)  # where nothing stands beside the road, the file says how far it is open
for s in (-1, 1):
    k_ = (s + 1) // 2; held = (guard[:, k_] == 1) | (guard[:, k_] == 2)
    for more in (.2, 1.0):
        lat = s * (side[:, k_] + more); x, z, y = f[:, 0] - f[:, 4] * lat, f[:, 2] + f[:, 3] * lat, f[:, 1] + lat * f[:, 5]; bad = ground & (land(x, z) < y - np.where(held, 1.2 + more, 2.4 + more))
        for i in np.nonzero(bad)[0]: want += [(f[i, 0] - f[i, 4] * q, f[i, 2] + f[i, 3] * q, f[i, 1] + q * f[i, 5] - .12, 1.4, 1.3) for q in np.append(np.arange(0, abs(lat[i]), 1.5), abs(lat[i])) * s]
print('beside roads:', len(want)); w0 = len(want)
for name, x, y, z, turn, size in json.load(open(LIST))['things']:
    if name.startswith(('Wall', 'Pier')) and name not in ('Pier30', 'Pier16') or name in ('Seat', 'Scope', 'LampPost', 'Bin'):
        a = np.radians(turn); r = 2. if name.startswith('Wall') else .5; p = np.array([(x - np.sin(a) * q * k + np.cos(a) * h, z + np.cos(a) * q * k + np.sin(a) * h) for q in (0, r) for k in (-1, 1) for h in (-.3, .3)])
        h_ = land(*p.T); h_ = h_[~np.isnan(h_)]
        if len(h_) and h_.min() < y - .34: want += [(x + np.cos(a + k) * 0, z, y - .12, max(r, .8) + .5, .75) for k in (0,)]
print('round stops:', len(want) - w0)
if not want: print('all of it stands on ground'); sys.exit()
W = np.array(want); up = [0., 0]
# a parking place whose edge had fallen away: all of its rim
for q in Y:
    x, z, dx, dz, h, along, deep = q[:7]; d = np.hypot(W[w0:, 0] - x, W[w0:, 1] - z)
    if len(d) and (d < along + 4).sum() > 3: u, v = np.meshgrid(np.arange(-along, along + .1, 2.), np.arange(-deep, deep + .1, 2.)); ok = np.hypot(np.maximum(abs(u) - (along - deep), 0), v) <= deep + .1; u, v = u[ok], v[ok]; W = np.vstack([W, np.c_[x + dx * u - dz * v, z + dz * u + dx * v, np.full(len(u), h - .12), np.full(len(u), 2.2), np.full(len(u), .75)]]); print('a whole parking place at %.0f %.0f' % (x, z))
on = kind != 2; road = cKDTree(f[on][:, [0, 2]]); G = f[on]; tree = cKDTree(W[:, :2]); REACH = 46.
# the lots of the houses stay as home_lots.py has shaped them: land raised there filled the garages, which lie below it
lots, HERE = [], os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'unreal', 'Data')
for r in (r.split() for r in open(f'{HERE}/homes.txt', encoding='utf-8')) if os.path.exists(f'{HERE}/homes.txt') else ():
    if len(r) < 7 or r[0] != 'world' or not os.path.exists(f'{HERE}/home_{r[1]}.txt'): continue
    lots += [(float(r[3]), float(r[5]), float(r[6]), *map(float, k.split()[1:5])) for k in open(f'{HERE}/home_{r[1]}.txt', encoding='utf-8') if k.startswith('keep ')]
def outside(q):
    """How far from the nearest house's lot, in metres; 0 on it."""
    far = np.full(len(q), 1e3)
    for x, z, a, x0, x1, z0, z1 in lots:
        dx, dz = q[:, 0] - x, q[:, 1] - z; u, v = dx * np.cos(a) - dz * np.sin(a), dx * np.sin(a) + dz * np.cos(a); far = np.minimum(far, np.hypot(np.maximum(np.maximum(x0 - u, u - x1), 0), np.maximum(np.maximum(z0 - v, v - z1), 0)))
    return far
def raised(X, Z, old):
    """Level round each foot and sloping away from it; beside a road never higher than the road."""
    q = np.stack([X.ravel(), Z.ravel()], -1); H_ = old.ravel().copy()
    for i, near in enumerate(tree.query_ball_point(q, REACH)):
        if near: w = W[near]; d = np.hypot(w[:, 0] - q[i, 0], w[:, 1] - q[i, 1]); H_[i] = max(H_[i], (w[:, 2] - w[:, 4] * np.maximum(d - w[:, 3], 0)).max())
    more = np.nonzero(H_ > old.ravel() + 1e-6)[0]
    if len(more): d, k = road.query(q[more], k=24, distance_upper_bound=40); fine = np.isfinite(d); k = np.where(fine, k, 0); R = G[k]; lat = (q[more][:, None, 0] - R[..., 0]) * -R[..., 4] + (q[more][:, None, 1] - R[..., 2]) * R[..., 3]; edge = np.minimum(np.where(lat < 0, R[..., 7], R[..., 8]), R[..., 6] + 1.4); top = np.where(fine, R[..., 1] + np.clip(lat, -edge, edge) * R[..., 5] - .1 + 1.3 * np.maximum(np.where(fine, d, 99) - edge - .4, 0), 1e9).min(1); H_[more] = np.maximum(old.ravel()[more], np.minimum(H_[more], top))
    return np.minimum(H_, old.ravel() + 1.2 * outside(q)).reshape(old.shape)
cells = {(int(np.floor((x + a) / F[3])), int(np.floor((z + c) / F[3]))) for x, z in W[:, :2] for a in (-REACH, 0, REACH) for c in (-REACH, 0, REACH)}; gone = 0
for k in cells:
    i = at.get(k)
    if i is None: gone += 1; continue
    X, Z = np.meshgrid(k[0] * F[3] + np.arange(e) * g, k[1] * F[3] + np.arange(e) * g); old = T[i] * .01 + float(head['l'][i]); new = raised(X, Z, old); m = new > old + .004
    if m.any(): T[i][m] = np.minimum(np.round((new[m] - head['l'][i]) * 100), 65535); up[0] = max(up[0], float((new - old).max())); up[1] += 1
c = SIZE / N; J = np.unique(np.concatenate([np.floor((W[:, 0] + SIZE / 2) / c + a).astype(int) for a in range(-3, 4)])); I = np.unique(np.concatenate([np.floor((W[:, 1] + SIZE / 2) / c + a).astype(int) for a in range(-3, 4)]))
far = np.stack(np.meshgrid(J, I), -1).reshape(-1, 2); xz = (far + .5) * c - SIZE / 2; near = tree.query(xz)[0] < REACH; far, xz = far[near], xz[near]; old = C[far[:, 1], far[:, 0]] * float(F[2]) + F[1]; fine = land(*xz.T); m = ~np.isnan(fine) & (fine > old + F[2]); C[far[m, 1], far[m, 0]] = np.round((fine[m] - F[1]) / F[2])
b[co:co + 2 * N * N] = C.tobytes(); b[to:to + 2 * Tn * e * e] = T.tobytes(); open(FILE, 'wb').write(b); # ---- what still hangs, because a road is too near to raise the land, and the rocks, which lay on the land there was
q = json.load(open(LIST)); more, lower = [], 0; seen = [[t[1], t[3]] for t in q['things'] if t[0] == 'Pier']; under = [p for p in seen if seen.count(p) > 1]
for t in q['things']:
    name, x, y, z, turn, size = t; gap = y - float(land(np.array([x]), np.array([z]))[0])
    if '/Rock/' in '/' + name and gap > .15: t[2] = round(y - gap - .1, 3); lower += 1
    elif name == 'Pier' and [x, z] not in under: more.append([name, x, round(y - .9, 3), z, turn + 180, size])
    elif name.startswith('Wall') and .34 < gap < 4: more += [[name, x, round(y - .9 * k, 3), z, turn, size] for k in range(1, int((gap - .34) / .9) + 2)]  # another course of stones under it
q['things'] += more; json.dump(q, open(LIST, 'w'), indent=0); print('%d rocks lowered, %d stones put under walls' % (lower, len(more)))
print('%d squares of land raised, by %.1f m at most; %d without fine land' % (up[1], up[0], gone))
