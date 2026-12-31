"""The skins of the six tires, from the height pictures of the browser game (src/tires): colour, slopes and dullness of walls and treads, as its own shader works them out.
    python tools/unreal/make_tires.py <checkout with src/tires> unreal/Import/Tires        (needs numpy and pillow)
Places as in Wheels/WheelShape: U round the tire, V from the rim (or the outer shoulder) on, the first row of a picture at V = 0. _C colour, _N slopes along U and V, _M dullness, how much light gets there."""
import os, sys, numpy as np
from PIL import Image
SRC, OUT = sys.argv[1:3]; os.makedirs(OUT, exist_ok=True); PAINT = dict(track=0xf2a516, drift=0xd9dbdc, drag=0xe9e8e2, slick=0xe6e3d8); WALL = dict(street=68, semi=64, track=66, drift=66, drag=100, slick=130); TREAD = dict(street=(66, 2), semi=(34, 1), track=(64, 8), drift=(52, 2), drag=(64, 8), slick=(64, 8)); SCUFF = dict(track=.012, drag=.03, drift=.10, slick=.045); WORN = dict(track=.60, drag=.66, slick=.72); HERE = os.path.dirname(os.path.abspath(__file__)) + '/pictures'  # slick: the one real drag cars wear, which the browser game does not have
load = lambda n: np.asarray(Image.open(f'{HERE}/{n}.webp' if n.startswith('slick') else f'{SRC}/src/tires/{n}.webp').convert('RGB')).astype('f4')[::-1] / 255
soft = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1)); mix = lambda a, b, t: a + (b - a) * t
def blur(a, r): # round the tire it goes on for ever, across it ends
    k = np.ones(2 * r + 1) / (2 * r + 1); a = np.pad(a, ((r, r), (0, 0)), 'edge'); a = np.apply_along_axis(lambda v: np.convolve(v, k, 'valid'), 0, a); a = np.pad(a, ((0, 0), (r, r)), 'wrap'); return np.apply_along_axis(lambda v: np.convolve(v, k, 'valid'), 1, a)
def slope(h, mm): dy = np.gradient(np.pad(h, ((1, 1), (0, 0)), 'edge'), axis=0)[1:-1] * h.shape[0] / mm[1]; dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2 * h.shape[1] / mm[0]; return dx, dy
grain = load('grain')
def rubber(shape, mm): # the skin of the rubber, a picture 90 mm wide laid over and over
    H, W = shape; n = max(1, round(mm[0] / 90)); x = (np.arange(W) + .5) / W * n * 512; y = (np.arange(H) + .5) / H * mm[1] / 90 * 512; return grain[y.astype(int)[:, None] % 512, x.astype(int)[None] % 512]
def save(name, col, dx, dy, rough, ao):
    srgb = np.where(col <= .0031308, col * 12.92, 1.055 * np.maximum(col, 1e-9) ** (1 / 2.4) - .055); l = np.sqrt(dx * dx + dy * dy + 1); n = np.stack([-dx / l, -dy / l, 1 / l], 2) * .5 + .5; m = np.stack([rough, ao, np.zeros_like(ao)], 2)
    for k, a in (('C', srgb), ('N', n), ('M', m)): Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype('u1')).save(f'{OUT}/T_Tire_{name}_{k}.png')
v3 = lambda *c: np.array(c, 'f4')
for kind in WALL:
    pic = load(kind + '_wall'); mm = (np.pi * 310, WALL[kind]); g = rubber(pic.shape[:2], mm); h = pic[..., 0] * 1.6 - .6; wide = blur(h, 8); dx, dy = slope(h, mm); low, high = np.clip((wide - h) * 1.1, 0, 1), np.clip((h - wide) * 1.6, 0, 1); rub = np.clip(.5 + (g[..., 0] - .5) * 1.3 + (g[..., 2] - .5) * .5, 0, 1); E = lambda a: a[..., None]
    c = mix(v3(.0185, .0187, .0190), v3(.0225, .0226, .0227), E(rub)); c = mix(c, v3(.036, .0352, .034), E(low * .5)) * E(1 - .12 * high) * E(1 - .58 * pic[..., 2]); hue = PAINT.get(kind); paint = pic[..., 1] * (hue is not None); paint = paint * soft(.15, .75, pic[..., 1]) * mix(.9, 1, soft(.18, .5, g[..., 0] + (g[..., 2] - .5) * .5))
    if hue is not None: coat = v3(*(((hue >> s & 255) / 255) ** 2.2 for s in (16, 8, 0))) * E(.86 + .14 * g[..., 1]) * mix(v3(.90, .885, .86), v3(1, 1, 1), E(soft(.2, .6, g[..., 0]))); c = mix(c, coat, E(paint))
    v = np.linspace(0, 1, pic.shape[0], dtype='f4')[:, None]; rough = mix(mix(mix(.62, .50, high) + (g[..., 1] - .5) * .13 + (rub - .5) * .07 + low * .2, .60, paint * .7), .97, pic[..., 2]); ao = (1 - .62 * low) * mix(1, .62, pic[..., 2]) * mix(.45, 1, soft(-.01, .055, v)); k = 1 - .35 * pic[..., 2]; save(kind + '_wall', c, dx * k, dy * k, rough, ao)
    P, N = TREAD[kind]; pic = load(kind + '_tread'); mm = (2 * np.pi * 345 / P * N, 290); g = rubber(pic.shape[:2], mm); h = pic[..., 0]; wide = blur(h, 4); deep = (2.5, .6) if N > 2 else (8, 1); dx, dy = (np.clip(s * deep[0], -1.5, 1.5) for s in slope(h, mm)); sc = SCUFF.get(kind, .05); down = np.clip((deep[1] - h) / deep[1], 0, 1); slit = np.clip((wide - h) * 2.2 * deep[1], 0, 1); worn = pic[..., 1]; dirt = soft(.45, .85, g[..., 0] + (g[..., 2] - .5) * .4)
    c = mix(v3(.0180, .0181, .0183), v3(.0225, .0225, .0225), E(g[..., 0])); c = mix(c, mix(v3(.0255, .0254, .0252), v3(.0385, .0380, .0370), E(np.clip(g[..., 0] * .6 + g[..., 2] * sc * 4, 0, 1))), E(worn)); c = mix(c, v3(.043, .040, .036), E(soft(.25, .8, down) * (.35 + .5 * dirt))); c = mix(c, v3(.022, .022, .022), E(pic[..., 2] * .5))
    rough = mix(mix(.68, WORN.get(kind, .78), worn) + (g[..., 1] - .5) * .12 + (g[..., 2] - .5) * sc * worn, .92, np.clip(down * 1.5, 0, 1)); save(kind + '_tread', c, dx, dy, rough, (1 - .60 * soft(0, .85, down)) * (1 - .55 * slit))
print('skins of 6 tires in', OUT)
