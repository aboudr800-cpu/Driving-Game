"""Builds what the hands hold and what moves in the shops, to the tenth of a millimetre: beer bottles of real glass with their labels, crown caps and beer, cigarettes that burn down, joints, a lighter and a pack from scans taken apart into their moving pieces, money; and the scans that stand about in the shops.
    python tools/unreal/make_store.py unreal/Import/People unreal/Import/Store        (after fetch_people.py; needs numpy and pillow)
Each thing stands as Foot/Habits holds it: Unreal's X is the thing's Out (its front), Y the opposite of its Right, as Unreal's axes are the mirror image of ours, Z its Up; metres. Writes .rmesh files, pictures and store.json for unreal_store.py."""
import io, json, os, re, shutil, struct, sys, numpy as np
from PIL import Image, ImageFilter
SRC, OUT = sys.argv[1:3]; os.makedirs(OUT, exist_ok=True); HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); LIST, SKINS = [], {}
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
    d = np.ptp(V[:, :3], 0) * 1000; LIST.append(dict(name=name, slots=[s for s, _ in S], triangles=len(I) // 3, size=[round(float(q) / 1000, 4) for q in d])); print(f'{name}: {len(I) // 3:,} triangles, {d[0]:.1f} x {d[1]:.1f} x {d[2]:.1f} mm')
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
glass = [lathe(body, 96), lathe(inner, 80, inside=True)]; LAB, NECK, BEERS, TURN = (.030, .114), (.150, .207), ('corona', 'heineken', 'budlight'), 2 * np.pi
for i, n in enumerate(BEERS): write('Bottle' + str(i), {'glass_' + n: glass, 'label_' + n: [label(face, *LAB, TURN, 96)]} | ({} if n == 'corona' else {'neck_' + n: [label(face, *NECK, TURN, 72)]}))
write('BeerFill', {'beer': [lathe([(.0004, .0038)] + [(float(inn(h)) - .0004, float(h)) for h in hi[1:] if h < .2255] + [(.0004, .2256)], 72)]})  # as much of it as Glass::Plane lets show
# ---- a tumbler from the casino's bar, 92 mm, its inside as Foot/Habits.cpp has it (Glass::Low, Wide): a thick foot, a fine rim, and three lumps of ice with their corners melted round. Whisky, an Old Fashioned with a twist of orange peel, a Negroni with half a slice
def lump_(at, half, turn, tip, k=26):
    t, p = np.meshgrid(np.linspace(0, np.pi, k), np.linspace(0, 2 * np.pi, 2 * k), indexing='ij'); d = np.stack([np.sin(t) * np.cos(p), np.sin(t) * np.sin(p), np.cos(t)], -1); r = (np.abs(d) ** 7).sum(-1, keepdims=True) ** (-1 / 7); q = d * r; n = np.sign(q) * np.abs(q) ** 6; q = q * half * (1 + .03 * np.sin(q[..., :1] * 3 + turn * 5) * np.cos(q[..., 1:2] * 4)); c, s = np.cos(turn), np.sin(turn); A = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]]); c, s = np.cos(tip), np.sin(tip); A = A @ np.array([[1, 0, 0], [0, c, -s], [0, s, c]]); i, j = np.meshgrid(np.arange(k - 1), np.arange(2 * k - 1), indexing='ij'); q_ = (i * 2 * k + j).ravel(); return (q @ A.T + np.array(at)).reshape(-1, 3), (n @ A.T).reshape(-1, 3), np.stack([p / 6.283, t / 3.1416], -1).reshape(-1, 2), np.concatenate([np.c_[q_, q_ + 1, q_ + 2 * k + 1], np.c_[q_, q_ + 2 * k + 1, q_ + 2 * k]])
wide = lambda h: .0300 + .0050 * (h - .012) / .080; tum = [lathe([(.0005, .0008), (.022, .0006), (.0290, .0), (.0312, .0010), (.0322, .0040), (.0326, .012)] + [(wide(h) + .0021, h) for h in np.linspace(.016, .0895, 10)] + [(.0366, .0913), (.0359, .0920), (.0351, .0913)], 96), lathe([(.0005, .0118), (.024, .0120), (.0288, .0132)] + [(wide(h), h) for h in np.linspace(.017, .0905, 10)], 80, inside=True)]
ICE = [lump_((.0105, .0075, .0265), .0122, .3, .10), lump_((-.0105, -.0065, .0300), .0118, 1.1, -.28), lump_((.0030, -.0040, .0545), .0120, .7, .42)]; g_ = np.linspace(-1, 1, 25); Y, X = np.meshgrid(np.linspace(-1, 1, 7), g_, indexing='ij'); quads = lambda m, k: [(i * k + j + a, i * k + j + b, i * k + j + d) for i in range(m - 1) for j in range(k - 1) for a, b, d in ((0, 1, k + 1), (0, k + 1, k))]
def skin(P, th): q = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); N = q / np.linalg.norm(q, axis=-1, keepdims=True); U = np.stack([X * .5 + .5, Y * .5 + .5], -1).reshape(-1, 2); T = quads(*X.shape); return (P.reshape(-1, 3), N.reshape(-1, 3), U, T), ((P - N * th).reshape(-1, 3), -N.reshape(-1, 3), U, T)
a = X * 1.25 + .35 * Y; twist = np.stack([.0225 * np.cos(a) + .004, .0225 * np.sin(a), .0700 + .0085 * Y + .010 * X * X], -1); PEEL = skin(twist, .0011); r_ = .52 + .48 * Y; b_ = X * np.pi / 2; half = np.stack([.0125 + 0 * X, .0285 * r_ * np.sin(b_), .0655 + .0285 * r_ * np.cos(b_)], -1); FRONT, BACK = skin(half, .005); EDGE = lathe([(.0285, 0), (.0287, .0025), (.0285, .005)], 40, -np.pi / 2, np.pi / 2); EDGE = (np.stack([.0125 - EDGE[0][:, 2] * np.sign(FRONT[1][0, 0]), EDGE[0][:, 1], .0655 + EDGE[0][:, 0]], -1), np.stack([-EDGE[1][:, 2], EDGE[1][:, 1], EDGE[1][:, 0]], -1), EDGE[2], EDGE[3])
write('Bottle3', {'glass_tumbler': tum, 'ice': ICE}); write('Bottle4', {'glass_tumbler': tum, 'ice': ICE[:2] + [lump_((-.0060, .0020, .0545), .0120, 1.4, .25)], 'peel': [PEEL[0]], 'pith': [PEEL[1]]}); write('Bottle5', {'glass_tumbler': tum, 'ice': ICE, 'orange': [FRONT, BACK], 'peel': [EDGE]})
write('DrinkFill', {'drink': [lathe([(.0004, .0124)] + [(float(wide(h)) - .0004, float(h)) for h in np.linspace(.0135, .0905, 24)] + [(.0004, .0906)], 72)]})
flute = lambda a, z: 1 + .052 * np.cos(21 * a) * S(.0028, .0, z) ** 1.0; crown = [(.0001, .0062), (.006, .00615), (.0105, .0059), (.0127, .0052), (.0138, .0040), (.0143, .0024), (.0152, .0008), (.0158, .0), (.0154, .0002), (.0139, .0022), (.0132, .0042), (.010, .0052), (.0001, .0054)]
for i in range(3): write('Cap' + str(i), {'cap': [lathe(crown, 168, uv=lambda a, z, R, i=i: np.stack([.25 + .5 * (i % 2) + np.cos(a) * R * -np.sign(1) * 16.5 * 0 + np.sin(a) * R * 16.5, .25 + .5 * (i // 2) - np.cos(a) * R * 16.5], -1), wave=flute)]})
far = [(.0005, .001), (.0290, .0), (.0305, .004), (.0305, .127), (.0285, .142), (.0215, .165), (.0156, .188), (.0128, .215), (.0146, .2174), (.0133, .2205), (.0133, .222)]
for i, n in enumerate(BEERS): write('BottleFar' + str(i), {'far_' + n: [lathe(far, 20)], 'label_' + n: [label(lambda z: .0309, *LAB, TURN, 24)], 'cap': [lathe([(.0001, .2286), (.0125, .2282), (.0152, .2232), (.0156, .2222)], 20, uv=lambda a, z, R, i=i: np.stack([.25 + .5 * (i % 2) + np.sin(a) * R * 16.5, .25 + .5 * (i // 2) - np.cos(a) * R * 16.5], -1))]} | ({} if n == 'corona' else {'neck_' + n: [label(lambda z: float(outer(z)) + .0005, *NECK, TURN, 20)]}))

# ---- what is left of a smoke: ash and glow, along Z, a metre long and shrunk to size. The cigarette and the joint themselves are scans, further down
soft = lambda a, z: 1 + .010 * np.sin(3 * a + z * 9) + .006 * np.sin(5 * a - z * 21)
write('CigEnd', {'tobacco': [lathe([(.0001, .0004), (.0024, .0003), (.0037, 0)], 32, uv=lambda a, z, R: np.stack([.5 + np.cos(a) * R * 120, .5 + np.sin(a) * R * 120], -1))]})
lump = lambda a, z: 1 + .10 * np.sin(4 * a + 11 * z) * np.sin(23 * z + a) + .06 * np.sin(9 * a - 31 * z) + .035 * np.sin(17 * a + 47 * z); hz = np.r_[np.linspace(0, .86, 30), np.linspace(.88, 1, 12)]
write('CigAsh', {'ash': [lathe([(.0039 * max(.012, float((1 - .10 * z) * np.sqrt(max(0, 1 - max(0, (z - .72) / .28) ** 2.4)))), z) for z in hz], 48, uv=lambda a, z, R: np.stack([a / 6.283 * 2, (1 - z) * .8], -1), wave=lump)]}); write('CigGlow', {'glow': [lathe([(.0036, -.4), (.00385, 0), (.0038, .25), (.0034, .6), (.0022, .9), (.0001, 1.)], 40, uv=lambda a, z, R: np.stack([a / 6.283 * 2, z * .3 + .3], -1), wave=lump)]})  # the ember is a coal inside the ash
def noise(w, h, k, seed): r = np.random.default_rng(seed).random((h // k + 2, w // k + 2)); return np.asarray(Image.fromarray((r * 255).astype('u1')).resize((w, h), Image.BICUBIC), 'f4') / 255
def save(name, rgb, a=None): c = np.dstack([rgb, np.ones(rgb.shape[:2]) if a is None else a]); Image.fromarray((np.clip(c, 0, 1) * 255 + .5).astype('u1'), 'RGBA').save(f'{OUT}/T_{name}_C.png', compress_level=4); return f'T_{name}_C'
v = np.linspace(0, 1, 512)[:, None]; a_ = noise(512, 512, 5, 10) * .5 + noise(512, 512, 16, 11) * .5; crack = np.clip((np.abs(noise(512, 512, 22, 12) - .5) * 14), 0, 1); g = np.clip(mix(.20, .78, a_) * mix(.35, 1, crack), 0, 1); SKINS['ash'] = dict(map=save('Ash', np.stack([g, g * .985, g * .96], -1), 1 - crack), rough=1.); SKINS['glow'] = dict(map=save('Glow', np.stack([mix(.55, 1, a_), mix(.05, .42, a_ ** 2), .02 + .05 * a_], -1), 1 - v * np.ones((1, 512))), kind='Glow')
GLASS = dict(corona=([.55, .60, .56], .05, [.50, .30, .055]), heineken=([.010, .060, .012], .34, [.016, .105, .018]), budlight=([.030, .0085, .0015], .42, [.050, .014, .003]))  # the glass, how much it hides, and how a full one looks from afar
SKINS |= {'glass_' + n: dict(kind='Glass', colour=c, thick=t) for n, (c, t, f) in GLASS.items()} | {'far_' + n: dict(kind='Far', colour=f) for n, (c, t, f) in GLASS.items()} | dict(beer=dict(kind='Beer'), drink=dict(kind='Drink'), glass_tumbler=dict(kind='Glass', colour=[.62, .66, .66], thick=.03), ice=dict(kind='Glass', colour=[.80, .86, .88], thick=.16), peel=dict(colour=[.80, .27, .015], rough=.42), pith=dict(colour=[.80, .62, .36], rough=.8), orange=dict(map='T_Orange_C', rough=.30), cap=dict(map='caps', rough=.34, metal=.25))
for f, size in [('caps', (1024, 1024)), ('packs', (2048, 512))] + [('label_' + n, (2048, 1024)) for n in BEERS] + [('neck_' + n, (1024, 512)) for n in BEERS[1:]]: Image.open(f'{HERE}/labels/{f}.png').convert('RGBA').resize(size, Image.LANCZOS).save(f'{OUT}/T_{f}_C.png', compress_level=4); SKINS[f] = dict(map=f'T_{f}_C', rough=.42 if f in ('packs', 'neck_heineken') else .5, **(dict(kind='Cut') if f[0] in 'ln' else {}))
SKINS['cap'].update(map='T_caps_C')
q_ = np.linspace(0, 1, 256); V_, U_ = np.meshgrid(q_, q_, indexing='ij'); seg = np.abs(((U_ * 5) % 1) - .5) * 2; web = np.clip((seg - .90) * 12, 0, 1) * (V_ < .90) + np.clip((V_ - .885) * 40, 0, 1) + np.clip((.10 - V_) * 14, 0, 1); f_ = np.clip(web, 0, 1)[..., None]; pulp = np.stack([.93 + 0 * U_, .40 + .10 * np.sin(U_ * 160 + 6 * np.sin(V_ * 14)) * .5 + .05 * V_, .035 + 0 * U_], -1); Image.fromarray((np.clip(pulp * (1 - f_) + np.array([.97, .84, .58]) * f_, 0, 1) * 255).astype('u1')).save(f'{OUT}/T_Orange_C.png')

# ---- a flame: two thin sheets that Unreal's material bends and colours; money
def sheet(w, h, turn, z=0): c, s = np.cos(turn), np.sin(turn); g = np.linspace(-.5, .5, 9); y = np.linspace(0, 1, 13); Y, X = np.meshgrid(y, g, indexing='ij'); return np.stack([X * w * s, X * w * c, Y * h + z], -1).reshape(-1, 3), np.tile([c, -s, 0.], (117, 1)), np.stack([X + .5, 1 - Y], -1).reshape(-1, 2), [(i * 9 + j + a, i * 9 + j + b, i * 9 + j + d) for i in range(12) for j in range(8) for a, b, d in ((0, 1, 10), (0, 10, 9))]
write('Flame', {'flame': [sheet(.016, .034, 0), sheet(.016, .034, np.pi / 2)]}); SKINS['flame'] = dict(kind='Flame')
x = np.linspace(-.5, .5, 33); y = np.linspace(-.5, .5, 15); Y, X = np.meshgrid(y, x, indexing='ij'); fold = lambda k, w, h: h * np.exp(-np.abs(X - k) / w)
for i, bend in enumerate((.0035 * np.sin(X * 4.2 + .5) + fold(0, .03, .0012) + .0008 * np.sin(Y * 7), -.0045 * np.cos(X * 3.1) + .0014 * np.sin(Y * 5 + 1) + fold(.02, .02, -.0010) + .0040 * np.maximum(0, X - .36) * 8 * np.maximum(0, Y + .1), .0055 * np.cos(X * 2.6 + .3) + .0013 * np.sin(X * 11 + Y * 4) + fold(-.24, .025, .0009) + fold(.26, .025, .0009))):
    P = np.stack([bend, X * .15597, Y * .06629], -1); q = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); N = (q * np.sign(q[..., :1])).reshape(-1, 3); T = [(i_ * 33 + j + a, i_ * 33 + j + b, i_ * 33 + j + d) for i_ in range(14) for j in range(32) for a, b, d in ((0, 1, 34), (0, 34, 33))]; U = np.stack([.5 - X, .5 - Y], -1).reshape(-1, 2); V_ = np.stack([.5 + X, .5 - Y], -1).reshape(-1, 2); P = P.reshape(-1, 3)
    for n, (f, b) in dict(Bill=('bill', 'billback'), Twenty=('twenty', 'twentyback')).items(): write(f'{n}{i}', {f: [(P, N, U, T)], b: [(P - [6e-5, 0, 0], -N, V_, T)]})
# the same note hung over an arm: straight on top, then down on both sides, no longer than it is, its corners a little lifted
s_ = np.linspace(-1, 1, 41); Y, Z_ = np.meshgrid(np.linspace(-.5, .5, 9), s_, indexing='ij')
for i, (left, right, curl) in enumerate(((.98, 1.08, .10), (1.16, .92, -.06), (.86, 1.14, .04))):
    turn_ = lambda s, s0: np.sign(s) * np.where(s < 0, left, right) * (1 - np.exp(-(np.abs(s) / .46) ** 2.1)) + curl * Y * np.abs(s) ** 3 * np.sign(s) + .05 * np.sin(s * 5 + i * 2 + Y * 2)
    a_ = turn_(Z_, 0); h = .15597 / 80; mid = lambda q: np.concatenate([np.zeros((9, 1)), np.cumsum((q[:, 1:] + q[:, :-1]) / 2, 1) * h * 2 / 2 * 1], 1); y_ = mid(np.cos(a_)) * 2; x_ = -mid(np.sin(a_)) * 2; y_ -= y_[:, 20:21]; x_ -= x_[:, 20:21]; P = np.stack([x_, y_, Y * .06629], -1); q = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); N = q * np.sign(q[4:5, 20:21, :1]); N = N.reshape(-1, 3); P = P.reshape(-1, 3); T = [(r * 41 + j + a, r * 41 + j + b, r * 41 + j + d) for r in range(8) for j in range(40) for a, b, d in ((0, 1, 42), (0, 42, 41))]; U = np.stack([.5 - Z_ / 2, .5 - Y], -1).reshape(-1, 2); V_ = np.stack([.5 + Z_ / 2, .5 - Y], -1).reshape(-1, 2)
    write(f'Lap{i}', {'bill': [(P, N, U, T)], 'billback': [(P - N / np.linalg.norm(N, axis=1, keepdims=True) * 6e-5, -N, V_, T)]}); write(f'LapBack{i}', {'billback': [(P, N, U, T)], 'bill': [(P - N / np.linalg.norm(N, axis=1, keepdims=True) * 6e-5, -N, V_, T)]})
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
def scan(name, path, take=None, off=None, own=False, tall=None, stand=False, pre='', yaw=0, tip=False):
    """take: which nodes; own: about the node's own origin, as it was before it was turned; tall: metres high; stand: its foot on 0 and its middle over it; yaw: turned so far; tip: a scan that leans, set upright."""
    g, rd, pic = gltf(path); up = {c: i for i, n in enumerate(g['nodes']) for c in n.get('children', [])}; parts = {}
    def world(i): M = mats(g['nodes'][i]); return world(up[i]) @ M if i in up else M
    for i, n in enumerate(g['nodes']):
        if 'mesh' not in n or (take and n.get('name') not in take): continue
        M = np.eye(4) if own else world(i); Q = np.linalg.inv(M[:3, :3]).T
        for p in g['meshes'][n['mesh']]['primitives']:
            m = g['materials'][p['material']]; slot = 'S_' + pre + re.sub(r'\W', '_', m['name'])[:40]; a = p['attributes']; P = rd(a['POSITION']) @ M[:3, :3].T + M[:3, 3]; N = rd(a['NORMAL']) @ Q.T; parts.setdefault(slot, []).append([turn(P), turn(N), rd(a['TEXCOORD_0']), rd(p['indices'])])
            if slot in SKINS: continue
            b = m.get('pbrMetallicRoughness', {}); s = m.get('extensions', {}).get('KHR_materials_pbrSpecularGlossiness', {}); c = pic(s.get('diffuseTexture') or b.get('baseColorTexture')); k = SKINS[slot] = dict(kind='Cut' if m.get('alphaMode') == 'MASK' or 'alpha' in slot else 'Scan', colour=(s.get('diffuseFactor') or b.get('baseColorFactor') or [1, 1, 1])[:3], clear=m.get('alphaMode') == 'BLEND', rough=b.get('roughnessFactor', 1.) if not s else 1 - s.get('glossinessFactor', .5) * .8, metal=0. if s else b.get('metallicFactor', 1.))
            if c is not None:
                size = tuple(min(2048, max(4, 2 ** round(np.log2(q)))) for q in c.size); c = c.convert('RGBA').resize(size, Image.LANCZOS); c.save(f'{OUT}/T_{slot}_C.png', compress_level=4); k['map'] = f'T_{slot}_C'; nor, arm = pic(m.get('normalTexture')), None if s else pic(b.get('metallicRoughnessTexture'))
                if nor or arm: q = np.asarray((nor or Image.new('RGB', size, (128, 128, 255))).convert('RGB').resize(size)); r = np.asarray((arm or Image.new('RGB', size, (255, 255, 255))).convert('RGB').resize(size)); Image.fromarray(np.dstack([q[..., 0], 255 - q[..., 1], r[..., 1], r[..., 2]]), 'RGBA').save(f'{OUT}/T_{slot}_M.png', compress_level=4); k['more'] = f'T_{slot}_M'
    A = np.concatenate([q[0] for v in parts.values() for q in v]); B = np.eye(3)
    if tip: w, e = np.linalg.eigh(np.cov(A[::max(1, len(A) // 20000)].T)); z = e[:, 2] * np.sign(e[2, 2]); x = np.array([1., 0, 0]) - z * z[0]; x /= np.linalg.norm(x); B = np.stack([x, np.cross(z, x), z])
    if yaw: c, q = np.cos(np.radians(yaw)), np.sin(np.radians(yaw)); B = np.array([[c, -q, 0], [q, c, 0], [0, 0, 1]]) @ B
    if tip or yaw: [v.__setitem__(j, v[j] @ B.T) for q in parts.values() for v in q for j in (0, 1)]; A = A @ B.T
    k = tall / np.ptp(A[:, 2]) if tall else 1.; o = np.array(off if off is not None else (0, 0, 0), 'f8') + ([(A[:, 0].min() + A[:, 0].max()) / 2, (A[:, 1].min() + A[:, 1].max()) / 2, A[:, 2].min()] if stand else [0, 0, 0]); [v.__setitem__(0, (v[0] - o) * k) for q in parts.values() for v in q]
    wet = [q[0][:, 2].max() for n, v in parts.items() if n.endswith(('refrigerante', 'Material_006')) for q in v]  # a bottle of cola: its clear skin only where nothing is behind it
    if pre and wet:
        for n in [n for n in parts if SKINS[n].get('clear')]: parts[n] = [[*q[:3], w] for q in parts[n] for w in [q[3].reshape(-1, 3)[q[0][q[3].reshape(-1, 3)][:, :, 2].mean(1) > max(wet) - .002]] if len(w)]; SKINS[n] = dict(kind='Glass', colour=[.5, .5, .5], thick=.10)
        parts = {n: v for n, v in parts.items() if v}
    write(name, parts)
P_ = f'{SRC}/scans/cigarette_pack/cigarette_pack.gltf'; scan('Pack', P_, ('cigarette_pack_main', 'cigarette_pack_foil', 'cigarette_pack_cigarettes')); scan('PackOne', P_, ('cigarette_pack_cigarette',)); L_ = f'{SRC}/scans/vintage_lighter/vintage_lighter.gltf'
for n, q in dict(LighterBody='body', LighterWheel='flintstone', LighterHammer='hammer', LighterLid='hinge').items(): scan(n, L_, ('vintage_lighter_' + q,), own=q != 'body')
for n, slug, tall in (('Stool', 'metal_stool_01', None), ('Clock', 'wall_clock', None), ('Television', 'television_02', None), ('Broom', 'plastic_broom', None), ('Wine', 'wine_bottles_01', None), ('Bananas', 'bananas', None)): scan(n, f'{SRC}/scans/{slug}/{slug}.gltf', stand=True, tall=tall)
scan('Coffee', f'{SRC}/coffee.glb', stand=True, tall=.56)

# ---- the cigarette and the joint: scans of real ones, unrolled off their skin and laid round a fine, smooth body; along Z from the lips, at their true size. M_Smoked eats them away from the far end
from scipy.ndimage import distance_transform_edt, gaussian_filter, map_coordinates
def unroll(name, path, node, pics, tall, w, h, about=True):
    g, rd, pic = gltf(path); up = {c: i for i, n in enumerate(g['nodes']) for c in n.get('children', [])}
    def world(i): M = mats(g['nodes'][i]); return world(up[i]) @ M if i in up else M
    i = next(i for i, n in enumerate(g['nodes']) if 'mesh' in n and node in (None, n['name'])); p = g['meshes'][g['nodes'][i]['mesh']]['primitives'][0]; M = world(i); P = rd(p['attributes']['POSITION']) @ M[:3, :3].T; U = rd(p['attributes']['TEXCOORD_0']); T = rd(p['indices']).reshape(-1, 3); pics = pics or [pic(g['materials'][p['material']]['pbrMetallicRoughness']['baseColorTexture'])]
    P = P - P.mean(0); _, e = np.linalg.eigh(np.cov(P.T)); z = e[:, 2] * (-1 if about else 1); P = P @ np.stack([e[:, 0], np.cross(z, e[:, 0]), z]).T; P[:, :2] -= (P[:, :2].min(0) + P[:, :2].max(0)) / 2; P[:, 2] -= P[:, 2].min(); P *= tall / P[:, 2].max()
    n = max(8, int(np.sqrt(8e6 / len(T)))); a, b = np.meshgrid(np.arange(n + 1), np.arange(n + 1)); k = a + b <= n; a, b = a[k] / n, b[k] / n; B = np.stack([1 - a - b, a, b], 1); Q = np.einsum('kv,tvc->tkc', B, P[T]).reshape(-1, 3); V = np.einsum('kv,tvc->tkc', B, U[T]).reshape(-1, 2)
    r = np.hypot(Q[:, 0], Q[:, 1]); o = np.argsort(r); x = ((np.arctan2(Q[o, 1], Q[o, 0]) / (2 * np.pi) % 1) * w).astype(int) % w; y = np.clip(((1 - Q[o, 2] / tall) * h).astype(int), 0, h - 1); M = np.full((h, w), -1); M[y, x] = o; M = np.pad(M, ((0, 0), (w // 2,) * 2), mode='wrap'); j = distance_transform_edt(M < 0, return_distances=False, return_indices=True); M = M[j[0], j[1]][:, w // 2:-(w // 2)]; v = V[M]; out = []
    for q in pics: q = np.asarray(q.convert('RGB'), 'f4'); out.append(np.stack([map_coordinates(q[..., c], [v[..., 1] % 1.00001 * q.shape[0] - .5, v[..., 0] % 1.00001 * q.shape[1] - .5], order=1, mode='nearest') for c in range(3)], -1))
    R = gaussian_filter(r[M], (h / 260, w / 34), mode=('nearest', 'wrap')); R = np.maximum(R, .0016); hs = np.r_[np.linspace(0, .9, 60), np.linspace(.905, 1, 44)]; A = np.linspace(0, 2 * np.pi, 65); rr = R[np.clip(((1 - hs) * h).astype(int), 0, h - 1)][:, (np.linspace(0, 1, 65) * w).astype(int) % w]; Y = np.repeat(hs[:, None] * tall, 65, 1); G = np.stack([rr * np.cos(A), rr * np.sin(A), Y], -1); N = np.cross(np.gradient(G, axis=1), np.gradient(G, axis=0)); N[:, 0] = N[:, -1] = N[:, 0] + N[:, -1]; N *= np.sign((N * G * [1, 1, 0]).sum(-1, keepdims=True)); q = (np.arange(len(hs) - 1)[:, None] * 65 + np.arange(64)).ravel()
    out[0][-h // 34:] = out[0][-h // 34 - 1]
    if name == 'Cigarette': c = np.stack([gaussian_filter(out[0][..., j], 2.2, mode=('nearest', 'wrap')) for j in range(3)], -1); cork = np.clip((c[..., :1] - c[..., 2:]) / 90, 0, 1); out[0] = c * (1 - cork) * 1.08 + cork * (c * [.70, .74, .60] + c.mean(-1, keepdims=True) * [.36, .27, .30]); out[0][:14] = out[0][14:15]; out[0] = out[0].clip(0, 255)  # its print is coarse from so near, and the cork too orange
    write(name, {name.lower(): [(G.reshape(-1, 3), N.reshape(-1, 3), np.stack([np.broadcast_to(np.linspace(0, 1, 65), rr.shape), 1 - np.repeat(hs[:, None], 65, 1)], -1).reshape(-1, 2), np.r_[np.c_[q, q + 1, q + 66], np.c_[q, q + 66, q + 65]])]}); Image.fromarray(out[0].astype('u1')).save(f'{OUT}/T_{name}_C.png', compress_level=4); SKINS[name.lower()] = dict(kind='Smoked', map=f'T_{name}_C', rough=.8); print('   radius at the lips and the far end', R[-h // 20].mean().round(5), R[h // 6].mean().round(5))
Image.MAX_IMAGE_PIXELS = None; F_ = f'{SRC}/scans/cigarette_pack/'; unroll('Cigarette', F_ + 'cigarette_pack.gltf', 'cigarette_pack_cigarette', [Image.open(F_ + 'textures/cigarette_pack_diff_8k.jpg')], .083, 1024, 2048, False); unroll('Joint', f'{SRC}/goods/joint.glb', None, None, .100, 1024, 2048)
g, rd, pic = gltf(f'{SRC}/goods/leaf.glb'); q = pic(g['materials'][[m['name'] for m in g['materials']].index('aiStandardSurface5SG1')]['pbrMetallicRoughness']['baseColorTexture']).convert('RGB').resize((1024, 1024)); Image.fromarray((np.asarray(q) * [.62, .50, .36]).astype('u1')).save(f'{OUT}/T_Tobacco_C.png', compress_level=4); SKINS['tobacco'] = dict(map='T_Tobacco_C', rough=1.)

# ---- what stands on the shelves: goods.py
if os.environ.get('NO_GOODS'): raise SystemExit
from concurrent.futures import ThreadPoolExecutor  # threads: on Windows a process would run this whole file again
def shelf(a):
    n, yaw = a; V, T, N, F = [], [], [], []; d = f'{SRC}/goods/{n}'
    for l in open(d + '/model.obj'):
        k = l[:2]
        if k == 'v ': V.append(l.split()[1:4])
        elif k == 'vt': T.append(l.split()[1:3])
        elif k == 'vn': N.append(l.split()[1:4])
        elif k == 'f ': q = [tuple(int(z or 0) for z in c.split('/')) for c in l.split()[1:]]; F += [q[j] for i in range(1, len(q) - 1) for j in (0, i, i + 1)]
    u, I = np.unique(np.array(F), axis=0, return_inverse=True); V, T, N = (np.array(q, 'f8') for q in (V, T, N)); c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw)); R = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]]) @ np.array([[0, -1, 0], [-1, 0, 0], [0, 0, 1]]); P, N, U = V[u[:, 0] - 1] @ R.T, N[u[:, 2] - 1] @ R.T, T[u[:, 1] - 1] * [1, -1] + [0, 1]
    P -= [(P[:, 0].min() + P[:, 0].max()) / 2, (P[:, 1].min() + P[:, 1].max()) / 2, P[:, 2].min()]; Image.open(d + '/texture.png').convert('RGB').resize((2048, 2048), Image.LANCZOS).save(f'{OUT}/T_Good_{n}_C.png', compress_level=1); return n, [(P, N, U, I.reshape(-1, 3))]
from goods import GSO, SKETCH
with ThreadPoolExecutor(4) as pool:
    for n, part in pool.map(shelf, [(n, v[2]) for n, v in GSO.items()]): write('Good_' + n, {'Good_' + n: part}); SKINS['Good_' + n] = dict(map=f'T_Good_{n}_C', rough=.34 if GSO[n][1] in ('case', 'cake', 'candy', 'bar') else .45)
for n, (_, _, sort, yaw, tall, take) in SKETCH.items():
    scan('Good_' + n, f'{SRC}/goods/{n}.glb', take, tall=tall, stand=True, pre=n + '_', yaw=yaw, tip=n in ('Kettle', 'Pringles'))
    for k, v in SKINS.items():
        if k.startswith('S_' + n + '_') and 'thick' not in v: v.update(metal=.45 if sort == 'can' else 0., rough=dict(can=.27, chips=.32, bottle=.12).get(sort, .4)); v.pop('more', None) if sort != 'chips' else None

json.dump(dict(things=LIST, skins=SKINS), open(f'{OUT}/store.json', 'w'), indent=1); print(len(LIST), 'things,', sum(t['triangles'] for t in LIST), 'triangles')
