"""Pictures of the car and the kit without a browser, for judging shapes while drawing them: rays through a pinhole camera under the soft boxes of the lab's studio (lab.js).
Paint has a tinted metallic ground under a clear lacquer that mirrors both the room and the car itself; `zebra` draws the reflection of black and white bands instead, `clay` plain gray."""
import numpy as np
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)
# colour, how metallic, strength and sharpness of the lacquer
KINDS = dict(gloss=((.004, .004, .005), 0, 1., 0), mark=((.7, .7, .72), 0, .3, 1), bolt=((.3, .3, .32), 1, 1, 0), washer=((.02, .02, .022), .9, .8, 0), ext_black_9=((.30, .008, .006), 0, 1.1, 0), paint=(None, .55, 1., 0), carbon=((.022, .022, .024), .3, .75, 0), dark=((.006, .006, .007), 0, .06, 1), mesh=((.012, .012, .013), .3, .15, 1), rubber=((.012, .012, .012), 0, .12, 1), metal=((.016, .016, .018), .5, .5, 0), steel=((.55, .55, .57), 1, 1, 0), glass=((.006, .008, .009), 0, 1.3, 0), lens=((.03, .03, .035), 0, 1.2, 0), brake=((.30, .008, .006), 0, 1.1, 0), glow=((.75, .78, .82), 0, .4, 0), rim=((.05, .05, .055), .8, .8, 0), black=((.010, .010, .011), .1, .55, 0), caliper=((.5, .03, .02), 0, .8, 0), floor=((.030, .032, .035), 0, .02, 1), t0=((.5, .02, .02), 0, .5, 0), t1=((.02, .4, .03), 0, .5, 0), t2=((.02, .05, .6), 0, .5, 0), t3=((.5, .4, .01), 0, .5, 0), t4=((.4, .02, .4), 0, .5, 0), t5=((.02, .4, .4), 0, .5, 0))
COLORS = dict(gray=(.115, .125, .14), orange=(.60, .085, .006), blue=(.010, .055, .26), white=(.62, .62, .60), green=(.035, .16, .06))


def room(n, soft=0.):
    """The light of the studio from every direction n. soft: 0 as it is, 1 as a rough surface sees it."""
    def box(c, up, s, e):
        c = unit(np.array(c, float)); f = n @ c; a = unit(np.cross(up, c)); b = np.cross(c, a); g = np.maximum(f, 1e-5); k = 1 + .8 * soft
        def edge(p, s, e): e = min(1, e + soft * .4); t = np.clip((s * k - abs(p)) / (s * k * e), 0, 1); return t * t * (3 - 2 * t)
        return np.where(f > 0, edge(n @ a / g, s[0], e[0]) * edge(n @ b / g, s[1], e[1]), 0) / k ** 1.4
    y = n[:, 1]; st = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1)); v = .047 + (.125 - .047) * st(-.1, .8, y); v = v + (.085 - v) * st(0, .12, -y)
    v = v + 4.4 * box((-.42, 1, 0), (0, 0, 1.), (.62, 1.7), (.8, .55)) + 3.1 * box((-1, .40, 0), (0, 1., 0), (1.5, .15), (.5, .75)) + 2.4 * box((-.5, .3, -1), (0, 1., 0), (.55, .2), (.6, .7)) + 2.4 * box((-.5, .3, 1), (0, 1., 0), (.55, .2), (.6, .7)) + 1.9 * box((.35, .46, 1), (0, 1., 0), (.8, .16), (.6, .7)) + 2.1 * box((1, .5, 0), (0, 1., 0), (1.2, .22), (.5, .7)); return v


TABLE = {}
def lit(n, soft=0): # the same, looked up in a picture of the room
    if soft not in TABLE: a, y = np.meshgrid((np.arange(1536) + .5) / 1536 * 2 * np.pi - np.pi, (np.arange(768) + .5) / 384 - 1); r = np.sqrt(1 - y * y); TABLE[soft] = room(np.stack([r * np.cos(a), y, r * np.sin(a)], -1).reshape(-1, 3), soft).reshape(768, 1536).astype(np.float32)
    return TABLE[soft][np.clip(((n[:, 1] + 1) * 384).astype(int), 0, 767), ((np.arctan2(n[:, 2], n[:, 0]) + np.pi) * (1536 / 2 / np.pi)).astype(int) % 1536]


class View:
    def __init__(self, meshes, ground=.035): # (points, directions, triangles, kind) each
        from embreex import rtcore_scene; from embreex.mesh_construction import TriangleMesh; P, N, I, K, n = [], [], [], [], 0; self.kinds = list(KINDS)
        meshes = list(meshes) + [(np.array([[-30, ground, -30], [30, ground, -30], [30, ground, 30], [-30, ground, 30.]]), np.tile([0, 1., 0], (4, 1)), np.array([[0, 1, 2], [0, 2, 3]]), 'floor')]
        for p, m, i, k in meshes: P.append(p); N.append(m); I.append(np.asarray(i) + n); n += len(p); K.append(np.full(len(i), self.kinds.index(k)))
        self.P, self.N, self.I, self.K = (np.concatenate(x) for x in (P, N, I, K)); self.P, self.N = self.P.astype(np.float32), unit(self.N).astype(np.float32); self.scene = rtcore_scene.EmbreeScene(); TriangleMesh(self.scene, self.P[self.I].astype(np.float32)); self.F = unit(np.cross(self.P[self.I[:, 1]] - self.P[self.I[:, 0]], self.P[self.I[:, 2]] - self.P[self.I[:, 0]]))
    def hit(self, o, d): h = self.scene.run(o.astype(np.float32), d.astype(np.float32), output=True); return h['primID'], h['tfar'], h['u'], h['v']
    def shoot(self, at, to, fov=30, w=1200, h=675, mode='paint', color='gray', grid=2, rays=3, bands=9., only=None):
        at, to = np.array(at, float), np.array(to, float); f = unit(to - at); r = unit(np.cross(f, [0, 1., 0])); u = np.cross(r, f); k = np.tan(np.radians(fov) / 2); W, H = w * grid, h * grid; x, y = np.meshgrid((np.arange(W) + .5) / W * 2 - 1, 1 - (np.arange(H) + .5) / H * 2)
        d = unit(f + x.reshape(-1, 1) * r * k * w / h + y.reshape(-1, 1) * u * k).astype(np.float32); t, far, a, b = self.hit(np.tile(at, (len(d), 1)), d); out = np.tile([.012, .013, .015], (len(d), 1)); q = np.flatnonzero(t >= 0); d, t, far, a, b = d[q], t[q], far[q], a[q, None], b[q, None]; i = self.I[t]; n = unit(self.N[i[:, 0]] * (1 - a - b) + self.N[i[:, 1]] * a + self.N[i[:, 2]] * b); g = self.F[t]; g = np.where((g * d).sum(1)[:, None] > 0, -g, g); n = np.where((n * g).sum(1)[:, None] < 0, -n, n); c = -(n * d).sum(1); n = np.where(c[:, None] < .02, unit(n + d * (c - .03)[:, None] * -1), n); c = abs((n * d).sum(1)); m = unit(d + 2 * c[:, None] * n); p = at + d * far[:, None] + g * 6e-4; K = self.K[t]
        if mode == 'zebra': s = np.arctan2(m[:, 1], np.hypot(m[:, 0], m[:, 2])) * bands / (np.pi / 2); v = np.where((s % 1) > .5, .9, .02) * (.75 + .25 * c); v = np.repeat(v[:, None], 3, 1); v = np.where((K == self.kinds.index('floor'))[:, None], .02, v)
        else:
            col = np.array([COLORS[color] if KINDS[k][0] is None else KINDS[k][0] for k in self.kinds]); met, coat, dull = (np.array([KINDS[k][j] for k in self.kinds]) for j in (1, 2, 3)); C, me, co, du = col[K], met[K], coat[K], dull[K]
            if mode == 'clay': C, me, co = np.where((K == self.kinds.index('floor'))[:, None], C, .28), me * 0, co * 0
            rng = np.random.default_rng(1); e1 = unit(np.cross(n, np.where(abs(n[:, 1:2]) < .9, [[0, 1., 0]], [[1., 0, 0]]))); e2 = np.cross(n, e1); E = np.zeros(len(p)); turn = rng.random(len(p)); lift = rng.random(len(p))
            for j in range(rays): R = (j + lift) / rays; an = 2 * np.pi * (turn + j * .618034); w3 = e1 * (np.sqrt(R) * np.cos(an))[:, None] + e2 * (np.sqrt(R) * np.sin(an))[:, None] + n * np.sqrt(1 - R)[:, None]; h_ = self.scene.run(p.astype(np.float32), w3.astype(np.float32)); E += np.where(h_ < 0, np.minimum(lit(w3), 3.), .02) / rays
            sun = unit(np.array([-3.2, 5, -2.2])); sh = self.scene.run(p.astype(np.float32), np.tile(sun, (len(p), 1)).astype(np.float32)); E += .75 * np.clip(n @ sun, 0, 1) * (sh < 0)
            tm, fm, _, _ = self.hit(p, m); away = tm < 0; low = np.where(away[:, None], lit(m)[:, None], 0.); blur = np.where(away, lit(m, 1), 0.)[:, None]; k_ = ~away; own = col[self.K[np.maximum(tm, 0)]]; low = np.where(k_[:, None], own * .55, low); blur = np.where(k_[:, None], own * .4, blur)
            fr = (.045 + .955 * (1 - np.clip(c, 0, 1)) ** 5)[:, None]; v = C * (1 - me[:, None] * .5) * E[:, None] + C * me[:, None] * 1.5 * blur + fr * co[:, None] * np.where(du[:, None] > 0, blur, low); v = v * .95
            v = (v * (2.51 * v + .03)) / (v * (2.43 * v + .59) + .14) # as film would see it
        fog = np.exp(-np.maximum(far - 9, 0) / 5)[:, None]; v = v * fog + np.array([.012, .013, .015]) * (1 - fog); out[q] = v; v = np.clip(out, 0, 1).reshape(h, grid, w, grid, 3).mean((1, 3)) ** (1 / 2.2); return (v * 255).astype(np.uint8)


VIEWS = dict(marker=((-2.5, .6, .9), (-1, .55, 1.62), 8), well=((-2.3, .75, -2.4), (-.96, .56, -1.05), 5), f34=((-4.35, .36, -4.55), (0, .5, -.42), 25), r34=((-4.35, .5, 4.75), (0, .55, .40), 25), side=((-8.4, .55, 0), (0, .6, 0), 21), front=((0, .7, -7.6), (0, .5, 0), 18), tail=((0, .8, 7.6), (0, .5, 0), 18), top=((-2.4, 3.5, -3.9), (0, .5, 0), 30), topr=((-2.4, 3.3, 3.9), (0, .5, .1), 30), low=((-3.2, .22, -3.6), (-.3, .4, -.9), 27), nose=((-1.6, .5, -4.7), (-.2, .35, -1.9), 26), door=((-2.4, .62, -.05), (-.95, .46, -1.05), 27), haunch=((-2.45, .72, .05), (-.95, .5, 1.3), 30), reararch=((-2.35, .55, 3.0), (-.8, .45, 1.7), 28), deck=((-1.5, 1.9, 4.0), (0, .8, 1.6), 30), skirt=((-3.0, .55, .1), (-.95, .22, .55), 24), flank=((-3.0, .5, -1.6), (-.95, .5, .75), 15), vents=((-2.3, 1.4, -2.6), (-.85, .72, -1.3), 20), vent=((-1.7, 1.25, -2.1), (-.88, .76, -1.38), 18), blade=((-2.2, .32, -.2), (-.97, .24, -.90), 20), corner=((-1.75, .42, 3.1), (-.78, .24, 1.95), 18), outlet=((-1.9, .62, 2.9), (-.85, .4, 1.8), 16), wing=((-1.9, 1.2, 3.2), (-.7, 1.0, 2.1), 24), cheek=((-1.9, .42, -3.2), (-.86, .24, -1.98), 17), cheekside=((-2.3, .5, -2.4), (-.96, .36, -1.76), 16), mouth=((-.7, .32, -4.0), (-.45, .24, -2.3), 18), stand=((-1.6, 1.08, 2.9), (-.455, .93, 1.96), 12), standright=((1.6, 1.08, 2.9), (.455, .93, 1.96), 12), arch=((-2.7, .5, -2.9), (-.94, .5, -1.1), 9), sensor=((-.9, .6, -3.4), (-.38, .47, -2.35), 9), sensorrear=((-1.3, .6, 3.2), (-.62, .47, 2.0), 9))


def sheet(pics, cols=2):
    from PIL import Image; h, w = pics[0].shape[:2]; rows = (len(pics) + cols - 1) // cols; o = np.zeros((rows * h, cols * w, 3), np.uint8)
    for i, p in enumerate(pics): o[i // cols * h:(i // cols + 1) * h, i % cols * w:(i % cols + 1) * w] = p
    return Image.fromarray(o)


def kind(mat, info):
    """What the car's own materials are, near enough."""
    if mat == 'ext_black_39': return 'paint'
    if mat in ('ext_black_39.001', 'ext_black_39.002', 'black_p_2', 'black_plastic'): return 'black' if mat != 'ext_black_39.002' else 'carbon'
    if mat in ('ext_black_44', 'Mirror'): return 'glass'
    if mat.startswith('glass_rear') or mat == 'ext_black_9': return 'brake'
    if mat.startswith('head_light_') and 'group' in mat: return 'glow'
    if mat in ('paiqi',): return 'steel'
    if info.get('role') == 'rim': return 'rim'
    if mat == 'ext_black_36': return 'caliper'
    if mat in ('ext_black_33',): return 'rubber'
    if mat == 'ext_black_32': return 'metal'
    if mat in ('ext_black_37', 'ext_black_5'): return 'mesh'
    return 'dark'


def wheels(h, parts, drop=.035, x=None, wide=(1, 1)):
    """The car's own wheels as meshes, where the lab page would put them: they stand in for the new ones here."""
    out = []; X = x or (h['front']['x'], h['rear']['x'])
    for p in parts:
        if not (p['group'].startswith('wheel') or p['group'].startswith('caliper')): continue
        e = int(p['group'].endswith('R')); R = h['rear' if e else 'front']['radius']
        for s in (1, -1): q = p['pos'] * [wide[e], 1, 1]; out.append((np.stack([s * (X[e] - q[:, 0]) if 0 else s * X[e] - s * q[:, 0], q[:, 1] + R + drop, q[:, 2] + (1.335 if e else -1.335)], 1), p['nor'] * [-s, 1, 1], p['idx'], kind(p['mat'], h['mats'][p['mat']])))
    return out
