"""Draws the forest map as a picture, with its roads, meetup spots and gas stations. python forest_map.py OUT picture.png"""
import sys, json, numpy as np
from scipy import ndimage as nd
from PIL import Image, ImageDraw, ImageFont, ImageFilter

OUT, FILE = sys.argv[1:3]; h = np.load(OUT + '/land.npz')['h'].astype('f'); ways = json.load(open(OUT + '/ways.json')); S = 1536; k = S / 1100; g = nd.zoom(nd.gaussian_filter(h, 1.2)[::2, ::2], 1, order=1); cell = 8.
gy, gx = np.gradient(g, cell); n = np.stack([-gx, -gy, np.ones_like(g)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True); L = np.array((-.55, -.55, .63)); shade = np.clip((n * L).sum(-1), 0, 1); L2 = np.array((.6, -.3, .74)); fill = np.clip((n * L2).sum(-1), 0, 1)
rng = np.random.default_rng(1); grain = nd.gaussian_filter(rng.standard_normal(g.shape), .8); grain /= grain.std(); steep = np.hypot(gx, gy); t = np.clip(g / 600, 0, 1)[..., None]
col = np.array((38, 60, 40)) * (1 - t) + np.array((92, 104, 78)) * t; col = col + grain[..., None] * 5 * (steep < .9)[..., None]; rock = np.clip((steep - .8) / .35, 0, 1)[..., None]; col = col * (1 - rock) + np.array((128, 122, 112)) * rock; col = col * (.38 + .95 * shade + .22 * fill)[..., None]
water = g < 0; deep = np.clip(-g / 14, 0, 1)[..., None]; blue = np.array((66, 112, 128)) * (1 - deep) + np.array((24, 58, 82)) * deep; col[water] = blue[water]
im = Image.fromarray(np.clip(col, 0, 255).astype('u1')).resize((S, S), Image.LANCZOS); d = ImageDraw.Draw(im)
font = lambda s, bold=True: ImageFont.truetype(next(p for p in (f'/usr/share/fonts/truetype/dejavu/DejaVuSans{"-Bold" if bold else ""}.ttf',)), s)
COLORS = {'Timber Loop': (255, 214, 92), 'Switchback Pass': (255, 122, 74), 'Lakeside Road': (120, 214, 255), 'Lookout Road': (255, 88, 120), 'Cedar Hollow': (190, 240, 120)}
line = {}
for name, w in ways.items():
    p = np.array(w) * k; loop = np.allclose(p[0], p[-1]); q = np.stack([nd.gaussian_filter1d(p[:, i], 1.1, mode='wrap' if loop else 'nearest') for i in (0, 1)], 1); line[name] = q
    d.line([tuple(v) for v in q], fill=(20, 22, 20), width=9, joint='curve')
for name, q in line.items(): d.line([tuple(v) for v in q], fill=COLORS[name], width=5, joint='curve')

# The places: gas stations where the ground beside the loop is level, meetup spots where there is something to see.
loop = line['Timber Loop']; m = lambda q: (int(q[1] / S * len(g)), int(q[0] / S * len(g))); flat = lambda q: steep[max(0, m(q)[0] - 6):m(q)[0] + 7, max(0, m(q)[1] - 6):m(q)[1] + 7].mean()
def near(q, x, y, r=60): e = np.hypot(q[:, 0] - x * k, q[:, 1] - y * k); c = np.nonzero(e < max(r, e.min() + 1))[0]; return q[min(c, key=lambda i: flat(q[i]))]
over, look, lake, hollow = (line[n] for n in ('Switchback Pass', 'Lookout Road', 'Lakeside Road', 'Cedar Hollow'))
spots = [('gas', 'Timberline Gas', near(loop, 610, 760)), ('gas', 'Northwoods Gas', near(loop, 500, 300)), ('gas', 'Shoulder Gas', near(loop, 930, 560)), ('meet', 'The Lookout', look[-1]), ('meet', 'Lake Pier', lake[np.argmin([np.hypot(*np.subtract(np.nonzero(water), np.array(m(q))[:, None])).min() for q in lake[::3]]) * 3]), ('meet', 'Pass Summit', over[min(range(len(over)), key=lambda i: -g[m(over[i])])]), ('meet', 'Cedar Grove', near(hollow, 805, 600)), ('meet', 'West Shore', near(loop, 265, 470)), ('meet', 'Old Sawmill', near(loop, 800, 742))]
taken = []
for kind, name, (x, y) in spots:
    c = (255, 255, 255) if kind == 'gas' else (255, 74, 160); r = 13; d.ellipse((x - r - 3, y - r - 3, x + r + 3, y + r + 3), fill=(16, 18, 18)); d.ellipse((x - r, y - r, x + r, y + r), fill=c); d.text((x, y), 'G' if kind == 'gas' else 'P', font=font(17), fill=(16, 18, 18) if kind == 'gas' else (255, 255, 255), anchor='mm')
    w = d.textlength(name, font=font(22)); best = None
    for dx, dy, a in ((24, 0, 'l'), (-24 - w, 0, 'r'), (-w / 2, 36, 'b'), (-w / 2, -36, 't')):
        b = (x + dx - 6, y + dy - 16, x + dx + w + 6, y + dy + 16)
        if b[0] > 8 and b[2] < S - 8 and all(b[2] < o[0] or b[0] > o[2] or b[3] < o[1] or b[1] > o[3] for o in taken): best = b; break
    b = best or b; taken.append(b); d.rounded_rectangle(b, 5, fill=(16, 18, 18)); d.text((b[0] + 6, (b[1] + b[3]) / 2), name, font=font(22), fill=(245, 245, 240), anchor='lm')
miles = {n: np.hypot(*np.diff(np.array(w), axis=0).T).sum() * 12288 / 1100 / 1609 for n, w in ways.items()}
W = 560; H = 90 + 40 * len(miles) + 90; Y0 = S - H - 48; d.rounded_rectangle((24, 24 + Y0, 24 + W, 24 + Y0 + H), 10, fill=(16, 18, 18)); d.text((48, 44 + Y0), f'New forest map: {sum(miles.values()):.0f} miles', font=font(28), fill=(245, 245, 240)); y = 104 + Y0
for n, v in miles.items(): d.line((50, y + 13, 92, y + 13), fill=COLORS[n], width=8); d.text((108, y), f'{n}, {v:.1f} mi', font=font(22, False), fill=(245, 245, 240)); y += 40
for c, t, l, ink in (((255, 74, 160), 'P', 'Meetup and photo spot', (255, 255, 255)), ((255, 255, 255), 'G', 'Gas station', (16, 18, 18))): d.ellipse((58, y + 2, 82, y + 26), fill=c); d.text((70, y + 14), t, font=font(16), fill=ink, anchor='mm'); d.text((108, y), l, font=font(22, False), fill=(245, 245, 240)); y += 36
im.save(FILE); json.dump([[a, b, (np.array(c) / k).round(1).tolist()] for a, b, c in spots], open(OUT + '/spots.json', 'w'))
