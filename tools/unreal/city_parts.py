"""Builds the houses of the canyon's town and the highway's city: the eight photographed fronts of the browser game, their windows cut into real walls, with shops, ledges, balconies, fire escapes and roofs full of machines.
    python tools/unreal/city_parts.py src/scenery/kit.bin unreal/Import/City [name ...]        writes .rmesh files, T_Front*.png and city.json; needs numpy and pillow
A house's front looks at -X; metres, Z up, 0 at the pavement."""
import gzip, io, json, os, struct, sys, numpy as np
from PIL import Image, ImageDraw, ImageFont
KIT, OUT = sys.argv[1:3]; only = sys.argv[3:]; os.makedirs(OUT, exist_ok=True); A = lambda *v: np.array(v, 'f8')
# Each front as its picture shows it: panes across, floors down, a floor's height, where a cell begins in the picture (of 1024), what of the cell is open (left, right, top, bottom), how deep the glass sits, how deep the wall under the windows, what the corners are made of
FRONT = [dict(n=14, m=8, h=3.6, at=(0, 0), open=(.041, .959, .109, .891), deep=.30, under=0., post='Concrete'), dict(n=6, m=6, h=3.4, at=(85.33, 85.33), open=(.155, .845, .150, .855), deep=.38, under=0., post=None),
    dict(n=6, m=6, h=3.4, at=(85.33, 85.33), open=(.155, .845, .150, .855), deep=.48, under=.14, post=None), dict(n=6, m=6, h=3.4, at=(85.33, 85.33), open=(.155, .845, .150, .855), deep=.42, under=.12, post=None),
    dict(n=16, m=12, h=3.5, at=(0, 0), open=(.14, .86, .05, .925), deep=.55, under=.28, post='Concrete'), dict(n=16, m=8, h=3.6, at=(0, 0), open=(.03, .97, .04, .953), deep=.28, under=.06, post='G_steel'),
    dict(n=12, m=12, h=3.4, at=(0, 0), open=(.105, .89, .175, .82), deep=.50, under=.20, post='Concrete'), dict(n=16, m=10, h=3.6, at=(0, 0), open=(.016, .984, .02, .977), deep=.09, under=0., post='G_black')]
SHOPS = ['COFFEE', 'BOOKS', 'PIZZA', 'BANK', 'BAKERY', 'PHARMACY', 'TACOS', 'MUSIC', 'LAUNDRY', 'DENTIST', 'HOTEL', 'BAR', 'FLOWERS', 'BARBER', 'DELI', 'CINEMA']

def keep(path, data):
    """Writes a file only if that changes it, so that Unreal need not bring in again what is the same."""
    if not os.path.exists(path) or open(path, 'rb').read() != data: open(path, 'wb').write(data)
def paint(im, path): h = io.BytesIO(); im.save(h, 'PNG', compress_level=3); keep(path, h.getvalue())
class House:
    def __init__(s, seed): s.p = {}; s.r = np.random.default_rng(seed)
    def quads(s, slot, P, N, U):
        """P: n x 4 corners, going round; N: which way each looks; U: n x 4 places in the picture."""
        P, U = np.asarray(P, 'f8').reshape(-1, 4, 3), np.asarray(U, 'f8').reshape(-1, 4, 2); N = np.broadcast_to(np.asarray(N, 'f8'), (len(P), 3)); q = s.p.setdefault(slot, [[], [], [], [], 0]); wrong = (np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]) * N).sum(1) > 0; P, U = P.copy(), U.copy(); P[wrong] = P[wrong][:, ::-1]; U[wrong] = U[wrong][:, ::-1]
        b = q[4] + np.arange(len(P))[:, None] * 4; q[0].append(P.reshape(-1, 3)); q[1].append(np.repeat(N, 4, 0)); q[2].append(U.reshape(-1, 2)); q[3].append(np.concatenate([b + [0, 1, 2], b + [0, 2, 3]], 1).reshape(-1, 3)); q[4] += len(P) * 4
    def box(s, slot, lo, hi, tile=3., skip=''):
        """A plain box; skip names faces nobody sees: x X y Y z Z."""
        lo, hi = np.minimum(lo, hi).astype('f8'), np.maximum(lo, hi).astype('f8'); off = s.r.random(2) * 3
        for ax in range(3):
            b, c = (1, 2) if ax == 0 else (0, 2) if ax == 1 else (0, 1)
            for e, sg in ((lo, -1), (hi, 1)):
                if 'xyz'[ax] in skip and sg < 0 or 'XYZ'[ax] in skip and sg > 0: continue
                q = np.zeros((4, 3)); q[:, ax] = e[ax]; q[:, b] = [lo[b], hi[b], hi[b], lo[b]]; q[:, c] = [lo[c], lo[c], hi[c], hi[c]]; n = np.zeros(3); n[ax] = sg; s.quads(slot, q, n, np.c_[q[:, b] + off[0], -q[:, c] + off[1]] / tile)
    def bar(s, slot, a, b, w):
        """A square bar from a to b."""
        a, b = A(*a), A(*b); x = (b - a) / np.linalg.norm(b - a); y = np.cross((0, 0, 1) if abs(x[2]) < .9 else (1, 0, 0), x); y /= np.linalg.norm(y); z = np.cross(x, y); L = np.linalg.norm(b - a)
        for n, t in ((y, z), (-y, z), (z, y), (-z, y)): o = n * w / 2; s.quads(slot, [a + o - t * w / 2, b + o - t * w / 2, b + o + t * w / 2, a + o + t * w / 2], n, [(0, 0), (L, 0), (L, w), (0, w)])
    def drum(s, slot, c, r, h, sides=20, tile=2., top=True, r1=None):
        r1 = r if r1 is None else r1; a = np.linspace(0, 2 * np.pi, sides + 1); d = np.stack([np.cos(a), np.sin(a), 0 * a], 1); lo, hi = A(*c) + d * r, A(*c) + d * r1 + A(0, 0, h); P = np.stack([lo[:-1], lo[1:], hi[1:], hi[:-1]], 1); n = d[:-1] + d[1:]; n[:, 2] = 2 * (r - r1) / max(h, 1e-6); n /= np.linalg.norm(n, axis=1, keepdims=True); u = a * r / tile; s.quads(slot, P, n, np.stack([np.c_[u[:-1], 0 * u[1:]], np.c_[u[1:], 0 * u[1:]], np.c_[u[1:], 0 * u[1:] - h / tile], np.c_[u[:-1], 0 * u[1:] - h / tile]], 1))
        if top and r1 > .01: m = np.broadcast_to(A(*c) + A(0, 0, h), (sides, 3)); s.quads(slot, np.stack([hi[:-1], hi[1:], m, m], 1), (0, 0, 1), np.stack([hi[:-1], hi[1:], m, m], 1)[..., :2] / tile)
    def front(s, k, o, right, out, cols, floors, co=0, ro=0):
        """A wall of so many windows by so many floors, from its lower left corner as seen from the street. The glass sits deep in it, and the wall's own picture goes round its edges."""
        F = FRONT[k]; T = F['m'] * F['h']; cw = T / F['n']; h = F['h']; a0, a1, b0, b1 = F['open']; o, right, out = A(*o), A(*right), A(*out); xs = np.concatenate([[(i) * cw, (i + a0) * cw, (i + a1) * cw] for i in range(cols)] + [[cols * cw]]); zs = np.concatenate([[j * h, (j + 1 - b1) * h, (j + 1 - b0) * h] for j in range(floors)] + [[floors * h]]); ox = np.arange(len(xs) - 1) % 3 == 1; oz = np.arange(len(zs) - 1) % 3 == 1; D = np.where(ox[:, None] & oz[None], F['deep'], np.where(ox[:, None], F['under'], 0.))
        uo, vo = co * cw / T + F['at'][0] / 1024, ro * h / T + F['at'][1] / 1024 + floors * h / T; pt = lambda x, z, d: o + right * np.asarray(x)[..., None] + A(0, 0, 1) * np.asarray(z)[..., None] - out * np.asarray(d)[..., None]; uv = lambda x, z: np.stack([uo + np.asarray(x) / T, vo - np.asarray(z) / T], -1); I, J = np.meshgrid(np.arange(len(xs) - 1), np.arange(len(zs) - 1), indexing='ij'); I, J = I.ravel(), J.ravel(); x0, x1, z0, z1, d = xs[I], xs[I + 1], zs[J], zs[J + 1], D[I, J]; slot = f'Front{k}'
        s.quads(slot, np.stack([pt(x0, z0, d), pt(x1, z0, d), pt(x1, z1, d), pt(x0, z1, d)], 1), out, np.stack([uv(x0, z0), uv(x1, z0), uv(x1, z1), uv(x0, z1)], 1))
        I, J = np.nonzero(D[:-1] != D[1:]); a, b = D[I, J], D[I + 1, J]; sg = np.where(b > a, 1., -1.); x, z0, z1, lo, hi = xs[I + 1], zs[J], zs[J + 1], np.minimum(a, b), np.maximum(a, b); s.quads(slot, np.stack([pt(x, z0, lo), pt(x, z0, hi), pt(x, z1, hi), pt(x, z1, lo)], 1), right * sg[:, None], np.stack([uv(x, z0), uv(x - sg * (hi - lo), z0), uv(x - sg * (hi - lo), z1), uv(x, z1)], 1))
        I, J = np.nonzero(D[:, :-1] != D[:, 1:]); a, b = D[I, J], D[I, J + 1]; sg = np.where(b > a, 1., -1.); z, x0, x1, lo, hi = zs[J + 1], xs[I], xs[I + 1], np.minimum(a, b), np.maximum(a, b); s.quads(slot, np.stack([pt(x0, z, lo), pt(x1, z, lo), pt(x1, z, hi), pt(x0, z, hi)], 1), A(0, 0, 1) * sg[:, None], np.stack([uv(x0, z), uv(x1, z), uv(x1, z - sg * (hi - lo)), uv(x0, z - sg * (hi - lo))], 1))
    def save(s, name):
        ps = [(k, *(np.concatenate(v) for v in q[:4])) for k, q in s.p.items()]; V = np.concatenate([np.c_[P, N, U] for _, P, N, U, T in ps]).astype('<f4'); base = np.cumsum([0] + [len(q[1]) for q in ps]); I = np.concatenate([q[4].ravel() + b for q, b in zip(ps, base)]).astype('<i4')
        keep(f'{OUT}/SM_{name}.rmesh', b'RMSH' + struct.pack('<2i', len(V), len(ps)) + b''.join(q[0].encode().ljust(64, b'\0') + struct.pack('<i', q[4].size) for q in ps) + V.tobytes() + I.tobytes())
        J = I.reshape(-1, 3); face = -np.cross(V[J[:, 1], :3] - V[J[:, 0], :3], V[J[:, 2], :3] - V[J[:, 0], :3]); wrong = float(((face * V[J, 3:6].sum(1)).sum(1) < -1e-9).mean()); return dict(file='SM_' + name, slots=[q[0] for q in ps]), len(J), wrong

SIDES = lambda w, d: [((-d / 2, -w / 2), (0, 1), (-1, 0), w), ((d / 2, w / 2), (0, -1), (1, 0), w), ((d / 2, -w / 2), (-1, 0), (0, -1), d), ((-d / 2, w / 2), (1, 0), (0, 1), d)]  # the four walls: lower left corner from outside, which way is right, which way it looks, how long
def shopfront(s, w, d, g, style, sides, brick):
    """The ground floor: a stone foot, posts, deep shop windows, a painted board over them with its name, awnings and doors."""
    posts = f'Front{brick}' if brick is not None else 'Concrete'
    for i, (o, r, n, L) in enumerate(SIDES(w, d)):
        o, r, n = A(*o, 0), A(*r, 0), A(*n, 0); P = lambda u, z, e: o + r * u + A(0, 0, z) + n * e; at = lambda slot, u0, z0, e0, u1, z1, e1, **k: s.box(slot, P(u0, z0, e0), P(u1, z1, e1), **k)
        if i not in sides:  # a plain wall with a steel door and a meter box
            s.quads(posts, [P(0, 0, 0), P(L, 0, 0), P(L, g, 0), P(0, g, 0)], n, A((0, 0), (L, 0), (L, -g), (0, -g)) / (20.4 if brick is not None else 3) + (0, .07 if brick is not None else 0)); u = L * s.r.uniform(.25, .7); at('G_steel', u, .05, 0, u + 1.1, 2.15, .05); at('Concrete', u - .12, 2.15, 0, u + 1.22, 2.35, .1); at('G_white', u + 2, 1.1, 0, u + 2.5, 1.8, .22); continue
        bays = max(1, round((L - .6) / s.r.uniform(4.2, 5.4))); b = (L - .5) / bays; door = int(s.r.integers(bays)); top = g - 1.05
        for j in range(bays + 1): u = j * b; at(posts if brick is None else 'Concrete', u, 0, -.45, u + .5, g, .04, tile=2.4)
        for j in range(bays):
            u0, u1 = j * b + .5, (j + 1) * b; isdoor = j == door; low = .5; m = (u0 + u1) / 2
            q = [P(u0, low, -.36), P(u1, low, -.36), P(u1, top, -.36), P(u0, top, -.36)]; s.quads('Shop', q, n, [(j * 7 + u, z) for u, z in ((0, low), (u1 - u0, low), (u1 - u0, top), (0, top))]); at('Concrete' if style % 2 else 'G_dark', u0, 0, -.45, u1, low, -.2, tile=2.)
            for z in (low, top - .62, top): at('G_alu', u0, z - .03, -.37, u1, z + .03, -.29)
            for u in np.linspace(u0, u1, 3 if u1 - u0 < 4.3 else 4): at('G_alu', u - .03, low, -.37, u + .03, top, -.29)
            if isdoor:  # two leaves with a push bar, a mat and a step
                at('G_alu', m - 1., 0, -.30, m + 1., .1, -.18); [at('G_alu', m + e - .05, 0, -.30, m + e + .05, 2.35, -.2) for e in (-.98, 0, .98)]; at('G_alu', m - 1., 2.3, -.30, m + 1., 2.42, -.2); s.quads('Shop', [P(m - .95, .1, -.26), P(m + .95, .1, -.26), P(m + .95, 2.3, -.26), P(m - .95, 2.3, -.26)], n, [(j * 7 + 1, .1), (j * 7 + 2.9, .1), (j * 7 + 2.9, 2.3), (j * 7 + 1, 2.3)]); at('G_steel', m - .85, 1.0, -.2, m - .12, 1.06, -.14); at('G_steel', m + .12, 1.0, -.2, m + .85, 1.06, -.14)
            if style % 3 != 2 and i < 2 or i == 0 and s.r.random() < .5:  # a cloth awning on its frame
                z0, z1, e = top - .5, top + .16, 1.25; col = f'Cloth{(style * 5 + j * (style % 2)) % 6}'; a, c = u0 - .1, u1 + .1; run = np.hypot(e, z1 - z0); nn = n * (z1 - z0) + A(0, 0, e); nn /= np.linalg.norm(nn); s.quads(col, [P(a, z1, .05), P(c, z1, .05), P(c, z0, e), P(a, z0, e)], nn, [(0, 0), (c - a, 0), (c - a, run), (0, run)]); s.quads(col, [P(a, z1 - .02, .05), P(c, z1 - .02, .05), P(c, z0 - .02, e), P(a, z0 - .02, e)], -nn, [(0, 0), (c - a, 0), (c - a, run), (0, run)]); [s.quads(col, [P(a, z0, e + x), P(c, z0, e + x), P(c, z0 - .24, e + x), P(a, z0 - .24, e + x)], n * y, [(0, 0), (c - a, 0), (c - a, .24), (0, .24)]) for x, y in ((0, 1), (-.01, -1))]; [s.bar('G_steel', P(x, z0, e - .04), P(x, z0 - .05, .02), .03) for x in (a + .05, c - .05)]
        at(f'Board{style % 6}', .05, top + .06, -.4, L - .05, g - .1, .1, tile=2.); at('Concrete', -.05, g - .1, -.4, L + .05, g + .1, .22, tile=2.4); at('Concrete', 0, top - .04, -.4, L, top + .06, .06)
        if i < 2 or L > 16:
            t = s.r.integers(16); wide = min(5.2, L * .5); u = L * (.5 if i else s.r.uniform(.4, .6)); hh = wide / 6.; zz = (top + g) / 2 - .02; q = [P(u - wide / 2, zz - hh / 2, .16), P(u + wide / 2, zz - hh / 2, .16), P(u + wide / 2, zz + hh / 2, .16), P(u - wide / 2, zz + hh / 2, .16)]; c, y = t % 2, t // 2; s.quads('LitShops', q, n, [(c / 2, (y + 1) / 8), ((c + 1) / 2, (y + 1) / 8), ((c + 1) / 2, y / 8), (c / 2, y / 8)]); at('G_dark', u - wide / 2 - .05, zz - hh / 2 - .05, .1, u + wide / 2 + .05, zz + hh / 2 + .05, .155)
            if s.r.random() < .5: t = s.r.integers(16); u = L - 1.; hh = .55; z = g + 1.0; c, y = t % 2, t // 2; [s.quads('LitShops', [P(u + e, z + x * .28 * 1.0, .5 + 0) if 0 else P(u + e, z - hh / 2, .35), P(u + e, z - hh / 2, .35 + hh * 3), P(u + e, z + hh / 2, .35 + hh * 3), P(u + e, z + hh / 2, .35)], r * (1 if e > 0 else -1), [(x0, y0) for x0, y0 in ((((c + 1) / 2 if e > 0 else c / 2), (y + 1) / 8), ((c / 2 if e > 0 else (c + 1) / 2), (y + 1) / 8), ((c / 2 if e > 0 else (c + 1) / 2), y / 8), (((c + 1) / 2 if e > 0 else c / 2), y / 8))]) for e in (-.08, .08) for x in (0,)]; at('G_dark', u - .075, z - hh / 2 - .04, .3, u + .075, z + hh / 2 + .04, .4 + hh * 3); at('G_steel', u - .03, z - .03, 0, u + .03, z + .03, .32)
def lobby(s, w, d, g, sides):
    """The foot of an office tower: tall glass between stone piers, a flat canopy, revolving doors."""
    for i, (o, r, n, L) in enumerate(SIDES(w, d)):
        o, r, n = A(*o, 0), A(*r, 0), A(*n, 0); P = lambda u, z, e: o + r * u + A(0, 0, z) + n * e; at = lambda slot, u0, z0, e0, u1, z1, e1, **k: s.box(slot, P(u0, z0, e0), P(u1, z1, e1), **k); bays = max(2, round(L / 5.)); b = (L - .9) / bays
        for j in range(bays + 1): at('Concrete', j * b, 0, -.9, j * b + .9, g, .06, tile=2.6)
        for j in range(bays):
            u0, u1 = j * b + .9, (j + 1) * b; s.quads('Shop', [P(u0, 0, -.7), P(u1, 0, -.7), P(u1, g, -.7), P(u0, g, -.7)], n, [(j * 7, 0), (j * 7 + u1 - u0, 0), (j * 7 + u1 - u0, g), (j * 7, g)]); [at('G_alu', u0, z - .04, -.72, u1, z + .04, -.6) for z in (.08, 2.6, g - .1)]; [at('G_alu', u - .04, 0, -.72, u + .04, g, -.6) for u in np.linspace(u0, u1, 4)[1:3]]
        at('Concrete', -.05, g - .1, -.95, L + .05, g + .35, .2, tile=2.6)
        if i == 0: at('G_steel', L / 2 - 5, 3.6, 0, L / 2 + 5, 3.9, 3.2); at('G_glow', L / 2 - 4.6, 3.585, .3, L / 2 + 4.6, 3.6, 2.9); s.drum('G_alu', P(L / 2, 0, .2), 1.5, 2.6, 24, top=True); [at('G_steel', L / 2 + e - .09, 0, 2.7, L / 2 + e + .09, 3.6, 2.9) for e in (-4.6, 4.6)]
def cooler(s, x, y, z, a, b, h):
    """A roof machine: ribbed sides, a fan under a grid, feet."""
    s.box('G_alu', (x - a / 2, y - b / 2, z + .2), (x + a / 2, y + b / 2, z + .2 + h), 1.5); [s.box('G_steel', (x - a / 2 - .015, y - b / 2 + .1, z + .32 + q), (x + a / 2 + .015, y + b / 2 - .1, z + .36 + q)) for q in np.arange(0, h - .25, .11)]; [s.box('G_dark', (x + i * a * .35 - .1, y - b / 2, z), (x + i * a * .35 + .1, y + b / 2, z + .2)) for i in (-1, 1)]
    for q in ((0,) if max(a, b) < 2.2 else (-.25, .25)): cx, cy = (x + q * a, y) if a >= b else (x, y + q * b); r = min(a, b) * (.36 if q == 0 else .40); s.drum('G_steel', (cx, cy, z + .2 + h), r, .16, 18, top=False); s.drum('G_dark', (cx, cy, z + .2 + h), r * .96, .07, 18); [s.bar('G_steel', (cx - r * np.cos(t), cy - r * np.sin(t), z + .37 + h), (cx + r * np.cos(t), cy + r * np.sin(t), z + .37 + h), .025) for t in (0, 1.05, 2.1)]
def roof(s, w, d, z, tall, old):
    """Gravel behind a wall with a stone cap, and all that stands on a roof."""
    s.quads('Roof', [(-d / 2, -w / 2, z), (d / 2, -w / 2, z), (d / 2, w / 2, z), (-d / 2, w / 2, z)], (0, 0, 1), A((-d, -w), (d, -w), (d, w), (-d, w)) / 6); hi = 1.0 + .3 * s.r.random(); t = .32
    for o, r, n, L in SIDES(w, d): o, r, n = A(*o, z), A(*r, 0), A(*n, 0); s.box('Concrete', o - n * t - A(0, 0, .3), o + r * L + n * .02 + A(0, 0, hi), 2.6, 'z'); s.box('Concrete', o - n * (t + .06) + A(0, 0, hi) - r * .1, o + r * (L + .1) + n * .12 + A(0, 0, hi + .12), 2.6)
    free = []; def_ = lambda a, b: next(((x, y) for x, y in zip(s.r.uniform(-d / 2 + a / 2 + .8, d / 2 - a / 2 - .8, 40), s.r.uniform(-w / 2 + b / 2 + .8, w / 2 - b / 2 - .8, 40)) if all(abs(x - q[0]) > (a + q[2]) / 2 + .5 or abs(y - q[1]) > (b + q[3]) / 2 + .5 for q in free)), None)
    def put(a, b):
        if d < a + 2 or w < b + 2: return None
        q = def_(a, b)
        if q: free.append((*q, a, b))
        return q
    q = put(4.4, 3.2)
    if q: x, y = q; s.box('Concrete', (x - 2.2, y - 1.6, z), (x + 2.2, y + 1.6, z + 2.75), 2.6, 'z'); s.box('G_dark', (x - 2.35, y - 1.75, z + 2.75), (x + 2.35, y + 1.75, z + 2.9)); s.box('G_steel', (x + 2.2, y - .5, z + .05), (x + 2.25, y + .5, z + 2.1)); s.box('G_warm', (x + 2.2, y - .1, z + 2.25), (x + 2.32, y + .1, z + 2.4))
    if old and s.r.random() < .75:  # a wooden water tank on steel legs
        q = put(3.6, 3.6)
        if q: x, y = q; [s.bar('G_steel', (x + i * 1.2, y + j * 1.2, z), (x + i * 1.1, y + j * 1.1, z + 3.2), .14) for i in (-1, 1) for j in (-1, 1)]; [s.bar('G_steel', (x + i * 1.2, y - 1.2, z + .4), (x + i * 1.1, y + 1.1, z + 3.), .05) for i in (-1, 1)]; [s.bar('G_steel', (x - 1.2, y + i * 1.2, z + .4), (x + 1.1, y + i * 1.1, z + 3.), .05) for i in (-1, 1)]; s.box('G_steel', (x - 1.5, y - 1.5, z + 3.2), (x + 1.5, y + 1.5, z + 3.36)); s.drum('Tank', (x, y, z + 3.36), 1.55, 2.9, 28, top=False); [s.drum('G_steel', (x, y, z + 3.36 + e), 1.57, .05, 28, top=False) for e in (.3, .9, 1.6, 2.4)]; s.drum('G_dark', (x, y, z + 6.26), 1.72, .95, 28, top=False, r1=.02)
    for _ in range(2 + int(s.r.integers(3)) + tall * 3):
        a, b, h = s.r.uniform(1.1, 3.4 if tall else 2.2), s.r.uniform(1.0, 2.2), s.r.uniform(.8, 1.9 if tall else 1.2); q = put(a, b)
        if q: cooler(s, *q, z, a, b, h); s.box('G_alu', (q[0] - .2, q[1] + b / 2, z + .3), (q[0] + .2, min(q[1] + b / 2 + s.r.uniform(1, 4), w / 2 - .5), z + .65), 1.5)
    for _ in range(int(s.r.integers(3, 8))): x, y = s.r.uniform(-d / 2 + 1, d / 2 - 1), s.r.uniform(-w / 2 + 1, w / 2 - 1); h = s.r.uniform(.4, 1.1); s.drum('G_alu', (x, y, z), .09, h, 10); s.drum('G_alu', (x, y, z + h), .16, .1, 10, r1=.05)
    if tall:  # a screen of fins round the machines, a mast with a red lamp
        a, b = d * .26, w * .28; h = 3.4; [s.box('G_steel', (i * a - .05, y - .06, z), (i * a + .05, y + .06, z + h)) for i in (-1, 1) for y in np.arange(-b, b + .1, .5)]; [s.box('G_steel', (x - .06, i * b - .05, z), (x + .06, i * b + .05, z + h)) for i in (-1, 1) for x in np.arange(-a, a + .1, .5)]; s.drum('G_white', (0, 0, z), .16, 7., 10); s.drum('G_white', (0, 0, z + 7), .07, 8., 8); s.box('G_redletter', (-.12, -.12, z + 15), (.12, .12, z + 15.3))
def house(seed, k, cols, deep, floors, style, sides=(0, 1), low=False):
    s = House(seed); F = FRONT[k]; cw = F['m'] * F['h'] / F['n']; m = {None: .55}.get(F['post'], .42); w, d = cols * cw + 2 * m, deep * cw + 2 * m; tower = floors > 13; g = 6.2 if tower else 4.5; H = g + floors * F['h']; brick = k if F['post'] is None else None
    s.box('Concrete', (-d / 2 - .12, -w / 2 - .12, -4), (d / 2 + .12, w / 2 + .12, .12), 2.6, 'z'); lobby(s, w, d, g, sides) if tower else shopfront(s, w, d, g, style, sides, brick); cuts = [(0, floors, 0)]
    if tower and floors > 20: a = int(floors * s.r.uniform(.6, .75)); cuts = [(0, a, 0), (a, floors, 1)]
    for f0, f1, back in cuts:
        cc, dd = cols - 4 * back, deep - 4 * back; ww, de = cc * cw + 2 * m, dd * cw + 2 * m; z = g + f0 * F['h']; top = g + f1 * F['h']
        for i, (o, r, n, L) in enumerate(SIDES(ww, de)): o, r, n = A(*o, z), A(*r, 0), A(*n, 0); s.front(k, o + r * m, r, n, cc if i < 2 else dd, f1 - f0, int(s.r.integers(F['n'])), int(s.r.integers(F['m'])))
        for i in (-1, 1):
            for j in (-1, 1):  # the corners
                x, y = i * de / 2, j * ww / 2
                if brick is None: s.box(F['post'], (x, y, z), (x - i * m, y - j * m, top), 2.6, 'zZ')
                else: T = F['m'] * F['h']; u = F['at'][0] / 1024; [s.quads(f'Front{k}', q, nn, [(u - e / T, 0), (u + e / T, 0), (u + e / T, -(top - z) / T), (u - e / T, -(top - z) / T)]) for e in (m / 2,) for q, nn in (([(x, y, z), (x, y - j * m, z), (x, y - j * m, top), (x, y, top)], (i, 0, 0)), ([(x, y, z), (x - i * m, y, z), (x - i * m, y, top), (x, y, top)], (0, j, 0)))]
        every = 1 if k == 0 and 0 else int(s.r.integers(4, 8)) if tower else 99
        for f in range(f0 + every, f1, every): zz = g + f * F['h']; [s.box('Concrete', A(*o, zz - .16) - A(*r, 0) * .12 - A(*n, 0) * .1, A(*o, zz + .16) + A(*r, 0) * (L + .12) + A(*n, 0) * .16, 2.6) for o, r, n, L in SIDES(ww, de)]
        roof(s, ww, de, top, tower, brick is not None)
        if tower and k in (0, 5, 7) and s.r.random() < .6: [s.box('G_steel', A(*o, z) + A(*r, 0) * (m + i * cw * 2 - .05), A(*o, top) + A(*r, 0) * (m + i * cw * 2 + .05) + A(*n, 0) * .38, 2., 'zZ') for o, r, n, L in SIDES(ww, de) for i in range(int((L - 2 * m) / cw / 2) + 1)]  # fins all the way up
    if brick is not None:  # lived in: stone sills, cooling boxes in the windows, balconies or iron stairs, a cornice
        a0, a1, b0, b1 = F['open']; h = F['h']; bal = style % 3 == 0; esc = style % 3 == 1; took = {int(c) for c in s.r.choice(cols, max(1, cols // 3), replace=False)} if bal else {cols // 2} if esc else set()
        for i, (o, r, n, L) in enumerate(SIDES(w, d)):
            o, r, n = A(*o, g), A(*r, 0), A(*n, 0); P = lambda u, z, e: o + r * u + A(0, 0, z) + n * e; at = lambda slot, u0, z0, e0, u1, z1, e1, **q: s.box(slot, P(u0, z0, e0), P(u1, z1, e1), **q)
            for c in range(cols if i < 2 else deep):
                for f in range(floors):
                    u = m + c * cw; z = f * h; at('Concrete', u + (a0 - .02) * cw, z + (1 - b1) * h - .11, -.3, u + (a1 + .02) * cw, z + (1 - b1) * h, .09, tile=2.)
                    if s.r.random() < .10 and not (i == 0 and c in took): x = u + cw * s.r.choice([.36, .64]); at('G_white', x - .3, z + (1 - b1) * h + .02, -.36, x + .3, z + (1 - b1) * h + .42, .24); at('G_dark', x - .25, z + (1 - b1) * h + .07, .24, x + .25, z + (1 - b1) * h + .37, .25)
                    if i == 0 and c in took and bal and f < floors: at('Concrete', u + .1, z + .02, -.1, u + cw - .1, z + .2, 1.35, tile=2.); [at('G_black', u + .13 + q * (cw - .29) / 22, z + .2, 1.27, u + .155 + q * (cw - .29) / 22, z + 1.2, 1.295) for q in range(23)]; [at('G_black', e, z + .2 + 0, 0, e + .03, z + 1.22, .03) or [at('G_black', e, z + .2, v, e + .025, z + 1.2, v + .025) for v in np.arange(.13, 1.27, .13)] for e in (u + .12, u + cw - .15)]; at('G_black', u + .1, z + 1.19, 1.255, u + cw - .1, z + 1.24, 1.315); [at('G_black', e, z + 1.19, 0, e + .05, z + 1.24, 1.3) for e in (u + .1, u + cw - .15)]
                    if i == 0 and c in took and esc:
                        zz = z + .75; q = (-1) ** f; [at('G_black', u + .05, zz, e, u + cw - .05, zz + .035, e + .05) for e in np.arange(.05, 1.05, .09)]; at('G_black', u + .05, zz - .06, .02, u + .1, zz, 1.05); at('G_black', u + cw - .1, zz - .06, .02, u + cw - .05, zz, 1.05); [at('G_black', u + .05, zz + e, 1.02, u + cw - .05, zz + e + .035, 1.05) for e in (.5, .95)]; [at('G_black', u + e, zz, 1.02, u + e + .035, zz + .95, 1.055) for e in np.linspace(.05, cw - .09, 5)]; [at('G_black', u + e, zz + .92, 0, u + e + .035, zz + .95, 1.05) for e in (.05, cw - .09)]
                        if f + 1 < floors: x0, x1 = (u + .5, u + cw - .7)[::int(q)]; [s.bar('G_black', P(x0, zz + .03, e), P(x1, zz + h, e), .05) for e in (.32, .86)]; [at('G_black', x0 + (x1 - x0) * t - .1, zz + h * t, .34, x0 + (x1 - x0) * t + .1, zz + h * t + .025, .84) for t in np.linspace(.06, .96, 13)]
            zz = floors * h; at('Concrete', -.1, zz - .5, -.1, L + .1, zz - .32, .16, tile=2.); [at('Concrete', u, zz - .32, -.05, u + .2, zz - .05, .3, tile=2.) for u in np.arange(.1, L - .2, .62)]; at('Concrete', -.32, zz - .05, -.1, L + .32, zz + .16, .42, tile=2.); s.bar('G_steel', P(L - .25, -g + .1, .1), P(L - .25, zz - .5, .1), .11)
    return s, w, d, H + 1.1

def houses():
    """name: how to make it. Low streets of brick, blocks of ten floors, towers of glass and stone."""
    H = {}; n = 0
    for k in (1, 2, 3):
        for cols, deep, floors in ((4, 4, 1), (5, 4, 2), (4, 5, 3), (7, 5, 3), (5, 5, 4), (6, 5, 5), (8, 6, 6), (6, 6, 8)): H[f'Low{k}_{cols}{deep}{floors}'] = (n, k, cols, deep, floors, n, (0, 1) if n % 2 else (0, 2, 3)); n += 1
    for k, sizes in {6: ((6, 6, 7), (8, 6, 10), (7, 7, 12)), 4: ((8, 8, 7), (11, 8, 11)), 0: ((10, 9, 6), (13, 10, 10)), 5: ((12, 11, 8), (15, 12, 12))}.items():
        for cols, deep, floors in sizes: H[f'Mid{k}_{floors}'] = (n, k, cols, deep, floors, n, (0, 1, 2, 3)); n += 1
    for k, sizes in {0: ((14, 13, 18), (16, 14, 27)), 4: ((12, 11, 17), (13, 12, 29)), 5: ((16, 16, 16), (18, 16, 24)), 6: ((8, 9, 19), (9, 9, 33)), 7: ((13, 13, 17), (14, 14, 25), (15, 14, 36))}.items():
        for cols, deep, floors in sizes: H[f'High{k}_{floors}'] = (n, k, cols, deep, floors, n, (0, 1, 2, 3)); n += 1
    return H
# ---- what stands on the pavements; the street is at +X of a lamp, and a traffic light looks at -X
def street_lamp(s):
    s.drum('Concrete', (0, 0, -.3), .22, .36, 16); s.drum('G_steel', (0, 0, .06), .17, .5, 16); s.drum('G_steel', (0, 0, .56), .095, 7.6, 16, r1=.055); q = [(.0, 8.1), (.25, 8.5), (.8, 8.78), (1.6, 8.9), (2.3, 8.92)]; [s.bar('G_steel', (a[0], 0, a[1]), (b[0], 0, b[1]), .07) for a, b in zip(q[:-1], q[1:])]; s.box('G_dark', (2.2, -.15, 8.84), (2.95, .15, 8.99)); s.box('G_warm', (2.35, -.12, 8.755), (2.9, .12, 8.842)); s.box('G_steel', (.13, -.09, .3), (.175, .09, .52))
def traffic_light(s, lit=0):
    s.drum('Concrete', (0, 0, -.3), .26, .38, 16); s.drum('G_dark', (0, 0, .08), .11, 6.2, 16, r1=.085); s.bar('G_dark', (0, 0, 5.9), (0, -5.2, 6.15), .11)
    def head(y, z, on):
        s.box('G_black', (-.16, y - .19, z - .56), (.10, y + .19, z + .56)); s.box('G_yellow', (-.02, y - .30, z - .68), (.0, y + .30, z + .68))
        for k, c in enumerate(('G_redletter', 'G_yellow', 'G_green')):
            zz = z + .34 - k * .34; s.box(c if k == on else 'G_dark', (-.175, y - .10, zz - .10), (-.158, y + .10, zz + .10)); s.box('G_black', (-.36, y - .14, zz + .125), (-.16, y + .14, zz + .14)); [s.box('G_black', (-.33, y + e * .14 - .008, zz - .02), (-.16, y + e * .14 + .008, zz + .14)) for e in (-1, 1)]
    head(-5.0, 5.75, lit); head(-2.9, 5.65, lit); head(-.02, 3.1, lit); s.box('G_white', (-.13, -.2, 2.0), (-.11, .2, 2.5)); s.box('G_steel', (-.15, -.06, 1.05), (-.09, .06, 1.2))
def planter(s):
    s.box('Concrete', (-.45, -.9, 0), (.45, .9, .62), 1.6); s.box('Concrete', (-.5, -.95, .5), (.5, .95, .64), 1.6); s.quads('Soil', [(-.4, -.85, .645), (.4, -.85, .645), (.4, .85, .645), (-.4, .85, .645)], (0, 0, 1), [(0, 0), (.8, 0), (.8, 1.7), (0, 1.7)])
def tunnel_lamp(s):
    # hangs under a tunnel's lining, along the road, the light below
    s.box('G_alu', (-1.25, -.16, -.13), (1.25, .16, 0)); s.box('Tube', (-1.18, -.11, -.142), (1.18, .11, -.128)); [s.box('G_steel', (x - .03, -.05, 0), (x + .03, .05, .35)) for x in (-.9, .9)]
def road_lamp(s):
    # stands outside the edge of a highway, its arm over the lanes at -Y
    s.box('G_steel', (-.24, -.24, -.9), (.24, .24, .05)); s.drum('G_steel', (0, 0, .05), .13, 10.6, 16, r1=.075); q = [(0, 10.6), (-.35, 11.05), (-1.1, 11.35), (-2.7, 11.5)]; [s.bar('G_steel', (0, a[0], a[1]), (0, b[0], b[1]), .085) for a, b in zip(q[:-1], q[1:])]; s.box('G_dark', (-.17, -3.35, 11.42), (.17, -2.6, 11.56)); s.box('Tube', (-.12, -3.28, 11.335), (.12, -2.67, 11.422))  # the glass hangs a little out of the head, or nobody sees from afar that it is lit
def rest_house(s):
    # the shop of a rest area: glass all along, a roof reaching far out with lamps under it, a lit name, and a paved terrace in front. It looks at -X; 36 wide, 14 deep.
    w, d, g = 36., 14., 4.6; f = -d / 2; s.box('Concrete', (f - .05, -w / 2 - .05, -3), (d / 2 + .05, w / 2 + .05, .15), 2.6, 'z'); s.box('Walk', (f - 6.4, -w / 2 - 5, -.6), (f, w / 2 + 5, .15), 2.6, 'z'); s.box('Kerb', (f - 6.55, -w / 2 - 5.15, -.6), (f - 6.4, w / 2 + 5.15, .15), 2.6, 'z')
    for x0, y0, x1, y1 in ((d / 2 - .3, -w / 2, d / 2, w / 2), (f, -w / 2, d / 2, -w / 2 + .3), (f, w / 2 - .3, d / 2, w / 2)): s.box('Board3', (x0, y0, .15), (x1, y1, g + .5), 2.6)
    b = w / 8
    for j in range(8):
        y0 = -w / 2 + j * b; door = j in (2, 5); low = .15 if door else .55; s.quads('Shop', [(f + .25, y0 + .2, low), (f + .25, y0 + b - .2, low), (f + .25, y0 + b - .2, 3.5), (f + .25, y0 + .2, 3.5)], (-1, 0, 0), [(j * 7, low - .15), (j * 7 + b - .4, low - .15), (j * 7 + b - .4, 3.35), (j * 7, 3.35)])
        s.box('G_dark', (f + .1, y0 - .2, .15), (f + .45, y0 + .2, g)); [s.box('G_alu', (f + .17, y - .03, low), (f + .27, y + .03, 3.5)) for y in np.linspace(y0 + .2, y0 + b - .2, 4)]; [s.box('G_alu', (f + .17, y0 + .2, z - .035), (f + .27, y0 + b - .2, z + .035)) for z in (low + .03, 2.45, 3.5)]
        if not door: s.box('Board5', (f + .12, y0 + .2, .15), (f + .4, y0 + b - .2, .55), 2.6)
        else: [s.box('G_steel', (f + .08, y0 + b / 2 + e * .12 - .015, .95), (f + .12, y0 + b / 2 + e * .12 + .015, 1.75)) for e in (-1, 1)]
    s.box('Board3', (f + .1, -w / 2, 3.5), (f + .45, w / 2, g + .5), 2.6); s.box('G_dark', (f - 3.4, -w / 2 - 1.2, g), (d / 2 + .3, w / 2 + 1.2, g + .16)); s.box('G_white', (f - 3.55, -w / 2 - 1.35, g - .06), (f - 3.4, w / 2 + 1.35, g + .5)); [s.box('G_white', (f - 3.4, e * (w / 2 + 1.275) - .075, g - .06), (d / 2 + .3, e * (w / 2 + 1.275) + .075, g + .5)) for e in (-1, 1)]; s.quads('Roof', [(f - 3.4, -w / 2 - 1.2, g + .17), (d / 2 + .3, -w / 2 - 1.2, g + .17), (d / 2 + .3, w / 2 + 1.2, g + .17), (f - 3.4, w / 2 + 1.2, g + .17)], (0, 0, 1), [(0, 0), (3, 0), (3, 6), (0, 6)])
    s.box('Tube', (f - 3.57, -w / 2 - 1.3, g - .02), (f - 3.55, w / 2 + 1.3, g + .04)); [s.box('Tube', (f - 2.4 + k * 1.5, y - .3, g - .02), (f - 2.25 + k * 1.5, y + .3, g + .002)) for y in np.arange(-w / 2 + 1.5, w / 2, 3.) for k in range(2)]; [s.box('G_steel', (f - 3.1, y - .08, .15), (f - 2.94, y + .08, g)) for y in np.linspace(-w / 2 - .6, w / 2 + .6, 5)]
    s.quads('LitRest', [(f - 3.62, -7.2, g + .30), (f - 3.62, 7.2, g + .30), (f - 3.62, 7.2, g + 2.10), (f - 3.62, -7.2, g + 2.10)], (-1, 0, 0), [(0, 1), (1, 1), (1, 0), (0, 0)]); s.box('G_dark', (f - 3.61, -7.3, g + .2), (f - 3.35, 7.3, g + 2.2)); [s.bar('G_steel', (f - 3.4, y, g + 1.9), (f - 1.4, y, g + .2), .08) for y in (-6, -2, 2, 6)]
    for x, y in ((1, -11), (3, -4), (1.5, 6), (3, 13)): s.box('G_alu', (x - .9, y - 1.1, g + .16), (x + .9, y + 1.1, g + 1.35)); s.drum('G_dark', (x, y, g + 1.35), .55, .08, 20)
def vending(s, k):
    # a drinks machine, its front at -X lit from behind
    s.box(('G_white', 'G_red', 'Board2')[k], (-.36, -.5, .04), (.38, .5, 1.86)); s.box('G_dark', (-.34, -.46, 0), (.36, .46, .05)); s.quads('Vend', [(-.372, -.48, .08), (-.372, .48, .08), (-.372, .48, 1.84), (-.372, -.48, 1.84)], (-1, 0, 0), [(k / 3 + 1 / 384, 1), ((k + 1) / 3 - 1 / 384, 1), ((k + 1) / 3 - 1 / 384, 0), (k / 3 + 1 / 384, 0)])
def lot_lamp(s):
    # ten metres high, an arm to each side
    s.drum('Concrete', (0, 0, -.5), .38, 1.35, 20); s.drum('G_steel', (0, 0, .85), .12, 9.2, 16, r1=.075)
    for e in (-1, 1): s.bar('G_steel', (0, 0, 9.9), (0, e * 1.6, 10.15), .07); s.box('G_dark', (-.18, e * 1.5, 10.08), (.18, e * 2.3, 10.22)); s.box('Tube', (-.14, e * 1.56, 10.066), (.14, e * 2.24, 10.082))
def pad_rail(s):
    # four metres of guard rail, seen from -X
    p = [(.10, .50), (.03, .52), (.02, .58), (.08, .64), (.08, .68), (.02, .74), (.03, .80), (.10, .82)]
    for (x0, z0), (x1, z1) in zip(p[:-1], p[1:]): n = A(-(z1 - z0), 0, x1 - x0); n /= np.linalg.norm(n); [s.quads('G_steel', [(x0, -2.03, z0), (x0, 2.03, z0), (x1, 2.03, z1), (x1, -2.03, z1)], n * e, [(0, z0), (4, z0), (4, z1), (0, z1)]) for e in (1, -1)]
    [s.box('G_steel', (.12, y - .06, -.7), (.26, y + .06, .80)) for y in (-1, 1)]
THINGS = dict(RestHouse=rest_house, Vending0=lambda s: vending(s, 0), Vending1=lambda s: vending(s, 1), Vending2=lambda s: vending(s, 2), LotLamp=lot_lamp, PadRail=pad_rail, TunnelLamp=tunnel_lamp, RoadLamp=road_lamp, StreetLamp=street_lamp, TrafficLight=traffic_light, TrafficGo=lambda s: traffic_light(s, 2), Planter=planter)
def pictures():
    r = open(KIT, 'rb').read(); r = gzip.decompress(r) if r[:2] == b'\x1f\x8b' else r; n = struct.unpack('<I', r[:4])[0]; d = json.loads(r[4:4 + n]); b = r[4 + n:]
    def pic(name): a = d['images'][d['names'][name]]; return Image.open(io.BytesIO(b[a[0]:a[0] + a[1]])).convert('RGB')
    for k in range(8):
        c, m, nn = pic(f'front{k}c'), np.asarray(pic(f'front{k}m')), np.asarray(pic(f'front{k}n')); paint(c.convert('RGBA'), f'{OUT}/T_Front{k}_C.png'); paint(Image.fromarray(np.dstack([nn[..., 0], nn[..., 1], m[..., 1], m[..., 2]]).astype('u1'), 'RGBA'), f'{OUT}/T_Front{k}_M.png')
    W, H = 2048, 1365; I = Image.new('RGB', (W, H)); g = ImageDraw.Draw(I); rng = np.random.default_rng(3); ink = [((180, 24, 30), (255, 250, 240)), ((18, 60, 110), (255, 255, 255)), ((24, 24, 26), (255, 205, 90)), ((236, 230, 214), (120, 24, 20)), ((20, 92, 60), (250, 246, 230)), ((235, 170, 30), (30, 24, 20)), ((40, 34, 46), (120, 230, 255)), ((250, 250, 248), (24, 60, 120))]; faces = ['ariblk.ttf', 'georgiab.ttf', 'BRUSHSCI.TTF', 'rockb.ttf', 'impact.ttf', 'framd.ttf', 'COOPBL.TTF', 'arialbd.ttf']
    for t, word in enumerate(SHOPS):  # sixteen shop signs, two across and eight down, each six times as wide as high
        x, y = t % 2 * 1024, t // 2 * H / 8; bg, fg = ink[t % 8 if t < 8 else (t * 3 + 1) % 8]; g.rectangle((x, y, x + 1024, y + H / 8), fill=bg); f = next(p for p in (f'C:/Windows/Fonts/{faces[(t * 5) % 8]}', 'C:/Windows/Fonts/arialbd.ttf', '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf') if os.path.exists(p)); z = 130; word = word.title() if 'BRUSH' in f else word
        while g.textlength(word, ImageFont.truetype(f, z)) > 880: z -= 4
        g.text((x + 512, y + H / 16), word, font=ImageFont.truetype(f, z), fill=fg, anchor='mm'); g.rectangle((x + 10, y + 10, x + 1014, y + H / 8 - 10), outline=fg, width=4)
    paint(I.convert('RGBA'), f'{OUT}/T_LitShops_C.png')
    I = Image.new('RGB', (2048, 256), (12, 60, 74)); g = ImageDraw.Draw(I); F = lambda p, z: ImageFont.truetype(next(q for q in (f'C:/Windows/Fonts/{p}', 'C:/Windows/Fonts/arialbd.ttf', '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf') if os.path.exists(q)), z); g.text((1080, 92), 'BAYSIDE REST AREA', font=F('framd.ttf', 138), fill=(250, 252, 250), anchor='mm'); g.text((1080, 205), '湾 岸 パ ー キ ン グ エ リ ア', font=F('YuGothB.ttc', 62), fill=(150, 226, 232), anchor='mm'); g.ellipse((60, 28, 260, 228), fill=(240, 246, 244)); g.text((160, 128), 'P', font=F('ariblk.ttf', 168), fill=(12, 60, 74), anchor='mm'); paint(I.convert('RGBA'), f'{OUT}/T_LitRest_C.png')
    I = Image.new('RGB', (1536, 940)); g = ImageDraw.Draw(I); hue = [(206, 28, 34), (24, 84, 170), (30, 130, 70), (240, 180, 30), (245, 245, 240), (90, 48, 26), (238, 110, 28), (20, 24, 30), (120, 190, 220)]
    for k, back in enumerate(((226, 236, 240), (188, 24, 28), (20, 52, 120))):
        x = k * 512; g.rectangle((x, 0, x + 512, 940), fill=back); g.rounded_rectangle((x + 22, 20, x + 490, 610), 10, fill=(238, 244, 246), outline=(40, 44, 48), width=6)
        for r_ in range(3):
            y = 40 + r_ * 190
            for c in range(8):  # cans and bottles over their buttons and prices
                u = x + 40 + c * 55; q = hue[int(rng.integers(9))]; tall = (r_ + c // 4) % 2; top = y + (4 if tall else 38); g.rounded_rectangle((u, top + (24 if tall else 0), u + 40, y + 138), 7, fill=q); g.rectangle((u + 12, top, u + 28, top + 26), fill=(230, 230, 230)) if tall else g.rectangle((u + 3, top, u + 37, top + 6), fill=(200, 204, 208)); g.rectangle((u + 4, y + 74, u + 36, y + 104), fill=hue[int(rng.integers(9))]); g.rectangle((u + 6, y + 46, u + 12, y + 134), fill=tuple(min(255, v + 60) for v in q)); g.rectangle((u + 2, y + 146, u + 38, y + 158), fill=(250, 250, 250)); g.rounded_rectangle((u + 6, y + 162, u + 34, y + 176), 4, fill=(60, 180, 235) if c % 3 else (230, 60, 50))
        g.rounded_rectangle((x + 60, 800, x + 452, 900), 8, fill=(22, 24, 26)); g.rounded_rectangle((x + 390, 640, x + 470, 760), 6, fill=(170, 176, 180)); g.rectangle((x + 402, 654, x + 458, 672), fill=(24, 60, 30)); g.rectangle((x + 422, 690, x + 438, 742), fill=(30, 30, 32)); g.text((x + 210, 700), ('DRINKS', 'COLD  HOT', 'MOUNTAIN')[k], font=F('ariblk.ttf', 46), fill=(20, 90, 150) if not k else (250, 250, 250), anchor='mm')
    paint(I.convert('RGBA'), f'{OUT}/T_Vend_C.png')
if __name__ == '__main__':
    if not only: pictures()
    listed = {x['file']: x for x in json.load(open(f'{OUT}/city.json'))['models']} if os.path.exists(f'{OUT}/city.json') and only else {}; bad = 0
    for name, how in houses().items():
        if only and not any(name.startswith(o) for o in only): continue
        s, w, d, h = house(*how); x, tris, wrong = s.save('City_' + name); listed[x['file']] = dict(**x, w=round(w, 2), d=round(d, 2), h=round(h, 1), floors=how[4]); bad += wrong > .001; print(f'{name}: {w:.1f} wide, {d:.1f} deep, {h:.1f} high, {tris:,} triangles, {100 * wrong:.2f}% wrong', flush=True)
    things = []
    for i, (name, make) in enumerate(THINGS.items()): s = House(900 + i); make(s); x, tris, wrong = s.save('Town_' + name); things.append(x); bad += wrong > .001; print(f'{name}: {tris:,} triangles, {100 * wrong:.2f}% wrong')
    json.dump(dict(models=list(listed.values()), things=things), open(f'{OUT}/city.json', 'w'), indent=1); sys.exit(1 if bad else 0)
