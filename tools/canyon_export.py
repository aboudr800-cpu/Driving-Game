"""Stage 3 of the canyon map: smooth curves and grades for the roads, then everything the game needs in one small file.
Reads land.npz and ways.npz, writes src/scenery/canyon.bin. python canyon_export.py OUT FILE"""
import sys, gzip, json, numpy as np
from scipy import ndimage as nd
from scipy.linalg import solveh_banded

OUT, FILE = sys.argv[1:3]; L = np.load(OUT + '/land.npz'); H = L['h'].astype(np.float64); W = np.load(OUT + '/ways.npz'); SIZE, N = 12288., 3072; STEP = 3.
soft = nd.gaussian_filter(H, 1.5); cell = lambda p: ((p[:, 1] + SIZE / 2) / 4 - .5, (p[:, 0] + SIZE / 2) / 4 - .5); ground = lambda p, h=None: nd.map_coordinates(soft if h is None else h, cell(p), order=1, mode='nearest')


def spaced(p, loop, gap):
    q = np.vstack([p, p[:1]]) if loop else p; s = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]; n = max(8, int(round(s[-1] / gap)))
    t = np.linspace(0, s[-1], n + 1)[:-1] if loop else np.linspace(0, s[-1], n + 1); return np.stack([np.interp(t, s, q[:, k]) for k in range(2)], 1)


def bend(p, loop):
    a, b = (np.roll(p, 1, 0), np.roll(p, -1, 0)) if loop else (np.vstack([p[:1], p[:-1]]), np.vstack([p[1:], p[-1:]])); u, v = p - a, b - p; l = (np.hypot(*u.T) + np.hypot(*v.T)) / 2
    return np.arctan2(u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0], (u * v).sum(1)) / np.maximum(l, .1)


def curve(p, loop, wide, tight, hold=0):
    """Rounds the corners: smooth everywhere, and more so wherever a bend would be sharper than `tight` metres. The first and last `hold` points stay put."""
    mode = 'wrap' if loop else 'nearest'; p = spaced(p, loop, STEP); ends = p.copy(); far = np.minimum(np.arange(len(p)), np.arange(len(p))[::-1]); firm = (1 - np.clip((far - hold * .4) / (hold * .6), 0, 1))[:, None] if hold else 0
    def ease(q, s):
        if loop: return nd.gaussian_filter1d(q, s, axis=0, mode='wrap')
        return nd.gaussian_filter1d(np.vstack([2 * q[0] - q[1:200][::-1], q, 2 * q[-1] - q[-200:-1][::-1]]), s, axis=0)[len(q[1:200]):][:len(q)]
    def pin(q):
        return q * (1 - firm) + ends * firm if hold else q
    p = pin(ease(p, wide / STEP)); 
    for _ in range(400):
        k = nd.maximum_filter1d(np.abs(bend(p, loop)), 9, mode=mode); bad = k > 1 / tight
        if hold: bad[:3] = bad[-3:] = False
        if not bad.any(): break
        w = nd.gaussian_filter1d(bad.astype(float), 5, mode=mode)[:, None]; w = np.clip(w * 1.6, 0, 1); p = pin(p + (ease(p, 5) - p) * w)
        if _ % 10 == 9 and not hold: p = spaced(p, loop, STEP)
    return spaced(p, loop, STEP)


def profile(t, loop, grade, stiff, weight, pins=()):
    """The height of the road: near the ground, never steeper than `grade`, and without sudden crests."""
    n = len(t); pad = 400; idx = np.arange(-pad, n + pad) % n if loop else np.arange(n); g = t[idx].copy(); w = weight[idx].copy()
    for i, y, reach in pins:
        d = np.abs(idx - i); near = d <= reach; g[near] = y; w[near] = 1e4
    m = len(g); hold = np.zeros(m - 1); want = np.zeros(m - 1); e = np.ones(m - 2); a = stiff
    for turn in range(60):  # least squares: stay near the ground and bend little; pieces found too steep are held at the limit
        D = np.zeros((3, m)); D[2] = w; D[2, :-2] += a * e; D[2, 1:-1] += 4 * a * e; D[2, 2:] += a * e; D[1, 1:-1] -= 2 * a * e; D[1, 2:] -= 2 * a * e; D[0, 2:] += a * e
        D[2, :-1] += hold; D[2, 1:] += hold; D[1, 1:] -= hold; b = w * g; b[:-1] -= hold * want; b[1:] += hold * want; y = solveh_banded(D, b); s = np.diff(y); over = np.abs(s) > grade * STEP * 1.01
        if not over.any(): break
        want = np.where(over, np.sign(s) * grade * STEP * .98, want); hold = np.where(over, np.minimum(np.maximum(hold * 3, .5), 3e4), hold)
    return y[pad:pad + n] if loop else y


world = lambda w: (w[:, :2] + .5) * 16. - SIZE / 2
hills = lambda p, inside: np.where(inside, 1e-5, .02)
def holes(w, p):  # which points of the smooth road lie in a piece the router made as a tunnel or bridge
    q = world(w); f = np.zeros(len(p), bool)
    for a, b, k in zip(q[:-1], q[1:], w[1:, 2]):
        if k:
            d = b - a; l = np.hypot(*d); t = ((p - a) @ d) / l / l; off = np.abs((p - a) @ np.array([-d[1], d[0]]) / l); f |= (t > 0) & (t < 1) & (off < 40)
    return f

roads = []; w = W['loop']; p = curve(world(w), True, 34, 85); roads.append(dict(p=p, loop=True, half=6.4, inside=holes(np.vstack([w, w[:1]]), p), grade=.062, stiff=900., pins=lambda: []))
joins = []
for name in ('road0', 'road1', 'road2'):
    w = W[name]; q = world(w); ends = []
    for e, inner in ((0, 1), (-1, -1)):  # meet the other road square on
        best = min(((np.hypot(*(r['p'] - q[e]).T).min(), k, int(np.argmin(np.hypot(*(r['p'] - q[e]).T)))) for k, r in enumerate(roads)), key=lambda v: v[0]); _, k, i = best; r = roads[k]; o = r['p']; m = len(o)
        d = o[(i + 1) % m] - o[i - 1]; d /= np.hypot(*d); nrm = np.array([-d[1], d[0]]); far = q[inner * 5] - o[i]; side = 1. if far @ nrm > 0 else -1.; ends.append((k, i, o[i], nrm * side, side))
    a, b = ends; reach = 42.; cut = lambda q, o: np.hypot(*(q - o).T) > 75
    mid = q[1:-1]; i0 = np.argmax(cut(mid, a[2])); i1 = len(mid) - np.argmax(cut(mid[::-1], b[2])); straight = lambda e: e[2] + e[3] * np.arange(0, reach + .1, STEP)[:, None]
    p = curve(np.vstack([straight(a), mid[i0:i1], straight(b)[::-1]]), False, 11, 15.5, hold=int(reach / STEP) - 1); here = len(roads)
    roads.append(dict(p=p, loop=False, half=4.7, inside=holes(w, p), grade=.092, stiff=90., pins=lambda a=a, b=b, n=len(p): [(0, roads[a[0]]['y'][a[1]], 5), (n - 1, roads[b[0]]['y'][b[1]], 5)]))
    joins += [dict(road=here, end=0, on=a[0], at=a[1], side=a[4]), dict(road=here, end=1, on=b[0], at=b[1], side=b[4])]

def heights():
    for r in roads: r['t'] = np.maximum(ground(r['p']), 7.); r['y'] = profile(r['t'], r['loop'], r['grade'], r['stiff'], hills(r['p'], r['inside']), r['pins']())

# The land leans a little towards each road, over hundreds of metres, so passes and valley floors sit where the road can reach them.
G = 768; far = None
for turn in range(4):
    heights()
    if turn == 3: break
    A = np.zeros((G, G)); B = np.zeros((G, G)); F = np.ones((G, G), bool)
    for r in roads:
        o = ~nd.binary_dilation(r['inside'], iterations=12); d = r['y'] - r['t']; i = np.clip(((r['p'] + SIZE / 2) / 16).astype(int), 0, G - 1)[o]; np.add.at(A, (i[:, 1], i[:, 0]), d[o]); np.add.at(B, (i[:, 1], i[:, 0]), 1.); F[i[:, 1], i[:, 0]] = False
    a = sum(nd.gaussian_filter(A, s) * s ** .5 for s in (3, 8, 20)); b = sum(nd.gaussian_filter(B, s) * s ** .5 for s in (3, 8, 20)); e = nd.distance_transform_edt(F) * 16; k = np.clip((560 - e) / 480, 0, 1); k = k * k * (3 - 2 * k)
    H = H + np.where(H > 1.5, 1, 0) * nd.zoom(nd.gaussian_filter(a / (b + 1e-9) * k * (b > 1e-9), 1.5), 4, order=1, grid_mode=True, mode='nearest') * np.clip((H - 1.5) / 25, 0, 1); soft = nd.gaussian_filter(H, 1.5)
for r in roads:
    d = np.hypot(*np.diff(r['p'], axis=0).T); o = ~r['inside']; print(round(d.sum() / 1609.3, 2), 'mi, gaps', d.min().round(2), d.max().round(2), 'tightest', (1 / np.abs(bend(r['p'], r['loop'])[3:-3]).max()).round(1), 'steepest', (np.abs(np.diff(r['y'])) / d).max().round(3), 'off ground', np.percentile(np.abs(r['y'] - r['t'])[o], [50, 90, 99]).round(1), 'heights', r['y'].min().round(), r['y'].max().round())

# Two stations: level ground beside a straight, flat stretch of the big loop, one near the top of the map and one near the bottom.
r = roads[0]; p = r['p']; k = nd.uniform_filter1d(np.abs(bend(p, True)), 50, mode='wrap'); d = (np.roll(p, -1, 0) - np.roll(p, 1, 0)); d /= np.hypot(*d.T)[:, None]; pads = []
for name, x, z in (('top', 740, 222), ('bottom', 392, 925)):
    want = np.array([x, z]) / 1100 * SIZE - SIZE / 2; best = None
    for i in np.where(np.hypot(*(p - want).T) < 1100)[0][::4]:
        if any(j['on'] == 0 and min((i - j['at']) % len(p), (j['at'] - i) % len(p)) < 90 for j in joins): continue
        for side in (-1, 1):
            nrm = np.array([-d[i][1], d[i][0]]) * side; g = np.array([ground((p[i] + nrm * o + d[i] * a)[None])[0] for o in (12, 30, 48, 66) for a in (-55, -25, 0, 25, 55)]); hill = np.abs(r['y'][(i + 20) % len(p)] - r['y'][i - 20]) / 120
            cost = np.abs(g - r['y'][i]).mean() + k[i] * 4000 + hill * 90 + np.hypot(*(p[i] - want)) / 400 + 50 * (g.min() < 3)
            if best is None or cost < best[0]: best = (cost, i, side)
    pads.append(dict(name=name, at=int(best[1]), side=int(best[2]))); print('station', name, best, p[best[1]].round(), r['y'][best[1]].round(1))

# Heights: each is stored as its difference from what its neighbours suggest, high and low bytes apart, which packs small.
FINE = .06; LOW = round(float(H[0, 0]), 2); v = np.round((H - LOW) / FINE).astype(np.int64); g = np.pad(v, ((1, 0), (1, 0))); e = (g[1:, 1:] - g[1:, :-1] - g[:-1, 1:] + g[:-1, :-1]) ; z = ((e << 1) ^ (e >> 63)).astype(np.uint16); flow = np.clip(np.log2(L['flow'][1::2, 1::2] / 16. + 1) * 14, 0, 255).astype(np.uint8)
head = dict(n=N, size=SIZE, fine=FINE, low=LOW, flow=len(flow), roads=[dict(n=len(r['p']), loop=r['loop'], half=r['half']) for r in roads], joins=joins, pads=pads); j = json.dumps(head).encode(); j += b' ' * (-len(j) % 4)
body = np.uint32(len(j)).tobytes() + j + b''.join(np.column_stack([r['p'][:, 0], r['y'], r['p'][:, 1]]).astype('<f4').tobytes() for r in roads) + (z >> 8).astype(np.uint8).tobytes() + (z & 255).astype(np.uint8).tobytes() + flow.tobytes()
data = gzip.compress(body, 9, mtime=0); open(FILE, 'wb').write(data); print('file', round(len(data) / 1e6, 1), 'MB')
np.savez(OUT + '/roads.npz', **{f'p{i}': np.column_stack([r['p'][:, 0], r['y'], r['p'][:, 1]]) for i, r in enumerate(roads)})
if len(sys.argv) > 3:  # a picture to check by eye
    from PIL import Image, ImageDraw
    gy, gx = np.gradient(H, 4.); s = (gx * .6 + gy * .5 + .62) / np.sqrt(gx * gx + gy * gy + 1); c = np.where((H < .5)[..., None], [28, 60, 82], np.array([128, 122, 96]) * (.2 + .95 * np.clip(s, 0, 1)[..., None])); im = Image.fromarray(np.clip(c, 0, 255).astype('uint8')).resize((1600, 1600), Image.LANCZOS); d = ImageDraw.Draw(im); f = 1600 / SIZE
    for r in roads:
        p = (r['p'] + SIZE / 2) * f; gap = ground(r['p'], H) - r['y']
        for k in range(len(p) - 1): d.line([tuple(p[k]), tuple(p[k + 1])], fill=(255, 60, 255) if gap[k] > 14 else (90, 240, 255) if gap[k] < -7 else (255, 230, 90), width=2)
    for q in pads: x, y = (roads[0]['p'][q['at']] + SIZE / 2) * f; d.ellipse([x - 8, y - 8, x + 8, y + 8], outline=(255, 90, 60), width=3)
    im.crop((100, 200, 1500, 1450)).save(sys.argv[3])
    fig = Image.new('RGB', (1400, 800), 'white'); d = ImageDraw.Draw(fig)
    for k, r in enumerate(roads):
        n = len(r['y']); 
        for q, c in ((r['t'], (150, 120, 90)), (r['y'], (220, 30, 30))): d.line([(i * 1400 / n, 200 * k + 195 - q[i] * .4) for i in range(n)], fill=c)
    fig.save(sys.argv[3].replace('.png', '_side.png'))
