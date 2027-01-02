"""Where does a new map differ from the one whose ground stands in Unreal? So that only that is made again.
    python tools/world/changed.py <world.ride as it was> <as it is now> <ground.json>
Writes {"how": "same" | "spots" | "all", "moved": have the roads' points another number, "spots": [[road point, metres round it], ...], "squares": how many}. Whatever it does not know for certain becomes "all"."""
import json, struct, sys, numpy as np
MOST = 2000  # of the seven thousand squares; with more, all of them is not much longer
def read(path):
    b = open(path, 'rb').read(); H = struct.unpack('<16i', b[:64]); n, L, N, Tn, Sq = H[2:7]; o = 96 + 32 * L; m = {}; m['rest'] = [b[:20] + b[24:28] + b[32:o]]  # without how many squares and how many solid things
    m['P'] = np.frombuffer(b, '<u1', n * 40, o).reshape(n, 40); f = np.frombuffer(b, dtype=[('f', '<f4', 9), ('b', 'u1', 4)], count=n, offset=o)['f']; m['x'], m['z'] = f[:, 0].astype(float), f[:, 2].astype(float); o += n * 40; o += H[7] * 24; k = H[8] * 36; m['rest'].append(b[o:o + k]); o += k  # solid things (houses, fences, posts) are only for driving and walking: nothing that makes ground asks for them, and one new house shuffles all of them
    m['C'] = np.frombuffer(b, '<u2', N * N, o).reshape(N, N); o += 2 * N * N; h = np.frombuffer(b, dtype=[('k', '<i4', 2), ('l', '<u4')], count=Tn, offset=o); o += 12 * Tn; T = np.frombuffer(b, "<u2", Tn * (Sq + 1) ** 2, o).reshape(Tn, (Sq + 1) ** 2); o += T.nbytes
    m['T'] = {tuple(a.tolist()): i for i, a in enumerate(h['k'])}; m['l'] = h['l']; m['t'] = T; Tw, Th = H[9:11]; m['rest'].append(b[o:o + 12]); m['town'] = np.frombuffer(b, 'u1', Tw * Th, o + 12).reshape(Th, Tw) if Tw and Th else np.zeros((0, 0), 'u1'); m['at'] = struct.unpack('<3f', b[o:o + 12]) if Tw and Th else (0, 0, 1); m['size'], m['tile'], m['n'], m['N'] = *struct.unpack('<8f', b[64:96])[0:4:3], n, N; return m
def compare(a, b):
    if a['n'] != b['n']: return dict(how='all', moved=True, why='roads were added or taken away')
    if a['rest'] != b['rest'] or a['town'].shape != b['town'].shape: return dict(how='all', moved=False, why='something else than ground and road is different')  # which roads meet, yards, where the town's squares begin: reaches further than its own place
    at = []  # boxes: x0, z0, x1, z1
    for i in np.nonzero((a['P'] != b['P']).any(1))[0]: at += [(m['x'][i] - 30, m['z'][i] - 30, m['x'][i] + 30, m['z'][i] + 30) for m in (a, b)]
    g = b['size'] / (b['N'] - 1)
    for j, i in np.argwhere(a['C'] != b['C']): x, z = i * g - b['size'] / 2, j * g - b['size'] / 2; at.append((x - g, z - g, x + g, z + g))
    for j, i in np.argwhere(a['town'] != b['town']): x, z, w = b['at']; at.append((x + (i - 1) * w, z + (j - 1) * w, x + (i + 2) * w, z + (j + 2) * w))  # under a town the ground lies lower and nothing grows: there and next to it
    s = b['tile']
    for k in a['T'].keys() | b['T'].keys():
        p, q = a['T'].get(k), b['T'].get(k)
        if p is None or q is None or a['l'][p] != b['l'][q] or (a['t'][p] != b['t'][q]).any(): at.append((k[0] * s, k[1] * s, k[0] * s + s, k[1] * s + s))
    if not at: return dict(how='same', moved=False)
    box = np.array(at) + [-2, -2, 2, 2]; todo = {(i, j) for x0, z0, x1, z1 in box for i in range(int(x0 // 64), int(x1 // 64) + 1) for j in range(int(z0 // 64), int(z1 // 64) + 1)}; n = len(todo)  # the slope at the edge of a square asks its neighbor
    if n > MOST: return dict(how='all', moved=False, why=f'{n} squares are different')
    spots, left = [], set(todo)
    while left:  # what lies together, but never more than some 600 metres of it
        first = min(left); group = [q for q in left if max(abs(q[0] - first[0]), abs(q[1] - first[1])) <= 4]; G = np.array(group); lo, hi = G.min(0) * 64., (G.max(0) + 1) * 64.; mid = (lo + hi) / 2
        k = int(np.argmin(np.maximum(abs(b['x'] - mid[0]), abs(b['z'] - mid[1])))); p = np.array([b['x'][k], b['z'][k]]); reach = float(np.maximum(abs(lo - p), abs(hi - p)).max()) - 1  # one metre less: squares that only touch stay
        if reach > 1500: return dict(how='all', moved=False, why=f'the ground at {mid[0]:.0f}, {mid[1]:.0f} lies far from any road')
        spots.append([k, round(max(reach, 1), 1)]); left -= set(group)
    return dict(how='spots', moved=False, spots=spots, squares=n)
if __name__ == '__main__':
    try: r = compare(read(sys.argv[1]), read(sys.argv[2]))
    except FileNotFoundError as e: r = dict(how='all', moved=False, why=f'{e.filename} is not there')
    json.dump(r, open(sys.argv[3], 'w')); print({'same': 'The ground is the same.', 'all': 'All of the ground: ' + r.get('why', '')}.get(r['how']) or f"{r['squares']} squares of ground at {len(r['spots'])} places are different.")
