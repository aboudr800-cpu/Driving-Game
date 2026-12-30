"""Takes each car from export_car.cjs apart into what Unreal needs: a mesh for the body, its glass, the steering wheel, the doors with their glass, handles (grip outside, lever inside) and straps, and each wheel and caliper about its own hub; its pictures; and a list of its materials and lamps.
    python tools/unreal/car_parts.py unreal/Import/Cars unreal/Import/CarParts [ids]        (needs numpy and pillow)
A .rmesh is: 'RMSH', points, sections (i32); for each section its name (64 bytes) and corners (i32); then for each point place, slope and picture place (8 f32, metres, x forward, y right, z up); then all corners (i32)."""
import glob, io, json, os, re, struct, sys, numpy as np
from PIL import Image
SRC, OUT = sys.argv[1:3]; TYPES = {5121: 'u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}; SIZES = dict(SCALAR=1, VEC2=2, VEC3=3, VEC4=4)
turn = lambda v: np.stack([-v[:, 2], v[:, 0], v[:, 1]], 1)  # the game's x right, y up, z back to Unreal's x forward, y right, z up
def car(path):
    cid = os.path.basename(path)[:-4]; raw = open(path, 'rb').read(); n = struct.unpack('<I', raw[12:16])[0]; g = json.loads(raw[20:20 + n]); data = raw[28 + n:]; info = json.load(open(path[:-4] + '.json')); out = f'{OUT}/{cid}'; os.makedirs(out, exist_ok=True); role = {m['name']: m['role'] for m in info['materials']}; accents = {m['name']: m['accent'] for m in info['materials'] if m.get('accent')}
    def view(i): v = g['bufferViews'][i]; o = v.get('byteOffset', 0); return data[o:o + v['byteLength']], v.get('byteStride')
    def read(i):
        a = g['accessors'][i]; b, stride = view(a['bufferView']); k = SIZES[a['type']]; t = np.dtype(TYPES[a['componentType']]); assert not stride or stride == k * t.itemsize; return np.frombuffer(b, t, a['count'] * k, a.get('byteOffset', 0)).reshape(-1, k)
    # ---- pictures, each once, the largest side at most 2048, or what the car asks for: a livery that is one picture for the whole car needs more
    pics, mats = {}, []
    def picture(ref, kind):
        if ref is None: return None
        src = g['textures'][ref['index']]['source']; key = (src, kind)
        if key not in pics:
            im = Image.open(io.BytesIO(view(g['images'][src]['bufferView'])[0])).convert('RGBA'); im.thumbnail((info.get('pictures', 2048),) * 2); w, h = (2 ** round(np.log2(s)) for s in im.size); pics[key] = f'T_{cid}_{src}_{kind}'; im.resize((max(w, 4), max(h, 4)), Image.LANCZOS).save(f'{out}/{pics[key]}.png', compress_level=3)
        return pics[key]
    def weave(): # two by two twill of 2.1 mm tows, one repeat of it; the kits' carbon has its places in metres of cloth
        n, k = 512, np.arange(512) / 128; X, Y = np.meshgrid(k, k); i, j = np.floor(X), np.floor(Y); warp = (i + j) % 4 < 2; side = np.where(warp, X - i, Y - j) - .5; along = np.where(warp, (i + j) % 4 + Y - j, (i + j) % 4 - 2 + X - i) / 2 - .5; rng = np.random.default_rng(3); hair = rng.random((9, 4, 4))[np.clip((side + .5) * 9, 0, 8).astype(int), i.astype(int) % 4, j.astype(int) % 4]
        g = np.clip((.5 - abs(side)) / .13, 0, 1) * np.clip((.5 - abs(along)) / .1, 0, 1); v = np.where(warp, 1.3, .7) * (.35 + .65 * g) * (.8 + .4 * hair); s = np.clip(v * .032, 0, 1); s = np.where(s <= .0031308, s * 12.92, 1.055 * s ** (1 / 2.4) - .055); rgb = np.stack([s, s, s * 1.02], 2)
        nx, ny = np.where(warp, side * .55, along * .4) * g, np.where(warp, along * .4, side * .55) * g; nz = np.sqrt(1 - nx ** 2 - ny ** 2); N = np.stack([nx, ny, nz], 2) * .5 + .5
        for p, a in (('C', rgb), ('N', N)): Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype('u1')).convert('RGBA').save(f'{out}/T_{cid}_weave_{p}.png')
        return [f'T_{cid}_weave_C', f'T_{cid}_weave_N']
    used = set()
    for i, m in enumerate(g['materials']):
        name = m.get('name') or f'plain{i}'; r = role.get(name, 'other'); p = m.get('pbrMetallicRoughness', {}); coat = m.get('extensions', {}).get('KHR_materials_clearcoat', {}); cut = m.get('alphaMode') == 'MASK'; clear = m.get('alphaMode') == 'BLEND' or r == 'glass'; c = p.get('baseColorFactor', [1, 1, 1, 1]); slot = re.sub(r'\W', '_', name)[:50]
        while slot in used: slot += '_'
        used.add(slot); lamp = r if r in ('copred', 'copblue') else r if r in ('headlight', 'taillight', 'brakelight') and not re.search('knipper|indicat|blink|turn|kenteken|orange|amber', name, re.I) else None
        kind = dict(led='Led', stars='Stars', symbol='Symbol', mirror='Mirror', shift='Shift', screen='Screen', cluster='Dials' if cid.split('_')[0] in ('gt2rs', 'nismo', 'rx7') else 'Screen').get(r) or (('AccentCut' if cut else 'Accent') if r == 'accent' and not clear else 'Glass' if clear else 'Lamp' if lamp else 'Cut' if cut else 'Paint' if r in ('paint', 'second') else 'Coat' if coat.get('clearcoatFactor', 0) > .3 else 'Part')
        mats.append(dict(slot=slot, role=r, kind=kind, accent=accents.get(name), lamp=lamp, colour=[round(float(v), 4) for v in c[:3]], opacity=round(float(c[3]), 3), metal=p.get('metallicFactor', 1.), rough=p.get('roughnessFactor', 1.), coat=coat.get('clearcoatFactor', 0), map=picture(p.get('baseColorTexture'), 'C'), normal=picture(m.get('normalTexture'), 'N'), worn=picture(p.get('metallicRoughnessTexture'), 'M') if kind in ('Part', 'Coat', 'Cut') else None))  # worn: how rough (green) and how metallic (blue) each spot is
    if any(m['slot'] == 'kit_carbon' for m in mats):
        w = weave(); m = next(m for m in mats if m['slot'] == 'kit_carbon'); m.update(map=w[0], normal=w[1], colour=[1., 1., 1.], metal=.15, rough=.4, coat=1., kind='Coat')
    def lamps_of(P, N, U, T):  # every shift light its own places, so that each can be drawn as a domed lens: number and place along it in x, across it in y
        same = np.unique((P * 1e4).round().astype('i8'), axis=0, return_inverse=True)[1].reshape(-1); up = np.arange(same.max() + 1)
        while True:
            e = up[same[T]]; low = e.min(1); new = up.copy(); [np.minimum.at(new, e[:, k], low) for k in range(3)]; new = new[new]
            if (new == up).all(): break
            up = new
        one = up[same]; U = U.copy(); long = []
        for k in np.unique(one):
            v = one == k; n = N[v].mean(0); n /= np.linalg.norm(n); Q = P[v] - P[v].mean(0); Q -= np.outer(Q @ n, n); w, ax = np.linalg.eigh(Q.T @ Q); x = ax[:, 2]; y = np.cross(n, x); q = np.stack([Q @ x, Q @ y], 1); lo, d = q.min(0), np.maximum(np.ptp(q, 0), 1e-6); nr = np.clip(np.floor(np.median(U[v, 0]) * 10), 0, 9); long.append(d[0] / d[1]); U[v] = np.stack([(nr + .02 + .96 * (q[:, 0] - lo[0]) / d[0]) / 10, (q[:, 1] - lo[1]) / d[1]], 1)
        return U, float(np.median(long)), len(long)
    worn = {}
    def wiped(m):  # the same material for what turns with a wiper, which moves in the graphics card
        if m not in worn: worn[m] = len(mats); mats.append({**mats[m], 'slot': mats[m]['slot'][:44] + '_wiper', 'kind': 'Wiper', **(dict(worn=None, metal=0., rough=.5) if mats[m].get('worn') else {})})
        return worn[m]
    # ---- meshes
    def write(name, sections):
        V, I, S = [], [], []; base = 0
        for mat, (P, N, U, T) in sections: V.append(np.concatenate([P, N, U], 1)); I.append(T.ravel() + base); S.append((mats[mat]['slot'], T.size)); base += len(P)
        V, I = np.concatenate(V).astype('<f4'), np.concatenate(I).astype('<i4')
        with open(f'{out}/SM_{cid}_{name}.rmesh', 'wb') as f: f.write(b'RMSH' + struct.pack('<2i', len(V), len(S))); [f.write(s.encode().ljust(64, b'\0') + struct.pack('<i', c)) for s, c in S]; f.write(V.tobytes() + I.tobytes())
        return dict(name=name, triangles=len(I) // 3, slots=[s for s, _ in S])
    parts, lamps, doors = [], {}, {n['name']: n for n in g['nodes'] if n['name'].startswith('door')}; grips = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'door_handles.json'))).get(cid.split('_')[0], {})
    def split(name, m, P, N, U, T, bins):  # the handles out of a door: every piece that lies wholly in the handle's box, as a mesh about its own pivot
        node = doors[name]; o = np.array(node['matrix'][12:15] if 'matrix' in node else node.get('translation', [0, 0, 0])); side = -1 if name[-1] == 'R' else 1
        for k in ('out', 'in'):
            box = grips.get(k, {}).get('box')
            if not box or not len(T): continue
            G = np.stack([(P[:, 1] + o[0]) * side, P[:, 2] + o[1], -P[:, 0] + o[2]], 1); lo, hi = np.array(box); off = ((G < lo) | (G > hi)).any(1); same = np.unique((P * 2e4).round().astype('i8'), axis=0, return_inverse=True)[1].reshape(-1); bad = np.zeros(same.max() + 1, bool); np.logical_or.at(bad, same, off); e = same[T]
            while True:  # whatever hangs together with something outside is no handle
                t = bad[e].any(1); n = bad.sum(); bad[e[t].ravel()] = True
                if bad.sum() == n: break
            mine = ~bad[e].any(1)
            if mine.any(): keep, back = np.unique(T[mine], return_inverse=True); at = np.array(grips[k]['at']) * [side, 1, 1] - o; bins.setdefault(f"{'grip' if k == 'out' else 'lever'}{name[-1]}", []).append((m, (P[keep] - turn(at[None])[0].astype('f4'), N[keep], U[keep], back.reshape(-1, 3)))); T = T[~mine]
        if len(T): keep, back = np.unique(T, return_inverse=True); P, N, U, T = P[keep], N[keep], U[keep], back.reshape(-1, 3)
        return P, N, U, T
    for node in g['nodes']:
        if 'mesh' not in node: continue
        name = node['name']; solid, glass, bins = [], [], {}
        for pr in g['meshes'][node['mesh']]['primitives']:
            a = pr['attributes']; T = read(pr['indices']).reshape(-1, 3).astype('i8'); P, N = read(a['POSITION']), read(a['NORMAL']); U = read(a['TEXCOORD_0']) if 'TEXCOORD_0' in a else np.zeros((len(P), 2), 'f4'); keep, back = np.unique(T, return_inverse=True); T = back.reshape(-1, 3); P, N, U = turn(P[keep]), turn(N[keep]), U[keep]; m = pr['material']
            area = np.linalg.norm(np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]), axis=1) / 2; ok = area > 1e-10; T, area = T[ok], area[ok]
            if not len(T): continue
            if name.startswith('wiper'): m = wiped(m)
            if mats[m]['slot'] == 'kit_carbon': U = U / .0084 # metres to repeats of the weave
            if mats[m]['kind'] == 'Shift': U, mats[m]['long'], n = lamps_of(P, N, U, T); print(f"  {cid}: {n} shift lights, {mats[m]['long']:.2f} times as long as wide")
            if name in doors: P, N, U, T = split(name, m, P, N, U, T, bins)
            if not len(T): continue
            (glass if mats[m]['kind'] == 'Glass' and (name == 'body' or name in doors) else solid).append((m, (P, N, U, T)))
            if name == 'body' and mats[m]['lamp'] == 'headlight':
                mid = P[T].mean(1)
                for side, k in (('L', mid[:, 1] < -.3), ('R', mid[:, 1] > .3)):
                    if k.any(): s = lamps.setdefault(side, [0, np.zeros(3)]); s[0] += area[k].sum(); s[1] += (mid[k] * area[k, None]).sum(0)
        if solid: parts.append(write(name, solid))
        if glass: parts.append(write('glass' if name == 'body' else name + '_glass', glass))
        for k, v in bins.items(): parts.append(write(k, v))
    if len(lamps) == 2 and abs(lamps['L'][1][0] / lamps['L'][0] - lamps['R'][1][0] / lamps['R'][0]) > .2: a = max(lamps.values(), key=lambda s: s[1][0] / s[0]); m = a[1] / a[0]; lamps = {s: [1, np.array([m[0], abs(m[1]) * z, m[2]])] for s, z in (('L', -1), ('R', 1))}  # only one side is really a lamp
    front = lambda s: [round(float(v), 4) for v in lamps[s][1] / lamps[s][0]] if s in lamps else [1.9, -.65 if s == 'L' else .65, .65]; at, ax = (turn(np.array([info['steering'][k]], 'f'))[0] for k in ('at', 'axis'))
    json.dump(dict(id=cid, name=info['name'], materials=mats, parts=parts, lamps=dict(L=front('L'), R=front('R')), steering=dict(at=at.round(4).tolist(), axis=ax.round(5).tolist())), open(f'{out}/parts.json', 'w'), indent=1)
    # ---- checks: nothing lost, nothing inside out, wheels as large as they should be
    lost = sum(g['accessors'][p['indices']]['count'] // 3 for m in g['meshes'] for p in m['primitives']) - sum(p['triangles'] for p in parts); wrong = total = 0; big = {}
    for p in parts:
        b = open(f"{out}/SM_{cid}_{p['name']}.rmesh", 'rb').read(); nv, ns = struct.unpack('<2i', b[4:12]); V = np.frombuffer(b, '<f4', nv * 8, 12 + ns * 68).reshape(-1, 8); I = np.frombuffer(b, '<i4', p['triangles'] * 3, 12 + ns * 68 + nv * 32).reshape(-1, 3); assert I.max() < nv and len(b) == 12 + ns * 68 + nv * 32 + I.size * 4
        N = -np.cross(V[I[:, 1], :3] - V[I[:, 0], :3], V[I[:, 2], :3] - V[I[:, 0], :3]); wrong += int(((N * V[I[:, 0], 3:6]).sum(1) < 0).sum()); total += len(I); big[p['name']] = float(np.hypot(V[:, 0], V[:, 2]).max())  # mirrored, so the corners go round the other way, as Unreal wants
    off = max(abs(big['wheel_' + k] - w['radius']) for k, w in info['wheels'].items()); held = [p['name'] for p in parts if p['name'][:4] in ('grip', 'leve')]; print(f"{cid}: {held or 'no moving handles'}, {total // 1000}k triangles in {len(parts)} parts, {lost} empty ones dropped, {100 * wrong / total:.1f}% face against their normal, wheels off by {off * 1000:.1f} mm, {len(pics)} pictures, lamps {front('L')} {front('R')}, kinds", {k: sum(m['kind'] == k for m in mats) for k in ('Coat', 'Part', 'Cut', 'Glass', 'Lamp')}); return off < .002 and wrong < total * .08 and len(held) == 2 * sum('box' in grips.get(k, {}) for k in ('out', 'in'))
sys.exit(0 if all([car(p) for p in sorted(glob.glob(SRC + '/*.glb')) if not sys.argv[3:] or os.path.basename(p)[:-4] in sys.argv[3:]]) else 1)
