"""Builds src/scenery/traffic.bin: the vehicles that share the highway with the players. Run in Blender's Python:

    python -I tools/build_fleet.py passenger_pack.glb service_pack.glb old_traffic.bin src/scenery/traffic.bin [pictures for checking]

The cars are Comrade1280's two "Generic ... pack"s (CC BY 4.0, see CREDITS.md). The semi and its trailer are carried over from
old_traffic.bin, which tools/build_traffic.py makes. Every vehicle comes at three levels of detail: name, name~1 and name~2.

Nose to -Z, on the ground at y = 0, middle of its length at z = 0. Pictures are one texture array; the picture's alpha says what a
surface is: 1 paint, .5 plain, 0 glass. `hub` holds a wheel's axle height, z and 1 / radius. The first two
pictures are lamp glass, and `letters` is signwriting."""
import bpy, bmesh, colorsys, gzip, io, json, struct, sys
from collections import defaultdict
import numpy as np
from PIL import Image

A, B, OLD, OUT = sys.argv[1:5]; CHECK = sys.argv[5] if len(sys.argv) > 5 else None; N = 2048
smooth = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
CARS = [('sedan', 'Sedan Body'), ('hatch', 'Hatchback Body'), ('compact', 'Compact Body'), ('coupe', 'Coupe Body'), ('wagon', 'Wagon Body'), ('minivan', 'minivan body'), ('sport', 'Sport body'), ('suv', 'SUV Body'), ('offroad', 'Offroad Body'), ('pickup', 'Pickup Body')]
WORK = [('taxi', 'taxi'), ('van', 'postvan'), ('service', 'rdservtruck'), ('ambulance', 'Object_4'), ('tow', 'towtruck'), ('garbage', 'garbage_truck'), ('bus', 'citybus'), ('school', 'Object_38')]


class Glb:
    def __init__(self, f):
        b = open(f, 'rb').read(); n = struct.unpack('<I', b[12:16])[0]; self.j = json.loads(b[20:20 + n]); self.b = b[28 + n:]; self.up = {c: i for i, x in enumerate(self.j['nodes']) for c in x.get('children', [])}
    def view(self, i): v = self.j['bufferViews'][i]; o = v.get('byteOffset', 0); return self.b[o:o + v['byteLength']], v.get('byteStride')
    def read(self, i):
        a = self.j['accessors'][i]; t = {5126: '<f4', 5125: '<u4', 5123: '<u2'}[a['componentType']]; w = dict(SCALAR=1, VEC2=2, VEC3=3, VEC4=4)[a['type']]; b, step = self.view(a['bufferView']); size = np.dtype(t).itemsize * w; step = step or size; o = a.get('byteOffset', 0)
        return np.ndarray((a['count'], w), t, b, o, (step, np.dtype(t).itemsize)).copy()
    def matrix(self, i):
        x = self.j['nodes'][i]
        if 'matrix' in x: m = np.array(x['matrix'], float).reshape(4, 4).T
        else:
            a, b, c, d = x.get('rotation', [0, 0, 0, 1]); m = np.eye(4); m[:3, :3] = np.array([[1 - 2 * (b * b + c * c), 2 * (a * b - c * d), 2 * (a * c + b * d)], [2 * (a * b + c * d), 1 - 2 * (a * a + c * c), 2 * (b * c - a * d)], [2 * (a * c - b * d), 2 * (b * c + a * d), 1 - 2 * (a * a + b * b)]]) * np.array(x.get('scale', [1, 1, 1])); m[:3, 3] = x.get('translation', [0, 0, 0])
        return self.matrix(self.up[i]) @ m if i in self.up else m
    def meshes(self, i):
        """Every surface under a node: (material number, corners [n, 3, 3], normals, picture coordinates), in the world."""
        x = self.j['nodes'][i]; out = []
        if 'mesh' in x:
            m = self.matrix(i); k = np.linalg.inv(m[:3, :3]).T
            for p in self.j['meshes'][x['mesh']]['primitives']:
                f = self.read(p['indices']).reshape(-1, 3).astype(int); at = p['attributes']; V = self.read(at['POSITION']) @ m[:3, :3].T + m[:3, 3]; M = self.read(at['NORMAL']) @ k.T; out.append((p['material'], V[f], M[f], self.read(at['TEXCOORD_0'])[f].astype(float)))
        for c in x.get('children', []): out += self.meshes(c)
        return out
    def image(self, mat):
        t = self.j['materials'][mat]['pbrMetallicRoughness'].get('baseColorTexture'); return None if t is None else self.j['textures'][t['index']]['source']
    def picture(self, i, size): return np.asarray(Image.open(io.BytesIO(self.view(self.j['images'][i]['bufferView'])[0])).convert('RGB').resize((size, size), Image.LANCZOS), float) / 255
    def name(self, mat): return self.j['materials'][mat]['name'].lower()


def plain(rgb, paint):
    a = np.dstack([rgb, .5 + .5 * paint]); a[:14 * N // 1024, :14 * N // 1024] = [.012, .012, .014, 0]; return a  # a corner of plain glass

def repaint(rgb, name):
    """Turns a car's own colour into white paint that keeps its shading, so the game can give it any colour."""
    top, low = rgb.max(-1), rgb.min(-1); sat = (top - low) / np.maximum(top, .02)
    if name == 'suv':  # a black one: its paint is one narrow band of dark grey
        v = top[(top > .05) & (top < .3)]; h, e = np.histogram(v, 60); base = e[h.argmax()] + .002; paint = smooth(.16, .32, top / base) * (top < base * 1.6) * (sat < .25); peak = base * 1.12
    else:
        hue = np.vectorize(lambda r, g, b: colorsys.rgb_to_hsv(r, g, b)[0])(*[rgb[::4, ::4, k] for k in range(3)]); hue = np.asarray(Image.fromarray(hue.astype('f4')).resize(top.shape[::-1], Image.NEAREST)); strong = (sat > (.2 if name == 'wagon' else .45)) & (top > .1)
        h, e = np.histogram(hue[strong], 72, (0, 1)); own = (e[h.argmax()] + e[h.argmax() + 1]) / 2; far = np.abs((hue - own + .5) % 1 - .5); paint = (smooth(.14, .24, sat) if name == 'wagon' else smooth(.3, .5, sat)) * smooth(.045, .1, top) * (far < .13)
        if name == 'van': paint = np.maximum(paint, smooth(.4, .6, sat) * smooth(.1, .2, top))  # its yellow stripe goes too
        peak = np.percentile(top[paint > .5], 85)
    w = np.clip(top / peak, 0, 1.12) ** .62 * .93; out = rgb * (1 - paint[..., None]) + w[..., None] * paint[..., None]; return plain(np.clip(out, 0, 1), paint)


layers, order, models, spots = {}, [], [], {}
def layer(name, a): layers[name] = a; order.append(name)

def turn(P, flip): return np.stack([P[..., 0] * flip, P[..., 2], -P[..., 1] * flip], -1)  # long axis y, up z -> nose at -Z
def loose(P):
    """Which connected piece every triangle belongs to."""
    k = np.round(P.reshape(-1, 3), 4); _, ids = np.unique(k, axis=0, return_inverse=True); ids = ids.reshape(-1, 3); up = np.arange(ids.max() + 1)
    while True:
        m = up[ids].min(1); new = up.copy(); [np.minimum.at(new, ids[:, c], m) for c in range(3)]; new = new[new]
        if (new == up).all(): return up[ids[:, 0]]
        up = new

def simpler(P, U, share):
    """Fewer triangles, same shape and picture."""
    if share >= 1 or len(P) < 12: return P, U
    g = bpy.data.meshes.new('m'); n = len(P); g.vertices.add(n * 3); g.vertices.foreach_set('co', P.astype('f4').ravel()); g.loops.add(n * 3); g.loops.foreach_set('vertex_index', np.arange(n * 3, dtype='i4')); g.polygons.add(n); g.polygons.foreach_set('loop_start', np.arange(0, n * 3, 3, dtype='i4')); g.uv_layers.new(name='u').data.foreach_set('uv', U.astype('f4').ravel()); g.update()
    m = bmesh.new(); m.from_mesh(g); bmesh.ops.remove_doubles(m, verts=m.verts, dist=.0008); m.to_mesh(g); m.free(); o = bpy.data.objects.new('o', g); bpy.context.scene.collection.objects.link(o); d = o.modifiers.new('d', 'DECIMATE'); d.ratio = share; d.use_collapse_triangulate = True
    e = o.evaluated_get(bpy.context.evaluated_depsgraph_get()).data; e.calc_loop_triangles(); t = e.loop_triangles; V = np.array([v.co for v in e.vertices]); uv = np.array([q.uv for q in e.uv_layers[0].data]); vi = np.array([x.vertices for x in t]); li = np.array([x.loops for x in t]); bpy.data.objects.remove(o)
    return (V[vi], uv[li]) if len(t) else (P[:0], U[:0])

def disc(P, U, hub, sides=10):
    """A plain round wheel for far away, with the picture of the real one on its outer face."""
    y, z, k = hub; R = 1 / k; x0, x1 = P[..., 0].min(), P[..., 0].max(); out = 1 if x0 + x1 > 0 else -1; face, back = (x1, x0) if out > 0 else (x0, x1); V, W = P.reshape(-1, 3), U.reshape(-1, 2)
    def at(r, a, x=face): q = np.array([x, y + r * np.sin(a), z + r * np.cos(a)]); d = V - np.array([face, q[1], q[2]]); d[:, 0] *= .5; return q, W[(d ** 2).sum(1).argmin()]
    F = []
    for i in range(sides):
        a, b = 2 * np.pi * i / sides, 2 * np.pi * (i + 1) / sides; F += [(at(0, a), at(R * .62, a), at(R * .62, b)), (at(R * .62, a), at(R, a), at(R, b)), (at(R * .62, a), at(R, b), at(R * .62, b)), (at(R, a), at(R, a, back), at(R, b, back)), (at(R, a), at(R, b, back), at(R, b))]
    Q = np.array([[c[0] for c in f] for f in F]); T = np.array([[c[1] for c in f] for f in F]); return (Q, T) if out < 0 else (Q[:, ::-1], T[:, ::-1])

def normals(P, crease):
    n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); unit = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12); near = defaultdict(list); K = np.round(P, 3); out = np.zeros_like(P); lim = np.cos(np.radians(crease))
    for i in range(len(P)):
        for c in range(3): near[tuple(K[i, c])].append(i)
    for i in range(len(P)):
        for c in range(3): j = near[tuple(K[i, c])]; s = (n[j] * (unit[j] @ unit[i] > lim)[:, None]).sum(0); out[i, c] = s / max(np.linalg.norm(s), 1e-12)
    return out

data, at = [], 0
def put(a):
    global at
    b = a.tobytes(); b += b'\0' * (-len(b) % 4); data.append(b); at += len(b); return at - len(b)

def store(name, parts, width, mid):
    """parts: (corners, normals or None, picture coordinates, layer, hub)."""
    parts = [p for p in parts if len(p[0])]; P = np.concatenate([p[0] for p in parts]); M = np.concatenate([normals(p[0], 50) if p[1] is None else p[1] for p in parts]); U = np.concatenate([p[2] for p in parts]); L = np.concatenate([np.full(len(p[0]), order.index(p[3])) for p in parts]); H = np.concatenate([np.tile(p[4], (len(p[0]), 1)) for p in parts]).astype(float)
    ok = np.linalg.norm(np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]), axis=1) > 1e-8; P, M, U, L, H = P[ok].copy(), M[ok], U[ok], L[ok], H[ok]; P[..., 2] -= mid; H[H[:, 2] > 0, 1] -= mid; M = M / np.maximum(np.linalg.norm(M, axis=-1, keepdims=True), 1e-9)
    lo, hi = P.reshape(-1, 3).min(0), P.reshape(-1, 3).max(0); n = len(P) * 3; U = np.clip(U, -7.9, 7.9)
    rows = np.concatenate([np.round((P.reshape(n, 3) - lo) / (hi - lo) * 65535), np.round(M.reshape(n, 3) * 126), np.round(U.reshape(n, 2) * 4096), np.repeat(L, 3)[:, None], np.round(np.repeat(H, 3, 0) * 1000)], 1).astype(np.int64); rows, inv = np.unique(rows, axis=0, return_inverse=True); inv = inv.reshape(-1); assert len(rows) < 65536
    info = dict(name=name, lo=lo.tolist(), size=(hi - lo).tolist(), verts=len(rows), tris=len(P), length=float(hi[2] - lo[2]), width=width, height=float(hi[1])); info['pos'] = put(np.c_[rows[:, :3], rows[:, 8]].astype('<u2')); info['nor'] = put(np.c_[rows[:, 3:6], 0 * rows[:, :1]].astype('i1')); info['uv'] = put(rows[:, 6:8].astype('<i2')); info['hub'] = put((rows[:, 9:12] / 1000).astype('<f4')); info['idx'] = put(inv.astype('<u2')); models.append(info); return info

def lamps(parts, pic, half):
    """Where the headlights and tail lights are: the middle of the white and the red glass on one side."""
    out = {}; rows = []
    for P, _, U, *_ in parts:
        c = U.mean(1) % 1; q = pic[(c[:, 1] * (N - 1)).astype(int), (c[:, 0] * (N - 1)).astype(int), :3]; rows.append(np.c_[P.mean(1), q, np.linalg.norm(np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]), axis=1)])
    r = np.concatenate(rows); r = r[r[:, 0] > .2]; sat = (r[:, 3:6].max(1) - r[:, 3:6].min(1)) / np.maximum(r[:, 3:6].max(1), .05); red = (sat > .5) & (r[:, 4] < .4 * r[:, 3])
    for key, pick in (('front', (r[:, 2] < -half * .55) & (sat < .45) & (r[:, 1] < 1.3)), ('rear', (r[:, 2] > half * .55) & red & (r[:, 1] < 1.35))):
        q = r[pick]
        if len(q): w = q[:, 6] + 1e-6; p = (q[:, :3] * w[:, None]).sum(0) / w.sum(); q = q[np.abs(q[:, 1] - p[1]) < .5]; p[2] = q[:, 2].min() - .03 if key == 'front' else q[:, 2].max() + .03; out[key] = [round(float(v), 3) for v in p]
    return out


pa, pb = Glb(A), Glb(B); tiles = []
layer('lampsA', plain(pa.picture(6, N), np.zeros((N, N)))); layer('lampsB', plain(pb.picture(4, N), np.zeros((N, N)))); wheelart = []
def tile(i):
    if i not in wheelart: wheelart.append(i)
    return wheelart.index(i)
jobs, words, LETTERS = [], {}, ['taxi', 'ambulance', 'school', 'service']
for pack, own, lampname in ((pa, CARS, 'lampsA'), (pb, WORK, 'lampsB')):
    bodies = {}
    for i, x in enumerate(pack.j['nodes']):
        for name, node in own:
            if x['name'] == node and any('mesh' in pack.j['nodes'][c] for c in x.get('children', [])): bodies[name] = i
    assert len(bodies) == len(own), set(n for n, _ in own) - set(bodies)
    wheels = [i for i, x in enumerate(pack.j['nodes']) if x['name'].startswith('Wheel_') and any('mesh' in pack.j['nodes'][c] for c in x.get('children', []))]
    for name, i in bodies.items():
        R = pack.matrix(i); axes = R[:3, :3] / np.linalg.norm(R[:3, :3], axis=0); k = .001 / np.linalg.norm(R[:3, 0]); local = lambda P, o=R[:3, 3], a=axes, k=k: (P - o) @ a * k; surf = [(m, local(P), M @ axes, U) for m, P, M, U in pack.meshes(i)]
        big = np.concatenate([s[1].reshape(-1, 3) for s in surf]); lo, hi = big.min(0), big.max(0)
        about = lambda t: np.array([[np.cos(t), -np.sin(t), 0], [np.sin(t), np.cos(t), 0], [0, 0, 1.]])
        if hi[0] - lo[0] > hi[1] - lo[1]:  # the coupe lies askew in its own file: turn it to where its left mirrors its right (where it is narrowest is 4.5 degrees off, and its wheels wobbled)
            def uneven(t): q = (big @ about(t))[:, :2]; q = q - (q.min(0) + q.max(0)) / 2; a = np.linspace(0, np.pi, 90, endpoint=False); f = np.stack([np.cos(a), np.sin(a)]); return np.abs((q @ f).max(0) - (q @ (f * [[-1], [1]])).max(0)).sum()
            spin = about(min(np.radians(np.arange(60, 120, .1)), key=uneven)); surf = [(m, P @ spin, M @ spin, U) for m, P, M, U in surf]; axes = axes @ spin
        big = np.concatenate([s[1].reshape(-1, 3) for s in surf]); lo, hi = big.min(0), big.max(0); parts = []; rolling = []
        lampy = [s for s in surf if 'optic' in pack.name(s[0])]; pic = layers[lampname]
        # The nose is the end with the white lamps.
        r = np.concatenate([np.c_[P.mean(1)[:, 1], pic[((U.mean(1)[:, 1] % 1) * (N - 1)).astype(int), ((U.mean(1)[:, 0] % 1) * (N - 1)).astype(int), :3], np.linalg.norm(np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]), axis=1)] for _, P, _, U in lampy]); red = (r[:, 1] > .35) & (r[:, 2] < .4 * r[:, 1]); flip = -1 if (r[red, 0] * r[red, 4]).sum() > 0 else 1; flip *= -1 if name in ('coupe', 'service', 'bus') else 1  # these three have red lamps in front too, or none where expected
        for w in wheels if pack is pa else []:
            q = pack.meshes(w); v = np.concatenate([s[1].reshape(-1, 3) for s in q]); c = ((v.min(0) + v.max(0)) / 2 - R[:3, 3]) @ axes * k
            if lo[0] - .1 < c[0] < hi[0] + .1 and lo[1] < c[1] < hi[1]: rolling.append([(m, (P - R[:3, 3]) @ axes * k, M @ axes, U) for m, P, M, U in q])
        for m, P, M, U in surf:
            what = pack.name(m)
            if 'decal' in what:
                if name in LETTERS: q = LETTERS.index(name); parts.append((P, M, np.clip(U, .004, .996) * .5 + np.array([q % 2, q // 2]) * .5, 'letters', None)); words[name] = pack.image(m)
                continue
            if 'optic' in what: parts.append((P, M, U, lampname, None))
            elif 'glass' in what: parts.append((P, M, np.full_like(U, 6 / 1024), name, None))
            elif pack is pa: parts.append((P, M, U, name, None))
            else:  # wheels are loose round pieces of the body here
                ids = loose(P); rounds = []; free = np.ones(len(P), bool); box = {k: (P[ids == k].reshape(-1, 3).min(0), P[ids == k].reshape(-1, 3).max(0)) for k in np.unique(ids)}
                for k, (a, b) in box.items():
                    s = b - a
                    if a[2] < .06 and .5 < s[2] < 1.3 and abs(s[1] / s[2] - 1) < .05 and s[0] < .9 and abs(a[0] + b[0]) > .8: rounds.append((a, b))
                hubs = []
                for a, b in rounds:
                    c = (a + b) / 2
                    if not any(abs(c[1] - h[1]) < .25 and c[0] * h[0] > 0 for h in hubs): hubs.append([*c, (b[2] - a[2]) / 2])
                for h in hubs:
                    mine = np.zeros(len(P), bool)
                    for k, (a, b) in box.items():
                        c = (a + b) / 2
                        if c[0] * h[0] > 0 and np.hypot(max(b[1] - h[1], h[1] - a[1]), max(b[2] - h[2], h[2] - a[2])) < h[3] * 1.42 and max(b[1] - h[1], h[1] - a[1]) < h[3] * 1.03 and max(b[2] - h[2], h[2] - a[2]) < h[3] * 1.03 and abs(c[0]) > .45: mine |= ids == k
                    mine &= free; free &= ~mine; rolling.append([(m, P[mine], M[mine], U[mine])])
                parts.append((P[free], M[free], U[free], name, None))
        ground = min(s[1][..., 2].min() for w in rolling for s in w); jobs.append((name, pack, parts, rolling, flip, ground, lampname, [m for m, *_ in surf if pack.image(m) is not None and not any(k in pack.name(m) for k in ('optic', 'glass', 'decal'))][0]))
        for w in rolling:
            for m, *_ in w:
                if pack is pa and 'whee' in pack.name(m): tile(pack.image(m))
for name, pack, *_, mat in jobs:
    rgb = pack.picture(pack.image(mat), N); layer(name, repaint(rgb, name) if pack is pa or name == 'van' else plain(rgb, smooth(.12, .24, rgb.max(-1))))
a = np.zeros((N, N, 4))
for name, i in words.items():  # signwriting, with see-through gaps
    im = Image.open(io.BytesIO(pb.view(pb.j['images'][i]['bufferView'])[0])).convert('RGBA').resize((N // 2, N // 2), Image.LANCZOS); q = LETTERS.index(name); a[q // 2 * N // 2:(q // 2 + 1) * N // 2, q % 2 * N // 2:(q % 2 + 1) * N // 2] = np.asarray(im, float) / 255
layer('letters', a)
for k in range(0, len(wheelart), 4):
    a = np.zeros((N, N, 3)); h = N // 2
    for q, i in enumerate(wheelart[k:k + 4]): a[q // 2 * h:q // 2 * h + h, q % 2 * h:q % 2 * h + h] = pa.picture(i, h)
    layer(f'wheels{k // 4}', np.dstack([a, np.full((N, N), .5)]))

for name, pack, parts, rolling, flip, ground, lampname, _ in jobs:
    out = []
    for P, M, U, l, _ in parts: out.append((turn(P - [0, 0, ground], flip), turn(M, flip), U, l, (0, 0, 0)))
    for w in rolling:
        big = turn(np.concatenate([s[1].reshape(-1, 3) for s in w]) - [0, 0, ground], flip); lo, hi = big.min(0), big.max(0); hub = ((lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2, 2 / (hi[1] - lo[1]))
        for m, P, M, U in w:
            l = name
            if pack is pa and 'whee' in pack.name(m): t = tile(pack.image(m)); l = f'wheels{t // 4}'; U = np.clip(U, .003, .997) * .5 + np.array([t % 2, t % 4 // 2]) * .5
            out.append((turn(P - [0, 0, ground], flip), turn(M, flip), U, l, hub))
    body = np.concatenate([p[0].reshape(-1, 3) for p in out if not p[4][2]]); mid = (body[:, 2].min() + body[:, 2].max()) / 2; side = body[body[:, 1] < (.8 if name in ('sedan', 'hatch', 'compact', 'coupe', 'wagon', 'sport', 'taxi') else 1)]; width = float(np.ptp(side[:, 0])); half = np.ptp(body[:, 2]) / 2
    spots[name] = lamps([(p[0] - [0, 0, mid], *p[1:]) for p in out if p[3] == lampname], layers[lampname], half); total = sum(len(p[0]) for p in out); info = store(name, out, width, mid); tris = [total]
    for q, goal in ((1, 2500 if pack is pa else 4200), (2, 600 if pack is pa else 1900)):
        less = []
        for P, M, U, l, hub in out:
            if l == 'letters': continue
            if q == 2 and hub[2]:
                if len(P) > 100: less.append((*(lambda t: (t[0], None, t[1]))(disc(P, U, hub)), l, hub))
                continue
            share = [1, .7][q - 1] if len(P) < 320 else goal / total * (.9 if hub[2] else 1); a, b = simpler(P, U, share); less.append((a, None, b, l, hub))
        tris.append(store(f'{name}~{q}', less, width, mid)['tris'])
    print('@', name, 'length', round(info['length'], 2), 'width', round(width, 2), 'height', round(info['height'], 2), 'tris', tris, 'wheels', len(rolling), 'uv', round(min(p[2].min() for p in out), 2), round(max(p[2].max() for p in out), 2), spots[name], flush=True)

raw = gzip.open(OLD).read(); n = struct.unpack('<I', raw[:4])[0]; head, d = json.loads(raw[4:4 + n]), raw[4 + n:]; names = head.get('layers') or ['sedan', 'hatch', 'suv', 'pickup', 'van', 'cab', 'trailer', 'wheels']
for k in ('cab', 'trailer', 'wheels'): o, s = head['images'][names.index(k)]; im = Image.open(io.BytesIO(d[o:o + s])).convert('RGBA'); layer(k, np.dstack([np.asarray(im.getchannel(c).resize((N, N), Image.LANCZOS), float) / 255 for c in 'RGBA']))
for m in head['models']:
    if m['name'] not in ('semi', 'trailer'): continue
    m = dict(m); v = m['verts']; pos = np.frombuffer(d, '<u2', v * 4, m['pos']).reshape(-1, 4).copy(); pos[:, 3] = [order.index(names[k]) for k in pos[:, 3]]; m.update(pos=put(pos), nor=put(np.frombuffer(d, 'i1', v * 4, m['nor'])), uv=put(np.frombuffer(d, '<i2', v * 2, m['uv'])), hub=put(np.frombuffer(d, '<f4', v * 3, m['hub'])), idx=put(np.frombuffer(d, '<u2', m['tris'] * 3, m['idx']))); models.append(m); print('@', m['name'], m['tris'])
images = []
for name in order:
    a = (np.clip(layers[name], 0, 1) * 255).round().astype('u1'); f = io.BytesIO(); Image.fromarray(a, 'RGBA').save(f, 'WEBP', quality=82, alpha_quality=75, exact=True, method=5); b = f.getvalue(); images.append([at, len(b)]); put(np.frombuffer(b, 'u1'))
    if CHECK: Image.fromarray(np.where(a[..., 3:] > 190, a[..., :3] // 2 + np.array([110, 0, 0], 'u1'), np.where(a[..., 3:] < 90, np.array([0, 90, 200], 'u1'), a[..., :3]))).resize((400, 400)).save(f'{CHECK}/mask_{name}.png')
head = json.dumps(dict(models=models, images=images, size=N, layers=order, letters=order.index('letters')), separators=(',', ':')).encode(); head += b' ' * (-(len(head) + 4) % 4); open(OUT, 'wb').write(gzip.compress(struct.pack('<I', len(head)) + head + b''.join(data), 9, mtime=0))
print('@ pictures', dict(zip(order, [n // 1024 for _, n in images])), 'KB, total', len(open(OUT, 'rb').read()) // 1024, 'KB'); print('SPOTS', json.dumps(spots))
