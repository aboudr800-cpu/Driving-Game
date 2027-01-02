"""Which part of a cabin is which (seats, inserts, dash, steering wheel, carpet, headliner, trim, belts, stitching), written into the car parts that car_parts.py made, so that the game can trim each of them by itself.
    python3 tools/unreal/cabin_zones.py [car ...]        unreal/Import/CarParts/<car>, all of them if none is named
The marks come from the cars branch (src/interiors/<car>.bin: a zone for every triangle of the model; the prize car that is no race car has its by material, PRIZE below). A triangle of ours is found by where its corners are.
In the files: two more numbers for every point, behind everything else, which Unreal takes as a second pair of picture places: zone (1 to 9 as in Cabin/Trim.h, 0 for what stays as it is) + 16 x marks, and how light the plain ground of that panel is in its picture, 0 to 1. Marks: 1 stitches are drawn on it, 2 its picture is a cloth of its own and makes way, 4 nobody sits there (no holes in the leather), 8 lettering made for a black seat, 16 no shading out of its picture, 32 nothing of its picture stays.
No material is cut in two, so a car costs nothing more to draw. parts.json gets `zoned`: which materials have such parts, and `cabin`: which zones the car has."""
import glob, gzip, json, os, struct, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE)); CARS = os.path.join(ROOT, 'unreal', 'Import', 'ride-cars', 'src'); PARTS = os.path.join(ROOT, 'unreal', 'Import', 'CarParts')
ZONES = ['keep', 'main', 'insert', 'dash', 'wheel', 'carpet', 'roof', 'trim', 'belts', 'stitch']
# The prize cars' models name their materials by what they are.
PRIZE = {'sp3': {'Alcantra2': 'main', 'Alcantra': 'main', 'Alcantra_0': 'main', 'Seat_1': 'main', 'Seat_2': 'insert', 'Leather_Dot': 'insert', 'Leather_Alcnt': 'dash', 'Leather_Alcnt_2': 'dash', 'Leather_Alcnt_Black': 'dash', 'Leather': 'wheel', 'Floor': 'carpet', 'Seat_Belt': 'belts', 'Stitch': 'stitch', 'Metal_INT': 'trim'}}
base = lambda cid: cid.split('_')[0]

def model(cid):
    """Every triangle of the model that has a zone: its corners in Unreal's measure and axes, zone, marks and light."""
    raw = gzip.open(f'{CARS}/models/{cid}.bin').read(); n = struct.unpack('<I', raw[:4])[0]; h = json.loads(raw[4:4 + n]); d = raw[4 + n:]; b = gzip.open(f'{CARS}/interiors/{cid}.bin').read(); n = struct.unpack('<I', b[:4])[0]; head = json.loads(b[4:4 + n]); marks = b[4 + n:]; out = []
    for z in head['parts']:
        p = h['parts'][z['part']]; v = np.frombuffer(d, '<u2', p['verts'] * 4, p['pos']).reshape(-1, 4)[:, :3] / 65535 * np.array(p['size']) + p['lo']; t = np.frombuffer(d, '<u4' if p.get('wide') else '<u2', p['tris'] * 3, p['idx']).reshape(-1, 3); mark, tone, also = (np.frombuffer(marks, 'u1', z['tris'], z['at'] + z['tris'] * k).astype(int) for k in range(3)); c = v[t]
        out.append((p['group'], np.stack([-c[..., 2], c[..., 0], c[..., 1]], -1), mark & 15, (mark >> 4 & 3) | (also & 2) << 1 | (also & 8) | (mark >> 4 & 4) << 2 | (also & 1) << 5, tone, also & 4))
    return head.get('seam', [0, 0, 0]), out

def read(path):
    b = open(path, 'rb').read(); nv, ns = struct.unpack('<2i', b[4:12]); S = [(b[12 + k * 68:76 + k * 68].rstrip(b'\0').decode(), struct.unpack('<i', b[76 + k * 68:80 + k * 68])[0]) for k in range(ns)]; at = 12 + ns * 68
    V = np.frombuffer(b, '<f4', nv * 8, at).reshape(-1, 8); n = sum(c for _, c in S); I = np.frombuffer(b, '<i4', n, at + nv * 32).reshape(-1, 3); at += nv * 32 + n * 4; return V, I, S, np.frombuffer(b, '<f4', nv * 2, at).reshape(-1, 2) if len(b) >= at + nv * 8 else None
def write(path, V, sections, Z):
    with open(path, 'wb') as f: f.write(b'RMSH' + struct.pack('<2i', len(V), len(sections))); [f.write(s.encode().ljust(64, b'\0') + struct.pack('<i', t.size)) for s, t in sections]; f.write(V.astype('<f4').tobytes() + b''.join(t.astype('<i4').tobytes() for _, t in sections) + Z.astype('<f4').tobytes())

def cut(V, T, up):  # triangles that cross the level line become two or three that do not: gives back the points, the triangles and whether each is above
    z = V[:, 2]; side = z[T] > up; n = side.sum(1); whole = (n == 0) | (n == 3); out, above = [T[whole]], [n[whole] == 3]; more = []; k = len(V)
    for t, s in zip(T[~whole], side[~whole]):
        i = int(np.argmax(s if s.sum() == 1 else ~s)); a, b, c = t[i], t[(i + 1) % 3], t[(i + 2) % 3]; P = []
        for q in (b, c): w = (up - z[a]) / (z[q] - z[a]); P.append(V[a] * (1 - w) + V[q] * w)
        more += P; p, q = k, k + 1; k += 2; out.append(np.array([[a, p, q], [p, b, c], [p, c, q]])); above.append(np.array([s[i], ~s[i], ~s[i]]))
    return (np.concatenate([V, np.array(more, 'f4')]) if more else V), np.concatenate(out), np.concatenate(above)

def mark(cid, say=print):
    folder = f'{PARTS}/{cid}'; info = json.load(open(f'{folder}/parts.json')); of = base(cid); steer = np.array(info['steering']['at']); count = np.zeros(10, int); zoned = set(info.get('zoned', []))
    if of in PRIZE: table, seam = None, None
    elif os.path.exists(f'{CARS}/interiors/{of}.bin'):
        from scipy.spatial import cKDTree
        seam, pieces = model(of); table = {}
        for where in ('steering', 'body'):
            own = [p for p in pieces if (p[0] == 'steering') == (where == 'steering')]
            if own: C = np.concatenate([p[1] for p in own]); table[where] = (cKDTree(C.mean(1)), C, *(np.concatenate([p[k] for p in own]) for k in range(2, 6)))
    else: return None
    for part in info['parts']:
        name = part['name']; path = f'{folder}/SM_{cid}_{name}.rmesh'
        if name.startswith(('wheel', 'spokes', 'still', 'fast', 'caliper', 'mod_', 'wiper', 'mirror')) or 'glass' in name: continue
        V, I, S, Z = read(path)
        if Z is not None: count += np.bincount(Z[I[:, 0], 0].astype(int) & 15, minlength=10); continue  # has its marks already
        wheel = name.startswith(('steering', 'paddle')); off = steer if wheel else hang(cid, name); out, key, tones, at = [], [], [], 0; where = 'steering' if wheel else 'body'
        for slot, c in S:
            T = I[at // 3:(at + c) // 3]; at += c; zone = np.zeros(len(T), int); bits, tone = zone.copy(), zone.copy()
            if table is None:
                if z := PRIZE[of].get(slot): zone[:] = ZONES.index(z); bits[:] = 2; tone[:] = 128
            elif where in table and len(T):
                tree, C, zs, bs, ts, split = table[where]; Q = V[T][:, :, :3] + (off if not wheel or np.abs(C).max() > .6 else 0); d, k = tree.query(Q.mean(1), distance_upper_bound=.0015); ok = np.isfinite(d); k = np.where(ok, k, 0); ok &= np.sqrt(((Q[:, :, None] - C[k][:, None]) ** 2).sum(-1)).min(2).max(1) < .0015
                zone, bits, tone = np.where(ok, zs[k], 0), bs[k], ts[k]; half = ok & (split[k] > 0)
                if half.any():  # the seam in open cloth: cut along the level line
                    low, high, up = seam; V, H, above = cut(V, T[half], up - off[2]); T = np.concatenate([T[~half], H]); b2, t2 = int(np.bincount(bits[half]).argmax()), int(np.median(tone[half])); zone = np.concatenate([zone[~half], np.where(above, int(high), int(low))]); bits = np.concatenate([bits[~half], np.full(len(H), b2)]); tone = np.concatenate([tone[~half], np.full(len(H), t2)])
            bits, tone = np.where(zone > 0, bits, 0), np.where(zone > 0, tone, 0); count += np.bincount(zone, minlength=10); out.append((slot, T)); key.append(zone + 16 * bits + 4096 * tone)
            if zone.any(): zoned.add(slot)
        A, K = np.concatenate([t for _, t in out]), np.concatenate(key)
        if not K.any(): continue
        corner = A.ravel().astype('i8') * (1 << 24) + np.repeat(K, 3); u, back = np.unique(corner, return_inverse=True); W = V[u >> 24]; k = u & 0xffffff; A = back.reshape(-1, 3); at, sections = 0, []  # where two zones meet, the points they share are doubled
        for slot, t in out: sections.append((slot, A[at:at + len(t)])); at += len(t)
        write(path, W, sections, np.stack([k % 4096, k // 4096 / 255], 1)); part['triangles'] = len(A)
    info['zoned'] = sorted(zoned); info['cabin'] = [z for z, c in zip(ZONES[1:], count[1:]) if c]; json.dump(info, open(f'{folder}/parts.json', 'w'), indent=1); say(f'{cid}: {len(zoned)} materials to trim, triangles ' + ', '.join(f'{z} {c}' for z, c in zip(ZONES, count))); return count

def hang(cid, name):
    """Where a part that moves hangs on the car, in Unreal's axes."""
    turn = lambda v: np.array([-v[2], v[0], v[1]]); side = -1 if name[-1] == 'R' else 1
    if name.startswith(('grip', 'lever')): box = json.load(open(os.path.join(HERE, 'door_handles.json'))).get(base(cid), {}).get('out' if name.startswith('grip') else 'in'); return turn(np.array(box['at']) * [side, 1, 1]) if box else np.zeros(3)
    g = open(os.path.join(ROOT, 'unreal', 'Import', 'Cars', cid + '.glb'), 'rb'); n = struct.unpack('<I', g.read(20)[12:16])[0]; q = next((q for q in json.loads(g.read(n))['nodes'] if q.get('name') == name), None)
    return turn(np.array(q['matrix'][12:15] if 'matrix' in q else q.get('translation', [0, 0, 0]))) if q else np.zeros(3)

def weaves():
    """Leather, perforated leather, suede, cloth, carbon, wood, aluminum, carpet and webbing, each a picture that repeats: how it leans in red and green, light and dark in blue, height in the fourth. Out of one sheet of the cars branch: heights on its left half, tones on its right."""
    from PIL import Image
    src, to = f'{CARS}/interiors/weaves.webp', os.path.join(ROOT, 'unreal', 'Import', 'Weaves')
    if not os.path.exists(src) or len(glob.glob(to + '/*.png')) == 9: return
    os.makedirs(to, exist_ok=True); A = np.asarray(Image.open(src).convert('RGB'))[..., 0].astype('f4'); N = 512
    for k in range(9): h, tone = A[k * N:k * N + N, :N], A[k * N:k * N + N, N:]; u, v = (np.roll(h, 1, 1) - np.roll(h, -1, 1)) / 96, (np.roll(h, 1, 0) - np.roll(h, -1, 0)) / 96; l = np.sqrt(u * u + v * v + 1); Image.fromarray(np.clip(np.stack([(u / l * .5 + .5) * 255, (v / l * .5 + .5) * 255, tone, h], 2) + .5, 0, 255).astype('u1')).save(f'{to}/T_Weave_{k}_M.png')

if __name__ == '__main__':
    weaves()
    for cid in sys.argv[1:] or sorted(os.path.basename(os.path.dirname(p)) for p in glob.glob(PARTS + '/*/parts.json')): mark(cid)
