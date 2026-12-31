"""Puts the forest's stops into the map file the game drives on: level paved ground, the land graded up to it, and what cars bump into. Writes what stands there to forest_stops.json for unreal_stops.py.
    python tools/unreal/forest_stops.py <forest.ride without stops> <forest.ride to write> <forest_stops.json to write>
The plain file comes from tools/forest_ride.py. Metres; x east, z south, y up, as in ride_map.mjs. Turns are degrees from east towards south."""
import json, os, struct, sys, numpy as np
from scipy.spatial import cKDTree
FROM, TO, LIST = sys.argv[1:4]; b = open(FROM, 'rb').read(); H = list(struct.unpack('<16i', b[:64])); F = struct.unpack('<8f', b[64:96]); n, L, N, Tn, Sq = H[2:7]; DRY = 'canyon' in os.path.basename(FROM); BIG = H[1] == 3; assert DRY or BIG or H[7] == H[8] == 0, 'this file has stops already'; o = 96 + 32 * L; roads = b[96:o]
P = np.frombuffer(b, dtype=[('f', '<f4', 9), ('b', 'u1', 4)], count=n, offset=o).copy(); were = b[o + n * 40:o + n * 40 + H[7] * 24], b[o + n * 40 + H[7] * 24:o + n * 40 + H[7] * 24 + H[8] * 36]; o += n * 40 + H[7] * 24 + H[8] * 36; C = np.frombuffer(b, '<u2', N * N, o).reshape(N, N) * float(F[2]) + F[1]; o += 2 * N * N; head = np.frombuffer(b, dtype=[('k', '<i4', 2), ('l', '<f4')], count=Tn, offset=o).copy(); o += 12 * Tn; e = Sq + 1
T = np.frombuffer(b, '<u2', Tn * e * e, o).reshape(Tn, e, e) / 100. + head['l'][:, None, None]; f = P['f']; pads, solids, things, clear, views, points = [], [], [], [], [], []; SIZE = F[0]; done = np.zeros(Tn, bool)
def grade(x, z, h, r, cut, fill, own, reach=92.):
    """Digs into the land above and fills it up below, sloping away from a round place at height h. own: the road points that belong to it; near any other road the land stays as it is."""
    others = np.ones(n, bool); others[slice(*own) if own else slice(0)] = False; near = others & (np.hypot(f[:, 0] - x, f[:, 2] - z) < reach + 40); R = f[near][:, [0, 2]]; most = [0., 0.]
    def new(X, Z, Y):
        d = np.maximum(np.hypot(X - x, Z - z) - r - 1.2, 0); rough = (np.sin(X * .9 + Z * .37) + np.sin(Z * 1.3 - X * .51) + .6 * np.sin(X * 2.3 + Z * 1.9)) * .09 * np.clip(d / 3, 0, 1); G = np.clip(Y, h - .04 - fill * d + rough, h - .04 + cut * d + rough); keep = np.clip((d - reach * .75) / (reach * .25), 0, 1)
        if len(R): near = np.min(np.hypot(X[..., None] - R[:, 0], Z[..., None] - R[:, 1]), -1); keep = np.maximum(keep, np.clip((22 - near) / 10, 0, 1))
        G = G * (1 - keep) + Y * keep; most[0] = min(most[0], float((G - Y).min())); most[1] = max(most[1], float((G - Y).max())); return G
    g = np.arange(e) * F[3] / Sq
    for i in np.nonzero((np.abs(head['k'][:, 0] * F[3] + 32 - x) < reach + 32) & (np.abs(head['k'][:, 1] * F[3] + 32 - z) < reach + 32))[0]: X, Z = np.meshgrid(head['k'][i, 0] * F[3] + g, head['k'][i, 1] * F[3] + g); T[i] = new(X, Z, T[i]); done[i] = True
    c = (np.arange(N) + .5) * SIZE / N - SIZE / 2; I = np.nonzero(np.abs(c - z) < reach)[0]; J = np.nonzero(np.abs(c - x) < reach)[0]; X, Z = np.meshgrid(c[J], c[I]); C[np.ix_(I, J)] = new(X, Z, C[np.ix_(I, J)]); return most
def land(x, z):
    k = (int(x // F[3]), int(z // F[3])); i = np.nonzero((head['k'] == k).all(1))[0]
    if not len(i): c = SIZE / N; return float(C[int((z + SIZE / 2) / c), int((x + SIZE / 2) / c)])
    u, v = x - k[0] * F[3], z - k[1] * F[3]; a, c = int(u), int(v); u -= a; v -= c; t = T[i[0]]; return float((t[c, a] * (1 - u) + t[c, a + 1] * u) * (1 - v) + (t[c + 1, a] * (1 - u) + t[c + 1, a + 1] * u) * v)
def put(name, x, z, turn=0., y=None, size=1., block=None):
    """One thing. block: half its length and depth where a car cannot go and nothing grows."""
    things.append([name, *(round(float(v), 3) for v in (x, land(x, z) if y is None else y, z, turn, size))])
    if block: a = np.radians(turn); solids.append((x, z, np.cos(a), np.sin(a), *block))

# ---- The Lookout: the ridge at the end of Lookout Road, levelled into a round car park; the tower stands on the knoll beside it
def lookout():
    last = 23342; q = f[last]; h = float(q[1]) + .0; dx, dz = float(q[3]), float(q[4]); r = 16.; x, z = q[0] + dx * (r - 1.5), q[2] + dz * (r - 1.5); print('The Lookout: cut %.1f m, filled %.1f m' % tuple(grade(x, z, h, r, .55, 1.15, (last - 60, last + 1))))
    pads.append((x, z, dx, dz, h, r, r, 1, 1)); way = np.degrees(np.arctan2(dz, dx)); spot = lambda a, d: (x + np.cos(np.radians(way + a)) * d, z + np.sin(np.radians(way + a)) * d)
    print('round it, 6 m from the paving, in steps of 30 degrees from the way ahead:', [round(land(*spot(a, r + 6)) - h, 1) for a in range(0, 360, 30)], '20 m:', [round(land(*spot(a, r + 20)) - h, 1) for a in range(0, 360, 30)])
    return x, z, h, r, way, spot
S = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
def shape(x, z, reach, new):
    """Gives the land round a place a form: new(X, Z, Y) returns the heights wanted, Y being the land there now with its small lumps smoothed away."""
    k0, k1 = ([int((v - reach) // F[3]) for v in (x, z)], [int((v + reach) // F[3]) for v in (x, z)]); W = Sq * (np.array(k1) - k0 + 1) + 1; g = F[3] / Sq; Y = np.full((W[1], W[0]), np.nan); at = {}
    for i in np.nonzero((head['k'] >= k0).all(1) & (head['k'] <= k1).all(1))[0]:
        a, c = head['k'][i] - k0
        if (head['k'][i] >= k0).all() and (head['k'][i] <= k1).all(): at[i] = (slice(c * Sq, c * Sq + e), slice(a * Sq, a * Sq + e)); Y[at[i]] = T[i]
    X, Z = np.meshgrid(k0[0] * F[3] + np.arange(W[0]) * g, k0[1] * F[3] + np.arange(W[1]) * g)
    m = np.isnan(Y); c = SIZE / N; Y[m] = C[((Z[m] + SIZE / 2) / c).astype(int), ((X[m] + SIZE / 2) / c).astype(int)]  # where there is no fine square
    q = np.exp(-np.linspace(-2, 2, 9) ** 2); q /= q.sum(); B = np.pad(Y, 4, mode='edge')
    for ax in (0, 1): B = np.apply_along_axis(lambda v: np.convolve(v, q, 'valid'), ax, B)
    R = new(X, Z, Y, B)
    for i, s in at.items(): T[i] = R[s]; done[i] = True
    c = (np.arange(N) + .5) * SIZE / N - SIZE / 2; x0, z0 = k0[0] * F[3], k0[1] * F[3]; J, I = (np.nonzero((c > o + 1) & (c < o + (w - 1) * g - 1))[0] for o, w in ((x0, W[0]), (z0, W[1]))); u, v = np.meshgrid((c[J] - x0) / g, (c[I] - z0) / g); a, b = u.astype(int), v.astype(int); u -= a; v -= b; q = np.hypot(c[J][None] - x, c[I][:, None] - z) < reach; D = (R[b, a] * (1 - u) + R[b, a + 1] * u) * (1 - v) + (R[b + 1, a] * (1 - u) + R[b + 1, a + 1] * u) * v; C[np.ix_(I, J)] = np.where(q, D, C[np.ix_(I, J)])

# ---- the stops beside the road
photos, lamps = {}, []; ROCKS = ('SM_canyon_stone0', 'SM_canyon_stone1', 'SM_canyon_stone2') if DRY else ('SM_boulder_01', 'SM_rock_moss_set_01_rock01', 'SM_rock_moss_set_01_rock03', 'SM_rock_moss_set_01_rock05', 'SM_rock_moss_set_02_rock08', 'SM_rock_moss_set_02_rock13')
class Stop:
    """Paved ground beside road point i, `along` metres each way and 2 * deep across. u runs along the road, v away from its middle. level: more flat places (u, v, half, half, how much higher); form: anything else done to the land."""
    def __init__(s, name, i, side, along, deep, cut=.5, fill=.62, level=(), form=None, reach=85., mid=None):
        q = f[i].astype(float); l = np.hypot(q[3], q[4]); s.name, s.side, s.h, s.along, s.deep, s.mid = name, side, float(q[1]), along, deep, mid or float(q[6]) + .5 + deep; half = float(q[6]); s.o = q[[0, 2]]; s.d = q[[3, 4]] / l; s.n = np.array([-s.d[1], s.d[0]]) * side; s.way = np.degrees(np.arctan2(*s.n[::-1])); s.rng = np.random.default_rng(i); x, z = s.at(0, s.mid); pads.append((x, z, *s.d, s.h, along, deep, side, 1)); points.append(i); GAP = float(np.hypot(*(f[i + 1, [0, 2]] - f[i, [0, 2]])))
        k = int((along + 5) / GAP); w = round(140 / GAP); P['b'][i - k:i + k + 1, 1 if side < 0 else 2] = 0; own = slice(i - w, i + w + 1); A = f[own].astype(float); other = np.ones(n, bool); other[own] = False; other &= np.hypot(f[:, 0] - x, f[:, 2] - z) < reach + 40; O = f[other][:, [0, 2]]
        def new(X, Z, Y, B):
            U = (X - s.o[0]) * s.d[0] + (Z - s.o[1]) * s.d[1]; V = (X - s.o[0]) * s.n[0] + (Z - s.o[1]) * s.n[1]; D = np.hypot(X[..., None] - A[:, 0], Z[..., None] - A[:, 2]); j = D.argmin(-1); lat = ((X - A[j, 0]) * -A[j, 4] + (Z - A[j, 2]) * A[j, 3]) * side; road = A[j, 1]
            d = np.hypot(np.maximum(np.abs(U) - (along - deep), 0), V - s.mid) - deep - 1.2; H = s.h + (road - s.h) * S(7, 0, lat - half) - .04
            for u, v, a, b, up in level: e_ = np.hypot(np.maximum(np.abs(U - u) - a, 0), np.maximum(np.abs(V - v) - b, 0)) - .5; H = np.where(e_ < d, H + up * S(4, 0, e_), H); d = np.minimum(d, e_)
            near = S(26, 12, d) * S(0, 2, d); G = Y + (B - Y) * near; d = np.maximum(d, 0); rough = (np.sin(X * .9 + Z * .37) + np.sin(Z * 1.3 - X * .51) + .6 * np.sin(X * 2.3 + Z * 1.9)) * .06 * np.clip((d - 1) / 5, 0, 1); G = np.clip(G, H - fill * d + rough, H + cut * d + rough)
            if form: G = form(U, V, G, d)
            keep = S(reach * .72, reach, np.hypot(X - x, Z - z)); keep = np.maximum(keep, S(half + 1.6, half + .1, lat))
            if len(O): keep = np.maximum(keep, S(22, 12, cKDTree(O).query(np.stack([X, Z], -1), distance_upper_bound=23)[0].clip(0, 1e3)))
            G = G * (1 - keep) + Y * keep; print(f'{name}: cut {(Y - G).max():.1f} m, filled {(G - Y).max():.1f} m'); return G
        shape(x, z, reach, new); views.append((*s.at(0, s.mid), deep + 3))
    def at(s, u, v): return s.o + s.d * u + s.n * v
    def put(s, name, u, v, face=0., up=None, y=None, size=1., block=None, room=0.):
        """face: 0 looks away from the road, 180 at it, 90 along it. up: metres over the paving, else it stands on the land. block: half its size along u and v. room: nothing grows so far round it."""
        x, z = s.at(u, v); put(name, x, z, s.way - s.side * face, s.h + up if up is not None else y, size)
        if block: solids.append((x, z, *s.d, *block))
        if room: clear.append((x, z, room)); views.append((x, z, room + 2.5))
    def light(s, u, v, up, power=1., far=11., warm=1.): x, z = s.at(u, v); lamps.append([float(q) for q in (x, s.h + up, z, power, far, warm)])
    def photo(s, car, face, eye, look): a = np.radians(s.way - s.side * face); x, z = s.at(*car); ex, ez = s.at(*eye[:2]); lx, lz = s.at(*look[:2]); photos[s.name] = dict(park=[float(x), float(z), float(np.arctan2(-np.cos(a), -np.sin(a)))], eye=[float(q) for q in (ex, ez, s.h + eye[2], lx, lz, s.h + look[2])])
    def rocks(s, how, u, v, sizes=(.7, 1.5), sink=.18):
        for _ in range(how): a, b = s.rng.uniform(*u), s.rng.uniform(*v); s.put('canyon/' * DRY + 'Rock/' + str(s.rng.choice(ROCKS)), a, b, s.rng.uniform(0, 360), y=land(*s.at(a, b)) - sink, size=float(s.rng.uniform(*sizes)))
def gas(name, i, side, kind, covers, mirror=1, called=None):  # called: another station of the same chain
    v0 = 32.7; s = Stop((called or name) + ' Gas', i, side, 28, 14.5, .55, .66, [(0, 34, 15.5, 8.5, 0), (32.5 * mirror, 9, 2.5, 2.5, 0)]); half = 7.25 if name == 'Shoulder' else 11
    s.put('Shop' + name, 0, v0, up=0, block=None); [clear.append((*s.at(u, v0 + w), 3.4)) for u in np.arange(-half + 2, half, 3) for w in (-3, 1.6)]; solids.append((*s.at(0, v0 - 1.2), *s.d, half + .7, 6.0)); s.put('Prices' + name, 32.5 * mirror, 9.2, 90, block=(.5, 1.6), room=5)
    for u in covers:
        s.put('Cover' + kind, u, 13.4, up=0); s.put('Pumps', u, 13.4, up=0, block=(3.1, .7)); [solids.append((*s.at(u + e, 13.4), *s.d, .4, 1.05)) for e in (-4.7, 4.7)]; [s.light(u + a, 13.4 + b, 4.25, 1.5, 12) for a, b in ((-3.4, 0), (3.4, 0))]
    for u in np.arange(-half + 1.6, half, 3.0): s.put('StopLog', u, 25.0 + s.rng.normal() * .04, s.rng.normal() * 1.4, up=0)
    for u in np.arange(-half + .1, half + .1, 3.0): s.put('Bay', u, 22.3, up=0)
    for u in (-half + 2.5, 0, half - 2.5): s.light(u, v0 - 6.2, 2.7, .8, 9)
    s.light(0, v0 - 8.4, 4.4, .7, 7); [s.put('Seat', e * (half - 3.0), v0 - 5.35, 180, up=.2) for e in (-1, 1)]; [s.put('Planter', e * 2.2, v0 - 6.6, 90, up=.18) for e in (-1, 1)]; s.put('WoodBarrels', half - .8, v0 - 6.0, 30, up=.18); s.put('Crate', -half + .7, v0 - 5.6, 14, up=.18); s.put('Bin', half * .5, v0 - 6.6, up=.18)
    e = 16.5 * mirror; s.put('Table', e, 34.5, 70, room=3); s.put('Table', e + 5.5 * mirror, 31.5, 20, room=3); s.put('LampPost', e - 1 * mirror, 30.6, 0, room=1); s.light(e - 1 * mirror, 30.6, 2.2, .8, 9); s.put('Barrel', -mirror * (half + 1.6), v0 + 2.0, 0); s.put('Tank', -mirror * (half + 2.2), v0 + .2, 90); s.put('Hydrant', -mirror * 24.0, 33.4, 180, room=1)
    s.photo((covers[0] + .5, 10.4), 90, (covers[0] - 9.5, 3.2, 1.25), (covers[0] + 5, 17, 1.9)); return s
def lake_pier():
    s = Stop('Lake Pier', 20650, 1, 21, 8, .5, .85, [(31, 13, 5.5, 4.2, 0)]); top = s.h; run = 8.6; v = 21.3
    s.put('Stairs', 0, v, y=1.0 + 4.6 + .02 + max(0, top - 5.62)); s.put('Pier30', 0, v + run - .2, y=1.0); [clear.append((*s.at(0, w), 2.2)) for w in np.arange(21, 32, 2)]; [views.append((*s.at(u, w), 9)) for u in range(-32, 33, 8) for w in (24, 34, 44)]
    for u, w, a, k in ((-2.4, 40, 4, 'Rowboat'), (2.45, 47, 183, 'RowboatRed'), (-2.5, 52, -3, 'Rowboat')): s.put(k, u, w, a, y=-.13)
    for u in np.arange(-13.5, 14, 3.0): s.put('StopLog', u, 18.2 + s.rng.normal() * .05, s.rng.normal() * 1.5, up=0) if abs(u) > 1.6 else None; s.put('Bay', u + 1.5, 15.8, up=0)
    for u in (-9.5, -5.2, 5.2, 9.5): s.put('Seat', u, 19.6, up=0)
    s.put('Shelter', 31, 13, 0, block=(3.6, 2.6), room=5); [s.put('Table', 31 + e, 13, 90) for e in (-1.7, 1.7)]; s.put('SignPier', -28.5, 8.6, 180 - 24, room=3.5); [(s.put('LampPost', u, 19.9, 180, up=0), s.light(u, 19.4, 2.2, .9, 10)) for u in (-13, 1.9, 13)]; s.put('Bin', 11.8, 19.6, up=0); [s.light(u, v + run + 29.9, 2.0 - top + 1.2, .9, 9) for u in (-4, 4)]; s.light(31, 13, 2.3, .8, 9)
    s.rocks(34, (-34, 34), (27.5, 34), (.7, 1.9), .3); s.photo((4.6, 15.2), 72, (-3.6, 9.0, 1.5), (7.5, 26, .1)); return s
def west_shore():
    def form(U, V, G, d): w = S(7, 1, np.hypot(np.maximum(np.abs(U + 11) - 4, 0), np.maximum(np.abs(V - 40) - 3, 0))); return G + (np.minimum(G, .82) - G) * w  # the boathouse stands level with the shore
    s = Stop('West Shore', 11360, -1, 22, 8.5, .5, .3, [(13, 30, 5, 4, -1.4)], form); s.put('Boathouse', -11, 45.2, y=1.0, room=5); s.put('RowboatRed', -11, 45.4, 0, y=1.02); s.put('Pier16', 9, 41.5, y=1.0); [s.put(k, 9 + a, w, r, y=-.13) for a, w, r, k in ((2.45, 48, 176, 'Rowboat'), (-2.4, 54, 5, 'RowboatRed'))]
    for w in np.arange(22.6, 41, 1.35): s.put('Step', -11 + (w - 22.6) * .0, w); clear.append((*s.at(-11, w), 1.2)); s.put('Step', 9, w); clear.append((*s.at(9, w), 1.2))
    s.put('Canoes', -1.5, 33.5, 90, room=3.4); s.put('FirePit', 17, 31, room=3.5); [s.put('Seat', 17 + 3.0 * np.cos(a), 31 + 3.0 * np.sin(a), np.degrees(np.arctan2(-np.cos(a), -np.sin(a)))) for a in (-2.4, -1.57, -.7)]; s.put('Table', 2.5, 26, 80, room=3); s.put('Table', -20, 27, 15, room=3); s.put('Rowboat', 3.4, 39.8, 24, room=2.5)
    for u in np.arange(-13.5, 14, 3.0): s.put('StopLog', u, 19.2 + s.rng.normal() * .05, s.rng.normal() * 1.5, up=0); s.put('Bay', u + 1.5, 16.8, up=0)
    [views.append((*s.at(u, w), 9)) for u in range(-30, 31, 7) for w in (25, 34, 43, 50)]; s.put('SignWest', 29, 8.8, 180 + 22, room=3.5); [(s.put('LampPost', u, 21.8, 180), s.light(u, 21.3, 2.0, .9, 10)) for u in (-9.4, 10.6)]; s.light(-11, 45, 1.0 - s.h + 2.5, 1.1, 9); s.put('LampPost', -8.2, 39.6, 180); s.light(-8.2, 39.1, 1.0 - s.h + 2.1, .9, 10); s.light(-11, 50.4, 1.0 - s.h + 3.0, .9, 10); [s.light(9 + e, 57.8, 1.0 - s.h + 2.0, .8, 9) for e in (-2.7, 2.7)]
    s.rocks(30, (-34, 34), (42.5, 47), (.6, 1.6), .3); s.photo((-4.5, 14.5), 62, (1.2, 6.2, 1.45), (-10, 30, .6)); return s
def pass_summit():
    s = Stop('Pass Summit', 15995, -1, 20, 5.5, .8, 1.35); [s.put('WallS', u, 15.62, up=0) for u in np.arange(-3, 4) * 4.0]
    for e in (-1, 1):
        for k in range(5): a = np.radians(8 + 20.4 * k); s.put('WallBend', e * (14.5 + 6.05 * np.sin(a)), 9.6 + 6.05 * np.cos(a), e * np.degrees(a), up=0)
        a = np.radians(8 + 20.4 * 4.5 + 6); s.put('Pier', e * (14.5 + 6.05 * np.sin(a)), 9.6 + 6.05 * np.cos(a), e * np.degrees(a) + 90, up=0); s.put('Scope', e * 9.2, 14.55, e * 6, up=0); s.put('Seat', e * 11.8, 14.4, up=0); s.light(e * 3.0, 12.6, 4.0, 1., 10); solids.append((*s.at(e * 3.8, 12.6), *s.d, .7, .65))
    s.put('ArchPass', 0, 12.6, up=0); s.put('Cairn', 26.5, 8.2, 0, room=2.5); s.put('Bin', -14.2, 13.9, up=0); [views.append((*s.at(u, w), 15)) for u in range(-45, 46, 15) for w in (28, 48, 70)]; s.rocks(26, (-30, 30), (18.5, 34), (.9, 2.4), .3); s.photo((0, 10.9), 90, (-5.6, .4, 1.15), (1.2, 14, 2.3)); return s
def cedar_grove():
    s = Stop('Cedar Grove', 23772, 1, 22, 8.5, .5, .5, [(-2, 40, 21, 17, -.5), (16, 32, 6, 5, -.1)]); s.put('ArchCedar', -6, 22.9, up=-.05, room=3.4); a, u, v = 0., -6., 24.2; r = np.random.default_rng(4)
    for k in range(19): s.put('Boardwalk', u, v, a, up=-.5); clear.append((*s.at(u, v), 1.9)); clear.append((*s.at(u + np.sin(np.radians(a)) * 1.5, v + np.cos(np.radians(a)) * 1.5), 1.9)); (s.put('LampPost', u + 1.35, v, a, up=-.5), s.light(u + 1.2, v, 1.7, .8, 9)) if k % 4 == 1 else None; u += np.sin(np.radians(a)) * 2.96; v += np.cos(np.radians(a)) * 2.96; a += (-7, 11, 7)[k // 7] if k > 1 else 0
    s.put('Cabin', 16, 32, 180, up=-.1, block=(3.3, 3.6), room=5.2); s.light(16, 28.4, 2.2, .8, 8); s.put('Kiosk', .9, 23.4, 180, room=2); s.put('Shelter', 5, 38, 20, room=5); s.light(5, 38, 1.9, .8, 9); [s.put('Table', 5 + e, 38 + e * .35, 110) for e in (-1.6, 1.6)]; s.put('FirePit', -15, 32, room=3.2); [s.put('Seat', -15 + 2.9 * np.cos(q), 32 + 2.9 * np.sin(q), np.degrees(np.arctan2(-np.cos(q), -np.sin(q)))) for q in (.4, 1.57, 2.7, 4.2)]; s.put('Bin', 12.2, 27.6)
    for u in np.arange(-13.5, 14, 3.0): (s.put('StopLog', u, 19.2 + s.rng.normal() * .05, s.rng.normal() * 1.5, up=0), s.put('Bay', u + 1.5, 16.8, up=0)) if abs(u + 6) > 2.9 else None
    for u, v, z in GIANTS: s.put('Tree/' + z, u, v, r.uniform(0, 360), size=float(r.uniform(1.25, 1.5))); clear.append((*s.at(u, v), 1.6)); views.append((*s.at(u, v), 4))
    s.rocks(9, (-24, 24), (30, 60), (.6, 1.4), .25); s.photo((-6.0, 17.6), 90, (-11.5, 8.6, 1.2), (-4.6, 23, 2.0)); return s
def old_sawmill():
    s = Stop('Old Sawmill', 1879, 1, 27, 12, .5, .6, [(5, 37, 15, 8, 0), (-22, 36, 9, 7, 0)]); s.put('Mill', 6, 36.4, up=0, room=0); solids.append((*s.at(6, 36.4), *s.d, 12.3, 5.5)); [clear.append((*s.at(u, w), 5.5)) for u in range(-6, 19, 6) for w in (34, 40)]; [views.append((*s.at(u, w), 8)) for u in (-24, -12, 0, 12, 22) for w in (30, 40)]
    s.put('Burner', -25, 37, 205, up=0, block=(4, 4), room=5.5); s.put('LogPile', -13.5, 34.6, 3, up=0, block=(2.8, 3.4), room=5); s.put('LogPile', -13, 43, 88, room=5); s.put('Blade', 30.5, 9.2, 180 - 20, block=(1.1, .5), room=3.5); [s.put('Lumber', u, w, a, room=2.6) for u, w, a in ((22.4, 33.5, 4), (24.6, 33.2, -3), (22.9, 38.6, 80))]
    s.put('Tyre', -4.6, 30.3, 20); s.put('Barrel', -6.9, 32.0, 0); s.put('Barrel', -7.3, 32.9, 80); s.put('WoodBarrels', 19.6, 31.2, 40); s.put('Crate', 18.4, 30.6, 12); s.put('Ladder', -6.3, 38.2, 90); s.put('Table', 25, 24.0, 40, room=3)
    for u in np.arange(-4.5, 17, 3.0): s.put('StopLog', u, 26.6 + s.rng.normal() * .05, s.rng.normal() * 2, up=0)
    [s.light(6 + e, 35.2, 4.0, 1.1, 11) for e in (-8, 0, 8)]; (s.put('LampPost', -18.6, 28.9, 180), s.light(-18.6, 28.4, 2.2, .9, 10)); s.rocks(6, (-30, 30), (44, 54), (.5, 1.1), .2); s.photo((1.5, 22.0), 70, (-9.0, 12.5, 1.25), (6.5, 32, 2.3)); return s
def lake(path):
    """The water, at height 0: 32 m squares wherever the land is under it."""
    k = 8; M = N // k; low = C.reshape(M, k, M, k).min((1, 3)) < .6; g = SIZE / M; I = np.argwhere(low); X, Z = I[:, 1] * g - SIZE / 2, I[:, 0] * g - SIZE / 2; V = np.concatenate([np.c_[X + a * g, Z + b * g, X * 0, X * 0, X * 0, X * 0 + 1, (X + a * g) / 10, (Z + b * g) / 10] for a, b in ((0, 0), (1, 0), (1, 1), (0, 1))]).astype('<f4'); m = len(I); q = np.arange(m); T_ = np.r_[np.c_[q, q + 2 * m, q + m], np.c_[q, q + 3 * m, q + 2 * m]].astype('<i4')
    with open(path, 'wb') as w: w.write(b'RMSH' + struct.pack('<2i', len(V), 1) + b'Water'.ljust(64, b'\0') + struct.pack('<i', T_.size) + V.tobytes() + T_.tobytes())
    print('water:', m, 'squares')
GIANTS = [(-10.6, 26.8, 'SM_fir_tree_01_a'), (-1.2, 28.6, 'SM_fir_tree_01_b'), (-11.4, 38.5, 'SM_fir_tree_01_c'), (-2.6, 40.2, 'SM_fir_tree_01_a'), (-15.5, 45.5, 'SM_fir_tree_01_b'), (-1.5, 51.5, 'SM_fir_tree_01_c'), (7.5, 47.0, 'SM_fir_tree_01_a'), (22.5, 41.0, 'SM_fir_tree_01_b'), (9.0, 27.5, 'SM_fir_tree_01_c')]  # the old trees of Cedar Grove
def write(air):
    """The list for unreal_stops.py and the map with the changed land. air: [name of a stop, how much of the mist is left there]."""
    json.dump(dict(things=things, clear=[[float(q) for q in v] for v in clear], views=[[float(q) for q in v] for v in views], points=points, lamps=lamps, photos=photos, air=[[*photos[n]['park'][:2], 170., left] for n, left in air]), open(LIST, 'w'), indent=0)
    # the shops one can go into, for Shop/Shop.cpp: beside the map, with whatever stands on their pavement
    wide = dict(Barrel=.32, Tank=.45, WoodBarrels=.62, Crate=.45, Bin=.30, Planter=.42, Seat=.55, Hydrant=.22, LampPost=.12, Table=.9)
    with open(os.path.splitext(TO)[0] + '.shops', 'w') as w:
        for t in things:
            if not t[0].startswith('Shop'): continue
            w.write(f"shop {t[0][4:]} {t[1]} {t[2]} {t[3]} {t[4]} {7.25 if t[0] == 'ShopShoulder' else 11}\n"); near = [q for q in things if np.hypot(q[1] - t[1], q[3] - t[3]) < 24]
            [w.write(f"round {q[1]} {q[3]} {wide[q[0]]}\n") for q in near if q[0] in wide]; [w.write(f"bin {q[1]} {q[2]} {q[3]}\n") for q in near if q[0] == 'Bin']
    low = np.floor(C.min()); stepC = max(.002, (C.max() - low + 1) / 65535); base = np.where(done, T.reshape(Tn, -1).min(1) - .01, head['l']).astype('<f4'); head['l'] = base; kept = were if BIG else (b'', b''); H[7], H[8] = len(solids) + len(kept[0]) // 24, len(pads) + len(kept[1]) // 36; G = (*F[:1], low, stepC, *F[3:])
    with open(TO, 'wb') as w: [w.write(v) for v in (struct.pack('<16i', *H), struct.pack('<8f', *G), roads, P.tobytes(), np.array(solids, '<f4').tobytes() + kept[0], np.array(pads, '<f4').tobytes() + kept[1], np.round((C - low) / stepC).astype('<u2').tobytes(), head.tobytes(), np.clip(np.round((T - base[:, None, None]) * 100), 0, 65535).astype('<u2').tobytes())]
    print(len(pads), 'pads,', len(solids), 'solid things,', len(things), 'things,', int(done.sum()), 'tiles changed')
if __name__ == '__main__':
    x, z, h, r, way, spot = lookout(); drop = [land(*spot(a, r + 12)) - h for a in range(360)]
    A = lambda X, Z: (np.degrees(np.arctan2(Z - z, X - x)) - way + 180) % 360 - 180; tx, tz = spot(90, r + 11); sx, sz = spot(152, r + 5)
    def hill(X, Z, Y, B):  # a picnic terrace beside the paving, the tower's knoll above it, a shelf for the sign; everything runs into everything
        a, s = A(X, Z), np.hypot(X - x, Z - z) - r; near = S(20, 13, s) * S(-.5, 1, s) * S(5, 14, a); H = Y + (B - Y) * near; t = S(4, 18, a) * S(80, 62, a) * S(17, 8.5, s); H = H + (h + .1 + .035 * np.maximum(s, 0) - H) * t
        w = S(11.5, 4.9, np.hypot(X - tx, Z - tz)); H = H + (h + 2.8 - H) * w; w = S(8.5, 2.8, np.hypot(X - sx, Z - sz)); H = H + (h + .12 - H) * w; soft = S(4, .8, s) * S(-.5, .5, s) * S(5, 14, a); return H + (h - .02 - H) * soft * .85
    shape(x, z, r + 26, hill); P['b'][23342 - 6:23343, 1:3] = 0  # no rail where the road opens out
    step = np.degrees(4.02 / 16.25); ends = [a for a in np.arange(-130, 130, step) if drop[int(a) % 360] < -2.5]
    for i, a in enumerate(ends): put(('Wall', 'WallB', 'WallC')[i * 2 % 3 if i % 4 else 1], *spot(a, r + .55), way + a, h)
    for a in (ends[0] - step / 2 - 1.3, ends[-1] + step / 2 + 1.3): put('Pier', *spot(a, r + .55), way + a + 90, h)
    put('Tower', tx, tz, way, block=(4, 4)); clear.append((tx, tz, 6)); views.append((tx, tz, 11)); views.append((*spot(90, r + 2), 8)); put('SignLookout', sx, sz, way + 180 + 14); clear.append((sx, sz, 3)); views.append((*spot(168, r + 9), 7))
    for i in range(13): d = r + 1.3 + i * .42; put('Step', *spot(90, d), way + 90); clear.append((*spot(90, d), 1.2))
    for a, d, t in ((24, 5, 12), (54, 4.4, -16)): put('Table', *spot(a, r + d), way + a + 90 + t); clear.append((*spot(a, r + d), 2.6))
    put('Bin', *spot(70, r + 1.8), way + 20); put('FirePit', *spot(39, r + 6.2)); clear.append((*spot(39, r + 6.2), 2.6)); [put('Seat', *spot(a, r - 1.0), way + a, h) for a in (-8, -38, -68)]
    rng = np.random.default_rng(5); q0 = f[23342]
    for a in range(-75, 1, 15): put('StopLog', *spot(a + rng.normal() * .4, r - 3.4 + rng.normal() * .05), way + a + rng.normal() * 1.6, h)
    for a in np.arange(-82.5, 8, 15): put('Bay', *spot(a, r - 5.7), way + a, h)
    put('Seam', q0[0] + q0[3] * 1.0, q0[2] + q0[4] * 1.0, way, h + .001)
    for a in range(-110, 21, 13): views.append((*spot(a, r + 16), 15)); views.append((*spot(a, r + 40), 16))
    points.append(23342); lamps.append([float(q) for q in (tx, h + 2.8 + 11.2, tz, 1.2, 9, 1)])
    gas('Timberline', 844, 1, 'Shakes', (-7.0, 7.0)); gas('Northwoods', 9469, -1, 'Metal', (0,), -1); gas('Shoulder', 4392, 1, 'Tin', (0,)); lake_pier(); west_shore(); pass_summit(); cedar_grove(); old_sawmill(); lake(os.path.join(os.path.dirname(LIST), 'SM_Lake.rmesh'))
    write((('Lake Pier', .45), ('West Shore', .45), ('Pass Summit', .16)))
