"""The race park: a quarter mile with everything round it, a circuit of its own, a paddock between them, in low hills. Writes the map to drive on, the same kind the others are (ride_map.mjs says what is in it), and what stands there for unreal_scene.py and the game.
    python tools/unreal/race_park.py [out folder, unreal/Data as a rule] [picture.png from above]
Metres; x east, z south, y up. The strip runs east along z = 0; its start line is at START. Turns are degrees from east towards south. Everything is worked out here, so that one can move a corner by changing one number."""
import json, os, struct, sys, numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
OUT = sys.argv[1] if len(sys.argv) > 1 else 'unreal/Data'; PICTURE = sys.argv[2] if len(sys.argv) > 2 else None
SIZE, N, TILE, SQ, GAP = 6144., 1536, 64., 64, 2.; GROUND = 0; BARE, STEEL, STONE, PARAPET, JOIN = 0, 1, 2, 5, 7
START, QUARTER, LANE = -600., 402.336, 4.6; LEVEL = 100.  # the strip lies dead level, and so does the paddock

# ---- the land before anybody built here: quiet in the middle, hills all round
rng = np.random.default_rng(41); layers = []
for metres, high in ((1500, 34.), (720, 15.), (330, 6.5), (150, 2.6), (64, .9), (27, .3)): n_ = int(SIZE * 1.6 / metres * 3) + 8; a_ = nd.gaussian_filter(rng.normal(size=(n_, n_)), 1.25); layers.append((a_ / a_.std() * high, metres / 3, n_))  # hills upon hills, none like the other
def hills(x, z): return sum(nd.map_coordinates(a, [z / m + n / 2, x / m + n / 2], order=3, mode='nearest') for a, m, n in layers)
rises = [(690, -1250, 40., 330), (420, -960, -8., 120), (-150, -1290, 27., 300), (-610, -952, 7.5, 85), (-850, -590, -6., 170), (-500, -600, 5., 100), (30, -520, -3.5, 130)]  # the circuit climbs and falls over these: x, z, metres, how wide
BOWL = (29, -520, 175., .15)  # here it leans further than anywhere else: x, z, how far round, height for every metre across
def climbs(x, z): return sum(h * np.exp(-((x - a) ** 2 + (z - b) ** 2) / (w * w)) for a, b, h, w in rises) * np.clip((-z - 262) / 120, 0, 1)
def wild(x, z):
    x, z = np.asarray(x, float), np.asarray(z, float); h = hills(x, z); far = np.hypot(x / 1.25, z + 430); ring = np.clip((far - 1050) / 1500, 0, 1); near = np.clip((far - 500) / 700, 0, 1)
    return LEVEL - 1.2 + h * (.10 + .55 * near * near * (3 - 2 * near) + .9 * ring) + 105 * ring ** 1.6 + climbs(x, z)

# ---- the roads
def corners(points, loop):
    """Straights and arcs: each point is x, z and the radius of the bend there."""
    p = np.array([q[:2] for q in points], float); r = [q[2] if len(q) > 2 else 0 for q in points]; n = len(p); out = []
    for i in range(n):
        if not loop and i in (0, n - 1): out.append(p[i][None]); continue
        a, b, c = p[i - 1], p[i], p[(i + 1) % n]; u, v = (a - b) / np.hypot(*(a - b)), (c - b) / np.hypot(*(c - b)); half = np.arccos(np.clip(u @ v, -1, 1)) / 2; t = r[i] / np.tan(half); assert t < np.hypot(*(a - b)) and t < np.hypot(*(c - b)), (points[i], 'does not fit')
        m = b + (u + v) / np.hypot(*(u + v)) * r[i] / np.sin(half); s, e = b + u * t - m, b + v * t - m; w = np.arctan2(s[0] * e[1] - s[1] * e[0], s @ e); k = np.linspace(0, w, max(3, int(abs(w) * r[i] / 1.0))); out.append(m + np.stack([s[0] * np.cos(k) - s[1] * np.sin(k), s[0] * np.sin(k) + s[1] * np.cos(k)], 1))
    q = np.concatenate(out + ([out[0][:1]] if loop else [])); d = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]; many = int(round(d[-1] / GAP)); at = np.linspace(0, d[-1], many + 1)[:many + (0 if loop else 1)]; q = np.stack([np.interp(at, d, q[:, i]) for i in (0, 1)], 1)
    return np.stack([nd.gaussian_filter1d(q[:, i], 7, mode='wrap' if loop else 'nearest') for i in (0, 1)], 1), d[-1] / many  # softened, so that no bend begins from one moment to the next
CIRCUIT = [(800, -232, 72), (775, -470, 190), (865, -700, 200), (745, -930, 180), (800, -1185, 62),  # one: left, and up through three fast sweepers to the top of the hill
    (565, -1215, 46), (520, -1062, 27), (392, -1036, 25), (352, -858, 62),                          # the drop: blind over the edge, right, left, down
    (128, -838, 105), (118, -468, 87), (-60, -468, 87),                                              # the bowl: one long banked bend, all the way round
    (-86, -1190, 66), (-405, -1222, 150), (-852, -596, 17),                                          # up again, and flat out over a crest down to the hairpin
    (-585, -712, 48), (-492, -522, 40), (-668, -430, 38), (-660, -232, 58)]                          # left, right, left and home
ROADS = [dict(name='Strip', way=[(-886, 0), (840, 0)], half=9.15, edge=9.75, lane=LANE, wall=PARAPET), dict(name='Circuit', way=CIRCUIT, loop=True, half=6.5, edge=0, lane=3.2, wall=STEEL),
    dict(name='Return road', way=[(626, 10), (742, 34, 16), (738, 72, 16), (560, 68, 200), (-760, 66, 60), (-890, 40)], half=4, edge=6, lane=2, wall=BARE), dict(name='Pit lane', way=[(-470, -226), (-400, -205, 90), (-300, -196, 90), (420, -196, 90), (520, -205, 90), (590, -226)], half=5, edge=6.5, lane=2.5, wall=BARE),
    dict(name='Paddock road', way=[(-120, -186), (-160, -120, 45), (-300, -96, 60), (-780, -96, 50), (-900, -60)], half=4.5, edge=6.2, lane=2.25, wall=BARE), dict(name='Entrance', way=[(-960, -70), (-1090, -100, 90), (-1330, 60, 140), (-1560, 40, 120), (-1900, 190)], half=4.2, edge=6.2, lane=2.1, wall=BARE)]
PADS = [dict(name='Paddock', x=-925., z=0., dx=0., dz=1., along=118., deep=52.), dict(name='Pits', x=55., z=-160., dx=1., dz=0., along=170., deep=27.)]  # round ends: deep is their radius

def lay(road):
    loop = road.get('loop', False); p, gap = corners(road['way'], loop); n = len(p); mode = 'wrap' if loop else 'nearest'; d = np.stack([(np.roll(p[:, i], -1) - np.roll(p[:, i], 1)) if loop else np.gradient(p[:, i]) for i in (0, 1)], 1); d /= np.hypot(*d.T)[:, None]; e = np.roll(d, -1, 0); turn = (d[:, 0] * e[:, 1] - d[:, 1] * e[:, 0]) / gap
    if not loop: turn[-1] = 0
    turn = nd.gaussian_filter1d(turn, 5, mode=mode); y = np.full(n, LEVEL)
    if road['name'] == 'Circuit': y = LEVEL + climbs(*p.T); y = nd.gaussian_filter1d(y, 14, mode=mode)
    if road['name'] == 'Entrance': y = nd.gaussian_filter1d(LEVEL * (1 - (w := np.clip((np.arange(n) * gap - 210) / 420, 0, 1))) + (nd.gaussian_filter1d(wild(*p.T), 60, mode=mode) + .5) * w, 30, mode=mode)
    deep = nd.gaussian_filter1d(np.where(np.hypot(p[:, 0] - BOWL[0], p[:, 1] - BOWL[1]) < BOWL[2], BOWL[3], .07), 16, mode=mode); bank = np.clip(turn * (3.4 + 12 * (deep - .07) / .08) if road['name'] == 'Circuit' else turn * 0, -deep, deep); bank = nd.gaussian_filter1d(bank, 9, mode=mode); half = np.full(n, road['half']); left = np.full(n, road['edge']); right = left.copy()  # Bank: height for every metre to the right; a bend to the right lies lower there
    if road['name'] == 'Circuit':
        speed = np.sqrt(np.minimum(1.25 * 9.81 / np.maximum(np.abs(turn), 1e-4), 78. ** 2)); ds = gap
        for _ in range(2):  # how fast one arrives, for how much room there has to be: braking at 1.1 g
            for i in range(2 * n - 1, -1, -1): j = i % n; speed[j] = min(speed[j], np.sqrt(speed[(j + 1) % n] ** 2 + 2 * 10.8 * ds))
        out = nd.maximum_filter1d(np.abs(turn), 45, mode=mode); room = 5 + np.clip(out * 700, 0, 17); room = nd.gaussian_filter1d(nd.maximum_filter1d(room, 25, mode=mode), 16, mode=mode); side = nd.gaussian_filter1d(np.sign(turn) * (np.abs(turn) > .002), 14, mode=mode)
        left = half + np.where(side > .05, room, 5 + (room - 5) * .35); right = half + np.where(side < -.05, room, 5 + (room - 5) * .35); left = nd.gaussian_filter1d(left, 9, mode=mode); right = nd.gaussian_filter1d(right, 9, mode=mode); road['speed'] = speed
        south = (p[:, 1] > -245) & (p[:, 0] > -440) & (p[:, 0] < 560); right = np.where(d[:, 0] > 0, np.where(south, half + 3.2, right), right); right = nd.gaussian_filter1d(right, 4, mode=mode)  # the pit wall
    return dict(road, p=p, d=d, y=y, bank=-bank if False else bank * -1, half=half, left=left, right=right, gap=gap, loop=loop, turn=turn)
roads = [lay(r) for r in ROADS]; every = np.concatenate([r['p'] for r in roads]); of = np.concatenate([np.full(len(r['p']), i) for i, r in enumerate(roads)])
def yard(P, x, z): a, b = (x - P['x']) * P['dx'] + (z - P['z']) * P['dz'], (z - P['z']) * P['dx'] - (x - P['x']) * P['dz']; return np.hypot(np.maximum(0, np.abs(a) - (P['along'] - P['deep'])), b) - P['deep']
for i, r in enumerate(roads):  # where roads meet each other or a yard there is no wall between them, and they lie flat
    tree = cKDTree(every[of != i]); others = np.concatenate([np.maximum(q['left'], q['right']) for j, q in enumerate(roads) if j != i]); dist, k = tree.query(r['p']); into = np.min([yard(P, *r['p'].T) for P in PADS], 0); meet = np.minimum(dist - r['half'] - 5, into - 6) if r['name'] != 'Strip' else np.minimum(np.where(np.abs(r['p'][:, 0] - 636) < 14, 0, 99), into - 2)
    if r['name'] == 'Circuit': meet = np.minimum(np.where((dist < 14) & (r['p'][:, 1] > -245), 0, 99), 99)
    r['meet'] = meet; join = meet < 3; g = np.where(join, JOIN, r['wall'])
    for s in ('left', 'right'): edge = np.where(join, np.maximum(r[s], r['half'] + 3.4), r[s]); r[s] = edge; r['guard' + s] = g.copy()
    if r['name'] == 'Circuit': r['guardright'] = np.where((r['p'][:, 1] > -245) & (r['d'][:, 0] > 0) & (np.abs(r['p'][:, 0] - 55) < 420) & ~join, PARAPET, r['guardright']); r['bank'] *= np.clip((meet + 2) / 20, 0, 1)
    if r['name'] == 'Strip': r['guardleft'] = np.where(join & (r['p'][:, 0] > 0), PARAPET, r['guardleft']); r['left'] = np.where(r['guardleft'] == PARAPET, 9.75, r['left'])

# ---- what stands there. Solid things are boxes: middle, long axis, half length, half depth
solids, things = [], []
def put(kind, x, z, turn=0., half=None, **more): things.append(dict(kind=kind, x=round(float(x), 3), z=round(float(z), 3), turn=round(float(turn), 2), **more)); a = np.radians(turn); (half is not None) and solids.append((x, z, np.cos(a), np.sin(a), *half))
FINISH = START + .295 + QUARTER
for x in np.arange(START + 14, FINISH - 6, 33.): put('Stand', x + 14, -27, 0, (15.5, 6.5), rows=14); put('Stand', x + 14, 27, 180, (15.5, 6.5), rows=14)  # both sides, all the way down
put('Tower', START - 34, -26, 0, (9, 6)); put('Tree', START + 6.1, 0); put('Beams', START, 0); [put('Clock', START + .295 + f * .3048, s * 10.4, 0, feet=f) for f in (60, 330, 660, 1000, 1320) for s in (-1, 1)]
[put('Board', FINISH - 8, s * 15.5, 90, (3.2, .8), lane=0 if s < 0 else 1) for s in (-1, 1)]; put('Arch', FINISH + 3, 0, 90); put('SandTrap', 800, 0, 0, None, long=70, wide=22); put('Net', 836, 0, 90, (11, .5)); put('Water', START - 23, 0)
for x in np.arange(-770, 640, 47.): [put('Mast', x, s * 41.5, 0 if s > 0 else 180, (.45, .45), high=27) for s in (-1, 1)]  # light for the nights
put('PitBuilding', 55, -176.5 + 34, 0, (128, 7), bays=32); put('PitWall', 55, -217, 0, None, long=420); put('Gantry', 40, -232, 90); [put('Stand', x, -262, 0, (15.5, 6.5), rows=18) for x in np.arange(-330, 460, 33.)]
put('Dyno', -960, -70, 0, (11, 8)); put('Garage', -960, -42, 0, (14, 8)); put('Garage', -960, 38, 0, (14, 8)); put('Diner', -952, 78, 0, (10, 6)); put('Gate', -1010, -80, 65); [put('Trailer', -905 + 0 * k, -52 + k * 13, 8, (7, 1.7), nr=k) for k in range(3)]
put('Hoarding', 500, -262, 65, (5.3, .7)); put('Hoarding', -985, -5, -90, (5.3, .7))  # the fastest laps and runs: at the end of the pit straight, and in the paddock
c = roads[1]; n = len(c['p']); peaks = [i for i in range(n) if abs(c['turn'][i]) > .006 and abs(c['turn'][i]) == np.abs(np.take(c['turn'], range(i - 40, i + 41), mode='wrap')).max()]; corner = []
for i in peaks:
    if corner and min((i - corner[-1]) % n, (corner[-1] - i) % n) < 25: continue
    corner.append(i)
def tires(i, s): d = c['d'][i]; o = np.array([-d[1], d[0]]) * s; put('TireWall', *(c['p'][i] + o * ((c['left'][i] if s < 0 else c['right'][i]) - .98)), np.degrees(np.arctan2(d[1], d[0])), None, long=10)  # along the edge, ten metres at a time, so that they follow the bend
for nr, i in enumerate(corner):
    s = -1 if c['turn'][i] > 0 else 1; q = c['p'][i] + np.array([-c['d'][i][1], c['d'][i][0]]) * s * (c['left'][i] if s < 0 else c['right'][i]); a = np.degrees(np.arctan2(c['d'][i][1], c['d'][i][0])); [tires((i + round(m * 10 / GAP)) % n, s) for m in range(-3, 4)]; b = (i - 60) % n; e = 1 if c['turn'][i] > 0 else -1; [put('Marker', *(c['p'][(i - int(m / GAP)) % n] + np.array([-c['d'][(i - int(m / GAP)) % n][1], c['d'][(i - int(m / GAP)) % n][0]]) * -e * 9.5), np.degrees(np.arctan2(*c['d'][(i - int(m / GAP)) % n][::-1])), metres=m) for m in (150, 100, 50) if c['speed'][i] < 48]; put('Marshal', *(q + np.array([-c['d'][i][1], c['d'][i][0]]) * s * 4), a, (1.6, 1.6), nr=nr + 1)

# ---- the land as it is now: cut and filled to what was built
trees = [cKDTree(r['p']) for r in roads]
def ground(x, z):
    w0 = np.zeros(len(x)); num = np.zeros(len(x)); den = np.zeros(len(x)); under = np.zeros(len(x))
    for r, t in zip(roads, trees):
        dist, k = t.query(np.stack([x, z], 1), distance_upper_bound=150); ok = np.isfinite(dist); k = np.minimum(k, len(r['p']) - 1); dx, dz = x - r['p'][k, 0], z - r['p'][k, 1]; lat = dx * -r['d'][k, 1] + dz * r['d'][k, 0]; al = dx * r['d'][k, 0] + dz * r['d'][k, 1]
        edge = np.where(lat < 0, r['left'][k], r['right'][k]); off = np.maximum(0, np.where(ok, np.hypot(np.maximum(0, np.abs(lat) - edge - 1.5), np.maximum(0, np.abs(al) - 3)), 1e9)); slope = np.gradient(r['y'], r['gap'])[k]; h = r['y'][k] + r['bank'][k] * np.clip(lat, -r['half'][k] - 2, r['half'][k] + 2) + slope * np.clip(al, -2, 2); w = np.clip(1 - off / 95, 0, 1); w = w * w * (3 - 2 * w); num += w ** 6 * h; den += w ** 6; w0 = 1 - (1 - w0) * (1 - w)
        under = np.maximum(under, np.where(ok & (np.abs(al) < 3), np.clip((r['half'][k] + 1.0 - np.abs(lat)) / .8, 0, 1), 0) * .03)
    for P in PADS: off = np.maximum(0, yard(P, x, z) - 2); w = np.clip(1 - off / 95, 0, 1); w = w * w * (3 - 2 * w); num += w ** 6 * LEVEL; den += w ** 6; w0 = 1 - (1 - w0) * (1 - w); under = np.maximum(under, np.clip((-yard(P, x, z) - .2) / .8, 0, 1) * .03)
    w_ = wild(x, z); return np.where(den > 0, num / np.where(den > 0, den, 1) * w0 + w_ * (1 - w0), w_) - under
sites = np.concatenate([every[::4]] + [np.array([(P['x'] + a * P['dx'] - b * P['dz'], P['z'] + a * P['dz'] + b * P['dx']) for a in np.arange(-P['along'], P['along'] + 1, 20) for b in np.arange(-P['deep'], P['deep'] + 1, 20)]) for P in PADS]); want = sorted({(int(np.floor((x + a * 80) / TILE)), int(np.floor((z + b * 80) / TILE))) for x, z in sites for a in (-1, 0, 1) for b in (-1, 0, 1)}); g = np.arange(SQ + 1.); u, v = np.meshgrid(g, g); tiles = []
for s in range(0, len(want), 200): part = np.array(want[s:s + 200]); X = (part[:, 0, None, None] * TILE + u[None]).ravel(); Z = (part[:, 1, None, None] * TILE + v[None]).ravel(); tiles.append(ground(X, Z).reshape(len(part), -1))
tiles = np.concatenate(tiles); m = (np.arange(N) + .5) * SIZE / N - SIZE / 2; coarse = np.concatenate([ground(*(w.ravel() for w in np.meshgrid(m, m[j:j + 256]))) for j in range(0, N, 256)]).astype('f')

# ---- the file
os.makedirs(OUT, exist_ok=True); first = 0; heads, points = [], []
for r in roads:
    n = len(r['p']); heads.append((first, n, int(r['loop']), r['gap'], r['lane'], 0, 0, 0)); r['first'] = first; first += n; a = np.zeros(n, dtype=[('f', '<f4', 9), ('b', 'u1', 4)]); a['f'] = np.column_stack([r['p'][:, 0], r['y'], r['p'][:, 1], r['d'], r['bank'], r['half'], r['left'], r['right']]); a['b'] = np.column_stack([np.zeros(n), r['guardleft'], r['guardright'], np.zeros(n)]); points.append(a)
low = float(np.floor(coarse.min())); step = max(.002, (float(coarse.max()) - low + 1) / 65535); base = (tiles.min(1) - .01).astype('<f4'); line = int(np.argmin(np.hypot(c['p'][:, 0] - 40, c['p'][:, 1] + 232)))
with open(OUT + '/racepark.ride', 'wb') as f:
    f.write(struct.pack('<16i', 0x45444952, 2, first, len(roads), N, len(want), SQ, len(solids), len(PADS), 0, 0, 1, roads[1]['first'] + line, 0, 0, 0)); f.write(struct.pack('<8f', SIZE, low, step, TILE, 0, START, 0, -np.pi / 2)); [f.write(struct.pack('<3i5f', *h)) for h in heads]; [f.write(a.tobytes()) for a in points]  # after the pads: a strip is here, the point where the circuit's laps begin; the last three numbers: the strip's start line and which way it runs
    [f.write(struct.pack('<6f', *s)) for s in solids]; [f.write(struct.pack('<9f', P['x'], P['z'], P['dx'], P['dz'], LEVEL, P['along'], P['deep'], 1, 1)) for P in PADS]; f.write(np.round((coarse - low) / step).astype('<u2').tobytes()); head = np.zeros(len(want), dtype=[('k', '<i4', 2), ('l', '<f4')]); head['k'] = want; head['l'] = base; f.write(head.tobytes()); f.write(np.clip(np.round((tiles - base[:, None]) * 100), 0, 65535).astype('<u2').tobytes())
for t, y in zip(things, ground(np.array([t['x'] for t in things]), np.array([t['z'] for t in things]))): t['y'] = round(float(y), 3)
for t in things:  # tire walls lie on the slope of the road
    if t['kind'] == 'TireWall': d = np.array([np.cos(np.radians(t['turn'])), np.sin(np.radians(t['turn']))]) * 5; y = ground(t['x'] + np.array([-d[0], d[0]]), t['z'] + np.array([-d[1], d[1]])); t['y'] = round(float(y.mean()), 3); t['pitch'] = round(float(np.degrees(np.arctan2(y[1] - y[0], 10))), 2)
json.dump(dict(things=things, corners=[[round(float(c['p'][i, 0]), 1), round(float(c['p'][i, 1]), 1), round(float(1 / c['turn'][i]), 1)] for i in corner], start=START, lap=roads[1]['first'] + line, roads=[[r['name'], r['first'], len(r['p'])] for r in roads]), open(OUT + '/racepark.json', 'w'), indent=0)
print('racepark.ride', os.path.getsize(OUT + '/racepark.ride') // 1000000, 'MB; circuit %.0f m, %.0f corners, %.1f m up and down; the strip has %.0f m to stop' % (len(c['p']) * c['gap'], len(corner), np.ptp(c['y']), 800 - FINISH), ';', len(things), 'things,', len(solids), 'solid')

if PICTURE:
    from PIL import Image, ImageDraw
    x0, z0, k = -1250, -1330, .78; w, h = int(2250 * k), int(1560 * k); X, Z = np.meshgrid(x0 + np.arange(w) / k, z0 + np.arange(h) / k); H = np.concatenate([ground(a.ravel(), b.ravel()) for a, b in zip(np.array_split(X, 12), np.array_split(Z, 12))]).reshape(h, w); gy, gx = np.gradient(H, 1 / k); shade = np.clip(.72 - gx * 2.2 - gy * 1.6, .35, 1.2); im = np.stack([shade * c_ for c_ in (108, 122, 84)], -1); I = Image.fromarray(np.clip(im, 0, 255).astype('u1')); D = ImageDraw.Draw(I); T = lambda q: [((a - x0) * k, (b - z0) * k) for a, b in q]
    for r in roads:
        nrm = np.stack([-r['d'][:, 1], r['d'][:, 0]], 1); 
        if r['loop']: D.polygon(T(np.r_[r['p'] - nrm * r['left'][:, None], (r['p'] - nrm * r['left'][:, None])[:1]]), None, (190, 178, 140)); D.polygon(T(np.r_[r['p'] + nrm * r['right'][:, None]]), None, (190, 178, 140))
    for P in PADS: a = np.linspace(0, 2 * np.pi, 80); f = P['along'] - P['deep']; q = [(P['x'] + (np.sign(np.cos(t)) * f + np.cos(t) * P['deep']) * P['dx'] - np.sin(t) * P['deep'] * P['dz'], P['z'] + (np.sign(np.cos(t)) * f + np.cos(t) * P['deep']) * P['dz'] + np.sin(t) * P['deep'] * P['dx']) for t in a]; D.polygon(T(q), (92, 92, 96))
    for r in roads: nrm = np.stack([-r['d'][:, 1], r['d'][:, 0]], 1); a, b = r['p'] - nrm * r['half'][:, None], r['p'] + nrm * r['half'][:, None]; s = np.r_[a, a[:1], b[:1], b[::-1]] if r['loop'] else np.r_[a, b[::-1]]; [D.polygon(T([a[i], a[(i + 1) % len(a)], b[(i + 1) % len(b)], b[i]]), (58, 58, 62) if r['name'] != 'Strip' else (44, 44, 48)) for i in range(len(a) if r['loop'] else len(a) - 1)]
    for x, z, ux, uz, a, b in solids: D.polygon(T([(x + ux * a * s - uz * b * t, z + uz * a * s + ux * b * t) for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1))]), (206, 204, 198))
    [D.text(T([c['p'][i] + np.array([14, -10])])[0], str(j + 1), (255, 214, 120)) for j, i in enumerate(corner)]; D.line(T([(START, -10), (START, 10)]), (255, 90, 40), 2); D.line(T([(FINISH, -10), (FINISH, 10)]), (120, 235, 130), 2); D.line(T([c['p'][line] + np.array([0, -9]), c['p'][line] + np.array([0, 9])]), (255, 255, 255), 2); I.save(PICTURE)
