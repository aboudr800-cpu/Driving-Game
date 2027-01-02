"""Turns the casino's two prize cars (tools/cars/prize, unpacked by its unpack.mjs) into what car_parts.py takes: one .glb and one .json a car, with the parts that move cut free: doors, steering wheel, wheels, calipers, mirrors and the window beside the driver.
    node tools/cars/prize/unpack.mjs tools/cars/prize/<file>.glb <folder>/<id>.glb        (sp3 and gt3r; prepare.mjs does it)
    python tools/unreal/prize_cars.py <folder> unreal/Import/Cars [ids]        (needs numpy)
The models look forward along +z. Here the car's own metres are x right, y up, z back, from the ground in the middle between the axles, so they are turned halfway round."""
import json, os, struct, sys, numpy as np
SRC, OUT = sys.argv[1:3]; TYPES = {5121: 'u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}; SIZES = dict(SCALAR=1, VEC2=2, VEC3=3, VEC4=4)
rows = lambda *l: [k for a in l for k in (range(a[0], a[1] + 1) if isinstance(a, tuple) else (a,))]
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)

class Model:
    """Every piece of the model, already turned round: its number, material, points, slopes, picture places and triangles."""
    def __init__(s, path):
        raw = open(path, 'rb').read(); n = struct.unpack('<I', raw[12:16])[0]; s.g = json.loads(raw[20:20 + n]); s.data = raw[28 + n:]; s.pieces = []; turn = np.diag([-1., 1., -1., 1.])
        for r in s.g['scenes'][s.g.get('scene', 0)]['nodes']: s.walk(r, turn)
    def read(s, i):
        a = s.g['accessors'][i]; v = s.g['bufferViews'][a['bufferView']]; k = SIZES[a['type']]; t = np.dtype(TYPES[a['componentType']]); o = v.get('byteOffset', 0) + a.get('byteOffset', 0); step = v.get('byteStride') or k * t.itemsize
        return np.lib.stride_tricks.as_strided(np.frombuffer(s.data, t, 1, o), (a['count'], k), (step, t.itemsize)).copy()
    def walk(s, i, M):
        n = s.g['nodes'][i]
        if 'matrix' in n: M = M @ np.array(n['matrix']).reshape(4, 4).T
        else:
            x, y, z, w = n.get('rotation', [0, 0, 0, 1]); Q = np.eye(4); Q[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) * np.array(n.get('scale', [1, 1, 1])); Q[:3, 3] = n.get('translation', [0, 0, 0]); M = M @ Q
        if 'mesh' in n:
            for p in s.g['meshes'][n['mesh']]['primitives']:
                a = p['attributes']; P = s.read(a['POSITION']) @ M[:3, :3].T + M[:3, 3]; N = unit(s.read(a['NORMAL']) @ np.linalg.inv(M[:3, :3])); U = s.read(a['TEXCOORD_0']) if 'TEXCOORD_0' in a else np.zeros((len(P), 2)); T = s.read(p['indices']).reshape(-1, 3).astype('i8')
                if np.linalg.det(M[:3, :3]) < 0: T = T[:, ::-1]
                s.pieces.append((int(n['name'].split('_')[1]), s.g['materials'][p['material']]['name'], P, N, U, T))
        for c in n.get('children', []): s.walk(c, M)

def islands(P, T):  # which triangles hang together, and the box round each such island
    same = np.unique(np.round(P * 5000).astype('i8'), axis=0, return_inverse=True)[1].reshape(-1); e = same[T]; of = np.arange(same.max() + 1)
    while True:
        low = of[e].min(1); new = of.copy(); np.minimum.at(new, e.ravel(), np.repeat(low, 3)); new = new[new]
        if (new == of).all(): break
        of = new
    l, k = np.unique(of[e[:, 0]], return_inverse=True); lo, hi = np.full((len(l), 3), 9.), np.full((len(l), 3), -9.); Q = P[T]; np.minimum.at(lo, k, Q.min(1)); np.maximum.at(hi, k, Q.max(1)); return k, lo, hi
def within(line, q):  # whether a spot lies inside a closed line
    r = np.zeros(len(q), bool)
    for (x0, y0), (x1, y1) in zip(line, np.roll(line, -1, 0)): c = (y0 > q[:, 1]) != (y1 > q[:, 1]); r[c] ^= q[c, 0] < (x1 - x0) * (q[c, 1] - y0) / (y1 - y0) + x0
    return r

class Car:
    """Gathers triangles by part and material, and writes them."""
    def __init__(s, model, cid, name, mid, ground): s.m, s.id, s.name, s.mid, s.ground, s.parts, s.mats, s.at = model, cid, name, mid, ground, {}, {}, {}
    def add(s, part, mat, P, N, U, T):
        if len(T): keep, back = np.unique(T, return_inverse=True); s.parts.setdefault(part, {}).setdefault(mat, []).append((P[keep] - [0, s.ground, s.mid], N[keep], U[keep], back.reshape(-1, 3)))
    def cloth(s, P, N, T):  # picture places in metres, laid on from the side each triangle faces most
        k = np.argmax(np.abs(unit(np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]))), 1); key = T + len(P) * k[:, None]; own, back = np.unique(key, return_inverse=True); of, k = own % len(P), own // len(P); Q = P[of]; return Q, N[of], np.where((k == 1)[:, None], Q[:, [0, 2]], np.where((k == 0)[:, None], Q[:, [2, 1]], Q[:, [0, 1]])), back.reshape(-1, 3)
    def box(s, part): Q = np.concatenate([p[0] for l in s.parts[part].values() for p in l]); return Q.min(0), Q.max(0)
    def write(s, steering, axis, about):
        g = dict(asset=dict(version='2.0', generator='prize_cars.py'), scene=0, scenes=[dict(nodes=[])], nodes=[], meshes=[], materials=[], textures=[], images=[], accessors=[], bufferViews=[], buffers=[]); blob = bytearray(); taken = {}
        def view(b): blob.extend(b'\0' * (-len(blob) % 4)); g['bufferViews'].append(dict(buffer=0, byteOffset=len(blob), byteLength=len(b))); blob.extend(b); return len(g['bufferViews']) - 1
        def numbers(a, kind, t): d = dict(bufferView=view(a.astype(t).tobytes()), componentType=5126 if t == '<f4' else 5125, count=len(a), type=kind); d.update(dict(min=a.min(0).tolist(), max=a.max(0).tolist()) if kind == 'VEC3' else {}); g['accessors'].append(d); return len(g['accessors']) - 1
        def picture(t):
            i = s.m.g['textures'][t]['source']
            if i not in taken: im = s.m.g['images'][i]; v = s.m.g['bufferViews'][im['bufferView']]; o = v.get('byteOffset', 0); taken[i] = len(g['images']); g['images'].append(dict(bufferView=view(s.m.data[o:o + v['byteLength']]), mimeType=im['mimeType'])); g['textures'].append(dict(source=taken[i]))
            return dict(index=taken[i])
        order, listed = {}, []
        for name in {k: 1 for p in s.parts.values() for k in p}:
            q = dict(s.mats[name]); order[name] = len(order); p = dict(baseColorFactor=[*q.get('colour', (1, 1, 1)), q.get('opacity', 1)], metallicFactor=q.get('metal', 0), roughnessFactor=q.get('rough', .5)); e = dict(name=name, pbrMetallicRoughness=p, doubleSided=True)
            if q.get('map') is not None: p['baseColorTexture'] = picture(q['map'])
            if q.get('worn') is not None: p['metallicRoughnessTexture'] = picture(q['worn'])
            if q.get('normal') is not None: e['normalTexture'] = picture(q['normal'])
            if q.get('cut'): e.update(alphaMode='MASK', alphaCutoff=.5)
            if q.get('clear'): e['alphaMode'] = 'BLEND'
            if q.get('coat'): e['extensions'] = dict(KHR_materials_clearcoat=dict(clearcoatFactor=q['coat']))
            g['materials'].append(e); listed.append(dict(name=name, role=q.get('role', 'other')))
        radius = {}
        for part, mats in s.parts.items():
            at = np.array(s.at.get(part, [0, 0, 0]), float); made = []
            for mat, l in mats.items():
                base, P, N, U, T = 0, [], [], [], []
                for p, n, u, t in l: P.append(p - at); N.append(n); U.append(u); T.append(t + base); base += len(p)
                P, N, U, T = (np.concatenate(k) for k in (P, N, U, T)); made.append(dict(attributes=dict(POSITION=numbers(P.astype('f4'), 'VEC3', '<f4'), NORMAL=numbers(N.astype('f4'), 'VEC3', '<f4'), TEXCOORD_0=numbers(U.astype('f4'), 'VEC2', '<f4')), indices=numbers(T.reshape(-1, 1), 'SCALAR', '<u4'), material=order[mat]))
                if part.startswith('wheel_'): radius[part] = max(radius.get(part, 0), float(np.hypot(P[:, 1], P[:, 2]).max()))
            g['scenes'][0]['nodes'].append(len(g['nodes'])); g['nodes'].append(dict(name=part, mesh=len(g['meshes']), translation=[round(float(v), 5) for v in at])); g['meshes'].append(dict(primitives=made))
        used = {'KHR_materials_clearcoat'} if any('extensions' in m for m in g['materials']) else set(); g.update(extensionsUsed=sorted(used)) if used else None; blob.extend(b'\0' * (-len(blob) % 4)); g['buffers'] = [dict(byteLength=len(blob))]; j = json.dumps(g, separators=(',', ':')).encode(); j += b' ' * (-len(j) % 4); os.makedirs(OUT, exist_ok=True)
        with open(f'{OUT}/{s.id}.glb', 'wb') as f: f.write(struct.pack('<4s2I', b'glTF', 2, 28 + len(j) + len(blob)) + struct.pack('<I4s', len(j), b'JSON') + j + struct.pack('<I4s', len(blob), b'BIN\0') + blob)
        info = dict(name=s.name, materials=listed, wheels={k[6:]: dict(radius=round(r, 5), at=np.round(s.at[k], 5).tolist()) for k, r in radius.items()}, steering=dict(at=np.round(steering, 5).tolist(), axis=np.round(axis, 5).tolist()), **about); json.dump(info, open(f'{OUT}/{s.id}.json', 'w'), indent=1)
        print(f"{s.id}: {sum(len(p[3]) for q in s.parts.values() for l in q.values() for p in l) // 1000}k triangles, {len(s.parts)} parts, {len(listed)} materials, steering wheel at {info['steering']}"); [print(f"  {k}: {np.round(s.box(k), 3).tolist()}") for k in s.parts if k[:4] in ('door', 'mirr', 'whee', 'wind', 'wipe')]
def across(P, up=(0, 1, 0)):  # a flat thing's own directions: along it, up it, and out of it towards the driver
    n = np.linalg.svd(P - P.mean(0), full_matrices=False)[2][2]; n = n if n[2] > 0 else -n; x = unit(np.cross(up, n)); return x, np.cross(n, x), n
def onto(P, x, y):  # places in a picture that covers a flat thing, from its lower left corner
    a = np.stack([P @ x, P @ y], 1); lo, hi = a.min(0), a.max(0); return (a - lo) / (hi - lo), hi - lo, P.mean(0) + x * (lo[0] - P.mean(0) @ x) + y * (lo[1] - P.mean(0) @ y)

def sp3():
    M = Model(f'{SRC}/sp3.glb'); G = {m['name']: m for m in M.g['materials']}; by = {}
    for p in M.pieces: by.setdefault(p[0], []).append(p)
    tyre = lambda k: np.concatenate([p[2] for p in by[k]]); hub = {k: (tyre(n).min(0) + tyre(n).max(0)) / 2 for k, n in dict(FL=1821, RL=1857, FR=1893, RR=1929).items()}; ground = min(tyre(n)[:, 1].min() for n in (1821, 1857, 1893, 1929)); mid = (hub['FL'][2] + hub['RL'][2]) / 2
    c = Car(M, 'sp3', 'Ferrari Daytona SP3', mid, ground); o = np.array([0, ground, mid]); goes = {}
    for k, l in dict(steering_wheel=[(1088, 1193)], wheel_FL=[(1791, 1821), 1238], wheel_RL=[(1827, 1857), 1243, 1679, 1683, 1695, 1711], wheel_FR=[(1863, 1893), 1248], wheel_RR=[(1899, 1929), 1253, 1749, 1753, 1765, 1781], caliper_FL=[(1650, 1670)], caliper_RL=[(1675, 1715)], caliper_FR=[(1720, 1740)], caliper_RR=[(1745, 1785)], doorL=[(1935, 2046)], doorR=[(2053, 2158)], mirror0=[311], mirror1=[67], mirror2=[315]).items(): goes.update({i: k for i in rows(*l) if i not in goes})
    for k in hub: c.at['wheel_' + k] = c.at['caliper_' + k] = hub[k] - o
    c.at['doorL'], c.at['doorR'] = HINGE['sp3']; c.at['window'] = c.at['doorR']; rim = np.concatenate([p[2] for p in by[1096]]) - o; hold = np.concatenate([p[2] for p in by[1112]]) - o; _, _, axis = across(rim); c.at['steering_wheel'] = steer = hold.mean(0) + axis * ((rim.mean(0) - hold.mean(0)) @ axis)
    # What the game draws itself goes: the dead dials with their needle and warning lamps. So do films that lie exactly over something else, and a glass one cannot see.
    gone = {480, 484, 811, 815, 1075, 1079, *range(991, 1056), *range(1471, 1500), 323, 504, 1430}; film = {319: 323, 500: 504, 1426: 1430}; T_ = lambda n: (G[n].get('pbrMetallicRoughness', {}).get('baseColorTexture') or {}).get('index'); N_ = lambda n: (G[n].get('normalTexture') or {}).get('index'); F_ = lambda n: G[n].get('pbrMetallicRoughness', {}).get('baseColorFactor', [1, 1, 1, 1])[:3]
    soft = dict(metal=0, rough=.62, role='interior')
    own = {'Carpaint': dict(role='paint', colour=PAINT['sp3'], metal=0, rough=.3, coat=1, map=None, normal=None), 'Carbon_EXT': dict(role='carbon', name='kit_carbon', coat=1, map=None, normal=None), 'Glass': dict(role='glass', colour=(.85, .9, .9), opacity=.1, clear=1, map=None), 'window': dict(role='glass', colour=(.55, .68, .66), opacity=.22, clear=1, map=None), 'Internal_Glass': dict(role='glass', colour=(.6, .6, .6), opacity=.06, clear=1, map=None), 'Internal_Glass.001': dict(role='glass', colour=(.6, .6, .6), opacity=.06, clear=1, map=None),
        'Black_Plastic': dict(metal=0, rough=.38), 'Black_Plastic_0': dict(metal=0, rough=.42), 'Black_GLoss': dict(metal=0, rough=.12, coat=1, colour=(3., 3., 3.)), 'Black_GLoss_0': dict(metal=0, rough=.12, coat=1, colour=(3., 3., 3.)), 'Black_Base': dict(metal=0, rough=.55, colour=(.05, .05, .05), map=None), 'Black_Base_0': dict(metal=0, rough=.55, colour=(.06, .06, .06), map=None), 'Black_Mat_Int': dict(metal=0, rough=.78), 'Rubber': dict(metal=0, rough=.88, colour=(1., 1., 1.)),
        'Metal_Brushed': dict(metal=1, rough=.36), 'Metal_Brushed_0': dict(metal=1, rough=.36), 'Metal_Black': dict(metal=.85, rough=.42, colour=(2.2, 2.2, 2.2)), 'Chrome': dict(metal=1, rough=.08, role='chrome', colour=(3.4, 3.4, 3.4)), 'Chrome_0': dict(metal=1, rough=.12, role='rim', colour=(3., 3., 3.)), 'Chrome_Engine': dict(metal=1, rough=.2), 'Exhaust': dict(metal=1, rough=.2), 'Mirror': dict(role='mirror', metal=1, rough=.02),
        'Alloy_Silver': dict(role='rim', metal=.9, rough=.32, coat=1), 'TYRE': dict(role='tyre', metal=0, rough=.86), 'Caliper': dict(role='caliper', metal=0, rough=.3, coat=1), 'DISC': dict(metal=1, rough=.34, colour=(1.6, 1.6, 1.6)),
        # The cabin. The file calls leather and suede metal, which made the dash look like red foil.
        'Leather_Alcnt': dict(soft, rough=.7, colour=(.30, .018, .016)), 'Leather_Alcnt_2': dict(soft, rough=.8), 'Leather_Alcnt_Black': dict(soft, rough=.74, colour=(.6, .6, .6)), 'Leather': dict(soft, rough=.55, colour=(.012, .012, .012)), 'Leather_Dot': dict(soft, rough=.58), 'Alcantra': dict(soft, rough=.92), 'Alcantra_0': dict(soft, rough=.92), 'Alcantra2': dict(soft, rough=.92), 'Seat_1': dict(soft, rough=.86), 'Seat_2': dict(soft, rough=.86), 'Seat_Belt': dict(soft, rough=.8), 'Seat_Belt_Sticker': dict(soft, rough=.6), 'Floor': dict(soft, rough=.95), 'Plastic_INT': dict(soft, rough=.4), 'Plastic_INT_0': dict(soft, rough=.4), 'Metal_INT': dict(role='interior', metal=1, rough=.3, colour=(5., 5., 5.)), 'Button_tex': dict(soft, rough=.4), 'Carbon_Int': dict(role='carbon', name='kit_carbon', coat=1, map=None, normal=None), 'Carbon_Int_0': dict(role='carbon', name='kit_carbon', coat=1, map=None, normal=None), 'Chrome_Red': dict(role='interior', metal=.3, rough=.25, coat=1, colour=(.75, .75, .75)), 'Speaker': dict(soft, metal=.6, rough=.4),
        **{k: dict(cut=1, metal=0, rough=.5, role='interior') for k in ('Alpha', 'Stitch', 'BREMBO', 'Seat_Logo', 'Alpha_Cluster', 'Speaker_Door', 'Steer_Logo')}, 'material_54': dict(cut=1, metal=0, rough=.3), 'Grill': dict(metal=0, rough=.5, colour=(.03, .03, .03), map=None), 'Plat': dict(metal=0, rough=.4, role='plate')}
    G_ = lambda n: dict(dict(role='other', map=T_(n), normal=N_(n), colour=F_(n), metal=0, rough=.5), **own.get(n, {})); LAMP = dict(map=T_('material'), normal=None, colour=(1, 1, 1), metal=0, rough=.1, coat=0)
    for k, r in (('lamp_front', 'headlight'), ('lamp_rear', 'taillight'), ('lamp_brake', 'brakelight'), ('lamp_blink', 'light')): c.mats[k] = dict(LAMP, role=r)
    c.mats['Emblem'] = dict(role='interior', colour=(.88, .56, .004), metal=0, rough=.22, coat=1); c.mats['Shift'] = dict(role='shift', colour=(.02, .02, .02)); c.mats['Cluster'] = dict(role='cluster', colour=(0, 0, 0), rough=.1); about = {}
    for nr, mat, P, N, U, T in M.pieces:
        if nr in gone or mat == 'Glass_int' or not len(T): continue
        part = goes.get(nr, 'body'); q = G_(mat); name = q.pop('name', mat.replace('.', '_')); c.mats.setdefault(name, q)
        if nr in film: name = 'Mesh'; c.mats.setdefault(name, dict(role='other', colour=(.02, .02, .02), metal=0, rough=.5, normal=N_('Grill')))  # the mesh over the black behind it, as one
        if mat == 'material': y, z, x = P[:, 1].mean(), P[:, 2].mean(), np.abs(P[:, 0]).mean(); name = 'lamp_blink' if x > 1.05 else 'lamp_front' if z < 0 else 'lamp_brake' if y > 1 else 'lamp_rear'
        if name == 'kit_carbon': P, N, U, T = c.cloth(P, N, T)
        if mat in ('Leather_Alcnt', 'Leather'): U = U * 9  # the grain was so large that the dash looked crumpled
        if nr == 1934: k, lo, hi = islands(P, T); arm = (hi - lo)[k][:, 0] > .13; arm &= hi[k][:, 0] < .02; c.add('wiper0', name, P, N, U, T[arm]); T = T[~arm]  # the wiper turns about its hub, which stays
        if nr == 1100: name = 'Emblem'  # the enamel behind the horse: the model stretched a few dots of a picture over it, as metal, which came out a blotched brown
        if part == 'steering_wheel' and mat == 'material_49': continue
        if nr == 803: x, y, n = across(P); a, size, low = onto(P, x, y); U = a; name = 'Cluster'; about['cluster'] = dict(wide=round(float(size[0]), 4), high=round(float(size[1]), 4), low=np.round(low - o, 4).tolist())
        if part.startswith('door') and mat == 'window' and part == 'doorR': part = 'window'
        c.add(part, name, P, N, U, T)
    lamps = sorted((p for p in M.pieces if p[1] == 'material_49'), key=lambda p: p[2][:, 0].mean())  # the lamps in the rim, from left to right: each its own tenth of the picture
    for k, p in enumerate(lamps): x, y, n = across(p[2]); a, size, _ = onto(p[2], x, y); c.add('steering_wheel', 'Shift', p[2], p[3], np.stack([(k + .02 + .96 * a[:, 0]) / 10, a[:, 1]], 1), p[5]); about['shift'] = dict(lamps=len(lamps), aspect=round(float(size[0] / size[1]), 2))
    c.write(steer, axis, about)

def gt3r():
    M = Model(f'{SRC}/gt3r.glb'); G = {m['name']: m for m in M.g['materials']}; tyres = [p for p in M.pieces if p[1] == 'Tire']; Q = np.concatenate([p[2] for p in tyres]); ground = Q[:, 1].min(); where = lambda a: ('F' if a[2] < 0 else 'R') + ('L' if a[0] < 0 else 'R'); hub = {}
    for k in ('FL', 'FR', 'RL', 'RR'): q = Q[((Q[:, 2] < 0) == (k[0] == 'F')) & ((Q[:, 0] < 0) == (k[1] == 'L'))]; hub[k] = (q.min(0) + q.max(0)) / 2
    mid = (hub['FL'][2] + hub['RL'][2]) / 2; o = np.array([0, ground, mid]); c = Car(M, 'gt3r', 'Porsche 911 GT3 R', mid, ground)
    for k in hub: c.at['wheel_' + k] = c.at['caliper_' + k] = hub[k] - o
    c.at['doorL'], c.at['doorR'] = c.at['mirror0'], c.at['mirror2'] = HINGE['gt3r']; line = np.array(DOOR); line = np.stack([-line[:, 0], line[:, 1]], 1)  # as the model has it, turned round
    T_ = lambda n: (G[n].get('pbrMetallicRoughness', {}).get('baseColorTexture') or {}).get('index'); W_ = lambda n: (G[n].get('pbrMetallicRoughness', {}).get('metallicRoughnessTexture') or {}).get('index'); N_ = lambda n: (G[n].get('normalTexture') or {}).get('index'); F_ = lambda n: G[n].get('pbrMetallicRoughness', {}).get('baseColorFactor', [1, 1, 1, 1])[:3]
    base = {n: dict(role='other', map=T_(n), worn=W_(n), normal=N_(n), colour=F_(n), metal=1, rough=1.) for n in ('Glass', 'Body', 'Chassis', 'Interior', 'Wheel', 'Tire')}
    c.mats.update(Body=dict(base['Body'], role='livery', coat=1), Body_cut=dict(base['Body'], cut=1), Chassis=base['Chassis'], Chassis_cut=dict(base['Chassis'], cut=1), Interior=dict(base['Interior'], role='interior'), Interior_cut=dict(base['Interior'], role='interior', cut=1), Rim=dict(base['Wheel'], role='rim'), Caliper=dict(base['Wheel'], role='caliper'), Tire=dict(role='tyre', map=T_('Tire'), normal=N_('Tire'), colour=(.75, .75, .75), metal=0, rough=.84),
        Glass=dict(role='glass', colour=(.8, .84, .85), opacity=.1, clear=1), Lens=dict(role='glass', colour=(.9, .93, .95), opacity=.08, clear=1), Trim=dict(base['Glass'], role='other'), Mirror=dict(role='mirror', metal=1, rough=.02), lamp_front=dict(role='headlight', colour=(.9, .9, .9), rough=.12), lamp_beam=dict(role='headlight', colour=(.5, .5, .5), rough=.1), lamp_rear=dict(role='taillight', colour=(.55, .008, .006), rough=.15), lamp_brake=dict(role='brakelight', colour=(.55, .008, .006), rough=.15), Cluster=dict(role='cluster', colour=(0, 0, 0), rough=.1))
    steer = set(rows(164, 167, 170, 185, 191, 194, 197, 203, 322, 325)); front = {29: 'lamp_front', 143: 'lamp_beam', 32: 'lamp_rear', 149: 'lamp_brake'}; clear = {8: 'Lens', 23: 'Glass', 26: 'Glass', 35: 'Lens', 38: 'Lens', 146: 'Lens'}; cut = {17: 'Chassis_cut', 20: 'Body_cut', 182: 'Interior_cut', 62: 'Interior_cut'}; rim = np.concatenate([p[2] for p in M.pieces if p[0] == 164]) - o; _, _, axis = across(rim); at = c.at['steering_wheel'] = (rim.min(0) + rim.max(0)) / 2; about = {}; flat = []
    for nr, mat, P, N, U, T in M.pieces:
        name = front.get(nr) or clear.get(nr) or cut.get(nr) or ('Trim' if mat == 'Glass' else 'Rim' if mat == 'Wheel' else mat); k, lo, hi = islands(P, T); m = (lo + hi) / 2; part = np.full(len(T), 'body', object)
        if name == 'material_0': continue
        if nr in steer: part[:] = 'steering_wheel'
        elif nr == 173: part[:] = 'wiper0'
        elif nr == 47:  # the mirrors' glass
            for j in range(len(lo)): part[k == j] = 'mirror1' if abs(m[j][0]) < .4 and m[j][1] > .98 and m[j][2] > -.6 else ('mirror0' if m[j][0] < 0 else 'mirror2') if abs(m[j][0]) > .75 and m[j][1] > .75 and m[j][2] < -.1 else 'body'
            [c.add(p, 'Mirror' if p != 'body' else 'Trim', P, N, U, T[part == p]) for p in set(part)]; continue
        elif mat in ('Wheel', 'Tire'):
            for j in range(len(lo)): w = where(m[j]); far = np.hypot(m[j][1] - hub[w][1], m[j][2] - hub[w][2]); part[k == j] = ('wheel_' if far < .03 else 'caliper_') + w
            if mat == 'Wheel': [c.add(p, 'Caliper' if p.startswith('cal') else 'Rim', P, N, U, T[part == p]) for p in set(part)]; continue
        elif nr == 71: flat.append((P, N, T)); continue
        else:  # the doors: of the shell what lies inside the groove round them; of the rest whatever hangs there
            for side, d in ((-1, 'doorL'), (1, 'doorR')):
                if nr == 11: own = np.zeros(len(T), bool); q = P[T].mean(1); own = within(line, q[:, [2, 1]]) & (q[:, 0] * side > .5); own |= (hi[k][:, 0] * side > .98) & (lo[k][:, 0] * side > .75) & (lo[k][:, 1] > .7) & (hi[k][:, 2] - lo[k][:, 2] < .3)
                elif nr in clear or nr in (98, 122): a = within(line, m[:, [2, 1]]) & (m[:, 0] * side > .6) & (m[:, 1] > .7) & (hi[:, 2] - lo[:, 2] < 1.2); own = a[k]
                elif mat == 'Interior':
                    low = np.minimum(lo[:, 0] * side, hi[:, 0] * side); a = within(line, m[:, [2, 1]]) & (low > .6) & (hi[:, 2] < .58) & (lo[:, 2] > -.5) & (m[:, 0] * side > .655); a |= (low > .55) & (hi[:, 2] - lo[:, 2] > 1.2) & (hi[:, 1] - lo[:, 1] > .8); own = a[k]
                else: own = np.zeros(len(T), bool)
                part[own] = d
        if nr in (56, 65, 182, 188):  # the buttons, knobs, paddles, letters and the crest on the steering wheel lie in the same pieces as the dashboard: whatever is wholly within the wheel turns with it
            n = axis * np.sign(axis[2]); x = np.cross([0, 1, 0], n); x /= np.linalg.norm(x); q = P - o - at; h = q @ n; far = (abs(q @ x) > .19) | (abs(q @ np.cross(n, x)) > .14) | (h < -.07) | (h > .06); bad = np.zeros(len(lo), bool); np.logical_or.at(bad, k, far[T].any(1)); part[~bad[k]] = 'steering_wheel'
        for p in set(part): c.add(p, name, P, N, U, T[part == p])
    # The display behind the wheel, with the strip of shift lights along its top: a flat pane the game draws on.
    for P, N, T in flat:
        k, lo, hi = islands(P, T)
        for j in range(len(lo)): Q = P[np.unique(T[k == j])]; x, y, n = across(Q); a, size, low = onto(Q, x, y); c.add('body', 'Cluster', P, N, (np.stack([P @ x, P @ y], 1) - [(Q @ x).min(), (Q @ y).min()]) / size, T[k == j]); about['cluster'] = dict(wide=round(float(size[0]), 4), high=round(float(size[1]), 4), low=np.round(low - o, 4).tolist())
    about['pictures'] = 4096  # the livery is one picture for the whole car
    c.write(at, axis, about)

PAINT = dict(sp3=(.552, .008, .012))  # Rosso Corsa, as light: the first of its paints in Driving/PrizeCars.inc
HINGE = dict(sp3=((-.93, .62, -1.02), (.93, .62, -1.02)), gt3r=((-.80, .49, -.69), (.80, .49, -.69)))  # left and right, in the car's metres; Foot/PrizeDoors.inc has them too
DOOR = [(-0.538, 0.817), (-0.547, 0.800), (-0.557, 0.785), (-0.567, 0.768), (-0.572, 0.753), (-0.577, 0.738), (-0.582, 0.723), (-0.587, 0.707), (-0.587, 0.692), (-0.587, 0.677), (-0.588, 0.662), (-0.587, 0.646), (-0.583, 0.630), (-0.580, 0.613), (-0.575, 0.597), (-0.570, 0.581), (-0.564, 0.565), (-0.558, 0.548), (-0.551, 0.532), (-0.545, 0.516), (-0.539, 0.502), (-0.532, 0.489), (-0.526, 0.475), (-0.520, 0.462), (-0.514, 0.448), (-0.506, 0.434), (-0.498, 0.419), (-0.490, 0.404), (-0.482, 0.389), (-0.474, 0.375), (-0.465, 0.362), (-0.456, 0.349), (-0.447, 0.337), (-0.438, 0.324), (-0.429, 0.312), (-0.417, 0.299), (-0.403, 0.287), (-0.390, 0.274), (-0.377, 0.262), (-0.364, 0.254), (-0.351, 0.245), (-0.337, 0.237), (-0.324, 0.229), (-0.308, 0.224), (-0.292, 0.219), (-0.276, 0.213), (-0.260, 0.209), (-0.243, 0.204), (-0.227, 0.202), (-0.211, 0.200), (-0.195, 0.198), (-0.179, 0.196), (-0.163, 0.193), (-0.148, 0.193), (-0.133, 0.192), (-0.118, 0.191), (-0.103, 0.190), (-0.088, 0.189), (-0.073, 0.188), (-0.058, 0.188), (-0.043, 0.187), (-0.028, 0.187), (-0.013, 0.186), (0.002, 0.185), (0.017, 0.185), (0.033, 0.185), (0.048, 0.184), (0.063, 0.185), (0.078, 0.184), (0.093, 0.184), (0.108, 0.183), (0.123, 0.183), (0.138, 0.183), (0.153, 0.182), (0.168, 0.182), (0.183, 0.182), (0.198, 0.182), (0.213, 0.181), (0.228, 0.181), (0.243, 0.181), (0.257, 0.180), (0.272, 0.180), (0.287, 0.180), (0.302, 0.180), (0.317, 0.180), (0.332, 0.180), (0.346, 0.179), (0.361, 0.179), (0.376, 0.179), (0.391, 0.178), (0.406, 0.178), (0.420, 0.178), (0.435, 0.178), (0.450, 0.177), (0.465, 0.177), (0.480, 0.177), (0.494, 0.176), (0.509, 0.176), (0.524, 0.176), (0.539, 0.176), (0.554, 0.175), (0.569, 0.175), (0.583, 0.175), (0.598, 0.175), (0.614, 0.174), (0.629, 0.174), (0.644, 0.174), (0.659, 0.173), (0.675, 0.173), (0.676, 0.188), (0.678, 0.203), (0.680, 0.218), (0.681, 0.233), (0.683, 0.248), (0.685, 0.263), (0.686, 0.278), (0.689, 0.292), (0.690, 0.307), (0.692, 0.322), (0.692, 0.337), (0.694, 0.352), (0.695, 0.367), (0.696, 0.381), (0.697, 0.396), (0.698, 0.411), (0.699, 0.426), (0.699, 0.441), (0.700, 0.456), (0.701, 0.470), (0.702, 0.485), (0.703, 0.500), (0.702, 0.515), (0.702, 0.530), (0.702, 0.545), (0.701, 0.560), (0.701, 0.575), (0.700, 0.590), (0.699, 0.605), (0.697, 0.620), (0.692, 0.636), (0.688, 0.653), (0.683, 0.669), (0.679, 0.684), (0.671, 0.697), (0.665, 0.711), (0.658, 0.724), (0.652, 0.736), (0.642, 0.749), (0.632, 0.763), (0.621, 0.776), (0.613, 0.796), (0.537, 0.799), (0.457, 0.840), (0.317, 0.929), (0.183, 1.007), (0.077, 1.060), (-0.057, 1.097), (-0.217, 1.113), (-0.417, 1.103), (-0.587, 1.084), (-0.563, 0.993), (-0.537, 0.816)]  # the middle of the groove round the Porsche's left door, and the edge of its roof: forward and up, read off a picture of how deep the shell lies
if __name__ == '__main__':
    for cid, make in dict(sp3=sp3, gt3r=gt3r).items():
        if not sys.argv[3:] or cid in sys.argv[3:]: make()
