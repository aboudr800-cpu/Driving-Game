"""Every road of the big map as a true line: where it runs, how high, how it leans, its edges, rails and bridges. The canyon's, the forest's and the race park's roads as they are, the
highway, the roads that tie everything together, and an interchange wherever one of them reaches the highway. Metres, with the middle of the big map at 0, 0.
    python tools/world/lines.py WORK CANYON.ride FOREST.ride RACEPARK.ride        WORK: w2.npz of land.py. Makes lines.pkl, which ride.py turns into the map."""
import heapq, pickle, struct, sys, numpy as np
from numba import njit
from scipy import ndimage as nd
from scipy.interpolate import splprep, splev
from scipy.linalg import solveh_banded
from scipy.spatial import cKDTree
from level import LEVEL
WORK = sys.argv[1]; MID = np.array([18048., 10496.]); K = 14.  # the middle of the map in the metres of land.py; metres between its heights
OLD = {'canyon': ((5824, 15232), 0.), 'forest': ((5632, 4608), 20.), 'racepark': ((31040, 9536), 20.)}  # where the middle of each map there was comes to lie, a whole number of 64 m squares from the middle of this one, and how much higher
GROUND, TUNNEL, BRIDGE = 0, 1, 2; BARE, STEEL, PARAPET, JOIN = 0, 1, 5, 7; OPEN = 1e6
RAIL, HALF, AUX = 15.6, 15.4, 2.6  # the highway: from the middle to the rail and to the end of the paving, and how much wider it is beside a ramp
FROM, OUT, CLEAR, DECK = 440., 74., 6.7, 31.  # an interchange: where its ramps begin and end along the highway, how far out they reach the other road, how high that one crosses, how far out its bridge ends
z = np.load(WORK + '/w2.npz'); H, sea, lake = z['H'].astype('f'), z['sea'], z['lake']; own = np.maximum(z['wc'], z['wf']); shore = nd.distance_transform_edt(~sea) * K; H = np.where((own < .01) & ~sea, np.minimum(H, 1.4 + .055 * shore + (shore / 80) ** 2.2), H)  # beaches, and land that rises gently behind them
tarn = lake & (z['X'] > 20); t_ = nd.distance_transform_edt(~tarn) * K; H = np.where(tarn, 209 - np.minimum(.10 * nd.distance_transform_edt(tarn) * K, 17), np.where((t_ < 480) & ~sea, np.maximum(H, 211.2 + .05 * np.minimum(t_, 30) - .085 * np.maximum(t_ - 30, 0)), H)).astype('f')  # the mountain lake lies at 210: a bed under it, and a shore all round that holds it
pick = lambda p: nd.map_coordinates(H, [(p[:, 1] + MID[1]) / K - .5, (p[:, 0] + MID[0]) / K - .5], order=1, mode='nearest'); km = lambda *p: np.array(p, float) * 1000 - MID
long_ = lambda p: np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]; smooth = lambda v: v * v * (3 - 2 * v)
def even_climb(t, y0, y1, g0, g1, e=.2):
    """From y0 to y1 while t goes from 0 to 1: it starts at the slope g0, climbs evenly nearly all the way and ends at the slope g1."""
    g = (y1 - y0 - e / 2 * (g0 + g1)) / (1 - e); return y0 + np.where(t < e, g0 * t + (g - g0) * t * t / (2 * e), np.where(t > 1 - e, y1 - y0 - g1 * (1 - t) - (g - g1) * (1 - t) ** 2 / (2 * e), e / 2 * (g0 + g) + g * (t - e)))

def even(p, gap, loop=False):
    w = np.r_[p, p[:1]] if loop else p; s = long_(w); n = max(4, int(round(s[-1] / gap))); t = np.linspace(0, s[-1], n + 1); t = t[:-1] if loop else t; return np.stack([np.interp(t, s, w[:, i]) for i in (0, 1)], 1)
def ways(p, loop=False):
    d = np.stack([(np.roll(p[:, i], -1) - np.roll(p[:, i], 1)) if loop else np.gradient(p[:, i]) for i in (0, 1)], 1); return d / np.maximum(np.hypot(*d.T), 1e-6)[:, None]
def bends(d, gap, loop=False):  # above 0 to the left
    e = np.roll(d, -1, 0); t = np.arcsin(np.clip(d[:, 1] * e[:, 0] - d[:, 0] * e[:, 1], -1, 1)) / gap
    if not loop: t[-1] = 0
    return t
def climb(land, loop, weight, pins, limit, stiff, gap):  # as in forest_roads.py: near the land, never too steep, no sudden crests, and exactly at its pins
    n = len(land); pad = min(4000, n) if loop else 0; idx = np.arange(-pad, n + pad) % n; g = np.where(np.isnan(pins), land, pins)[idx]; w = np.where(np.isnan(pins), weight, 1e4)[idx]; m = len(g); limit = np.broadcast_to(limit, n)[idx][:-1]; hold = np.zeros(m - 1); want = np.zeros(m - 1)
    for _ in range(90):
        D = np.zeros((3, m)); D[2] = w; D[2, :-2] += stiff; D[2, 1:-1] += 4 * stiff; D[2, 2:] += stiff; D[1, 1:-1] -= 2 * stiff; D[1, 2:] -= 2 * stiff; D[0, 2:] += stiff; D[2, :-1] += hold; D[2, 1:] += hold; D[1, 1:] -= hold; b = w * g; b[:-1] -= hold * want; b[1:] += hold * want; y = solveh_banded(D, b); s = np.diff(y); over = np.abs(s) > limit * gap * 1.01
        if not over.any(): break
        want = np.where(over, np.sign(s) * limit * gap * .98, want); hold = np.where(over, np.minimum(np.maximum(hold * 3, .5), 3e4), hold)
    return y[pad:pad + n]
def runs(b, loop=False):  # where a row of yes and no says yes: from, how many
    n = len(b)
    if b.all(): return [(0, n)]
    s = int(np.argmin(b)) if loop else 0; c = np.r_[False, np.roll(b, -s), False].astype(int); d = np.diff(c); return [((a + s) % n, e - a) for a, e in zip(np.nonzero(d == 1)[0], np.nonzero(d == -1)[0])]

class Line:
    def __init__(L, name, p, y, gap, loop=False, half=4.6, lanes=(1.9, 0, 0, 0), kind=None, bank=None, divided=False, oneway=False, old=None):
        n = len(p); L.name, L.p, L.y, L.gap, L.loop, L.lanes, L.divided, L.oneway, L.old = name, p, y, gap, loop, lanes, divided, oneway, old; L.d = ways(p, loop); L.half = np.full(n, half) if np.isscalar(half) else half; L.kind = np.zeros(n, int) if kind is None else kind; L.bank = np.zeros(n) if bank is None else bank; L.edge = {-1: L.half + 1.8, 1: L.half + 1.8}; L.guard = {-1: np.zeros(n, int), 1: np.zeros(n, int)}; L.open = np.zeros(n, int)
    def side(L, lat): return np.stack([L.p[:, 0] - L.d[:, 1] * lat, L.p[:, 1] + L.d[:, 0] * lat], 1)
    def near(L, q): i = int(np.argmin(np.hypot(*(L.p - q).T))); return i, float(np.hypot(*(L.p[i] - q)))

def old_lines(name, path):
    b = open(path, 'rb').read(); h = struct.unpack('<16i', b[:64]); out = []; o = 96 + 32 * h[3]; P = np.frombuffer(b, np.dtype([('f', '<f4', 9), ('b', 'u1', 4)]), h[2], o); at, up = OLD[name]
    for k in range(h[3]):
        l = struct.unpack('<3i5f', b[96 + 32 * k:128 + 32 * k]); q = P[l[0]:l[0] + l[1]]; f = q['f'].astype(float); L = Line(f'{name} {k}', f[:, [0, 2]] + np.array(at) - MID, f[:, 1] + up, l[3], bool(l[2]), f[:, 6].copy(), l[4:], q['b'][:, 0].astype(int), f[:, 5].copy(), old=name); L.d = f[:, 3:5].copy(); L.edge = {-1: f[:, 7].copy(), 1: f[:, 8].copy()}; L.guard = {-1: q['b'][:, 1].astype(int), 1: q['b'][:, 2].astype(int)}; L.open = q['b'][:, 3].astype(int); out.append(L)
    return out

# ---- the highway
def highway():
    P = [(20.0, 11.2), (20.9, 13.0), (22.8, 13.55), (24.9, 13.0), (26.4, 11.3), (28.6, 10.3), (32.4, 11.1), (34.9, 9.6), (35.1, 6.6), (33.0, 4.6), (29.8, 3.6), (26.6, 4.0), (24.0, 5.4), (20.8, 6.7), (17.4, 7.4), (14.8, 6.7), (12.6, 6.6), (11.6, 8.3), (12.0, 10.0), (14.2, 10.9), (17.2, 9.7)]
    t, _ = splprep(np.array(P + P[:1]).T, s=0, per=True); p = even(np.array(splev(np.linspace(0, 1, 60000), t)).T[:-1] * 1000 - MID, 4., True); g = float(long_(np.r_[p, p[:1]])[-1] / len(p)); h = pick(p); wet = h < 1.5
    land = h.copy(); weight = np.full(len(p), .004)
    for a, m in runs(wet, True):  # over the bay on a long bridge that rises for the ships
        i = np.arange(a, a + m) % len(p); land[i] = np.minimum(46, 9 + .034 * g * np.minimum(np.arange(m), np.arange(m)[::-1])); weight[i] = .02
    land = nd.gaussian_filter1d(land, 60, mode='wrap')
    for x, z_, a, e in LEVEL.values(): i = int(np.argmin(np.hypot(*(p - km(x, z_)).T))); j = np.arange(i + int(a / g), i + int(e / g) + 1) % len(p); land[j] = np.median(h[j]); weight[j] = 5.
    y = climb(land, True, weight, np.full(len(p), np.nan), .042, 4e4, g); shape(p, y, 900., .1); h = pick(p); high = y - h > 11; high = nd.binary_closing(np.tile(high, 3), iterations=25)[len(p):2 * len(p)] | wet; kind = np.zeros(len(p), int)
    for a, m in runs(high, True):
        if m * g > 90: kind[np.arange(a - 6, a + m + 6) % len(p)] = BRIDGE
    d = ways(p, True); bank = nd.gaussian_filter1d(np.clip(nd.gaussian_filter1d(bends(d, g, True), 12, mode='wrap') * 40, -.04, .04), 10, mode='wrap'); L = Line('Ring Highway', p, y, g, True, HALF, (3.2, 6.8, 10.4, 0), kind, bank, divided=True); L.edge = {s: np.full(len(p), RAIL) for s in (-1, 1)}; L.guard = {s: np.where(kind == BRIDGE, PARAPET, STEEL) for s in (-1, 1)}; return L

# ---- roads found over the land, square by square: as short as the slopes allow, and never turning more sharply than a road can
F = 2; low = H[::F, ::F]; R_, C_ = low.shape; bad = nd.minimum_filter(H, 7)[::F, ::F] < 0; bad |= nd.maximum_filter(lake, 7)[::F, ::F]; busy = np.zeros(low.shape, 'f'); MOVES = np.array([(1, 0), (2, 1), (1, 1), (1, 2), (0, 1), (-1, 2), (-1, 1), (-2, 1), (-1, 0), (-2, -1), (-1, -1), (-1, -2), (0, -1), (1, -2), (1, -1), (2, -1)])
@njit(cache=True)
def search(h, cost, moves, a, b, ha, hb, step, grade, sharp):
    R, C = h.shape; n = R * C * 16; best = np.full(n, 1e18, np.float32); prev = np.full(n, -1, np.int32); heap = [(0., 0, 0)]; heap.pop(); goal = -1
    for k in range(16):
        if ha < 0 or k == ha: s = (a[1] * C + a[0]) * 16 + k; best[s] = 0; heapq.heappush(heap, (0., s, 0))
    while heap:
        f, s, _ = heapq.heappop(heap); k = s & 15; c = s >> 4; x, z = c % C, c // C; g = best[s]
        if f > g + step * ((x - b[0]) ** 2 + (z - b[1]) ** 2) ** .5 + .5: continue
        if x == b[0] and z == b[1] and (hb < 0 or min((k - hb) % 16, (hb - k) % 16) <= 1): goal = s; break
        for t in range(-2, 3):
            q = (k + t) % 16; u, v = x + moves[q, 0], z + moves[q, 1]
            if u < 0 or v < 0 or u >= C or v >= R: continue
            l = step * (moves[q, 0] ** 2 + moves[q, 1] ** 2) ** .5; e = abs(h[v, u] - h[z, x]) / l; w = g + l * (1 + (e / grade) ** 2.4) + (cost[v, u] + cost[z, x]) * l / step / 2 + (0. if t == 0 else 9. if abs(t) == 1 else sharp); m = (v * C + u) * 16 + q
            if w < best[m] - 1e-3: best[m] = w; prev[m] = s; heapq.heappush(heap, (w + step * ((u - b[0]) ** 2 + (v - b[1]) ** 2) ** .5, m, 0))
    out = []
    while goal >= 0: out.append(goal); goal = prev[goal]
    return out[::-1]
def leg(a, b, into=None, last=None, grade=.055, sharp=60.):
    """From a to b, setting out in the direction `into` and arriving in the direction `last` where they are given. Returns the line and the direction it arrived in."""
    c = [((q + MID) / K / F).astype(int) for q in (a, b)]; lo = np.maximum(np.minimum(*c) - 90, 0); hi = np.minimum(np.maximum(*c) + 91, (C_, R_)); box = (slice(lo[1], hi[1]), slice(lo[0], hi[0])); way = lambda u: -1 if u is None else int(np.argmax((MOVES / np.hypot(*MOVES.T)[:, None]) @ u)); found = search(low[box].astype('f4'), (busy[box] + np.where(bad[box], 3000, 0)).astype('f4'), MOVES, c[0] - lo, c[1] - lo, way(into), way(last), F * K, grade, sharp)
    if not found: raise SystemExit(f'no way from {a} to {b}')
    s = np.array(found); w = hi[0] - lo[0]; q = np.c_[(s >> 4) % w + lo[0], (s >> 4) // w + lo[1]] * F * K + F * K / 2 - MID; u = MOVES[s[-1] & 15]; return q, u / np.hypot(*u)
def taken(p, much=60., wide=3):  # where a road is, no other looks for its way
    m = np.zeros(low.shape, bool); c = ((even(p, 20.) + MID) / K / F).astype(int); m[np.clip(c[:, 1], 0, R_ - 1), np.clip(c[:, 0], 0, C_ - 1)] = True; busy[nd.binary_dilation(m, iterations=wide)] += much

def soften(p, gap, wide, held):
    """An even, flowing line through these places, without bends tighter than `wide` metres. `held`: straight pieces, from and to, that stay where they are."""
    q = even(p, gap); firm = np.zeros(len(q), bool); firm[[0, -1]] = True
    def settle(sigma, on):
        nonlocal q; m = nd.gaussian_filter1d(q, sigma, axis=0, mode='nearest'); q = q + (m - q) * on[:, None]
    for a, b in held: l = np.hypot(*(b - a)); u = (b - a) / l; r = q - a; lo, hi = (-2 if min(np.hypot(*(e - q[0])), np.hypot(*(e - q[-1]))) < 1 else 26 for e in (a, b)); firm |= (np.abs(r @ np.array([-u[1], u[0]])) < 3) & (r @ u > lo) & (r @ u < l - hi)  # its loose ends may bend a little
    free = np.clip(nd.distance_transform_edt(~firm) * gap / 40, 0, 1); settle(wide * .5 / gap, free); settle(wide * .3 / gap, free); free = np.where(firm, 0., 1.)
    for _ in range(6):  # stretch by stretch, wherever it is still too tight
        t = np.abs(bends(ways(q), gap)); t[:2] = t[-2:] = 0; todo = runs(nd.binary_dilation(t > .92 / wide, iterations=70))
        if not (t > .92 / wide).any(): break
        for a, m in todo:
            i = slice(a, a + m); v = q[i]; f = free[i].copy(); f[:3] = f[-3:] = 0
            for _ in range(900):
                t = np.abs(bends(ways(v), gap)); t[:2] = t[-2:] = 0; tight = nd.maximum_filter1d(t, 5) > .92 / wide
                if not tight.any(): break
                v = v + (nd.gaussian_filter1d(v, 3., axis=0, mode='nearest') - v) * (np.minimum(nd.gaussian_filter1d(tight.astype(float), 8) * 1.5, 1) * f)[:, None]
            q[i] = v
    return even(q, gap)

def shape(p, y, reach, keep, flat=30.):
    """The land eases towards a road over `reach` metres, so that it runs through valleys and over saddles and not through walls: `keep` is how much of the difference stays. The old maps' own land stays as it is."""
    global H, low; a = max(1, int(28 / max(np.hypot(*(p[1] - p[0])), .1))); q, v = p[::a], y[::a]; c = ((q + MID) / K - .5); x0, z0 = np.maximum(np.floor(c.min(0) - reach / K).astype(int), 0); x1, z1 = np.ceil(c.max(0) + reach / K).astype(int) + 1; box = (slice(z0, min(z1, H.shape[0])), slice(x0, min(x1, H.shape[1]))); h = H[box]; Z, X_ = np.mgrid[box]; g = np.stack([X_.ravel(), Z.ravel()], 1); t = cKDTree(c); d, i = t.query(g, k=6, distance_upper_bound=reach / K); ok = np.isfinite(d); w = np.where(ok, np.clip(1 - d * K / reach, 0, 1) ** 2 / np.maximum(d * K, 14), 0); on = w.sum(1) > 0; to = (w * v[np.minimum(i, len(v) - 1)]).sum(1)[on] / w.sum(1)[on]
    f = smooth(np.clip(1 - (d[on, 0] * K - flat) / (reach - flat), 0, 1)) * (1 - own[box].ravel()[on]); f = f * (h.ravel()[on] > 1.5) * ~lake[box].ravel()[on]; o = h.ravel().copy(); o[on] += (to - o[on]) * f * (1 - keep); H[box] = np.maximum(o.reshape(h.shape), np.where(h > 0, 1.6, h)); low = H[::F, ::F]

class Crossing:  # where a road goes over the highway
    def __init__(X, ring, name, near, side):
        """Finds the best place within a kilometre of `near`: gentle land, a straight highway, no bridge. `side`: where the road that ends here comes from, or None when it runs on past."""
        i, _ = ring.near(km(*near)); n = len(ring.p); g = ring.gap; reach = int(446. / g); best = None
        for j in range(i - 230, i + 231, 5):
            w = np.arange(j - reach, j + reach) % n; lat = [np.abs(pick(ring.side(l)[w]) - ring.y[w]).mean() for l in (-70, 70)]; cost = sum(lat) + (ring.kind[w] == BRIDGE).sum() * 5 + np.abs(ring.bank[w]).mean() * 300 + abs(j - i) * g / 120
            if best is None or cost < best[0]: best = cost, j % n
        X.i = best[1]; X.name, X.ring, X.cost = name, ring, best[0]; X.at = ring.p[X.i]; X.d = ring.d[X.i]; X.n = np.array([-X.d[1], X.d[0]]); X.y = ring.y[X.i] + CLEAR; X.s = 0 if side is None else (1 if (km(*side) - X.at) @ X.n > 0 else -1)
    def out(X, lat): return X.at + X.n * lat

def knit(L, every):
    """Where this road ends on another one it takes over that one's surface, its height, its slope and its lean, and only then goes its own way: no step to drive over, across the whole width of the road. Returns the worst step there was."""
    worst = 0.
    for e in (0, 1):
        o = np.arange(len(L.p))[::-1] if e else np.arange(len(L.p)); tip = L.p[o[0]]; best = None
        for q in every:
            if q is L or q.oneway or (q is every[0]) or (q.old == L.old == 'racepark'): continue
            j, d = q.near(tip)
            if d < 9 and abs(q.y[j] - L.y[o[0]]) < 3 and abs(q.d[j] @ L.d[o[0]]) < .9 and (best is None or d < best[0]): best = d, q
        if best is None: continue
        q = best[1]; m = int(min(len(o), 190 / L.gap)); o = o[:m]; P = L.p[o]; j = cKDTree(q.p).query(P)[1]; n = len(q.p); i1 = np.clip(j + 1, 0, n - 1); i0 = np.clip(j - 1, 0, n - 1); slope = (q.y[i1] - q.y[i0]) / np.maximum((i1 - i0) * q.gap, 1e-6); v = P - q.p[j]; lon = (v * q.d[j]).sum(1); lat = v[:, 1] * q.d[j][:, 0] - v[:, 0] * q.d[j][:, 1]; top = q.y[j] + lon * slope + lat * q.bank[j]
        out = np.nonzero(np.abs(lat) >= q.half[j] + .5)[0]
        if not len(out): continue
        a = max(1, int(out[0])); s = np.arange(m) * L.gap; right = np.stack([-L.d[o][:, 1], L.d[o][:, 0]], 1); lean = (right * q.d[j]).sum(1) * slope + (right[:, 1] * q.d[j][:, 0] - right[:, 0] * q.d[j][:, 1]) * q.bank[j]; worst = max(worst, abs(top[a] - L.y[o[a]]) + abs(lean[a] - L.bank[o[a]]) * L.half[o[a]])
        go = (top[a] - top[a - 1]) / L.gap; reach = 24. if L.old else 75.; u = np.maximum(s - s[a], 0); Y = L.y[o]; own = (Y[min(a + 1, m - 1)] - Y[a]) / L.gap; off = top[a] - Y[a] + (go - own) * 12 * (1 - np.exp(-u / 12)); t = np.clip(u / reach, 0, 1); w = t ** 3 * (t * (6 * t - 15) + 10); new = np.where(s <= s[a], top, Y + off * (1 - w)); k = np.clip(u / (reach * .7), 0, 1); k = k * k * (3 - 2 * k); L.y[o] = new; L.bank[o] = np.where(s <= s[a], lean, lean[a] * (1 - k) + L.bank[o] * k)
    return worst

def rails(L, ground, others, edges=True):
    """A rail wherever the land falls away, and none where roads meet; open to the land beside it where that is gentle."""
    n = len(L.p); dist, _ = others.query(L.p, distance_upper_bound=60); meet = np.minimum(nd.minimum_filter1d(np.minimum(dist, 1e3), int(24 / L.gap) | 1), 1e3); w = int(20 / L.gap)
    for s in (-1, 1):
        at = lambda l: ground(L.side(l * s)) - L.y; h = L.half; a, b, c = at(h + 7), at(h + 12), at(h + 19); drop = np.minimum(np.minimum(a, b * .7), c * .45) < -2.6; drop = nd.binary_opening(nd.binary_closing(np.pad(drop, 40, mode='edge'), iterations=w), iterations=max(2, w // 2))[40:-40]; soft = (np.abs(a) < 1.6) & (np.abs(b) < 3.2) & ~drop; soft = nd.binary_opening(np.pad(soft, 40, mode='edge'), iterations=w)[40:-40]
        g = np.where(L.kind == BRIDGE, PARAPET, np.where(meet < 13 + h, JOIN, np.where(drop, STEEL, BARE))); e = np.select([g == PARAPET, g == JOIN, g == STEEL, soft], [h + .55, h + 3.4, h + .95, OPEN], h + 1.8)
        for way in (1, -1):  # it narrows gently to where a rail or wall begins, so nothing catches a car's nose
            for c_ in range(n):
                j = c_ if way > 0 else n - 1 - c_; q = j - way
                if g[j] in (BARE, JOIN) and 0 <= q < n: e[j] = min(e[j], e[q] + .1 * L.gap)
        L.edge[s], L.guard[s] = e, g

def lay(name, p, gap, half, lanes, limit, tie, X, land):
    """A road's height: near the land, over the highway where it crosses it, and as high as the roads it touches (`tie`: their points and heights)."""
    n = len(p); h = land(p); target = np.maximum(h, 2.2); pins = np.full(n, np.nan); weight = np.full(n, .02); cap = np.full(n, limit); far, i = cKDTree(tie[:, :2]).query(p); near = far < 4.6; off = p - tie[i, :2]; level = tie[i, 2] + np.clip(off[:, 1] * tie[i, 3] - off[:, 0] * tie[i, 4], -8, 8) * tie[i, 5]; pins[near] = level[near]; soft = (far >= 4.6) & (far < 26); target = np.where(soft, level, target); weight = np.where(soft, 60 * np.exp(-(far - 4.6) / 3.2) + .02, weight); away = nd.distance_transform_edt(far >= 14) * gap if (far < 14).any() else np.full(n, 1e3); cap = .03 + (limit - .03) * np.clip((away - 8) / 90, 0, 1); kind = np.zeros(n, int)
    for x in X:
        q = p - x.at; lat = q @ x.n; on = (np.abs(q @ x.d) < 25) & (np.abs(lat) < OUT + 14); pins[on & (np.abs(lat) < DECK + 4)] = x.y; a = np.abs(lat[on]); target[on] = x.y - .03 * np.maximum(a - DECK, 0); weight[on] = 3; cap[on] = np.minimum(cap[on], .045); kind[(np.abs(q @ x.d) < 25) & (np.abs(lat) < DECK)] = BRIDGE
    y = climb(target, False, weight, pins, cap, 2.4e4 / gap, gap); free = np.clip(nd.distance_transform_edt(np.isnan(pins)) / 4, 0, 1) if (~np.isnan(pins)).any() else np.ones(n)
    for _ in range(90): a, b = np.r_[y[:1], y[:-1]], np.r_[y[1:], y[-1:]]; y = y + free * ((a + b) / 2 - y) * .5  # and short bumps go
    hold = np.clip(nd.distance_transform_edt(np.isnan(pins)) * gap / 30, 0, 1) if (~np.isnan(pins)).any() else np.ones(n)
    for _ in range(3): y = y + smooth(hold) * (nd.gaussian_filter1d(y, 13 / gap, mode='nearest') - y)  # a level stretch turns into a slope in a curve, not at a point
    far_ = np.clip((far - 4.6) / 30, 0, 1)
    for _ in range(2): y = y + smooth(far_) * (nd.gaussian_filter1d(y, 10 / gap, mode='nearest') - y)  # nor at the ends of a bridge
    deep = y - h; b = nd.binary_closing(np.pad(deep > 9, 30), iterations=int(15 / gap))[30:-30]
    for a, m in runs(b):  # over a gorge on a bridge
        if m * gap > 30 and np.nanmin(np.where(np.isnan(pins[a:a + m]), 1, 0) if m else 1) > 0: kind[max(0, a - 2):a + m + 2] = BRIDGE
    d = ways(p); bank = np.clip(nd.gaussian_filter1d(bends(d, gap), 12 / gap) * 5.2, -.065, .065) * np.clip((np.minimum(far, 1e3) - 8) / 25, 0, 1)
    for x in X: bank *= np.clip((np.hypot(*(p - x.at).T) - OUT - 20) / 40, 0, 1)
    return Line(name, p, y, gap, False, half, (lanes, 0, 0, 0), kind, nd.gaussian_filter1d(bank, 8 / gap))

def ramps(x, cross):
    """The four one-way ramps of an interchange, each driven the way it is drawn: off the highway's outer edge and up to the road that crosses it, or from there down to the highway."""
    R = x.ring; n = len(R.p); out = []; m = int((360. if x.name == "West Bay" else FROM) / R.gap)  # West Bay is level, and the street to the towers leaves the highway just past it
    for s in (1, -1):  # the right-hand side for those who drive along the highway's points, then for those who drive the other way
        for off in (True, False):
            u = np.arange(0, m + 1) / m; lat = 14.2 + (OUT - 14.2) * (u ** 3 * (u * (6 * u - 15) + 10)); j = (x.i + (np.arange(-m, 1) if off else np.arange(m, -1, -1)) * s) % n; b = R.bank[j]; straight = x.at + np.outer((np.arange(-m, 1) if off else np.arange(m, -1, -1)) * s * R.gap, x.d); bow = R.p[j] + np.stack([-R.d[j][:, 1], R.d[j][:, 0]], 1) * (lat * s)[:, None]; p = bow + (straight + x.n * (lat * s)[:, None] - bow) * smooth(np.clip(u * 1.6 - .6, 0, 1))[:, None]
            c, _ = cross.near(x.out(s * OUT)); hw = R.y[j] + b * lat * s; t = np.clip((u - .27) / .73, 0, 1); go = np.gradient(R.y[j]).mean() / R.gap; k0 = int(np.ceil(.27 * m)); y = np.where(t > 0, even_climb(t, hw[k0], cross.y[c], (hw[k0] - hw[k0 - 6]) / 6 * m * .73, 0.), hw); y[-3:] = cross.y[c]; y = np.where(u < .25, hw, nd.gaussian_filter1d(y, 3, mode='nearest')); bank = b * s * np.clip(1 - t * 3, 0, 1)
            if not off: p, y, bank = p[::-1], y[::-1], -bank[::-1]
            q = even(p, 3.); w = long_(p) / long_(p)[-1]; v = long_(q) / long_(q)[-1]; L = Line(f"{x.name} {'off' if off else 'on'} {'+' if s > 0 else '-'}", q, np.interp(v, w, y), float(long_(q)[-1] / (len(q) - 1)), False, 3.5, (.3, 0, 0, 0), None, np.interp(v, w, bank), oneway=True); L.joins = (x.i, s, off); out.append(L)
            # The highway is a little wider from before the ramp to where the two have parted, and its rail stands back there.
            k = np.arange(0, m + 1); lane = np.arange(-40, m + 1); wide = AUX * smooth(np.clip((lane + 40) / 22, 0, 1)) * smooth(np.clip((.38 * m - lane) / (.11 * m), 0, 1)); jj = (x.i + (lane - m if off else m - lane) * s) % n; e = R.edge[s]; e[jj] = np.maximum(e[jj], RAIL + wide); part = np.interp(lane, k, lat); gone = (lane >= -2) & (part < 26); R.guard[s][jj[gone]] = JOIN
    return out

if __name__ == '__main__':
    old = old_lines('canyon', sys.argv[2]) + old_lines('forest', sys.argv[3]) + old_lines('racepark', sys.argv[4]); ring = highway(); print('highway %.1f mi, steepest %.1f%%, bridges %.1f km, digs to %.0f m' % (len(ring.p) * ring.gap / 1609, np.abs(np.diff(ring.y)).max() / ring.gap * 100, (ring.kind == BRIDGE).sum() * ring.gap / 1000, (pick(ring.p) - ring.y).max()))
    canyon, forest, park = old[0], old[4], next(l for l in old if l.name == 'racepark 5'); X = {}
    for key, name, near, side in (('A', 'West Bay', (20.5, 12.4), (19.5, 14.5)), ('B', 'Snow Pass', (17.4, 7.4), (17.3, 4.6)), ('C', 'Highlands', (23.2, 5.8), None), ('D', 'Lake North', (26.6, 4.0), (26, 5)), ('E', 'Lake East', (29.8, 3.6), (29, 6.2)), ('F', 'East Bay', (26.0, 11.8), None), ('G', 'East Beach', (33.6, 10.7), (34, 12.2)), ('H', 'Canyon', (12.0, 10.0), (9.75, 11.4)), ('I', 'Forest', (12.6, 6.6), (10.2, 5.6)), ('J', 'Oak Hills', (14.2, 10.9), (12.5, 12.7)), ('K', 'Eastridge', (35.2, 8.0), (33.5, 8.1)), ('L', 'Pine Ridge', (33.3, 4.75), (33.2, 6.2)), ('M', 'Race Park', (29.3, 10.3), (30.2, 9.6)), ('N', 'Downtown', (17.8, 9.7), (18.2, 11.6))): X[key] = Crossing(ring, name, near, side); x = X[key]; print(key, name, 'highway at %.0f m, cost %.0f, %.1f km along' % (ring.y[x.i], x.cost, x.i * ring.gap / 1000))
    at = lambda L, x, y: ('on', L, L.near(km(x, y))[0])
    def away(L, i, to, far=48.): n = np.array([-L.d[i, 1], L.d[i, 0]]); return L.p[i] + n * far * (1 if (to - L.p[i]) @ n > 0 else -1)  # square off a road, towards somewhere
    tip = 0 if park.p[0, 0] < park.p[-1, 0] else -1; into = park.d[tip] * (-1 if tip == 0 else 1); start = park.p[tip]
    roads = [  # name, half its width, middle of a lane, tightest bend, steepest, the way: places, and crossings by their letter
        ('Coast Road West', 6., 2.1, 70, .07, [at(canyon, 10.2, 14.8), (12.3, 13.6), (13.6, 12.5), (15.6, 12.7), (17.4, 13.2), (19.4, 14.5), 'A']),
        ('Summit Road', 4.6, 1.85, 40, .09, ['B', (17.3, 4.6), (16.85, 2.9), (19.8, 2.7), 'C']),
        ('Lake Road', 4.6, 1.85, 45, .08, ['D', (24.9, 5.2), (26.2, 6.9), (28.9, 6.65), 'E']),
        ('Coast Road East', 6., 2.1, 60, .08, ['G', (34.0, 12.2), (32.0, 14.0), (30.0, 13.6), (28.3, 14.6), (26.4, 14.6), (25.0, 13.6), 'F', (27.4, 8.2)]),
        ('Canyon Link', 5., 1.95, 50, .08, [at(canyon, 9.75, 11.4), 'H']), ('Forest Link', 5., 1.95, 50, .08, [at(forest, 10.2, 5.6), 'I']), ('Ridge Road', 4.6, 1.85, 40, .09, [at(forest, 6.5, 7.0), at(canyon, 6.6, 12.1)]),
        ('Oak Hills Drive', 5., 1.95, 50, .08, ['J', (11.9, 12.75), 'Coast Road West']), ('Eastridge Drive', 5., 1.95, 50, .08, ['K', (33.55, 8.1), (33.2, 6.2), 'L']), ('Speedway Drive', 5., 1.95, 60, .07, [('tip', start, start + into * 70), 'M']), ('Harbor Avenue', 6., 2.1, 90, .07, ['N', (18.1, 11.0), (18.3, 12.8), 'Coast Road West'])]
    ends = {'Summit Road': 'Lake Road', 'Coast Road East': 'Lake Road'}; lines = {}; tie = np.concatenate([np.c_[l.p, l.y, l.d, l.bank] for l in old]); [taken(l.p, 500., 1) for l in old]; taken(ring.p, 200., 4)
    for x in X.values(): taken(np.array([x.out(-OUT - 60), x.out(OUT + 60)]), 90., 4)
    unit = lambda v: v / np.hypot(*v)
    for name, half, lane, wide, limit, way in sorted(roads, key=lambda r: r[0] in ends or r[0] in ('Oak Hills Drive', 'Harbor Avenue')):
        p, held, now, into, near = [], [], None, None, []; way = way + ([ends[name]] if name in ends else []); grade = limit * .62
        def go(b, last=None):
            q, d = leg(now, b, into, last, grade, 25. if wide < 45 else 60.); ok = np.ones(len(q), bool); ok[[0, -1]] = False; ok &= (into is None) | (np.hypot(*(q - now).T) > 130); ok &= (last is None) | (np.hypot(*(q - b).T) > 130); p.extend(([] if into is None else [now + into * np.array([[0], [30]])]) + [q[ok]] + ([] if last is None else [b - last * np.array([[30], [0]])])); far = np.hypot(*(q - b).T) > 150; [taken(x, 1200., 2) for x in near if len(x)]; near[:] = [q[~far]]; far.any() and taken(q[far], 1200., 2); return d
        for k, w in enumerate(way):  # the places in order, with a straight piece over the highway at every crossing and at every end
            if isinstance(w, str) and w in X:
                x = X[w]; s = x.s or (1 if (now - x.at) @ x.n > 0 else -1); a, b = x.out(s * (OUT + 40)), x.out(-s * (OUT + (2.5 if x.s else 40)))
                if k == 0: a, b = b, a
                else: go(a + unit(a - b) * 30, unit(b - a))
                q = np.array([a, b])
            elif w[0] == 'tip': q = np.array(w[1:])
            elif w[0] == 'on' or isinstance(w, str):
                nxt = way[k + 1] if k == 0 else None; to = now if nxt is None else X[nxt].at if isinstance(nxt, str) else nxt[1].p[nxt[2]] if nxt[0] == 'on' else km(*nxt); L, i = (lines[w], lines[w].near(now)[0]) if isinstance(w, str) else w[1:]; a = away(L, i, to); e = L.p[i]
                if k == 0: q = np.array([e, a])
                else: go(a + unit(a - e) * 30, unit(e - a)); q = np.array([a, e])
            else: into = go(km(*w)); p.append(km(*w)[None]); now = km(*w); continue
            p.append(q); held.append(q); into = unit(q[1] - q[0]); now = q[1] + into * 30
        p = soften(np.concatenate(p), 3., wide, held)
        L = lay(name, p, float(long_(p)[-1] / (len(p) - 1)), half, lane, limit, tie, [X[w] for w in way if isinstance(w, str) and w in X], pick); shape(L.p[L.kind == GROUND], L.y[L.kind == GROUND], 260., .35, 14.); lines[name] = L; tie = np.r_[tie, np.c_[L.p, L.y, L.d, L.bank]]; taken(L.p)
        k = np.abs(bends(L.d, L.gap)); dig = pick(L.p) - L.y; print('%-16s %.1f mi, tightest bend %.0f m, steepest %.1f%%, bridges %d m, digs over 12 m on %.0f%%, most %.0f' % (name, len(p) * 3 / 1609, 1 / np.percentile(k, 99.8), np.abs(np.diff(L.y)).max() / L.gap * 100, (L.kind == BRIDGE).sum() * 3, 100 * (dig > 12).mean(), dig.max()))
    side = [r for x in X.values() for r in ramps(x, next(l for l in lines.values() if l.near(x.at)[1] < 5))]; everything = [ring] + old + list(lines.values()) + side
    was = sorted(((knit(l, everything), l.name) for l in old + list(lines.values()) + side if not l.loop), reverse=True); print('steps taken out where roads meet: %d, the worst' % sum(w > .03 for w, _ in was), ', '.join('%s %.2f m' % (n, w) for w, n in was[:6]))
    # The ramps' ends on the crossing roads and the ends of roads on others: no rail stands in the way there.
    own = np.concatenate([np.full(len(l.p), k) for k, l in enumerate(everything)]); pts = np.concatenate([l.p for l in everything]); hs = np.concatenate([l.y for l in everything])
    for k, l in enumerate(everything):
        if l.old or l is ring: continue
        o = own != k; o &= (own != 0) | (not l.oneway); near = cKDTree(l.p); d_, i_ = near.query(pts, distance_upper_bound=60); o &= np.isfinite(d_); o[o] &= np.abs(hs[o] - l.y[i_[o]]) < 2.5; rails(l, pick, cKDTree(pts[o]) if o.any() else cKDTree([[1e7, 1e7]]))
    for l in list(lines.values()):
        for e in (0, -1):
            for q in old:
                i, d_ = q.near(l.p[e])
                if d_ > 9: continue
                b = l.p[6 if e == 0 else -7] - q.p[i]; s = 1 if -b[0] * q.d[i, 1] + b[1] * q.d[i, 0] > 0 else -1; j = np.nonzero((np.hypot(*(q.p - l.p[e]).T) < 17) & (q.kind == GROUND))[0]; q.guard[s][j] = JOIN; q.edge[s][j] = q.half[j] + 3.4; print(l.name, 'meets', q.name, 'at %.0f, %.0f' % tuple(l.p[e]))
    busy = np.zeros(len(ring.p), bool)
    for x in X.values(): busy[np.arange(x.i - 150, x.i + 151) % len(busy)] = True
    for i in range(200, len(ring.p) - 60, 400):  # a gap in the middle for those who may turn there, a mile apart
        if not busy[i - 20:i + 30].any() and (ring.kind[i - 20:i + 30] == GROUND).all(): ring.open[i:i + 15] = 1
    # Do any two cross where they should not?
    for k, l in enumerate(everything):
        t = cKDTree(l.p); d_, i_ = t.query(pts, distance_upper_bound=6); o = np.isfinite(d_) & (own > k); hit = {}
        for a in np.nonzero(o)[0]: hit.setdefault(own[a], []).append((a, i_[a]))
        for m_, v in hit.items():
            for a, b in v[:1]:
                q = everything[m_]; e = min(a - np.argmax(own == m_), np.argmax(own == m_) + len(q.p) - 1 - a, b if not l.loop else 1e9, len(l.p) - 1 - b if not l.loop else 1e9)
                if e > 8 and abs(hs[a] - l.y[b]) < 5: print('CROSSES', l.name, q.name, pts[a].round(), 'heights %.1f %.1f' % (l.y[b], hs[a]))
    np.save(WORK + '/shaped.npy', H); print(len(pts), 'points', len(everything), 'roads, %.0f mi without the ramps' % (sum(len(l.p) * l.gap for l in everything if not l.oneway) / 1609)); pickle.dump(([l.__dict__ for l in everything], {k: (x.name, x.at, x.d, x.i, x.y, x.s) for k, x in X.items()}), open(WORK + '/lines.pkl', 'wb'))
