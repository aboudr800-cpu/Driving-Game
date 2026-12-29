"""Brings arms (and any other body that has a skeleton) onto one skeleton of the game's own, standing with their arms out, every joint without a turn of its own: then one set of rules (People/Rig) moves them all.
    python tools/unreal/make_people.py unreal/Import/People unreal/Import/PeopleParts        (after fetch_people.py; needs numpy and pillow)
Writes for each body SK_<name>.glb (metres, y up, facing +z, as glTF wants it), its pictures and people.json, and for C++ unreal/Source/ForARide/People/Bodies.inc: where every joint is, in the game's own way: x right, y up, z back, feet at 0."""
import io, json, os, re, struct, sys, numpy as np
from PIL import Image
SRC, OUT = sys.argv[1:3]; os.makedirs(OUT, exist_ok=True); HERE = os.path.dirname(os.path.abspath(__file__))
FINGERS = [f + str(k) for f in 'timrp' for k in (1, 2, 3)]; ARM = ['clav', 'uarm', 'farm', 'twist', 'hand', *FINGERS]; LEG = ['thigh', 'shin', 'foot', 'toe']
NAMES = ['pelvis', 'spine1', 'spine2', 'spine3', 'neck', 'head', *[a + s for s in 'LR' for a in ARM], *[a + s for s in 'LR' for a in LEG]]; AT = {n: i for i, n in enumerate(NAMES)}
UP = dict(pelvis=None, spine1='pelvis', spine2='spine1', spine3='spine2', neck='spine3', head='neck')
for s in 'LR':
    UP |= {'clav' + s: 'spine3', 'uarm' + s: 'clav' + s, 'farm' + s: 'uarm' + s, 'twist' + s: 'farm' + s, 'hand' + s: 'twist' + s, 'thigh' + s: 'pelvis', 'shin' + s: 'thigh' + s, 'foot' + s: 'shin' + s, 'toe' + s: 'foot' + s}
    for f in 'timrp': UP |= {f'{f}1{s}': 'hand' + s, f'{f}2{s}': f'{f}1{s}', f'{f}3{s}': f'{f}2{s}'}
def canon(n):
    """Which of our joints carries what one of theirs carries; None: ask its parent."""
    F = dict(Thumb='t', Index='i', Middle='m', Mid='m', Ring='r', Pinky='p', thumb='t', index='i', middle='m', ring='r', pinky='p')
    if m := re.match(r'mixamorig[:_](Left|Right)?(\w+?)_\d+$', n):
        s = {'Left': 'L', 'Right': 'R', None: ''}[m[1]]; b = m[2]
        if h := re.match(r'Hand(Thumb|Index|Middle|Ring|Pinky)([123])$', b): return F[h[1]] + h[2] + s
        r = dict(Hips='pelvis', Spine='spine1', Spine1='spine2', Spine2='spine3', Neck='neck', Head='head', Shoulder='clav', Arm='uarm', ForeArm='farm', Hand='hand', UpLeg='thigh', Leg='shin', Foot='foot', ToeBase='toe').get(b); return r + s if r else None
    if m := re.match(r'CC_Base_(?:([LR])_)?(\w+?)_\d+$', n):
        s = m[1] or ''; b = m[2]
        if h := re.match(r'(Thumb|Index|Mid|Ring|Pinky)([123])$', b): return F[h[1]] + h[2] + s
        r = dict(Hip='pelvis', Pelvis='pelvis', Waist='spine1', Spine01='spine2', Spine02='spine3', NeckTwist01='neck', Head='head', Clavicle='clav', Upperarm='uarm', Forearm='farm', ForearmTwist02='twist', Hand='hand', Thigh='thigh', Calf='shin', Foot='foot', ToeBase='toe').get(b); return r + s if r else None
    if m := re.match(r'def\.(.+)\.([lr])_0*\d+$', n):
        s = m[2].upper(); b = m[1]
        if h := re.match(r'f\.(\w+)\.0([123])$', b): return F[h[1]] + str(4 - int(h[2])) + s  # this maker counts from the tip
        r = {'arm.upper': 'uarm', 'arm.lower': 'uarm', 'forearm.upper': 'farm', 'forearm.lower': 'twist', 'hand': 'hand'}.get(b); return r + s if r else None
T = {5121: 'u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}; K = dict(SCALAR=1, VEC2=2, VEC3=3, VEC4=4, MAT4=16)
def body(name, tall=None):
    b = open(f'{SRC}/{name}.glb', 'rb').read(); L = struct.unpack('<I', b[12:16])[0]; g = json.loads(b[20:20 + L]); d = b[28 + L:]; skin = g['skins'][0]; os.makedirs(f'{OUT}/{name}', exist_ok=True)
    def rd(i):
        a = g['accessors'][i]; v = g['bufferViews'][a['bufferView']]; w = K[a['type']]; t = np.dtype(T[a['componentType']]); o = v.get('byteOffset', 0) + a.get('byteOffset', 0); x = np.ndarray((a['count'], w), t, d, o, (v.get('byteStride', w * t.itemsize), t.itemsize)).copy(); return x / np.iinfo(t).max if a.get('normalized') else x
    bind = np.linalg.inv(rd(skin['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1)); names = [g['nodes'][j].get('name', '') for j in skin['joints']]; up = {c: i for i, n in enumerate(g['nodes']) for c in n.get('children', [])}; ix = {j: k for k, j in enumerate(skin['joints'])}
    def carrier(k):
        j = skin['joints'][k]
        while j is not None:
            if j in ix and (c := canon(names[ix[j]])): return AT[c]
            j = up.get(j)
        return AT['handL'] if '.l_' in names[k] else AT['handR'] if '.r_' in names[k] else 0
    to = np.array([carrier(k) for k in range(len(names))]); prims = [(p, m) for m in g['meshes'] for p in m['primitives']]; allp = np.concatenate([rd(p['attributes']['POSITION']) for p, _ in prims]); k = 1 / 100 if np.ptp(allp[:, 1]) > 20 or np.ptp(allp[:, 0]) > 20 else 1.
    at = np.full((len(NAMES), 3), np.nan)
    for q, n in enumerate(names):
        c = canon(n)
        if c and np.isnan(at[AT[c], 0]) and not ('lower' in n and 'arm.lower' in n and 'fore' not in n) and 'Pelvis' not in n: at[AT[c]] = bind[q][:3, 3] * k
    for s in 'LR':
        if np.isnan(at[AT['twist' + s], 0]): at[AT['twist' + s]] = (at[AT['farm' + s]] + at[AT['hand' + s]]) / 2
        if np.isnan(at[AT['clav' + s], 0]): at[AT['clav' + s]] = at[AT['uarm' + s]] * [.2, 1, 1]
    arms = np.isnan(at[AT['pelvis'], 0])  # arms alone: a body is thought up behind them
    if arms:
        y = float(at[AT['uarmR'], 1]); z = float(at[AT['uarmR'], 2]); fill = dict(pelvis=(0, y - .5, z), spine1=(0, y - .4, z), spine2=(0, y - .27, z), spine3=(0, y - .13, z), neck=(0, y + .06, z), head=(0, y + .17, z + .02)); [at.__setitem__(AT[n], v) for n, v in fill.items()]
        for s, q in (('L', 1), ('R', -1)): [at.__setitem__(AT[n + s], v) for n, v in dict(thigh=(.09 * q, y - .55, z), shin=(.09 * q, y - .98, z), foot=(.09 * q, y - 1.4, z), toe=(.09 * q, y - 1.47, z + .12)).items()]
    assert not np.isnan(at).any(), [n for n, v in zip(NAMES, at) if np.isnan(v[0])]
    out, mats, pics, tris = {}, [], {}, 0
    def pic(ref, kind):
        if ref is None: return None
        im = g['images'][g['textures'][ref['index']]['source']]; v = g['bufferViews'][im['bufferView']]; o = v.get('byteOffset', 0); f = f"T_{name}_{g['textures'][ref['index']]['source']}_{kind}"
        if f not in pics: pics[f] = 1; q = Image.open(io.BytesIO(d[o:o + v['byteLength']])); q.convert('RGBA' if kind == 'C' and 'A' in q.getbands() else 'RGB').save(f'{OUT}/{name}/{f}.png', compress_level=3)
        return f
    for p, _ in prims:
        a = p['attributes']; m = g['materials'][p['material']]; P = rd(a['POSITION']) * k; N = rd(a['NORMAL']); U = rd(a['TEXCOORD_0']); J = to[rd(a['JOINTS_0']).astype(int)]; W = rd(a['WEIGHTS_0']).astype('f8'); I = rd(p['indices']).reshape(-1, 3).astype('i8'); full = np.zeros((len(P), len(NAMES))); [np.add.at(full, (np.arange(len(P)), J[:, q]), W[:, q]) for q in range(J.shape[1])]
        for s in 'LR':  # bodies without a joint in the forearm get one: the lower the skin, the more it turns with the hand
            if not any('orearm' in n and ('wist' in n or 'lower' in n) for n in names): f, h, t = AT['farm' + s], AT['hand' + s], AT['twist' + s]; along = np.clip(((P - at[f]) @ (at[h] - at[f])) / ((at[h] - at[f]) @ (at[h] - at[f])), 0, 1); q = np.clip((along - .25) / .6, 0, 1); full[:, t] += full[:, f] * q; full[:, f] *= 1 - q
        o = np.argsort(-full, 1)[:, :4]; w = np.take_along_axis(full, o, 1); w /= np.maximum(w.sum(1, keepdims=True), 1e-9); x = out.setdefault(p['material'], [[], [], [], [], [], [], 0]); [l.append(v) for l, v in zip(x, (P, N, U, o, w, I + x[6]))]; x[6] += len(P); tris += len(I)
    lo = min(float(np.concatenate(x[0])[:, 1].min()) for x in out.values()) if not arms else 0.; at[:, 1] -= lo
    # ---- a clean file for Unreal
    buf, views, acc = bytearray(), [], []
    def put(x, kind, target=None):
        buf.extend(b'\0' * (-len(buf) % 4)); views.append(dict(buffer=0, byteOffset=len(buf), byteLength=x.nbytes, **({'target': target} if target else {}))); buf.extend(x.tobytes()); c = {np.dtype('<f4'): 5126, np.dtype('<u4'): 5125, np.dtype('u1'): 5121}[x.dtype]; e = dict(bufferView=len(views) - 1, componentType=c, count=len(x), type=kind)
        if kind == 'VEC3' and target: e |= dict(min=x.min(0).tolist(), max=x.max(0).tolist())
        acc.append(e); return len(acc) - 1
    prim = []
    for q, x in out.items():
        m = g['materials'][q]; P, N, U, J, W, I = (np.concatenate(v) for v in x[:6]); P[:, 1] -= lo; b_ = m.get('pbrMetallicRoughness', {}); sg = m.get('extensions', {}).get('KHR_materials_pbrSpecularGlossiness', {}); C = pic(sg.get('diffuseTexture') or b_.get('baseColorTexture'), 'C'); n = re.sub(r'\W', '_', m['name'])
        mats.append(dict(name=n, C=C, N=pic(m.get('normalTexture'), 'N'), rough=round(float(min(.95, max(.3, b_.get('roughnessFactor', .7) if not sg else 1 - sg.get('glossinessFactor', .4) * .7))), 3), tint=[round(float(v), 3) for v in (sg.get('diffuseFactor') or b_.get('baseColorFactor') or [1, 1, 1, 1])], cut=m.get('alphaMode', 'OPAQUE') != 'OPAQUE' or bool(re.search('lash|hair', n, re.I)), skin=bool(re.search(r'body|skin|root|nail', n, re.I)), eye='ornea' in n, glass='len' in n[-4:]))
        prim.append(dict(attributes=dict(POSITION=put(P.astype('<f4'), 'VEC3', 34962), NORMAL=put(N.astype('<f4'), 'VEC3', 34962), TEXCOORD_0=put(U.astype('<f4'), 'VEC2', 34962), JOINTS_0=put(J.astype('u1'), 'VEC4', 34962), WEIGHTS_0=put(W.astype('<f4'), 'VEC4', 34962)), indices=put(I.ravel().astype('<u4'), 'SCALAR', 34963), material=len(mats) - 1))
    ibm = np.tile(np.eye(4), (len(NAMES), 1, 1)); ibm[:, :3, 3] = -at; kid = {i: [AT[c] + 1 for c, u in UP.items() if u == n] for n, i in AT.items()}; nodes = [dict(name=name, mesh=0, skin=0)] + [dict(name=n, translation=[float(v) for v in at[i] - (at[AT[UP[n]]] if UP[n] else 0)], **({'children': kid[i]} if kid[i] else {})) for n, i in AT.items()]
    gl = dict(asset=dict(version='2.0'), scene=0, scenes=[dict(nodes=[0, 1])], nodes=nodes, meshes=[dict(name=name, primitives=prim)], skins=[dict(joints=[i + 1 for i in range(len(NAMES))], skeleton=1, inverseBindMatrices=put(ibm.transpose(0, 2, 1).reshape(-1, 16).astype('<f4'), 'MAT4'))], materials=[dict(name=m['name'], pbrMetallicRoughness=dict(metallicFactor=0, roughnessFactor=m['rough'])) for m in mats], accessors=acc, bufferViews=views, buffers=[dict(byteLength=len(buf))])
    j = json.dumps(gl).encode(); j += b' ' * (-len(j) % 4); buf.extend(b'\0' * (-len(buf) % 4)); open(f'{OUT}/{name}/SK_{name}.glb', 'wb').write(b'glTF' + struct.pack('<III', 2, 28 + len(j) + len(buf), len(j)) + b'JSON' + j + struct.pack('<I', len(buf)) + b'BIN\0' + buf)
    # ---- the pose it came in, as turns away from standing with the arms out
    world = {}
    def glob(i):
        if i in world: return world[i]
        n = g['nodes'][i]; M = np.array(n['matrix']).reshape(4, 4).T if 'matrix' in n else None
        if M is None: x, y, z, w = n.get('rotation', (0, 0, 0, 1)); R = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]); M = np.eye(4); M[:3, :3] = R * np.array(n.get('scale', (1, 1, 1))); M[:3, 3] = n.get('translation', (0, 0, 0))
        world[i] = glob(up[i]) @ M if i in up else M; return world[i]
    pose = {}
    for q, n in enumerate(names):
        c = canon(n)
        if c and c not in pose and 'Pelvis' not in n: M = glob(skin['joints'][q]); r = lambda A: A[:3, :3] / np.linalg.norm(A[:3, :3], axis=0); pose[c] = (r(M) @ r(bind[q]).T, M[:3, 3])
    print(f"{name}: {tris:,} triangles, {np.ptp(np.concatenate([np.concatenate(x[0]) for x in out.values()])[:, 1]):.2f} m, {len(mats)} surfaces, {len(pics)} pictures"); return dict(name=name, materials=mats, at=at, pose=pose if name == 'dealer' else None)
turn = lambda v: np.array([-v[0], v[1], -v[2]]); f3 = lambda v: '{' + ', '.join(f'{x:.4f}'.rstrip('0').rstrip('.').replace('-0.', '-.').replace('0.', '.', 1) if abs(x) >= 5e-5 else '0' for x in v) + '}'
ALL = [body(n) for n in sys.argv[3:] or ('arms',)]
json.dump([dict(name=b['name'], materials=b['materials']) for b in ALL], open(f'{OUT}/people.json', 'w'), indent=1)
if ALL[0]['name'] == 'arms': open(f'{HERE}/../../unreal/Source/ForARide/People/Arms.inc', 'w').write('// Made by tools/unreal/make_people.py. Do not edit. Where each joint of the bare arms is, held out to the sides: x right, y up, z back, metres.\n' + ', '.join(f3(turn(v)) for v in ALL[0]['at']) + '\n')
