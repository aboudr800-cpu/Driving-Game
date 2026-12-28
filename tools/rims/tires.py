# Draws the pictures for the tyres in src/tires/ from the table in src/tires/kinds.js (needs node, numpy, scipy, pillow, fonttools, brotli; the small print is set in Inter Display).
#   python tires.py [street semi track drift drag glyphs grain]
# <kind>_wall.webp: half a turn of the outer wall, rim at the bottom.  R height (0 = .6 mm deep, 1 = 1 mm raised), G where letters are painted, B where the rubber is ribbed like velvet.
# <kind>_tread.webp: N pitches of the tread, outer shoulder at the bottom.  R height (1 = surface, 0 = 8 mm deep; on the slicks 0 to 1 is only 2.5 mm, with the surface at .6), G how scrubbed the rubber is there, B dust and rubber picked up.
import json, subprocess, sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import gaussian_filter, gaussian_filter1d, zoom, map_coordinates, distance_transform_edt
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'); OUT = os.path.join(ROOT, 'src', 'tires')
JS = "import { KINDS, GLYPHS, lean, pitches } from '%s/kinds.js'; console.log(JSON.stringify({ G: GLYPHS, K: Object.fromEntries(Object.values(KINDS).map(k => [k.id, { ...k, lean: Array.from({ length: k.tread.D * 4 + 1 }, (_, i) => lean(k, i / 4)), pitches: pitches(k) }])) }))" % OUT
T = json.loads(subprocess.check_output(['node', '--input-type=module', '-e', JS])); K = T['K']; FONT = '/usr/share/fonts/opentype/inter/InterDisplay-%s.otf'
def own(name, had={}):  # the game's own typefaces, unpacked for pillow
    if name not in had: from fontTools.ttLib import TTFont; import tempfile; f = TTFont(os.path.join(ROOT, 'src', 'fonts', name + '.woff2')); f.flavor = None; had[name] = os.path.join(tempfile.mkdtemp(), name + '.ttf'); f.save(had[name])
    return had[name]
font = lambda w, px: ImageFont.truetype(own({'Logo': 'michroma', 'Race': 'barlow-700i'}[w]) if w in ('Logo', 'Race') else FONT % w, px)
sm = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
def save(name, *ch, q=None):
    a = np.dstack([(np.clip(c, 0, 1) * 255 + .5).astype('uint8') for c in (ch if len(ch) > 1 else ch * 3)]); f = os.path.join(OUT, name + '.webp'); Image.fromarray(a).save(f, **(dict(quality=q, method=6) if q else dict(lossless=True, quality=100, method=6))); print(name, a.shape, round(os.path.getsize(f) / 1024, 1), 'KB')

# ---- tread. Lengths in millimetres; a pitch is as long as it is on a tyre of 345 mm radius.
def tread(k):
    t = K[k]['tread']; N, P, D = t['N'], t['P'], t['D']; pitch = 2 * np.pi * 345 / P; W, H = (512, 1024); ss = 2; w, h = W * ss, H * ss; u = (np.arange(w) + .5) / w * N; x = (1 - (np.arange(h) + .5) / h) * D
    U, X = np.meshgrid(u, x); lean = np.interp(X, np.arange(len(K[k]['lean'])) / 4, K[k]['lean']); px = D / h; F = np.zeros((h, w)); edge = 0.45  # F: depth in mm; edge: how soft the rims of the cuts are
    def off(phase, tilt=0, x0=0, every=1): return ((U - lean - phase - tilt * (X - x0) + every / 2) % every - every / 2) * pitch   # mm along the tyre from a line that follows the pattern's lean
    def ends(a, b, fa, fb): return np.clip((X - a) / fa, 0, 1) * np.clip((b - X) / fb, 0, 1)
    def cut(e, half, a, b, d, fa=.8, fb=.8, wall=.35):  # a slot: e = distance from its middle line, half its half width (may vary)
        nonlocal F; m = np.clip((half - np.abs(e)) / wall + .5, 0, 1) * ends(a, b, fa, fb); F = np.maximum(F, d * m)
    for c, g, d in t['grooves']: i = min(1.1, g * .22); F = np.maximum(F, d * np.clip((g / 2 - np.abs(X - c)) / i, 0, 1))
    c0, cw = t['cut']
    for a, b, d, fa, fb in t['slots']: cut(off(c0 + cw / 2), cw * pitch / 2 - .1, a, b, d, max(fa, .5), max(fb, .5), .5)
    scrub = np.zeros_like(F); dust = np.zeros_like(F); rng = np.random.default_rng(len(k))
    if k == 'street':
        mid = c0 + cw / 2; sipe = lambda ph, a, b, d=5, tilt=0, wv=0: cut(off(ph, tilt, a) + wv * np.sin(X * 1.1), .42, a, b, d, 1.5, 1.5, .3)
        sipe(mid + .5, 16, 82, 4.5); 
        # Ribs: one tapered notch and one fine sipe in turn, all leaning with the pattern, so that the eye reads long calm lines.
        rib = lambda ph, a, b, foot, half: (cut(off(ph), half * (1 - .55 * np.clip(np.abs(X - foot) / 17, 0, 1)), min(foot, foot + (17 if foot == a else -17)), max(foot, foot + (17 if foot == a else -17)), 5.4, .5, .5, .5), sipe(ph, a + 1, b - 1, 4.6), sipe(ph + .5, a + 5, b - 5, 3.2))
        rib(.05, 96, 131, 96, 1.7); rib(.55, 189, 221, 221, 1.6)
        for ph, foot, way in ((.30, 143, 1), (.80, 177, -1)): e = (X - foot) * way; cut(off(ph, .006 * way, foot), 1.7 * (1 - .7 * np.clip(e / 21, 0, 1)), min(foot, foot + 21 * way), max(foot, foot + 21 * way), 5.4, .5, .5, .5)  # the middle rib runs through unbroken, bitten into from both sides in turn
        sipe(mid + .5, 231, 276, 4.5); 
        for c, g, d in t['grooves']:  # wear bars across the grooves, once in the picture
            F = np.where((np.abs(X - c) < g / 2 - .9) & (np.abs(((U + N / 2) % N - N / 2)) * pitch < 3), np.minimum(F, d - 1.6), F)
        scrub = .25 * sm(20, 34, X) * sm(D - 20, D - 34, X)
    if k == 'semi':
        for ph, a, b in ((.90, 42, 88), (.90, 200, 246)): cut(off(ph), 1.1, a, b, 3.8, 3, 3, .5)
        cut(off(.15, .006, 128), 2.1 * (1 - .4 * np.abs(X - 143) / 22), 126, 160, 5, 3, 3, .5); cut(off(.65, .006, 128), 2.1 * (1 - .4 * np.abs(X - 143) / 22), 126, 160, 5, 3, 3, .5)
        for ph in (.02, .27, .52, .77):  # wear holes: two sizes, as on tyres made for time attack
            for c in (28, 98, 190, 258): F = np.maximum(F, 3 * np.clip((1.5 - np.hypot(off(ph), X - c)) / .35 + .5, 0, 1))
        scrub = .5 * sm(16, 30, X) * sm(D - 16, D - 30, X)
    if k == 'drift':
        sipe = lambda ph, a, b, d=5, tilt=0: cut(off(ph, tilt, a), .5, a, b, d, 1.5, 1.5, .3); mid = c0 + cw / 2
        for ph in (mid + .37, mid + .63): sipe(ph, 32, 98, 4); sipe(ph, D - 98, D - 32, 4)
        cut(off(mid + .5), 2.6 * (1 - .55 * np.clip((X - 26) / 40, 0, 1)), 8, 66, 5, 5, 3, .5); cut(off(mid + .5), 2.6 * (1 - .55 * np.clip((D - X - 26) / 40, 0, 1)), D - 66, D - 8, 5, 3, 5, .5)
        for a, b in ((110, 132), (158, 180)): cut(off(mid), 3.0 * (1 - .5 * np.abs(X - (110 if a == 110 else 180)) / 22), a, b, 6, .5, 2.5, .5)     # arrow cuts into the middle rib
        cut(off(mid + .5), 1.0, 122, 168, 4.6, 2, 2, .4); cut(X - 145, 1.1, 0, D, 3.4, .5, .5, .5)
        scrub = .45 + .55 * (1 - sm(10, 62, np.minimum(X, D - X)))
    if k == 'drag':
        for c in (108, 182): cut(X - c, .7, 0, D, 2.2, .5, .5, .4)
        scrub = .6 * sm(12, 24, X) * sm(D - 12, D - 24, X)
    # Rubber wears round at the edges of the cuts, so the last .5 mm falls away; and a worn tyre's edges are rounder still.
    soft = {'drift': 1.2, 'semi': .8}.get(k, .55); near = gaussian_filter(np.minimum(F, 3), soft / px, mode=('nearest', 'wrap')); F = np.maximum(F, near * .28)
    if k in ('track', 'drag'): return slick(k, F, scrub)
    F = gaussian_filter(F, .5, mode=('nearest', 'wrap')); q = None
    if k == 'drift':  # sliding sideways drags the skin into ridges and tears little feathers off the edges of the blocks
        E = np.minimum(X, D - X); torn = (1 - sm(22, 86, E)) * sm(4, 12, E); mm = pitch * t['N'] / w; N = lambda a, b: noise((h, w), (a / px, b / mm), rng); r = np.abs(np.sin((X * .9 + U * pitch * .10 + 2.2 * N(7, 6) + .5 * N(1.6, 1.4)))) ** .6; near = np.clip(gaussian_filter(np.minimum(F, 3), 1.6 / px, mode=('nearest', 'wrap')) - F * .9, 0, 1); F = np.maximum(F, 0) + (.55 * r * np.clip(.55 + .4 * N(6, 9), 0, 1) + .5 * near * np.clip(.4 + .8 * N(.8, .8), 0, 1)) * torn * (F < 2.2); q = 88
    down = lambda a: a.reshape(H, ss, W, ss).mean((1, 3)); F = down(F); scrub = down(scrub * np.ones_like(X)); save(k + '_tread', 1 - F / 8, np.round(scrub * 32) / 32, 0 * scrub, q=q)
def noise(shape, sig, rng): a = gaussian_filter(rng.standard_normal(shape), sig, mode='wrap'); return a / a.std()
def slick(k, F, scrub):  # an eighth of a turn, no pattern: what makes it real is the wear
    t = K[k]['tread']; D = t['D']; rng = np.random.default_rng(11 if k == 'track' else 12); W, H = 1024, 1024; L = 2 * np.pi * 345 / t['P'] * t['N']; mu, mx = L / W, D / H; x = (1 - (np.arange(H) + .5) / H) * D; u = (np.arange(W) + .5) / W * L; U, X = np.meshgrid(u, x); E = np.minimum(X, D - X)
    F = zoom(F.mean(1), H / F.shape[0], order=1)[:, None] * np.ones((1, W)); worn = sm(16, 40, E); N = lambda a, b: noise((H, W), (a / mx, b / mu), rng)  # a mm across, b mm round
    if k == 'track':
        for i, c in enumerate((50, 98, 145, 192, 240)):
            for j in (.25, .75): F = np.maximum(F, 3.6 * np.clip((1.6 - np.hypot((U - (j + .25 * (i % 2)) * L + L / 2) % L - L / 2, X - c)) / .5 + .5, 0, 1))
    # Graining: the skin rolls up into short steep waves, like sand under wind, in patches and most of all towards the shoulders.
    q = 2 * np.pi * (U / L * round(L / 2.9) + X * .035 + .30 * N(6, 5) + .16 * N(2.2, 1.6)); wave = 1 - np.abs(np.sin(q / 2)) ** .7 * 2; patch = np.clip(.35 + .55 * N(9, 20) + .5 * sm(80, 40, E) - .35, 0, 1) * worn * sm(105, 60, E); gr = wave * patch * (.17 if k == 'track' else .06)
    # Pick-up: crumbs and smears of old rubber that stick to the edges.
    crumb = N(.7, 1.9) + .5 * N(.45, .7) + .8 * N(6, 10); want = 4.6 - (3.0 if k == 'track' else 2.0) * np.exp(-((E - 26) / 15) ** 2); crumbs = np.clip((crumb - want) / .9, 0, 1); crumbs = gaussian_filter(crumbs, 1.0, mode='wrap')
    F = F + (.006 * N(.8, 60) + .012 * N(3, 24) + .022 * N(.5, .5) + .022 * N(1.3, 1.6)) * worn; hgt = 1 - (np.minimum(F, 1.5) + 1 - gr - crumbs * .75) / 2.5  # finer steps than on the others: what matters here is shallow
    scrub = worn * np.clip(.62 + .05 * N(1.6, 70) + .10 * N(14, 34) - .25 * patch, 0, 1); save(k + '_tread', hgt, scrub, np.clip(crumbs * 1.2, 0, 1), q=84)

# ---- wall. u runs over half a turn (974 mm at the height of the letters), d up the wall.
W, C = 4096, np.pi * 310
class Wall:
    def __init__(s, k):
        s.k = K[k]; s.L = s.k['wall']['L']; s.H = 384 if s.L < 80 else 512; s.mu, s.mv = C / W, s.L / s.H; s.up = np.zeros((s.H, W)); s.paint = np.zeros((s.H, W)); s.velvet = np.zeros((s.H, W)); d = (1 - (np.arange(s.H) + .5) / s.H) * s.L; s.d = d[:, None] * np.ones((1, W)); s.u = np.ones((s.H, 1)) * ((np.arange(W) + .5) / W)[None]
        at = np.array(s.k['pitches']); s.p = np.interp(s.u[0], at, np.arange(len(at)))[None] * np.ones((s.H, 1))  # which pitch of the tread stands above
    def text(s, txt, u, d, h, face='ExtraBold', wide=1.0, gap=0.0):  # a mask of letters `h` mm high, middle at u (of the half turn), d (mm)
        px = 320; f = font(face, px); logo = face == 'Logo'; bold = 17 if logo else 0; cap = f.getbbox('H', stroke_width=bold); ch = cap[3] - cap[1]; adv = [f.getlength(c) + gap * px for c in txt]; w = int(sum(adv)) + 2 * px; im = Image.new('L', (w, px * 2), 0); dr = ImageDraw.Draw(im); x = px; base = px * 1.5
        for c, a in zip(txt, adv):
            dr.text((x, base), c, 255, font=f, anchor='ls')
            if logo and c == 'S': l, t_, r_, b_ = dr.textbbox((x, base), c, font=f, anchor='ls'); mx, my = r_ - l, b_ - t_; dr.rectangle((l + mx * .7, t_ + my * .20, r_ + 1, t_ + my * .385), fill=0); dr.rectangle((l - 1, b_ - my * .385, r_ - mx * .7, b_ - my * .20), fill=0)  # shorter ends, or the bold S would close to an 8
            x += a
        if logo: im = Image.fromarray((np.clip(bold + .5 - distance_transform_edt(np.asarray(im) < 128), 0, 1) * 255).astype('uint8')); im = im.transform(im.size, Image.AFFINE, (1, .24, -.24 * base, 0, 1, 0), Image.BICUBIC); base += bold     # the name leans into the wind
        a = np.asarray(im, float) / 255
        W0, H0 = (w * h / ch * wide) / s.mu, a.shape[0] * h / ch / s.mv; big = Image.fromarray((a * 255).astype('uint8')).resize((max(1, round(W0)), max(1, round(H0))), Image.LANCZOS); a = np.asarray(big, float) / 255; rows, cols = np.nonzero(a > .02); a = a[:, cols.min():cols.max() + 1]; yb = (base - ch / 2) * h / ch / s.mv
        out = np.zeros((s.H, W)); y0 = int(round((1 - d / s.L) * s.H - yb)); x0 = int(round(u * W - a.shape[1] / 2)); ys = np.arange(a.shape[0]) + y0; ok = (ys >= 0) & (ys < s.H); out[np.ix_(ys[ok], (np.arange(a.shape[1]) + x0) % W)] = a[ok]; s.last = a.shape[1] / W; return out
    def raise_(s, m, h): s.up = np.where(m > 0, np.maximum(s.up, 0) * (1 - m) + np.minimum(s.up, 0) * (1 - m) + m * h, s.up)
    def ring(s, d, w, h, soft=.3, m=1.0): s.up = s.up + h * m * np.clip((w / 2 - np.abs(s.d - d)) / soft + .5, 0, 1)
    def band(s, a, b, soft=.5): return np.clip((s.d - a) / soft + .5, 0, 1) * np.clip((b - s.d) / soft + .5, 0, 1)
    def span(s, a, b, soft=.002): q = (s.u - a) % 1; w = (b - a) % 1; return np.clip(q / soft, 0, 1) * np.clip((w - q) / soft, 0, 1) * (q < w)
    def ribs(s, m, n=6, h=.26):  # fine ribs that swallow the light: `m` says where
        r = (np.arange(W) % n < n / 2).astype(float); s.up = np.where(m > .5, s.up - h * .5 + h * r[None], s.up); s.velvet = np.maximum(s.velvet, m)
    def clear(s, m, grow=1.0):  # room round letters
        g = np.clip(gaussian_filter(m, (grow / s.mv / 2, grow / s.mu / 2), mode=('nearest', 'wrap')) * 6, 0, 1); return 1 - g
    def small(s, txt, u, d, h=2.9, wide=1.15): s.raise_(s.text(txt, u, d, h, 'SemiBold', wide, .05), .38)
    def triangle(s, u, d, r=1.6): s.raise_(np.clip((r - np.maximum(-(s.d - d) * 1.0, (s.d - d) * .5 + np.abs(((s.u - u + .5) % 1 - .5) * C) * .87)) / .3, 0, 1), .4)
    def codes(s, d, lines, h=2.9):
        for t_, u in lines: s.small(t_, u, d, h)
    def save(s, name): save(name, np.round((s.up + .6) / 1.6 * 64) / 64, np.round(s.paint * 16) / 16, np.round(s.velvet * 8) / 8)
def feet(w, a, b, half, depth, phase, side=1, tilt=0.0, taper=0.0):  # marks at the top of the wall, one under every block of the tread
    P = w.p - phase - tilt * (w.d - a); e = np.abs((P + .5) % 1 - .5); hw = half * (1 - taper * (b - w.d) / (b - a)); return np.clip((hw - e) / .02 + .5, 0, 1) * np.clip((w.d - a) / .7, 0, 1) * (w.d < b)
RATING = {'street': 'TREADWEAR 300  TRACTION AA  TEMPERATURE A', 'semi': 'TREADWEAR 100  TRACTION A  TEMPERATURE A', 'track': 'FOR RACING USE ONLY   NOT FOR HIGHWAY USE', 'drift': 'TREADWEAR 200  TRACTION A  TEMPERATURE A', 'drag': 'FOR COMPETITION USE ONLY   DOT-R COMPOUND 17'}
CODES = {'street': 'DOT SL4T GT7K 3426', 'semi': 'DOT SL9R LT2C 2926', 'track': 'SL-R  COMPOUND S2  BATCH 0426', 'drift': 'DOT SL6D SW3F 3126', 'drag': 'DOT SL1H HS8N 2226'}
PLY = {'street': 'TREAD 2 STEEL + 2 POLYESTER + 1 NYLON   SIDEWALL 2 POLYESTER', 'semi': 'TREAD 2 STEEL + 1 POLYESTER + 2 ARAMID   SIDEWALL 1 POLYESTER', 'track': 'RADIAL   TUBELESS   MOUNT ON APPROVED RIMS ONLY', 'drift': 'TREAD 2 STEEL + 2 POLYESTER + 2 NYLON   SIDEWALL 2 POLYESTER', 'drag': 'TREAD 2 STEEL + 1 NYLON   SIDEWALL 1 POLYESTER   TUBELESS'}
LOAD = 'EXTRA LOAD   MAX PRESS 350 KPA (51 PSI)   TUBELESS   RADIAL'
WARN = 'SAFETY WARNING: SERIOUS INJURY MAY RESULT FROM TIRE FAILURE DUE TO UNDERINFLATION OR OVERLOADING. MOUNT ON CLEAN RIMS ONLY'
def basics(w, k, d1, d2):  # what every wall has: bead lines, two rows of small print, a mark for the mould
    w.ring(1.2, .8, .3); w.ring(2.6, .5, .25); w.small(CODES[k], .10, d1, 3.6, 1.25); w.small(RATING[k], .345, d1, 2.6); w.small(PLY[k], .655, d1, 2.2); w.small('MADE FOR DRIVERS   SLIPSTREAM TIRE WORKS', .905, d1, 2.2)
    w.small(WARN, .30, d2, 1.6, 1.2); w.small(LOAD, .72, d2, 2.1); w.triangle(.52, d2 + .3); w.triangle(.965, d1)
def street(w):
    basics(w, 'street', 18.2, 48.8); w.ring(22.6, .7, .45); w.ring(44.6, .7, .45); m = w.text('SLIPSTREAM', .245, 33.4, 12.4, 'Logo', 1.4, .10); half = w.last / 2; t = w.text('TARMAC GT', .60, 33.4, 9.6, 'Race', 1.6, .05); th = w.last / 2
    field = w.band(24.6, 42.4) * np.maximum(w.span(.245 - half - .025, .245 + half + .025), w.span(.60 - th - .02, .60 + th + .02)); w.ribs(field * w.clear(m, .8) * w.clear(t, .8)); w.raise_(m, .72); w.raise_(t, .6)
    w.ribs(w.band(51.6, 55.0) * 1., 6, .3); f = feet(w, 57.2, 99, .36, .5, K['street']['tread']['cut'][0] - .5 + .04, tilt=-.012); w.up -= .5 * f; w.small('OUTSIDE', .455, 33.4, 4.2, 1.3); w.small('ROTATION FREE', .955, 33.4, 2.4)
    for i in range(3): w.raise_(w.band(29.6 + i * 3.2, 31 + i * 3.2, .3) * w.span(.40 + .012 * i, .425 + .008 * i), .5)
def semi(w):
    basics(w, 'semi', 16.8, 46.4); w.ring(21.2, .6, .4); w.ring(42.4, 1.4, .5); m = w.text('SLIPSTREAM', .245, 31.6, 13.4, 'Logo', 1.4, .10); half = w.last / 2; t = w.text('LAPTIME', .575, 31.6, 11, 'Race', 1.6, .04); a = w.last / 2; t2 = w.text('RS', .575 + a + .035, 31.6, 11, 'Race', 1.7, .02)
    w.raise_(m, .8); w.raise_(t, .65); w.ribs(w.span(.575 + a + .004, .575 + a + .064, .001) * w.band(24.6, 38.6) * w.clear(t2, .7)); w.raise_(t2, .7)
    for i in range(5): w.up += .35 * w.band(24.4 + i * 3.2, 25.6 + i * 3.2, .3) * w.span(.245 + half + .008 + .006 * i, .245 + half + .04 - .003 * i)     # lines of wind behind the name
    w.ribs(w.band(49.4, 51.6) * 1., 6, .3); f = feet(w, 53.2, 99, .20, .5, .22, tilt=-.02, taper=.4) + feet(w, 53.2, 99, .20, .5, .72, tilt=-.02, taper=.4); w.up -= .55 * np.clip(f, 0, 1); w.small('OUTSIDE', .95, 31.6, 3.6, 1.3)
def track(w):
    basics(w, 'track', 14.6, 56.6); m = w.text('SLIPSTREAM', .27, 33, 16.5, 'Logo', 1.4, .10); half = w.last / 2; w.paint = np.maximum(w.paint, m); w.raise_(m, .35); t = w.text('SL', .625, 33.5, 14, 'Logo', 1.3, .10); th = w.last / 2; w.raise_(t, .35); w.paint = np.maximum(w.paint, t); n = w.text('DOWNFORCE', .625, 22.6, 4, 'Race', 1.6, .14); w.raise_(n, .3); w.paint = np.maximum(w.paint, n)
    # From the name three stripes run on round the tyre and draw together into one thin ring.
    line = w.band(43.6, 45.0, .3) * (1 - w.span(.27 - half - .012, .27 + half + .004, .001)); 
    for i, (d, a, b) in enumerate(((37.8, .008, .075), (31.6, .004, .055), (25.4, .0, .038))): line = np.maximum(line, w.band(d - 1.5, d + 1.5, .3) * w.span(.27 + half + a, .27 + half + b, .001)); line = np.maximum(line, w.band(d - 1.5, d + 1.5, .3) * w.span(.27 - half - b * .8, .27 - half - .012 + .004 * i, .001))
    w.paint = np.maximum(w.paint, line); w.raise_(line, .2); w.ring(20, .5, .3, .3, 1 - w.span(.625 - .09, .625 + .09)); w.ring(52.4, .5, .3); w.up += .12 * np.sin(w.d * 2 * np.pi / 1.6) * w.band(58.5, 65, 1.5)
def drift(w):
    basics(w, 'drift', 17.0, 47.0); w.ring(21.2, .7, .45); w.ring(44.2, .7, .45); m = w.text('SLIPSTREAM', .235, 32.6, 13, 'Logo', 1.4, .10); half = w.last / 2; w.raise_(m, .75); w.paint = np.maximum(w.paint, m); t = w.text('SIDEWAYS', .585, 32.6, 12.4, 'Race', 1.7, .05); th = w.last / 2; w.raise_(t, .7); w.paint = np.maximum(w.paint, t)
    for q, n in ((.585 - th - .012, -1), (.585 + th + .012, 1)):
        for i in range(3): e = (((w.u - q - n * i * .009 + .5) % 1 - .5) * C + (np.abs(w.d - 32.6) - 6) * .9 * n); w.raise_(np.clip((1.5 - np.abs(e)) / .4 + .5, 0, 1) * w.band(26.4, 38.8, .3), .5)   # arrows out to both sides
    w.ribs(w.band(50.4, 53.4) * 1., 6, .32); f = feet(w, 55.6, 99, .33, .5, K['drift']['tread']['cut'][0] + K['drift']['tread']['cut'][1] / 2 + .5 - .62, tilt=-.006); w.up -= .55 * f
def drag(w):
    w.ring(1.2, .8, .3); basics(w, 'drag', 12.2, 89.4); w.ring(18.5, .6, .35); w.ring(83.5, .6, .35); m = w.text('SLIPSTREAM', .26, 51, 25, 'Logo', 1.12, .10); half = w.last / 2; w.raise_(m, .9); w.paint = np.maximum(w.paint, m); t = w.text('LAUNCH', .60, 51, 19, 'Race', 1.75, .06); w.raise_(t, .8); w.paint = np.maximum(w.paint, t); w.small('DRAG RADIAL', .60, 34.5, 5, 1.5)
    # A soft wall that is wound up at every start keeps fine creases, all leaning one way, deepest in the middle of the wall.
    rng = np.random.default_rng(3); s = np.zeros((w.H, W)); field = np.sin(np.pi * np.clip((w.d - 18) / 66, 0, 1)) ** .8; a = noise((w.H, W), (30, 5), rng); lean = (w.d - 50) * .55 / w.mu; r, c = np.mgrid[0:w.H, 0:W].astype(float); a = map_coordinates(a, [r, (c + lean) % W], order=1, mode='wrap'); big = noise((w.H, W), (20, 160), rng); s = -np.clip(a - .55, 0, 1.5) * .20 * field * np.clip(.55 + .5 * big, 0, 1.3); w.up += s * (1 - .75 * w.paint)
def wall(k): w = Wall(k); globals()[k](w); w.save(k + '_wall')

def glyphs():  # letters of the size: 46 high in rows of 64, soft at the edges like cast rubber
    g = T['G']; ss = 4; f = font('Bold', 10); px = 10
    while f.getbbox('H')[3] - f.getbbox('H')[1] < g['cap'] * ss: px += 1; f = font('Bold', px)
    at, x, row = [], 2, Image.new('L', (2048 * ss, g['high'] * ss), 0); d = ImageDraw.Draw(row); base = (g['high'] + g['cap']) / 2
    for c in g['text']: a = round(f.getlength(c) / ss * 1.12) + 3; d.text(((x + 2) * ss / 1.12, base * ss), c, 255, font=f, anchor='ls'); at.append([x, a]); x += a + 2
    a = np.asarray(row, float) / 255; w = x + 2; a = map_coordinates(a, np.meshgrid(np.arange(a.shape[0]), np.arange(w * ss) / 1.12, indexing='ij'), order=1); a = a.reshape(g['high'], ss, w, ss).mean((1, 3)); a = gaussian_filter(a, .55); save('glyphs', a); print('GLYPH_AT =', json.dumps(at, separators=(',', ':')))
def grain():  # the skin of the rubber itself, one tile of 90 mm for every tyre. G fine grain, R soft patches, B scratches that run round.
    rng = np.random.default_rng(8); n = 512; g = .6 * noise((n, n), .9, rng) + .5 * noise((n, n), 2.0, rng); p = noise((n, n), 34, rng) + .7 * noise((n, n), 14, rng) + .35 * noise((n, n), 5, rng); s = noise((n, n), (.8, 26), rng) + .6 * noise((n, n), (.6, 70), rng); m = lambda a, k: np.clip(.5 + a / a.std() * k, 0, 1); save('grain', m(p, .19), m(g, .17), m(s, .19), q=80)
if __name__ == '__main__':
    for a in sys.argv[1:] or ['glyphs', 'grain', *K]:
        if a in K: tread(a); wall(a)
        else: globals()[a]()
