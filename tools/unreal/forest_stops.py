"""Puts the forest's stops into the map file the game drives on: level paved ground, the land graded up to it, and what cars bump into. Writes what stands there to forest_stops.json for unreal_stops.py.
    python tools/unreal/forest_stops.py <forest.ride without stops> <forest.ride to write> <forest_stops.json to write>
The plain file comes from tools/forest_ride.py. Metres; x east, z south, y up, as in ride_map.mjs. Turns are degrees from east towards south."""
import json, struct, sys, numpy as np
FROM, TO, LIST = sys.argv[1:4]; b = open(FROM, 'rb').read(); H = list(struct.unpack('<16i', b[:64])); F = struct.unpack('<8f', b[64:96]); n, L, N, Tn, Sq = H[2:7]; assert H[7] == H[8] == 0, 'this file has stops already'; o = 96 + 32 * L; roads = b[96:o]
P = np.frombuffer(b, dtype=[('f', '<f4', 9), ('b', 'u1', 4)], count=n, offset=o).copy(); o += n * 40; C = np.frombuffer(b, '<u2', N * N, o).reshape(N, N) * float(F[2]) + F[1]; o += 2 * N * N; head = np.frombuffer(b, dtype=[('k', '<i4', 2), ('l', '<f4')], count=Tn, offset=o).copy(); o += 12 * Tn; e = Sq + 1
T = np.frombuffer(b, '<u2', Tn * e * e, o).reshape(Tn, e, e) / 100. + head['l'][:, None, None]; f = P['f']; pads, solids, things, clear, views, points = [], [], [], [], [], []; SIZE = F[0]; done = np.zeros(Tn, bool)
def grade(x, z, h, r, cut, fill, own, reach=92.):
    """Digs into the land above and fills it up below, sloping away from a round place at height h. own: the road points that belong to it; near any other road the land stays as it is."""
    others = np.ones(n, bool); others[slice(*own) if own else slice(0)] = False; near = others & (np.hypot(f[:, 0] - x, f[:, 2] - z) < reach + 40); R = f[near][:, [0, 2]]; most = [0., 0.]
    def new(X, Z, Y):
        d = np.maximum(np.hypot(X - x, Z - z) - r - 1.2, 0); rough = (np.sin(X * .9 + Z * .37) + np.sin(Z * 1.3 - X * .51) + .6 * np.sin(X * 2.3 + Z * 1.9)) * .16 * np.clip(d / 3, 0, 1); G = np.clip(Y, h - .04 - fill * d + rough, h - .04 + cut * d + rough); keep = np.clip((d - reach * .75) / (reach * .25), 0, 1)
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
def level(x, z, r, slope=.7):
    """A small level spot cut into a slope, for something that has to stand straight. Returns its height."""
    h = land(x, z); grade(x, z, h, r - 1.2, slope, slope, None, r + 9); return h
place = lookout()
if __name__ == '__main__':
    x, z, h, r, way, spot = place; drop = [land(*spot(a, r + 12)) - h for a in range(360)]
    step = np.degrees(4.02 / 16.25)
    for a in np.arange(-130, 130, step):  # the wall, wherever the ground falls away
        if drop[int(a) % 360] < -2.5: put('Wall', *spot(a, r + .55), way + a, h)
    tx, tz = spot(90, r + 11); level(tx, tz, 4.6); put('Tower', tx, tz, way + 90 + 180, block=(4, 4)); clear.append((tx, tz, 5.5)); views.append((tx, tz, 10.5)); views.append((*spot(90, r + 2), 7))
    sx, sz = spot(157, r + 3.4); level(sx, sz, 2.2); put('SignLookout', sx, sz, way + 180 + 14); clear.append((sx, sz, 3)); views.append((*spot(172, r + 9), 6))
    for a in (28, 52): level(*spot(a, r + 4.2), 2.6); put('Table', *spot(a, r + 4.2), way + a + 90); clear.append((*spot(a, r + 4.2), 3))
    put('Bin', *spot(66, r + 1.7), way + 20); put('Bench', *spot(-20, r - 1.3), way - 20); put('Bench', *spot(-52, r - 1.3), way - 52); level(*spot(41, r + 10), 2.6); put('FirePit', *spot(41, r + 10)); clear.append((*spot(41, r + 10), 3))
    for a in range(-64, 5, 11): put('StopLog', *spot(a, r - 3.4), way + a)
    for a in range(-110, 21, 13): views.append((*spot(a, r + 16), 15)); views.append((*spot(a, r + 40), 16))
    points.append(23342); json.dump(dict(things=things, clear=clear, views=views, points=points), open(LIST, 'w'), indent=0)
    low = np.floor(C.min()); stepC = max(.002, (C.max() - low + 1) / 65535); base = np.where(done, T.reshape(Tn, -1).min(1) - .01, head['l']).astype('<f4'); head['l'] = base; H[7], H[8] = len(solids), len(pads); G = (*F[:1], low, stepC, *F[3:])
    with open(TO, 'wb') as w: [w.write(v) for v in (struct.pack('<16i', *H), struct.pack('<8f', *G), roads, P.tobytes(), np.array(solids, '<f4').tobytes(), np.array(pads, '<f4').tobytes(), np.round((C - low) / stepC).astype('<u2').tobytes(), head.tobytes(), np.clip(np.round((T - base[:, None, None]) * 100), 0, 65535).astype('<u2').tobytes())]
    print(len(pads), 'pads,', len(solids), 'solid things,', len(things), 'things,', int(done.sum()), 'tiles changed:', head['k'][done].tolist())
