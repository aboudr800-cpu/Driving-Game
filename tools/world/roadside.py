"""What stands beside and over the big map's roads: green signs before every exit of the highway, blue ones before its rest areas, speed limits, bends, stop signs, names of neighborhoods, tall lamps where the city is near, lights in the tunnels.
    python tools/world/roadside.py <world.ride> <lines.pkl> unreal/Import/City
After city_layout.py. Writes world_road.json for unreal_city.py, a mesh for every sign and the picture they share (T_WorldSigns_C.png). The lettering is Overpass, made after the letters of real American road signs (tools/world/fonts)."""
import collections, json, os, pickle, struct, sys, numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.spatial import cKDTree
FROM, LINES, DIR = sys.argv[1:4]; HERE = os.path.dirname(os.path.abspath(__file__)); sys.argv = ['', '', DIR]; sys.path.insert(0, os.path.join(HERE, '..', 'unreal')); from city_parts import House, paint; from level import HOMES
b = open(FROM, 'rb').read(); H = struct.unpack('<16i', b[:64]); n, L = H[2:4]; o = 96 + 32 * L; roads = [struct.unpack('<3i5f', b[96 + 32 * k:128 + 32 * k]) for k in range(L)]; P = np.frombuffer(b, dtype=[('f', '<f4', 9), ('b', 'u1', 4)], count=n, offset=o); f, kind = P['f'].astype(float), P['b'][:, 0]; o += 40 * n + 24 * H[7]; yards = [struct.unpack('<9f', b[o + 36 * k:o + 36 * k + 36]) for k in range(H[8])]
lines, cross = pickle.load(open(LINES, 'rb')); names = [l['name'] for l in lines]; n0 = roads[0][1]; GAP = roads[0][3]; MID = np.array([18048., 10496.]); MILE = 1609.34; things, lamps, meshes = [], [], []; own = np.repeat(np.arange(L), [r[1] for r in roads]); xz = f[:, [0, 2]]; TREE = cKDTree(xz)
def spot(i, lat, up): q = f[i]; l = np.hypot(q[3], q[4]); dx, dz = q[3] / l, q[4] / l; return q[0] - dz * lat, q[1] + lat * q[5] + up, q[2] + dx * lat, float(np.degrees(np.arctan2(dz, dx)))
def put(name, i, lat, up=0., turn=0.): x, y, z, a = spot(i, lat, up); things.append([name, round(x, 3), round(y, 3), round(z, 3), round(a + turn, 2)])
runs = lambda is_: [(r[0], r[-1] + 1) for r in np.split(np.flatnonzero(is_), np.flatnonzero(np.diff(np.flatnonzero(is_)) > 1) + 1) if len(r)]
def free(x, z, room, but=-1):
    """Is there no paving within so many metres (that of road `but` aside), nor a paved yard?"""
    j = np.array(TREE.query_ball_point([x, z], room + 20.), int)
    if len(j):  # the paved corner where two roads meet: the same curve as RideMap::CornerAt
        d = np.hypot(xz[j, 0] - x, xz[j, 1] - z) - f[j, 6]; near = np.sort([d[own[j] == k].min() for k in np.unique(own[j])])
        if len(near) > 1 and near[1] - near[0] < 12 and near[0] - (12 - near[1] + near[0]) ** 2 / 48 < room - .2: return False
    j = j[own[j] != but] if len(j) else j
    if len(j) and (np.hypot(xz[j, 0] - x, xz[j, 1] - z) - f[j, 6] < room).any(): return False
    return all(np.hypot(max(0., abs((x - q[0]) * q[2] + (z - q[1]) * q[3]) - (q[5] - q[6])), (z - q[1]) * q[2] - (x - q[0]) * q[3]) - q[6] > room for q in yards)

# ---- lights: in the tunnels, and tall lamps along the highway where houses stand or a road leaves it
for a, e in runs(kind == 1):
    for i in range(a + 1, e - 1, 3): [put('TunnelLamp', i, lat, 2.6 + 4.6 * np.sqrt(max(0., 1 - (lat / (max(f[i, 7], f[i, 8]) + .12)) ** 2)) - .30) for lat in (-3.3, 3.3)]
    for i in range(a + 1, e - 1, 5): x, y, z, _ = spot(i, 0, 5.6); lamps.append([round(x, 2), round(y, 2), round(z, 2), 1.])
lots = np.array(json.load(open(f'{DIR}/world_lots.json'))['lots']); near = cKDTree(lots[lots[:, 4] > .45][:, :2]).query(xz[:n0])[0] < 330
for _, _, _, i, _, _ in cross.values(): near[np.arange(i - 100, i + 101) % n0] = True
for i in range(4, n0 - 4, 10):
    for s in (-1, 1):
        lat = s * (max(f[i, 7 if s < 0 else 8], 15.6) + .55); x, _, z, _ = spot(i, lat, 0)
        if near[i] and free(x, z, 1.1, 0): put('RoadLamp', i, lat, 0, 0 if s > 0 else 180)

# ---- the picture of all signs, and signs as meshes
S, TALL = 4096, 8192; I = Image.new('RGB', (S, TALL), (0, 90, 54)); g = ImageDraw.Draw(I); row = [0, 0, 0]; font = lambda z: ImageFont.truetype(os.path.join(HERE, 'fonts', 'Overpass-Bold.ttf'), max(8, int(z))); GREEN, BLUE, WHITE, BLACK, YELLOW, RED = (0, 92, 56), (0, 62, 128), (238, 242, 238), (18, 18, 18), (244, 176, 8), (168, 16, 24)
def cell(w, h, back, draw, edge=WHITE, px=128, corner=.10):
    a, c = int(w * px), int(h * px)
    if row[0] + a > S: row[0] = 0; row[1] += row[2] + 4; row[2] = 0
    x, y = row[0], row[1]; row[0] += a + 4; row[2] = max(row[2], c); assert y + c <= TALL, 'the picture of the signs is full'; g.rectangle((x, y, x + a, y + c), fill=back); m = int(.022 * px * min(w, h)) + 2; edge and g.rounded_rectangle((x + m, y + m, x + a - m, y + c - m), int(corner * px), outline=edge, width=max(3, int(.018 * px * min(w, h)))); draw(x, y, a, c); return x / S, y / TALL, (x + a) / S, (y + c) / TALL
def text(t, x, y, z, fill=WHITE, anchor='mm', most=None):
    while most and g.textlength(t, font=font(z)) > most: z -= 2
    g.text((x, y), t, font=font(z), fill=fill, anchor=anchor)
def arrow(x, y, z, way, fill=WHITE):
    """An arrow of size z pointing `way` degrees clockwise from up."""
    t = np.radians(way); R = np.array([[np.cos(t), -np.sin(t)], [np.sin(t), np.cos(t)]]); q = np.array([(-.10, .5), (.10, .5), (.10, -.05), (.32, .12), (.32, -.14), (0, -.5), (-.32, -.14), (-.32, .12), (-.10, -.05)]) * z; g.polygon([tuple(p) for p in (q @ R.T + (x, y))], fill=fill)
def board(s, uv, y, z, w, h, x=-.30, back='G_alu'): a0, b0, a1, b1 = uv; s.quads('WorldSign', [(x, y - w / 2, z - h / 2), (x, y + w / 2, z - h / 2), (x, y + w / 2, z + h / 2), (x, y - w / 2, z + h / 2)], (-1, 0, 0), [(a0, b1), (a1, b1), (a1, b0), (a0, b0)]); s.box(back, (x + .005, y - w / 2, z - h / 2), (x + .04, y + w / 2, z + h / 2)); w > 1.5 and [s.box('G_steel', (x + .04, y - w / 2 + .2, z + e * h * .3 - .04), (x + .12, y + w / 2 - .2, z + e * h * .3 + .04)) for e in (-1, 1)]
def shape(s, uv, y, z, w, h, sides, turn=0., x=-.06):
    """A board with so many corners: a stop sign, a diamond."""
    a0, b0, a1, b1 = uv; t = np.radians(np.arange(sides) * 360 / sides + turn); k = 1 / np.max(np.abs(np.cos(t))); q = np.c_[np.sin(t), np.cos(t)] * k / 2; V = lambda p, x_: (x_, y + p[0] * w, z + p[1] * h); U = lambda p: ((a0 + a1) / 2 + p[0] * (a1 - a0), (b0 + b1) / 2 - p[1] * (b1 - b0)); half = sides // 2 - 1; tri = [(0, i, i + 1, i + 2 if i + 2 < sides else i + 1) for i in range(1, sides - 1, 2)]
    s.quads('WorldSign', [[V(q[i], x) for i in c] for c in tri], (-1, 0, 0), [[U(q[i]) for i in c] for c in tri]); s.quads('G_alu', [[V(q[i], x + .004) for i in c] for c in tri], (1, 0, 0), [[U(q[i]) for i in c] for c in tri])
def gantry(s, y1):
    for y in (0, y1): s.drum('Concrete', (0, y, -.9), .34, .95, 16); s.drum('G_steel', (0, y, .05), .20, 8.45, 20, r1=.16)
    [s.bar('G_steel', (x, 0, z), (x, y1, z), .13) for x in (-.22, .42) for z in (6.1, 7.7)]; m = int(round(y1 / 1.55)); at = np.linspace(0, y1, m + 1)
    for k in range(m): [s.bar('G_steel', (x, at[k], 6.1 if k % 2 else 7.7), (x, at[k + 1], 7.7 if k % 2 else 6.1), .07) for x in (-.22, .42)]; [s.bar('G_steel', (-.22, at[k], z), (.42, at[k + 1], z), .055) for z in (6.1, 7.7)]
    s.box('G_alu', (.0, .4, 6.17), (.36, y1 - .4, 6.2))
def posts(s, uv, w, h, up=3.6): board(s, uv, 0, up, w, h, -.12); [(s.drum('G_steel', (0, y, -1.2), .07, 1.2 + up + h / 2 - .1, 12), s.drum('Concrete', (0, y, -1.2), .22, 1.23, 14)) for y in (-w * .33, w * .33)]
def small(s, top): s.bar('G_steel', (0, 0, -.8), (0, 0, top), .06)  # one post, for the signs of a town
seed = [2000]
def mesh(name, make): seed[0] += 1; s = House(seed[0]); make(s); x, tris, wrong = s.save('Road_' + name); assert wrong < .001, (name, wrong); meshes.append(x); return 'Road_' + name

# ---- the highway's exits, numbered by the mile. A driver on the right goes along the line, one on the left against it
TO = {'West Bay': ('Coast Road West', 'Harbor'), 'Snow Pass': ('Summit Road', 'Snow Pass Overlook'), 'Highlands': ('Summit Road', 'Lake Road'), 'Lake North': ('Lake Road', 'Lake Heights'), 'Lake East': ('Lake Road', 'Lakeview'), 'East Bay': ('Coast Road East', 'Downtown East'), 'East Beach': ('Coast Road East', 'Pebble Cove'), 'Canyon': ('Canyon Link', 'Canyon Heights'), 'Forest': ('Forest Link', 'Cedar Ridge'), 'Oak Hills': ('Oak Hills Drive', 'Shoreline'), 'Eastridge': ('Eastridge Drive', 'Mountains'), 'Pine Ridge': ('Eastridge Drive', 'Lake Road'), 'Race Park': ('Speedway Drive', 'Drag Strip'), 'Downtown': ('Harbor Avenue', 'Downtown West')}
exits = []
for name, at, d, i, *_ in cross.values():
    ends = {}
    for way in (1, -1): l = lines[names.index(f"{name} off {'+' if way > 0 else '-'}")]; q = l['p']; ends[way] = min(int(np.hypot(*(lines[0]['p'] - q[k]).T).argmin()) for k in (0, -1)) if way > 0 and abs(i) > 200 else [int(np.hypot(*(lines[0]['p'] - q[k]).T).argmin()) for k in (0, -1)][0]
    exits.append((name, i, max(1, round(i * GAP / MILE)), ends))
done = {}
def exit_sign(name, nr, foot, way=None):
    def draw(x, y, a, c):
        text(f'EXIT {nr}', x + a - 30, y + 50, 62, anchor='rm'); g.line((x + 26, y + 92, x + a - 26, y + 92), fill=WHITE, width=4); text(name, x + 34, y + 152, 92, anchor='lm', most=a - 68); text(TO[name][0], x + 34, y + 238, 64, anchor='lm', most=a - (68 if way is None else 190)); text(TO[name][1], x + 34, y + 318, 50, anchor='lm', most=a - (330 if way is None else 190))
        if way is None: text(foot, x + a - 30, y + 318, 62, anchor='rm')
        else: arrow(x + a - 90, y + c - 100, 130, way)
    key = (name, foot, way); done[key] = done.get(key) or cell(5.4, 3.1, GREEN, draw); return done[key]  # both ways read the same
def gantry_at(name, i, way, uv, w, h): i %= n0; y1 = float(max(f[i, 8 if way > 0 else 7], 15.6)) + .75; k = mesh(name, lambda s: (gantry(s, y1), board(s, uv, y1 - w / 2 - .7, 6.9, w, h))); put(k, i, 0, 0, 0 if way > 0 else 180)
steps = lambda metres: int(round(metres / GAP)); order = sorted(exits, key=lambda e: e[1]); miles = lambda i, to, way: ((to - i) * way % n0) * GAP / MILE
fine = lambda i: kind[i % n0] == 0 and (kind[np.arange(i - 5, i + 6) % n0] == kind[i % n0]).all(); told = 0
for k, (name, mid, nr, ends) in enumerate(order):
    for way in (1, -1):
        i = ends[way]; before = order[(k - way) % len(order)]; room = miles(before[1], mid, way); far = 1. if room > 2.2 else .5; j = i - way * steps(far * MILE); tag = f"{''.join(name.split())}{'E' if way > 0 else 'W'}"
        while not fine(j) and abs(j - i) > 60: j += way * 4
        real = abs(j - i) * GAP / MILE; foot = '1 MILE' if real > .85 else '3/4 MILE' if real > .62 else '1/2 MILE' if real > .37 else '1/4 MILE'; gantry_at('Far' + tag, j, way, exit_sign(name, nr, foot), 5.4, 3.1); gantry_at('Exit' + tag, i - way * 14, way, exit_sign(name, nr, '', 45), 5.4, 3.1); told += 2
        nxt = [order[(k + way * q) % len(order)] for q in (1, 2, 3)]; j = 2 * mid - i + way * 70  # how far it is to what comes, once all have joined
        while not fine(j): j += way * 5
        def far_list(x, y, a, c):
            for r, e in enumerate(nxt): yy = y + c * (.2 + .3 * r); text(e[0], x + 34, yy, 70, anchor='lm', most=a - 170); text(str(max(1, round(miles(j, e[3][way], way)))), x + a - 34, yy, 70, anchor='rm')
        q = spot(j % n0, way * 19.4, 0)
        if free(q[0], q[2], 1.6, 0): put(mesh('Miles' + tag, lambda s: posts(s, cell(4.4, 2.3, GREEN, far_list), 4.4, 2.3)), j % n0, way * 19.4, 0, 0 if way > 0 else 180)

# ---- rest areas and the casino, blue
def blue(w, h, rows, way=None):
    def draw(x, y, a, c): [text(t, x + a / 2, y + 14 + (c - 28) * (r + .5) / (len(rows) + (way is not None) * .9), 72 if r == 0 else 54, most=a - 60) for r, t in enumerate(rows)]; way is not None and arrow(x + a / 2, y + c * .80, 110, way)
    key = (*rows, way); done[key] = done.get(key) or cell(w, h, BLUE, draw); return done[key]
for q in yards:
    big, bet = q[5] == q[6] == 80, (q[5], q[6]) == (58, 46); d, i = TREE.query([q[0], q[1]]); i = int(np.hypot(*(xz[:n0] - q[:2]).T).argmin())
    if not (big or bet) or np.hypot(*(xz[i] - q[:2])) > 130: continue
    way = 1 if (q[1] - xz[i, 1]) * f[i, 3] - (q[0] - xz[i, 0]) * f[i, 4] > 0 else -1; what = 'REST AREA' if big else 'CASINO'; nr = sum(m['file'].startswith('SM_Road_Blue') for m in meshes)
    for back, rows, arr in (((MILE, (what, '1 MILE') if bet else (what, 'Food  Parking', '1 MILE'), None), (190., (what,), 45)) if big else ((MILE * .5, (what, '1/2 MILE'), None),)):
        j = i - way * steps(back); t = 0
        while t < 60 and not (fine(j) and free(*[spot(j % n0, way * 19.4, 0)[k] for k in (0, 2)], 1.6, 0)): j += way * 4; t += 1
        if t < 60: put(mesh(f'Blue{nr}', lambda s: posts(s, blue(3.4, 2.1, rows, arr), 3.4, 2.1)), j % n0, way * 19.4, 0, 0 if way > 0 else 180); nr += 1

# ---- speed limits, bends, names of places, along every road but the race park's
def limit(v): return cell(.75, .95, (236, 236, 232), lambda x, y, a, c: (text('SPEED', x + a / 2, y + c * .17, 25, BLACK), text('LIMIT', x + a / 2, y + c * .34, 25, BLACK), text(str(v), x + a / 2, y + c * .69, 74, BLACK)), BLACK, 160, .05)
LIMIT = {v: mesh(f'Limit{v}', lambda s: (small(s, 2.55), board(s, limit(v), 0, 2.15, .75, .95, -.05))) for v in (30, 45, 70)}
def bend(way):
    def draw(x, y, a, c):
        t = np.linspace(0, np.pi / 2, 24); u = np.r_[[[-.12, .27]], np.c_[-.12 + .15 * (1 - np.cos(t)), .05 - .15 * np.sin(t)], [[.08, -.10]]]; d = np.gradient(u, axis=0); d /= np.linalg.norm(d, axis=1)[:, None]; m = np.c_[-d[:, 1], d[:, 0]] * .045
        for q in (np.r_[u + m, (u - m)[::-1]], np.array([(.07, -.215), (.07, .015), (.23, -.10)])): g.polygon([(x + a / 2 + way * k[0] * a, y + c / 2 + k[1] * c) for k in q], fill=BLACK)
    return cell(1.1, 1.1, YELLOW, draw, None, 160)
BEND = {w: mesh(f"Bend{'R' if w > 0 else 'L'}", lambda s: (small(s, 2.5), shape(s, bend(w), 0, 2.15, 1.05, 1.05, 4))) for w in (-1, 1)}
STOP = mesh('Stop', lambda s: (small(s, 2.5), shape(s, cell(.9, .9, RED, lambda x, y, a, c: (g.polygon([(x + a / 2 + a * .495 / np.cos(np.pi / 8) * np.cos(t), y + c / 2 + a * .495 / np.cos(np.pi / 8) * np.sin(t)) for t in np.pi / 8 + np.arange(8) * np.pi / 4], outline=WHITE, width=6), text('STOP', x + a / 2, y + c * .52, 52)), None, 180), 0, 2.2, .85, .85, 8, 22.5)))
NAMES = {k: mesh('Name' + ''.join(k.split()), lambda s: posts(s, cell(2.8, .95, GREEN, lambda x, y, a, c: text(k, x + a / 2, y + c / 2 + 3, 50, most=a - 50)), 2.8, .95, 2.4)) for k in HOMES}
def beside(k, i, way, model, more=1.4):
    r = roads[k]; i = int(np.clip(i, r[0], r[0] + r[1] - 1)); lat = way * (f[i, 6] + more); x, y, z, a = spot(i, lat, 0)
    if kind[i] or P['b'][i, 1 if way < 0 else 2] == 5 or not free(x, z, .7, k) or any(np.hypot(x - t[1], z - t[3]) < 14 for t in placed): return False
    things.append([model, round(x, 3), round(y - .06, 3), round(z, 3), round(a + (0 if way > 0 else 180), 2)]); placed.append(things[-1]); return True
placed = []; homes = lots[lots[:, 6] > 0]; H_ = cKDTree(homes[:, :2]); T_ = cKDTree(lots[lots[:, 4] > .45][:, :2])
for k, r in enumerate(roads):
    if lines[k]['old'] == 'racepark' or lines[k]['oneway']: continue
    a, m, gap = r[0], r[1], r[3]; d = np.unwrap(np.arctan2(f[a:a + m, 4], f[a:a + m, 3])); w = max(1, int(18 / gap)); turn = np.zeros(m); turn[w:-w] = (d[2 * w:] - d[:-2 * w]) / (2 * w * gap)
    if k:
        for name, (x, z, rad) in HOMES.items():  # its name where a road comes into a neighborhood
            for u, v in runs(np.hypot(*(xz[a:a + m] - (np.array([x, z]) * 1000 - MID)).T) < rad * 1000):
                for i, way in ((u, 1), (v - 1, -1)): any(beside(k, a + i + way * t, way, NAMES[name], 2.6) for t in range(0, 40, 5) if 8 < i + way * t < m - 8)
        for u, v in runs(np.abs(turn) > 1 / 62.):  # a bend too tight to take as it comes
            if (v - u) * gap < 16: continue
            s = np.sign(turn[(u + v) // 2])
            for i, way in ((u, 1), (v, -1)): i -= way * int(75 / gap); 5 < i < m - 5 and beside(k, a + i, way, BEND[int(s * way)])
    for i in range(int(260 / gap), m - 40, int((2600 if k == 0 else 1500) / gap)):
        for way in (1, -1): v = 70 if k == 0 else 30 if T_.query(xz[a + i])[0] < 60 else 45; any(beside(k, a + i + t, way, LIMIT[v], 3.4 if k == 0 else 1.4) for t in range(0, 40, 6) if i + t < m - 5)
# ---- stop signs: where a street, a ramp or a road ends on another
ways = json.load(open(f'{DIR}/world_lots.json'))['ways']; town = np.frombuffer(b, 'u1', H[9] * H[10], len(b) - H[9] * H[10]).reshape(H[10], H[9]); tx, tz, tc = struct.unpack('<3f', b[len(b) - H[9] * H[10] - 12:len(b) - H[9] * H[10]]); isn = lambda x, z: town[int(np.clip((z - tz) // tc, 0, H[10] - 1)), int(np.clip((x - tx) // tc, 0, H[9] - 1))] > 0; stops = 0
for i, ax, c in ways:
    for s in (-1, 1):  # the street comes from the side s of the road
        out = f[i, 6] / max(.72, abs(f[i, 3 + ax])) + 3.4; x, z = (c, f[i, 2] + s * out) if ax == 0 else (f[i, 0] + s * out, c); u = np.array([0., -s]) if ax == 0 else np.array([-s, 0.]); rt = np.array([-u[1], u[0]]); p = np.array([x, z]) + rt * 6.8
        if isn(*(np.array([x, z]) - u * 20)) and free(*p, 1., -1): things.append([STOP, round(float(p[0]), 3), round(float(f[i, 1]) + .12, 3), round(float(p[1]), 3), round(float(np.degrees(np.arctan2(u[1], u[0]))), 2)]); stops += 1
for k, l in enumerate(lines):
    if l['old'] or l['loop'] or l['divided']: continue
    for e, way in ((0, -1), (roads[k][1] - 1, 1)):
        if l['oneway'] and (' off ' not in l['name'] or way < 0): continue
        for back, off in ((b_, o_) for b_ in range(3, 14) for o_ in (1.2, 1.8, 2.4, 3., 3.6, 4.2, 4.8)):  # beside the stop line, clear of the curve
            i = roads[k][0] + e - way * back; x, y, z, a = spot(i, way * (f[i, 6] + off), 0)
            if free(x, z, .9, k): things.append([STOP, round(x, 3), round(y, 3), round(z, 3), round(a + (0 if way > 0 else 180), 2)]); stops += 1; break
paint(I.convert('RGBA'), f'{DIR}/T_WorldSigns_C.png'); json.dump(dict(models=meshes, things=things, lamps=lamps), open(f'{DIR}/world_road.json', 'w')); print(dict(collections.Counter(''.join(c for c in t[0].split('_')[-1] if c.isalpha())[:5] for t in things)), stops, 'stop signs;', len(meshes), 'kinds,', len(lamps), 'lights, the picture is full to', round((row[1] + row[2]) / TALL * 100), '%')
