"""Takes each car from export_car.cjs apart into what Unreal needs: a mesh for the body, its glass, the steering wheel, the doors with their glass, handles (grip outside, lever inside) and straps, and each wheel and caliper about its own hub; its pictures; and a list of its materials and lamps.
    python tools/unreal/car_parts.py unreal/Import/Cars unreal/Import/CarParts [ids]        (needs numpy and pillow)
A .rmesh is: 'RMSH', points, sections (i32); for each section its name (64 bytes) and corners (i32); then for each point place, slope and picture place (8 f32, metres, x forward, y right, z up); then all corners (i32)."""
import glob, io, json, os, re, struct, sys, numpy as np
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import tires
LETTERS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'world', 'fonts', 'Overpass-Bold.ttf')
SRC, OUT = sys.argv[1:3]; TYPES = {5121: 'u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}; SIZES = dict(SCALAR=1, VEC2=2, VEC3=3, VEC4=4)
PAIRS = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'wipers.json')))
# Where the number plate sits: its middle (forward, right, up; metres), how it leans (back and up), and the dealer's own plate that it takes the place of. The two racing cars, NASCAR and GT3 R, have none; the Huracan with two turbos has its back cut open
PLATES = dict(gt2rs=((-2.2472, 0, .527), (.22, 1.), None), m4=((-2.3610, 0, .7745), (.262, 1.), 'ManufacturerPlate'), trackhawk=((-2.3710, 0, .9895), (.085, 1.), 'ManufacturerPlate'), gtd=((-2.4120, 0, .5805), (.270, 1.), 'Material_043'), huracan=((-2.0345, 0, .5560), (.096, 1.), 'ManufacturerPlate'), mclaren=((-2.1200, 0, .5050), (.245, 1.), 'ext_black_41'), rx7=((-2.2290, 0, .3800), (0., 1.), None), nismo=((-2.3000, 0, .4130), (.215, 1.), None), svj=((-2.1930, 0, .5780), (0., 1.), None), sp3=((-2.1525, 0, .3950), (.150, 1.), None))
def shifted(P, cabin, to): # a wiper's arm, smaller and with its hub elsewhere, as far from the curved glass as it was
    g = cabin['glass']; U, Q = g['up'], g['curve']; own = cabin['wipers'][0]['pivot']; curve = lambda x, s: Q[0] + Q[1] * x * x + Q[2] * s + Q[3] * s * s + Q[4] * x * x * s + Q[5] * x ** 4; x, s = P[:, 0], P[:, 1] * U[0] + P[:, 2] * U[1]; h = P[:, 1] * U[1] - P[:, 2] * U[0] - curve(x, s); x = (x - own[0]) * to['size'] + to['hub'][0]; s = (s - own[1]) * to['size'] + to['hub'][1]; h = h + curve(x, s); return np.stack([x, U[0] * s + U[1] * h, U[1] * s - U[0] * h], 1).astype('f4')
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
    for m in mats:
        if cid.startswith('nismo') and m['role'] == 'tyre': m.update(map=None, normal=None, colour=[.026, .026, .027], metal=0, rough=.86, coat=0)  # its picture has sixty spots of tread for the whole tire, and next to them nothing but black: the wall came out in black patches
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
    # ---- the back of the GT2 RS: the model has the crest's picture on its badge, of which only a grey corner shows, nothing where the number plate goes, and exhaust tips of the bumper's plastic
    tail = {}
    if cid in PLATES:
        for key, more in dict(badge=dict(role='badge', rough=.34, colour=[.020, .021, .024]), tips=dict(metal=1., rough=.24, colour=[.36, .33, .31]), plate=dict(role='plate', kind='Plate', rough=.36), frame=dict(rough=.3, colour=[.012, .012, .013]), bolts=dict(metal=1., rough=.3, colour=[.55, .55, .56])).items():
            if key in ('badge', 'tips') and cid != 'gt2rs': continue
            tail[key] = len(mats); mats.append({**dict(slot='tail_' + key, role='other', kind='Part', accent=None, lamp=None, colour=[1., 1., 1.], opacity=1., metal=0., rough=.3, coat=0, map=None, normal=None, worn=None), **more})
    def set_on(at, up, u, v, w):  # across, up along the surface and out of it, to where that is on the back of the car; up: how the surface leans, x and z
        up = np.array([up[0], 0, up[1]]) / np.hypot(*up); out = np.array([-up[2], 0, up[0]]); return (np.asarray(at) + np.outer(u, [0, 1, 0]) + np.outer(v, up) + np.outer(w, out)).astype('f4')
    def facing(P, N, U, T): turned = (-np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]) * N[T[:, 0]]).sum(1) < 0; T = T.copy(); T[turned] = T[turned][:, ::-1]; return P.astype('f4'), N.astype('f4'), U.astype('f4'), T.astype('i8')
    def outline(w, h, r, n=8): a = np.radians(np.arange(4 * n + 4) // (n + 1) * 90 + np.arange(4 * n + 4) % (n + 1) * 90 / n); q = np.arange(4 * n + 4) // (n + 1); return np.stack([np.array([1, -1, -1, 1])[q] * (w / 2 - r) + r * np.cos(a), np.array([1, 1, -1, -1])[q] * (h / 2 - r) + r * np.sin(a)], 1), np.stack([np.cos(a), np.sin(a)], 1)  # a rectangle with round corners, and which way is out
    def band(loops, bent=()):  # rings of (place, height, way out) one inside the other, each strip with edges of its own but where it is bent softly
        P, N, T = [], [], []; base = 0
        for k in range(len(loops) - 1):
            (a, za, d), (b, zb, _) = loops[k], loops[k + 1]; n = len(a); run = ((b - a) * d).sum(1).mean(); rise = zb - za; f = np.array([rise, -run]) / np.hypot(rise, run) * (1 if rise > 0 or (rise == 0 and run < 0) else -1); f = f if f[1] >= 0 else -f; nn = np.concatenate([d * f[0], np.full((n, 1), f[1])], 1); P += [np.c_[a, np.full(n, za)], np.c_[b, np.full(n, zb)]]; N += [nn, nn]; i = np.arange(n); j = (i + 1) % n; T += [np.stack([i, j, j + n], 1) + base, np.stack([i, j + n, i + n], 1) + base]; base += 2 * n
        return np.concatenate(P), np.concatenate(N), np.concatenate(T)
    def plate():  # tin with round corners in a frame of black plastic, on two screws
        at, up, _ = PLATES[cid]; W, H = .3048, .1524; put = lambda q: set_on(at, up, q[:, 0], q[:, 1], q[:, 2]); way = lambda n: set_on((0, 0, 0), up, n[:, 0], n[:, 1], n[:, 2]); ring = lambda w, h, r, z: (lambda o: (o[0], z, o[1]))(outline(w, h, r)); out = []
        a, d = outline(W, H, .0095); n = len(a); P = np.r_[np.zeros((1, 3)), np.c_[a, np.zeros(n)]]; i = np.arange(n); T = np.stack([0 * i, i + 1, (i + 1) % n + 1], 1); N = np.tile([0., 0., 1.], (n + 1, 1)); U = np.stack([P[:, 0] / W + .5, .5 - P[:, 1] / H], 1); out.append((tail['plate'], facing(put(P), way(N), U, T)))
        e = lambda o, z: ring(W + 2 * o, H + 2 * o, .0095 + o, z); P, N, T = band([e(.0055, -.004), e(.0055, .0022), e(.0045, .0032), e(-.0026, .0032), e(-.0034, .0024), e(-.0034, -.0002)]); out.append((tail['frame'], facing(put(P), way(N), np.zeros((len(P), 2)), T)))
        for x, y in ((-.0889, .0625), (.0889, .0625)):  # as far apart as they are on every American plate
            t = np.linspace(0, 2 * np.pi, 33)[:-1]; c = np.stack([np.cos(t), np.sin(t)], 1); prof = [(.0068, 0), (.0068, .0009), (.0060, .0019), (.0045, .0026), (.0026, .0030), (.0024, .0014), (0.00001, .0014)]; P, N, T = band([(c * r + [x, y], z, c) for r, z in prof]); out.append((tail['bolts'], facing(put(P), way(N), np.zeros((len(P), 2)), T)))
        return out
    def back_of(m, P, N, U, T):  # a piece of the body, and what takes the place of part of it: (material, piece) of each
        if tail and PLATES[cid][2] and mats[m]['slot'].startswith(PLATES[cid][2]):  # the dealer's plate
            at = PLATES[cid][0]; mine = (abs(P[T] - at) < (.06, .16, .09)).all(2).all(1); swapped[0] += int(mine.sum()); return [(m, (P, N, U, T[~mine]))] if (~mine).any() else []
        if cid != 'gt2rs' or mats[m]['slot'] not in ('wire_141007058', 'Coloured'): return [(m, (P, N, U, T))]
        if mats[m]['slot'] == 'wire_141007058':  # there is a hole in the paint behind it; the crest on the nose stays
            mine = (P[T][:, :, 0].max(1) < -1.9) & (abs(P[T][:, :, 1]).max(1) < .12); b = np.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'plate', 'badge_gt2rs.npz')); rim = [(-2.1988, y, z) for y, z in ((.1019, .7685), (.0815, .7685), (.0102, .769), (0, .7695), (-.0815, .7685), (-.1046, .7685))], [(-2.1969, .1019, .7705), (-2.177, .1017, .7898), (-2.177, .0812, .7898), (-2.1789, .0172, .7903), (-2.1789, 0, .7903), (-2.177, -.0812, .7898), (-2.177, -.1043, .7898), (-2.1969, -.1046, .7705)]
            slope = lambda y, up: np.array([-.7228 + .0321 * up, .29 * y, .691 + .0319 * up]); low, high = [np.array(z) for z in rim[0]], [np.array(z) for z in rim[1]]; q = np.array(low + high); f = np.array([slope(z[1], np.clip((z[2] - .7687) / .0213, 0, 1)) for z in q]); f /= np.linalg.norm(f, axis=1, keepdims=True); n = len(low); strips = []; a, c = 0, 0  # closed from edge to edge, with the points of the body round it
            while a < n - 1 or c < len(high) - 1:
                if c == len(high) - 1 or (a < n - 1 and q[a + 1][1] >= q[n + c + 1][1]): strips.append((a, a + 1, n + c)); a += 1
                else: strips.append((a, n + c + 1, n + c)); c += 1
            grid = np.array(strips)
            u, v, w = b['P'].T; up = (.0199, .0208); L = set_on((-2.18885, 0, .7799), up, u, v, w - .0001); L[:, 0] += .0019 * np.minimum(abs(u) / .0812, 1) * np.clip((L[:, 2] - .769) / .0211, 0, 1.2)
            more = [(next(k for k, z in enumerate(mats) if z['slot'] == 'Paint'), facing(q, f, np.zeros((len(q), 2)), grid)), (tail['badge'], facing(L, set_on((0, 0, 0), up, *b['N'].T), np.zeros((len(L), 2)), b['T']))]
        else:  # whatever hangs together and lies wholly where the tips are
            same = np.unique((P * 5e3).round().astype('i8'), axis=0, return_inverse=True)[1].reshape(-1); Y = abs(P[:, 1]); bad = np.zeros(same.max() + 1, bool); np.logical_or.at(bad, same, (P[:, 0] > -2.13) | (Y < .474) | (Y > .615) | (P[:, 2] < .31) | (P[:, 2] > .436)); e = same[T]
            while True:
                n = bad.sum(); bad[e[bad[e].any(1)].ravel()] = True
                if bad.sum() == n: break
            mine = ~bad[e].any(1); more = [(tail['tips'], (P, N, U, T[mine]))]
        print(f'  {cid}: {mine.sum()} triangles of {mats[m]["slot"]} at the back made anew'); return [(m, (P, N, U, T[~mine]))] + (more if mine.any() else [])
    # ---- meshes
    def lit(P, N, U, T):  # a slope that points exactly away from its own face stays black from both sides, because Unreal turns it with the side it is seen from. A tenth to a fifth of every wheel had that
        F = -np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); F /= np.linalg.norm(F, axis=1, keepdims=True).clip(1e-12); bad = (F[:, None] * N[T]).sum(2) < -.25  # corner by corner: some faces have only one that is wrong
        if not bad.any(): return P, N, U, T
        use, back = np.unique(T[bad], return_inverse=True); T = T.copy(); T[bad] = back.reshape(-1) + len(P); return np.r_[P, P[use]], np.r_[N, -N[use]], np.r_[U, U[use]], T
    def write(name, sections):
        V, I, S = [], [], []; base = 0; sections = [(m, [q for k, q in sections if k == m]) for m in dict.fromkeys(k for k, _ in sections)]; sections = [(m, q[0] if len(q) == 1 else tuple(np.concatenate([z[c] for z in q]) if c < 3 else np.concatenate([z[3] + sum(len(o[0]) for o in q[:k]) for k, z in enumerate(q)]) for c in range(4))) for m, q in sections]  # each material once
        for mat, piece in sections: (P, N, U, T) = lit(*piece); V.append(np.concatenate([P, N, U], 1)); I.append(T.ravel() + base); S.append((mats[mat]['slot'], T.size)); base += len(P)
        V, I = np.concatenate(V).astype('<f4'), np.concatenate(I).astype('<i4')
        with open(f'{out}/SM_{cid}_{name}.rmesh', 'wb') as f: f.write(b'RMSH' + struct.pack('<2i', len(V), len(S))); [f.write(s.encode().ljust(64, b'\0') + struct.pack('<i', c)) for s, c in S]; f.write(V.tobytes() + I.tobytes())
        return dict(name=name, triangles=len(I) // 3, slots=[s for s, _ in S])
    parts, lamps, doors = [], {}, {n['name']: n for n in g['nodes'] if n['name'].startswith('door')}; grips = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'door_handles.json'))).get(cid.split('_')[0], {})
    treads, swapped, hung = {}, [0], {}
    def rolling(corner, solid):  # a wheel that runs true, on a tire of the workshop. Most models have their wheels leaning as they stand on the road, so they wobbled once they turned (the car leans them now, RideCar.cpp), and tires of a few dozen corners with a blurred picture
        base = cid.split('_')[0]; own = lambda k: [q for m, q in solid if mats[m]['role'] == k]; of = own('rim') or own('tyre'); P = np.concatenate([q[0] for q in of]).astype('f8'); T = np.concatenate([q[3] + sum(len(o[0]) for o in of[:i]) for i, q in enumerate(of)]); old = [] if base == 'nascar' else own('tyre'); M, off, lean = tires.straight(P, T, np.concatenate([q[0] for q in old]).astype('f8') if old else None)
        made, kind, says = tires.stock(base, corner, info['wheels'][corner]['radius']); half, lip, out_, mid, *_ = tires.STOCK[base][1 + (corner[0] == 'R')]; side = 1 if corner[1] == 'R' else -1; new, gone = [], 0; before = sum(len(q[3]) for _, q in solid)
        for m, (P, N, U, T) in solid:
            P, N = P @ M.T - off, N @ M.T; r = np.hypot(P[:, 0], P[:, 2]); y = P[:, 1] * side - mid
            if mats[m]['role'] == 'tyre': keep = r[T].max(1) < lip * .85; gone += (~keep).sum(); T = T[keep]
            elif mats[m]['role'] == 'rim': far = -y[r > lip * .7].min(initial=0); most = half - .008; y = np.where((r > lip * .7) & (y < -.05) & (far > most), -.05 + (y + .05) * (most - .05) / max(far - .05, 1e-6), y); P = np.stack([P[:, 0], (y + mid) * side, P[:, 2]], 1)  # the barrel of the M4 came out of the back of its tire
            if len(T): use, back = np.unique(T, return_inverse=True); new.append((m, (P[use].astype('f4'), N[use].astype('f4'), U[use], back.reshape(-1, 3))))
        for part, q in made:
            key = (corner[0], part)
            if key not in treads:
                skin = f"{kind['id']}_{part}"; treads[key] = len(mats); mats.append(dict(slot=f'tire_{part}_{corner[0]}', role='tyre', kind='Tire', accent=None, lamp=None, colour=[.03, .03, .031], opacity=1., metal=0., rough=.8, coat=0, map=None, normal=None, worn=None, skin=skin))
                if part == 'wall': mm = kind['size'][2] / 60; name = f'T_{cid}_size_{corner[0]}'; sheet = Image.new('L', (1024, 96)); pen = ImageDraw.Draw(sheet); font = ImageFont.truetype(LETTERS, 79); pen.text((512, 78), says, 255, font=font, anchor='ms'); sheet.convert('RGB').save(f'{out}/{name}.png'); mats[-1].update(letters=name, size_at=[kind['size'][0], kind['size'][1] / kind['L'], 1024 * mm / 974, 96 * mm / kind['L']])
            new.append((treads[key], q))
        print(f"  {cid} {corner}: stood {lean:.1f} degrees and {np.hypot(*off[[0, 2]]) * 1000:.1f} mm off its axle, {gone} triangles of tire gone, {sum(len(q[3]) for _, q in made)} new, {says}"); swapped[0] += before - sum(len(q[3]) for _, q in new); return new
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
    nodes = [{**n_, 'name': f'wiper{k}', 'to': to} for n_ in g['nodes'] if n_.get('name') == 'wiper0' for k, to in enumerate(PAIRS.get(cid, []))]; swapped[0] -= (len(nodes) - bool(nodes)) * sum(g['accessors'][p['indices']]['count'] // 3 for n_ in nodes[:1] for p in g['meshes'][n_['mesh']]['primitives'])
    emblem = []
    for node in [n_ for n_ in g['nodes'] if not (nodes and n_.get('name') == 'wiper0')] + nodes:
        if 'mesh' not in node: continue
        name = node['name']; solid, glass, bins = [], [], {}
        for pr in g['meshes'][node['mesh']]['primitives']:
            a = pr['attributes']; T = read(pr['indices']).reshape(-1, 3).astype('i8'); P, N = read(a['POSITION']), read(a['NORMAL']); P = shifted(P, info['cabin'], node['to']) if 'to' in node else P; U = read(a['TEXCOORD_0']) if 'TEXCOORD_0' in a else np.zeros((len(P), 2), 'f4'); keep, back = np.unique(T, return_inverse=True); T = back.reshape(-1, 3); P, N, U = turn(P[keep]), turn(N[keep]), U[keep]; m = pr['material']
            if cid.startswith('nismo') and mats[m]['slot'] == 'Meshesbodytex1Mtl' and (name == 'body' or name in doors): P = P + N / np.linalg.norm(N, axis=1, keepdims=True).clip(1e-6) * .0026  # the stripe with its letters lies in the paint and not on it: they fought for every spot, and it came out torn
            area = np.linalg.norm(np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]), axis=1) / 2; ok = area > 1e-10; T, area = T[ok], area[ok]
            if not len(T): continue
            if name == 'body' and cid.startswith('huracan') and mats[m]['slot'].startswith('Badge'):  # the bull in the middle of its steering wheel was left behind in the body and stood still while the wheel turned
                hub = turn(np.array([info['steering']['at']], 'f'))[0]; on = (np.linalg.norm(P[T].mean(1) - hub, axis=1) < .06); own, back = np.unique(T[on], return_inverse=True); emblem.append((m, (P[own] - hub, N[own], U[own], back.reshape(-1, 3)))) if on.any() else None; T = T[~on]; keep, back = np.unique(T, return_inverse=True); P, N, U, T = P[keep], N[keep], U[keep], back.reshape(-1, 3); print(f"  {cid}: {on.sum()} triangles of the emblem go with the steering wheel")
            if name.startswith('wiper'): m = wiped(m)
            if mats[m]['slot'] == 'kit_carbon': U = U / .0084 # metres to repeats of the weave
            if mats[m]['kind'] == 'Shift': U, mats[m]['long'], n = lamps_of(P, N, U, T); print(f"  {cid}: {n} shift lights, {mats[m]['long']:.2f} times as long as wide")
            if name in doors: P, N, U, T = split(name, m, P, N, U, T, bins)
            if not len(T): continue
            (glass if mats[m]['kind'] == 'Glass' and (name == 'body' or name in doors) else solid).extend(back_of(m, P, N, U, T) if name == 'body' else [(m, (P, N, U, T))])
            if name == 'body' and mats[m]['lamp'] == 'headlight':
                mid = P[T].mean(1)
                for side, k in (('L', mid[:, 1] < -.3), ('R', mid[:, 1] > .3)):
                    if k.any(): s = lamps.setdefault(side, [0, np.zeros(3)]); s[0] += area[k].sum(); s[1] += (mid[k] * area[k, None]).sum(0)
        if name == 'steering_wheel': solid += emblem
        if solid and name.startswith('wheel_') and cid.split('_')[0] in tires.STOCK: hung[name] = solid; continue
        if solid: parts.append(write(name, solid))
        if glass: parts.append(write('glass' if name == 'body' else name + '_glass', glass))
        for k, v in bins.items(): parts.append(write(k, v))
    for name, solid in hung.items():
        if name[-1] == 'R' and cid.split('_')[0] in ('gt2rs', 'nismo', 'mclaren', 'rx7', 'gtd', 'svj', 'huracan'): left = hung[name[:-1] + 'L']; swapped[0] += sum(len(q[3]) for _, q in solid) - sum(len(q[3]) for _, q in left); solid = [(m, (P * [-1, -1, 1], N * [-1, -1, 1], U, T)) for m, (P, N, U, T) in left]  # these models have a mirrored wheel on the right, with NISMO, RS, 765LT and the horse written backwards
        parts.append(write(name, rolling(name[6:], solid)))
    if tail: parts.append(write('mod_plate', plate()))
    if len(lamps) == 2 and abs(lamps['L'][1][0] / lamps['L'][0] - lamps['R'][1][0] / lamps['R'][0]) > .2: a = max(lamps.values(), key=lambda s: s[1][0] / s[0]); m = a[1] / a[0]; lamps = {s: [1, np.array([m[0], abs(m[1]) * z, m[2]])] for s, z in (('L', -1), ('R', 1))}  # only one side is really a lamp
    front = lambda s: [round(float(v), 4) for v in lamps[s][1] / lamps[s][0]] if s in lamps else [1.9, -.65 if s == 'L' else .65, .65]; at, ax = (turn(np.array([info['steering'][k]], 'f'))[0] for k in ('at', 'axis'))
    json.dump(dict(id=cid, name=info['name'], materials=mats, parts=parts, lamps=dict(L=front('L'), R=front('R')), steering=dict(at=at.round(4).tolist(), axis=ax.round(5).tolist())), open(f'{out}/parts.json', 'w'), indent=1)
    # ---- checks: nothing lost, nothing inside out, wheels as large as they should be
    lost = sum(g['accessors'][p['indices']]['count'] // 3 for m in g['meshes'] for p in m['primitives']) - sum(p['triangles'] for p in parts) - swapped[0]; wrong = total = 0; big = {}
    for p in parts:
        b = open(f"{out}/SM_{cid}_{p['name']}.rmesh", 'rb').read(); nv, ns = struct.unpack('<2i', b[4:12]); V = np.frombuffer(b, '<f4', nv * 8, 12 + ns * 68).reshape(-1, 8); I = np.frombuffer(b, '<i4', p['triangles'] * 3, 12 + ns * 68 + nv * 32).reshape(-1, 3); assert I.max() < nv and len(b) == 12 + ns * 68 + nv * 32 + I.size * 4
        N = -np.cross(V[I[:, 1], :3] - V[I[:, 0], :3], V[I[:, 2], :3] - V[I[:, 0], :3]); wrong += int(((N * V[I[:, 0], 3:6]).sum(1) < 0).sum()); total += len(I); big[p['name']] = float(np.hypot(V[:, 0], V[:, 2]).max())  # mirrored, so the corners go round the other way, as Unreal wants
    off = max(abs(big['wheel_' + k] - w['radius']) for k, w in info['wheels'].items()); held = [p['name'] for p in parts if p['name'][:4] in ('grip', 'leve')]; print(f"{cid}: {held or 'no moving handles'}, {total // 1000}k triangles in {len(parts)} parts, {lost} empty ones dropped, {100 * wrong / total:.1f}% face against their normal, wheels off by {off * 1000:.1f} mm, {len(pics)} pictures, lamps {front('L')} {front('R')}, kinds", {k: sum(m['kind'] == k for m in mats) for k in ('Coat', 'Part', 'Cut', 'Glass', 'Lamp')}); zoned(cid); return off < .002 and wrong < total * .08 and len(held) == 2 * sum('box' in grips.get(k, {}) for k in ('out', 'in'))
def zoned(cid): import cabin_zones; cabin_zones.PARTS = os.path.abspath(OUT); cabin_zones.weaves(); cabin_zones.mark(cid)  # which triangles of the cabin are seats, dash, carpet and so on
sys.exit(0 if all([car(p) for p in sorted(glob.glob(SRC + '/*.glb')) if not sys.argv[3:] or os.path.basename(p)[:-4] in sys.argv[3:]]) else 1)
