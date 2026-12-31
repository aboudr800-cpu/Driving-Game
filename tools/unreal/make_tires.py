"""The skins of the six tires: colour, slopes and dullness of walls and treads. The walls are drawn here afresh in millimetres, an eighth of a millimetre to the dot; what has to lie where the shape has its cuts (blocks of the shoulder, brand, pattern of the tread) comes from the height pictures of the browser game (src/tires).
    python tools/unreal/make_tires.py <checkout with src/tires> unreal/Import/Tires [kinds]       (needs numpy, scipy and pillow)
Places as in Wheels/WheelShape: U round the tire, V from the rim (or the outer shoulder) on, the first row of a picture at V = 0. A wall's picture goes twice round. _C colour, _N slopes along U and V, _M dullness, how much light gets there."""
import os, sys, numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as nd
SRC, OUT = sys.argv[1:3]; ONLY = sys.argv[3:]; os.makedirs(OUT, exist_ok=True); HERE = os.path.dirname(os.path.abspath(__file__)) + '/pictures'; W, H, TURN = 8192, 1024, np.pi * 310
PAINT = dict(track=0xf2a516, drift=0xd9dbdc, drag=0xe9e8e2, slick=0xe6e3d8); WALL = dict(street=68, semi=64, track=66, drift=66, drag=100, slick=130); TREAD = dict(street=(66, 2), semi=(34, 1), track=(64, 8), drift=(52, 2), drag=(64, 8), slick=(64, 8)); SCUFF = dict(track=.012, drag=.03, drift=.10, slick=.045); WORN = dict(track=.60, drag=.66, slick=.72)
# The small print of the walls. The size is written by the game (RideWheels.cpp), since it changes with every slider: the place for it stays free, see Size in Wheels/Fit.inc.
LAW = 'SAFETY WARNING  SERIOUS INJURY MAY RESULT FROM TIRE FAILURE DUE TO UNDERINFLATION OR OVERLOADING  FOLLOW OWNER\'S MANUAL OR PLACARD IN VEHICLE  EXPLOSION OF TIRE RIM ASSEMBLY DUE TO IMPROPER MOUNTING  NEVER EXCEED 275 kPa TO SEAT BEADS'
PLY = 'TREAD  2 STEEL + 2 POLYESTER + 1 POLYAMIDE   SIDEWALL  2 POLYESTER'; LOAD = 'MAX LOAD 775 KG (1709 LBS)  AT 340 kPa (50 PSI) MAX PRESS'
srgb = lambda x: np.where(x <= .0031308, x * 12.92, 1.055 * np.maximum(x, 1e-9) ** (1 / 2.4) - .055)
def load(n): return np.asarray(Image.open(f'{HERE}/{n}.webp' if n.startswith('slick') else f'{SRC}/src/tires/{n}.webp').convert('RGB')).astype('f4')[::-1] / 255
soft = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1)); mix = lambda a, b, t: a + (b - a) * t; v3 = lambda *c: np.array(c, 'f4'); E = lambda a: a[..., None]
def big(a, shape, r=.7): z = (shape[0] / a.shape[0], shape[1] / a.shape[1]); return nd.gaussian_filter(nd.zoom(a, z, order=3, mode='grid-wrap', grid_mode=True), (r * z[0] * .5, r * z[1] * .5), mode=('nearest', 'wrap'))
def far(mask, mm): # millimetres into the shape, less than nothing outside of it, smooth between the dots
    m = np.pad(mask, ((0, 0), (64, 64)), 'wrap') > .5; d = nd.distance_transform_edt(m, sampling=mm) - nd.distance_transform_edt(~m, sampling=mm); return nd.gaussian_filter(d[:, 64:-64], .8).astype('f4')
def cloud(shape, mm, size, seed, stretch=1.): # soft noise without a seam round the tire, 0 to 1; size in millimetres
    r = np.random.default_rng(seed); n = (max(2, round(shape[0] * mm[0] / size)), max(2, round(shape[1] * mm[1] / size / stretch))); a = nd.zoom(r.random(n).astype('f4'), (shape[0] / n[0], shape[1] / n[1]), order=3, mode='grid-wrap', grid_mode=True)[:shape[0], :shape[1]]; return np.clip(a, 0, 1)
fine = lambda shape, seed, r=.8: (lambda a: a / a.std())(nd.gaussian_filter(np.random.default_rng(seed).normal(size=shape).astype('f4'), r, mode='wrap'))
def slope(h, mm): return (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / (2 * mm[1]), np.gradient(np.pad(h, ((1, 1), (0, 0)), 'edge'), axis=0)[1:-1] / mm[0]
def words(text, high, mm, font='bahnschrift.ttf', space=.12, wide=1., lean=0.): # letters so many millimetres high, as a mask in dots of the picture
    S = 4; f = ImageFont.truetype(f'C:/Windows/Fonts/{font}', 200); y0, y1 = f.getbbox('H')[1::2]; x = 0; at = []
    for c in text: at.append(x); x += f.getlength(c) + space * 200 * .5
    i = Image.new('L', (int(x) + 120, y1 + 60)); d = ImageDraw.Draw(i); [d.text((a + 40, 0), c, 255, f) for a, c in zip(at, text)]; i = i.crop((0, y0 - 20, i.size[0], y1 + 20)); k = high / (y1 - y0)
    if lean: i = i.transform(i.size, Image.AFFINE, (1, lean, -lean * i.size[1] / 2, 0, 1, 0), Image.BICUBIC)
    return np.asarray(i.resize((max(1, int(i.size[0] * k * wide / mm[1])), max(1, int(i.size[1] * k / mm[0]))), Image.LANCZOS)).astype('f4')[::-1] / 255
def lay(to, m, u, up, mm, start=False): # up: their middle; u: their middle, or where they start
    y = int(up / mm[0] - m.shape[0] / 2); x = int(u * W - (0 if start else m.shape[1] / 2)); xs = (np.arange(m.shape[1]) + x) % W; ys = np.arange(m.shape[0]) + y; ok = (ys >= 0) & (ys < H); to[np.ix_(ys[ok], xs)] = np.maximum(to[np.ix_(ys[ok], xs)], m[ok])
def save(name, col, dx, dy, rough, ao, small=False):
    l = np.sqrt(dx * dx + dy * dy + 1); n = np.stack([-dx / l, -dy / l, 1 / l], 2) * .5 + .5; m = np.stack([rough, ao, np.zeros_like(ao)], 2); grit = np.random.default_rng(1).random(col.shape[:2] + (1,), 'f4') # half steps of eight bits are strewn, or dark rubber gets bands
    for k, a in (('C', srgb(col)), ('N', n), ('M', m)):
        i = Image.fromarray((np.clip(a, 0, 1) * 255 + grit).clip(0, 255).astype('u1')); i = i.resize((i.size[0] // 2, i.size[1] // 2), Image.BOX) if small and k != 'N' else i; i.save(f'{OUT}/T_Tire_{name}_{k}.png', compress_level=3)
        f = (srgb(col.mean(1, keepdims=True)) if k == 'C' else a.mean(1, keepdims=True)); f = f + .5 / 255; Image.fromarray((np.clip(np.repeat(f, 16, 1), 0, 1) * 255).astype('u1')).resize((16, 512), Image.BOX).save(f'{OUT}/T_Tire_{name}_fast_{k}.png')  # the same rubber turning fast: letters and blocks run into rings
edge = lambda d, w: soft(0, w, d) # a flank w millimetres wide

def wall(kind):
    L = WALL[kind]; mm = (L / H, TURN / W); sh = (H, W); up = ((np.arange(H) + .5) * mm[0])[:, None].astype('f4'); x = ((np.arange(W) + .5) * mm[1])[None].astype('f4'); pic = load(kind + '_wall'); old = big(pic[..., 0], sh); paint = big(pic[..., 1], sh, .4) if kind in PAINT else None; field = big(pic[..., 2], sh); ribs = soft(.35, .65, field)
    # The shape of the rubber, millimetres above the plain wall.
    h = np.zeros(sh, 'f4'); h += .10 * (cloud(sh, mm, 38, 3, 1.5) - .5) + .16 * (np.sin(x / TURN * 2 * np.pi * 9 + 1) * np.sin(x / TURN * 2 * np.pi * 4)) * np.exp(-((up - L * .47) / (L * .16)) ** 2) # the cords inside draw the wall in a little here and there
    cut = far(old < .19, mm) if kind in ('street', 'semi', 'drift') else None
    if cut is not None: h -= 1.25 * edge(cut + .25, .8); h += np.where(cut > .8, .10 * np.abs(((x + up * .6) / 1.6) % 1 * 2 - 1), 0) # blocks of the shoulder, fine ribs at the bottom between them
    teeth = 1 - np.abs((x / (TURN / round(TURN / .92))) % 1 * 2 - 1); h += ribs * (.42 * soft(.1, .75, teeth) - .30) # serrated fields: they swallow the light, so that the letters stand out
    tall = field.max(1) * 0 + ribs.mean(1) # rings: the ones the picture had, crisp, and finer company
    plain = np.median(old, axis=1); ring = (plain > .46) & (np.arange(H) * mm[0] < L * .97) & (tall < .5)
    lab, n = nd.label(ring)
    for k in range(1, n + 1):
        ys = np.where(lab == k)[0]; c, w = (ys.mean() + .5) * mm[0], max(.7, len(ys) * mm[0] * .8); h += .38 * soft(w / 2 + .22, w / 2 - .12, np.abs(up - c))
        for s in (-1, 1): h += .13 * soft(.34, .12, np.abs(up - c - s * (w / 2 + 1.05)))
    for c in np.arange(1.2, 3.6, .8): h += .16 * soft(.36, .1, np.abs(up - c)) # where it sits against the rim
    bead = np.exp(-((up - 8.2) / 3.4) ** 2); h += .07 * bead * np.abs(((x) / (TURN / 720)) % 1 * 2 - 1) # the bead that guards the rim is finely milled
    brand = far(np.where(up < L * .93, old, 0) > (.62 if kind in ('street', 'semi') else .56) if paint is None else paint > .5, mm); high = .80 if paint is None else .5; print = np.zeros(sh, 'f4')
    if paint is None: # rings are no letters
        solid = nd.binary_opening(brand > .3, iterations=2); lab, n = nd.label(solid); size = nd.find_objects(lab); keep = np.zeros(n + 1, bool); keep[1:] = [(s[1].stop - s[1].start) * mm[1] < 60 and (s[0].stop - s[0].start) * mm[0] > 3 for s in size]; near = nd.binary_dilation(keep[lab], iterations=9); brand = np.where(near, brand, -9)
    h = mix(h, high, edge(brand + .12, .42)); h -= .22 * (edge(brand + 1.15, .4) - edge(brand + .22, .3)) * (brand > -3); h -= .16 * edge(brand - .75, .35) if paint is None else 0 # raised, a line drawn round them, their faces sunk a little inside a rim
    lines = [(LAW, .30, L * .775 if kind not in ('drag', 'slick') else L * .84, 1.55), (PLY, .55, L * .265, 1.9), (LOAD, .27, L * .265, 1.9), (dict(street='DOT SL4T GT7K 3426', semi='DOT SL9R LT2C 2926', drift='DOT SL6D SW3F 3126').get(kind, 'SL-R  COMPOUND S2  BATCH 0426'), .062, L * .272, 3.1), (dict(street='TREADWEAR 300  TRACTION AA  TEMPERATURE A', semi='TREADWEAR 100  TRACTION A  TEMPERATURE A', drift='TREADWEAR 200  TRACTION A  TEMPERATURE A').get(kind, 'FOR RACING USE ONLY   NOT FOR HIGHWAY USE'), .80, L * .265, 2.3), ('RADIAL  TUBELESS', .02, L * .62, 2.6), ('E4  0243817-S2WR2', .905, L * .62, 2.2), ('MADE IN USA', .41, L * .62, 2.0)]
    for t, a, b, q in lines: lay(print, words(t, q, mm, 'bahnschrift.ttf', .2, 1.05), a, b, mm, True)
    p = far(print > .5, mm); h = np.maximum(h, 0) * 0 + mix(h, h + .34, edge(p + .10, .22))
    rng = np.random.default_rng(7); pips = np.zeros(sh, 'f4') # the mould breathes through small holes, which leave a pip, and is closed along a seam
    for c in (L * .17, L * .42, L * .70):
        for a in np.arange(0, 1, 1 / 11) + rng.random() * .05: yy = int(c / mm[0]); xx = int(a * W); s = 12; g = np.hypot((np.arange(-s, s) * mm[0])[:, None], (np.arange(-s, s) * mm[1])[None]); ys = np.arange(yy - s, yy + s); xs = np.arange(xx - s, xx + s) % W; pips[np.ix_(ys, xs)] = np.maximum(pips[np.ix_(ys, xs)], soft(.62, .34, g))
    pips *= (brand < -1) & (p < -.8); h += .45 * pips
    for a in (.118, .618): h += .10 * soft(.16, .05, np.abs(x - a * TURN)) * (brand < -.5)
    seam = L - 1.3; h += .12 * soft(.3, .1, np.abs(up - seam)); body = h.copy()
    g1, g2 = fine(sh, 11, .9), fine(sh, 12, 2.6); h += .0032 * g1 + .0075 * g2 # the mould's own grain
    rub = np.zeros(sh, 'f4') # scuffs: along the tire, where the wall stands out furthest
    for k in range(70): c = L * rng.normal(.50 if k % 3 else .86, .07); a, q, w = rng.random() * TURN, rng.uniform(4, 46), rng.uniform(.10, .5); dxs = (x - a + TURN / 2) % TURN - TURN / 2; rub = np.maximum(rub, soft(q, q * .4, np.abs(dxs)) * soft(w, w * .2, np.abs(up - c - .012 * dxs * rng.normal())) * rng.uniform(.25, .9))
    rub *= soft(-.2, .5, h) * np.clip(.5 + .5 * g2, 0, 1); h -= .02 * rub
    wide = nd.gaussian_filter(body, (1.1 / mm[0], 1.1 / mm[1]), mode=('nearest', 'wrap')); low, top = np.clip((wide - body) * 1.5, 0, 1), np.clip((body - wide) * 1.8, 0, 1); dust = np.clip(low * 1.1 * (.45 + .9 * cloud(sh, mm, 9, 5)) + .55 * soft(.5, .85, cloud(sh, mm, 60, 6, 2)) * soft(L * .35, L, up), 0, 1); brown = soft(.35, .8, cloud(sh, mm, 90, 8, 2.2))
    c = mix(v3(.036, .0363, .037), v3(.047, .0452, .0425), E(brown)) * E(1 + .07 * g2.clip(-2, 2)); c = mix(c, v3(.105, .097, .085), E(dust * .5)); c *= E((1 - .12 * top) * (1 - .35 * ribs)); c = mix(c, v3(.090, .090, .088), E(rub * .55)); rough = .56 + .05 * g2.clip(-2, 2) * .5 + .035 * g1.clip(-2, 2) * .5 - .13 * top + .22 * dust + .12 * rub + .10 * ribs - .05 * brown
    if paint is not None: # laid on with a roller: thick, a little uneven, worn thin on the edges
        hue = PAINT[kind]; on = soft(-.05, .16, brand) * mix(1, .82, soft(.55, .9, cloud(sh, mm, 5, 9)) * soft(1.2, .2, brand)) * (1 - .75 * rub); coat = v3(*(((hue >> s & 255) / 255) ** 2.2 for s in (16, 8, 0))) * E(.88 + .05 * g2.clip(-2, 2) * .5 - .16 * dust); c = mix(c, coat, E(on)); rough = mix(rough, .52 + .04 * g2.clip(-2, 2) * .5, on); h += .03 * on
    ao = np.clip(1 - 1.15 * np.clip(wide - body, 0, .75), .25, 1) * mix(1, .72, ribs * soft(.7, .1, teeth)) * mix(.4, 1, soft(-.5, 3, up)); dx, dy = slope(h, mm); save(kind + '_wall', c, dx.clip(-2.5, 2.5), dy.clip(-2.5, 2.5), rough, ao, small=paint is None)

def tread(kind):
    P, N = TREAD[kind]; pic = load(kind + '_tread'); sh = (2048, 1024); turn = 2 * np.pi * 345 / P * N; mm = (290 / sh[0], turn / sh[1]); o = big(pic[..., 0], sh, .5); worn = big(pic[..., 1], sh); mark = big(pic[..., 2], sh); up = ((np.arange(sh[0]) + .5) * mm[0])[:, None]; x = ((np.arange(sh[1]) + .5) * mm[1])[None]
    deep = 8. if N <= 2 else .9; h = np.minimum(o, 1.) * deep; h = np.minimum(h, nd.gaussian_filter(h, (.7 / mm[0], .7 / mm[1]), mode=('nearest', 'wrap')) + .28); top = soft(deep * .72, deep * .9, h); g1, g2, g3 = fine(sh, 21, .9), fine(sh, 22, 2.4), cloud(sh, mm, 14, 23)
    if kind in ('street', 'semi'): # hair-thin cuts that give water a way, only in the blocks
        s = np.abs(((x + up * .35 + .9 * np.sin(up / 2.1)) / (turn / (N * (5 if kind == 'street' else 7)))) % 1 - .5) * turn / (N * (5 if kind == 'street' else 7)); inner = nd.minimum_filter(top, (int(3 / mm[0]), int(3 / mm[1])), mode=('nearest', 'wrap')); h -= .9 * soft(.32, .16, s) * soft(.4, .9, inner) * (kind == 'street')
    drag = nd.gaussian_filter1d(np.random.default_rng(24).normal(size=sh).astype('f4'), 9, axis=1, mode='wrap'); drag = nd.gaussian_filter1d(drag, .9, axis=0); drag /= drag.std(); wave = np.sin((up + 2.2 * (g3 - .5) * 6) * 0 + (x + 3 * (g3 - .5)) / 1.35 * 2 * np.pi / (turn / 1.35) * round(turn / 1.35)); grit = np.random.default_rng(25).random(sh); chunk = soft(.9975, .9995, nd.gaussian_filter(grit, 1.1, mode='wrap') / nd.gaussian_filter(grit, 1.1, mode='wrap').max())
    rough_ = top * worn; body = h.copy(); h = h + .007 * g1 + top * (.013 * g2 + .012 * drag) + .030 * rough_ * wave * soft(.35, .8, g3) - .25 * chunk * top # rubbed by the road: grains, streaks along the way it runs, small waves across it
    wide = nd.gaussian_filter(body, (2.4 / mm[0], 2.4 / mm[1]), mode=('nearest', 'wrap')); low = np.clip((wide - body) / max(1.2, deep * .35), 0, 1); down = np.clip((deep - body) / deep, 0, 1) if N <= 2 else low; dirt = soft(.35, .8, cloud(sh, mm, 8, 26)); stones = (nd.gaussian_filter(grit[::-1], 1.6, mode='wrap')); stones = soft(stones.mean() + 2.6 * stones.std(), stones.mean() + 3.4 * stones.std(), stones) * soft(.5, .8, down)
    c = mix(v3(.034, .034, .0342), v3(.044, .0432, .0418), E(g3)); c = mix(c, v3(.074, .0725, .0695), E(np.clip(rough_ * (.45 + .22 * g2 * .5 + .2 * drag * .5), 0, 1))); c = mix(c, v3(.095, .086, .074), E(soft(.2, .9, down) * (.25 + .55 * dirt))); c = mix(c, v3(.030, .030, .030), E(mark * .4)); c = mix(c, v3(.20, .185, .165), E(stones * .8))
    rough = mix(.66, WORN.get(kind, .82), rough_) + .04 * g1.clip(-2, 2) * .5 + .05 * g2.clip(-2, 2) * .5; rough = mix(rough, .94, soft(.2, .9, down)); ao = (1 - .68 * soft(0, .85, down)) * (1 - .5 * low); dx, dy = slope(h, mm); save(kind + '_tread', c, dx.clip(-1.6, 1.6), dy.clip(-1.6, 1.6), rough, ao)
for kind in ONLY or WALL: wall(kind); tread(kind); sys.stdout.write(kind + '\n'); sys.stdout.flush()
