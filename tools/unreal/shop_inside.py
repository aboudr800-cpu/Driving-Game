"""What is inside a gas station's shop: a ceiling of hung tiles with lamps let into it, painted walls over varnished boards, a waxed floor, shelving with its price rails, lined coolers, a counter with its tills, a cash machine, a coffee corner, doors and signs. more_parts.py builds it into the shops; what is for sale is laid on the shelves by fill_shops.py, and what one bumps into is Shop/Shop.cpp's: both know the same measures.
X goes into the building, Y to the right, Z up; the door is at -4.75, the floor at .165, the ceiling at 3.30."""
import os, numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
import stop_parts
from stop_parts import SRC, OUT, V3, unit
X1, Y1, Z1 = V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1); FLOOR, CEIL, FRONT, BACK = .165, 3.30, -4.62, 3.40

# ---- what its surfaces look like. own: how much of the roughness is the picture's; worn: how much paler and darker from place to place; always: lit by day as well
def look(color, rough, metal=0, glow=(0, 0, 0), **more): return dict(color=list(color), rough=rough, metal=metal, glow=list(glow), pictures=False, room=True, worn=0) | more
SEEN = dict(pictures=True)
LOOKS = dict(
    floor=look((1, 1, 1), .30, **SEEN, own=1, bump=.55, worn=.35), wall=look((1, 1, 1), .62, **SEEN, own=.5, bump=.5, worn=.22), wallgreen=look((.50, .62, .50), .62, **SEEN, own=.5, bump=.5, worn=.22, like='wall'), pine=look((1, 1, 1), .30, **SEEN, own=.8, bump=.5, worn=.3), oak=look((1, 1, 1), .34, **SEEN, own=.8, bump=.5, worn=.2),
    mortar=look((.36, .33, .285), .95, **SEEN, own=.4, bump=1.6, worn=.7, like='wall'), beadwhite=look((.66, .65, .61), .42, worn=.25), ceil=look((1, 1, 1), .92, **SEEN, bump=.9, worn=.12), ceilold=look((1, 1, 1), .92, **SEEN, bump=.9, worn=.12), tbar=look((.70, .70, .67), .38, worn=.2), lamp=look((.75, .75, .73), .25, glow=(13, 12.3, 11), **SEEN, bump=.4, always=1),
    top=look((1, 1, 1), .22, **SEEN, own=.3, bump=.15, worn=.2), tags=look((1, 1, 1), .30, **SEEN, bump=.3), mat=look((1, 1, 1), .85, **SEEN, bump=1., worn=.4), shopprint=look((1, 1, 1), .38, **SEEN, bump=0), shoplit=look((.10, .10, .10), .16, glow=(5, 5, 5), **SEEN, bump=0, always=1),
    enamel=look((.60, .59, .55), .36, worn=.25), posblack=look((.020, .020, .021), .40, worn=.3), posgrey=look((.16, .165, .17), .42, worn=.25), brushed=look((.50, .49, .47), .30, 1, worn=.3), coolwhite=look((.62, .64, .65), .34, worn=.12), cork=look((.38, .22, .10), .95, worn=.4),
    plyellow=look((.85, .55, .02), .25), plgreen=look((.02, .28, .07), .25), plorange=look((.80, .16, .01), .25), copper=look((.55, .20, .09), .38, 1, worn=.6), paper=look((.80, .79, .75), .8), led=look((.01, .05, .01), .3, glow=(.5, 14, 1.2), always=1))
SPAN = dict(G_mortar=1.1, G_floor=1.30, G_wall=2.4, G_wallgreen=2.4, G_pine=(.9, 1.8), G_oak=(.9, 1.8), G_ceil=1.22, G_ceilold=1.22, G_top=.62, G_mat=1.2); _was = stop_parts.spread
stop_parts.spread = lambda k: np.broadcast_to(SPAN[k], 2) if k in SPAN else _was(k)

# ---- pictures: everything with letters on it, on two sheets
def font(s, kind='bold'):
    names = dict(bold=('arialbd.ttf', 'DejaVuSans-Bold.ttf'), plain=('arial.ttf', 'DejaVuSans.ttf'), wide=('impact.ttf', 'DejaVuSans-Bold.ttf'), code=('consolab.ttf', 'DejaVuSansMono-Bold.ttf'))[kind]
    return ImageFont.truetype(next(p for p in ('C:/Windows/Fonts/' + names[0], '/usr/share/fonts/truetype/dejavu/' + names[1]) if os.path.exists(p)), int(s))
def sheet(w, h, c): im = Image.new('RGB', (w, h), c); return im, ImageDraw.Draw(im)
def word(d, x, y, t, s, c, kind='bold', a='mm'): d.text((x, y), t, font=font(s, kind), fill=c, anchor=a)
def screens():
    out = {}; im, d = sheet(960, 640, (226, 231, 236)); d.rectangle((0, 0, 960, 58), fill=(24, 60, 92)); word(d, 20, 29, 'REGISTER 1', 26, 'white', a='lm'); word(d, 940, 29, 'CASHIER 04    9:42 PM', 22, (190, 210, 225), 'plain', 'rm'); d.rectangle((14, 72, 440, 500), fill='white', outline=(160, 170, 180), width=2)
    for i, (n, p) in enumerate((('COFFEE 16 OZ', '1.89'), ('TRAIL MIX', '3.49'), ('PUMP 3  UNLEADED', '42.17'), ('GUM', '1.79'))): word(d, 26, 100 + i * 36, n, 22, (30, 34, 40), 'plain', 'lm'); word(d, 428, 100 + i * 36, p, 22, (30, 34, 40), 'code', 'rm')
    d.rectangle((14, 510, 440, 626), fill=(18, 26, 34)); word(d, 28, 568, 'TOTAL', 34, (120, 235, 150), a='lm'); word(d, 428, 568, '$50.82', 58, (120, 235, 150), 'code', 'rm')
    for i, (n, c) in enumerate((('PUMPS', (36, 110, 160)), ('TOBACCO', (150, 60, 40)), ('LOTTERY', (120, 70, 150)), ('FOOD', (190, 120, 30)), ('DRINKS', (30, 130, 120)), ('ICE', (70, 130, 190)), ('PROPANE', (110, 110, 60)), ('VOID', (170, 40, 40)), ('NO SALE', (90, 96, 104)), ('CASH', (30, 130, 60)), ('CARD', (30, 100, 60)), ('PRINT', (90, 96, 104)))): x, y = 458 + i % 3 * 164, 72 + i // 3 * 140; d.rounded_rectangle((x, y, x + 152, y + 128), 10, fill=c); word(d, x + 76, y + 64, n, 24, 'white')
    out['pos'] = im; im, d = sheet(600, 180, (3, 12, 12)); word(d, 300, 58, 'WELCOME', 62, (90, 255, 225), 'code'); word(d, 300, 130, 'TOTAL   $50.82', 46, (90, 255, 225), 'code'); out['cust'] = im
    im, d = sheet(320, 220, (236, 240, 244)); d.rectangle((0, 0, 320, 40), fill=(20, 90, 140)); word(d, 160, 90, 'INSERT, SWIPE', 32, (24, 40, 60)); word(d, 160, 130, 'OR TAP', 32, (24, 40, 60)); [d.arc((150 - r, 190 - r, 150 + r, 190 + r), -45, 45, fill=(20, 90, 140), width=5) for r in (10, 20, 30)]; out['term'] = im
    im, d = sheet(800, 600, (14, 46, 110)); [d.line((0, y, 800, y), fill=(14, 46 + y // 12, 110 + y // 7)) for y in range(600)]; word(d, 400, 110, 'WELCOME', 84, 'white'); word(d, 400, 250, 'Please insert and remove', 42, 'white', 'plain'); word(d, 400, 305, 'your card to begin', 42, 'white', 'plain'); d.rounded_rectangle((250, 390, 550, 540), 16, outline='white', width=6); d.rectangle((250, 425, 550, 460), fill='white'); word(d, 400, 575, 'Withdrawal fee $3.50', 24, (170, 200, 240), 'plain'); out['atm'] = im
    im, d = sheet(1000, 400, (12, 58, 150)); d.rectangle((0, 300, 1000, 400), fill=(214, 34, 30)); word(d, 500, 155, 'ATM', 260, 'white', 'wide'); word(d, 500, 350, 'CASH  24 HOURS', 66, 'white'); out['atmtop'] = im
    im, d = sheet(640, 340, (90, 8, 6)); word(d, 320, 172, 'EXIT', 270, (255, 40, 26), 'bold'); out['exit'] = im; im, d = sheet(220, 80, (2, 10, 6)); word(d, 110, 40, '9:42', 64, (70, 255, 150), 'code'); out['mwclock'] = im
    im, d = sheet(1000, 330, (150, 20, 22)); d.rectangle((14, 14, 986, 316), outline=(255, 205, 60), width=8); word(d, 300, 95, 'MEGA PINES', 78, (255, 215, 70), 'wide'); word(d, 300, 200, 'TONIGHT\'S JACKPOT', 40, 'white'); d.rectangle((560, 60, 950, 270), fill=(12, 6, 6)); word(d, 755, 130, '$84', 120, (255, 90, 40), 'code'); word(d, 755, 230, 'MILLION', 52, (255, 90, 40), 'code'); out['lotto'] = im; return out
def prints():
    r = np.random.default_rng(5); out = {}; im, d = sheet(320, 330, (26, 27, 29))
    for i, t in enumerate('123456789*0#'): x, y = 20 + i % 3 * 96, 12 + i // 3 * 62; d.rounded_rectangle((x, y, x + 86, y + 52), 9, fill=(70, 73, 78)); word(d, x + 43, y + 26, t, 34, 'white')
    [d.rounded_rectangle((20 + i * 96, 266, 106 + i * 96, 316), 9, fill=c) for i, c in enumerate(((190, 30, 26), (220, 170, 20), (24, 140, 50)))]; out['keys'] = im
    im, d = sheet(420, 420, (120, 122, 124))
    for i, t in enumerate(('1', '2', '3', '', '4', '5', '6', '', '7', '8', '9', '', '', '0', '', '')):
        x, y = 16 + i % 4 * 100, 16 + i // 4 * 100; c = {3: (180, 40, 30), 7: (210, 170, 30), 11: (40, 140, 60)}.get(i, (186, 188, 190)); d.rounded_rectangle((x, y, x + 88, y + 88), 8, fill=c, outline=(70, 72, 74), width=3); word(d, x + 44, y + 44, t, 46, (24, 24, 26))
    out['atmkeys'] = im; im, d = sheet(1500, 1240, (30, 30, 32)); names = ('LUCKY 7s', 'CASH BLAST', 'GOLD RUSH', 'WILD CHERRY', 'TRIPLE TEN', 'BIG BUCK', 'PINE CONE\nCASH', 'HOT DICE', 'MOONSHINE\nMONEY', 'FAST FIFTY', 'DIAMOND\nMINE', 'BEAR BONUS', 'FROSTY FUN', 'TROUT\nTRIPLER', 'ACES HIGH', 'SPARE CHANGE', 'SILVER DOLLAR', 'FULL TANK', 'LUMBER\nJACKPOT', 'ROAD TRIP')
    for i, n in enumerate(names):
        x, y = 10 + i % 5 * 298, 10 + i // 5 * 308; h = r.random(); c = tuple(int(255 * v) for v in np.clip(np.abs((h * 6 + np.array((0, 4, 2))) % 6 - 3) - 1, .08, .92)); e = tuple(int(v * .45) for v in c); t = Image.new('RGB', (284, 294), c); q = ImageDraw.Draw(t)
        for a in range(0, 360, 20): q.pieslice((-160, -150, 444, 444), a, a + 10, fill=tuple(min(255, v + 34) for v in c))
        q.rectangle((14, 178, 270, 262), fill=(196, 196, 200)); [q.ellipse((22 + j * 50, 194, 62 + j * 50, 246), fill=(150, 150, 156), outline=e, width=3) for j in range(5)]; q.multiline_text((142, 84), n, font=font(50 if len(n) < 9 or '\n' in n else 40, 'wide'), fill='white', stroke_width=5, stroke_fill=e, anchor='mm', align='center'); q.rectangle((0, 266, 284, 294), fill=e); word(q, 142, 280, 'TOP PRIZE $%s' % ('500', '5,000', '10,000', '50,000')[i % 4], 20, 'white'); q.ellipse((218, 4, 280, 66), fill=(255, 220, 40)); word(q, 249, 35, '$%d' % (1, 2, 5, 10, 20)[i % 5], 32, (120, 10, 10)); im.paste(t, (x, y)); d.rectangle((x, y + 294, x + 284, y + 304), fill=(200, 200, 204)); word(d, x + 142, y + 299, str(i + 1), 11, 'black')
    out['tickets'] = im; im, d = sheet(520, 680, (250, 250, 246)); d.rectangle((0, 0, 520, 190), fill=(186, 22, 20)); word(d, 260, 95, 'WE CARD', 104, 'white', 'wide'); word(d, 260, 270, 'UNDER 40?', 78, (20, 20, 22), 'wide'); word(d, 260, 350, 'Please have your ID ready', 34, (20, 20, 22), 'plain'); d.line((40, 395, 480, 395), fill=(186, 22, 20), width=6); word(d, 260, 450, 'No tobacco or alcohol', 38, (20, 20, 22)); word(d, 260, 500, 'to anyone under 21', 38, (20, 20, 22)); word(d, 260, 600, 'It\'s the law.', 48, (186, 22, 20)); out['card'] = im
    im, d = sheet(800, 260, (54, 34, 20)); d.rectangle((14, 14, 786, 246), outline=(236, 224, 198), width=6); word(d, 400, 130, 'EMPLOYEES ONLY', 84, (240, 230, 206), 'wide'); out['staff'] = im
    im, d = sheet(520, 640, (18, 62, 128)); d.ellipse((128, 60, 188, 120), fill='white'); d.rounded_rectangle((108, 132, 208, 300), 26, fill='white'); d.rectangle((118, 290, 152, 440), fill='white'); d.rectangle((164, 290, 198, 440), fill='white'); d.rectangle((258, 60, 264, 440), fill='white'); d.ellipse((332, 60, 392, 120), fill='white'); d.polygon([(362, 126), (426, 330), (298, 330)], fill='white'); d.rectangle((330, 320, 356, 440), fill='white'); d.rectangle((368, 320, 394, 440), fill='white'); word(d, 260, 530, 'RESTROOM', 86, 'white', 'wide'); word(d, 260, 602, 'Key at the counter', 32, 'white', 'plain'); out['restroom'] = im
    im, d = sheet(560, 420, (250, 214, 30)); word(d, 280, 90, 'SMILE!', 120, (16, 16, 16), 'wide'); word(d, 280, 210, 'YOU ARE ON', 58, (16, 16, 16)); word(d, 280, 280, 'CAMERA', 72, (180, 20, 16), 'wide'); d.rounded_rectangle((200, 335, 330, 390), 10, fill=(16, 16, 16)); d.polygon([(335, 350), (375, 335), (375, 392), (335, 376)], fill=(16, 16, 16)); out['camera'] = im
    for n, a, b, c, col in (('fish', 'FISHING', '& HUNTING LICENSES', 'SOLD HERE', (20, 74, 60)), ('wood', 'FIREWOOD', 'KILN DRIED BUNDLE', '$6.99', (120, 52, 18)), ('bait', 'LIVE BAIT', 'NIGHTCRAWLERS  MINNOWS', 'ASK AT THE COUNTER', (24, 58, 104))):
        im, d = sheet(760, 1000, (246, 240, 224)); d.rectangle((0, 0, 760, 330), fill=col); word(d, 380, 165, a, 170 if len(a) < 9 else 160, (250, 244, 226), 'wide'); word(d, 380, 410, b, 54 if len(b) < 19 else 46, col); word(d, 380, 520, c, 150 if len(c) < 6 else 66, (180, 34, 22), 'wide')
        if n == 'fish': d.ellipse((150, 660, 540, 860), fill=(110, 130, 110)); d.polygon([(510, 760), (650, 670), (650, 850)], fill=(110, 130, 110)); d.ellipse((205, 725, 235, 755), fill=(20, 20, 20)); [d.ellipse((x, y, x + 14, y + 14), fill=(70, 80, 60)) for x, y in zip(r.integers(270, 480, 26), r.integers(690, 800, 26))]
        elif n == 'wood': [(d.ellipse((x, y, x + 150, y + 150), fill=(196, 150, 96), outline=(84, 50, 26), width=12), [d.ellipse((x + q, y + q, x + 150 - q, y + 150 - q), outline=(150, 104, 60), width=3) for q in (28, 46, 60)]) for x, y in ((160, 780), (310, 780), (460, 780), (235, 650), (385, 650))]
        else: d.arc((150, 640, 420, 900), 0, 200, fill=(150, 86, 74), width=34); d.arc((390, 640, 640, 860), 180, 350, fill=(150, 86, 74), width=34)
        out[n] = im
    im, d = sheet(1500, 1000, (170, 118, 66)); g = r.integers(-26, 26, (1000, 1500, 1)); im = Image.fromarray(np.clip(np.asarray(im, 'i4') + g, 0, 255).astype('u1')); d = ImageDraw.Draw(im)
    for x, y, w, h, t, c, a in ((60, 60, 330, 430, 'LOST DOG', (250, 250, 246), -3), (440, 40, 420, 300, 'CABIN FOR RENT', (252, 246, 200), 2), (910, 70, 300, 400, 'FISHING\nDERBY\nJUNE 14', (206, 226, 240), -1), (1240, 60, 210, 280, 'SNOW\nPLOWING', (250, 250, 246), 4), (90, 540, 400, 380, 'PANCAKE\nBREAKFAST\nFIRE HALL\nSUNDAY 8 AM', (252, 226, 190), 1), (540, 400, 330, 420, 'TRUCK\nFOR SALE\nRUNS GOOD', (250, 250, 246), -2), (930, 520, 520, 400, 'ROAD WORK AHEAD\nPASS ROAD CLOSES 10 PM\nTUE - THU', (250, 250, 246), 1)):
        q = Image.new('RGBA', (w, h), c + (255,)); e = ImageDraw.Draw(q); e.multiline_text((w / 2, 26), t, font=font(w / max(map(len, t.split('\n'))) * 1.35), fill=(30, 30, 36), anchor='ma', align='center'); n0 = 60 + int(w / max(map(len, t.split('\n'))) * 1.6) * len(t.split('\n'))
        if 'DOG' in t: e.rectangle((50, 100, w - 50, 290), fill=(120, 96, 70)); e.ellipse((110, 130, 220, 270), fill=(60, 42, 28)); n0 = 310
        [e.line((30, v, 30 + r.integers(w // 2, w - 60), v), fill=(110, 110, 116), width=5) for v in range(n0, h - 24, 24)]; q = q.rotate(a, expand=True, resample=Image.BICUBIC); im.paste(Image.new('RGB', q.size, (96, 62, 34)), (x + 7, y + 8), q.split()[3]); im.paste(q, (x, y), q); d.ellipse((x + q.width // 2 - 10, y + 6, x + q.width // 2 + 10, y + 26), fill=[(200, 30, 30), (30, 90, 180), (230, 190, 30)][int(r.integers(3))])
    out['notices'] = im
    for n, t, s in (('permit', 'FOOD ESTABLISHMENT PERMIT', 'County Department of Health'), ('licence', 'RETAIL SALES LICENSE', 'State Department of Revenue')):
        im, d = sheet(860, 660, (248, 244, 230)); d.rectangle((26, 26, 834, 634), outline=(60, 90, 70), width=10); d.rectangle((44, 44, 816, 616), outline=(60, 90, 70), width=2); word(d, 430, 120, s, 34, (50, 50, 54), 'plain'); word(d, 430, 200, t, 46, (30, 50, 40)); [d.line((120, y, 740 - (y * 7) % 160, y), fill=(120, 120, 124), width=4) for y in range(280, 470, 30)]; d.ellipse((120, 490, 230, 600), fill=(196, 160, 60)); d.line((480, 570, 760, 570), fill=(40, 40, 60), width=3); d.line([(500 + i * 9, 555 - int(22 * np.sin(i * 1.3) * np.sin(i * .37))) for i in range(26)], fill=(30, 40, 110), width=4); out[n] = im
    for n, t in (('aisle1', 'SNACKS  ·  CANDY'), ('aisle2', 'GROCERY  ·  COFFEE'), ('aisle3', 'AUTO  ·  HOUSEHOLD')): im, d = sheet(1400, 330, (24, 66, 48)); d.rectangle((14, 14, 1386, 316), outline=(236, 224, 198), width=7); word(d, 700, 165, t, 118, (242, 234, 212), 'wide'); out[n] = im
    im, d = sheet(1000, 580, (14, 14, 15)); d.rounded_rectangle((30, 34, 720, 546), 26, fill=(5, 5, 6), outline=(44, 44, 46), width=6); [d.line((90, y, 660, y), fill=(16, 16, 18), width=2) for y in range(90, 500, 9)]
    for i, t in enumerate(('1', '2', '3', '4', '5', '6', '7', '8', '9', '', '0', '')): x, y = 768 + i % 3 * 68, 170 + i // 3 * 62; d.rounded_rectangle((x, y, x + 58, y + 50), 6, fill=(44, 45, 48)); word(d, x + 29, y + 25, t, 26, (210, 210, 210))
    d.rounded_rectangle((768, 430, 962, 480), 6, fill=(30, 100, 50)); word(d, 865, 455, 'START', 26, 'white'); d.rounded_rectangle((768, 490, 962, 540), 6, fill=(120, 30, 26)); word(d, 865, 515, 'STOP', 26, 'white'); out['microwave'] = im
    im, d = sheet(300, 900, (246, 245, 240)); word(d, 150, 50, 'TIMBERLINE', 34, (50, 50, 54)); [(word(d, 20, 120 + i * 34, 'ITEM %02d' % (i + 1), 22, (80, 80, 86), 'code', 'lm'), word(d, 280, 120 + i * 34, '%.2f' % (r.random() * 9 + .8), 22, (80, 80, 86), 'code', 'rm')) for i in range(14)]; word(d, 150, 640, 'THANK YOU', 34, (50, 50, 54)); [d.rectangle((40 + x, 700, 40 + x + int(r.integers(2, 6)), 780), fill=(40, 40, 44)) for x in range(0, 220, 8)]; out['receipt'] = im
    im, d = sheet(520, 150, (250, 246, 226)); word(d, 260, 50, 'NEED A PENNY?  TAKE ONE', 34, (30, 60, 40)); word(d, 260, 104, 'GOT A PENNY?  LEAVE ONE', 34, (30, 60, 40)); out['penny'] = im; return out
def pack(pics, W=4096):
    """Lays pictures on one sheet, tallest first, and tells where each of them is."""
    x = y = high = 0; at = {}
    for n in sorted(pics, key=lambda n: -pics[n].height):
        w, h = pics[n].size
        if x + w + 8 > W: x, y, high = 0, y + high + 8, 0
        at[n] = (x + 4, y + 4, w, h); x += w + 8; high = max(high, h)
    H = 1024
    while H < y + high + 8: H *= 2
    im = Image.new('RGB', (W, H), (128, 128, 128)); [im.paste(pics[n], q[:2]) for n, q in at.items()]; return im, {n: ((q[0] + 1) / W, (q[1] + 1) / H, (q[0] + q[2] - 1) / W, (q[1] + q[3] - 1) / H) for n, q in at.items()}
LIT, ON_LIT = pack(screens(), 2048); PRINT, ON_PRINT = pack(prints())

# ---- the surfaces
def put(name, c, high=None, rough=None, shade=None, deep=1.):
    """c: 0 to 1, as on a screen; high: 0 to 1, what sticks out; saved as the other surfaces are: colour, then slopes, roughness and shade."""
    H, W = c.shape[:2]; full = lambda v, e: np.full((H, W), e, 'f4') if v is None else v; h = full(high, 0.); gx, gy = ((np.roll(h, -1, a) - np.roll(h, 1, a)) * deep for a in (1, 0)); im = lambda a: Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype('u1'), 'RGBA')
    im(np.dstack([c, full(high, 1.)])).save(f'{OUT}/T_G_{name}_C.png', compress_level=3); im(np.dstack([.5 - gx, .5 - gy, full(rough, .5), full(shade, 1.)])).save(f'{OUT}/T_G_{name}_M.png', compress_level=3)
def scan(name, slug, tint=(1, 1, 1), grey=0., flat=0., turn=False):
    """A scanned surface, tinted; flat: how much of its light and dark is taken out."""
    p = lambda k: Image.open(f'{SRC}/surfaces/{slug}/{k}.jpg'); c = np.asarray(p('diff').convert('RGB'), 'f4') / 255; one = lambda k: np.asarray(p(k).convert('L').resize(c.shape[1::-1])); m = c.mean((0, 1)); c = c * (1 - flat) + m * flat; c = (c * (1 - grey) + c.mean(2, keepdims=True) * grey) * tint; M = np.dstack([np.asarray(p('nor').convert('RGB').resize(c.shape[1::-1]))[..., :2], one('rough'), one('ao')]); C = np.dstack([(np.clip(c, 0, 1) * 255).astype('u1'), one('disp')])
    if turn: C, M = np.rot90(C), np.rot90(M); M = np.dstack([M[..., 1], 255 - M[..., 0], M[..., 2:]])
    Image.fromarray(np.ascontiguousarray(C), 'RGBA').save(f'{OUT}/T_G_{name}_C.png', compress_level=3); Image.fromarray(np.ascontiguousarray(M), 'RGBA').save(f'{OUT}/T_G_{name}_M.png', compress_level=3)
def wrapped(n, draw):  # a picture n across that repeats without a seam: everything is drawn nine times
    im = Image.new('L', (n * 3, n * 3)); d = ImageDraw.Draw(im); [draw(d, a * n, b * n) for a in range(3) for b in range(3)]; return im.crop((n, n, 2 * n, 2 * n))
def cloud(n, r, lo, hi):  # soft noise that repeats, between so many waves across; 0 to 1
    f = np.fft.fftfreq(n, 1 / n); k = np.hypot(*np.meshgrid(f, f)); h = np.real(np.fft.ifft2(np.fft.fft2(r.normal(size=(n, n))) * np.where((k >= lo) & (k <= hi), 1 / np.maximum(k, 1), 0))); return np.clip(h / (h.std() * 5) + .5, 0, 1).astype('f4')
def surfaces():
    r = np.random.default_rng(17); n = 2048
    scan('floor', 'floor_tiles_06', (1.18, 1.14, 1.05)); scan('wall', 'beige_wall_001', (1.32, 1.29, 1.20), .35); [Image.open(f'{OUT}/T_G_wall_{k}.png').save(f'{OUT}/T_G_{n}_{k}.png', compress_level=3) for k in 'CM' for n in ('wallgreen', 'mortar')]; scan('pine', 'oak_veneer_01', (.92, .82, .66), .30); scan('oak', 'oak_veneer_01', (.62, .44, .30), .1)
    pins = np.c_[r.random((15000, 2)) * n, r.uniform(.7, 1.9, 15000)]; worms = [(r.random(2) * n, r.normal(0, .55), r.integers(3, 9), r.uniform(2, 5.5)) for _ in range(1500)]; paths = []
    for p, a, m, w in worms:
        q = [p]
        for _ in range(m): a += r.normal() * .5; q.append(q[-1] + V3(np.cos(a), np.sin(a)) * r.uniform(3, 8))
        paths.append((q, w))
    def holes(d, x, y): [d.ellipse((a + x - s, b + y - s, a + x + s, b + y + s), fill=255) for a, b, s in pins]; [d.line([(u[0] + x, u[1] + y) for u in q], fill=230, width=int(w), joint='curve') for q, w in paths]
    h = np.asarray(wrapped(n, holes).filter(ImageFilter.GaussianBlur(1.)), 'f4') / 255; fine = cloud(n, r, 60, 700); broad = cloud(n, r, 1, 9); c = (np.array((.93, .925, .90)) * (1 - .62 * h[..., None]) * (.93 + .10 * fine[..., None])).astype('f4'); put('ceil', c * (.95 + .08 * broad[..., None]), 1 - h, np.full((n, n), .92, 'f4'), 1 - .6 * h, .8)
    y, x = np.mgrid[:n, :n] / n - .5; q = np.hypot(x + .10, y - .06) + (broad - .5) * .30; wet = np.clip((.27 - q) * 30, 0, 1); rim = np.exp(-((q - .262) / .012) ** 2) + .5 * np.exp(-((q - .20) / .010) ** 2); put('ceilold', c * (1 - wet[..., None] * (.10, .17, .30)) * (1 - np.clip(rim, 0, 1)[..., None] * (.22, .34, .50)), 1 - h, np.full((n, n), .92, 'f4'), 1 - .6 * h, .8)  # where the roof once leaked
    m = 1024; grain = np.stack([cloud(m, r, 190, 512) for _ in range(2)]); c = np.full((m, m, 3), (.34, .325, .31), 'f4'); c[grain[0] > .66] = (.56, .53, .50); c[grain[0] < .33] = (.18, .175, .175); c[grain[1] > .74] = (.72, .69, .65); c = np.asarray(Image.fromarray((c * 255).astype('u1')).filter(ImageFilter.GaussianBlur(.7)), 'f4') / 255; put('top', c, None, .38 + .5 * cloud(m, r, 2, 30))
    H, W = 512, 1024; y, x = np.mgrid[:H, :W]; tubes = sum(np.exp(-(((y + .5) / H - t) / .105) ** 2) for t in (.2, .5, .8)); edge = np.clip(np.minimum(np.minimum(x, W - x) / 46, np.minimum(y, H - y) / 26), 0, 1) ** .5; prism = (np.abs((x + y) % 10 - 5) + np.abs((x - y) % 10 - 5)) / 10; c = np.clip((.60 + .42 * tubes) * (.62 + .38 * edge) * (.90 + .14 * prism), 0, 1); put('lamp', np.repeat(c[..., None], 3, 2).astype('f4'), prism.astype('f4'), None, None, .6)
    im, d = sheet(4096, 128, (212, 211, 205)); a = 20; d.rectangle((0, 0, 4096, 5), fill=(170, 170, 166)); d.rectangle((0, 122, 4096, 128), fill=(160, 160, 156))
    while a < 3900:  # paper tags in a rail
        w = int(r.integers(150, 215)); sale = r.random() < .22; c = (250, 218, 40) if sale else (250, 250, 247); d.rectangle((a, 10, a + w, 118), fill=c); word(d, a + w - 12, 62, '%d.%d9' % (r.integers(1, 9), r.integers(1, 10)), 50, (176, 16, 14) if sale else (22, 22, 26), a='rm'); [d.line((a + 10, v, a + 10 + r.integers(30, 60), v), fill=(110, 110, 116), width=4) for v in (24, 36)]; [d.rectangle((a + 10 + j, 84, a + 11 + j + int(r.integers(1, 3)), 110), fill=(30, 30, 34)) for j in range(0, 62, 5)]; a += w + int(r.choice([12, 26, 60, 190, 330]))
    c = np.asarray(im, 'f4') / 255; put('tags', c); d_ = cloud(m, r, 1, 14); fluff = cloud(m, r, 80, 500); y, x = np.mgrid[:m, :m]; ribs = np.clip(np.sin(x * 2 * np.pi / 16) * 1.4, -1, 1) * .5 + .5; c = (.13 + .13 * np.clip(d_ * 1.6 - .5, 0, 1) + .09 * fluff)[..., None] * V3(1.05, 1., .92); put('mat', c.astype('f4'), ribs.astype('f4'), None, .55 + .45 * ribs, .5)
    [(put(n, np.asarray(q, 'f4') / 255)) for n, q in (('shopprint', PRINT), ('shoplit', LIT))]; return ['G_' + n for n, q in LOOKS.items() if q['pictures']]

# ---- how things are built
def rod(k, slot, a, b, r, r1=None, sides=20): k.log(slot, a, b, r, r1, sides, 0.)
def face(k, slot, mid, right, up, w, h, box=(0, 0, 1, 1)):
    """A flat picture w wide and h high, seen by somebody to whose right `right` lies."""
    right, up, mid = unit(V3(*right)) * w / 2, unit(V3(*up)) * h / 2, V3(*mid); u0, v0, u1, v1 = box; k.add(slot, [mid - right - up, mid + right - up, mid + right + up, mid - right + up], [unit(np.cross(up, right))] * 4, [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], [(0, 1, 2), (0, 2, 3)])
def show(k, n, mid, right, up, w, h): lit = n in ON_LIT; face(k, 'G_shoplit' if lit else 'G_shopprint', mid, right, up, w, h, (ON_LIT if lit else ON_PRINT)[n])
def slab(k, slot, x0, x1, y0, y1, z, up=1):  # a level sheet with its picture in metres
    P = [(x0, y0, z), (x0, y1, z), (x1, y1, z), (x1, y0, z)]; k.add(slot, P, [Z1 * up] * 4, [(p[1], p[0]) for p in P], [(0, 1, 2), (0, 2, 3)] if up > 0 else [(0, 2, 1), (0, 3, 2)])
def rail(k, x, y0, y1, z, s):
    """The strip along a shelf's edge that the price tags sit in. s: which way it looks, along x."""
    y = y0; k.box('G_enamel', (x - s * .002, (y0 + y1) / 2, z), (.003, (y1 - y0) / 2, .019), None, .001)
    while y < y1 - .01: e = min(y1, y + 1.2); u = k.r.random(); face(k, 'G_tags', (x + s * .0014, (y + e) / 2, z), (0, -s, 0), Z1, e - y, .036, (u, .02, u + (e - y) / 1.2, .98)); y = e
def framed(k, n, mid, out, w, h, slot='G_oak', deep=.012):  # a picture in a frame on a wall
    out = V3(*out); r = V3(out[1], -out[0], 0); mid = V3(*mid); show(k, n, mid + out * deep, r, Z1, w, h)
    if not slot: return k.box('G_enamel', mid + out * deep * .45, (w / 2 + .004, deep * .45, h / 2 + .004), (r, out, Z1), .001)
    [k.box(slot, mid + out * .011 + r * s * (w / 2 + .012), (.014, .012, h / 2 + .026), (r, out, Z1), .003) for s in (-1, 1)]; [k.box(slot, mid + out * .011 + Z1 * s * (h / 2 + .012), (w / 2 + .024, .012, .014), (r, out, Z1), .003) for s in (-1, 1)]
def ceiling(k, half):
    """Tiles of 61 by 122 cm hung in a grid of white bars; lamps in every other one of three rows, and all that hangs from such a ceiling."""
    Y = half - .29; xs = np.r_[FRONT, np.arange(-3.965, BACK, .61), BACK]; m = int(Y / 1.22) + 1; ys = np.r_[-Y, [v for v in (np.arange(-m, m) + .5) * 1.22 if abs(v) < Y - .15], Y]; r = k.r
    for a in xs[1:-1]: k.box('G_tbar', (a, 0, CEIL + .001), (.012, Y, .004), None, .0015)
    for b in ys[1:-1]: k.box('G_tbar', ((FRONT + BACK) / 2, b, CEIL + .0015), ((BACK - FRONT) / 2, .012, .004), None, .0015)
    for s in (-1, 1): k.box('G_tbar', ((FRONT + BACK) / 2, s * (Y - .010), CEIL), ((BACK - FRONT) / 2, .012, .005), None, .0015)
    [k.box('G_tbar', (x, 0, CEIL), (.012, Y, .005), None, .0015) for x in (FRONT + .01, 2.64)]; done = {}
    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):
            x0, x1, y0, y1 = xs[i], xs[i + 1], ys[j], ys[j + 1]; mx, my = (x0 + x1) / 2, (y0 + y1) / 2; whole = x1 - x0 > .6 and y1 - y0 > 1.2; row = round((mx + 3.05) / .61)
            if x0 > 2.7 and my > -4.6: continue  # over the coolers
            if whole and row in (0, 4, 7) and round(my / 1.22) % 2 == 0:  # a lamp: its frame, and the ribbed plastic under the tubes
                z = CEIL + .010; face(k, 'G_lamp', (mx, my, z), -Y1, X1, 1.15, .54); [k.box('G_tbar', (mx + s * .285, my, z - .002), (.016, .605, .006), None, .002) for s in (-1, 1)]; [k.box('G_tbar', (mx, my + s * .59, z - .002), (.30, .016, .006), None, .002) for s in (-1, 1)]; continue
            u, v = r.random(2); f, g = r.choice([-1, 1], 2); old = r.random() < .035; P = [(x0, y0, CEIL + .012 + r.random() * .003), (x0, y1, CEIL + .012 + r.random() * .003), (x1, y1, CEIL + .012 + r.random() * .003), (x1, y0, CEIL + .012 + r.random() * .003)]
            k.add('G_ceilold' if old else 'G_ceil', P, [-Z1] * 4, [((u + f * (p[1] - y0)), (v + g * (p[0] - x0))) for p in P], [(0, 2, 1), (0, 3, 2)]); done[row, j] = (mx, my)
            if whole and row in (2, 6) and j % 4 == 2:  # air comes in here: frames within one another
                for q, z in ((.26, .0), (.19, .012), (.12, .024), (.05, .034)): [k.box('G_tbar', (mx + s * q, my, CEIL + .004 - z * .55), (.022, q + .012, .003), (unit(V3(1, 0, -s * .7)), Y1, unit(V3(s * .7, 0, 1))), .001) for s in (-1, 1)]; [k.box('G_tbar', (mx, my + s * q, CEIL + .004 - z * .55), (q + .012, .022, .003), (X1, unit(V3(0, 1, -s * .7)), unit(V3(0, s * .7, 1))), .001) for s in (-1, 1)]
                k.box('G_posgrey', (mx, my, CEIL + .010), (.28, .28, .001), None, .0005)
    for y in np.arange(-Y + 1.6, Y - 1, 3.05):
        for x in (-2.44, .61): rod(k, 'G_tbar', (x, y, CEIL + .004), (x, y, CEIL - .006), .038, .034, 24); rod(k, 'G_brushed', (x, y, CEIL - .006), (x, y, CEIL - .045), .009, .008, 12); rod(k, 'G_brushed', (x, y, CEIL - .045), (x, y, CEIL - .048), .017, .017, 16)  # a sprinkler
    for x, y in ((-4.0, -Y + .5), (-4.0, Y - .5), (1.9, -3.9)): rod(k, 'G_tbar', (x, y, CEIL + .004), (x, y, CEIL - .03), .075, .072, 32); rod(k, 'G_posblack', (x, y, CEIL - .03), (x, y, CEIL - .062), .060, .040, 32); rod(k, 'G_posblack', (x, y, CEIL - .062), (x, y, CEIL - .078), .040, .012, 32)  # cameras under dark domes
    for x, y in ((-.61, -2.1), (-.61, 4.0)): rod(k, 'G_enamel', (x, y, CEIL + .004), (x, y, CEIL - .028), .055, .050, 28); k.box('G_led', (x + .03, y, CEIL - .029), (.0025, .0025, .001), None, .0005)  # smoke alarms
def walls(k, half, kind):
    """Floor, painted walls over boards, and the skirting. kind: 'log', 'green' or 'white'."""
    Y = half - .30 if half > 10 else half - .27; paint = 'G_wallgreen' if kind == 'green' else 'G_wall'; wood = 'G_beadwhite' if kind == 'white' else 'G_pine'; trim = 'G_beadwhite' if kind == 'white' else 'G_oak'; slab(k, 'G_floor', FRONT - .05, BACK + .02, -Y - .05, Y + .05, FLOOR)
    def sheet_(a, right, w, z0, z1): right = V3(*right); mid = V3(*a) + right * w / 2; k.add(paint, [V3(*a) + Z1 * z0, V3(*a) + right * w + Z1 * z0, V3(*a) + right * w + Z1 * z1, V3(*a) + Z1 * z1], [np.cross(Z1, right)] * 4, [(0, -z0), (w, -z0), (w, -z1), (0, -z1)], [(0, 1, 2), (0, 2, 3)])
    def low(x0, x1, y, s):  # boards to the hip along an end wall, a rail on top, black rubber at the foot
        k.boards(wood, (x0, y - s * .008, FLOOR + .09), (0, 0, .89), (x1 - x0, 0, 0), .089, .016, .0025); k.box(trim, ((x0 + x1) / 2, y - s * .018, 1.165), ((x1 - x0) / 2, .018, .030), None, .006); k.box(trim, ((x0 + x1) / 2, y - s * .024, 1.200), ((x1 - x0) / 2, .026, .008), None, .004); k.box('G_posblack', ((x0 + x1) / 2, y - s * .010, FLOOR + .05), ((x1 - x0) / 2, .010, .05), None, .004)
    sheet_((BACK, Y, 0), (-1, 0, 0), BACK - FRONT, 1.1, CEIL + .02); sheet_((FRONT, -Y, 0), (1, 0, 0), BACK - FRONT, 1.0, CEIL + .02)
    if half > 10: low(-4.58, 1.16, Y, 1); low(2.18, 2.62, Y, 1); low(-4.58, -.42, -Y, -1); low(2.42, BACK, -Y, -1)
    else: low(-4.58, 2.62, Y, 1); low(-4.58, BACK, -Y, -1)
    sheet_((BACK, -Y, 0), (0, 1, 0), Y - 4.6, FLOOR, CEIL + .02); k.box('G_posblack', (BACK - .008, -(Y + 4.65) / 2, FLOOR + .05), (.008, (Y - 4.65) / 2, .05), None, .003)
    k.box(paint, (FRONT - .03, 0, 3.17), (.045, Y + .02, .16), None, .003); k.box('G_posblack', (FRONT + .012, 0, 3.005), (.022, Y, .014), None, .004)  # over the windows
def gondola(k, x, y0, y1):
    """Shelving of white steel with goods on both sides, in bays of about 1.2 m."""
    for e, s in ((y0, -1), (y1, 1)): k.box('G_oak', (x, e + s * .012, .775), (.385, .011, .560), None, .004); k.box('G_posblack', (x, e + s * .012, FLOOR + .03), (.37, .009, .03), None, .002); k.box('G_brushed', (x, e + s * .012, 1.338), (.387, .0125, .004), None, .001)  # boards of oak at both ends
    n = max(1, round((y1 - y0) / 1.2)); ys = np.linspace(y0, y1, n + 1); mid, L = (y0 + y1) / 2, (y1 - y0) / 2; k.box('G_enamel', (x, mid, .76), (.012, L - .01, .54), None, .002); k.box('G_posblack', (x, mid, FLOOR + .035), (.33, L - .02, .035), None, .003); k.box('G_enamel', (x, mid, .255), (.362, L, .038), None, .004); k.box('G_oak', (x, mid, 1.312), (.040, L, .012), None, .004)
    for y in ys: k.box('G_enamel', (x, float(np.clip(y, y0 + .016, y1 - .016)), .76), (.030, .016, .545), None, .003); [k.box('G_posgrey', (x + s * .0304, float(np.clip(y, y0 + .016, y1 - .016)), z), (.0006, .003, .007), None, .0002) for s in (-1, 1) for z in np.arange(.40, 1.28, .05)]
    for z, w in ((.32, .36), (.66, .32), (1.0, .28)):
        for a, b in zip(ys, ys[1:]):
            for s in (-1, 1): k.box('G_enamel', (x + s * (w / 2 + .010), (a + b) / 2, z - .012), (w / 2 - .010, (b - a) / 2 - .002, .010), None, .003); [k.box('G_enamel', (x + s * w * .46, e, z - .040), (w * .42, .0015, .020), None, .0005) for e in (a + .006, b - .006)] if z > .4 else None
        [rail(k, x + s * (w + .004), y0 + .004, y1 - .004, z - .020, s) for s in (-1, 1)]
def cooler(k, half):
    """The cold wall: lined with white, wire shelves with their price rails, a dark front with the lamps' strips, louvres at the foot."""
    y0, n = -4.56, 16 if half > 10 else 12; y1 = y0 + .92 * n; end = half - .29; mid, L = (y0 + y1) / 2, (y1 - y0) / 2; k.box('G_coolwhite', (3.30, mid, 1.36), (.02, L + .05, 1.10), None, .003); k.box('G_coolwhite', (3.02, mid, .29), (.30, L + .05, .010), None, .002); k.box('G_coolwhite', (3.02, mid, 2.44), (.30, L + .05, .010), None, .002); [k.box('G_coolwhite', (3.0, y, 1.36), (.30, .012, 1.10), None, .002) for y in (y0 - .045, y1 + .045)]
    for i in range(5):
        z = .43 + .38 * i; k.box('G_posblack', (2.758, mid, z - .006), (.006, L, .006), None, .003); k.box('G_posblack', (3.24, mid, z - .006), (.005, L, .005), None, .002); [k.box('G_posblack', (x, mid, z - .010), (.003, L, .003), None, .001) for x in (2.92, 3.08)]
        for y in np.arange(y0 + .03, y1, .046): k.box('G_posblack', (3.0, y, z - .0045), (.245, .0018, .0018), None, .0006)
        rail(k, 2.748, y0 + .03, y1 - .03, z - .024, -1)
    for j in range(n + 1): y = y0 + .92 * j; k.box('G_posblack', (2.715, y, 1.32), (.030, .028, 1.12), None, .004); k.box('G_brushed', (2.683, y, 1.32), (.003, .012, 1.10), None, .001)
    k.box('G_posblack', (2.95, mid, 2.66), (.30, L + .09, .25), None, .006); [k.box('G_brushed', (2.645, mid, z), (.006, L + .09, .009), None, .002) for z in (2.415, 2.905)]; k.box('G_posblack', (2.705, mid, .222), (.030, L + .05, .056), None, .004); [k.box('G_posgrey', (2.672, mid, z), (.004, L + .04, .006), (unit(V3(1, 0, -.6)), Y1, unit(V3(.6, 0, 1))), .001) for z in np.arange(.186, .27, .016)]
    k.box('G_wall', (2.72, mid, 3.11), (.05, L + .09, .205), None, .003); y = (y1 + .09 + end) / 2
    if end - y1 > .12: k.box('G_wall', (2.70, y, 1.73), (.035, (end - y1 - .09) / 2 + .02, 1.60), None, .003); k.box('G_posblack', (2.660, y, FLOOR + .05), (.008, (end - y1 - .09) / 2 + .02, .05), None, .003)
    k.box('G_wall', (3.03, y0 - .085, 1.73), (.385, .025, 1.60), None, .004); k.box('G_posblack', (3.03, y0 - .118, FLOOR + .05), (.385, .008, .05), None, .003)
def till(k, y, whole=True):
    """A till: its drawer, the clerk's screen, the customer's, a printer with its slip, and the thing one holds a card to."""
    z = 1.125; k.box('G_posblack', (-2.44, y, z + .052), (.205, .210, .050), None, .006); k.box('G_posgrey', (-2.232, y, z + .050), (.004, .198, .040), None, .002); rod(k, 'G_brushed', (-2.229, y + .02, z + .062), (-2.224, y + .02, z + .062), .009, None, 16); n = unit(V3(1, 0, .32)); up = np.cross(n, Y1); up = up if up[2] > 0 else -up; c = V3(-2.47, y, z + .335)
    k.box('G_posblack', (-2.47, y, z + .108), (.085, .105, .007), None, .003); k.box('G_posblack', (-2.505, y, z + .19), (.016, .036, .085), None, .006); k.box('G_posblack', c, (.014, .196, .142), (n, Y1, up), .007); show(k, 'pos', c + n * .0146, -Y1, up, .358, .238)
    rod(k, 'G_posblack', (-2.60, y + .165, z + .10), (-2.60, y + .165, z + .36), .011, None, 14); k.box('G_posblack', (-2.615, y + .165, z + .385), (.020, .105, .038), None, .006); show(k, 'cust', (-2.6354, y + .165, z + .385), Y1, Z1, .180, .054)
    k.box('G_posblack', (-2.44, y - .325, z + .066), (.098, .072, .066), None, .010); k.box('G_posgrey', (-2.42, y - .325, z + .1325), (.012, .050, .002), None, .0008); a = np.linspace(0, 1, 9); P = [(-2.42 + .055 * t ** 2, y - .325 + s * .039, z + .132 + .115 * np.sin(t * 1.9)) for t in a for s in (1, -1)]; u0, v0, u1, v1 = ON_PRINT['receipt']; T = [t for i in range(8) for t in ((2 * i, 2 * i + 1, 2 * i + 3), (2 * i, 2 * i + 3, 2 * i + 2))]; U = [(u0 if s else u1, v1 + (v0 - v1) * t * .5) for t in a for s in (1, 0)]
    N = [unit(V3(1, 0, -.4 + t)) for t in a for _ in (0, 1)]; k.add('G_shopprint', P, N, U, T); k.add('G_paper', [V3(*p) - X1 * .0006 for p in P], [-q for q in N], U, [t[::-1] for t in T])
    q = V3(-2.86, y + .20, z); rod(k, 'G_posblack', q, q + V3(0, 0, .010), .055, .050, 28); rod(k, 'G_posgrey', q + V3(0, 0, .010), q + V3(.012, 0, .10), .013, None, 16); n = unit(V3(-.62, 0, .78)); up = unit(V3(.78, 0, .62)); c = q + V3(0, 0, .125); k.box('G_posblack', c, (.013, .043, .092), (n, Y1, up), .008); show(k, 'term', c + n * .0134 + up * .045, Y1, up, .066, .045); show(k, 'keys', c + n * .0134 - up * .034, Y1, up, .064, .066); k.box('G_led', c + n * .0134 + up * .078, (.0006, .010, .0015), (n, Y1, up), .0002)
    k.log('G_posblack', (-2.60, y + .10, z + .006), (-2.80, y + .20, z + .006), .0035, None, 8, 0.); s = V3(-2.30, y + .315, z); k.box('G_posgrey', s + V3(0, 0, .010), (.050, .036, .010), None, .005); rod(k, 'G_posblack', s + V3(-.01, 0, .02), s + V3(.012, 0, .13), .014, .017, 16); k.box('G_posblack', s + V3(-.012, 0, .150), (.050, .030, .021), (unit(V3(1, 0, .25)), Y1, unit(V3(-.25, 0, 1))), .010); k.box('G_red', s + V3(-.0635, 0, .137), (.0015, .024, .011), (unit(V3(1, 0, .25)), Y1, unit(V3(-.25, 0, 1))), .0005)
def counter(k, half, kind):
    e = 10.2 if half > 10 else half - .28; y0, y1 = -e, -4.8; mid, L = (y0 + y1) / 2, (y1 - y0) / 2; whole = half > 10; wood = 'G_beadwhite' if kind == 'white' else 'G_oak'; k.box('G_posblack', (-2.60, mid, FLOOR + .045), (.30, L - .04, .045), None, .003); k.box('G_posgrey', (-2.60, mid, .66), (.335, L - .012, .41), None, .004); n = max(2, round(2 * L / .9)); w = 2 * L / n
    for i in range(n):  # panels in frames, on both sides: doors to the clerk's
        y = y0 + w * (i + .5); k.box(wood, (-2.945, y, .655), (.010, w / 2 - .003, .395), None, .003); [k.box(wood, (-2.960, y + s * (w / 2 - .045), .655), (.008, .042, .395), None, .003) for s in (-1, 1)]; [k.box(wood, (-2.960, y, .655 + s * .355), (.008, w / 2 - .086, .040), None, .003) for s in (-1, 1)]; k.box(wood, (-2.255, y, .655), (.010, w / 2 - .003, .385), None, .003); k.box('G_brushed', (-2.236, y + w * .36, .82), (.006, .006, .055), None, .003)
    k.box(wood, (-2.60, y1 - .004, .655), (.345, .010, .395), None, .003); k.box('G_brushed', (-2.952, mid, 1.064), (.012, L, .012), None, .003); k.box('G_top', (-2.60, mid, 1.101), (.408, L + .02, .024), None, .007); k.box('G_brushed', (-2.972, mid, .262), (.003, L - .002, .055), None, .001)
    for i, m in enumerate(('wood', 'fish', 'bait') if whole else ('wood',)): framed(k, m, (-2.955, y1 - .75 - i * 1.8, .66), (-1, 0, 0), .42, .553, None, .010)
    till(k, -6.3); show(k, 'card', (-3.006 + .10, -5.74, 1.126 + .105), Y1, unit(V3(.18, 0, 1)), .15, .196); k.box('G_enamel', (-2.893, -5.74, 1.126 + .104), (.003, .076, .099), (unit(V3(1, 0, -.18)), Y1, unit(V3(.18, 0, 1))), .001); k.box('G_enamel', (-2.88, -5.74, 1.129), (.04, .076, .003), None, .001)
    k.box('G_posblack', (-2.90, -6.70, 1.125 + .018), (.050, .085, .018), None, .004)  # lighters in a stand
    for i in range(3):
        for j in range(6):
            if k.r.random() < .12: continue
            p = V3(-2.932 + i * .030, -6.765 + j * .026, 1.143); c = ('G_red', 'G_plyellow', 'G_plgreen', 'G_plorange', 'G_beadwhite')[int(k.r.integers(5))]; rod(k, c, p, p + V3(0, 0, .058), .0085, None, 14); rod(k, 'G_brushed', p + V3(0, 0, .058), p + V3(0, 0, .072), .0078, .0074, 14)
    rod(k, 'G_enamel', (-2.88, -5.98, 1.125), (-2.88, -5.98, 1.143), .044, .052, 32); rod(k, 'G_posgrey', (-2.88, -5.98, 1.1432), (-2.88, -5.98, 1.1436), .046, None, 32)
    for i in range(11): a, r = k.r.random() * 6.28, k.r.random() ** .5 * .034; p = V3(-2.88 + r * np.cos(a), -5.98 + r * np.sin(a), 1.1437 + i * .0009); rod(k, 'G_copper' if i % 4 else 'G_brushed', p, p + V3(0, 0, .0014), .0095 if i % 4 else .0106, None, 20)
    show(k, 'penny', (-2.944, -5.98, 1.147), Y1, unit(V3(.5, 0, 1)), .085, .0245)
    if not whole: return
    till(k, -8.72); c = V3(-2.80, -9.72, 1.126); lean = unit(V3(.30, 0, 1)); out = unit(V3(-1, 0, .30)); m = c + V3(-.02, 0, .285); k.box('G_posblack', m + V3(.075, 0, -.02), (.055, .345, .262), (-out, Y1, lean), .008); show(k, 'tickets', m + out * .018 + X1 * .036, Y1, lean, .62, .50); a = m + out * .030 + X1 * .036 + Y1 * .325 - lean * .262; k.pane(a, (0, -.65, 0), lean * .524); [k.box('G_brushed', m + out * .024 + X1 * .036 + Y1 * s * .331, (.012, .006, .268), (out, Y1, lean), .002) for s in (-1, 1)]; k.box('G_posblack', c + V3(.02, 0, .012), (.14, .345, .012), None, .004)
    k.box('G_posblack', (-2.655, -9.72, 1.80), (.026, .27, .095), None, .008); show(k, 'lotto', (-2.6815, -9.72, 1.80), Y1, Z1, .51, .168); [rod(k, 'G_posblack', (-2.655, -9.72 + s * .2, 1.60), (-2.655, -9.72 + s * .2, 1.72), .008, None, 12) for s in (-1, 1)]
def cash(k):
    """The cash machine at 1.6, -4.9; it looks at the door."""
    y = -4.9; k.box('G_posblack', (1.60, y, FLOOR + .03), (.33, .30, .03), None, .004); k.box('G_posgrey', (1.62, y, .58), (.32, .315, .385), None, .014); k.box('G_posblack', (1.298, y, .52), (.006, .27, .30), None, .004); k.box('G_brushed', (1.290, y + .19, .60), (.006, .012, .020), None, .003); k.box('G_posgrey', (1.72, y, 1.24), (.22, .315, .29), None, .014); n = unit(V3(-.42, 0, 1)); u = unit(V3(1, 0, .42)); c = V3(1.405, y, 1.005); k.box('G_posblack', c, (.125, .300, .018), (u, Y1, n), .006)
    show(k, 'atmkeys', c + n * .0186 - Y1 * .02, Y1, u, .135, .135); k.box('G_posgrey', c + n * .020 + Y1 * .19, (.055, .040, .010), (u, Y1, n), .004); k.box('G_posblack', c + n * .0304 + Y1 * .19, (.004, .030, .0008), (u, Y1, n), .0003); k.box('G_led', c + n * .0304 + Y1 * .19 + u * .024, (.004, .022, .0008), (u, Y1, n), .0003)
    k.box('G_posblack', (1.497, y, 1.30), (.008, .235, .165), None, .005); show(k, 'atm', (1.4884, y, 1.30), Y1, Z1, .37, .2775); k.box('G_posblack', (1.292, y, .905), (.012, .135, .028), None, .005); k.box('G_brushed', (1.279, y, .905), (.002, .115, .007), None, .001); k.box('G_posblack', (1.64, y, 1.665), (.165, .315, .145), None, .016); show(k, 'atmtop', (1.4745, y, 1.665), Y1, Z1, .60, .24); show(k, 'camera', (1.2912, y - .16, .72), Y1, Z1, .13, .0975)
def coffee(k):
    """Along the end wall: a microwave, two flasks with a pump, steel on the wall. The machine itself is brought by the game."""
    z = 1.08; y = -10.70; k.box('G_brushed', (1.0, y + .004, 1.30), (1.40, .003, .22), None, .001); k.box('G_posblack', (.02, -10.46, z + .150), (.255, .185, .142), None, .010); show(k, 'microwave', (.02, -10.274, z + .150), X1, Z1, .50, .278); show(k, 'mwclock', (.02 + .182, -10.2735, z + .245), X1, Z1, .085, .031); k.box('G_brushed', (.137, -10.258, z + .150), (.007, .008, .095), None, .004); [rod(k, 'G_posblack', (.02 + s * .2, -10.46 + t * .14, z), (.02 + s * .2, -10.46 + t * .14, z + .01), .014) for s in (-1, 1) for t in (-1, 1)]
    for x in (.47, .64): c = V3(x, -10.47, z); rod(k, 'G_brushed', c, c + V3(0, 0, .285), .072, .072, 40); rod(k, 'G_brushed', c + V3(0, 0, .285), c + V3(0, 0, .312), .072, .056, 40); rod(k, 'G_posblack', c + V3(0, 0, .312), c + V3(0, 0, .345), .056, .050, 36); k.box('G_posblack', c + V3(0, .048, .330), (.015, .058, .013), None, .006); rod(k, 'G_posblack', c + V3(0, .098, .328), c + V3(0, .098, .292), .008, .007, 12); rod(k, 'G_posblack', c, c + V3(0, 0, .014), .075, .075, 40)
    for i in range(3): p = V3(2.16, -10.60 + i * .105, z); k.box('G_posblack', p + V3(0, 0, .045), (.050, .046, .045), None, .004); k.box('G_paper', p + V3(0, 0, .093), (.042, .038, .010), None, .003)  # sugar, stirrers, lids
    k.box('G_brushed', (1.40, -10.32, z + .055), (.060, .085, .055), None, .010); k.box('G_paper', (1.40, -10.2348, z + .055), (.042, .002, .035), None, .001)
def door(k, x, y):  # in the far end wall, looking at -y: to the restroom
    w, h = .92, 2.06; [k.box('G_posgrey', (x + s * (w / 2 + .035), y - .02, FLOOR + h / 2 + .02), (.035, .035, h / 2 + .045), None, .004) for s in (-1, 1)]; k.box('G_posgrey', (x, y - .02, FLOOR + h + .055), (w / 2 + .07, .035, .035), None, .004); k.box('G_oak', (x, y - .012, FLOOR + h / 2 + .012), (w / 2 - .003, .016, h / 2 - .003), None, .003); k.box('G_brushed', (x, y - .0292, FLOOR + .14), (w / 2 - .03, .0012, .11), None, .0005)
    q = V3(x + .39, y - .03, 1.13); k.box('G_brushed', q, (.022, .004, .075), None, .003); rod(k, 'G_brushed', q + V3(0, -.004, .02), q + V3(0, -.05, .02), .009); rod(k, 'G_brushed', q + V3(.006, -.05, .02), q + V3(-.105, -.05, .02), .009, .008); show(k, 'restroom', (x, y - .0292, 1.72), -X1, Z1, .26, .32); k.box('G_posgrey', (x - .20, y - .065, FLOOR + h - .05), (.13, .025, .028), None, .006); k.beam('G_posgrey', (x - .10, y - .07, FLOOR + h - .01), (x + .13, y - .055, FLOOR + h + .045), .018, .006); [rod(k, 'G_brushed', (x - w / 2 - .003, y - .036, z), (x - w / 2 - .003, y - .036, z + .10), .007) for z in (.42, 1.2, 1.95)]
def shelf_behind(k, half, kind):  # over a row of low cupboards, along the back wall behind the counter
    cut = half - .29; a, b = -min(10.4, cut), -5.6; k.box('G_posblack', (3.14, (a + b) / 2, FLOOR + .04), (.24, (b - a) / 2 - .01, .04), None, .003); k.box('G_enamel', (3.12, (a + b) / 2, .545), (.27, (b - a) / 2, .30), None, .004); n = max(1, round((b - a) / .8)); w = (b - a) / n
    for i in range(n): y = a + w * (i + .5); k.box('G_oak' if kind != 'white' else 'G_beadwhite', (2.842, y, .545), (.010, w / 2 - .003, .290), None, .003); k.box('G_brushed', (2.826, y + w * .38, .70), (.006, .006, .05), None, .003)
    for i in range(5): z = .91 + .38 * i; k.box('G_enamel', (3.0, (a + b) / 2, z - .011), (.20, (b - a) / 2, .010), None, .003); rail(k, 2.796, a + .003, b - .003, z - .020, -1); [k.box('G_enamel', (3.1, y, z - .045), (.28, .0018, .026), None, .0006) for y in np.linspace(a + .02, b - .02, max(2, round((b - a) / 1.2) + 1))]
    [k.box('G_enamel', (BACK - .012, y, 1.75), (.012, .014, .90), None, .002) for y in np.linspace(a + .02, b - .02, max(2, round((b - a) / 1.2) + 1))]
def room(k, half, kind):
    k.box('G_posgrey', (-.9, half + .46, 2.78), (.17, .11, .09), None, .012); k.box('G_posgrey', (-.9, half + .30, 2.78), (.10, .08, .06), None, .004); k.box('G_lamp', (-.9, half + .475, 2.685), (.145, .085, .008), None, .003)  # a lamp on the wall outside, where the dealer stands
    whole = half > 10; Y = half - .30 if whole else half - .27; walls(k, half, kind)
    k.box('G_mat', (-3.92, 0, FLOOR + .006), (.66, .92, .006), None, .003); k.box('G_mat', (-5.55, 0, .191), (.60, .95, .009), None, .004); [k.box('G_posblack', (-3.92 + s * .665, 0, FLOOR + .004), (.018, .955, .0045), None, .003) for s in (-1, 1)]; [k.box('G_posblack', (-3.92, s * .935, FLOOR + .004), (.68, .018, .0045), None, .003) for s in (-1, 1)]
    framed(k, 'permit', (-1.45, -Y, 1.86), (0, 1, 0), .30, .23, 'G_posblack'); framed(k, 'licence', (-1.83, -Y, 1.86), (0, 1, 0), .30, .23, 'G_posblack'); framed(k, 'camera', (-2.35, -Y, 2.05), (0, 1, 0), .28, .21, None, .004)
    if whole: door(k, 1.67, Y); framed(k, 'notices', (-.55, Y, 1.78), (0, -1, 0), 1.35, .90); framed(k, 'fish', (-2.2, Y, 1.82), (0, -1, 0), .55, .724, 'G_posblack'); framed(k, 'bait', (-3.4, Y, 1.82), (0, -1, 0), .55, .724, 'G_posblack')
    else: framed(k, 'notices', (-3.7, Y, 1.75), (0, -1, 0), .90, .60)
def signs(k, half, kind):  # what hangs from the ceiling
    k.box('G_enamel', (-4.30, 0, 3.135), (.022, .17, .092), None, .006); [show(k, 'exit', (-4.30 + s * .0225, 0, 3.135), (0, -s, 0), Z1, .32, .17) for s in (-1, 1)]; rod(k, 'G_enamel', (-4.30, 0, 3.22), (-4.30, 0, CEIL + .004), .012)
    for n, x, y in (('aisle1', -3.35, 1.6), ('aisle2', -.60, 1.6), ('aisle3', 1.75, 1.6)):
        if n == 'aisle3' or half > 10: k.box('G_oak', (x, y, 2.76), (.36, .012, .092), None, .004); [show(k, n, (x, y + s * .0126, 2.76), (s, 0, 0), Z1, .70, .165) for s in (-1, 1)]; [rod(k, 'G_brushed', (x + s * .3, y, 2.85), (x + s * .3, y, CEIL + .004), .0022, None, 8) for s in (-1, 1)]
ROWS = ((-2.05, 2., 5.6), (.45, -3.2, -1.), (.45, 1., 5.6), (-2.05, 7.2, 9.2), (.45, 7.2, 9.2))  # two rows, low enough to look over, with two metres clear from the door to the cold beer and 1.7 between them; the last two only in the long shops. Shop/Shop.cpp and fill_shops.py have the same
def shelves(n):
    x, y0, y1 = ROWS[n]; return lambda k, half, kind: gondola(k, x, y0, y1 if half > 10 else min(y1, 5.4))
def parts(behind, half=11):
    """Everything inside, piece by piece: light is thrown about better between many plain things than within one large one. behind: what more_parts.py puts behind the counter."""
    def at_the_till(k, half, kind): behind(k, half); half > 10 and (coffee(k), show(k, 'staff', (-1.60, -4.9595, .92), X1, Z1, .46, .15))
    return dict(Ceiling=lambda k, half, kind: ceiling(k, half), Room=room, Signs=signs, Cooler=lambda k, half, kind: cooler(k, half), Counter=counter, Cash=lambda k, half, kind: cash(k), Behind=at_the_till, Back=shelf_behind) | {f'Shelf{n}': shelves(n) for n in range(5 if half > 10 else 3)}
KEEP = lambda m, C: ~(((m == 'black') & (C[:, 0] < -4.9) & (abs(C[:, 1]) < 1.2) & (C[:, 2] < .2)) | (m in ('inwall', 'tiles', 'CashRegister_01', 'inwhite')) | ((m == 'indark') & (C[:, 0] > -4.7)) | ((m in ('glow', 'alu')) & (C[:, 2] > 3.1) & (C[:, 0] > -4.6)) | ((m == 'lit') & (C[:, 0] > -3.05) & (C[:, 0] < 1.4)))  # what of the browser game's shop is left: the windows, the front, the coolers' lamps
