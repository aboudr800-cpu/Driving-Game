from PIL import Image, ImageDraw, ImageFont, ImageFilter; import numpy as np
from scipy.ndimage import gaussian_filter
F='/home/user/Driving-Game/src/fonts/'; import glob, subprocess
def font(sz, bold=True):
    for p in ('/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed-Bold.ttf','/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf','/usr/share/fonts/truetype/liberation/LiberationSansNarrow-Bold.ttf'):
        try: return ImageFont.truetype(p, sz)
        except OSError: pass
    return ImageFont.load_default(sz)
def normal(H, su, sv, path, wrap=('wrap','nearest'), q=92):  # height in metres, metres per pixel each way
    gx = (np.roll(H, -1, 1) - np.roll(H, 1, 1)) / (2 * su); gy = np.gradient(H, axis=0) / sv; n = np.dstack([-gx, gy, np.ones_like(H)]); n /= np.linalg.norm(n, axis=2, keepdims=True); Image.fromarray(((n * .5 + .5) * 255 + .5).astype('uint8')).save(path, quality=q, method=5)
rng = np.random.default_rng(5)
# Sidewall: seen flat, u once round, v from the rim (bottom) to the shoulder (top).
W, Hh, ss = 8192, 384, 1; C = 2 * np.pi * .305; Hm = .088; su, sv = C / W, Hm / Hh
im = Image.new('L', (W, Hh), 0); d = ImageDraw.Draw(im)
def put(text, u, v, size, spread=1.):  # v: 0 rim, 1 shoulder, of the middle of the letters; size in metres
    px = int(size / sv); f = font(px); wpx = sum(f.getlength(c) for c in text); t = Image.new('L', (int(wpx) + 8, px + 10), 0); ImageDraw.Draw(t).text((4, 0), text, 255, font=f); bb = t.getbbox(); t = t.crop(bb); w = int(t.width * sv / su * spread); t = t.resize((max(1, w), t.height), Image.LANCZOS); im.paste(255, (int(u * W - w / 2), int((1 - v) * Hh - t.height / 2)), t)
for k in (0, .5):
    put('SLIPSTREAM', k + .14, .56, .0235, 1.2); put('R1 SPORT', k + .29, .56, .0165, 1.25); put('275/35 ZR20 (102Y) XL', k + .405, .60, .0098, 1.15); put('DOT 4W8K  2326   TREADWEAR 180  TRACTION AA  TEMPERATURE A', k + .27, .30, .0042, 1.1); put('EXTRA LOAD   MAX LOAD 850 KG   MAX PRESS 350 KPA   TUBELESS RADIAL', k + .07, .30, .0042, 1.1); put('OUTSIDE', k + .47, .33, .0062, 1.2)
letters = np.asarray(im.filter(ImageFilter.GaussianBlur(.7)), float) / 255
v = 1 - (np.arange(Hh) + .5) / Hh; u = np.arange(W) / W; U, V = np.meshgrid(u, v); H = letters * .00085
band = lambda a, b, s=.006: np.clip((V - a) / s, 0, 1) * np.clip((b - V) / s, 0, 1)
H += .0005 * band(.405, .415) + .0005 * band(.735, .745) + .0004 * band(.235, .242)
fine = (np.sin(U * 2 * np.pi * 720) > 0) * band(.76, .83, .01) * .00045; H += gaussian_filter(fine, (0, .6), mode='wrap')            # a knurled band under the shoulder
H += gaussian_filter(rng.standard_normal(H.shape), 1.1, mode='wrap') * .000035
normal(H, su, sv, 'out/side_n.webp'); r = .86 - .2 * letters - .05 * gaussian_filter(rng.standard_normal(H.shape), 9, mode='wrap') * 9; Image.fromarray((np.clip(r, 0, 1) * 255).astype('uint8')).resize((4096, 192), Image.LANCZOS).save('out/side_r.webp', quality=85)
# Tread: one pitch of the pattern, repeated 48 times round; across its width.
W, Hh = 512, 1024; su, sv = 2 * np.pi * .345 / 48 / W, .262 / Hh; x = (np.arange(W) + .5) / W; y = (np.arange(Hh) + .5) / Hh; X, Y = np.meshgrid(x, y); H = np.zeros((Hh, W)); y2 = Y - .5
def cut(phase, slope, half, y0, y1, depth):
    global H; e = np.abs(((X - phase - slope * (Y - y0) + .5) % 1) - .5) * W * su; m = np.clip((half - e) / .0004 + .5, 0, 1) * np.clip((Y - y0) / .004, 0, 1) * np.clip((y1 - Y) / .004, 0, 1); H = np.minimum(H, -depth * m)
cut(.2, .9, .0021, 0, .17, .006); cut(.7, .9, .0021, 0, .17, .006); cut(.3, -.9, .0021, .83, 1, .006); cut(.8, -.9, .0021, .83, 1, .006); cut(.45, 1.6, .0012, .225, .33, .004); cut(.05, -1.6, .0012, .67, .775, .004); cut(.0, 2.2, .0008, .43, .50, .003); cut(.5, 2.2, .0008, .50, .57, .003)
normal(gaussian_filter(H, .8, mode='wrap'), su, sv, 'out/tread_n.webp')
# Carbon ceramic: chopped fibres in a grey matrix, drilled. One twelfth of the disc.
W, Hh = 1024, 512; A = np.zeros((Hh, W)); 
def chop(n, L, w, g):
    j = Image.new('L', (W, Hh), 0); dr = ImageDraw.Draw(j)
    for _ in range(n): a = rng.uniform(0, np.pi); px, py = rng.uniform(0, W), rng.uniform(0, Hh); c = int(rng.uniform(40, 255)); [dr.line((px + ox - L * np.cos(a), py - L * np.sin(a), px + ox + L * np.cos(a), py + L * np.sin(a)), c, w) for ox in (-W, 0, W)]
    return np.asarray(j, float) / 255 * g
A = .19 + chop(1500, 16, 5, .10) - chop(700, 13, 4, .07) + .015 * rng.standard_normal((Hh, W)); R0, R1 = .112, .196; H = np.zeros((Hh, W)); hole = np.zeros((Hh, W))
for i, (p, q) in enumerate([(.10, .16), (.24, .38), (.38, .60), (.52, .82), (.60, .22), (.74, .44), (.88, .66), (.02, .86)]): rr = R0 + q * (R1 - R0); dx = (((np.arange(W) + .5) / W - p + .5) % 1 - .5) * 2 * np.pi / 12; dy = R0 + (1 - (np.arange(Hh) + .5) / Hh) * (R1 - R0); DX, DY = np.meshgrid(dx, dy); e = np.hypot(DX * DY, DY - rr); hole = np.maximum(hole, np.clip((.0031 - e) / .0003 + .5, 0, 1)); H -= np.clip((.0041 - e) / .001, 0, 1) * .0008
rgb = np.dstack([A * 1.0, A * .99, A * .97]) * (1 - hole[..., None] * .96); Image.fromarray((np.clip(rgb, 0, 1) ** (1 / 1.6) * 255).astype('uint8')).save('out/disc.webp', quality=90); normal(H, 2 * np.pi * .154 / 12 / W, (R1 - R0) / Hh, 'out/disc_n.webp')
Image.open('out/side_n.webp').crop((600, 0, 3400, 384)).resize((1400, 192)).save('out/look.png')
