"""Builds what the hands hold and what moves in the shops, to the tenth of a millimetre: beer bottles of real glass with their labels, crown caps and beer, cigarettes that burn down, joints, a lighter and a pack from scans taken apart into their moving pieces, money; and the scans that stand about in the shops.
    python tools/unreal/make_store.py unreal/Import/People unreal/Import/Store        (after fetch_people.py; needs numpy and pillow)
Each thing stands as Foot/Habits holds it: Unreal's X is the thing's Out (its front), Y the opposite of its Right, as Unreal's axes are the mirror image of ours, Z its Up; metres. Writes .rmesh files, pictures and store.json for unreal_store.py."""
import io, json, os, re, shutil, struct, sys, numpy as np
from PIL import Image, ImageFilter
SRC, OUT = sys.argv[1:3]; os.makedirs(OUT, exist_ok=True); HERE = os.path.dirname(os.path.abspath(__file__)); LIST, SKINS = [], {}
def write(name, parts):
    """parts: slot -> list of (P, N, U, T). Corners go round the way Unreal wants."""
    V, I, S, base = [], [], [], 0
    for slot, pieces in parts.items():
        n = 0
        for P, N, U, T in pieces:
            P, N, U, T = np.asarray(P, 'f8'), np.asarray(N, 'f8'), np.asarray(U, 'f8'), np.asarray(T, 'i8').reshape(-1, 3); f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); wrong = (f * (N[T[:, 0]] + N[T[:, 1]] + N[T[:, 2]])).sum(1) > 0; T = T.copy(); T[wrong] = T[wrong][:, ::-1]; ok = np.linalg.norm(f, axis=1) > 1e-14; T = T[ok]
            V.append(np.c_[P, N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12), U]); I.append(T.ravel() + base); base += len(P); n += T.size
        S.append((slot, n))
    V, I = np.concatenate(V).astype('<f4'), np.concatenate(I).astype('<i4')
    with open(f'{OUT}/SM_{name}.rmesh', 'wb') as w: w.write(b'RMSH' + struct.pack('<2i', len(V), len(S))); [w.write(s.encode().ljust(64, b'\0') + struct.pack('<i', n)) for s, n in S]; w.write(V.tobytes() + I.tobytes())
    LIST.append(dict(name=name, slots=[s for s, _ in S], triangles=len(I) // 3)); d = np.ptp(V[:, :3], 0) * 1000; print(f'{name}: {len(I) // 3:,} triangles, {d[0]:.1f} x {d[1]:.1f} x {d[2]:.1f} mm')
def lathe(prof, sides=72, a0=0., a1=2 * np.pi, uv=None, wave=None, inside=False):
    """Turns a line of (radius, height) round the upright. Smooth along it but where two points lie closer than a tenth of a millimetre."""
    p = np.array(prof, 'f8'); d = np.gradient(p, axis=0); n = np.c_[d[:, 1], -d[:, 0]]; n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12); a = np.linspace(a0, a1, sides + 1); R = p[:, 0][:, None] * (np.ones_like(a) if wave is None else wave(a, p[:, 1][:, None])); P = np.stack([R * np.cos(a), R * np.sin(a), np.repeat(p[:, 1][:, None], len(a), 1)], -1); N = np.stack([n[:, 0][:, None] * np.cos(a), n[:, 0][:, None] * np.sin(a), np.repeat(n[:, 1][:, None], len(a), 1)], -1) * (-1 if inside else 1)
    if wave is not None: du, dv = np.gradient(P, axis=1), np.gradient(P, axis=0); q = np.cross(du, dv); s = np.sign((q * N).sum(-1, keepdims=True)); N = q * np.where(s == 0, 1, s)
    U = np.stack(np.broadcast_arrays((a - a0) / (a1 - a0), 1 - ((p[:, 1] - p[0, 1]) / max(1e-9, np.ptp(p[:, 1])))[:, None]), -1) if uv is None else uv(np.broadcast_to(a, R.shape), np.repeat(p[:, 1][:, None], len(a), 1), R); m, k = R.shape; i, j = np.meshgrid(np.arange(m - 1), np.arange(k - 1), indexing='ij'); q = (i * k + j).ravel(); return P.reshape(-1, 3), N.reshape(-1, 3), U.reshape(-1, 2), np.concatenate([np.c_[q, q + 1, q + k + 1], np.c_[q, q + k + 1, q + k]])
S = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((np.asarray(x, 'f8') - a) / (b - a), 0, 1)); mix = lambda a, b, t: a + (b - a) * t

# ---- the bottle: 355 ml, 228 mm, its inside as Foot/Habits.cpp has it
hs = np.r_[np.linspace(.004, .126, 26), np.linspace(.128, .188, 40), np.linspace(.190, .2255, 14)]; outer = lambda h: mix(mix(.0305, .0156, S(.127, .187, h)), .0128, S(.186, .222, h))
foot = [(.0005, .0032), (.012, .0030), (.020, .0014), (.0238, .0002), (.0262, .0), (.0284, .0008), (.0299, .0026)]; lip = [(.0128, .2150), (.0129, .2156), (.0142, .2162), (.0146, .2174), (.0143, .2186), (.0131, .2196), (.0130, .2204), (.0133, .2216), (.0134, .2240), (.0132, .2262), (.0124, .2276), (.0114, .2280), (.0106, .2274), (.0104, .2262)]
body = foot + [(float(outer(h)), float(h)) for h in hs if h < .2145] + lip; inn = lambda h: np.where(h < .006, .024 + .0045 * np.sqrt(np.maximum(h, 0) / .006), mix(mix(.0285, .0135, S(.128, .186, h)), .0105, S(.186, .222, h)))
hi = np.r_[.0036, .0045, .006, np.linspace(.008, .126, 14), np.linspace(.130, .190, 24), np.linspace(.194, .2262, 8)]; inner = [(.0005, .0036)] + [(float(inn(h)) * (.98 if h < .006 else 1), float(h)) for h in hi]
label = lambda r, z0, z1, span, cols: lathe([(r(z), z) for z in np.linspace(z0, z1, 9 if cols else 3)], cols or 18, -span / 2, span / 2, lambda a, z, R: np.stack([(span / 2 - a) / span, 1 - (z - z0) / (z1 - z0)], -1)); face = lambda z: float(outer(z)) + .00022
glass = [lathe(body, 96), lathe(inner, 80, inside=True)]; LAB = (.034, .034 + .0305 * 5.05 * 820 / 2048)
for i, n in enumerate(('timberline', 'blackbear', 'passsummit', 'oldsawmill')): write('Bottle' + str(i), {'glass': glass, 'label_' + n: [label(face, *LAB, 5.05, 72)], 'neck_' + n: [label(face, .184, .207, 6.2, 64)]})
write('BeerFill', {'beer': [lathe([(.0004, .0038)] + [(float(inn(h)) - .0004, float(h)) for h in hi[1:] if h < .2255] + [(.0004, .2256)], 72)]})  # as much of it as Glass::Plane lets show
flute = lambda a, z: 1 + .052 * np.cos(21 * a) * S(.0028, .0, z) ** 1.0; crown = [(.0001, .0062), (.006, .00615), (.0105, .0059), (.0127, .0052), (.0138, .0040), (.0143, .0024), (.0152, .0008), (.0158, .0), (.0154, .0002), (.0139, .0022), (.0132, .0042), (.010, .0052), (.0001, .0054)]
for i in range(4): write('Cap' + str(i), {'cap': [lathe(crown, 168, uv=lambda a, z, R, i=i: np.stack([.25 + .5 * (i % 2) + np.cos(a) * R * -np.sign(1) * 16.5 * 0 + np.sin(a) * R * 16.5, .25 + .5 * (i // 2) - np.cos(a) * R * 16.5], -1), wave=flute)]})
far = [(.0005, .001), (.0290, .0), (.0305, .004), (.0305, .127), (.0285, .142), (.0215, .165), (.0156, .188), (.0128, .215), (.0146, .2174), (.0133, .2205), (.0133, .222)]
for i, n in enumerate(('timberline', 'blackbear', 'passsummit', 'oldsawmill')): write('BottleFar' + str(i), {'glassfar': [lathe(far, 20)], 'label_' + n: [label(lambda z: .0309, *LAB, 5.05, 0)], 'neck_' + n: [label(lambda z: float(outer(z)) + .0004, .184, .207, 6.2, 0)], 'cap': [lathe([(.0001, .2286), (.0125, .2282), (.0152, .2232), (.0156, .2222)], 20, uv=lambda a, z, R, i=i: np.stack([.25 + .5 * (i % 2) + np.sin(a) * R * 16.5, .25 + .5 * (i // 2) - np.cos(a) * R * 16.5], -1))]})

# ---- cigarettes: along Z from the lips; the paper is a metre long and shrunk to what is left, so are ash and glow
R0 = .0039; soft = lambda a, z: 1 + .010 * np.sin(3 * a + z * 9) + .006 * np.sin(5 * a - z * 21)
write('CigFilter', {'filter': [lathe([(.0001, .0002), (.0036, .0), (.0039, .0003), (.00395, .0006)] + [(.00395, z) for z in np.linspace(.002, .0265, 8)] + [(.0039, .0268)], 40, uv=lambda a, z, R: np.stack([a / 6.283, np.clip(z / .027, 0, 1)], -1))]})
write('CigPaper', {'paper': [lathe([(R0, z) for z in np.linspace(0, 1, 26)], 40, uv=lambda a, z, R: np.stack([a / 6.283, 1 - z], -1), wave=soft)]}); write('CigEnd', {'tobacco': [lathe([(.0001, .0004), (.0024, .0003), (.0037, 0)], 32, uv=lambda a, z, R: np.stack([.5 + np.cos(a) * R * 120, .5 + np.sin(a) * R * 120], -1))]})
rough = lambda a, z: 1 + .13 * np.sin(4 * a + 11 * z) * np.sin(23 * z + a) + .07 * np.sin(9 * a - 31 * z); write('CigAsh', {'ash': [lathe([(.0037, 0), (.00385, .08), (.0037, .4), (.0034, .75), (.0027, .93), (.0001, 1.)], 36, uv=lambda a, z, R: np.stack([a / 6.283, 1 - z], -1), wave=rough)]}); write('CigGlow', {'glow': [lathe([(.0040, 0), (.0041, .3), (.0039, .7), (.0036, 1.)], 32, uv=lambda a, z, R: np.stack([a / 6.283, z], -1))]})
jr = lambda t: mix(.0031, .0056, t); twist = lambda a, z: 1 + .020 * np.sin(a * 2 + z * 26) + .014 * np.sin(5 * a + z * 11) + .012 * np.sin(3 * a - z * 37)
write('JointTip', {'card': [lathe([(.0001, .0004), (.0026, .0), (.0031, .0002), (.0031, .0218)], 36)]}); write('JointPaper', {'rolling': [lathe([(jr(t), t) for t in np.linspace(0, 1, 40)], 44, uv=lambda a, z, R: np.stack([a / 6.283, 1 - z], -1), wave=twist)]}); write('JointTwist', {'rolling': [lathe([(.0056, 0), (.0050, .0014), (.0032, .0034), (.0016, .0055), (.0013, .0078), (.0019, .0098), (.0024, .0112)], 40, wave=lambda a, z: 1 + .30 * np.sin(6 * a + z * 900) * S(.001, .005, z))]})
def noise(w, h, k, seed): r = np.random.default_rng(seed).random((h // k + 2, w // k + 2)); return np.asarray(Image.fromarray((r * 255).astype('u1')).resize((w, h), Image.BICUBIC), 'f4') / 255
def save(name, rgb, a=None): c = np.dstack([rgb, np.ones(rgb.shape[:2]) if a is None else a]); Image.fromarray((np.clip(c, 0, 1) * 255 + .5).astype('u1'), 'RGBA').save(f'{OUT}/T_{name}_C.png', compress_level=4); return f'T_{name}_C'
v = np.linspace(0, 1, 512)[:, None]; n1, n2, n3 = noise(512, 512, 4, 1), noise(512, 512, 12, 2), noise(512, 512, 40, 3); cork = np.array([.80, .55, .29]) * (.90 + .16 * n3[..., None]); fleck = ((n2 > .66) & (n1 > .45))[..., None]; cork = np.where(fleck, cork * [1.20, 1.22, 1.25], cork * (1 - .22 * ((n2 < .30) & (n1 < .5))[..., None])); ring = np.abs(v - .985) < .006; cork = np.where(ring[..., None], [.72, .58, .30], cork); cork = np.where((v < .022)[..., None], [.93, .91, .86], cork)
SKINS['filter'] = dict(map=save('Filter', cork), rough=.62); grain = noise(512, 512, 2, 5); lines = .5 + .5 * np.sin(np.linspace(0, 1, 512)[:, None] * 512 * np.pi / 3); SKINS['paper'] = dict(map=save('Paper', np.repeat((.90 + .035 * grain + .018 * lines)[..., None], 3, 2) * [1, .995, .975]), rough=.85); SKINS['rolling'] = dict(map=save('Rolling', np.repeat((.80 + .07 * n1 + .06 * n3)[..., None], 3, 2) * [1, .965, .87]), rough=.8); SKINS['card'] = dict(colour=[.78, .72, .60], rough=.9)
t = noise(512, 512, 7, 8) * .6 + noise(512, 512, 3, 9) * .4; SKINS['tobacco'] = dict(map=save('Tobacco', np.stack([mix(.12, .46, t), mix(.06, .27, t), mix(.02, .10, t)], -1)), rough=1.); a_ = noise(512, 512, 5, 10) * .5 + noise(512, 512, 16, 11) * .5; crack = np.clip((np.abs(noise(512, 512, 22, 12) - .5) * 14), 0, 1); g = np.clip(mix(.20, .78, a_) * mix(.35, 1, crack), 0, 1); SKINS['ash'] = dict(map=save('Ash', np.stack([g, g * .985, g * .96], -1), 1 - crack), rough=1.); SKINS['glow'] = dict(map=save('Glow', np.stack([mix(.55, 1, a_), mix(.05, .42, a_ ** 2), .02 + .05 * a_], -1), 1 - v * np.ones((1, 512))), kind='Glow')
SKINS |= dict(glass=dict(kind='Glass', colour=[.36, .115, .018]), glassfar=dict(kind='Far', colour=[.060, .017, .004], rough=.09), beer=dict(kind='Beer'), cap=dict(map='caps', rough=.34, metal=.25))
for f in [q for q in os.listdir(f'{HERE}/labels') if q.endswith('.png')]: shutil.copy(f'{HERE}/labels/{f}', f'{OUT}/{"T_" + f if f.startswith("packs") else f}') if False else Image.open(f'{HERE}/labels/{f}').convert('RGB').resize((1024, 1024) if 'caps' in f else (2048, 1024) if f[:4] in ('labe', 'bill') else (2048, 512), Image.LANCZOS).save(f'{OUT}/T_{f[:-4]}_C.png', compress_level=4)
SKINS['cap']['map'] = 'T_caps_C'; SKINS['packs'] = dict(map='T_packs_C', rough=.35)
for n in ('timberline', 'blackbear', 'passsummit', 'oldsawmill'): SKINS['label_' + n] = dict(map=f'T_label_{n}_C', rough=.55); im = Image.open(f'{HERE}/labels/label_{n}.png').convert('RGB'); w = im.crop((524, 0, 1524, 820)).resize((640, 256), Image.LANCZOS); q = Image.new('RGB', (2048, 256), im.getpixel((60, 805))); q.paste(w, (704, 0)); q.save(f'{OUT}/T_neck_{n}_C.png', compress_level=4); SKINS['neck_' + n] = dict(map=f'T_neck_{n}_C', rough=.55)

# ---- a flame: two thin sheets that Unreal's material bends and colours; money
def sheet(w, h, turn, z=0): c, s = np.cos(turn), np.sin(turn); g = np.linspace(-.5, .5, 9); y = np.linspace(0, 1, 13); Y, X = np.meshgrid(y, g, indexing='ij'); return np.stack([X * w * s, X * w * c, Y * h + z], -1).reshape(-1, 3), np.tile([c, -s, 0.], (117, 1)), np.stack([X + .5, 1 - Y], -1).reshape(-1, 2), [(i * 9 + j + a, i * 9 + j + b, i * 9 + j + d) for i in range(12) for j in range(8) for a, b, d in ((0, 1, 10), (0, 10, 9))]
write('Flame', {'flame': [sheet(.016, .034, 0), sheet(.016, .034, np.pi / 2)]}); SKINS['flame'] = dict(kind='Flame')
x = np.linspace(-.5, .5, 33); y = np.linspace(-.5, .5, 15); Y, X = np.meshgrid(y, x, indexing='ij'); fold = lambda k, w, h: h * np.exp(-np.abs(X - k) / w)
for i, bend in enumerate((.0035 * np.sin(X * 4.2 + .5) + fold(0, .03, .0012) + .0008 * np.sin(Y * 7), -.0045 * np.cos(X * 3.1) + .0014 * np.sin(Y * 5 + 1) + fold(.02, .02, -.0010) + .0040 * np.maximum(0, X - .36) * 8 * np.maximum(0, Y + .1), .0055 * np.cos(X * 2.6 + .3) + .0013 * np.sin(X * 11 + Y * 4) + fold(-.24, .025, .0009) + fold(.26, .025, .0009))):
    P = np.stack([bend, X * .15597, Y * .06629], -1); q = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); N = (q * np.sign(q[..., :1])).reshape(-1, 3); T = [(i_ * 33 + j + a, i_ * 33 + j + b, i_ * 33 + j + d) for i_ in range(14) for j in range(32) for a, b, d in ((0, 1, 34), (0, 34, 33))]; U = np.stack([.5 - X, .5 - Y], -1).reshape(-1, 2); V_ = np.stack([.5 + X, .5 - Y], -1).reshape(-1, 2); P = P.reshape(-1, 3)
    for n, (f, b) in dict(Bill=('bill', 'billback'), Twenty=('twenty', 'twentyback')).items(): write(f'{n}{i}', {f: [(P, N, U, T)], b: [(P - [6e-5, 0, 0], -N, V_, T)]})
write('Change', {k: [([[.00005 + i * .0004, s * .078 + i * .004, t * .0331 + i * .003] for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1))], [[1, 0, 0]] * 4, [(1, 1), (0, 1), (0, 0), (1, 0)], [(0, 1, 2), (0, 2, 3)]) for i in range(n0, n1)] for k, n0, n1 in (('one', 0, 2), ('five', 2, 3), ('ten', 3, 4))})
for n, f in dict(bill='100_a', billback='100_b', twenty='20_a', twentyback='20_b', ten='10_a', five='5_a', one='1_a').items(): Image.open(f'{HERE}/labels/notes/{f}.jpg').convert('RGB').resize((1024, 512), Image.LANCZOS).save(f'{OUT}/T_{n}_C.png', compress_level=4); SKINS[n] = dict(map=f'T_{n}_C', rough=.88)

# ---- scans, taken apart. Theirs is y up, z to the front, x to its right as one looks out of it: X = z, Y = -x, Z = y
def gltf(path):
    if path.endswith('.glb'): b = open(path, 'rb').read(); L = struct.unpack('<I', b[12:16])[0]; g = json.loads(b[20:20 + L]); bufs = [b[28 + L:]]
    else: g = json.load(open(path)); bufs = [open(os.path.join(os.path.dirname(path), q['uri']), 'rb').read() for q in g['buffers']]
    TY = {5121: 'u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}; WD = dict(SCALAR=1, VEC2=2, VEC3=3, VEC4=4)
    def view(i): v = g['bufferViews'][i]; o = v.get('byteOffset', 0); return bufs[v['buffer']][o:o + v['byteLength']]
    def rd(i): a = g['accessors'][i]; v = g['bufferViews'][a['bufferView']]; w = WD[a['type']]; t = np.dtype(TY[a['componentType']]); return np.ndarray((a['count'], w), t, bufs[v['buffer']], v.get('byteOffset', 0) + a.get('byteOffset', 0), (v.get('byteStride', w * t.itemsize), t.itemsize)).copy()
    def pic(ref):
        if ref is None: return None
        im = g['images'][g['textures'][ref['index']]['source']]; return Image.open(io.BytesIO(view(im['bufferView'])) if 'bufferView' in im else os.path.join(os.path.dirname(path), im['uri']))
    return g, rd, pic
def mats(n): x, y, z, w = n.get('rotation', (0, 0, 0, 1)); R = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]); M = np.eye(4); M[:3, :3] = R * np.array(n.get('scale', (1, 1, 1))); M[:3, 3] = n.get('translation', (0, 0, 0)); return np.array(n['matrix']).reshape(4, 4).T if 'matrix' in n else M
turn = lambda v: np.stack([v[:, 2], -v[:, 0], v[:, 1]], 1)
def scan(name, path, take=None, off=None, own=False, tall=None, stand=False):
    """take: which nodes; own: about the node's own origin, as it was before it was turned; tall: metres high; stand: its foot on 0 and its middle over it."""
    g, rd, pic = gltf(path); up = {c: i for i, n in enumerate(g['nodes']) for c in n.get('children', [])}; parts = {}
    def world(i): M = mats(g['nodes'][i]); return world(up[i]) @ M if i in up else M
    for i, n in enumerate(g['nodes']):
        if 'mesh' not in n or (take and n.get('name') not in take): continue
        M = np.eye(4) if own else world(i); Q = np.linalg.inv(M[:3, :3]).T
        for p in g['meshes'][n['mesh']]['primitives']:
            m = g['materials'][p['material']]; slot = 'S_' + re.sub(r'\W', '_', m['name'])[:40]; a = p['attributes']; P = rd(a['POSITION']) @ M[:3, :3].T + M[:3, 3]; N = rd(a['NORMAL']) @ Q.T; parts.setdefault(slot, []).append([turn(P), turn(N), rd(a['TEXCOORD_0']), rd(p['indices'])])
            if slot in SKINS: continue
            b = m.get('pbrMetallicRoughness', {}); s = m.get('extensions', {}).get('KHR_materials_pbrSpecularGlossiness', {}); c = pic(s.get('diffuseTexture') or b.get('baseColorTexture')); k = SKINS[slot] = dict(kind='Cut' if m.get('alphaMode') == 'MASK' or 'alpha' in slot else 'Scan', colour=(s.get('diffuseFactor') or b.get('baseColorFactor') or [1, 1, 1])[:3], rough=b.get('roughnessFactor', 1.) if not s else 1 - s.get('glossinessFactor', .5) * .8, metal=0. if s else b.get('metallicFactor', 1.))
            if c is not None:
                size = tuple(min(2048, max(4, 2 ** round(np.log2(q)))) for q in c.size); c = c.convert('RGBA').resize(size, Image.LANCZOS); c.save(f'{OUT}/T_{slot}_C.png', compress_level=4); k['map'] = f'T_{slot}_C'; nor, arm = pic(m.get('normalTexture')), None if s else pic(b.get('metallicRoughnessTexture'))
                if nor or arm: q = np.asarray((nor or Image.new('RGB', size, (128, 128, 255))).convert('RGB').resize(size)); r = np.asarray((arm or Image.new('RGB', size, (255, 255, 255))).convert('RGB').resize(size)); Image.fromarray(np.dstack([q[..., 0], 255 - q[..., 1], r[..., 1], r[..., 2]]), 'RGBA').save(f'{OUT}/T_{slot}_M.png', compress_level=4); k['more'] = f'T_{slot}_M'
    A = np.concatenate([q[0] for v in parts.values() for q in v]); k = tall / np.ptp(A[:, 2]) if tall else 1.; o = np.array(off if off is not None else (0, 0, 0), 'f8') + ([(A[:, 0].min() + A[:, 0].max()) / 2, (A[:, 1].min() + A[:, 1].max()) / 2, A[:, 2].min()] if stand else [0, 0, 0]); [v.__setitem__(0, (v[0] - o) * k) for q in parts.values() for v in q]; write(name, parts)
P_ = f'{SRC}/scans/cigarette_pack/cigarette_pack.gltf'; scan('Pack', P_, ('cigarette_pack_main', 'cigarette_pack_foil', 'cigarette_pack_cigarettes')); scan('PackOne', P_, ('cigarette_pack_cigarette',)); L_ = f'{SRC}/scans/vintage_lighter/vintage_lighter.gltf'
for n, q in dict(LighterBody='body', LighterWheel='flintstone', LighterHammer='hammer', LighterLid='hinge').items(): scan(n, L_, ('vintage_lighter_' + q,), own=q != 'body')
for n, slug, tall in (('Stool', 'metal_stool_01', None), ('Clock', 'wall_clock', None), ('Television', 'television_02', None), ('Broom', 'plastic_broom', None), ('Wine', 'wine_bottles_01', None), ('Bananas', 'bananas', None)): scan(n, f'{SRC}/scans/{slug}/{slug}.gltf', stand=True, tall=tall)
scan('Coffee', f'{SRC}/coffee.glb', stand=True, tall=.56)

json.dump(dict(things=LIST, skins=SKINS), open(f'{OUT}/store.json', 'w'), indent=1); print(len(LIST), 'things,', sum(t['triangles'] for t in LIST), 'triangles')
