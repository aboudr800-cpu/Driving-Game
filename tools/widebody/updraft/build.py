"""The Updraft kit for the 765: long and low. Builds the near and the far file.
    python tools/widebody/updraft/build.py [out.bin] [--view name,name] [--color orange] [--to picture.jpg]
Everything is said for the car's right side (+x; y up, -z forward, metres, origin on the ground between the axles) and mirrored. The car stands on lowered springs with it: 35 mm down, so the
wheels' middles lie at their radius + .035 here. The arches are not parts set onto the car: the car's own fenders grow. A field (`grow`) moves its fair panels out and pulls the edge of each opening onto a
true curve, so every line the car has runs on over the new width, and so do the vents, lamps and shut lines in it. What is new is drawn in shape.py."""
import os, sys, time
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import bpy  # noqa: F401 (brings mathutils)
from scipy.interpolate import PchipInterpolator, RBFInterpolator
from body import load, islands, own_skin, Skin
import surf; WHOLE = '--fine' in sys.argv; surf.FINE = 1 + WHOLE # --fine: the same shapes with four times the triangles and none taken out, for where a browser's limits do not count
from surf import *
import skin as fairing, pack, view

arg = lambda k, d=None: sys.argv[sys.argv.index(k) + 1] if k in sys.argv else d
SCRATCH = '/tmp/claude-0/s/958587818758/scratchpad/w/updraft/build/'; OUT = sys.argv[1] if len(sys.argv) > 1 and sys.argv[1][0] != '-' else HERE + '/kit/updraft.bin'; t0 = time.time()
AXLE, DROP = 1.335, .035; RF, RR = .3296, .3478; HUBS = (RF + DROP, RR + DROP); LIPS = (.351, .371) # the tires' radii, the wheels' middles in the body's own heights, and the new openings' radii
step = lambda a, b, x: (lambda t: t * t * t * (t * (6 * t - 15) + 10))(np.clip((np.asarray(x, float) - a) / (b - a), 0, 1))
curve = lambda pts, soft=8.: (lambda g, v: lambda a: np.interp(a, g, v))(*(lambda g, p: (g, gaussian_filter1d(np.interp(g, *np.array(p, float).T), soft)))(np.arange(-90, 271, 1.), pts)) # values at angles, eased

head, parts = load(); P_, N_, I_, L_ = own_skin(parts); PAINT = [p['mat'] for p in parts].index('ext_black_39')
# which of the painted panels is which
PANEL = {}
for k in range(L_.max() + 1): a, b = P_[I_[L_ == k]].reshape(-1, 3).min(0), P_[I_[L_ == k]].reshape(-1, 3).max(0); PANEL[k] = 'rear' if b[2] > 2.1 and a[2] < .1 else 'door' if b[2] < .3 and a[2] > -1.2 and max(abs(a[0]), abs(b[0])) < 1 and b[1] - a[1] > .5 else 'wing' if a[2] > 1.5 and b[0] > .8 else 'nose' if a[2] < -2.36 else 'hood' if a[2] < -2.3 else 'small'

# ---------------------------------------------------------------- the field that makes the car wider
# Per wheel, by angle around it (0 forward, 90 up, 180 back): where the car's own opening has its edge now, how far the body goes out, and over what length it runs back to where it was.
EDGE = (curve([(-30, .407), (-20, .388), (-10, .377), (0, .364), (10, .356), (20, .347), (30, .342), (40, .335), (50, .330), (60, .326), (70, .321), (80, .318), (90, .317), (100, .317), (110, .319), (120, .323), (130, .329), (140, .338)], 3),
        curve([(-30, .410), (-20, .389), (-10, .377), (0, .369), (10, .363), (20, .358), (30, .350), (40, .343), (50, .336), (60, .334), (70, .331), (80, .328), (90, .327), (100, .327), (110, .330), (120, .333), (130, .338), (140, .344), (150, .352), (160, .360), (170, .367), (180, .378), (190, .389), (200, .402), (210, .418)], 3)) # (the rear is said the other way around: 0 is back)
WIDE = (curve([(-40, .050), (30, .050), (90, .052), (150, .054)]), curve([(-40, .052), (30, .056), (90, .058), (180, .054), (220, .054)]))
REACH = (curve([(-40, .42), (8, .42), (30, .27), (50, .22), (80, .24), (110, .30), (150, .36)], 9), curve([(-40, .44), (20, .42), (60, .36), (90, .50), (105, .62), (120, .77), (135, .87), (150, .83), (165, .715), (180, .67), (195, .69), (220, .85)], 6)) # (in front of the rear wheel the lines of equal width stand upright, so that what runs along the car's side goes on running along it)
POWER = (curve([(-40, 2.3), (220, 2.3)]), curve([(-40, 2.3), (100, 2.3), (135, 1.65), (220, 1.55)])) # how it runs out: a higher number leaves the body more gently
BAND, CRISP = .034, .0060 # the flat band along the opening, and how sharp the crest is


def lip(e, a):
    """Radius of the new opening at angle a (degrees): round above, and running down almost upright below the wheel's middle."""
    s = np.radians(a); R = LIPS[e] + (.009 * step(112, 146, a) * (1 - step(160, 180, a)) if e == 0 else .007 * step(14, 44, a) * (1 - step(54, 78, a))); return np.where(np.sin(s) >= 0, R, np.minimum(R / np.maximum(abs(np.cos(s)), .3) ** .8, .62))


def grow(P, keep=False):
    """Where every point of the car goes. Points on the left are treated as their mirror images."""
    s = np.where(P[:, 0] < 0, -1., 1.); x, y, z = abs(P[:, 0]), P[:, 1].copy(), P[:, 2].copy(); X = x.copy(); Y, Z = y.copy(), z.copy()
    for e in (0, 1):
        zc, yc = (-AXLE, AXLE)[e], HUBS[e]; f = (-1, 1)[e] # angle 0 is away from the car's middle on both ends
        dz, dy = (z - zc) * f, y - yc; r = np.hypot(dz, dy); a = np.degrees(np.arctan2(dy, dz)); a = np.where(a < -90, a + 360, a); on = step(.50, .80, x) * (r < 1.35)
        ed, lp = EDGE[e](a), lip(e, a); q = r - ed; pull = (lp - .004 - ed) * (1 - step(0, .19, np.maximum(q, 0))) * step(.70, .88, x); r2 = r + pull; rho = np.maximum(r2 - lp, -.05)
        L = REACH[e](a); t = CRISP * np.logaddexp(0, (rho - BAND) / CRISP) / (L - BAND); g = np.maximum(1 - t, 0) ** POWER[e](a); w = WIDE[e](a)
        hi = .80 + (.93 - .80) * step(.62, .80, y); fx = step(hi - .27, hi, x); X += w * g * fx * on; k = np.where(r > 1e-6, r2 / np.maximum(r, 1e-6), 1); Z = np.where(on > 0, zc + f * dz * k, Z) if e == 0 else np.where((on > 0) & (z > 0), zc + f * dz * k, Z); Y = np.where((on > 0) & ((z > 0) == bool(e)), yc + dy * k, Y)
    Z = Z - .055 * (1 - step(1.735, 1.86, Z)) * step(1.60, 1.70, Z) * (1 - step(.285, .34, Y)) * step(.86, .93, X) # the bumper's lower arm reaches on until its end is hidden behind the blade
    return np.stack([s * X, Y, Z], 1)


def grown(P, N):
    """The same with directions: they turn as the field bends space, so fair panels stay fair."""
    h = 2e-4; Q = grow(P); J = np.stack([(grow(P + np.eye(3)[i] * h) - grow(P - np.eye(3)[i] * h)) / (2 * h) for i in range(3)], 2); return Q, unit(np.linalg.solve(np.swapaxes(J, 1, 2) + 1e-9 * np.eye(3), N[..., None])[..., 0])


FLAT = Surf(np.stack([*np.meshgrid(np.linspace(-3, 3, 7), np.linspace(-3, 3, 7), indexing='ij'), np.zeros((7, 7))], 2))
soften = lambda p, R, a=15: rounded(FLAT, np.asarray(p, float) + 3, R, a, 15) - 3 # an outline in its own plane, with its corners rounded


def take(i, rule):
    """Pieces of one of the car's own parts, as (points, directions, triangles). rule(low corner, high corner) with the left side mirrored to the right."""
    p = parts[i]; lab = islands(p['pos'], p['idx']); c = p['pos'][p['idx']]; m = np.zeros(len(lab), bool)
    for k in np.unique(lab): v = c[lab == k].reshape(-1, 3); a, b = v.min(0), v.max(0); a, b = (np.r_[-b[0], a[1:]], np.r_[-a[0], b[1:]]) if b[0] < 0 else (a, b); m[lab == k] = bool(rule(a, b))
    return m


OWN = [] # the car's own pieces that go into the kit's file: (material, points, directions, triangles)
CUT = {} # what comes off the car's model
M = Mesh()
idx = lambda mat, group='body': next(i for i, p in enumerate(parts) if p['group'] == group and p['mat'] == mat)
def tidy(P, N, I): u, j = np.unique(I, return_inverse=True); return P[u], N[u], j.reshape(-1, 3)
def off(mat, m, group='body'): i = idx(mat, group); CUT[i] = CUT.get(i, np.zeros(len(parts[i]['idx']), bool)) | m; return i
def move(mat, rule, to, cut=None, field=True, finer=0):
    """Takes pieces off the car, lets them grow with it, and puts them into the kit. cut: a value for every point; what is below nought goes."""
    i = idx(mat); m = take(i, rule); off(mat, m); p = parts[i]; P, N, I = tidy(p['pos'], p['nor'], p['idx'][m])
    for _ in range(finer): e = np.sort(np.concatenate([I[:, [0, 1]], I[:, [1, 2]], I[:, [2, 0]]]), 1); u, j = np.unique(e, axis=0, return_inverse=True); j = j.ravel().reshape(3, -1) + len(P); P, N = np.concatenate([P, P[u].mean(1)]), np.concatenate([N, unit(N[u].mean(1))]); I = np.concatenate([np.stack([I[:, 0], j[0], j[2]], 1), np.stack([j[0], I[:, 1], j[1]], 1), np.stack([j[2], j[1], I[:, 2]], 1), j.T]) # small triangles, so that a cut runs clean
    if cut is not None: P, N, I = tidy(*fairing.clip((P, N, I), cut(P)))
    if finer: P, N, I = tidy(P, N, fairing.lighter(P, np.concatenate([N, N[:, :1] * 0], 1), I, 1 / 4 ** finer * 1.3))
    if field: P, N = grown(P, N)
    OWN.append((to, P, N, I)); return P, N, I

def rims_of(P, N, I):
    """The borders of a panel as closed lines of point numbers, longest first."""
    w, first = fairing.weld(P, 1e-5); T = w[I]; T = T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 2] != T[:, 0])]; e = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]); u, i, c = np.unique(np.sort(e, 1), axis=0, return_index=True, return_counts=True); nxt = {}
    for a, b in e[i[c == 1]]: nxt.setdefault(int(a), []).append(int(b)); nxt.setdefault(int(b), []).append(int(a))
    out, used = [], set()
    for s in nxt:
        if s in used: continue
        line = [s]; used.add(s)
        while True:
            n = [q for q in nxt[line[-1]] if q not in used]
            if not n: break
            line.append(n[0]); used.add(n[0])
        out.append(first[line])
    return sorted(out, key=lambda l: -np.linalg.norm(np.diff(P[l], axis=0), axis=1).sum())

exec(open(os.path.join(HERE, 'shape.py')).read())

kit = M.done()
def turn_out(): # every sheet is turned so that the side one sees from outside is its front: its shade is worked out from there, and a renderer that draws only fronts shows it too
    meshes = [(p['pos'], p['idx'][~CUT[i]] if i in CUT else p['idx']) for i, p in enumerate(parts) if p['group'] == 'body' and head['mats'][p['mat']].get('alpha', 1) > 0] + [(P, I) for _, P, _, I in OWN]; n = sum(len(I) for _, I in meshes); at = {}
    for k, e in kit.items(): at[k] = n; meshes += [(e['P'], e['I']), (e['P'] * [-1, 1, 1], e['I'])]; n += 2 * len(e['I'])
    s = fairing.scene(meshes); seen_ = np.zeros((n, 2), int); G = np.concatenate([np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]) for P, I in meshes])
    for az in range(0, 360, 20):
        for el in (-14, 3, 20, 45):
            a, b = np.radians(az), np.radians(el); d = -np.array([np.cos(b) * np.sin(a), np.sin(b), np.cos(b) * np.cos(a)]); r = unit(np.cross(d, [0, 1., 0])); u = np.cross(r, d); x, y = np.meshgrid(np.arange(-2.6, 2.6, .012), np.arange(-1.5, 1.5, .012)); o = np.array([0, .5, 0]) + x.reshape(-1, 1) * r + y.reshape(-1, 1) * u - d * 6; h = s.run(o.astype(np.float32), np.tile(d, (len(o), 1)).astype(np.float32)); h = h[h >= 0]; np.add.at(seen_, (h, (G[h] @ d > 0).astype(int)), 1)
    total = [0, 0, 0]
    for k, e in kit.items():
        I = e['I']; m = len(I); f = seen_[at[k]:at[k] + m] + seen_[at[k] + m:at[k] + 2 * m][:, ::-1]; i_, j_ = I[:, [0, 1]].ravel(), I[:, [1, 2]].ravel(); lab = connected_components(coo_matrix((np.ones(len(i_)), (i_, j_)), (len(e['P']),) * 2), False)[1]; own = lab[I[:, 0]]; c = np.stack([np.bincount(own, f[:, q], lab.max() + 1) for q in (0, 1)], 1); flip = c[:, 1] > c[:, 0]; e['I'][flip[own]] = e['I'][flip[own]][:, [0, 2, 1]]; e['N'][flip[lab]] *= -1; total[0] += c.sum(); total[1] += c[:, 1].sum(); total[2] += c.min(1).sum()
    print('sheets seen from behind: %.1f%% before, %.1f%% after they were turned' % (100 * total[1] / total[0], 100 * total[2] / total[0]))
from scipy.sparse import coo_matrix; from scipy.sparse.csgraph import connected_components
def check():
    """Turns the wheels and lifts them on their springs, and says for everything around them how near a tire comes: millimetres, negative inside."""
    TIRES_ = ((.8462, .3296, .1435), (.8228, .348, .1816)); names = [('kit ' + str(k if isinstance(k, str) else k[0]), e['P'], e['I']) for k, e in kit.items()] + [("car's " + m, P * [1, 1, 1], I) for m, P, N, I in OWN] + [("car's own " + p['mat'], p['pos'], p['idx'][~CUT[i]] if i in CUT else p['idx']) for i, p in enumerate(parts) if p['group'] == 'body']
    def far(P, e, steer, lift): # distance to a tire with shoulders rounded by 20 mm
        x, R, h = TIRES_[e]; q = P - [x, HUBS[e] + lift, (-AXLE, AXLE)[e]]; q = np.stack([q[:, 0] * np.cos(steer) - q[:, 2] * np.sin(steer), q[:, 1], q[:, 0] * np.sin(steer) + q[:, 2] * np.cos(steer)], 1); c = np.radians((1.5, 1.3)[e]); a = abs(q[:, 0] * np.cos(c) + q[:, 1] * np.sin(c)) - (h - .02); r = np.hypot(q[:, 1] * np.cos(c) - q[:, 0] * np.sin(c), q[:, 2]) - (R - .02); return np.hypot(np.maximum(a, 0), np.maximum(r, 0)) + np.minimum(np.maximum(a, r), 0) - .02
    for e, name in enumerate(('front', 'rear')):
        cases = {'standing': [(0, 0)], '25 mm up': [(0, .025)], **({} if e else {'lock to lock': [(a, 0) for a in np.linspace(-.6, .6, 25)], 'the same at stock height': [(a, -.035) for a in np.linspace(-.6, .6, 25)], 'full lock, 10 mm up': [(a, .01) for a in np.linspace(-.6, .6, 25)], '20 mm up, a third of the lock': [(a, .02) for a in np.linspace(-.2, .2, 9)]})}; print('TIRE ROOM,', name)
        for n_, P, I in names:
            c = P[I]; k = (c[..., 0].max(1) > .5) & (np.hypot(c[..., 1] - HUBS[e], c[..., 2] - (-AXLE, AXLE)[e]).min(1) < .6)
            if not k.any(): continue
            c = c[k]; q = np.concatenate([(c * w[:, None, None][None, :, :, 0].reshape(1, 3, 1) if 0 else (c * np.array(w)[None, :, None]).sum(1)) for w in [(a / 5, b / 5, 1 - (a + b) / 5) for a in range(6) for b in range(6 - a)]]); q = q[(np.hypot(q[:, 1] - HUBS[e], q[:, 2] - (-AXLE, AXLE)[e]) < .5) & (q[:, 0] > .5)]
            if not len(q): continue
            row = {}
            for case, st in cases.items(): v = np.array([far(q, e, *t) for t in st]); j = np.unravel_index(v.argmin(), v.shape); row[case] = (1e3 * v.min(), q[j[1]])
            if min(v for v, _ in row.values()) < 20: print('  %-24s' % n_, ', '.join('%s %.0f at %.2f %.2f %.2f' % (k_, v, *a) for k_, (v, a) in row.items()))


def everything(): # what there is to look at, both sides
    out = [(p['pos'], p['nor'], p['idx'][~CUT[i]] if i in CUT else p['idx'], view.kind(p['mat'], head['mats'][p['mat']])) for i, p in enumerate(parts) if (p['group'] == 'body' or p['group'].startswith('mirror') or p['group'] == 'window') and head['mats'][p['mat']].get('alpha', 1) > 0]
    out += [(P, N, I, view.kind(m, {}) if m not in view.KINDS else m) for m, P, N, I in OWN]
    for k, e in kit.items():
        for s in (1, -1): out.append((e['P'] * [s, 1, 1], e['N'] * [s, 1, 1], e['I'], k[0] if isinstance(k, tuple) else k))
    return [o for o in out if len(o[2])]
def sources(): # the same, coloured by where it comes from: the car's own model, its pieces in the kit, and what is drawn new
    out = [(p['pos'], p['nor'], p['idx'][~CUT[i]] if i in CUT else p['idx'], 't2' if 'black_39.002' in p['mat'] else 't0' if p['mat'] in ('ext_black_0',) else 't4' if p['mat'] == 'ext_black' else 'glow') for i, p in enumerate(parts) if p['group'] == 'body']
    out += [(P, N, I, 't1' if m == 'carbon' else 'paint') for m, P, N, I in OWN]
    for k, e in kit.items():
        for s in (1, -1): out.append((e['P'] * [s, 1, 1], e['N'] * [s, 1, 1], e['I'], {'carbon': 't3', 'dark': 't5'}.get(k[0] if isinstance(k, tuple) else k, 'steel')))
    return [o for o in out if len(o[2])]
def cloth(P, N, I):
    """Threads for the car's own carbon: laid on from the side, from above or from behind, whichever a piece faces most, so that the cloth runs on over the whole of it; only what stands nearly square to that takes another. Pieces, each with its coordinates."""
    n = abs(N[I].mean(1)); g = np.linalg.norm(np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]), axis=1); lab = islands(P, I); most = np.stack([np.bincount(lab, g * n[:, i]) for i in range(3)], 1).argmax(1)[lab]; a = np.where(n[np.arange(len(I)), most] > .30, most, n.argmax(1)); return [(P[u], N[u], P[u][:, c], j.reshape(-1, 3)) for k, c in ((0, [2, 1]), (1, [0, 2]), (2, [0, 1])) if (a == k).any() for u, j in (np.unique(I[a == k], return_inverse=True),)]


LOOKS = dict(paint={'the car': 'its own paint'}, carbon=dict(color='#1c1c1e', metalness=.25, roughness=.4, clearcoat=.62, weave=.0021), mesh=dict(color='#3a3c42', metalness=.25, roughness=.5, hexagons=.0072), dark=dict(color='#08080a', metalness=0, roughness=.85), gloss=dict(color='#050506', metalness=0, roughness=.3, clearcoat=1), metal=dict(color='#3c3e44', metalness=.6, roughness=.42), bolt=dict(color='#55585e', metalness=1, roughness=.26), washer=dict(color='#15161a', metalness=.9, roughness=.34), mark=dict(color='#d4d6da', metalness=0, roughness=.5)) # what the parts are made of, in words any renderer can use (kit.js has the same numbers)
def about(): # what the game has to know about the kit, metres. arch: how much higher each opening's middle stands than the wheel's at the factory's height, and its radius. middle: that same height in the body's own measure. house: how far a tire can go up inside, behind the edge. lips: how far out the paint stands over the axles. nose: the lowest thing at the front, at the factory's height
    house = [float(min(np.hypot(P[k, j, 1] - HUBS[e], P[k, j, 2] - (-AXLE, AXLE)[e]) for k in np.flatnonzero((a > 60) & (a < 112)) for j in range(P.shape[1]) if .72 < P[k, j, 0] < .984)) for e, (_, a, P) in enumerate(HOUSE)]; low_ = min(float(q['P'][q['P'][:, 2] < -1.7][:, 1].min()) for q in kit.values() if (q['P'][:, 2] < -1.7).any()); wide = [out_x((-AXLE, AXLE)[e], HUBS[e] + LIPS[e] + .012)[0] for e in (0, 1)]
    return dict(v=1, id='updraft', name='Updraft', car='mclaren', low=DROP, arch=[[DROP, LIPS[0]], [DROP, LIPS[1]]], middle=np.round(HUBS, 4).tolist(), house=np.round(house, 4).tolist(), lips=np.round(wide, 4).tolist(), flare=[round(float(w - s_), 3) for w, s_ in zip(wide, (.957, .965))], spacers=[.045, .050], nose=round(low_, 3), instead=['wide', 'wing', 'skirts', 'splitter'], twoSided=['mesh', 'dark'], looks=LOOKS)
def away(P, I): # how far every point lies from the nearest border of its panel
    w, first = fairing.weld(P, 2e-5); T = w[I]; e = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]); u, c = np.unique(np.sort(e, 1), axis=0, return_counts=True); from scipy.spatial import cKDTree; return cKDTree(P[first[np.unique(u[c == 1])]]).query(P)[0]
BEND = float(arg('--bend', 3.))
def turned_by(a, b, n=60000): # how far the light is turned by the thinning: the smooth direction of the thinned paint against that of the full one, on its large outer faces
    from mathutils.bvhtree import BVHTree; g = np.random.default_rng(3); I = b['I']; c = b['P'][I]; ar = np.linalg.norm(np.cross(c[:, 1] - c[:, 0], c[:, 2] - c[:, 0]), axis=1); j = g.choice(len(I), n, p=ar / ar.sum()); u, v = np.sqrt(g.random(n)), g.random(n); w = np.stack([1 - u, u * (1 - v), u * v], 1)[..., None]; p = (b['P'][I[j]] * w).sum(1); m = unit((b['N'][I[j]] * w).sum(1)); full_ = Skin(a['P'], a['N'], a['I'], a['I'][:, 0]); out, off_ = [], []
    for x, k in zip(p, m): h = full_.ray(x + k * .002, -k, .004); out.append(np.nan if h is None else np.degrees(np.arccos(np.clip(h[1] @ k, -1, 1)))); off_.append(np.nan if h is None else abs((h[0] - x) @ k) * 1e3)
    from scipy.spatial import cKDTree; d_ = away(a['P'], a['I']); away_ = d_[cKDTree(a['P']).query(p)[1]]
    print('paint: reflections turned by the thinning, half a degree and more on %.2f%% (on the large panels, away from their borders, %.2f%%), median %.3f, 95%% %.2f, 99%% %.2f degrees; surface moved by 99%% %.3f mm' % (100 * np.nanmean(np.array(out) > .5), 100 * np.nanmean(np.array(out)[away_ > .03] > .5), *np.nanpercentile(out, [50, 95, 99]), np.nanpercentile(off_, 99)))
def write():
    quick = '--quick' in sys.argv; turn_out(); every = everything(); s = fairing.scene([(P, I) for P, N, I, _ in every] + [(P, I) for P, N, I, _ in view.wheels(head, parts, x=(.835 + TIRE[0] - .976, .8105 + TIRE[1] - .977))]); sky = (lambda P, N: np.ones(len(P))) if quick else (lambda P, N: fairing.light(s, P, N, 96)); out = []; bag = {}
    pick = lambda P, N, I, S, U=None: (lambda k, j: (P[k], N[k], j.reshape(-1, 3), S[k], None if U is None else U[k]))(*np.unique(I, return_inverse=True))
    for mat, P, N, I in OWN:
        for P, N, U, I in (cloth(P, N, I) if mat == 'carbon' else [(P, N, None, I)]): bag.setdefault((mat, 'wing' if mat == 'mark' else ''), []).append((P, N, I, U))
    for k, e in kit.items():
        mat, choice = k if isinstance(k, tuple) else (k, ''); N = e['N'].copy(); N[abs(e['P'][:, 0]) < 1e-6, 0] = 0; N = unit(N); woven = mat in ('carbon', 'mesh')
        for q in (1, -1): bag.setdefault((mat, choice), []).append((e['P'] * [q, 1, 1], N * [q, 1, 1], e['I'] if q > 0 else e['I'][:, ::-1], (e['U'] if q > 0 else e['F']) if woven else None))
    WANT = {('paint', ''): 110000, ('carbon', ''): 77000, ('metal', ''): 10500, ('dark', ''): 5200, ('carbon', 'wing'): 6800, ('metal', 'wing'): 2600, ('mesh', ''): 3400, ('ext_black_9', ''): 1900}; FAR_ = {('paint', ''): 29800, ('carbon', ''): 21000, ('metal', ''): 1900, ('dark', ''): 1700, ('carbon', 'wing'): 2600, ('metal', 'wing'): 900, ('mesh', ''): 1500, ('ext_black_9', ''): 700, ('washer', ''): 420, ('bolt', ''): 420, ('washer', 'wing'): 260, ('bolt', 'wing'): 200, ('black_plastic', ''): 300, ('mark', 'wing'): 500} # how many triangles each material may have: thinned as one, so that they go where a surface bends
    def thinner(p, want, bend): I = p['I'] if want >= len(p['I']) else fairing.lighter(p['P'], np.concatenate([p['N'], p['S'][:, None]], 1), p['I'], want / len(p['I']), bend, U=p['U']); P, N, I, S, U = pick(p['P'], p['N'], I, p['S'], p['U']); return {**p, 'P': P, 'N': N, 'I': I, 'S': S, 'U': U}
    for (mat, choice), pieces in bag.items():
        S = [sky(P, N) for P, N, I, U in pieces]
        if mat in ('paint', 'carbon') and not quick: S = [fairing.calm(p[0], p[2], s_, 6) for p, s_ in zip(pieces, S)]
        o = np.cumsum([0] + [len(p[0]) for p in pieces]); full_ = dict(mat=mat, set=choice, P=np.concatenate([p[0] for p in pieces]), N=np.concatenate([p[1] for p in pieces]), I=np.concatenate([p[2] + a for p, a in zip(pieces, o)]), S=np.concatenate(S), U=None if pieces[0][3] is None else np.concatenate([p[3] for p in pieces]))
        out.append(full_ if WHOLE else thinner(full_, WANT.get((mat, choice), 1e9), BEND if mat == 'paint' else 1.)) # panels and their turned-in edges go together, or hairlines open between them
        if mat == 'paint' and not WHOLE: turned_by(full_, out[-1])
    cuts = [(i, '', m) for i, m in CUT.items()] + [(idx('silver'), 'plain', np.ones(len(parts[idx('silver')]['idx']), bool)), (idx('logo'), 'plain', np.ones(len(parts[idx('logo')]['idx']), bool)), (idx('ext_black_41'), 'plain', np.zeros(len(parts[idx('ext_black_41')]['idx']), bool))]
    total, size = pack.write(OUT, out, cuts, about()); print(OUT, 'triangles', total, {(o_['mat'], o_['set']): len(o_['I']) for o_ in out}, 'bytes', size, 'the car loses', sum(int(m.sum()) for m in CUT.values()), '%.0f s' % (time.time() - t0))
    far = [] # a light version for cars further off
    for p in out: far.append(thinner(p, FAR_.get((p['mat'], p['set']), 1e9), 1.5 if p['mat'] in ('paint', 'carbon') else .6))
    print('far:', *pack.write(OUT.replace('.bin', '-far.bin'), far, cuts, {**about(), 'far': True}))


print('%.0f s' % (time.time() - t0), {k: len(e['I']) * 2 for k, e in kit.items()}, 'own', sum(len(o[3]) for o in OWN))
if '--view' in sys.argv:
    v = view.View((sources() if '--sources' in sys.argv else everything()) + view.wheels(head, parts, x=(.835 + TIRE[0] - .976, .8105 + TIRE[1] - .977))); names = arg('--view').split(','); w = int(arg('--size', 800)); pics = [v.shoot(*view.VIEWS[n], color=arg('--color', 'gray'), mode=arg('--mode', 'paint'), w=w, h=w * 9 // 16, rays=int(arg('--rays', 3))) for n in names]; view.sheet(pics, int(arg('--cols', 2))).save(arg('--to', SCRATCH + 'v.jpg'), quality=91); print('%.0f s' % (time.time() - t0))
if '--check' in sys.argv: check()
if '--write' in sys.argv or not {'--view', '--check'} & set(sys.argv): write()
