"""What is under a car on the suspension page: a coilover taken apart into what stays with the wheel, what stays with the car and the two springs between them, and plain rods, joints and posts for the shaker.
    python tools/unreal/make_chassis.py unreal/Import/People/goods/coilover.glb unreal/Import/Chassis        (after fetch_people.py)
The coilover: "Motorcycle Rear Shock Absorber" by praybeytdolan, CC BY 4.0 (STORE_CREDITS.md). Along Z, the lower eye at 0, metres as it lies in the file (.714 from eye to eye); the springs begin at 0 and are 1 long. X = its front."""
import json, os, struct, sys, numpy as np
SRC, OUT = sys.argv[1:3]; os.makedirs(OUT, exist_ok=True); LIST, SKINS = [], {}
b = open(SRC, 'rb').read(); L = struct.unpack('<I', b[12:16])[0]; g = json.loads(b[20:20 + L]); d = b[28 + L:]; up = {c: i for i, n in enumerate(g['nodes']) for c in n.get('children', [])}; TY = {5123: '<u2', 5125: '<u4', 5126: '<f4'}
def rd(i): a = g['accessors'][i]; v = g['bufferViews'][a['bufferView']]; w = dict(SCALAR=1, VEC2=2, VEC3=3)[a['type']]; t = np.dtype(TY[a['componentType']]); return np.ndarray((a['count'], w), t, d, v.get('byteOffset', 0) + a.get('byteOffset', 0), (v.get('byteStride', w * t.itemsize), t.itemsize)).copy()
def world(i): m = np.array(g['nodes'][i]['matrix']).reshape(4, 4).T if 'matrix' in g['nodes'][i] else np.eye(4); return world(up[i]) @ m if i in up else m
def piece(nr):  # theirs is y up; Unreal's X = z, Y = -x, Z = y
    i = next(i for i, n in enumerate(g['nodes']) if n['name'] == f'Object_{nr}'); p = g['meshes'][g['nodes'][i]['mesh']]['primitives'][0]; M = world(i); P = rd(p['attributes']['POSITION']) @ M[:3, :3].T + M[:3, 3]; N = rd(p['attributes']['NORMAL']) @ np.linalg.inv(M[:3, :3]); m = g['materials'][p['material']]; q = m['pbrMetallicRoughness']; slot = {'Copper': 'Copper', 'Rubber': 'Rubber', 'Chrome': 'Chrome'}.get(m['name'].split('.')[0], 'Spring' if 'Spring' in m['name'] else 'Gold')
    SKINS.setdefault(slot, dict(colour=[float(v) for v in q.get('baseColorFactor', [1, 1, 1])[:3]], metal=q.get('metallicFactor', 1.), rough=q.get('roughnessFactor', .4))); P = np.stack([P[:, 2], -(P[:, 0] + .1117), P[:, 1] + .224], 1); N = np.stack([N[:, 2], -N[:, 0], N[:, 1]], 1); return slot, P, N, rd(p['indices']).reshape(-1, 3).astype('i8')
def write(name, parts):
    V, I, S, base = [], [], [], 0; by = {}; [by.setdefault(p[0], []).append(p[1:]) for p in parts]
    for slot, ps in by.items():
        n = 0
        for P, N, T in ps: f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); w = (f * N[T[:, 0]]).sum(1) > 0; T = T.copy(); T[w] = T[w][:, ::-1]; ang = np.arctan2(P[:, 1], P[:, 0]) / 6.2832; V.append(np.c_[P, N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12), ang, P[:, 2]]); I.append(T.ravel() + base); base += len(P); n += T.size
        S.append((slot, n))
    V, I = np.concatenate(V).astype('<f4'), np.concatenate(I).astype('<i4')
    with open(f'{OUT}/SM_{name}.rmesh', 'wb') as w: w.write(b'RMSH' + struct.pack('<2i', len(V), len(S))); [w.write(s.encode().ljust(64, b'\0') + struct.pack('<i', n)) for s, n in S]; w.write(V.tobytes() + I.tobytes())
    LIST.append(dict(name=name, slots=[s for s, _ in S], triangles=len(I) // 3)); q = np.ptp(V[:, :3], 0); print(f'{name}: {len(I) // 3:,} triangles, {q[0]:.3f} x {q[1]:.3f} x {q[2]:.3f}, from {V[:, 2].min():.3f}')
unit = lambda p, slot=None: [(slot or s, (P - [0, 0, P[:, 2].min()]) / [1, 1, np.ptp(P[:, 2])], N * [1, 1, np.ptp(P[:, 2])], T) for s, P, N, T in p]
write('CoilLow', [piece(n) for n in (64, 66, 72, 74, 76, 86)]); write('CoilTop', [piece(n) for n in (78, 80, 82, 84, 68, 92)]); write('CoilRing', [(s, P - [0, 0, .415], N, T) for s, P, N, T in [piece(70)]]); write('CoilMain', unit([piece(88)], 'Main')); write('CoilTender', unit([piece(90)], 'Spring'))
eye = [piece(n) for n in (72, 74, 76)]; write('Joint', [(('Chrome' if s == 'Gold' else s), P, N, T) for s, P, N, T in eye]); SKINS['Main'] = dict(SKINS['Spring'])
def turned(prof, slot, n=40): a = np.linspace(0, 2 * np.pi, n + 1); p = np.array(prof, 'f8'); t = np.gradient(p, axis=0); m = np.c_[t[:, 1], -t[:, 0]]; m /= np.maximum(np.linalg.norm(m, axis=1, keepdims=True), 1e-9); P = np.stack([p[:, :1] * np.cos(a), p[:, :1] * np.sin(a), np.repeat(p[:, 1:], n + 1, 1)], -1); N = np.stack([m[:, :1] * np.cos(a), m[:, :1] * np.sin(a), np.repeat(m[:, 1:], n + 1, 1)], -1); i, j = np.meshgrid(np.arange(len(p) - 1), np.arange(n), indexing='ij'); q = (i * (n + 1) + j).ravel(); return slot, P.reshape(-1, 3), N.reshape(-1, 3), np.r_[np.c_[q, q + 1, q + n + 2], np.c_[q, q + n + 2, q + n + 1]]
write('Rod', [turned([(1, 0), (1, .02), (1, .5), (1, .98), (1, 1)], 'Steel')])  # one metre long and a metre thick, for the game to scale
write('Post', [turned([(.001, 0), (.20, 0), (.205, -.004), (.205, -.030), (.200, -.034), (.075, -.036), (.075, -.06), (.055, -.062), (.055, -.75), (.001, -.75)], 'Steel', 72), turned([(.206, -.010), (.2085, -.012), (.2085, -.022), (.206, -.024)], 'Mark', 72)])
SKINS |= dict(Steel=dict(colour=[.42, .43, .45], metal=1., rough=.34), Mark=dict(colour=[1., .20, .03], metal=0., rough=.5)); json.dump(dict(things=LIST, skins=SKINS), open(f'{OUT}/chassis.json', 'w'), indent=1)
