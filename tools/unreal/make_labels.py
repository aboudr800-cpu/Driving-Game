"""Paints the labels of the four beers, their caps, and the cigarette packs behind the counter. Needs a folder with these fonts (all under the Open Font License or Apache, from github.com/google/fonts): Rye, AlfaSlabOne, BebasNeue, Yellowtail, Ultra, PlayfairDisplaySC-Bold.
    python tools/unreal/make_labels.py <fonts> tools/unreal/labels        (the pictures are kept in the repository, so this is only for changing them)"""
import glob, math, sys, numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
FONTS, OUT = sys.argv[1:3]; K = 2; W, H = 2048 * K, 820 * K; rng = np.random.default_rng(4)
font = lambda n, s: ImageFont.truetype(glob.glob(f'{FONTS}/{n}*')[0], int(s * K))
def paper(col, w=W, h=H, grain=5): n = np.asarray(Image.fromarray((rng.random((h // 4, w // 4)) * 255).astype('u1')).resize((w, h), Image.BICUBIC), 'f4') / 255 - .5; return Image.fromarray(np.clip(np.array(col, 'f4') + n[..., None] * grain * 2, 0, 255).astype('u1'))
def word(d, xy, t, f, fill, track=0, edge=None, thick=0, anchor='mm'):
    if track:
        w = sum(f.getlength(c) + track * K for c in t) - track * K; x = xy[0] - w / 2
        for c in t: d.text((x, xy[1]), c, font=f, fill=fill, anchor='l' + anchor[1], stroke_width=thick * K, stroke_fill=edge); x += f.getlength(c) + track * K
    else: d.text(xy, t, font=f, fill=fill, anchor=anchor, stroke_width=thick * K, stroke_fill=edge)
def arc(im, t, f, fill, cx, cy, r, mid=-90, track=0, inside=False):
    """Letters along a circle."""
    total = sum(f.getlength(c) + track * K for c in t); a = math.radians(mid) - (total / r / 2) * (-1 if inside else 1)
    for c in t:
        w = f.getlength(c) + track * K; a += w / r / 2 * (-1 if inside else 1); s = int(f.size * 2); q = Image.new('L', (s, s)); ImageDraw.Draw(q).text((s / 2, s / 2), c, font=f, fill=255, anchor='mm'); q = q.rotate(-math.degrees(a) - 90 + (180 if inside else 0), Image.BICUBIC); x, y = cx + r * math.cos(a), cy + r * math.sin(a); im.paste(Image.new('RGB', (s, s), fill), (int(x - s / 2), int(y - s / 2)), q); a += w / r / 2 * (-1 if inside else 1)
def ridge(d, base, high, rough, col, x0=0, x1=W, seed=0, peaks=6):
    r = np.random.default_rng(seed); x = np.linspace(x0, x1, 400); y = np.zeros(400)
    for o in range(1, 7): k = peaks * 2 ** (o - 1); y += np.interp(x, np.linspace(x0, x1, k + 1), r.random(k + 1) - .5) * high / 1.75 ** (o - 1) * (1 if o < 3 else rough)
    d.polygon([(x0, H), *[(float(a), base * K - float(b) * K) for a, b in zip(x, y)], (x1, H)], fill=col); return x, base * K - y * K
def pine(d, x, y, h, col):
    for i in range(7): t = i / 7; w = h * (.07 + .19 * t); a = y - h + h * t * .92; d.polygon([(x, a - h * .06), (x - w, a + h * .20), (x - w * .35, a + h * .15), (x + w * .35, a + h * .15), (x + w, a + h * .20)], fill=col)
    d.rectangle((x - h * .02, y - h * .1, x + h * .02, y), fill=col)
def rays(d, cx, cy, r0, r1, n, col, wide=.5):
    for i in range(n): a, b = 2 * math.pi * (i - wide / 2) / n, 2 * math.pi * (i + wide / 2) / n; d.polygon([(cx + r0 * math.cos(a), cy + r0 * math.sin(a)), (cx + r1 * math.cos(a), cy + r1 * math.sin(a)), (cx + r1 * math.cos(b), cy + r1 * math.sin(b)), (cx + r0 * math.cos(b), cy + r0 * math.sin(b))], fill=col)
def sides(im, d, ink, strong, story, batch):
    """What stands on the back: a few lines about the beer, the bars, the small print."""
    x = 300 * K; f = font('Playfair', 25)
    for i, t in enumerate(story): d.text((x, (190 + i * 38) * K), t, font=f, fill=ink, anchor='mm')
    word(d, (x, 455 * K), strong, font('Bebas', 46), ink, 3); d.rectangle((x - 150 * K, 505 * K, x + 150 * K, 635 * K), fill=(250, 250, 246)); q = np.random.default_rng(len(batch)); p = x - 135 * K
    while p < x + 130 * K: w = int(q.choice([2, 3, 4, 6]) * K); d.rectangle((p, 517 * K, p + w, 612 * K), fill=(12, 12, 12)); p += w + int(q.choice([2, 3, 4, 5]) * K)
    d.text((x, 622 * K), batch, font=font('Bebas', 15), fill=(12, 12, 12), anchor='mm'); x = W - 300 * K; f = font('Playfair', 17)
    for i, t in enumerate(('GOVERNMENT WARNING: (1) According to the', 'Surgeon General, women should not drink alcoholic', 'beverages during pregnancy because of the risk of', 'birth defects. (2) Consumption of alcoholic beverages', 'impairs your ability to drive a car or operate', 'machinery, and may cause health problems.')): d.text((x, (250 + i * 27) * K), t, font=f, fill=ink, anchor='mm')
    word(d, (x, 470 * K), 'OR 10c   CA CRV   WA', font('Bebas', 30), ink, 2); word(d, (x, 520 * K), '12 FL OZ  355 ML', font('Bebas', 36), ink, 3); word(d, (x, 575 * K), 'PLEASE RECYCLE', font('Bebas', 22), ink, 3)
def finish(im, name): im.resize((2048, 820), Image.LANCZOS).save(f'{OUT}/label_{name}.png', optimize=True)
M = W // 2
# ---- Timberline: a sunrise over ridges of firs, in the forest's own greens
im = paper((236, 226, 200)); d = ImageDraw.Draw(im); d.ellipse((M - 250 * K, 90 * K, M + 250 * K, 590 * K), fill=(226, 158, 58)); rays(d, M, 340 * K, 270 * K, 900 * K, 48, (228, 206, 160), .5); d.ellipse((M - 250 * K, 90 * K, M + 250 * K, 590 * K), fill=(226, 158, 58))
for i, (b, h, c) in enumerate(((420, 210, (142, 160, 140)), (505, 170, (84, 118, 100)), (590, 130, (38, 78, 62)))):
    x, y = ridge(d, b, h, 1.2, c, seed=11 + i, peaks=5 + i)
    for k in range(18, 400, 5 - i): r = rng.random(); pine(d, float(x[k]) + r * 14 * K, float(y[k]) + 12 * K, (26 + 24 * i + 26 * r) * K, c)
d.rectangle((0, 600 * K, W, H), fill=(20, 48, 38)); word(d, (M, 678 * K), 'TIMBERLINE', font('Alfa', 142), (240, 230, 204), 6, (12, 30, 24), 5); word(d, (M, 775 * K), 'MOUNTAIN LAGER', font('Bebas', 52), (226, 158, 58), 16); arc(im, 'BREWED WHERE THE TREES GIVE UP', font('Bebas', 40), (120, 70, 24), M, 345 * K, 205 * K, -90, 5)
d.rectangle((0, 0, W, 20 * K), fill=(20, 48, 38)); d.rectangle((0, 26 * K, W, 31 * K), fill=(226, 158, 58)); [d.rounded_rectangle((x - 262 * K, 140 * K, x + 262 * K, 655 * K), 18 * K, fill=(236, 226, 200)) for x in (300 * K, W - 300 * K)]; sides(im, d, (24, 44, 36), 'ALC. 4.5% BY VOL.', ('Cold fermented for forty days', 'in a shed at five thousand feet.', 'Crisp, golden, and gone', 'before the fire is.'), '0 71492 30045 8'); finish(im, 'timberline')
# ---- Black Bear: nearly black, letterpress silver, a bear's head
im = paper((24, 21, 20), grain=4); d = ImageDraw.Draw(im); g = (198, 184, 156); o = (184, 74, 36)
for r in (330, 316): d.ellipse((M - r * K, 375 * K - r * K, M + r * K, 375 * K + r * K), outline=g, width=(7 if r == 330 else 2) * K)
def bear(cx, cy, s, c, dark):
    e = lambda x, y, a, b, f: d.ellipse((cx + (x - a) * s, cy + (y - b) * s, cx + (x + a) * s, cy + (y + b) * s), fill=f)
    for q in (-1, 1): e(q * 88, -92, 40, 40, c); e(q * 88, -90, 22, 22, dark)
    e(0, 0, 122, 116, c)
    for q in (-1, 1): d.polygon([(cx + q * 122 * s, cy + 10 * s), (cx + q * 150 * s, cy + 62 * s), (cx + q * 112 * s, cy + 58 * s), (cx + q * 118 * s, cy + 108 * s), (cx + q * 74 * s, cy + 92 * s), (cx + q * 60 * s, cy + 136 * s), (cx, cy + 112 * s), (cx, cy)], fill=c); e(q * 46, -18, 13, 11, dark); d.line((cx + q * 26 * s, cy - 42 * s, cx + q * 72 * s, cy - 32 * s), fill=dark, width=int(9 * s))
    e(0, 52, 56, 46, dark); e(0, 50, 49, 40, c); d.polygon([(cx - 27 * s, cy + 24 * s), (cx + 27 * s, cy + 24 * s), (cx + 12 * s, cy + 48 * s), (cx, cy + 54 * s), (cx - 12 * s, cy + 48 * s)], fill=dark); d.line((cx, cy + 52 * s, cx, cy + 72 * s), fill=dark, width=int(6 * s)); d.arc((cx - 26 * s, cy + 54 * s, cx, cy + 84 * s), 10, 150, fill=dark, width=int(6 * s)); d.arc((cx, cy + 54 * s, cx + 26 * s, cy + 84 * s), 30, 170, fill=dark, width=int(6 * s))
    for i in range(90): a = i / 90 * 6.283; r0 = 118 + 8 * rng.random(); d.line((cx + r0 * .98 * s * math.cos(a), cy + r0 * .96 * s * math.sin(a), cx + (r0 + 12) * s * math.cos(a + .04), cy + (r0 + 12) * s * math.sin(a + .04)), fill=c, width=int(4 * s))
bear(M, 325 * K, 1.28 * K, g, (24, 21, 20)); arc(im, 'SMALL BATCH  *  OAT & ROASTED BARLEY', font('Bebas', 38), o, M, 375 * K, 286 * K, -90, 5); d.rectangle((M - 520 * K, 505 * K, M + 520 * K, 668 * K), fill=o); d.rectangle((M - 508 * K, 517 * K, M + 508 * K, 656 * K), outline=(24, 21, 20), width=3 * K); word(d, (M, 588 * K), 'BLACK BEAR', font('Ultra', 118), (244, 234, 212), 3); word(d, (M, 722 * K), 'OATMEAL STOUT', font('Rye', 58), g, 8)
sides(im, d, g, 'ALC. 6.2% BY VOL.', ('Thick as fog, dark as the', 'last mile to the summit.', 'Coffee, cocoa, and a little', 'smoke from somewhere.'), '0 71492 30062 5'); finish(im, 'blackbear')
# ---- Pass Summit: a road that climbs into a hot sky
im = paper((245, 238, 222)); d = ImageDraw.Draw(im); bands = ((224, 74, 44), (238, 122, 48), (246, 168, 66), (250, 206, 120))
for i, c in enumerate(bands): d.rectangle((0, (40 + i * 92) * K, W, (132 + i * 92) * K), fill=c)
d.ellipse((M - 150 * K, 150 * K, M + 150 * K, 450 * K), fill=(252, 240, 214)); ridge(d, 400, 230, 1.5, (94, 52, 84), seed=5, peaks=4); ridge(d, 500, 160, 1.3, (52, 34, 66), seed=8, peaks=6)
pts = [(M - 420 * K, H), (M - 60 * K, 640 * K), (M + 170 * K, 560 * K), (M - 40 * K, 490 * K), (M + 26 * K, 425 * K)]
for w, c in ((210, (30, 24, 40)), (10, (250, 206, 120))):
    for i in range(240): t = i / 239 * 4; k = min(3, int(t)); u = t - k; u = u * u * (3 - 2 * u); x = pts[k][0] + (pts[k + 1][0] - pts[k][0]) * u; y = pts[k][1] + (pts[k + 1][1] - pts[k][1]) * (t - k); r = w / 2 * K * (1 - t / 4) ** 1.5 + K; (w > 50 or i % 12 < 7) and d.ellipse((x - r, y - r * .45, x + r, y + r * .45), fill=c)
word(d, (M, 262 * K), 'PASS', font('Alfa', 128), (52, 34, 66), 22); word(d, (M, 384 * K), 'SUMMIT', font('Alfa', 150), (252, 244, 226), 10, (52, 34, 66), 6); d.rectangle((M - 330 * K, 690 * K, M + 330 * K, 770 * K), fill=(224, 74, 44)); word(d, (M, 731 * K), 'WEST COAST IPA', font('Bebas', 66), (252, 244, 226), 10); d.rectangle((0, 0, W, 30 * K), fill=(52, 34, 66))
q = Image.new('RGB', (W, H)); q.paste(im)
for x in (300 * K, W - 300 * K): d.rounded_rectangle((x - 262 * K, 140 * K, x + 262 * K, 660 * K), 18 * K, fill=(245, 238, 222))
sides(im, d, (52, 34, 66), 'ALC. 6.8% BY VOL.', ('Pine, grapefruit, and thin air.', 'Dry hopped twice, because once', 'did not get us over the top.', 'Elevation 591 feet of flavor.'), '0 71492 30068 7'); finish(im, 'passsummit')
# ---- Old Sawmill: a saw blade on kraft paper
im = paper((190, 148, 100), grain=9); d = ImageDraw.Draw(im); ink = (58, 28, 18); red = (150, 40, 26); cx, cy, r = M, 350 * K, 275 * K; tooth = []
for i in range(36): a = 2 * math.pi * i / 36; tooth += [(cx + r * math.cos(a), cy + r * math.sin(a)), (cx + (r + 34 * K) * math.cos(a + .06), cy + (r + 34 * K) * math.sin(a + .06)), (cx + r * math.cos(a + .10), cy + r * math.sin(a + .10))]
d.polygon(tooth, fill=ink); d.ellipse((cx - 246 * K, cy - 246 * K, cx + 246 * K, cy + 246 * K), fill=(214, 178, 128)); d.ellipse((cx - 236 * K, cy - 236 * K, cx + 236 * K, cy + 236 * K), outline=ink, width=4 * K); arc(im, 'THE  OLD  MILL  BREWING  CO.', font('Bebas', 44), ink, cx, cy, 200 * K, -90, 6); arc(im, 'EST. 1921', font('Bebas', 44), red, cx, cy, 200 * K, 90, 8, True)
for s in (-1, 1):
    a = math.radians(38 * s); u, v = (math.sin(a), -math.cos(a)), (math.cos(a), math.sin(a)); P = lambda x, y: (cx + (u[0] * y + v[0] * x) * K, cy - 40 * K + (u[1] * y + v[1] * x) * K); d.line((*P(0, -120), *P(0, 118)), fill=ink, width=13 * K); d.polygon([P(-10 * s, 70), P(-62 * s, 58), P(-74 * s, 96), P(-62 * s, 132), P(-10 * s, 120)], fill=red)
d.rectangle((M - 640 * K, 500 * K, M + 640 * K, 665 * K), fill=red); [d.polygon([(M + s * 640 * K, 500 * K), (M + s * 720 * K, 500 * K), (M + s * 680 * K, 582 * K), (M + s * 720 * K, 665 * K), (M + s * 640 * K, 665 * K)], fill=(110, 26, 18)) for s in (-1, 1)]; word(d, (M, 584 * K), 'OLD SAWMILL', font('Rye', 128), (244, 226, 190), 4); word(d, (M, 728 * K), 'AMBER ALE', font('Alfa', 62), ink, 14)
sides(im, d, ink, 'ALC. 5.3% BY VOL.', ('Copper, caramel, toasted bread.', 'Made beside the old burner', 'by people who still have', 'all ten fingers.'), '0 71492 30053 1'); finish(im, 'oldsawmill')
# ---- caps, four in a square, and six packs of cigarettes side by side: front, 480 x 740 each
S = 512; cap = Image.new('RGB', (S * 4, S * 4)); d = ImageDraw.Draw(cap)
for i, (bg, fg, t, f) in enumerate((((20, 48, 38), (226, 158, 58), 'T', 'Alfa'), ((24, 21, 20), (198, 184, 156), 'BB', 'Ultra'), ((224, 74, 44), (252, 244, 226), 'PS', 'Alfa'), ((150, 40, 26), (244, 226, 190), 'OS', 'Rye'))): x, y = (i % 2 * 2 + 1) * S, (i // 2 * 2 + 1) * S; d.rectangle((x - S, y - S, x + S, y + S), fill=bg); d.ellipse((x - 430, y - 430, x + 430, y + 430), outline=fg, width=18); d.text((x, y + 10), t, font=ImageFont.truetype(glob.glob(f'{FONTS}/{f}*')[0], 420 if len(t) == 1 else 300), fill=fg, anchor='mm')
cap.resize((1024, 1024), Image.LANCZOS).save(f'{OUT}/caps.png', optimize=True)
A = Image.new('RGB', (480 * 6, 740)); d = ImageDraw.Draw(A); F = lambda n, s: ImageFont.truetype(glob.glob(f'{FONTS}/{n}*')[0], s)
for i, (a, b, c, t, u, f) in enumerate((((246, 244, 238), (160, 24, 30), (30, 30, 30), 'Kentucky', 'Ace', 'Playfair'), ((120, 36, 26), (232, 214, 170), (232, 214, 170), 'REDWOOD', 'FULL FLAVOR', 'Rye'), ((234, 228, 210), (28, 58, 96), (28, 58, 96), 'MILL No.7', 'LIGHTS', 'Alfa'), ((24, 72, 58), (240, 240, 230), (240, 240, 230), 'SPRUCE', 'MENTHOL', 'Bebas'), ((22, 22, 24), (200, 164, 88), (200, 164, 88), 'NOCTURNE', 'BLACK', 'Playfair'), ((244, 200, 60), (40, 30, 22), (40, 30, 22), 'Dust Devil', 'FILTERS', 'Yellowtail'))):
    x = i * 480; d.rectangle((x, 0, x + 480, 740), fill=a); d.rectangle((x, 0, x + 480, 205), fill=b if i in (0, 2, 5) else a); d.line((x, 208, x + 480, 208), fill=(0, 0, 0), width=2); d.polygon([(x + 240, 250), (x + 330, 330), (x + 240, 410), (x + 150, 330)], outline=b, width=8); d.text((x + 240, 480), t, font=F(f, next(z for z in range(96, 20, -2) if F(f, z).getlength(t) < 404)), fill=c, anchor='mm'); d.text((x + 240, 560), u, font=F('Bebas', 44), fill=b, anchor='mm'); d.rectangle((x + 24, 24, x + 456, 716), outline=b if i not in (0, 2, 5) else c, width=3); d.text((x + 240, 672), '20 CLASS A CIGARETTES', font=F('Bebas', 28), fill=c, anchor='mm')
A.save(f'{OUT}/packs.png', optimize=True)
