"""Builds what stands at the canyon's stops: its two gas stations as the browser game has them, whole, and a steel diner of the fifties above the sea.
    python tools/unreal/canyon_parts.py unreal/Import/Props unreal/Import/StopParts [name ...]        (after stop_parts.py and more_parts.py, whose tools and surfaces it uses)
Buildings face the road at -X. Metres, Z up, 0 on the ground."""
from more_parts import *
from PIL import ImageFilter

ALL = lambda m, C: True
def canopy(k, name):
    station(k, 'canopy', ALL)
    for x, y, t in ((-7.87, 0, 0), (0, 12.92, -90), (0, -12.92, 90)):
        with k.at(x, y, 5.8, t): station(k, name, ALL)
def desert_shop(k):
    station(k, 'shop', ALL)
    with k.at(-6.14, 0, 4.55): station(k, 'mart', ALL)
def totem(k, name):
    with k.at(0, 0, 0, 90): station(k, 'totem', ALL)
    [board(k, 'Lit' + name, (s * .24, 0, 7.0), (s, 0, 0), 3.1, 4.4) for s in (-1, 1)]

# ---- the diner
def outline(x, y, r, n=10):
    """A rectangle with round corners, half x by half y: places and the way out at each, anticlockwise, closed."""
    P, N = [], []
    for cx, cy, a0 in ((x - r, y - r, 0), (-x + r, y - r, 90), (-x + r, -y + r, 180), (x - r, -y + r, 270)):
        for a in np.radians(np.linspace(a0, a0 + 90, n + 1)): d = V3(np.cos(a), np.sin(a), 0); P.append(V3(cx, cy, 0) + d * r); N.append(d)
    return np.array(P + P[:1]), np.array(N + N[:1])
def sweep(k, slot, path, profile, smooth=False):
    """Draws a line of (outwards, up) along a path: walls, ribs, ledges and tubes."""
    P, N = path; q = np.array(profile, 'f8'); m = len(P); run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; t = np.diff(q, axis=0); n = np.c_[t[:, 1], -t[:, 0]]; n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9); up = np.r_[0, np.cumsum(np.linalg.norm(t, axis=1))]
    if smooth: e = np.r_[n[:1], n]; f = np.r_[n, n[-1:]]; soft = e + f; closed = np.allclose(q[0], q[-1]); soft[0] = soft[-1] = (n[0] + n[-1]) if closed else soft[0]; soft /= np.linalg.norm(soft, axis=1, keepdims=True)
    for j in range(len(t)):
        a, b = (soft[j], soft[j + 1]) if smooth else (n[j], n[j]); V = np.concatenate([P + N * q[i][0] + Z1 * q[i][1] for i in (j, j + 1)]); W = np.concatenate([N * v[0] + Z1 * v[1] for v in (a, b)]); U = np.concatenate([np.c_[run, np.full(m, up[i])] for i in (j, j + 1)]); s = np.arange(m - 1); T = np.r_[np.c_[s, s + 1, s + m + 1], np.c_[s, s + m + 1, s + m]]; f_ = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); k.add(slot, V, W, U, T if (f_ * W[T[:, 0]]).sum() < 0 else T[:, ::-1])
def tube(o, z, r, n=10): return [(o + r * np.cos(a), z + r * np.sin(a)) for a in np.linspace(-np.pi, np.pi, n + 1)]
def flat(k, slot, path, z, o=0., up=1):
    P, N = path; V = np.r_[[(0, 0, z)], P + N * o + Z1 * z]; m = len(P); T = np.array([(0, i + 1, i + 2) for i in range(m - 1)]); f = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); T = T if f[:, 2].sum() * up < 0 else T[:, ::-1]; k.add(slot, V, [(0, 0, up)] * len(V), V[:, :2], T)
def diner(k):
    X, Y, R = 3.1, 9.3, 1.5; path = outline(X, Y, R); lo, hi, top = 1.22, 2.55, 3.05
    sweep(k, 'Stone', path, [(.06, -.6), (.06, .28), (.0, .30)]); ribs = [(.02 + .017 * abs(np.sin(v * np.pi)), .30 + v * .082) for v in np.linspace(0, 9, 55)]; sweep(k, 'G_alu', path, ribs, True)  # a stone foot, ribs of rolled steel
    sweep(k, 'G_red', path, [(.045, 1.04), (.05, 1.05), (.05, 1.15), (.045, 1.16)]); sweep(k, 'G_alu', path, [(0, 1.16), (.09, 1.17), (.09, 1.2), (0, lo)])
    sweep(k, 'G_alu', path, [(-.02, hi), (.05, hi), (.05, hi + .05), (.03, hi + .06)]); sweep(k, 'G_red', path, [(.03, hi + .06), (.03, top)]); [sweep(k, 'G_alu', path, tube(.032, hi + z, .012, 6), True) for z in (.16, .28, .40)]
    sweep(k, 'G_alu', path, [(.03, top), (.34, top + .02), (.36, top + .05), (.36, top + .3), (.33, top + .33), (-.2, top + .36), (-.2, top + .2)]); flat(k, 'Tar', path, top + .2, -.19); flat(k, 'G_inwhite', path, top - .12, -.06, -1)
    sweep(k, 'G_pink', path, tube(.40, top + .09, .016, 8), True); sweep(k, 'G_cyan', path, tube(.40, top + .24, .016, 8), True)
    # the windows: posts of steel, panes between them, right round the bends
    P, N = path; run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; at = lambda s: (V3(*[np.interp(s % run[-1], run, P[:, i]) for i in range(3)]), unit(V3(*[np.interp(s % run[-1], run, N[:, i]) for i in range(3)]))); n = 34; S_ = np.linspace(0, run[-1], n + 1)
    for s in S_[:-1]: p, o = at(s); x = np.cross(Z1, o); k.box('G_alu', p - o * .01 + Z1 * (lo + hi) / 2, (.035, .035, (hi - lo) / 2), (x, o, Z1), .006)
    for a, b in zip(S_, S_[1:]):
        for i in range(4): p, q = at(a + (b - a) * i / 4)[0], at(a + (b - a) * (i + 1) / 4)[0]; o = at(a + (b - a) * (i + .5) / 4)[1]; k.pane(p + Z1 * lo, q - p, Z1 * (hi - lo)) if np.dot(np.cross(q - p, Z1), o) > 0 else k.pane(q + Z1 * lo, p - q, Z1 * (hi - lo))
    # inside: tiles, a counter with stools, the kitchen wall behind it, benches by the windows
    flat(k, 'G_tiles', path, .42, -.05); k.box('G_inwall', (1.35, 0, 1.75), (.05, Y - .5, 1.3), None, .002); k.box('G_alu', (1.28, 0, 1.95), (.03, 5.4, .42), None, .004); k.box('G_goods', (1.22, 0, 2.52), (.07, 5.2, .18), None, .004)
    k.box('G_red', (.42, 0, .92), (.24, 5.6, .48), None, .03); k.box('G_inwhite', (.38, 0, 1.43), (.36, 5.75, .025), None, .01); k.box('G_alu', (.38, 0, 1.43), (.375, 5.77, .017), None, .006)
    for y in np.arange(-5.2, 5.3, .8): rod(k, 'G_alu', (-.32, y, .42), (-.32, y, 1.08), .035, .03, 12); rod(k, 'G_alu', (-.32, y, .42), (-.32, y, .46), .19, .17, 20); rod(k, 'G_alu', (-.32, y, 1.08), (-.32, y, 1.13), .185, None, 24); rod(k, 'G_red', (-.32, y, 1.13), (-.32, y, 1.21), .18, .16, 24)
    for y in np.arange(-7.4, 7.5, 1.85):
        if abs(y) < 1.2: continue
        k.box('G_inwhite', (-2.3, y, 1.16), (.55, .36, .022), None, .008); rod(k, 'G_alu', (-2.3, y, .42), (-2.3, y, 1.14), .04, None, 12)
        for s in (-1, 1): k.box('G_red', (-2.3, y + s * .66, .74), (.55, .22, .13), None, .05); k.box('G_red', (-2.3, y + s * .85, 1.12), (.55, .06, .42), None, .045); k.box('G_alu', (-2.3, y + s * .66, .52), (.5, .19, .1), None, .01)
        rod(k, 'G_black', (-2.3, y, top - .14), (-2.3, y, 2.3), .008, None, 8); rod(k, 'G_red', (-2.3, y, 2.32), (-2.3, y, 2.16), .05, .19, 24); rod(k, 'G_warm', (-2.3, y, 2.175), (-2.3, y, 2.165), .165, None, 24)
    for x in (-.6, .7): k.box('G_glow', (x, 0, top - .15), (.09, Y - 1.4, .02), None, .004)
    # the way in: a little steel porch with glass doors and two steps
    x0 = -X - 1.35; k.box('G_alu', ((x0 - X) / 2, 0, 2.86), ((X + x0) / -2 + .16, 1.32, .14), None, .05); k.box('G_red', ((x0 - X) / 2, 0, 3.03), ((X + x0) / -2 + .08, 1.24, .05), None, .02); k.box('Stone', ((x0 - X) / 2 - .1, 0, .12), ((X + x0) / -2 + .2, 1.3, .3), None, .02); [k.box('Stone', (x0 - .5 - i * .34, 0, .18 - i * .16), (.19, 1.15, .1 + .02 * i), None, .015) for i in range(2)]
    for y in (-1.18, -.04, .04, 1.18): k.box('G_alu', (x0 + .05, y, 1.56), (.04, .04, 1.16), None, .008)
    for s in (-1, 1):
        for x in (x0 + .05, -X - .05): k.box('G_alu', (x, s * 1.18, 1.56), (.04, .04, 1.16), None, .008)
        k.box('G_alu', ((x0 - X) / 2, s * 1.18, .62), ((X + x0) / -2 - .06, .02, .2), None, .004); k.box('G_alu', (x0 + .05, s * .61, .62), (.02, .55, .2), None, .004); k.box('G_alu', (x0 - .03, s * .16, 1.5), (.014, .014, .32), None, .004); a = V3(x0 + .05, s * .04, .82); w = V3(0, s * 1.1, 0); b = V3(x0 + .09, s * 1.18, .82); v = V3(-X - x0 - .14, 0, 0); h = Z1 * 1.86
        k.pane(a, w, h) if np.dot(np.cross(w, h), -X1) > 0 else k.pane(a + w, -w, h); k.pane(b, v, h) if np.cross(v, h)[1] * s > 0 else k.pane(b + v, -v, h)
    # its name on the roof, and what a kitchen needs up there
    z = top + 1.75
    for s in (-1, 1): board(k, 'LitDiner', (-1.6 + s * .13, 0, z), (s, 0, 0), 5.6, 2.1)
    k.box('G_black', (-1.6, 0, z), (.12, 2.84, 1.09), None, .03)
    for y in (-2.1, 0, 2.1): rod(k, 'G_dark', (-1.6, y, top + .2), (-1.6, y, z - 1.0), .05, None, 12); rod(k, 'G_dark', (-.5, y, top + .2), (-1.5, y, z), .03, None, 8)
    for x, y, a, b, h in ((1.4, 5.2, .8, 1.1, .5), (1.5, -4.6, .7, .7, .62)): k.box('G_alu', (x, y, top + .3 + h), (a, b, h), None, .03); rod(k, 'G_black', (x, y, top + .3 + 2 * h), (x, y, top + .36 + 2 * h), min(a, b) * .7, None, 28); [k.box('G_dark', (x - a - .004, y, top + .45 + h * t), (.006, b * .85, .018), None, .002) for t in np.linspace(.1, 1.6, 9)]
    for y in (1.0, 1.9): rod(k, 'G_alu', (2.2, y, top + .1), (2.2, y, top + 1.25), .14, None, 18); rod(k, 'G_alu', (2.2, y, top + 1.35), (2.2, y, top + 1.5), .24, .05, 18)
    k.box('G_inwall', (X + .75, -3.0, 1.35), (.75, 2.4, 1.6), None, .02); k.box('G_alu', (X + 1.52, -3.0, 1.1), (.02, .48, 1.03), None, .01); k.box('Tar', (X + .8, -3.0, 2.99), (.9, 2.55, .05), None, .01)  # the back door
def diner_sign(k):
    """Seen from far down the road: the name on two steel posts, what there is to eat under it, and an arrow of lamps over it."""
    for y in (-1.5, 1.5): rod(k, 'G_dark', (0, y, -.8), (0, y, 8.3), .13, .11, 20); k.stones([(-.45, y, -.3), (.45, y, -.3)], .75, .8)
    for s in (-1, 1): board(k, 'LitDiner', (s * .2, 0, 7.0), (s, 0, 0), 5.0, 1.875); board(k, 'LitMenu', (s * .16, 0, 5.0), (s, 0, 0), 3.4, 1.7)
    k.box('G_black', (0, 0, 7.0), (.19, 2.56, .98), None, .03); k.box('G_black', (0, 0, 5.0), (.15, 1.75, .89), None, .03)
    pts = [V3(0, y, 8.05 + .75 * np.sin((y + 2.4) / 4.8 * np.pi)) for y in np.linspace(-2.4, 2.4, 17)]
    for a, b in zip(pts, pts[1:]): k.beam('G_red', a, b, .3, .16, sag=0); [rod(k, 'G_warm', (a + b) / 2 + X1 * s * .15, (a + b) / 2 + X1 * s * .19, .04, .03, 12) for s in (-1, 1)]

def neon(name, W, H, lines, ground=(16, 22, 30), edge=None):
    """Letters of bent glass tube on a dark painted board: (text, size, colour, how far down)."""
    font = lambda s, b: ImageFont.truetype(next(p for p in (f'C:/Windows/Fonts/{b}', 'C:/Windows/Fonts/arialbd.ttf', '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf') if os.path.exists(p)), s); base = Image.new('RGB', (W, H), ground); glow = Image.new('RGB', (W, H)); core = Image.new('RGB', (W, H)); g, c, d = ImageDraw.Draw(glow), ImageDraw.Draw(core), ImageDraw.Draw(base)
    for x in range(0, W, 64): d.line((x, 0, x, H), fill=tuple(int(v * .7) for v in ground), width=2)
    if edge: [q.rounded_rectangle((i, i, W - i, H - i), 40, outline=edge, width=w) for q, i, w in ((g, 26, 14), (c, 28, 9))]
    for text, size, col, y, face in lines:
        f = font(size, face); at = (W / 2, H * y); w = max(3, size // 26); g.text(at, text, font=f, fill=col, anchor='mm', stroke_width=w * 2, stroke_fill=col); c.text(at, text, font=f, fill=tuple(int(v * .16) for v in col), anchor='mm', stroke_width=w, stroke_fill=tuple(min(255, int(v * .55 + 118)) for v in col))
    a = np.asarray(base, 'f4') + np.asarray(glow.filter(ImageFilter.GaussianBlur(W / 60)), 'f4') * .55; m = np.asarray(core, 'f4'); k_ = m.max(2, keepdims=True) / 255; Image.fromarray(np.clip(a * (1 - k_) + m, 0, 255).astype('u1')).convert('RGBA').save(f'{OUT}/T_Lit{name}_C.png', compress_level=3); Image.new('RGBA', (64, 64), (128, 128, 90, 255)).save(f'{OUT}/T_Lit{name}_M.png')

THINGS = dict(CanopySummit=lambda k: canopy(k, 'name0'), CanopyCoast=lambda k: canopy(k, 'name1'), DesertShop=desert_shop, DesertPumps=lambda k: station(k, 'pumps', ALL), TotemSummit=lambda k: totem(k, 'Summit'), TotemCoast=lambda k: totem(k, 'Coast'), Diner=diner, DinerSign=diner_sign, ArchRim=lambda k: arch(k, 'SignRim'), SignBluff=lambda k: sign(k, 'SignBluff'), SignEagle=lambda k: sign(k, 'SignEagle'))
SIGNS = dict(SignRim=[('CANYON RIM', 246, .37), ('ELEVATION 443 FT', 120, .71)], SignBluff=[('BLUFF POINT', 236, .37), ('OCEAN OVERLOOK', 126, .71)], SignEagle=[('EAGLE PASS', 250, .37), ('MOUNTAIN ROAD  ·  STEEP GRADES', 92, .71)])
if __name__ == '__main__':
    if not only or 'skins' in only:
        lit('Summit', 'SUMMIT', (120, 40, 26), (('REGULAR', '4.59', (255, 74, 40)), ('PLUS', '4.79', (255, 74, 40)), ('DIESEL', '4.95', (70, 230, 90)))); lit('Coast', 'COASTLINE', (18, 62, 92), (('REGULAR', '4.65', (255, 74, 40)), ('PLUS', '4.85', (255, 74, 40)), ('DIESEL', '4.99', (70, 230, 90))))
        neon('Diner', 2048, 768, [('Seaside', 250, (70, 215, 255), .27, 'BRUSHSCI.TTF'), ('DINER', 400, (255, 64, 96), .66, 'ariblk.ttf')], edge=(255, 180, 70)); neon('Menu', 1024, 512, [('OPEN 24 HOURS', 104, (255, 74, 60), .22, 'arialbd.ttf'), ('BURGERS  ·  SHAKES  ·  PIE', 62, (255, 214, 120), .53, 'arialbd.ttf'), ('OCEAN VIEW', 86, (90, 220, 255), .80, 'arialbd.ttf')])
    ok = build(THINGS, {}, SIGNS, 500, ()); d = json.load(open(f'{OUT}/parts.json')); d['skins'] = list(dict.fromkeys(d['skins'] + ['LitSummit', 'LitCoast', 'LitDiner', 'LitMenu'])); json.dump(d, open(f'{OUT}/parts.json', 'w'), indent=1); sys.exit(0 if ok else 1)
