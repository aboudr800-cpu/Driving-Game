"""Built the first traffic. Only its semi and trailer are still used: give its result to tools/build_fleet.py, which makes traffic.bin.

    python -I tools/build_traffic.py <gazebo_models checkout> <pickup.obj> old_traffic.bin

The models are from osrf/gazebo_models (CC BY 3.0, see CREDITS.md); the pickup must first be converted from .dae to .obj.
The semi is the fire truck's cab on a new frame, pulling a trailer made here. The ambulance becomes a delivery van.

Every vehicle is one mesh, nose to -Z, on the ground at y = 0, middle of its length at z = 0. Pictures are one texture array.
The picture's alpha says what a surface is: 1 paint, .5 plain, 0 glass. `hub` holds a wheel's axle height, z and 1 / radius."""
import gzip, io, json, struct, sys
from collections import defaultdict
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

root, pickup, out = sys.argv[1:4]; N = 1024
smooth = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))


def picture(path, size=N):
    im = Image.open(path); has = im.mode == 'RGBA'; im = im.convert('RGBA')
    # Resize colour and mask apart, or see-through areas would lose their colour.
    a = np.asarray(im, float) / 255
    if im.size != (size, size): a = np.stack([np.asarray(Image.fromarray((a[..., k] * 255).astype('u1')).resize((size, size), Image.LANCZOS), float) / 255 for k in range(4)], -1)
    return a, has


def box(a, x0, y0, x1, y1, of=500):
    k = a.shape[0] / of; return a[round(y0 * k):round(y1 * k), round(x0 * k):round(x1 * k)]


light = lambda a: a[..., :3].max(-1); colourful = lambda a: (a[..., :3].max(-1) - a[..., :3].min(-1)) / np.maximum(a[..., :3].max(-1), .02)


def finish(a, paint, glass):
    """Combines the paint and glass masks into alpha, and keeps two small corners for plain glass and plain black."""
    a[..., 3] = np.where(glass > .5, 0, .5 + .5 * paint); a[glass > .5, :3] = .012
    a[:12, :12] = [.012, .012, .014, 0]; a[:12, 14:28] = [.02, .02, .022, .5]; return a


def masked(path, keep, glazed):
    """Pictures that came with a paint mask."""
    a, _ = picture(path); paint = a[..., 3].copy(); plain = paint < .5; keepers = np.zeros(plain.shape, bool); g = np.zeros(plain.shape)
    for r in keep: box(keepers, *r)[...] = True
    grey = plain & (colourful(a) < .3) & ~keepers
    for r in glazed: b = box(g, *r); b[box(grey, *r)] = 1
    lum = light(a); a[plain & ~keepers & (colourful(a) < .3) & (lum > .3), :3] *= .22
    return finish(a, paint, g)


def bright(a, low, high, keep, shut):
    """Pictures without a mask: paint is whatever is white or light grey, except in the boxes to keep."""
    paint = smooth(low, high, light(a)) * smooth(.32, .16, colourful(a)); g = (smooth(.16, .08, light(a)) > .5).astype(float); gg = np.zeros_like(g)
    for r in keep: box(paint, *r)[...] = 0
    for r in shut: box(gg, *r)[...] = box(g, *r)
    return finish(a, paint, gg)


g = root + '/%s/materials/textures/%s'
layers = {}
layers['sedan'] = masked(g % ('prius_hybrid', 'Hybrid.png'), [(130, 390, 200, 480), (55, 0, 122, 50), (315, 460, 350, 500)], [(95, 40, 150, 360), (120, 0, 320, 110), (138, 250, 218, 380), (326, 400, 436, 440)])
layers['hatch'] = masked(g % ('hatchback', 'hatchback.png'), [(128, 412, 185, 500), (440, 330, 500, 435)], [(110, 55, 180, 368), (160, 260, 256, 400), (374, 185, 420, 312), (365, 335, 465, 412)])
layers['suv'] = masked(g % ('suv', 'suv.png'), [(318, 312, 436, 346), (420, 232, 470, 276), (400, 20, 420, 110), (470, 80, 500, 120)], [])
b = layers['suv']; dark = (light(b) < .22) & (b[..., 3] < .8)
for r in [(5, 440, 95, 490), (120, 445, 195, 490), (215, 440, 315, 490), (205, 0, 262, 60), (212, 120, 275, 175), (318, 40, 415, 100), (270, 120, 336, 225)]: v = box(b, *r); m = box(dark, *r); v[m] = [.012, .012, .014, 0]
a, _ = picture(g % ('pickup', 'pickup_diffuse.jpg'))
layers['pickup'] = bright(a, .3, .55, [(60, 240, 97, 325), (450, 352, 500, 405), (480, 55, 500, 100), (50, 410, 70, 460), (25, 205, 75, 250), (0, 145, 500, 240), (300, 320, 440, 405)], [(130, 5, 300, 82), (185, 250, 300, 345), (165, 5, 240, 60)])

a, _ = picture(g % ('ambulance', 'ambulance.png')); k = N / 520  # measured on a 520-pixel copy
R = lambda *r: tuple(round(v * k) for v in r)
def across(x0, y0, x1, y1, x): x0, y0, x1, y1 = R(x0, y0, x1, y1); a[y0:y1, x0:x1] = a[y0:y1, round(x * k)][:, None]
def down(x0, y0, x1, y1, y): x0, y0, x1, y1 = R(x0, y0, x1, y1); a[y0:y1, x0:x1] = a[round(y * k), x0:x1][None]
down(0, 300, 334, 402, 296); across(364, 34, 414, 141, 361); down(296, 48, 364, 78, 82); down(412, 48, 450, 78, 82); across(390, 141, 443, 185, 386)
red = (a[..., 0] - a[..., 1:3].max(-1)) > .12; blue = (a[..., 2] - a[..., 0]) > .12
grille = np.zeros(red.shape, bool); box(grille, 15, 45, 75, 142, 520)[...] = True
door = np.zeros(red.shape, bool); box(door, 338, 440, 520, 472, 520)[...] = True
fix = (red | blue) & ~grille; a[fix, :3] = np.minimum(1, light(a)[fix][:, None] * 1.25)
van = [(0, 245, 334, 420), (293, 30, 472, 142), (337, 140, 480, 190)]
for r in van: box(a, *r, 520)[..., :3] = np.minimum(.95, box(a, *r, 520)[..., :3] * 1.6)
rear = box(a, 293, 30, 472, 142, 520); keep = colourful(rear) < .3; rear[keep, :3] = np.where(light(rear)[keep][:, None] > .16, np.maximum(rear[keep, :3], .62), rear[keep, :3])
layers['van'] = bright(a, .34, .5, [(0, 30, 76, 142, 520), (0, 0, 300, 24, 520), (340, 270, 520, 345, 520)], [])
v = layers['van']; d = Image.new('L', (N, N)); q = ImageDraw.Draw(d)  # its windscreen is painted light, so draw glass over it
q.polygon([R(139, 68), R(229, 68), R(223, 139), R(140, 139)], fill=255); q.polygon([R(346, 391), R(402, 389), R(430, 420), R(430, 436), R(347, 436)], fill=255); v[np.asarray(d) > 127] = [.012, .012, .014, 0]

a, _ = picture(g % ('fire_truck', 'fire_truck.png')); red = (a[..., 0] - a[..., 1:3].max(-1) > .1) & (a[..., 1] < .62 * a[..., 0]) & (a[..., 1] < a[..., 2] + .12); a[red, :3] = np.minimum(1, light(a)[red][:, None] * 1.12)
blue = a[..., 2] - a[..., 0] > .1; a[blue, :3] = .85
layers['cab'] = bright(a, .35, .6, [(270, 452, 302, 498), (302, 452, 332, 482), (464, 330, 500, 395), (340, 335, 465, 405), (185, 235, 345, 400)], [(350, 235, 480, 280), (270, 395, 342, 442)])

c = layers['cab']
for q in [(348, 222, 500, 316), (270, 440, 342, 452), (332, 452, 342, 498), (302, 482, 342, 498)]:  # panel lines stay painted, only darker
    v = box(c, *q); V = np.asarray(Image.fromarray((light(v) * 255).astype('u1')).filter(ImageFilter.MedianFilter(5)), float) / 255; m = (v[..., 3] > .3) & (light(v) > .1); v[m, 3] = 1; v[m, :3] = np.clip(V[m], .62, .88)[:, None]

a = np.zeros((N, N, 4)); a[...] = [.86, .86, .85, 1]; im = Image.fromarray((a * 255).astype('u1'), 'RGBA'); q = ImageDraw.Draw(im)  # the trailer: side on top, doors and frame below
rng = np.random.default_rng(4)
for x in range(0, N, 32): q.line([(x, 0), (x, 400)], fill=(188, 189, 189, 255), width=2); q.line([(x + 2, 0), (x + 2, 400)], fill=(236, 236, 235, 255), width=1); [q.point((x + 6, y), fill=(150, 150, 150, 255)) for y in range(10, 396, 12)]
q.rectangle([0, 0, N, 12], fill=(150, 152, 154, 128)); q.rectangle([0, 384, N, 408], fill=(132, 134, 136, 128))
for x in range(0, N, 86): q.rectangle([x, 392, x + 28, 399], fill=(176, 20, 16, 128)); q.rectangle([x + 28, 392, x + 46, 399], fill=(228, 228, 226, 128))
q.rectangle([0, 416, 430, 900], fill=(214, 215, 214, 255)); q.rectangle([0, 416, 430, 900], outline=(120, 122, 124, 128), width=12); q.rectangle([212, 416, 218, 900], fill=(30, 30, 30, 128))
for x in (96, 176, 254, 334): q.rectangle([x, 430, x + 7, 888], fill=(158, 160, 162, 128)); q.rectangle([x - 4, 700, x + 11, 716], fill=(70, 72, 74, 128)); q.line([(x + 3, 708), (x + (34 if x < 212 else -34), 708)], fill=(120, 122, 124, 128), width=5)
for y in (470, 600, 760, 860): q.rectangle([12, y, 26, y + 18], fill=(90, 92, 94, 128)); q.rectangle([404, y, 418, y + 18], fill=(90, 92, 94, 128))
q.rectangle([450, 416, 1000, 480], fill=(28, 28, 30, 128)); [q.rectangle([x, 428, x + 52, 466], fill=(190, 14, 10, 128)) for x in (462, 522, 876, 936)]; q.rectangle([590, 430, 860, 464], fill=(196, 160, 20, 128)); [q.polygon([(x, 464), (x + 20, 464), (x + 40, 430), (x + 20, 430)], fill=(170, 16, 12, 128)) for x in range(590, 830, 40)]
q.rectangle([450, 500, 1000, 900], fill=(34, 34, 36, 128)); q.rectangle([0, 920, N, N], fill=(205, 206, 205, 255))
a = np.asarray(im, float) / 255; a = a.copy(); a[..., :3] *= 1 - .1 * rng.random((N // 8, N // 8)).repeat(8, 0).repeat(8, 1)[..., None] * (np.linspace(.2, 1, N)[:, None, None]); layers['trailer'] = finish(a, np.clip(a[..., 3] * 2 - 1, 0, 1), np.zeros((N, N)))

a = np.zeros((N, N, 4)); a[..., 3] = .5
for i, p in enumerate([g % ('suv', 'wheels_01.png'), g % ('prius_hybrid', 'Wheels3.png'), g % ('pickup', 'wheels2.jpg'), g % ('hatchback', 'wheels3.png')]): a[i // 2 * 512:i // 2 * 512 + 512, i % 2 * 512:i % 2 * 512 + 512, :3] = picture(p, 512)[0][..., :3]
layers['wheels'] = a; order = list(layers)


def load(path):
    v, t, faces, m = [], [], [], ''
    for l in open(path):
        p = l.split()
        if not p: continue
        if p[0] == 'v': v.append([float(x) for x in p[1:4]])
        elif p[0] == 'vt': t.append([float(x) for x in p[1:3]])
        elif p[0] == 'usemtl': m = p[1]
        elif p[0] == 'f':
            c = [[int(x) if x else 0 for x in q.split('/')][:2] for q in p[1:]]; c = [(a - 1 if a > 0 else len(v) + a, b - 1 if b > 0 else len(t) + b) for a, b in c]
            faces += [(m, (c[0], c[i], c[i + 1])) for i in range(1, len(c) - 1)]
    return np.array(v), np.array(t), faces


def pieces(path):
    """Loose pieces of a model: (material, corner positions [n, 3, 3], picture coordinates [n, 3, 2])."""
    v, t, faces = load(path); key = {}; ids = [key.setdefault(tuple(np.round(p, 2)), len(key)) for p in v]; up = list(range(len(key)))
    def find(a):
        while up[a] != a: up[a] = up[up[a]]; a = up[a]
        return a
    for _, f in faces:
        for a, _ in f[1:]: up[find(ids[a])] = find(ids[f[0][0]])
    groups = defaultdict(list)
    for m, f in faces: groups[m, find(ids[f[0][0]])].append(f)
    return [(m, v[[[a for a, _ in f] for f in fs]], t[[[b for _, b in f] for f in fs]]) for (m, _), fs in groups.items()]


def normals(P, crease=38):
    n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); size = np.linalg.norm(n, axis=1, keepdims=True); unit = n / np.maximum(size, 1e-12); near = defaultdict(list); K = np.round(P, 3)
    for i in range(len(P)):
        for c in range(3): near[tuple(K[i, c])].append(i)
    out = np.zeros_like(P); lim = np.cos(np.radians(crease))
    for i in range(len(P)):
        for c in range(3): j = near[tuple(K[i, c])]; w = n[j] * (unit[j] @ unit[i] > lim)[:, None]; s = w.sum(0); out[i, c] = s / max(np.linalg.norm(s), 1e-12)
    return out


def build(name, parts):
    P = np.concatenate([p for p, *_ in parts]); U = np.concatenate([u for _, u, *_ in parts]); L = np.concatenate([np.full(len(p), order.index(l)) for p, _, l, _ in parts]); H = np.concatenate([np.tile(h, (len(p), 1)) for p, _, _, h in parts])
    area = np.linalg.norm(np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]), axis=1); ok = area > 1e-7; P, U, L, H = P[ok], U[ok], L[ok], H[ok]
    body = H[:, 2] == 0; mid = (P[body][..., 2].min() + P[body][..., 2].max()) / 2; P[..., 2] -= mid; H[~body, 1] -= mid
    M = np.concatenate([normals(P[L == l]) for l in np.unique(L)]); idx = np.concatenate([np.where(L == l)[0] for l in np.unique(L)]); NN = np.empty_like(P); NN[idx] = M
    lo, hi = P.reshape(-1, 3).min(0), P.reshape(-1, 3).max(0); n = len(P) * 3
    rows = np.concatenate([np.round((P.reshape(n, 3) - lo) / (hi - lo) * 65535), np.round(NN.reshape(n, 3) * 126), np.round(U.reshape(n, 2) * 4096), np.repeat(L, 3)[:, None], np.round(np.repeat(H, 3, 0) * 1000)], 1).astype(np.int64)
    rows, inv = np.unique(rows, axis=0, return_inverse=True); inv = inv.reshape(-1)
    info = dict(name=name, lo=lo.tolist(), size=(hi - lo).tolist(), verts=len(rows), tris=len(P), length=float(np.ptp(P[..., 2])), width=WIDTH[name], height=float(hi[1]))
    info['pos'] = put(np.c_[rows[:, :3], rows[:, 8]].astype('<u2')); info['nor'] = put(np.c_[rows[:, 3:6], 0 * rows[:, :1]].astype('i1')); info['uv'] = put(rows[:, 6:8].astype('<i2')); info['hub'] = put((rows[:, 9:12] / 1000).astype('<f4')); info['idx'] = put(inv.astype('<u2'))
    print('@', name, {k: round(v, 2) for k, v in info.items() if k in ('length', 'width', 'height')}, 'verts', len(rows), 'tris', len(P), 'uv', U.min().round(2), U.max().round(2), 'wheels', sorted({tuple(np.round(h, 2).tolist()) for h in H if h[2]})); return info


data, at = [], 0
def put(a):
    global at
    b = a.tobytes(); b += b'\0' * (-len(b) % 4); data.append(b); at += len(b); return at - len(b)


def turn(P, S, front):  # to nose at -Z; `front` is the sign of the nose along the model's y
    return np.stack([P[..., 0] * front, P[..., 2], -P[..., 1] * front], -1) * S
def onto(U, layer): U = U.copy(); U[..., 1] = 1 - U[..., 1]; return U
def wheel(P, U, tile):
    """Moves picture coordinates into this wheel's quarter of the shared wheel picture, and finds its axle."""
    lo, hi = P.reshape(-1, 3).min(0), P.reshape(-1, 3).max(0); c = (lo + hi) / 2; U = np.clip(U, .004, .996) * .5 + np.array([tile % 2, tile // 2]) * .5; return P, U, 'wheels', (c[1], c[2], 2 / (hi[1] - lo[1]))
NONE = (0, 0, 0)
WIDTH = dict(sedan=1.8, hatch=1.75, suv=2.05, pickup=2.1, van=2.3, semi=2.6, trailer=2.55)  # without mirrors

def slab(x0, y0, z0, x1, y1, z1, uv, layer, skip=''):
    """A box. uv gives each face (l r b t f k) its picture area as x0, y0, x1, y1 in pixels."""
    c = lambda x, y, z: np.array([[x0, x1][x], [y0, y1][y], [z0, z1][z]]); P, U = [], []
    for f, q in dict(l=[(0, 0, 0), (0, 0, 1), (0, 1, 1), (0, 1, 0)], r=[(1, 0, 1), (1, 0, 0), (1, 1, 0), (1, 1, 1)], b=[(0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 0, 1)], t=[(0, 1, 1), (1, 1, 1), (1, 1, 0), (0, 1, 0)], f=[(1, 0, 0), (0, 0, 0), (0, 1, 0), (1, 1, 0)], k=[(0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)]).items():
        if f in skip: continue
        a, b, d, e = uv[f if f in uv else '*']; w = [(a, e), (d, e), (d, b), (a, b)]; v = [c(*i) for i in q]
        for t in ((0, 1, 2), (0, 2, 3)): P.append([v[i] for i in t]); U.append([np.array(w[i]) / N for i in t])
    return np.array(P), np.array(U), layer, NONE
models = []
for name, path, S, front, tile in [('sedan', root + '/prius_hybrid/meshes/Hybrid.obj', .01, -1, 1), ('hatch', root + '/hatchback/meshes/hatchback.obj', .0258, -1, 3), ('suv', root + '/suv/meshes/suv.obj', .058, 1, 0), ('pickup', pickup, .0254, 1, 2), ('van', root + '/ambulance/meshes/ambulance.obj', .0232, -1, 0)]:
    parts = []
    for m, P, U in pieces(path):
        if m == 'Hybrid_Interior': continue
        P = turn(P, S, front); U = onto(U, name)
        if 'heel' in m: parts.append(wheel(P, U, tile))
        elif m == 'Windows': parts.append((P, np.full_like(U, 6 / N), name, NONE))
        else: parts.append((P, U, name, NONE))
    mid = np.concatenate([p for p, *_ in parts if 1]).reshape(-1, 3); shift = (mid[:, 0].min() + mid[:, 0].max()) / 2; [np.subtract(p[..., 0], shift, out=p[..., 0]) for p, *_ in parts]
    if name == 'van':  # it had none
        back = max(p[..., 2].max() for p, *_ in parts); parts += [slab(q * .93 - .07, .82, back - .3, q * .93 + .07, 1.12, back + .015, {'*': (464, 430, 512, 464)}, 'trailer') for q in (-1, 1)]
    models.append(build(name, parts))

# The semi.
BLACK = {'*': (16, 2, 26, 10)}; cab, rear, front = [], [], []
for m, P, U in pieces(root + '/fire_truck/meshes/fire_truck.obj'):
    y, z = P[..., 1], P[..., 2]
    if 'heel' in m: (front if y.min() > 30 else rear if y.min() > -25 else []).append((P, U))
    elif m == 'Firetruck_Body' and y.min() > 21 and z.max() < 27.5 and len(P) > 30: cab.append((turn(P, .1, 1), onto(np.stack([U[..., 0], U[..., 1]], -1), 'cab') % 1.0001, 'cab', NONE))
for P, U in front: cab.append(wheel(turn(P, .1, 1), onto(U, ''), 0))
for P, U in rear:
    for y in (3.5, -9.8):
        Q = P.copy(); Q[..., 1] += y - (P[..., 1].min() + P[..., 1].max()) / 2; cab.append(wheel(turn(Q, .1, 1), onto(U, ''), 0))
cab.append(slab(-.45, .62, -2.2, .45, .95, 1.75, BLACK, 'cab')); cab.append(slab(-.5, .95, -.1, .5, 1.12, .9, BLACK, 'cab')); [cab.append(slab(s * .95 - .4, .4, -1.95, s * .95 + .4, .95, -1.0, BLACK, 'cab')) for s in (-1, 1)]
[cab.append(slab(s * 1.23 - .19, 1.04, .1 - .55 - .0, s * 1.23 + .19, 1.07, 1.55, BLACK, 'cab')) for s in (-1, 1)]
W = (20, 930, 1000, 1010); y0, y1, z0, z1 = 2.66, 3.75, -4.6, -2.15  # a sloped wind deflector on the roof
F = [[(1.2, y0, z0), (-1.2, y0, z0), (-1.2, y1, z1 - .5), (1.2, y1, z1 - .5)], [(1.2, y1, z1 - .5), (-1.2, y1, z1 - .5), (-1.2, y1, z1), (1.2, y1, z1)], [(-1.2, y0, z0), (-1.2, y0, z1), (-1.2, y1, z1), (-1.2, y1, z1 - .5)], [(1.2, y0, z1), (1.2, y0, z0), (1.2, y1, z1 - .5), (1.2, y1, z1)], [(-1.2, y0, z1), (1.2, y0, z1), (1.2, y1, z1), (-1.2, y1, z1)]]
P = np.array([[f[i] for i in t] for f in F for t in ((0, 1, 2), (0, 2, 3))], float); cab.append((P, np.tile(np.array([[30, 940], [990, 940], [990, 1000]]) / N, (len(P), 1, 1)), 'trailer', NONE))
models.append(build('semi', cab))
side, dark, doors, roof = (0, 0, 1024, 408), (460, 520, 990, 890), (0, 416, 430, 900), (20, 930, 1000, 1010); L = 13.2
box_ = [slab(-1.27, 1.12, 0, 1.27, 3.95, L, dict(l=side, r=side, f=roof, t=roof, b=dark, k=doors), 'trailer'), slab(-.5, .8, .6, .5, 1.12, L - .1, {'*': dark}, 'trailer'), slab(-1.24, .5, L - .12, 1.24, .78, L - .02, dict([('k', (450, 416, 1000, 480)), ('*', dark)]), 'trailer')]
box_ += [slab(s * .8 - .06, .1, 2.6, s * .8 + .06, 1.12, 2.75, {'*': dark}, 'trailer') for s in (-1, 1)] + [slab(s * 1.23 - .02, .5, 3.5, s * 1.23 + .02, 1.12, 9.2, {'*': roof}, 'trailer') for s in (-1, 1)]
for P, U in rear:
    for z in (10.1, 11.3): Q = turn(P, .1, 1); Q[..., 2] += z - (Q[..., 2].min() + Q[..., 2].max()) / 2; box_.append(wheel(Q, onto(U, ''), 0))
models.append(build('trailer', box_))

images = []
for name in order:
    a = (np.clip(layers[name], 0, 1) * 255).round().astype('u1'); f = io.BytesIO(); Image.fromarray(a, 'RGBA').save(f, 'WEBP', quality=80, alpha_quality=70, exact=True, method=6); b = f.getvalue(); images.append([at, len(b)]); put(np.frombuffer(b, 'u1'))
    if len(sys.argv) > 4: Image.fromarray(np.where(a[..., 3:] > 160, a[..., :3] // 2 + np.array([110, 0, 0], 'u1'), np.where(a[..., 3:] < 90, np.array([0, 90, 200], 'u1'), a[..., :3]))).save(f'{sys.argv[4]}/mask_{name}.png')
head = json.dumps(dict(models=models, images=images, size=N), separators=(',', ':')).encode(); head += b' ' * (-(len(head) + 4) % 4)
open(out, 'wb').write(gzip.compress(struct.pack('<I', len(head)) + head + b''.join(data), 9, mtime=0)); print('@ pictures', dict(zip(order, [n // 1024 for _, n in images])), 'KB, total', len(open(out, 'rb').read()) // 1024, 'KB')
