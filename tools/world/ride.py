"""The big map as a file to drive on (tools/unreal/ride_map.mjs says what is in it; this one is version 3: a road's third number is 1 when it closes, +2 with a barrier down its middle, +4 one-way, +8 closed to traffic).
The canyon, the forest and the race park keep their own ground to the centimetre; everything between them is new, with every road cut into it.
    python tools/world/ride.py WORK CANYON.ride FOREST.ride RACEPARK.ride OUT.ride        After lines.py."""
import pickle, struct, sys, numpy as np
from multiprocessing import Pool
from scipy import ndimage as nd
from scipy.spatial import cKDTree
from level import LEVEL, even_land
WORK, OUT = sys.argv[1], sys.argv[5]; SIZE, N, TILE, SQ, K = 36096., 3072, 64., 64, 14.; MID = np.array([18048., 10496.]); FILES = dict(zip(('canyon', 'forest', 'racepark'), sys.argv[2:5])); AT = {'canyon': ((5824, 15232), 0.), 'forest': ((5632, 4608), 20.), 'racepark': ((31040, 9536), 20.)}
smooth = lambda v: v * v * (3 - 2 * v); step = lambda a, b, v: smooth(np.clip((v - a) / (b - a), 0, 1))

class Old:  # the ground of a map there was
    def __init__(o, name):
        b = np.memmap(FILES[name], 'u1', 'r'); h = struct.unpack('<16i', b[:64].tobytes()); f = struct.unpack('<8f', b[64:96].tobytes()); o.head, o.nums = h, f; o.size, o.low, o.step = f[:3]; o.n = h[4]; p = 96 + 32 * h[3] + 40 * h[2]; o.solids = np.frombuffer(b[p:p + 24 * h[7]].tobytes(), '<f4').reshape(-1, 6).copy(); p += 24 * h[7]; o.pads = np.frombuffer(b[p:p + 36 * h[8]].tobytes(), '<f4').reshape(-1, 9).copy(); p += 36 * h[8]
        o.coarse = np.frombuffer(b, '<u2', o.n ** 2, p).reshape(o.n, o.n); p += o.n ** 2 * 2; k = np.frombuffer(b, np.dtype([('k', '<i4', 2), ('l', '<f4')]), h[5], p); p += 12 * h[5]; o.fine = np.frombuffer(b, '<u2', h[5] * 65 * 65, p).reshape(h[5], 65, 65); o.keys, o.base = k['k'], k['l']; o.half = 512; o.index = np.full((1024, 1024), -1); o.index[o.keys[:, 1] + 512, o.keys[:, 0] + 512] = np.arange(h[5]); at, o.up = AT[name]; o.at = np.array(at) - MID
    def land(o, x, z):
        x, z = x - o.at[0], z - o.at[1]; c = o.size / o.n; out = nd.map_coordinates(o.coarse, [(z + o.size / 2) / c - .5, (x + o.size / 2) / c - .5], order=1, mode='nearest', output='f4') * o.step + o.low; i, j = np.floor(x / 64).astype(int), np.floor(z / 64).astype(int); ok = (np.abs(i) < 511) & (np.abs(j) < 511); t = np.where(ok, o.index[np.clip(j + 512, 0, 1023), np.clip(i + 512, 0, 1023)], -1); m = np.nonzero(t >= 0)[0]
        if len(m): t = t[m]; u, v = x[m] - i[m] * 64, z[m] - j[m] * 64; a, b = np.minimum(u.astype(int), 63), np.minimum(v.astype(int), 63); u, v = u - a, v - b; F = o.fine; out[m] = o.base[t] + .01 * ((F[t, b, a] * (1 - u) + F[t, b, a + 1] * u) * (1 - v) + (F[t, b + 1, a] * (1 - u) + F[t, b + 1, a + 1] * u) * v)
        return out + o.up
olds = {k: Old(k) for k in FILES}; lines, cross = pickle.load(open(WORK + '/lines.pkl', 'rb')); H = np.load(WORK + '/shaped.npy').astype('f'); EVEN = even_land(*np.meshgrid((np.arange(H.shape[1]) + .5) * K / 1000, (np.arange(H.shape[0]) + .5) * K / 1000)).astype('f'); near_sea = np.clip(H / 6, 0, 1); H += (np.maximum(nd.gaussian_filter(np.maximum(H, 0), 9.), 2.) - H) * EVEN * near_sea; spline = nd.spline_filter(H, 3, output='f4', mode='mirror'); z_ = np.load(WORK + '/w2.npz'); own = {'canyon': z_['wc'], 'forest': z_['wf']}; gz, gx = np.gradient(nd.gaussian_filter(H, 1.), K); STEEP = np.hypot(gx, gz).astype('f'); del gx, gz
grid = lambda g, x, z, order=1, mode='nearest': nd.map_coordinates(g, [(z + MID[1]) / K - .5, (x + MID[0]) / K - .5], order=order, mode=mode, prefilter=False)
# Every road as short pieces: where, how high, which way, how it leans, how wide it lies flat, how steep the land beside it may be. The ground passes under bridges and over tunnels.
def pieces(some):
    out = []
    for l in some:
        s = max(1, int(round((8 if l['divided'] else 6) / l['gap']))); g = np.gradient(l['y'], l['gap']); wide = {k: np.where(l['edge'][k] > 1e5, l['half'] + 1.8, np.minimum(l['edge'][k], l['half'] + 3)) + .5 for k in (-1, 1)}; big = l['divided'] or l['oneway']
        out.append(np.column_stack([l['p'], l['y'], l['d'], l['bank'], wide[-1], wide[1], g, np.full(len(g), .52 if big else .75), np.full(len(g), .62 if big else 1.15), l['kind'], np.full(len(g), s * l['gap'] / 2 + .5)])[::s])
    return np.concatenate(out).astype('f8')
new, was = pieces([l for l in lines if not l['old']]), pieces([l for l in lines if l['old']]); decks = np.concatenate([new[new[:, 11] == 2]]); new, was = new[new[:, 11] == 0], was[was[:, 11] == 0]; both = np.concatenate([new, was]); T_new, T_both, T_deck = cKDTree(new[:, :2]), cKDTree(both[:, :2]), cKDTree(decks[:, :2]); park = [l for l in lines if l['old'] == 'racepark']; T_park = cKDTree(np.concatenate([l['p'][::10] for l in park] + [olds['racepark'].pads[:, :2] + olds['racepark'].at]))
RND = {s: np.random.default_rng(s).random((256, 256)).astype('f') for s in range(9, 20)}
def noise(x, z, size, seed, octaves=4):
    out, amp = 0, 1
    for o in range(octaves): out = out + amp * (nd.map_coordinates(RND[seed], [(z / size + 31.7 * o) % 256, (x / size + 17.3 * o) % 256], order=1, mode='grid-wrap') - .5); amp *= .5; size /= 2.03
    return out * 1.6
def crags(x, z):  # broken faces, ledges and gullies where it is too steep to hold soil
    s = step(.6, 1.05, grid(STEEP, x, z)); out = np.zeros(len(x)); m = np.nonzero(s > .01)[0]
    if len(m):
        x, z = x[m], z[m]; w = 26 * noise(x, z, 150, 13)
        for size, tall, seed in ((210, 40, 18), (74, 24, 14), (31, 10, 15), (12, 3.6, 16), (4.6, 1.1, 17)): out[m] += tall * (.55 - 1.9 * np.abs(noise(x + w, z - w, size, seed, 2)))
    return s * out
def cut(h, x, z, tree, road, r):
    """The land with these roads cut into it: every stretch within reach has its say, and the nearer it is the more it counts."""
    q = np.stack([x, z], 1); near = tree.query(q, distance_upper_bound=120)[0]; j = np.nonzero(np.isfinite(near))[0]
    if not len(j): return h
    d, i = tree.query(q[j], k=14, distance_upper_bound=135); ok = np.isfinite(d); P = road[np.minimum(i, len(road) - 1)]; dx, dz = q[j, 0, None] - P[..., 0], q[j, 1, None] - P[..., 1]; lon, lat = dx * P[..., 3] + dz * P[..., 4], dz * P[..., 3] - dx * P[..., 4]; past = np.maximum(np.abs(lon) - P[..., 12], 0); wide = np.where(lat < 0, P[..., 6], P[..., 7]) + .006 * r; e = np.maximum(np.hypot(np.maximum(np.abs(lat) - wide, 0), past), 0); y = P[..., 2] + np.clip(lon, -P[..., 12], P[..., 12]) * P[..., 8] + np.clip(lat, -wide, wide) * P[..., 5] - .12
    lo = np.where(ok, y - P[..., 9] * e - (e / 26) ** 4, -1e9); hi = np.where(ok, y + P[..., 10] * e + (e / 26) ** 4, 1e9); A, B = lo.argmax(1), hi.argmin(1); n = np.arange(len(j)); a, b, ea, eb = lo[n, A], hi[n, B], e[n, A], e[n, B]; w = (eb + .02) ** 2 / ((ea + .02) ** 2 + (eb + .02) ** 2); h = h.copy(); h[j] = np.where(a > b, a * w + b * (1 - w), np.clip(h[j], a, b)); return h
def ground(x, z, r=0.):
    h = grid(spline, x, z, 3, 'mirror'); south = z > 10400; h[south] = np.minimum(h[south], -10 + 12 * np.clip((10480 - z[south]) / 80, 0, 1)); w = {k: grid(own[k].astype('f4'), x, z) for k in own}; ours = np.maximum(w['canyon'], w['forest']); fine = max(0., 1 - r / 1500)
    m = np.nonzero((ours < .999) & (h > 1))[0]; wild = (1 - ours[m]) * (1 - .97 * grid(EVEN, x[m], z[m])); h[m] += wild * (crags(x[m], z[m]) + fine * step(1, 5, h[m]) * (noise(x[m], z[m], 5., 9) * .8 + noise(x[m], z[m], 1.1, 10) * .2)); d = T_park.query(np.stack([x, z], 1), distance_upper_bound=950)[0]; w['racepark'] = 1 - smooth(np.clip((np.minimum(d, 1e3) - 450) / 450, 0, 1)); whole = np.zeros(len(x), bool)
    for k, o in olds.items():
        f = step(.55, .995, w[k]); m = np.nonzero((f > 0) & (np.maximum(np.abs(x - o.at[0]), np.abs(z - o.at[1])) < o.size / 2))[0]
        if len(m): h[m] += (o.land(x[m], z[m]) - h[m]) * f[m]; whole[m] |= f[m] >= 1
    a, b = np.nonzero(whole)[0], np.nonzero(~whole)[0]; h = h.astype('f8')
    if len(a): h[a] = cut(h[a], x[a], z[a], T_new, new, r)
    if len(b): h[b] = cut(h[b], x[b], z[b], T_both, both, r)
    u, i = T_deck.query(np.stack([x, z], 1), distance_upper_bound=60); m = np.isfinite(u)  # room beneath a bridge
    if m.any(): D = decks[i[m]]; e = np.clip(u[m] - D[:, 6] - 1, 0, None); h[m] = np.minimum(h[m], D[:, 2] - 2.1 + 1.15 * e)
    return h
g_ = np.arange(SQ + 1.); U, V = np.meshgrid(g_, g_)
def fine_part(part): x = (part[:, 0, None, None] * TILE + U[None]).ravel(); z = (part[:, 1, None, None] * TILE + V[None]).ravel(); return ground(x, z).reshape(len(part), -1).astype('f4')
c_ = (np.arange(N) + .5) * SIZE / N - SIZE / 2
def coarse_part(j): return ground(np.tile(c_, len(c_[j:j + 48])), np.repeat(c_[j:j + 48], N), 1200.).reshape(-1, N).astype('f4')
if __name__ == '__main__':
    want = set(); keep = {}
    for l in lines:
        if l['old']: continue
        far = 92. if l['divided'] else 70.; q = l['p'][::max(1, int(20 / l['gap']))]; want |= {(int(i), int(j)) for a in np.linspace(-far, far, 5) for b in np.linspace(-far, far, 5) for i, j in np.floor((q + (a, b)) / TILE)}
    for x, z, a, e in LEVEL.values():  # rest areas, the casino, the street of the towers: they reach far from the road
        l = lines[0]; i = int(np.hypot(*(l['p'] - (np.array([x, z]) * 1000 - MID)).T).argmin()); q = l['p'][np.arange(i + int(a / l['gap']), i + int(e / l['gap']) + 1, 5) % len(l['p'])]; want |= {(int(i), int(j)) for a in np.linspace(-230, 230, 9) for b in np.linspace(-230, 230, 9) for i, j in np.floor((q + (a, b)) / TILE)}
    for name, o in olds.items():  # the old maps' own tiles, as they are wherever nothing new comes near and the land around them is their own
        shift = np.round(o.at / TILE).astype(int); mid = (o.keys + shift + .5) * TILE; w = np.where(np.isfinite(T_park.query(mid, distance_upper_bound=390)[0]), 1, 0) if name == 'racepark' else nd.minimum_filter(own[name], 7)[((mid[:, 1] + MID[1]) / K).astype(int).clip(0, 1499), ((mid[:, 0] + MID[0]) / K).astype(int).clip(0, 2579)]; away = T_new.query(mid)[0] > 185
        for n in range(len(o.keys)):
            k = tuple(int(v) for v in o.keys[n] + shift)
            if w[n] >= .9995 and away[n]: keep[k] = (name, n)
            want.add(k)
    print(len(want), 'fine tiles,', len(keep), 'of them as they were', flush=True); todo = np.array(sorted(want - set(keep)))
    with Pool(4) as pool: tiles = np.concatenate(pool.map(fine_part, [todo[s:s + 100] for s in range(0, len(todo), 100)], chunksize=1)); coarse = np.concatenate(pool.map(coarse_part, range(0, N, 48), chunksize=1))
    low = float(np.floor(coarse.min())); st = max(.002, (float(coarse.max()) - low + 1) / 65535); base = tiles.min(1) - .01; keys = np.concatenate([todo, np.array(list(keep))]); lows = np.concatenate([base, [olds[a].base[n] + olds[a].up for a, n in keep.values()]]); total = sum(len(l['p']) for l in lines); first = 0; solids, pads = [], []
    for o in olds.values(): s, p = o.solids, o.pads; s[:, :2] += o.at; p[:, :2] += o.at; p[:, 4] += o.up; solids.append(s); pads.append(p)
    solids, pads = np.concatenate(solids).astype('<f4'), np.concatenate(pads).astype('<f4'); P = olds['racepark']; lap = P.head[12] + sum(len(l['p']) for l in lines[:next(i for i, l in enumerate(lines) if l['old'] == 'racepark')])
    with open(OUT, 'wb') as f:
        f.write(struct.pack('<16i', 0x45444952, 3, total, len(lines), N, len(keys), SQ, len(solids), len(pads), 0, 0, 1, lap, 0, 0, 0)); f.write(struct.pack('<8f', SIZE, low, st, TILE, .36, P.nums[5] + P.at[0], P.nums[6] + P.at[1], P.nums[7]))
        for l in lines: f.write(struct.pack('<3i5f', first, len(l['p']), int(bool(l['loop'])) | 2 * bool(l['divided']) | 4 * bool(l['oneway']) | 8 * (l['old'] == 'racepark'), l['gap'], *l['lanes'])); first += len(l['p'])
        for l in lines: a = np.zeros(len(l['p']), dtype=[('f', '<f4', 9), ('b', 'u1', 4)]); a['f'] = np.column_stack([l['p'][:, 0], l['y'], l['p'][:, 1], l['d'], l['bank'], l['half'], l['edge'][-1], l['edge'][1]]); a['b'] = np.column_stack([l['kind'], l['guard'][-1], l['guard'][1], l['open']]); f.write(a.tobytes())
        f.write(solids.tobytes()); f.write(pads.tobytes()); f.write(np.round((coarse - low) / st).astype('<u2').tobytes()); head = np.zeros(len(keys), dtype=[('k', '<i4', 2), ('l', '<f4')]); head['k'] = keys; head['l'] = lows; f.write(head.tobytes()); f.write(np.clip(np.round((tiles - base[:, None]) * 100), 0, 65535).astype('<u2').tobytes()); [f.write(olds[a].fine[n].tobytes()) for a, n in keep.values()]
    print('%.0f MB, land from %.0f to %.0f m' % (open(OUT, 'rb').seek(0, 2) / 1e6, coarse.min(), coarse.max()))
