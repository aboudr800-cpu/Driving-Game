"""Which country is where on the big map, and the water that lies in it: what the game asks when it grows plants, lays the ground and draws the map.
    python tools/world/regions.py WORK <world.ride> unreal/Data/world.lands unreal/Import/City
After ride.py. world.lands: 'LAND', across, down (i32), then the west and north edge, the size of a square, where the canyon's and the forest's own middles lie (x, z, x, z) and how much higher the forest is (f32); then for every square a byte each of canyon and forest, 0 to 255, and one for the water that would lie there: 0 the sea at 0 m, 1 the forest's lake at 20 m, 2 the mountain lake at 210 m, 9 none.
Also writes world.names beside it, what the map screen calls places, roads and neighborhoods (stops.py's world_stops.json must lie in DIR/../StopParts), and the water itself, world_water.json and SM_World_Water*.rmesh, for unreal_city.py."""
import json, os, pickle, struct, sys, numpy as np
from scipy import ndimage as nd
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from level import HOMES
WORK, FROM, TO, DIR = sys.argv[1:5]; MID = np.array([18048., 10496.]); K, C = 14., 64.; LEVELS = (0., 20., 210.); z = np.load(WORK + '/w2.npz')
b = np.memmap(FROM, 'u1', 'r'); H = struct.unpack('<16i', b[:64].tobytes()); F = struct.unpack('<8f', b[64:96].tobytes()); N = H[4]; o = 96 + 32 * H[3] + 40 * H[2] + 24 * H[7] + 36 * H[8]; land = np.frombuffer(b, '<u2', N * N, o).reshape(N, N).astype('f4') * F[2] + F[1]; g = F[0] / N
W, D = int(36096 // C), int(20992 // C); x = (np.arange(W) + .5) * C - MID[0]; zz = (np.arange(D) + .5) * C - MID[1]; X, Z = np.meshgrid(x, zz)
at = lambda a, x, z_: nd.map_coordinates(a.astype('f4'), [(z_ + MID[1]) / K - .5, (x + MID[0]) / K - .5], order=1, mode='nearest')
ground = lambda x, z_: nd.map_coordinates(land, [(z_ + F[0] / 2) / g - .5, (x + F[0] / 2) / g - .5], order=1, mode='nearest')
dry, wood = at(nd.gaussian_filter(z['wc'], 4), X, Z), at(nd.gaussian_filter(z['wf'], 4), X, Z); lowest = nd.minimum_filter(ground(X, Z), 3)
lakes, _ = nd.label(z['lake']); code = np.full((D, W), 9, 'u1'); code[lowest < 3] = 0; far = max(1, int(150 / K))
for level, nr in ((20., 1), (210., 2)):
    half = lakes[:, :1400] if nr == 1 else lakes[:, 1400:]; name = np.bincount(half[half > 0]).argmax()  # the forest's in the west, the mountains' in the east
    code[(at(nd.binary_dilation(lakes == name, iterations=far), X, Z) > .3)] = nr
open(TO, 'wb').write(b'LAND' + struct.pack('<2i8f', W, D, -MID[0], -MID[1], C, 5824 - MID[0], 15232 - MID[1], 5632 - MID[0], 4608 - MID[1], 20.) + np.stack([np.clip(dry * 255, 0, 255), np.clip(wood * 255, 0, 255), code], 2).round().astype('u1').tobytes())
# ---- the water: squares wherever the land is under it, long ones where the sea is open. A piece for every four kilometres, so that what is far off need not be drawn
files, things = [], []
for nr, level in enumerate(LEVELS):
    s = C if nr == 0 else C / 2; w, d = int(36096 // s), int(20992 // s); X_, Z_ = np.meshgrid((np.arange(w) + .5) * s - MID[0], (np.arange(d) + .5) * s - MID[1]); under = np.zeros((d, w), bool)
    for e in (-.5, 0, .5):
        for q in (-.5, 0, .5): under |= ground(X_ + e * s, Z_ + q * s) < level + .8
    here = nd.zoom(code, (d / D, w / W), order=0) == nr if nr else np.ones((d, w), bool); under &= here
    big = int(4096 // s)
    for j0 in range(0, d, big):
        for i0 in range(0, w, big):
            u = under[j0:j0 + big, i0:i0 + big]
            if not u.any(): continue
            quads = []
            for j in range(len(u)):
                e = np.flatnonzero(np.diff(np.r_[0, u[j], 0].astype(int))); quads += [(i, j, k, j + 1) for i, k in zip(e[::2], e[1::2])]
            merged = {}
            for i, j, k, j1 in quads:  # rows that are alike become one
                if (i, k) in merged and merged[i, k][-1][1] == j: merged[i, k][-1][1] = j1
                else: merged.setdefault((i, k), []).append([j, j1])
            q = np.array([(i, a, k, c) for (i, k), v in merged.items() for a, c in v], float) * s; m = len(q); V = np.concatenate([np.c_[q[:, a], q[:, c], q[:, 0] * 0, q[:, 0] * 0, q[:, 0] * 0, q[:, 0] * 0 + 1, q[:, a] / 10, q[:, c] / 10] for a, c in ((0, 1), (2, 1), (2, 3), (0, 3))]).astype('<f4'); n = np.arange(m); T = np.r_[np.c_[n, n + 2 * m, n + m], np.c_[n, n + 3 * m, n + 2 * m]].astype('<i4'); name = f'SM_World_Water{len(files)}'
            open(f'{DIR}/{name}.rmesh', 'wb').write(b'RMSH' + struct.pack('<2i', len(V), 1) + b'Water'.ljust(64, b'\0') + struct.pack('<i', T.size) + V.tobytes() + T.tobytes()); files.append(name); things.append([name, i0 * s - MID[0], level, j0 * s - MID[1]])
a, e, d = 18048., 10496., 60000.; ends = [(j * C - MID[1], (j + 1) * C - MID[1], s) for s, col in ((-1, 0), (1, -1)) for j in np.flatnonzero(lowest[:, col] < -3)]  # the open sea beyond the map, out to the horizon
q = np.array([(-d, e, d, d)] + [((-d, z0, -a, z1) if s < 0 else (a, z0, d, z1)) for z0, z1, s in ends]); m = len(q); n = np.arange(m); V = np.concatenate([np.c_[q[:, i], q[:, j], q[:, 0] * 0, q[:, 0] * 0, q[:, 0] * 0, q[:, 0] * 0 + 1, q[:, i] / 10, q[:, j] / 10] for i, j in ((0, 1), (2, 1), (2, 3), (0, 3))]).astype('<f4'); T = np.r_[np.c_[n, n + 2 * m, n + m], np.c_[n, n + 3 * m, n + 2 * m]].astype('<i4')
name = f'SM_World_Water{len(files)}'; open(f'{DIR}/{name}.rmesh', 'wb').write(b'RMSH' + struct.pack('<2i', len(V), 1) + b'Water'.ljust(64, b'\0') + struct.pack('<i', T.size) + V.tobytes() + T.tobytes()); files.append(name); things.append([name, 0, 0, 0])
json.dump(things, open(f'{DIR}/world_water.json', 'w')); print('%d by %d squares: canyon %.0f%%, forest %.0f%%; water in' % (W, D, (dry > .5).mean() * 100, (wood > .5).mean() * 100), len(files), 'pieces')
# ---- names
OLD = {'canyon 0': 'Canyon Coast Road', 'canyon 1': 'Dry Creek Road', 'canyon 2': 'Rim Road', 'canyon 3': 'Bluff Cutoff', 'racepark 6': '', **{f'forest {k}': n for k, n in enumerate(('Timber Loop', 'Switchback Pass', 'Lakeside Road', 'Lookout Road', 'Cedar Hollow'))}, **{f'racepark {k}': n for k, n in enumerate(('Quarter Mile', 'The Circuit', 'Return Road', 'Pit Lane', 'Paddock Road', 'Entrance'))}}
rows = []; lines = pickle.load(open(WORK + '/lines.pkl', 'rb'))[0]
for k, l in enumerate(lines):
    name = l['name'] if isinstance(l, dict) else l.name; ramp = name.endswith((' +', ' -')); rows.append(f'road {k} {OLD.get(name, "" if ramp else name)}'.rstrip())
for name, p in json.load(open(DIR + '/../StopParts/world_stops.json'))['photos'].items(): rows.append('%s %.1f %.1f %s' % ('gas' if name.endswith(('Gas', 'Rest Area')) else 'food' if name in ('Casino', 'Seaside Diner') else 'photo', *p['park'][:2], name))
rows += ['photo %d %d Drag Strip' % (12992 - 60, -960), 'food %d %d Paddock and Dyno' % (12988, -893), 'photo %d %d The Circuit' % (12823, -2158)]
rows += ['area %d %d %s' % (x * 1000 - MID[0], q * 1000 - MID[1], n) for n, (x, q, _) in HOMES.items()]
open(os.path.splitext(TO)[0] + '.names', 'w', newline='\n').write('\n'.join(rows) + '\n'); print(len(rows), 'names')
