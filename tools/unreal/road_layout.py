"""What hangs over and beside a map's road itself: the lights in its tunnels, and along the highway tall lamps, green signs overhead and the tunnels' names.
    python tools/unreal/road_layout.py <map.ride> unreal/Import/City <canyon|highway>
Writes <map>_road.json for unreal_city.py, and for the highway a mesh for every sign with the picture they share. Metres, as in city_layout.py."""
import json, os, struct, sys, numpy as np
FROM, DIR, MAP = sys.argv[1:4]; sys.argv = ['', 'src/scenery/kit.bin', DIR]; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_parts import House, paint
from PIL import Image, ImageDraw, ImageFont
b = open(FROM, 'rb').read(); H = struct.unpack('<16i', b[:64]); F = struct.unpack('<8f', b[64:96]); n, L = H[2:4]; o = 96 + 32 * L; roads = [struct.unpack('<3i5f', b[96 + 32 * k:128 + 32 * k]) for k in range(L)]; P = np.frombuffer(b, dtype=[('f', '<f4', 9), ('b', 'u1', 4)], count=n, offset=o); f, kind = P['f'].astype(float), P['b'][:, 0]; opening = P['b'][:, 3] > 0; HIGH = MAP == 'highway'; things, lamps, meshes = [], [], []; APEX = 8.6 if HIGH else 7.2
def spot(i, lat, up, t=0.):
    """A place beside road point i, lat metres to the right and up metres above the asphalt, t of the way to the next point; and which way the road runs there, in degrees."""
    j = i + 1 if i + 1 < n else i; q = f[i] * (1 - t) + f[j] * t; l = np.hypot(q[3], q[4]); dx, dz = q[3] / l, q[4] / l; return q[0] - dz * lat, q[1] + lat * q[5] + up, q[2] + dx * lat, float(np.degrees(np.arctan2(dz, dx)))
def put(name, i, lat, up, turn=0., t=0.): x, y, z, a = spot(i, lat, up, t); things.append([name, round(x, 3), round(y, 3), round(z, 3), round(a + turn, 2)])
runs = lambda is_: [(r[0], r[-1] + 1) for r in np.split(np.flatnonzero(is_), np.flatnonzero(np.diff(np.flatnonzero(is_)) > 1) + 1) if len(r)]; tunnels = runs(kind == 1); GAP = float(np.median(np.hypot(*np.diff(f[:, [0, 2]], axis=0).T)))
for a, e in tunnels:
    rows = (-10.9, -4.9, 4.9, 10.9) if HIGH else (-3.3, 3.3); every = 2 if HIGH else 3; W = lambda i: float(f[i, 7 if 1 else 6]) + .12
    for i in range(a + 1, e - 1, every):
        for lat in rows: up = 2.6 + (APEX - 2.6) * np.sqrt(max(0., 1 - (lat / (max(f[i, 7], f[i, 8]) + .12)) ** 2)); put('TunnelLamp', i, lat, up - .30)
    for i in range(a + 1, e - 1, 4 if HIGH else 5):
        for lat in ((-7.9, 7.9) if HIGH else (0,)): x, y, z, _ = spot(i, lat, 6.4 if HIGH else 5.6); lamps.append([round(x, 2), round(y, 2), round(z, 2), 1.])
if HIGH:
    free = kind != 1; near = np.zeros(n, bool); lots = np.array(json.load(open(f'{DIR}/{MAP}_lots.json'))['lots']); lots = lots[lots[:, 4] > .3]
    from scipy.spatial import cKDTree
    town = cKDTree(lots[:, :2]).query(f[:, [0, 2]])[0] < 330; lit = town & free
    o_ = 96 + 32 * L + 40 * n + 24 * H[7]; yards = [struct.unpack('<9f', b[o_ + 36 * k:o_ + 36 * k + 36]) for k in range(H[8])]
    def way_in(i): x, _, z, _ = spot(i, 16.15, 0); return any(np.hypot(max(0., abs((x - q[0]) * q[2] + (z - q[1]) * q[3]) - (q[5] - q[6])), (z - q[1]) * q[2] - (x - q[0]) * q[3]) - q[6] < 6. for q in yards if q[8])  # no lamp in the way into the rest area or the casino
    for i in range(4, n - 4, 10):  # lamps every forty metres where there is a city beside the road
        if not lit[i] or not free[max(0, i - 6):i + 7].all(): continue
        if not way_in(i): put('RoadLamp', i, 16.15, 0)
        put('RoadLamp', i, -16.15, 0, 180)
    # ---- signs: each its own mesh, all from one picture
    font = lambda name, z: ImageFont.truetype(next(p for p in (f'C:/Windows/Fonts/{name}', 'C:/Windows/Fonts/msgothic.ttc') if os.path.exists(p)), z); S = 4096; I = Image.new('RGB', (S, S), (10, 107, 67)); g = ImageDraw.Draw(I); cells = {}; row = [0, 0, 0]
    def cell(key, w, h, draw):
        """Room for a sign w by h metres at 128 pixels a metre; draw paints it. Gives its corners in the picture."""
        if key in cells: return cells[key]
        a, c = int(w * 128), int(h * 128)
        if row[0] + a > S: row[0] = 0; row[1] += row[2] + 4; row[2] = 0
        x, y = row[0], row[1]; row[0] += a + 4; row[2] = max(row[2], c); assert y + c <= S, 'the picture of the signs is full'; g.rounded_rectangle((x + 10, y + 10, x + a - 10, y + c - 10), 24, outline=(245, 248, 245), width=7); draw(x, y, a, c); cells[key] = (x / S, y / S, (x + a) / S, (y + c) / S); return cells[key]
    white = (245, 248, 245); mid = lambda t, x, y, name, z: g.text((x, y), t, font=font(name, int(z)), fill=white, anchor='mm')
    def rows(lines):
        def draw(x, y, a, c):
            h = (c - 40) / len(lines)
            for k, (jp, en, km) in enumerate(lines): top = y + 20 + h * k; g.text((x + 46, top + h * .40), jp, font=font('YuGothB.ttc', int(h * .50)), fill=white, anchor='lm'); g.text((x + 48, top + h * .80), en, font=font('framd.ttf', int(h * .25)), fill=white, anchor='lm'); g.text((x + a - 44, top + h * .48), km, font=font('framd.ttf', int(h * .48)), fill=white, anchor='rm')
        return draw
    def names(jp, en, more, mark=''):
        def draw(x, y, a, c): mid(jp, x + a / 2, y + c * .28, 'YuGothB.ttc', min(c * .28, a * .86 / max(1, len(jp)))); mid(en, x + a / 2, y + c * .54, 'framd.ttf', min(c * .16, a * 1.7 / max(1, len(en)))); mid(more, x + a / 2, y + c * .77, 'framd.ttf', c * .22)
        return draw
    def board(s, uv, y, z, w, h, x=-.30):
        """A sign that looks at -X: y its middle to the right of who reads it, z its middle's height."""
        a0, b0, a1, b1 = uv; s.quads('RoadSign', [(x, y - w / 2, z - h / 2), (x, y + w / 2, z - h / 2), (x, y + w / 2, z + h / 2), (x, y - w / 2, z + h / 2)], (-1, 0, 0), [(a0, b1), (a1, b1), (a1, b0), (a0, b0)]); s.box('G_alu', (x + .005, y - w / 2, z - h / 2), (x + .05, y + w / 2, z + h / 2)); [s.box('G_steel', (x + .05, y - w / 2 + .2, z + e * h * .3 - .04), (x + .13, y + w / 2 - .2, z + e * h * .3 + .04)) for e in (-1, 1)]
    def gantry(s, y0, y1):
        for y in (y0, y1): s.drum('Concrete', (0, y, -.9), .34, .95, 16); s.drum('G_steel', (0, y, .05), .20, 8.45, 20, r1=.16)
        for x in (-.22, .42):
            for z in (6.1, 7.7): s.bar('G_steel', (x, y0, z), (x, y1, z), .13)
        m = int(round((y1 - y0) / 1.55)); at = np.linspace(y0, y1, m + 1)
        for k in range(m):
            for x in (-.22, .42): s.bar('G_steel', (x, at[k], 6.1 if k % 2 else 7.7), (x, at[k + 1], 7.7 if k % 2 else 6.1), .07)
            for z in (6.1, 7.7): s.bar('G_steel', (-.22, at[k], z), (.42, at[k + 1], z), .055)
        s.box('G_alu', (.0, y0 + .4, 6.17), (.36, y1 - .4, 6.2))
    def post_sign(s, uv, w, h): board(s, uv, 0, 3.6, w, h, -.12); [(s.drum('G_steel', (0, y, -1.2), .07, 1.2 + 3.6 + h / 2 - .1, 12), s.drum('Concrete', (0, y, -1.2), .22, 1.23, 14)) for y in (-w * .33, w * .33)]
    def save(s, name): x, tris, wrong = s.save('Road_' + name); assert wrong < .001, (name, wrong); meshes.append(x)
    MILE = 1609 / GAP; miles = lambda i, to, way: max(1, int(round(((to - i) * way) % n / MILE))); k = 0
    for c in range(n // 48):
        i = c * 48 + 24
        if c % 13 != 4 or kind[i] == 1 or (kind[i - 4] == 0) != (kind[min(n - 1, i + 4)] == 0): continue
        for way in (1, -1):
            s = House(700 + k); lines = sorted([('新東都', 'Shin-Toto', miles(i, 60, way)), ('白峰峠', 'Shiramine Pass', miles(i, n // 2, way))], key=lambda q: q[2]); uv = cell(('far', i, way), 6.4, 3., rows([(a, e, f'{m} mi') for a, e, m in lines])); far = .2 < i / n < .8; uv2 = cell(('loop', far), 3.6, 1.7, names('山岳環状線' if far else '湾岸環状線', 'Mountain Loop' if far else 'Bayside Loop', 'C2'))
            gantry(s, 0, 16.35); board(s, uv, 6.2, 6.9, 6.4, 3.); board(s, uv2, 12.4, 6.9, 3.6, 1.7); save(s, f'Gantry{k}'); put(f'Road_Gantry{k}', i, 0, 0, 0 if way > 0 else 180); k += 1
    TUNNELS = [('白峰', 'Shiramine'), ('霧ヶ岳', 'Kirigatake'), ('鷹取', 'Takatori'), ('天狗', 'Tengu'), ('雪見', 'Yukimi'), ('龍神', 'Ryujin'), ('黒沢', 'Kurosawa'), ('月影', 'Tsukikage'), ('杉谷', 'Sugitani'), ('朝日', 'Asahi'), ('熊野', 'Kumano'), ('滝沢', 'Takizawa'), ('風越', 'Kazakoshi'), ('紅葉', 'Momiji')]
    for t, (a, e) in enumerate(tunnels):
        jp, en = TUNNELS[t % 14]; s = House(800 + t); post_sign(s, cell(('tunnel', t), 3.6, 2.3, names(jp + 'トンネル', en + ' Tunnel', f'{(e - a) * GAP / 1609:.1f} mi')), 3.6, 2.3); save(s, f'Tunnel{t}')
        for i, way in ((a - 14, 1), (e + 14, -1)):
            if 0 <= i < n and kind[i] == 0: put(f'Road_Tunnel{t}', i, way * 18.4, 0, 0 if way > 0 else 180)
    for w_, (text, back) in enumerate((('0.3 mi', 121), ('50 yd', 21))):
        s = House(850 + w_); post_sign(s, cell(('turn', w_), 3.6, 2.3, names('転回所', 'U-turn', text)), 3.6, 2.3); save(s, f'Turn{w_}')
        for a, e in runs(opening):
            for way in (1, -1):
                i = ((a + e) // 2 - way * back) % n
                if kind[i] == 0: put(f'Road_Turn{w_}', i, way * 18.4, 0, 0 if way > 0 else 180)
    paint(I.convert('RGBA'), f'{DIR}/T_RoadSigns_C.png')
json.dump(dict(models=meshes, things=things, lamps=lamps), open(f'{DIR}/{MAP}_road.json', 'w')); import collections; print(MAP, len(tunnels), 'tunnels', dict(collections.Counter(t[0].rstrip('0123456789') for t in things)), len(lamps), 'lights')
