"""Builds what stands at the other eight stops: three gas stations of log, stone and timber, piers and boats, a boathouse, a log arch, a boardwalk, a cabin and an old sawmill. The shop's insides, the pumps and their pictures come from the browser game's station.
    python tools/unreal/more_parts.py unreal/Import/Props unreal/Import/StopParts [name ...]        (after stop_parts.py, whose tools and surfaces it uses)
A station's things face the road at -X; everything else faces X. Metres, Z up, 0 on the ground."""
import gzip, io
from stop_parts import *
from stop_parts import build
HERE = os.path.dirname(os.path.abspath(__file__)); raw = gzip.decompress(open(f'{HERE}/../../src/scenery/canyon/station.bin', 'rb').read()); n_ = struct.unpack('<I', raw[:4])[0]; GAS = json.loads(raw[4:4 + n_]); BLOB = raw[4 + n_:]; X1, Y1, Z1 = V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1)

def cut(P, N, U, T, y):
    """What lies between -y and y, triangles that reach over it cut off clean."""
    for s in (-1, 1):
        d = s * P[:, 1] - y; o = d[T] > 1e-6; T_, more = [T[~o.any(1)]], [[], [], [], 0]; n = len(P)
        for t, w in zip(T[o.any(1) & ~o.all(1)], o[o.any(1) & ~o.all(1)]):
            q = []
            for a, b in ((0, 1), (1, 2), (2, 0)):
                if not w[a]: q.append(t[a])
                if w[a] != w[b]: f = d[t[a]] / (d[t[a]] - d[t[b]]); [more[i].append(v[t[a]] + (v[t[b]] - v[t[a]]) * f) for i, v in enumerate((P, N, U))]; q.append(n + more[3]); more[3] += 1
            T_.append(np.array([(q[0], q[i], q[i + 1]) for i in range(1, len(q) - 1)], T.dtype))
        T = np.concatenate(T_)
        if more[3]: P, N, U = (np.concatenate([v, np.array(m)]) for v, m in zip((P, N, U), more))
    return P, N, U, T
def station(k, group, keep, wide=None, clip=()):
    """Parts of the browser game's station. keep(material, middles of the triangles) says which; wide: cut off so far to each side, for the materials in clip."""
    for p in GAS['parts']:
        if p['group'] != group: continue
        n, at = p['verts'], lambda key, t, w: np.frombuffer(BLOB, t, n * w, p[key]).reshape(n, w); P = at('pos', '<u2', 4)[:, :3] / 65535 * p['size'] + p['lo']; N = at('nor', 'i1', 4)[:, :3] / 127.; U = at('uv', '<f4', 2); T = np.frombuffer(BLOB, '<u4' if p['wide'] else '<u2', p['tris'] * 3, p['idx']).reshape(-1, 3).astype('i4')
        P, N = P[:, [0, 2, 1]], N[:, [0, 2, 1]]; w = keep(p['mat'], P[T].mean(1)); T = T[w] if np.ndim(w) else T[:len(T) * bool(w)]
        if not len(T): continue
        if wide and p['mat'] in (*clip, 'slab', 'red'): P, N, U, T = cut(P, N, U, T, wide if p['mat'] in clip else wide + .95)
        if not len(T): continue
        f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); T = T if (f * N[T[:, 0]]).sum() < 0 else T[:, ::-1]; used, T = np.unique(T, return_inverse=True); k.add('Glass' if p['mat'] == 'pane' else 'G_' + p['mat'], P[used], N[used], U[used], T.reshape(-1, 3))
def frame(k, **d): return k.at(**d)
def rod(k, slot, a, b, r, r1=None, sides=16): k.log(slot, a, b, r, r1, sides, 0.)
def corrugated(k, slot, a, b, c, wide=.86, long=2.6, gone=0.):
    """Sheets of corrugated iron over the sheet a, a+b, a+c: the waves lie across b, the sheets lap over one another going up c, none quite straight."""
    a, b, c = (np.asarray(v, 'f8') for v in (a, b, c)); L, H = np.linalg.norm(b), np.linalg.norm(c); x, y = b / L, c / H; z = np.cross(x, y); z = z if z[2] > 0 or abs(z[2]) < 1e-6 else -z; nu = int(np.ceil(L / wide)); nv = int(np.ceil(H / long)); pitch = .0762
    for j in range(nv):
        for i in range(nu):
            if k.r.random() < gone: continue
            u = np.linspace(i * L / nu - .03, (i + 1) * L / nu + .03, int(wide / pitch * 6) + 1); lo, hi = max(0, j * H / nv - .16), (j + 1) * H / nv; tilt, up = k.r.normal(0, .004), k.r.uniform(0, .006); S = np.sin(u / pitch * 2 * np.pi); C_ = np.cos(u / pitch * 2 * np.pi) * .009 * 2 * np.pi / pitch; off = k.r.random(2) * 9
            for sg, slip in ((1, 0.), (-1, -.003)):
                P, N, U = [], [], []
                for v, l in ((lo, .012), (hi, 0.)):
                    P.append(a + np.outer(u, x) + y * v + np.outer(S * .009 + l + up + slip + tilt * (u - u.mean()), z)); q = z - np.outer(C_, x); N.append(q / np.linalg.norm(q, axis=1, keepdims=True) * sg); U.append(np.c_[u + off[0], np.full(len(u), v + off[1])])
                P, N, m = np.concatenate(P), np.concatenate(N), len(u); q = np.arange(m - 1); T = np.r_[np.c_[q, q + 1, q + m + 1], np.c_[q, q + m + 1, q + m]]; f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); k.add(slot, P, N, np.concatenate(U), T if (f * N[T[:, 0]]).sum() < 0 else T[:, ::-1])
def seamed(k, slot, a, b, c, wide=.42):
    """A roof of long metal panels with standing seams."""
    a, b, c = (np.asarray(v, 'f8') for v in (a, b, c)); L, H = np.linalg.norm(b), np.linalg.norm(c); x, y = b / L, c / H; z = np.cross(x, y); z = z if z[2] > 0 else -z; n = max(1, round(L / wide)); w = L / n
    for i in range(n): m = a + x * (i + .5) * w + c / 2 + z * k.r.uniform(0, .002); k.box(slot, m, (w / 2 - .001, H / 2, .004), (x, y, np.cross(x, y)), .001); k.box(slot, a + x * i * w + c / 2 + z * .018, (.011, H / 2, .02), (x, y, np.cross(x, y)), .003)
    k.box(slot, a + b + c / 2 + z * .018, (.011, H / 2, .02), (x, y, np.cross(x, y)), .003)
def roof(k, kind, half, front, ridge, back, rafters=1.2, soffit=True, gone=0.):
    """A roof with its ridge along Y, half its length to both ends; front, ridge and back are (x, z)."""
    for (ex, ez) in (front, back):
        a, b = V3(ex, -half, ez), V3(0, 2 * half, 0); c = V3(ridge[0] - ex, 0, ridge[1] - ez); up = unit(c); out = unit(V3(-c[2], 0, c[0]) * (1 if c[0] > 0 else -1)); n = int(2 * half / rafters)
        for y in np.linspace(-half + .1, half - .1, n + 1): k.beam('Rough', V3(ex, y, ez) - out * .1, V3(ridge[0], y, ridge[1]) - out * .1, .07, .17, out)
        if soffit: k.boards('Planks', a, b, c, .15, .02)
        q = out * .03
        if kind == 'Shakes': k.shakes(a + q, a + b + q, a + b + c + q, a + c + q)
        elif kind == 'Metal': seamed(k, 'G_roof', a + q - up * .05, b, c + up * .05)
        else: corrugated(k, 'Rust', a + q * 1.6 - up * .05, b, c + up * .05, gone=gone)
        k.beam('Rough', a - out * .06, a + b - out * .06, .035, .2, out); [k.beam('Rough', V3(ex, y, ez) + out * .01, V3(ridge[0], y, ridge[1]) + out * .01, .04, .26, out) for y in (-half - .02, half + .02)]
    r = V3(ridge[0], 0, ridge[1])
    if kind == 'Shakes':
        for y in np.arange(-half, half, .2): [k.box('Shakes', r + V3(sg * .07, y + .12, .075), (.085, .21, .009), (unit(V3(sg, 0, -.5)), Y1, np.cross(unit(V3(sg, 0, -.5)), Y1)), .003) for sg in (-1, 1)]
    else: [k.box('G_roof' if kind == 'Metal' else 'Rust', r + V3(sg * .1, 0, .06), (.13, half + .03, .003), (unit(V3(sg, 0, -.5)), Y1, np.cross(unit(V3(sg, 0, -.5)), Y1)), .001) for sg in (-1, 1)]
def gable(k, y, out, xs, base, top, ridge, slot='Brown'):
    """The three-cornered end of a house: upright boards with strips over their joints. xs: from, to; its wall top at `base`, the roof line falling from the ridge (x, z)."""
    w = .19; n = int((xs[1] - xs[0]) / w); w = (xs[1] - xs[0]) / n
    for i in range(n):
        x = xs[0] + (i + .5) * w; f = (x - xs[0]) / (ridge[0] - xs[0]) if x < ridge[0] else (xs[1] - x) / (xs[1] - ridge[0]); z = top + (ridge[1] - top) * f - .1
        if z - base > .05: k.box(slot, (x, y, (base + z) / 2), (w / 2 - .003, .014, (z - base) / 2), None, .003); k.box(slot, (x - w / 2, y + out * .02, (base + z) / 2 - .02), (.022, .012, (z - base) / 2 - .02), None, .003)
def logwall(k, a, b, h, r=.14, z0=0., holes=(), over=.34, lift=0.):
    """Logs laid on one another from a to b with their ends past the corners and mortar between them. holes: (from, to, low, high) along the wall."""
    a, b = V3(*a, 0), V3(*b, 0); L = np.linalg.norm(b - a); x = (b - a) / L; y = V3(-x[1], x[0], 0); z = z0 + r * .9 + lift; step = r * 1.78
    while z < z0 + h:
        cuts = [(-over - k.r.random() * .08, L + over + k.r.random() * .08)]
        for p, q, lo, hi in holes: cuts = [s for u, v in cuts for s in ([(u, v)] if not lo < z < hi or q <= u or p >= v else [(u, p), (q, v)]) if s[1] - s[0] > .1]
        for u, v in cuts: k.log('Log', a + x * u + Z1 * z, a + x * v + Z1 * z, r * k.r.uniform(.95, 1.05), None, 18)
        z += step
    spans = [(0, L, z0, z0 + h)]
    for p, q, lo, hi in holes: spans = [s for u, v, l, t in spans for s in ([(u, v, l, t)] if q <= u or p >= v else [(u, p, l, t), (q, v, l, t), (p, q, l, max(l, lo)), (p, q, min(t, hi), t)]) if s[1] - s[0] > .02 and s[3] - s[2] > .02]
    for u, v, l, t in spans: k.box('G_mortar', a + x * (u + v) / 2 + Z1 * (l + t) / 2, ((v - u) / 2, r * .62, (t - l) / 2), (x, y, Z1), .002)
def window(k, at, out, w, h, bars=1):
    """A window on a wall: frame, panes, a sill, and a dark room behind it."""
    at = V3(*at); out = V3(*out); x = V3(-out[1], out[0], 0); lo = at - Z1 * h / 2
    for s in (-1, 1): k.beam('Planks', lo + x * s * w / 2, lo + x * s * w / 2 + Z1 * h, .1, .11, out); k.beam('Planks', at + x * -w / 2 + Z1 * s * h / 2, at + x * w / 2 + Z1 * s * h / 2, .13 if s < 0 else .11, .1)
    for i in range(1, bars + 1): k.beam('Planks', lo + x * (w * i / (bars + 1) - w / 2), lo + x * (w * i / (bars + 1) - w / 2) + Z1 * h, .035, .04, out)
    k.beam('Planks', at - x * w / 2, at + x * w / 2, .04, .035); k.pane(lo - x * w / 2 + out * .01, x * w, Z1 * h) if np.dot(np.cross(x, Z1), out) > 0 else k.pane(lo + x * w / 2 + out * .01, -x * w, Z1 * h); k.box('G_lamplit', at - out * .1, (w / 2, .01, h / 2), (x, out, Z1), .001)
def door(k, at, out, w=.95, h=2.05):
    at, out = V3(*at), V3(*out); x = V3(-out[1], out[0], 0); k.boards('Brown', at - x * w / 2 + Z1 * .03, Z1 * h, x * w, .16, .04); [k.beam('Brown', at - x * w * .45 + Z1 * z + out * .035, at + x * w * .45 + Z1 * z + out * .035, .025, .13) for z in (.35, h - .3)]; [k.beam('Planks', at + x * s * (w / 2 + .06), at + x * s * (w / 2 + .06) + Z1 * (h + .1), .11, .12, out) for s in (-1, 1)]; k.beam('Planks', at - x * (w / 2 + .12) + Z1 * (h + .1), at + x * (w / 2 + .12) + Z1 * (h + .1), .13, .12); rod(k, 'Rust', at + x * w * .38 + out * .06 + Z1 * .95, at + x * w * .38 + out * .06 + Z1 * 1.15, .013)
def lantern(k, at, s=1.):  # a black iron lantern with a warm pane, hanging from `at`
    at = V3(*at); rod(k, 'G_black', at, at - Z1 * .1 * s, .008, None, 8); k.box('G_black', at - Z1 * .13 * s, (.1 * s, .1 * s, .018 * s), None, .006); k.box('G_warm', at - Z1 * .27 * s, (.062 * s, .062 * s, .11 * s), None, .01); k.box('G_black', at - Z1 * .4 * s, (.085 * s, .085 * s, .012 * s), None, .004); [k.beam('G_black', at + V3(i, j, -.13) * s, at + V3(i, j, -.4) * s, .012 * s, .012 * s, X1, .001, 0) for i in (-.078, .078) for j in (-.078, .078)]
def board(k, name, at, out, w, h):
    """A picture on a wall."""
    at, out = V3(*at), V3(*out); x = V3(-out[1], out[0], 0); lo = at - Z1 * h / 2; k.add(name, [lo + x * w / 2, lo - x * w / 2, lo - x * w / 2 + Z1 * h, lo + x * w / 2 + Z1 * h], [out] * 4, [(0, 1), (1, 1), (1, 0), (0, 0)], [(0, 1, 2), (0, 2, 3)])
def hung(k, name, at, out, w=3.6):  # a routed name board with its frame, on a wall or under a beam
    at, out = V3(*at), V3(*out); x = V3(-out[1], out[0], 0); h = w * 840 / 2048; k.box('Rough', at, (w / 2 + .05, .04, h / 2 + .05), (x, out, Z1), .012); board(k, name, at + out * .042, out, w, h)

# ---- the gas stations
INS = ('inwhite', 'indark', 'goods', 'lit', 'tiles', 'inwall', 'cool', 'blue', 'CashRegister_01')  # what is inside
def shop(k, half, walls, cover, name):
    """The shop with its ridge along the road: the insides, windows and stone are the browser game's, its walls, porch and roof are new. half: 11 for the whole of it, 7.25 for the small one."""
    X, B, top, ridge, slope = -4.75, 4.75, 3.95, 6.35, .505; whole = half > 10; drop = {'plaster', 'pink', 'cyan', 'dark', 'sheet', 'security_camera_01', 'goods'}  # goods: real ones stand there, fill_shops.py
    def keep(m, C):
        # What moves is built apart (SlideLeaf, CoolerDoor), the beer stands there bottle for bottle, and the small shop has a counter of its own size.
        x, y, z = C.T; slides = (m in ('alu', 'pane')) & (np.abs(y) < .665) & (x > -4.83) & (x < -4.71) & (z < 2.62); cools = ((m in ('alu', 'pane')) & (x > 2.6)); long = (not whole) & (m in ('inwhite', 'indark')) & (x < -2) & (y < -4.7) & (z < 1.14)
        ok = np.abs(C[:, 1]) < half - (0 if m in ('stone', 'slab', 'alu', 'pane') else .3) if whole or m not in INS else np.ones(len(C), bool); ok &= ~(slides | cools | long); ok &= C[:, 2] < (3.1 if m in ('alu', 'black', 'slab', 'glow', 'stone') else 3.45); return ok & (m not in drop) & ~((m in ('alu', 'black', 'glow')) & (C[:, 0] < X - .3) & (C[:, 2] > 2.6)) & ~((m == 'slab') & (C[:, 0] < X - .5) & (C[:, 2] < .3))
    station(k, 'shop', keep, None if whole else half - .29, INS); k.box('Stone', (X - 1.15, 0, .02), (1.35, half + .7, .15), None, .02); k.boards('Deck', (X - 2.45, -half - .65, .165), (0, 2 * half + 1.3, 0), (2.45, 0, 0), .145, .03)
    if not whole: [k.box('G_inwall', (-.9, s * (half - .24), 1.75), (3.75, .03, 1.65), None, .001) for s in (-1, 1)]; e = half - .29; k.box('G_indark', (-2.6, -(e + 4.9) / 2, .62), (.35, (e - 4.9) / 2, .46), None, .003); k.box('G_inwhite', (-2.6, -(e + 4.8) / 2, 1.10), (.41, (e - 4.8) / 2, .02), None, .004)
    behind(k, half)
    for s in (-1, 1):  # the ends
        y = s * (half + .02)
        if walls == 'log': logwall(k, (X + .1, y), (B, y), top - .2, z0=.62); k.stones([(X, y, -.3), (B, y, -.3)], .95, .42); gable(k, y, s, (X, B), top + .3, top + .35, (0, ridge))
        else: gable(k, y, s, (X, B), .55, top + .35, (0, ridge), 'Green' if walls == 'green' else 'White'); k.stones([(X, y, -.3), (B, y, -.3)], .85, .3)
        k.box('G_mortar', (0, y - s * .1, 2.2), (B - .02, .05, 2.1), None, .002); window(k, (1.6, y + s * (.15 if walls == 'log' else .03), 1.9), (0, s, 0), 1.3, 1.2)
        for x, z in ((-2.35, 5.05), (0, 5.05), (2.35, 5.05)): k.beam('Rough', (x, y + s * .06, top + .4), (x, y + s * .06, top + .35 + (ridge - top - .35) * (1 - abs(x) / B)), .12, .1, Y1)
        k.beam('Rough', (X, y + s * .06, top + .28), (B, y + s * .06, top + .28), .12, .2)
    if walls == 'log': logwall(k, (B, -half), (B, half), top - .2, z0=.62, lift=.12)
    else: k.boards('Green' if walls == 'green' else 'White', (B, -half, .3), (0, 2 * half, 0), (0, 0, top), .16, .025)
    k.box('G_mortar', (B - .08, 0, 2.2), (.05, half, 2.1), None, .002); k.boards('Brown' if walls == 'log' else 'Green' if walls == 'green' else 'White', (X - .02, -half, 3.08), (0, 2 * half, 0), (0, 0, top - 2.9), .15, .03); k.box('G_mortar', (X + .1, 0, 3.6), (.05, half, .55), None, .002); k.boards('Planks', (X - 2.3, -half - .5, 3.05), (0, 2 * half + 1, 0), (2.35, 0, .28), .15, .02)
    ex = X - 2.65; roof(k, cover, half + .75, (ex, ridge + .12 + ex * slope), (0, ridge + .12), (B + .75, ridge + .12 - (B + .75) * slope), 1.1, soffit=False); posts = [y for y in (-10.6, -7.0, -3.3, 3.3, 7.0, 10.6) if abs(y) < half]; px = X - 2.15; pz = 2.86
    for y in posts:
        k.stones([(px, y - .29, .0), (px, y + .29, .0)], .78, .56); k.log('Log', (px, y, .8), (px, y, pz), .135, .125)
        for s in (-1, 1): k.beam('Rough', (px, y + s * .06, pz - .62), (px, y + s * .62, pz), .09, .1, X1)
        k.log('Log', (px, y, pz + .03), (X, y, pz + .33), .1, .1)
    k.log('Log', (px, -half - .75, pz + .1), (px, half + .75, pz + .1), .14, .13); [lantern(k, (px + .5, (a + b) / 2, 3.02)) for a, b in zip(posts, posts[1:])]
    with k.at(ex + .55, 0, 0):  # the gable over the door that carries the name
        W, zt = 2.7, 5.35; [k.log('Log', (0, s * W, 3.0), (0, s * W, 3.35), .12) for s in (-1, 1)]; k.log('Log', (0, -W - .35, 3.42), (0, W + .35, 3.42), .13); k.boards('Brown', (.02, -W, 3.5), (0, 0, zt - 3.5), (0, 2 * W, 0), .16, .03, .004, lambda m: (0, (zt - 3.55) * (1 - abs(m - W) / W)))
        for s in (-1, 1):
            a, r = V3(-.45, s * (W + .55), 3.28), V3(-.45, 0, zt + .14); run = V3(4.1, 0, 0); up = r - a; q = unit(np.cross(X1, up)) * (1 if np.cross(X1, up)[2] > 0 else -1) * .03; k.boards('Planks', a, run, up, .15, .02)
            if cover == 'Shakes': k.shakes(a + q, a + run + q, r + run + q, r + q)
            elif cover == 'Metal': seamed(k, 'G_roof', a + q, run, up)
            else: corrugated(k, 'Rust', a + q * 1.6, run, up)
            k.beam('Rough', a, r, .045, .26, unit(np.cross(X1, up)))
        for y in np.arange(-.4, 3.6, .2): [k.box('Shakes' if cover == 'Shakes' else 'G_roof' if cover == 'Metal' else 'Rust', (y, s * .07, zt + .22), (.21, .09, .009), (X1, unit(V3(0, s, -.7)), np.cross(X1, unit(V3(0, s, -.7)))), .003) for s in (-1, 1)]
        hung(k, name, (-.06, 0, 4.06), (-1, 0, 0), 2.5)
        for y in (-.8, .8): rod(k, 'G_black', (-.02, y, 4.85), (-.55, y, 4.92), .014, None, 10); rod(k, 'G_black', (-.55, y, 4.95), (-.5, y, 4.8), .05, .13, 20); rod(k, 'G_warm', (-.502, y, 4.812), (-.5, y, 4.798), .11, .11, 20)
    if walls == 'log' or walls == 'green':  # the chimney
        c = 6.9 if walls == 'log' else 6.7; y = half + .62; k.stones([(1.9 + 1.5, y, -.3), (1.9 + 2.65, y, -.3)], 3.2, .85, cap=False); k.stones([(3.55, y, 2.88), (4.4, y, 2.88)], c - 2.9, .62); rod(k, 'Rust', (3.97, y, c), (3.97, y, c + .5), .13)
def packs(k, x, y0, y1, z, rows, seed):
    """Cigarettes in their sorts, row over row, each a little out of line. Their front looks at -X."""
    r = np.random.default_rng(seed)
    for i in range(rows):
        y = y0; z_ = z + i * .165; sort = r.integers(6); k.box('G_inwhite', (x + .05, (y0 + y1) / 2, z_ - .006), (.062, (y1 - y0) / 2, .004), None, .001); k.box('G_lit', (x - .012, (y0 + y1) / 2, z_ - .012), (.002, (y1 - y0) / 2, .012), None, .0005)
        while y < y1 - .056:
            for _ in range(int(r.integers(3, 7))):
                if y > y1 - .056: break
                if r.random() < .06: y += .0585; continue
                d = r.normal() * .004; a, b, o = V3(x + d, y, z_), V3(0, .0555, 0), V3(.022, 0, 0); u0, u1 = (sort + .004) / 6, (sort + .996) / 6; k.add('G_packs', [a, a + b, a + b + Z1 * .088, a + Z1 * .088], [-X1] * 4, [(u0, 1), (u1, 1), (u1, 0), (u0, 0)], [(0, 1, 2), (0, 2, 3)])
                for p, q, n in ((a + Z1 * .088, b, Z1), (a, Z1 * .088, -Y1), (a + b, Z1 * .088, Y1)): P = [p, p + q, p + q + o, p + o]; f = np.cross(P[1] - P[0], P[2] - P[0]); T = [(0, 1, 2), (0, 2, 3)] if f @ n < 0 else [(0, 2, 1), (0, 3, 2)]; k.add('G_packs', P, [n] * 4, [(u0 + .01, .05)] * 4, T)
                y += .0585
            sort = (sort + r.integers(1, 6)) % 6
def behind(k, half):
    """What stands behind the counter: a cabinet with cigarettes over it, a little gate, and in the large shops a coffee corner along the end wall."""
    k.box('G_inwall', (-.95, 0, 3.36), (3.75, half - .2, .03), None, .001); [k.box('G_inwhite', (x, 0, 3.325), (.011, half - .22, .006), None, .001) for x in np.arange(-4.5, 2.8, .61)]; [k.box('G_inwhite', (-.95, y, 3.324), (3.7, .011, .005), None, .001) for y in np.arange(-half + .4, half - .3, .61)]  # tiles hung in a grid
    e = half - .29 if half < 10 else 10.2; m, h = -(e + 5.0) / 2, (e - 5.0) / 2; k.box('Brown', (-.79, m, .60), (.22, h, .44), None, .004); k.box('G_inwhite', (-.80, m, 1.055), (.25, h + .01, .018), None, .004); k.box('G_indark', (-.60, m, 1.62), (.03, h, .55), None, .002); [k.box('G_indark', (-.72, m + s * h, 1.62), (.12, .012, .55), None, .002) for s in (-1, 1)]; k.box('G_indark', (-.72, m, 2.18), (.13, h, .035), None, .002)
    packs(k, -.80, -e + .03, -5.03, 1.17, 6, 7 if half > 10 else 8); board(k, 'LitTobacco', (-.862, m, 2.36), (-1, 0, 0), min(2.6, 2 * h), .26); k.box('G_indark', (-.80, m, 2.36), (.055, min(1.3, h) + .03, .16), None, .003); k.box('Brown', (-1.60, -4.98, .72), (.57, .02, .40), None, .004); [k.box('G_alu', (-1.04, -4.985, z), (.015, .026, .03), None, .003) for z in (.5, .95)]
    if half < 10: return
    y = -10.42; k.box('Brown', (1.0, y, .60), (1.38, .30, .44), None, .004); k.box('G_inwhite', (1.0, y + .01, 1.06), (1.41, .33, .02), None, .005)
    for i in range(3): k.box('G_indark', (-.05 + i * .92, y + .302, .60), (.43, .008, .40), None, .003); k.box('G_alu', (.28 + i * .92, y + .325, .72), (.008, .010, .07), None, .003)
    for i, n in enumerate((9, 7, 5)):  # paper cups, one in another
        for j in range(n): rod(k, 'G_inwhite', (1.62 + i * .10, y - .02, 1.08 + j * .0135), (1.62 + i * .10, y - .02, 1.08 + j * .0135 + .11), .029, .040, 26)
    for i in range(3): rod(k, 'G_indark', (1.98 + .0 * i, y - .08 + i * .09, 1.08), (1.98, y - .08 + i * .09, 1.24), .032, .032, 24); rod(k, 'G_alu', (1.98, y - .08 + i * .09, 1.24), (1.98, y - .08 + i * .09, 1.27), .012, .008, 14)
    board(k, 'LitCoffee', (1.0, -10.68, 2.25), (0, 1, 0), 1.7, .42); k.box('G_indark', (1.0, -10.70, 2.25), (.88, .012, .24), None, .003)
def slide(k):  # one of the two middle leaves of the sliding door, about its own middle on the floor
    [k.box('G_alu', (0, s * .295, 1.24), (.026, .025, 1.22), None, .003) for s in (-1, 1)]; [k.box('G_alu', (0, 0, z), (.026, .30, h), None, .003) for z, h in ((.08, .062), (2.42, .032))]; k.pane((-.004, -.27, .14), (0, .54, 0), (0, 0, 2.26)); k.pane((.004, .27, .14), (0, -.54, 0), (0, 0, 2.26)); [k.box('G_black', (s * .004, 0, 2.27), (.002, .27, .004), None, .0005) for s in (-1, 1)]; rod(k, 'G_alu', (-.055, .22, .92), (-.055, .22, 1.38), .010, None, 16); [rod(k, 'G_alu', (-.055, .22, z), (-.02, .22, z), .007, None, 10) for z in (.95, 1.35)]
def cooler(k):  # a cooler's door about its hinge: frame, two panes with air between, a seal, and a long handle
    w = .87; [k.box('G_indark', (0, y, 1.10), (.022, .024, 1.08), None, .004) for y in (.026, w - .024)]; [k.box('G_indark', (0, w / 2, z), (.022, w / 2, .028), None, .004) for z in (.045, 2.155)]; [k.box('G_black', (.026, y, 1.10), (.006, .010, 1.05), None, .003) for y in (.03, w - .03)]; [k.box('G_black', (.026, w / 2, z), (.006, w / 2 - .02, .010), None, .003) for z in (.05, 2.15)]
    for x in (-.012, .012): k.pane((x, .05, .073), (0, w - .1, 0), (0, 0, 2.05)); k.pane((x + .001, w - .05, .073), (0, -(w - .1), 0), (0, 0, 2.05))
    rod(k, 'G_alu', (-.062, w - .055, .78), (-.062, w - .055, 1.42), .012, None, 20); [rod(k, 'G_alu', (-.062, w - .055, z), (-.015, w - .055, z), .008, None, 12) for z in (.82, 1.38)]; k.box('G_blue', (-.0235, w / 2, 2.155), (.0006, .30, .016), None, .0002)
def cover(k, kind, colour_posts='Log'):
    """The roof over a pair of pumps: four log posts on stone feet, open timbers, lamps in a boarded ceiling."""
    W, L, h, top = 3.6, 5.6, 4.35, 6.0
    for y in (-L + .9, L - .9):
        for x in (-.62, .62): k.log('Log', (x, y, .9), (x, y, h), .17, .155)
        k.stones([(-1.0, y, -.3), (1.0, y, -.3)], 1.28, .72); k.log('Log', (-W, y, h + .1), (W, y, h + .1), .16, .15)
        for s in (-1, 1): k.log('Log', (s * .75, y, h - 1.15), (s * 2.5, y, h + .02), .09, .085); k.beam('Rough', (s * W * .52, y, h + .2), (0, y, top - .25), .12, .18, Y1)
        k.log('Log', (0, y, h + .2), (0, y, top - .1), .11)
        for s in (-1, 1):
            for x in (-.62, .62): k.beam('Rough', (x, y, h - .8), (x, y - np.sign(y) * .8 * (s > 0), h + .05), .1, .1, X1)
    for x in (-W + .25, W - .25): k.log('Log', (x, -L - .35, h + .36), (x, L + .35, h + .36), .14, .13)
    k.log('Log', (0, -L - .35, top - .1), (0, L + .35, top - .1), .14, .13); roof(k, kind, L + .55, (-W - .75, h + .22), (0, top + .12), (W + .75, h + .22), 1.15)
    for x in (-1.9, 1.9):
        for y in (-3.4, 0, 3.4): z = h + .5; k.beam('Rough', (x, y - 1.7, z), (x, y + 1.7, z), .1, .12) ; rod(k, 'G_black', (x, y, z), (x, y, z - .28), .012, None, 8); rod(k, 'G_black', (x, y, z - .24), (x, y, z - .42), .05, .21, 24); rod(k, 'G_warm', (x, y, z - .405), (x, y, z - .415), .185, .185, 24)
def pumps(k): station(k, 'pumps', lambda m, C: m not in ('pink', 'cyan'))
def prices(k, name):  # what carries the prices: two logs on a stone foot, a lit board and a shake roof
    k.stones([(0, -1.5, -.4), (0, 1.5, -.4)], 1.15, .9); [k.log('Log', (0, y, .6), (0, y, 5.0), .16, .14) for y in (-1.25, 1.25)]; k.box('G_black', (0, 0, 3.05), (.11, 1.06, 1.42), None, .02); [board(k, 'Lit' + name, (s * .112, 0, 3.05), (s, 0, 0), 2.0, 2.73) for s in (-1, 1)]; k.log('Log', (0, -1.8, 4.72), (0, 1.8, 4.72), .13)
    for s in (-1, 1): a = V3(s * .75, -1.95, 4.75); b = V3(0, 3.9, 0); c = V3(-s * .75, 0, .5); k.boards('Rough', a, b, c, .15, .02); k.shakes(a + V3(0, 0, .03), a + b + V3(0, 0, .03), a + b + c + V3(0, 0, .03), a + c + V3(0, 0, .03))

# ---- by the water
def hull(k, L, beam, deep, slot, stern, planks=6, lap=.007):
    """Half ribs run through the planks from the keel to the rail; stern: how wide the back is, 0 for a canoe."""
    t = np.linspace(0, 1, 25); wide = np.where(t < .5, stern + (1 - stern) * np.sin(t * np.pi) ** .8, np.sin(np.clip(t, 0, 1) * np.pi) ** .72) * beam / 2; sheer = deep * (1 + .5 * (2 * t - 1) ** 2 * np.where(t > .5, 1.2, .5 + .7 * (stern == 0))); keel = .22 * deep * np.where(t > .82, ((t - .82) / .18) ** 2 * 2.6, 0) + (.22 * deep * np.where(t < .18, ((.18 - t) / .18) ** 2 * 2.6, 0) if stern == 0 else 0); xs = (t - .5) * L
    def line(j): f = j / planks; a = f * np.pi / 2; return np.c_[xs, wide * np.sin(a) ** .75, keel + (sheer - keel) * (1 - np.cos(a)) ** .9]
    for s in (-1, 1):
        for j in range(planks):
            A, B = line(j), line(j + 1); A[:, 1] += lap
            for inner in (0, 1):
                P = np.concatenate([A, B]) - (0, .016, -.004) * np.array(inner); P[:, 1] = np.maximum(P[:, 1], 0) * s; m = len(t); q = np.arange(m - 1); T = np.r_[np.c_[q, q + 1, q + m + 1], np.c_[q, q + m + 1, q + m]]; d = np.gradient(P[:m], axis=0); N = np.cross(d, P[m:] - P[:m]); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); want = 1 if inner == 0 else -1; N *= np.where((N[:, 1] * s - N[:, 2] * .8) * want < 0, -1, 1)[:, None]; N = np.r_[N, N]; f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); wrong = (f * N[T[:, 0]]).sum(1) > 0; T[wrong] = T[wrong][:, ::-1]; seg = np.r_[0, np.cumsum(np.linalg.norm(np.diff(A, axis=0), axis=1))]; k.add(slot if inner == 0 else 'Planks', P, N, np.c_[np.r_[np.zeros(m), np.full(m, .12)] + j * .17, np.r_[seg, seg]], T)
        R = line(planks); [k.beam('Planks', R[i] * (1, s, 1), R[i + 1] * (1, s, 1), .045, .03, sag=0, worn=.003) for i in range(len(t) - 1)]
    return t, xs, wide, sheer, keel
def rowboat(k, slot='G_boat'):
    t, xs, wide, sheer, keel = hull(k, 4.3, 1.45, .5, slot, .62); at = lambda x: (np.interp(x, xs, wide), np.interp(x, xs, sheer))
    for x in (-1.45, -.35, .75): w, h = at(x); k.boards('Planks', (x - .14, -w * .86, h - .17), (0, w * 1.72, 0), (.28, 0, 0), .14, .025)
    w, h = at(xs[0]); f = np.linspace(0, 1, 13) * np.pi / 2; rim = np.c_[w * np.sin(f) ** .75, h * (1 - np.cos(f)) ** .9]; rim = np.r_[rim, rim[::-1] * (-1, 1)]; [k.add(slot if sg < 0 else 'Planks', np.c_[np.full(26, xs[0] + .012 * sg + .01), rim], [(sg, 0, 0)] * 26, rim[:, ::-1], [t for i in range(12) for t in ((((i, i + 1, 24 - i), (i, 24 - i, 25 - i)) if sg < 0 else ((i, 24 - i, i + 1), (i, 25 - i, 24 - i))))]) for sg in (-1, 1)]
    for x in np.arange(-1.7, 1.7, .34): w, h = at(x); [k.beam('Planks', (x, 0, .035 + np.interp(x, xs, keel)), (x, s * w * .60, h * .30), .03, .022) for s in (-1, 1)]; [k.beam('Planks', (x, s * w * .60, h * .30), (x, s * w * .93, h - .03), .03, .022, X1) for s in (-1, 1)]
    for s in (-1, 1): rod(k, 'Planks', (-1.3, s * .34, .42), (1.35, s * .2, .5), .021, .021, 10); k.box('Planks', (1.6, s * .19, .51), (.3, .065, .009), None, .004)
    k.beam('Planks', (2.05, 0, .12), (2.2, 0, .82), .05, .06, X1); rod(k, 'G_rope', (2.13, 0, .7), (2.5, .1, .45), .012, None, 8)
def canoes(k):  # four canoes upside down on a rack of logs
    for y in (-1.5, 1.5):
        [k.log('Log', (x, y, -.4), (x, y, 1.95), .075) for x in (-.55, .55)]; [k.log('Log', (-.95, y, z), (.95, y, z), .05) for z in (.55, 1.4)]
    for i, (x, z, slot) in enumerate(((-.45, .62, 'G_boatred'), (.45, .62, 'G_boat'), (-.45, 1.47, 'G_boat'), (.45, 1.47, 'G_boatred'))):
        g = Kit(50 + i); hull(g, 4.9, .84, .36, slot, 0, 8, 0.)
        for s, p in g.parts.items(): P, N = (np.concatenate(p[j]) for j in (0, 1)); k.add(s, np.c_[-P[:, 1] + x, P[:, 0], -P[:, 2] + z + .38 + .02] * (1, 1, 1), np.c_[-N[:, 1], N[:, 0], -N[:, 2]], np.concatenate(p[2]), np.concatenate(p[3])[:, ::-1])
def pier(k, L=30, head=4.5):
    """Out from 0 along X, its boards 1 m above the water, which is at -1; a wider end with a rail and lanterns."""
    W = 1.15; k.boards('Deck', (0, -W, -.02), (0, 2 * W, 0), (L, 0, 0), .15, .045, .012); k.boards('Deck', (L, -head, -.02), (0, 2 * head, 0), (4.4, 0, 0), .15, .045, .012)
    for y in (-W + .12, 0, W - .12): k.beam('Rough', (-.6, y, -.15), (L, y, -.15), .09, .22)
    for x in np.arange(L + .15, L + 4.4, .8): k.beam('Rough', (x, -head, -.15), (x, head, -.15), .09, .22)
    for i, x in enumerate(np.arange(1.2, L, 3.1)):
        for s in (-1, 1): t = .95 if i % 3 == 1 else .12; k.log('Log', (x, s * (W + .12), -6), (x, s * (W + .12), t), .14, .125); k.box('Rust', (x, s * (W + .12), t + .01), (.12, .12, .01), None, .004) if t > .5 else None
        k.beam('Rough', (x, -W - .1, -.34), (x, W + .1, -.34), .12, .16)
    for x in (L + .2, L + 2.2, L + 4.2):
        for y in (-head, -head / 2, head / 2, head): k.log('Log', (x, y, -6), (x, y, 1.0 if abs(y) == head or x > L + 4 else -.1), .14, .125)
    for a, b in (((L + 4.2, -head), (L + 4.2, head)), ((L + .2, -head), (L + 4.2, -head)), ((L + .2, head), (L + 4.2, head))): [k.beam('Planks', (*a, z), (*b, z), .05 if z < .95 else .15, .12 if z < .95 else .045) for z in (.35, .66, .98)]
    for y in (-head, head): k.log('Log', (L + .2, y, .9), (L + .2, y, 2.6), .08, .07); k.beam('Rough', (L + .2, y, 2.45), (L + .2, y - np.sign(y) * .55, 2.45), .07, .07); lantern(k, (L + .2, y - np.sign(y) * .45, 2.42), 1.15)
    for x in np.arange(5, L, 9.3): [rod(k, 'Rust', (x + dx, W - .1, .02), (x + dx, W - .1, .1), .015, None, 8) for dx in (-.07, .07)]; rod(k, 'Rust', (x - .16, W - .1, .1), (x + .16, W - .1, .1), .018, None, 8)
    for s in (-.22, .22): k.beam('Planks', (L * .6, -W - .08 + 0, -2.2), (L * .6, -W - .08, .75), .05, .05) if s < 0 else k.beam('Planks', (L * .6 + .45, -W - .08, -2.2), (L * .6 + .45, -W - .08, .75), .05, .05)
    [k.beam('Planks', (L * .6, -W - .1, z), (L * .6 + .45, -W - .1, z), .04, .07) for z in np.arange(-1.9, .1, .3)]
def stairs(k, run=8.6, fall=4.6, wide=1.9):
    """Down from 0 along X."""
    n = round(fall / .17); a, b = V3(0, 0, 0), V3(run, 0, -fall)
    for s in (-1, 1):
        q = V3(0, s * wide / 2, 0); k.beam('Rough', a + q - Z1 * .16, b + q - Z1 * .16, .07, .3); k.beam('Planks', a + q + Z1 * .98, b + q + Z1 * .98, .12, .05); k.beam('Planks', a + q + Z1 * .55, b + q + Z1 * .55, .035, .1)
        for t in np.linspace(.01, .99, 5): p = a + (b - a) * t + q; k.beam('Rough', p - Z1 * 1.0, p + Z1 * .98, .1, .1, X1)
    for i in range(n): x = run * (i + .5) / n; k.box('Deck', (x, 0, -fall * (i + .5) / n + .03), (run / n / 2 + .015, wide / 2 - .03, .024), None, .006)
def boathouse(k):
    """Half on the shore, half over the water; its big doors look along X, over the lake. The water is at -1."""
    X, Y, top, ridge = 4.4, 2.9, 2.9, 4.75
    for x in np.linspace(-X, X, 5):
        for y in (-Y, 0, Y): k.log('Log', (x, y, -5 if x > -1 else -2), (x, y, -.12), .15)
    for y in np.linspace(-Y, Y, 7): k.beam('Rough', (-X, y, -.14), (X + 1.6, y, -.14), .09, .22)
    k.boards('Deck', (-X - .1, -Y, -.02), (0, 2 * Y, 0), (2 * X + 1.7, 0, 0), .15, .045)
    for x in np.linspace(-X, X, 5): [k.beam('Rough', (x, y, 0), (x, y, top), .16, .16, X1) for y in (-Y, Y)]; k.beam('Rough', (x, -Y, top), (x, Y, top), .14, .2); [k.beam('Rough', (x, s * Y, top), (x, 0, ridge - .1), .1, .16) for s in (-1, 1)]
    for s in (-1, 1): k.beam('Rough', (-X, s * Y, top), (X, s * Y, top), .16, .2); w = .2; n = int(2 * X / w); [(k.box('Planks', (-X + (i + .5) * w, s * (Y + .09), top / 2 - .02), (w / 2 - .003, .013, top / 2 + .1 + k.r.normal() * .015), None, .003), k.box('Planks', (-X + i * w, s * (Y + .11), top / 2), (.022, .011, top / 2), None, .003)) for i in range(n) if not 16 < i < 23 or 0]; window(k, (-X + 20 * w, s * (Y + .1), 1.65), (0, s, 0), 1.2, 1.0); k.boards('Planks', (-X + 17 * w, s * (Y + .09), .0), (6 * w, 0, 0), (0, 0, 1.1), .18, .022); k.boards('Planks', (-X + 17 * w, s * (Y + .09), 2.2), (6 * w, 0, 0), (0, 0, .72), .18, .022)
    with k.at(0, 0, 0, 90): gable(k, X + .1, 1, (-Y - .1, Y + .1), 0., top + .05, (0, ridge), 'Planks')  # the back wall
    with k.at(0, 0, 0, 90): gable(k, -X - .1, -1, (-Y - .1, Y + .1), 2.45, top + .05, (0, ridge), 'Planks')
    door(k, (-X - .16, .9, 0), (-1, 0, 0))
    for s in (-1, 1): k.boards('Brown', (X + .16, s * 1.35 if s > 0 else s * 2.75, .05), (0, 0, 2.4), (0, 1.4, 0), .17, .03); k.beam('Brown', (X + .2, s * 1.4, .2), (X + .2, s * 2.7, 2.2), .03, .13, X1)
    rod(k, 'Rust', (X + .2, -2.9, 2.55), (X + .2, 2.9, 2.55), .025); q = [(-X - .5, s) for s in (-1, 1)]
    for s in (-1, 1): a, b, c = V3(-X - .55, s * (Y + .55), top - .28), V3(2 * X + 1.4, 0, 0), V3(0, -s * (Y + .55), ridge - top + .42); k.boards('Rough', a, b, c, .3, .02, .09); corrugated(k, 'Rust', a + Z1 * .035, b, c); [k.beam('Planks', V3(x, a[1], a[2]), V3(x, 0, ridge + .14), .035, .2) for x in (-X - .57, X + .87)]
    k.box('Rust', (.15, 0, ridge + .2), (X + .72, .16, .004), None, .001); lantern(k, (X + .75, 0, 3.6), 1.4); k.beam('Rough', (X, 0, 3.65), (X + .95, 0, 3.65), .08, .1); lantern(k, (0, 0, top - .1), 1.5); hung(k, 'SignWest', (X + .17, 0, 3.02), (1, 0, 0), 1.75)

# ---- under the big trees and on the pass
def arch(k, name, wide=7.6, high=5.2):
    """Two pairs of logs on stone feet and a beam with a name hanging under it: a frame for a picture."""
    for y in (-wide / 2, wide / 2):
        k.stones([(-.62, y, -.6), (.62, y, -.6)], 1.75, 1.15); k.log('Log', (0, y, 1.0), (0, y, high), .27, .24, 30); s = np.sign(y); k.log('Log', (0, y - s * .12, high - 1.5), (0, y - s * 1.35, high - .05), .11, .1); k.log('Log', (0, y + s * .12, high - 1.1), (0, y + s * .95, high - .05), .1, .09); lantern(k, (.0, y - s * .75, high - .72), 1.5)
    k.log('Log', (0, -wide / 2 - 1.5, high + .2), (0, wide / 2 + 1.5, high + .2), .29, .25, 30); k.log('Log', (0, -wide / 2 - 1.1, high + .68), (0, wide / 2 + 1.1, high + .68), .21, .19, 26)
    for y in (-1.25, 1.25): [rod(k, 'Rust', (0, y + .035 * (i % 2), high - .02 - i * .075), (0, y + .035 * ((i + 1) % 2), high - .1 - i * .075), .011, None, 8) for i in range(5)]
    w = 3.5; h = w * 840 / 2048; z = high - .42 - h / 2; k.box('Rough', (0, 0, z), (.05, w / 2 + .06, h / 2 + .06), None, .012); [board(k, name, (s * .052, 0, z), (s, 0, 0), w, h) for s in (-1, 1)]
def boardwalk(k, L=3.):
    """One length of it, 1.7 m wide, .35 m over the ground, to be laid end to end along X."""
    k.boards('Deck', (0, -.85, .33), (0, 1.7, 0), (L, 0, 0), .145, .04, .01); [k.beam('Rough', (-.02, y, .21), (L + .02, y, .21), .08, .2) for y in (-.7, .7)]; [k.beam('Planks', (-.01, y, .42), (L + .01, y, .42), .1, .09) for y in (-.82, .82)]; [k.log('Log', (x, y, -.7), (x, y, .2), .085, None, 14) for x in (.5, L - .5) for y in (-.7, .7)]
def lamp(k): k.log('Log', (0, 0, -.6), (0, 0, 2.7), .085, .07); k.beam('Rough', (0, -.1, 2.55), (0, .62, 2.55), .07, .08); k.beam('Rough', (0, .05, 2.15), (0, .45, 2.52), .05, .06, X1); lantern(k, (0, .5, 2.51), 1.3)
def cabin(k, half=2.6, deep=2.1):
    """A small log house with its door towards X, under a porch."""
    h = 2.45; k.stones([(-deep, -half, -.5), (deep, -half, -.5), (deep, half, -.5), (-deep, half, -.5), (-deep, -half, -.5)], .72, .5, cap=False)
    logwall(k, (deep, -half), (deep, half), h, z0=.18, holes=((2.1 - .55, 2.1 + .55, 0, 2.3), (3.7, 4.6, 1.2, 2.0))); logwall(k, (-deep, -half), (-deep, half), h, z0=.18); [logwall(k, (-deep, y), (deep, y), h, z0=.18, lift=.12, holes=((1.6, 2.6, 1.2, 2.0),)) for y in (-half, half)]
    door(k, (deep + .1, -.5, .2), (1, 0, 0)); window(k, (deep + .1, 1.55, 1.6), (1, 0, 0), .9, .8); [window(k, (0, s * (half + .1), 1.6), (0, s, 0), 1.0, .8) for s in (-1, 1)]; [gable(k, s * half, s, (-deep, deep), h + .2, h + .3, (0, 4.05)) for s in (-1, 1)]; roof(k, 'Shakes', half + .7, (-deep - .6, 2.38), (0, 4.2), (deep + 1.75, 2.72), .8)
    k.boards('Deck', (deep + .1, -half - .3, .16), (0, 2 * half + .6, 0), (1.75, 0, 0), .145, .04); k.stones([(deep + 1.0, -half - .2, -.4), (deep + 1.0, half + .2, -.4)], .52, 1.5, cap=False); [k.log('Log', (deep + 1.45, y, .15), (deep + 1.45, y, 2.62), .11) for y in (-half, half)]; k.log('Log', (deep + 1.45, -half - .6, 2.68), (deep + 1.45, half + .6, 2.68), .11); lantern(k, (deep + 1.0, .4, 2.5)); k.box('Deck', (deep + 2.1, -.5, 0), (.25, .7, .09), None, .01)
def kiosk(k):  # a map of the trails under a little roof
    [k.log('Log', (0, y, -.8), (0, y, 2.55), .1) for y in (-.95, .95)]; k.box('Rough', (0, 0, 1.5), (.04, .84, .62), None, .01); board(k, 'SignMap', (.042, 0, 1.5), (1, 0, 0), 1.56, 1.12); [k.beam('Planks', (.03, -.84, z), (.03, .84, z), .08, .07) for z in (.9, 2.1)]; k.log('Log', (0, -1.3, 2.6), (0, 1.3, 2.6), .09)
    for s in (-1, 1): a, b, c = V3(s * .7, -1.4, 2.42), V3(0, 2.8, 0), V3(-s * .7, 0, .5); k.boards('Rough', a, b, c, .15, .02); k.shakes(a + Z1 * .03, a + b + Z1 * .03, a + b + c + Z1 * .03, a + c + Z1 * .03)
def cairn(k):  # stones that people have piled up on the pass
    for i in range(9):
        r, z = .62 * (1 - i / 10.5), i * .21
        for a in np.arange(0, 6.28, 6.28 / max(1, round(8 * (1 - i / 9.5)))): a += i * .7; q = V3(np.cos(a), np.sin(a), 0); k.box('Stone', q * r * .62 + Z1 * (z + .08), (r * .46 + .05, r * .36 + .06, .115), (q, np.cross(Z1, q), Z1), .045, .03)
def scope(k):  # the kind that takes a coin
    k.box('Stone', (0, 0, .0), (.32, .32, .1), None, .03, .01); rod(k, 'G_dark', (0, 0, .08), (0, 0, 1.12), .06, .05, 24); rod(k, 'G_dark', (0, 0, 1.1), (0, 0, 1.24), .085, .1, 24); k.box('G_alu', (0, 0, 1.42), (.2, .17, .13), None, .05); [(rod(k, 'G_alu', (.15, s * .085, 1.44), (.36, s * .085, 1.45), .068, .075, 24), rod(k, 'G_black', (.361, s * .085, 1.45), (.363, s * .085, 1.45), .06, None, 24), rod(k, 'G_black', (-.18, s * .05, 1.44), (-.27, s * .05, 1.44), .034, None, 18)) for s in (-1, 1)]; k.box('G_red', (0, .175, 1.42), (.06, .006, .05), None, .002)
def straight(k): k.stones([(0, -2.02, -.5), (0, 2.02, -.5)], 1.15, .46)
def bend(k): a = np.linspace(-1, 1, 7) * .176; k.stones(np.c_[6.05 * np.cos(a) - 6.05, 6.05 * np.sin(a), np.full(7, -.5)], 1.15, .46)  # 2.1 m of a round end with a radius of 5.5 m

# ---- the old sawmill
def mill(k):
    """An open shed of heavy timbers under rusted iron, with the saw, its carriage and a log half cut; the long side looks along -X."""
    X, Y, top, ridge = 5.2, 12.0, 4.4, 7.6; bays = np.linspace(-Y, Y, 7)
    for y in bays:
        for x in (-X, 0 if abs(y) == Y else -X, X): k.box('Stone', (x, y, .05), (.32, .32, .3), None, .04, .015); k.beam('Rough', (x, y, .3), (x, y, top), .28, .28, X1, .015)
        k.beam('Rough', (-X - .3, y, top + .1), (X + .3, y, top + .1), .22, .32, worn=.014); k.beam('Rough', (0, y, top + .2), (0, y, ridge - .1), .2, .2, X1)
        for s in (-1, 1): k.beam('Rough', (s * X, y, top + .2), (0, y, ridge - .06), .18, .24, worn=.012); k.beam('Rough', (s * .1, y, top + .5), (s * X * .5, y, (top + ridge) / 2 + .1), .14, .16); k.beam('Rough', (s * X, y, top - 1.1), (s * (X - 1.1), y, top), .14, .14, Y1)
    for x in (-X, X):
        k.beam('Rough', (x, -Y - .5, top + .36), (x, Y + .5, top + .36), .24, .24, worn=.013)
        for a, b in zip(bays, bays[1:]): k.beam('Rough', (x, a, top - 1.0), (x, a + 1.0, top), .13, .13, X1); k.beam('Rough', (x, b, top - 1.0), (x, b - 1.0, top), .13, .13, X1)
    for s in (-1, 1):
        a, b, c = V3(s * (X + 1.1), -Y - .9, ridge + .16 - (X + 1.1) * (ridge - top - .26) / X), V3(0, 2 * Y + 1.8, 0), V3(-s * (X + 1.1), 0, (X + 1.1) * (ridge - top - .26) / X)
        for t in np.linspace(.03, .97, 8): k.beam('Rough', a + c * t - Z1 * .0, a + b + c * t - Z1 * .0, .1, .08)
        corrugated(k, 'Rust', a + Z1 * .075, b, c, gone=.018)
    k.box('Rust', (0, 0, ridge + .27), (.24, Y + .85, .004), None, .001)
    for i in range(int(2 * Y / .24)):  # the back is boarded, not all of it is left
        y = -Y + (i + .5) * .24; g = k.r.random()
        if g > .07: hi = top + .2 - (k.r.uniform(.3, 1.6) if g < .14 else 0); k.box('Planks' if g < .8 else 'Brown', (X + .16, y, hi / 2 + .12), (.013, .115, hi / 2 - .05), (unit(V3(1, 0, k.r.normal() * .004)), unit(V3(0, 1, k.r.normal() * .008)), Z1), .004)
    for y, s in ((-Y - .15, -1), (Y + .15, 1)): k.boards('Planks', (-X, y, top + .3), (0, 0, ridge - top - .3), (2 * X, 0, 0), .22, .025, .008, lambda m: (0, (ridge - top - .35) * (1 - abs(m - X) / X)))
    k.boards('Rough', (-X + .2, -Y, .3), (0, 2 * Y, 0), (2 * X - .4, 0, 0), .24, .06, .012); [k.beam('Rough', (x, -Y, .18), (x, Y, .18), .2, .2) for x in np.linspace(-X + .4, X - .4, 6)]
    z = .33  # the saw: a blade as high as a man's chest, the rails, and a carriage with its log
    with k.at(-.6, 1.2, z):
        [k.beam('Rough', (x, -1.2, .35), (x, 1.2, .35), .24, .5, worn=.012) for x in (-.55, .55)]; rod(k, 'Rust', (-.95, 0, .62), (1.5, 0, .62), .045, None, 20); rod(k, 'Rust', (1.15, 0, .62), (1.45, 0, .62), .34, None, 36); a = np.linspace(0, 2 * np.pi, 241)[:-1]; tooth = .80 + .055 * ((np.arange(240) % 5) / 4.); P = np.c_[np.zeros(240), np.cos(a) * tooth, np.sin(a) * tooth + .62]
        for s in (-1, 1): k.add('G_steel', np.r_[[(s * .0035 - .0, 0, .62)], P + (s * .0035, 0, 0)], [(s, 0, 0)] * 241, np.zeros((241, 2)), [(0, 1 + i, 1 + (i + 1) % 240) if s < 0 else (0, 1 + (i + 1) % 240, 1 + i) for i in range(240)])
        rod(k, 'Rust', (-.03, 0, .62), (.03, 0, .62), .16, None, 28)
    [k.beam('Rust', (x, -9.5, z + .12), (x, 9.5, z + .12), .05, .09) for x in (-1.75, -2.75)]; [k.beam('Rough', (-3.0, y, z + .03), (-1.5, y, z + .03), .18, .1) for y in np.arange(-9.2, 9.4, 1.4)]
    with k.at(-2.2, -3.2, z):
        [k.beam('Rough', (x, -2.9, .42), (x, 2.9, .42), .16, .2) for x in (-.55, .55)]; [k.beam('Rough', (-.7, y, .55), (.7, y, .55), .2, .12) for y in (-2.4, -.8, .8, 2.4)]; [(rod(k, 'Rust', (x - .03, y, .26), (x + .03, y, .26), .13, None, 24)) for x in (-.55, .45) for y in (-2.3, 2.3)]; k.log('Log', (.18, -3.3, 1.0), (.18, 3.1, 1.03), .42, .36, 34); [k.beam('Rust', (-.45, y, .6), (-.45, y, 1.55), .07, .09) for y in (-1.9, 1.9)]
    for n, (x, y, L) in enumerate(((2.6, -7.5, 4.2), (2.7, -2.4, 4.6), (2.6, 7.2, 4.4), (-3.9, 8.6, 3.6))): lumber(k, x, y, z, L, 6 + n % 3)
    [lantern(k, (-1.2, y, top - .1), 1.7) for y in (-8, 0, 8)]; k.box('Rough', (3.9, 2.6, z + .85), (.4, 1.3, .05)); [k.beam('Rough', (3.9 + i * .32, 2.6 + j * 1.15, z), (3.9 + i * .32, 2.6 + j * 1.15, z + .82), .1, .1, X1) for i in (-1, 1) for j in (-1, 1)]; hung(k, 'SignMill', (-X - .22, 0, top - .35), (-1, 0, 0), 3.0)
def lumber(k, x=0, y=0, z=0., L=4.2, rows=7, wide=5):
    """A stack of sawn boards along Y with laths between its layers."""
    for j in (-1, 0, 1): k.beam('Rough', (x - .75, y + j * L * .38, z + .06), (x + .75, y + j * L * .38, z + .06), .12, .12)
    for r in range(rows):
        h = z + .15 + r * .072; [k.box(('Rough', 'Planks', 'Deck')[int(k.r.integers(3))] if r > rows - 3 else 'Rough', (x + (i - (wide - 1) / 2) * .27 + k.r.normal() * .006, y + k.r.normal() * .05, h + .025), (.128, L / 2 + k.r.normal() * .02, .022), None, .004) for i in range(wide)]; [k.box('Planks', (x, y + j * L * .38, h + .058), (.68, .02, .011), None, .002) for j in (-1, 0, 1)]
def logpile(k):
    r = .27; rows = 6
    for i in range(rows):
        for j in range(rows + 2 - i): q = r * k.r.uniform(.82, 1.0); y = (j - (rows + 1 - i) / 2) * r * 2.02; e = k.r.normal(0, .14); k.log('Log', (-3.1 + e, y, r + i * r * 1.76), (3.1 + e + k.r.normal() * .1, y, r + i * r * 1.76), q, q * k.r.uniform(.84, .97), 26, .045)
    for s in (-1, 1): [k.log('Log', (x, s * (rows + 2) * r * 1.08, -.5), (x, s * ((rows + 2) * r * 1.08 + .1), 1.5), .1) for x in (-2, 2)]
def burner(k):
    """The iron cone in which old mills burned their waste: plates laid over ribs, a cage of wire on top, a gate at the bottom."""
    H, r0, r1, n = 9.6, 4.0, 1.75, 24; rad = lambda z: r0 + (r1 - r0) * z / H; rows = 7
    for j in range(rows):
        z0, z1 = H * j / rows - (.12 if j else 0), H * (j + 1) / rows
        for i in range(n):
            a0, a1 = 2 * np.pi * (i - .03) / n, 2 * np.pi * (i + 1.03) / n
            if (j == 0 and i in (0, n - 1)) or k.r.random() < .012: continue
            o = .012 * (i % 2) + k.r.uniform(0, .01); A = np.linspace(a0, a1, 4); off = k.r.random(2) * 9
            for s in (1, -1):
                P = np.array([(np.cos(a) * (rad(z) + o + (s - 1) * .003 + (.018 if z == z0 else 0)), np.sin(a) * (rad(z) + o + (s - 1) * .003 + (.018 if z == z0 else 0)), z) for z in (z0, z1) for a in A]); N = np.array([(np.cos(a) * s, np.sin(a) * s, .23 * s) for _ in (0, 1) for a in A]) / 1.026; q = np.arange(3); T = np.r_[np.c_[q, q + 1, q + 5], np.c_[q, q + 5, q + 4]]; f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); k.add('Rust', P, N, np.c_[np.tile(A, 2) * 2.6 + off[0], P[:, 2] + off[1]], T if (f * N[T[:, 0]]).sum() < 0 else T[:, ::-1])
    for i in range(n): a = 2 * np.pi * i / n; d = V3(np.cos(a), np.sin(a), 0); k.beam('Rust', d * (rad(0) - .05) + Z1 * (2.2 if i == 0 else 0), d * (r1 - .05) + Z1 * H, .05, .08, d)
    for z in (H, H + .02): [k.beam('Rust', V3(np.cos(a), np.sin(a), 0) * (r1 + .03) + Z1 * z, V3(np.cos(a + .27), np.sin(a + .27), 0) * (r1 + .03) + Z1 * z, .06, .09, sag=0) for a in np.arange(0, 6.28, .262)]
    for a in np.arange(0, 3.14, .196):  # the wire cage
        pts = [V3(np.cos(a) * r1 * np.cos(t), np.sin(a) * r1 * np.cos(t), H + r1 * .8 * np.sin(t)) for t in np.linspace(0, np.pi, 13)]; [rod(k, 'Rust', p, q, .012, None, 6) for p, q in zip(pts, pts[1:])]
    for t in np.linspace(.15, 1.35, 7): pts = [V3(np.cos(a) * r1 * np.cos(t), np.sin(a) * r1 * np.cos(t), H + r1 * .8 * np.sin(t)) for a in np.linspace(0, 6.283, 25)]; [rod(k, 'Rust', p, q, .01, None, 6) for p, q in zip(pts, pts[1:])]
    a = 2 * np.pi / n * 1.03; [k.beam('Rust', V3(np.cos(s * a), np.sin(s * a), 0) * (r0 + .06), V3(np.cos(s * a), np.sin(s * a), 0) * (rad(1.4) + .06) + Z1 * 1.4, .1, .1, X1) for s in (-1, 1)]; k.beam('Rust', V3(np.cos(a), np.sin(a), 0) * (rad(1.4) + .06) + Z1 * 1.4, V3(np.cos(a), -np.sin(a), 0) * (rad(1.4) + .06) + Z1 * 1.4, .1, .1)
def blade(k):  # an old saw blade on a stone, with the mill's name behind it
    k.stones([(0, -1.0, -.4), (0, 1.0, -.4)], .85, .7); a = np.linspace(0, 2 * np.pi, 301)[:-1]; t = .92 + .06 * ((np.arange(300) % 5) / 4.); P = np.c_[np.zeros(300), np.cos(a) * t, np.sin(a) * t + 1.38]
    for s in (-1, 1): k.add('Rust', np.r_[[(s * .004, 0, 1.38)], P + (s * .004, 0, 0)], [(s, 0, 0)] * 301, np.r_[[(1, 1)], P[:, 1:]], [(0, 1 + i, 1 + (i + 1) % 300) if s < 0 else (0, 1 + (i + 1) % 300, 1 + i) for i in range(300)])
    rod(k, 'Rust', (-.03, 0, 1.38), (.03, 0, 1.38), .13, None, 28)

THINGS = dict(ShopTimberline=lambda k: shop(k, 11, 'log', 'Shakes', 'SignTimberline'), ShopNorthwoods=lambda k: shop(k, 11, 'green', 'Metal', 'SignNorthwoods'), ShopShoulder=lambda k: shop(k, 7.25, 'white', 'Tin', 'SignShoulder'), SlideLeaf=slide, CoolerDoor=cooler, CoverShakes=lambda k: cover(k, 'Shakes'), CoverMetal=lambda k: cover(k, 'Metal'), CoverTin=lambda k: cover(k, 'Tin'), Pumps=pumps,
    PricesTimberline=lambda k: prices(k, 'Timberline'), PricesNorthwoods=lambda k: prices(k, 'Northwoods'), PricesShoulder=lambda k: prices(k, 'Shoulder'), Pier30=pier, Pier16=lambda k: pier(k, 16, 3.2), Stairs=stairs, Rowboat=rowboat, RowboatRed=lambda k: rowboat(k, 'G_boatred'), Canoes=canoes, Boathouse=boathouse,
    ArchPass=lambda k: arch(k, 'SignPass'), ArchCedar=lambda k: arch(k, 'SignCedar', 5.2, 4.6), Boardwalk=boardwalk, LampPost=lamp, Cabin=cabin, Kiosk=kiosk, Cairn=cairn, Scope=scope, WallS=straight, WallBend=bend, Mill=mill, Lumber=lumber, LogPile=logpile, Burner=burner, Blade=blade, SignPier=lambda k: sign(k, 'SignPier'), SignWest=lambda k: sign(k, 'SignWest'))
SCANS = dict(Barrel=('barrel_03', None), WoodBarrels=('wooden_barrels_01', None), Crate=('wooden_crate_02', None), Tyre=('old_tyre', None), Tank=('propane_tank', None), Axe=('wooden_axe', None), Ladder=('wooden_ladder', None), Planter=('planter_box_01', None), Hydrant=('fire_hydrant', None))
SIGNS = dict(SignTimberline=[('TIMBERLINE', 250, .37), ('GAS  ·  FOOD  ·  FIREWOOD', 108, .71)], SignNorthwoods=[('NORTHWOODS', 236, .37), ('GAS  &  GENERAL STORE', 116, .71)], SignShoulder=[('SHOULDER', 270, .37), ('MOUNTAIN SERVICE STATION', 100, .72)], SignPier=[('LAKE PIER', 270, .37), ('BOATS  ·  FISHING  ·  PICNICS', 100, .71)], SignWest=[('WEST SHORE', 240, .37), ('BOAT LANDING', 130, .71)], SignPass=[('PASS SUMMIT', 240, .37), ('ELEVATION 591 FT', 120, .71)], SignCedar=[('CEDAR GROVE', 232, .37), ('ANCIENT TREES TRAIL', 116, .71)], SignMill=[('OLD SAWMILL', 236, .37), ('EST. 1921', 140, .71)])

def lit(name, title, colour, prices):
    """The lit board with the prices: painted metal, letters cut out of it, numbers of small lamps."""
    W, H = 1024, 1398; I = Image.new('RGB', (W, H), (232, 228, 214)); d = ImageDraw.Draw(I); f = lambda s, b='rockb.ttf': ImageFont.truetype(next(p for p in (f'C:/Windows/Fonts/{b}', 'C:/Windows/Fonts/georgiab.ttf', '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf') if os.path.exists(p)), s); d.rectangle((0, 0, W, 330), colour); d.rectangle((0, 330, W, 346), (196, 160, 84)); s = 190
    while d.textlength(title, f(s)) > W * .88: s -= 4
    d.text((W / 2, 140), title, font=f(s), fill=(248, 240, 220), anchor='mm'); d.text((W / 2, 262), 'GAS  ·  FOOD', font=f(70), fill=(236, 208, 140), anchor='mm')
    seg = dict(zip('0123456789', ('abcdef', 'bc', 'abged', 'abgcd', 'fgbc', 'afgcd', 'afgedc', 'abc', 'abcdefg', 'abcdfg')))
    def digit(x, y, w, h, c, on):
        L = dict(a=((x, y), (x + w, y)), b=((x + w, y), (x + w, y + h / 2)), c=((x + w, y + h / 2), (x + w, y + h)), d=((x, y + h), (x + w, y + h)), e=((x, y + h / 2), (x, y + h)), f=((x, y), (x, y + h / 2)), g=((x, y + h / 2), (x + w, y + h / 2)))
        for q, ((x0, y0), (x1, y1)) in L.items():
            if q in seg[c]: n = 7; [d.ellipse((x0 + (x1 - x0) * i / n - 7, y0 + (y1 - y0) * i / n - 7, x0 + (x1 - x0) * i / n + 7, y0 + (y1 - y0) * i / n + 7), fill=on) for i in range(n + 1)]
    for r, (kind, price, on) in enumerate(prices):
        y = 392 + r * 332; d.text((56, y + 128), kind, font=f(82), fill=(40, 38, 34), anchor='lm'); d.rounded_rectangle((470, y, W - 44, y + 256), 16, fill=(10, 10, 11)); [digit(516 + i * 132 + (26 if i else 0), y + 42, 78, 172, c, on) for i, c in enumerate(price.replace('.', ''))]; d.ellipse((630, y + 206, 650, y + 226), fill=on); d.text((W - 78, y + 60), '9', font=f(58), fill=on, anchor='mm'); d.line((W - 102, y + 94, W - 56, y + 94), fill=on, width=5); d.text((W - 78, y + 128), '10', font=f(46), fill=on, anchor='mm')
    I.convert('RGBA').save(f'{OUT}/T_Lit{name}_C.png', compress_level=3); Image.new('RGBA', (64, 64), (128, 128, 90, 255)).save(f'{OUT}/T_Lit{name}_M.png')
def lights():
    """Two lit signs inside the shops, and the cigarettes' fronts."""
    im = Image.open(f'{HERE}/labels/packs.png').convert('RGB').resize((2048, 512), Image.LANCZOS); Image.fromarray(np.dstack([np.asarray(im), np.full(im.size[::-1], 255, 'u1')]), 'RGBA').save(f'{OUT}/T_G_packs_C.png', compress_level=3); Image.fromarray(np.dstack([np.full(im.size[::-1], v, 'u1') for v in (128, 128, 90, 255)]), 'RGBA').save(f'{OUT}/T_G_packs_M.png', compress_level=3)
    f = lambda s: ImageFont.truetype(next(p for p in ('C:/Windows/Fonts/ariblk.ttf', 'C:/Windows/Fonts/arialbd.ttf', '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf') if os.path.exists(p)), s)
    for n, size, back, ink, lines in (('LitTobacco', (2048, 205), (150, 22, 20), (255, 244, 226), (('TOBACCO', 118, .36, .52), ('WE CARD UNDER 40', 62, .76, .53))), ('LitCoffee', (1024, 253), (56, 34, 22), (250, 226, 180), (('FRESH COFFEE', 96, .5, .40), ('HOT  ALL NIGHT  $1.79', 40, .5, .78)))):
        im = Image.new('RGB', size, back); d = ImageDraw.Draw(im); d.rectangle((10, 10, size[0] - 11, size[1] - 11), outline=ink, width=5); [d.text((size[0] * x, size[1] * y), t, font=f(h), fill=ink, anchor='mm') for t, h, x, y in lines]; im = im.resize((2048 if size[0] > 1100 else 1024, 256), Image.LANCZOS); Image.fromarray(np.dstack([np.asarray(im), np.full(im.size[::-1], 255, 'u1')]), 'RGBA').save(f'{OUT}/T_{n}_C.png', compress_level=3); Image.new('RGBA', (64, 64), (128, 128, 90, 255)).save(f'{OUT}/T_{n}_M.png')
def trailmap():
    W, H = 1400, 1005; rng = np.random.default_rng(8); g = np.zeros((H, W), 'f4')
    for s, a in ((5, 1.), (11, .5), (24, .22)): g += np.asarray(Image.fromarray((rng.random((s, s + 2)) * 255).astype('u1')).resize((W, H), Image.BICUBIC), 'f4') / 255 * a
    c = np.array((206, 214, 172), 'f4') * (.8 + .22 * (g[..., None] - g.min()) / np.ptp(g)); c[np.abs((g * 13) % 1 - .5) > .46] *= .8; low = g < np.percentile(g, 9); c[low] = (150, 188, 204); I = Image.fromarray(np.clip(c, 0, 255).astype('u1')); d = ImageDraw.Draw(I); F_ = lambda s: ImageFont.truetype(next(p for p in ('C:/Windows/Fonts/georgiab.ttf', '/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf') if os.path.exists(p)), s)
    for col, ph, r in (((176, 60, 40), 0, 250), ((44, 92, 150), 1.7, 330), ((226, 160, 40), 3.6, 190)): t = np.linspace(0, 6.28, 160); p = [(W * .52 + np.cos(a) * r * (1.35 + .25 * np.sin(3 * a + ph)), H * .56 + np.sin(a) * r * (.95 + .2 * np.sin(4 * a + ph * 2))) for a in t]; [d.line((p[i], p[i + 1]), fill=col, width=8) for i in range(0, 158) if i % 4 < 3]
    d.rectangle((0, 0, W, 120), (62, 74, 48)); d.text((W / 2, 60), 'CEDAR GROVE  TRAILS', font=F_(72), fill=(244, 236, 210), anchor='mm'); d.ellipse((W * .52 - 24, H * .56 + 215, W * .52 + 24, H * .56 + 263), (190, 40, 30), (255, 255, 255), 5); d.text((W * .52 + 40, H * .56 + 240), 'YOU ARE HERE', font=F_(38), fill=(40, 30, 24), anchor='lm'); d.rectangle((40, H - 210, 420, H - 40), (244, 240, 224), (60, 60, 50), 4); [(d.line((64, H - 176 + i * 50, 134, H - 176 + i * 50), fill=q, width=9), d.text((154, H - 176 + i * 50), n, font=F_(28), fill=(40, 36, 30), anchor='lm')) for i, (q, n) in enumerate((((176, 60, 40), 'Giants Loop'), ((44, 92, 150), 'Creek Trail'), ((226, 160, 40), 'Boardwalk')))]
    I.convert('RGBA').save(f'{OUT}/T_SignMap_C.png', compress_level=3); Image.new('RGBA', (64, 64), (128, 128, 110, 255)).save(f'{OUT}/T_SignMap_M.png')
def waves():
    """Small wind waves that repeat without a seam: their slopes, and their height last."""
    n = 1024; r = np.random.default_rng(21); f = np.fft.fftfreq(n, 1 / n); KX, KY = np.meshgrid(f, f); K = np.hypot(KX, KY); a = np.arctan2(KY, KX); w = np.where((K > 2) & (K < 180), np.maximum(K, 1.) ** -2.15 * np.exp(-(5. / np.maximum(K, 1)) ** 2), 0) * (.25 + np.cos(a - .5) ** 2); F = np.fft.fft2(r.normal(size=(n, n))) * w; h, gx, gy = (np.real(np.fft.ifft2(F * m)) for m in (1, 1j * KX, 1j * KY)); q = np.hypot(gx, gy).std() * 5; h = h / (np.abs(h).max() * 2) + .5
    Image.fromarray((np.clip(np.dstack([.5 + gx / q, .5 + gy / q, np.full((n, n), .5), h]), 0, 1) * 255 + .5).astype('u1'), 'RGBA').save(f'{OUT}/T_Wave_M.png', compress_level=3)
def things_of_the_station():
    """Pictures of the shop's surfaces, and one list of what every plain surface looks like: colour, roughness, metal, light of its own."""
    pic = lambda i: Image.open(io.BytesIO(BLOB[GAS['images'][i][0]:sum(GAS['images'][i])])).convert('RGB'); looks = {}
    for n, m in GAS['mats'].items():
        looks[n] = dict(color=m['color'], rough=m['rough'], metal=m['metal'], glow=m.get('glow', [0, 0, 0]), pictures='map' in m)
        if 'map' in m: c = pic(m['map']); b = np.asarray(pic(m['bump']).resize(c.size)) if 'bump' in m else np.full((*c.size[::-1], 3), 128, 'u1'); Image.fromarray(np.dstack([np.asarray(c), np.full(c.size[::-1], 255, 'u1')]), 'RGBA').save(f'{OUT}/T_G_{n}_C.png', compress_level=3); Image.fromarray(np.dstack([b[..., 0], 255 - b[..., 1], np.full(c.size[::-1], int(m['rough'] * 255), 'u1'), np.full(c.size[::-1], 255, 'u1')]), 'RGBA').save(f'{OUT}/T_G_{n}_M.png', compress_level=3)
    looks |= dict(packs=dict(color=[1, 1, 1], rough=.35, metal=0, glow=[.05, .05, .05], pictures=True), warm=dict(color=[1, .8, .5], rough=.5, metal=0, glow=[9, 5.2, 2.1]), lamplit=dict(color=[.10, .07, .045], rough=.9, metal=0, glow=[.34, .19, .075]), mortar=dict(color=[.30, .275, .235], rough=.95, metal=0, glow=[0, 0, 0]), roof=dict(color=[.022, .062, .042], rough=.42, metal=0, glow=[0, 0, 0]), boat=dict(color=[.035, .11, .10], rough=.38, metal=0, glow=[0, 0, 0]), boatred=dict(color=[.26, .035, .02], rough=.38, metal=0, glow=[0, 0, 0]), rope=dict(color=[.36, .29, .19], rough=.95, metal=0, glow=[0, 0, 0]), steel=dict(color=[.42, .41, .40], rough=.38, metal=.9, glow=[0, 0, 0]))
    looks['dark']['color'] = [.02, .045, .032]; looks['dark']['metal'] = 0; looks['blue'].update(color=[.02, .10, .30], glow=[0, 0, 0]); json.dump(looks, open(f'{OUT}/looks.json', 'w'), indent=1); return ['G_' + n for n, m in GAS['mats'].items() if 'map' in m] + ['G_packs']
import stop_parts
stop_parts.SKINS.update(Green=('weathered_planks', None, ((830, 1008), (360, 560), (1060, 1240)), 0, (.42, .56, .46), .75), White=('weathered_planks', None, ((830, 1008), (360, 560), (1060, 1240)), 0, (1.75, 1.72, 1.62), .8))
if __name__ == '__main__':
    more = []
    if not only or 'skins' in only: more = things_of_the_station(); [lit(*v) for v in (('Timberline', 'TIMBERLINE', (28, 66, 44), (('REGULAR', '4.59', (255, 74, 40)), ('PLUS', '4.79', (255, 74, 40)), ('DIESEL', '4.95', (70, 230, 90)))), ('Northwoods', 'NORTHWOODS', (26, 48, 82), (('REGULAR', '4.65', (255, 74, 40)), ('PLUS', '4.85', (255, 74, 40)), ('DIESEL', '4.99', (70, 230, 90)))), ('Shoulder', 'SHOULDER', (134, 34, 24), (('REGULAR', '4.89', (255, 74, 40)), ('PLUS', '5.09', (255, 74, 40)), ('DIESEL', '5.19', (70, 230, 90)))))]; trailmap(); waves(); lights()
    ok = build(THINGS, SCANS, SIGNS, 300, ('Green', 'White')); d = json.load(open(f'{OUT}/parts.json')); d['skins'] = list(dict.fromkeys(d['skins'] + ['SignMap', 'LitTimberline', 'LitNorthwoods', 'LitShoulder', 'LitTobacco', 'LitCoffee'] + more)); json.dump(d, open(f'{OUT}/parts.json', 'w'), indent=1); sys.exit(0 if ok else 1)
