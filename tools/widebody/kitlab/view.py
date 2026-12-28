"""Pictures of the car and the kit without a browser, for judging shapes while drawing them: rays through a pinhole camera under the soft boxes of the lab's studio (lab.js).
Paint has a tinted metallic ground under a clear lacquer that mirrors both the room and the car itself; `zebra` draws the reflection of black and white bands instead, `clay` plain gray."""
import numpy as np
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)
# colour, how metallic, strength and sharpness of the lacquer
WHEELBASE = 2.7 # (only for files that do not say where their axles are)
KINDS = dict(paint=(None, .55, 1., 0), carbon=((.022, .022, .024), .3, .75, 0), dark=((.006, .006, .007), 0, .06, 1), mesh=((.012, .012, .013), .3, .15, 1), rubber=((.012, .012, .012), 0, .12, 1), metal=((.016, .016, .018), .5, .5, 0), steel=((.55, .55, .57), 1, 1, 0), glass=((.006, .008, .009), 0, 1.3, 0), lens=((.03, .03, .035), 0, 1.2, 0), brake=((.30, .008, .006), 0, 1.1, 0), lamp=((.5, .01, .01), 0, .8, 0), gloss=((.006, .006, .007), 0, 1.1, 0), bolt=((.10, .105, .11), 1, .8, 0), washer=((.012, .012, .014), .6, .5, 0), glow=((.75, .78, .82), 0, .4, 0), rim=((.05, .05, .055), .8, .8, 0), black=((.010, .010, .011), .1, .55, 0), caliper=((.5, .03, .02), 0, .8, 0), floor=((.030, .032, .035), 0, .02, 1), t0=((.5, .02, .02), 0, .5, 0), t1=((.02, .4, .03), 0, .5, 0), t2=((.02, .05, .6), 0, .5, 0), t3=((.5, .4, .01), 0, .5, 0), t4=((.4, .02, .4), 0, .5, 0), t5=((.02, .4, .4), 0, .5, 0))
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


def views(S):
    """The fixed list of views, set out by a car's sheet, so that every car is seen from the same places. Each: from, to, angle. In the body's own heights; the road is at y = drop."""
    f, r = S['wheels']['front']['hub'], S['wheels']['rear']['hub']; n, t = S['size']['low'][2], S['size']['high'][2]; w = S['size']['high'][0]; top = S['size']['high'][1]; m = top * .42; zf, zr = f[2], r[2]
    return dict(front=((-4.35, .36, n - 2.2), (0, m, zf + 1.0), 27), rear=((-4.35, .55, t + 2.2), (0, m + .08, zr - 1.0), 28), side=((-8.4, .62, 0), (0, m + .06, (n + t) / 2), 23), ahead=((0, .75, n - 5.2), (0, m, 0), 20), tail=((0, .80, t + 5.0), (0, m + .05, 0), 20), above=((-2.6, 3.7, n - 1.6), (0, .5, 0), 31),
        arch_front=((-2.5, .62, zf - 1.3), (-.95, .48, zf - .15), 27), arch_door=((-2.4, .62, zf + 1.4), (-.95, .46, zf + .38), 27), arch_rear=((-2.45, .70, zr - 1.3), (-.95, .50, zr - .06), 29), arch_tail=((-2.35, .50, zr + 1.6), (-.92, .42, zr + .40), 27), nose=((-1.5, .42, n - 2.6), (-.15, .40, n + .8), 26), corner=((-1.9, .42, n - .75), (-.86, .24, n + .30), 26), sill=((-2.7, .42, .2), (-.95, .22, .1), 28), back=((-1.2, .52, t + 2.4), (-.1, .44, t - .1), 24), back_corner=((-2.1, .50, t + .8), (-.80, .28, t - .40), 25), wing=((-2.3, 1.50, t + 1.4), (-.15, top * .82, t - .30), 26), deck=((-1.9, 1.85, t + 1.6), (0, .95, t - .5), 30), weave=((-1.62, .50, t + .85), (-.70, .30, t - .14), 17))
FIRST = 'front rear side tail arch_front arch_rear nose back wing'.split() # what to look at first, small, on one sheet


def sheet(pics, cols=2):
    from PIL import Image; h, w = pics[0].shape[:2]; rows = (len(pics) + cols - 1) // cols; o = np.zeros((rows * h, cols * w, 3), np.uint8)
    for i, p in enumerate(pics): o[i // cols * h:(i // cols + 1) * h, i % cols * w:(i % cols + 1) * w] = p
    return Image.fromarray(o)


def kind(mat, info):
    """What one of the car's own materials is, near enough, from what its model says about it."""
    if mat in KINDS: return mat
    role = info.get('role'); c = info.get('color') or [.02] * 3; c = np.array((c if isinstance(c, (list, tuple)) else [.02] * 3)[:3], float); known = dict(paint='paint', glass='glass', mirror='glass', brake='brake', rim='rim', lens='lens')
    if role in known: return known[role]
    if 'map' in info and c.min() > .5: return 'dark'
    if info.get('metal', 0) > .6 and c.mean() > .25: return 'steel'
    return 'black' if info.get('rough', .6) < .45 else 'dark' if c.mean() < .25 else 'metal'


def wheels(head, parts, z, drop=.035, tires=None):
    """The car's own wheels as meshes, set out and widened to stand in for the kit's. tires: for each end R, width, x (how far out its middle stands), camber."""
    out = []
    for p in parts:
        if not (p['group'].startswith('wheel') or p['group'].startswith('caliper')): continue
        e = int(p['group'].endswith('R')); w = head['rear' if e else 'front']; t = (tires or [{}, {}])[e]; R = t.get('R', w['radius']); k = R / w['radius']; fat = t.get('width', w['width'] * k) / w['width'] if p['group'].startswith('wheel') else 1; q = p['pos'] * [fat, k, k]; c = np.radians(t.get('camber', 0)); q = np.stack([q[:, 0] * np.cos(c) + q[:, 1] * np.sin(c), q[:, 1] * np.cos(c) - q[:, 0] * np.sin(c), q[:, 2]], 1)
        for s in (1, -1): out.append((np.stack([s * (t.get('x', w['x']) - q[:, 0]), q[:, 1] + R + drop, q[:, 2] + z[e]], 1), p['nor'] * [-s, 1, 1], p['idx'], kind(p['mat'], head['mats'][p['mat']])))
    return out


def dressed(head, parts, kit=None, aero='', wheel=True):
    """A car as meshes to look at: (points, directions, triangles, kind). kit: a kit's file as check.read gives it; aero: which of its choices is on."""
    out = []; cut = {} if kit is None else kit['cut']; low = 0 if kit is None else kit['low']
    for i, p in enumerate(parts):
        if not (p['group'] in ('body', 'window') or p['group'].startswith('mirror')) or head['mats'][p['mat']].get('alpha', 1) == 0: continue
        gone = cut.get((i, ''), False) | cut.get((i, 'plain'), False) if (i, '') in cut or (i, 'plain') in cut else None; out.append((p['pos'], p['nor'], p['idx'] if gone is None else p['idx'][~gone], kind(p['mat'], head['mats'][p['mat']])))
    for p in kit['parts'] if kit else []:
        if p['mat'] != 'contact' and (not p.get('set') or p['set'] == aero): m = p['mat'].removeprefix('car:'); out.append((p['P'], p['N'], p['I'], p['mat'] if p['mat'] in KINDS else kind(m, head['mats'].get(m, {}))))
    if wheel: z = kit['axles'] if kit and 'axles' in kit else None; z = z or [-WHEELBASE / 2, WHEELBASE / 2]; out += wheels(head, parts, z, low, kit.get('tires') if kit else None)
    return [o for o in out if len(o[2])]


if __name__ == '__main__': # python view.py <kit.bin or a car's name> out.jpg [first|all|front,side,...] [--mode paint|zebra|clay] [--color gray] [--aero wing] [--width 640]: half a minute, no browser
    import json, os, sys; from body import load, HERE; a = sys.argv[1:]; get = lambda n, d: a[a.index(n) + 1] if n in a else d; import check; kit = check.read(a[0]) if a[0].endswith('.bin') else None; car = kit['car'] if kit else a[0]; head, parts = load(car); S = json.load(open(f'{HERE}/cars/{car}.json')); V = S['views']; want = a[2] if len(a) > 2 and a[2][0] != '-' else 'first'; names = FIRST if want == 'first' else list(V) if want == 'all' else want.split(',')
    kit and kit.setdefault('axles', [-S['wheelbase'] / 2, S['wheelbase'] / 2]); aero = get('--aero', (kit.get('choices') or [''])[-1] if kit else ''); scene_ = View([m for m in dressed(head, parts, kit, aero) if True] if kit else dressed(head, parts) , ground=kit['low'] if kit else 0.); w = int(get('--width', 640)); sheet([scene_.shoot(*V[n], w=w, h=w * 9 // 16, mode=get('--mode', 'paint'), color=get('--color', 'gray')) for n in names], min(3, len(names))).save(a[1], quality=90)
