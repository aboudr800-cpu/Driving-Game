"""The big map's stops: rest areas along the highway, gas stations and places with a view on the roads that are new. The canyon's and the forest's own stops come with their land (canyon_stops.py, forest_stops.py before lines.py); here they join the list.
    python tools/world/stops.py <world.ride of ride.py> <world.ride to write> <world_stops.json to write> <lines.pkl> <canyon_stops.json> <forest_stops.json>
Where exactly a stop stands along its road is looked for: level ground, a straight and level piece of road, and for a view, land that falls away. The rest area beside which the casino comes (casino_lot.py) is the first of all paved places."""
import json, os, pickle, sys, numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'unreal'))
from canyon_stops import *; from scipy.spatial import cKDTree
LINES, _ = pickle.load(open(sys.argv[4], 'rb')); MID = np.array([18048., 10496.]); first = np.cumsum([0] + [len(l['p']) for l in LINES]); by = {l['name']: k for k, l in enumerate(LINES)}; own_ = np.repeat(np.arange(len(LINES)), np.diff(first)); X_ = f[:, [0, 2]].astype(float); cell = SIZE / N
rough_ = lambda x, z: C[np.clip(((z + SIZE / 2) / cell).astype(int), 0, N - 1), np.clip(((x + SIZE / 2) / cell).astype(int), 0, N - 1)]
def find(road, km, along, deep, view=0., back=0., within=1600., sides=(-1, 1)):
    """The best road point and side near a place. view: how much it counts that the land falls away behind. back: level ground wanted behind the paving."""
    k = by[road]; l = LINES[k]; gap = l['gap']; q = np.array(km) * 1000 - MID; d = np.hypot(*(l['p'] - q).T); c = int(d.argmin()); r = int(within / gap); w = int((along + 14) / gap); others = cKDTree(X_[own_ != k][::4]); best = None
    for i in range(max(c - r, w + 30), min(c + r, len(d) - w - 30), 6):
        if (l['kind'][i - w:i + w + 1] != 0).any() or others.query(l['p'][i])[0] < 110: continue
        t = l['d'][i]; n_ = np.array([-t[1], t[0]]); y = l['y'][i]; off = np.abs((l['p'][i - w:i + w + 1] - l['p'][i]) @ n_).max(); tilt = np.abs(l['y'][i - w:i + w + 1] - y).max(); u, v = np.meshgrid(np.linspace(-along, along, 7), np.linspace(12, 10 + 2 * deep + back, 5)); a, b_ = np.meshgrid(np.linspace(-60, 60, 5), np.linspace(45 + 2 * deep, 260, 8))
        for s in sides:
            g = lambda p, q_: rough_(l['p'][i, 0] + t[0] * p + n_[0] * s * q_, l['p'][i, 1] + t[1] * p + n_[1] * s * q_) - y; near, far = g(u, v), g(a, b_); cost = np.abs(near).max() + .6 * np.abs(near).mean() + 2.5 * tilt + 1.2 * off + d[i] / 400 - view * (np.clip(-far, -10, 45).mean() + 12 * (far < -8).mean())
            if best is None or cost < best[0]: best = (cost, first[k] + i, s, off, tilt, near.min(), near.max(), far.mean())
    print('%-14s %-15s point %d side %d: road bends %.1f m and climbs %.1f m along it, ground %.1f to %.1f m, behind it %.0f m' % (str(km), road, *best[1:])); return best[1], best[2]
def rest(name, side):
    """Level ground, 160 m across, open to the highway where it runs level (LEVEL in lines.py). What stands on it: city_layout.py."""
    from level import LEVEL; x, z, *_ = LEVEL[name]; q = np.array([x, z]) * 1000 - MID; i = int(np.hypot(*(LINES[0]['p'] - q).T).argmin()); s = Stop(name + ' Rest Area', i, side, 80, 80, .45, .5, reach=200., mid=86.6); return s
def view(name, road, km, along=22, deep=7.5, scopes=(9.2,), seats=(11.8,), lamp=True):
    i, side = find(road, km, along, deep, view=.55); s = Stop(name, i, side, along, deep, .7, 1.1); overlook(s, scopes, seats); r = s.mid + s.deep; [s.put('StopLog', u, r - 3.0 + s.rng.normal() * .04, s.rng.normal() * 1.5, up=0) for u in (-4.5, -1.5, 1.5, 4.5)]; [s.put('Bay', u, r - 5.6, up=0) for u in (-6, -3, 0, 3, 6)]
    if lamp: [(s.put('LampPost', e * 7.4, r - .9, 180, up=0), s.light(e * 7.4, r - 1.4, 2.2, .9, 10)) for e in (-1, 1)]
    s.put('Bin', -14.2, r - 1.3, up=0); s.put('Cairn', along + 4.5, s.mid - 1.4, room=2.5); s.put('Table', -along + 2.5, r - 3.2, 80, up=0); s.rocks(20, (-along - 8, along + 8), (r + 3, r + 22), (.6, 1.7), .3); s.photo((0, r - 5.6), 78, (-6.5, r - 14.0, 1.2), (3.0, r + 5, 1.5)); return s
def pumps(called, road, km, name, kind, covers, mirror=1): i, side = find(road, km, 28, 14.5, back=18.); return gas(name, i, side, kind, covers, mirror, called)
def moved(path, at, up, start):
    """The list of a map there was, in the measure of the big one."""
    q = json.load(open(path)); x, z = np.array(at) - MID
    for t in q['things']: t[1] += x; t[2] += up; t[3] += z
    for k in ('clear', 'views', 'air'):
        for t in q[k]: t[0] += x; t[1] += z
    for t in q['lamps']: t[0] += x; t[1] += up; t[2] += z
    for t in q['photos'].values(): t['park'][0] += x; t['park'][1] += z; e = t['eye']; e[0] += x; e[1] += z; e[2] += up; e[3] += x; e[4] += z; e[5] += up
    q['points'] = [p + start for p in q['points']]; return q
if __name__ == '__main__':
    rest('Bayside', 1)
    for name in ('Race Park', 'West Hills', 'Lakeside', 'Mountain View'): rest(name, dict([('Race Park', -1), ('West Hills', -1), ('Lakeside', 1), ('Mountain View', -1)])[name])
    pumps('Harbor', 'Coast Road West', (16.94, 13.4), 'Timberline', 'Shakes', (-7., 7.)); pumps('Eastside', 'Coast Road East', (27.5, 14.7), 'Northwoods', 'Metal', (0,), -1); pumps('Oak Hills', 'Oak Hills Drive', (12.3, 12.3), 'Shoulder', 'Tin', (0,)); pumps('Eastridge', 'Eastridge Drive', (33.6, 7.4), 'Northwoods', 'Metal', (0,), -1); pumps('Highlands', 'Summit Road', (22.6, 5.2), 'Timberline', 'Shakes', (-7., 7.))
    view('Snow Pass Overlook', 'Summit Road', (17.2, 2.9), lamp=False); view('Summit View', 'Summit Road', (19.8, 2.8), lamp=False); view('Lake Overlook', 'Lake Road', (28.6, 6.6)); view('Shoreline Park', 'Coast Road West', (13.8, 12.52), 30, 8.5, (3., 12.), (6.5, 16.)); view('Harbor View', 'Coast Road West', (18.6, 14.1), 30, 8.5, (3., 12.), (6.5, 16.)); view('Bay Bridge View', 'Coast Road East', (25.1, 13.8), 30, 8.5, (3., 12.), (6.5, 16.)); view('East Beach', 'Coast Road East', (31.1, 13.9), 30, 8.5, (3., 12.), (6.5, 16.))
    start = {k: first[next(i for i, l in enumerate(LINES) if l['old'] == k)] for k in ('canyon', 'forest')}; names = list(photos); more = [moved(sys.argv[5], (5824, 15232), 0., int(start['canyon'])), moved(sys.argv[6], (5632, 4608), 20., int(start['forest']))]
    for q in more: things.extend(q['things']); clear.extend(q['clear']); views.extend(q['views']); lamps.extend(q['lamps']); points.extend(q['points']); photos.update(q['photos'])
    points[:] = [int(p) for p in points]; write([(n_, .35) for n_ in names if 'Gas' not in n_]); q = json.load(open(LIST)); q['air'] += [a for m in more for a in m['air']]; json.dump(q, open(LIST, 'w'), indent=0)
