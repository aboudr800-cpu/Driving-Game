"""A kit in the making: the car with its fair panels, the tires that have to fit, and everything the parts have drawn so far. The parts (arch.py, grow.py, aero.py, vents.py, wing.py) are functions of a Kit and a few plain
numbers; build() runs a recipe from the first measurement to the near and the far file (format: pack.py). Everything is said for the car's right side (+x; y up, -z forward, metres, origin on the ground between the axles)
in the body's own heights: a car lowered by `drop` has the road at y = drop."""
import os, sys, time
import numpy as np
from body import *
from shapes import *
import skin as fairing, pack, surf

OWN = {'paint', 'carbon', 'dark', 'mesh', 'rubber', 'metal', 'steel', 'bolt', 'washer', 'gloss', 'contact', 'lamp'} # the kit's materials; anything else in its file is one of the car's own
LOCK_STEPS = 25


class Kit:
    def __init__(k, r, draft=False, fine=False):
        """r: the recipe, a plain dictionary (see recipes/). draft: no shadows, no thinning; fine: for Unreal, the same shapes with four times the triangles and nothing taken out again."""
        k.r, k.draft, k.fine, k.t0 = r, draft, fine, time.time(); surf.FINE = 2 if fine else 1; k.car = Car(r['car']); k.sheet = k.car.sheet; k.parts, k.head = k.car.parts, k.car.head; k.id, k.name = r['id'], r['name']; k.M = Mesh(); k.CUT, k.SHADES, k.WHOLE = {}, {}, [] # (WHOLE: parts drawn for both sides at once)
        s = r.get('stance', {}); k.drop = s.get('drop', .035); k.z = tuple(k.sheet['wheels'][e]['hub'][2] for e in ('front', 'rear')); k.tire = [dict(R=k.sheet['wheels'][e]['radius'], width=.28, x=k.sheet['wheels'][e]['hub'][0], pivot=k.sheet['wheels'][e]['hub'][0], camber=1.6, **{}) | r.get('tires', {}).get(e, {}) for e in ('front', 'rear')]; k.hub = tuple(t['R'] + k.drop for t in k.tire); k.lock = s.get('lock', k.sheet['lock'])
        k.line, k.gap, k.stand, k.flange = (s.get(a, b) for a, b in (('line', .262), ('gap', .0015), ('stand', .0062), ('flange', .024))); k.flare, k.houses, k.cuts, k.late, k.moved, k.grown_, k.every, k.lining, k.arch, k.opened = [None, None], {}, [], [], {}, {}, [], set(), [None, None], []
        k.P, k.N, k.I, k.L = k.car.fair(); k.PI = k.car.PI; k.trim = [i for i in ([next(j for j, p in enumerate(k.parts) if p['mat'] == m and p['group'] == 'body') for m in r['trim']] if 'trim' in r else [t['part'] for t in k.sheet['trim'] if t['seen'] > .02])]; k.renew(); print('%s: %d painted triangles, %.0f s' % (k.sheet['name'], len(k.I), k.since()))
    def since(k): return time.time() - k.t0
    def renew(k):
        """The car's outside as something to shoot rays at: its paint and its other outer skins. To be called whenever its panels have moved."""
        k.skin = Skin(*fuse([(k.P, k.N, k.I)] + [(k.parts[i]['pos'], k.parts[i]['nor'], k.parts[i]['idx'][~k.CUT[i, '']] if (i, '') in k.CUT else k.parts[i]['idx']) for i in k.trim])[:3])
    skip = ()
    def skipped(k, z, y): return np.any([(z > a[0]) & (z < b[0]) & (y > a[1]) & (y < b[1]) for a, b in k.skip], 0) if len(k.skip) else np.zeros(len(z), bool)
    def side_x(k, z, y, far=.5): z, y = np.broadcast_arrays(np.ravel(z).astype(float), np.ravel(y).astype(float)); return np.where(k.skipped(z, y), np.nan, k.skin.side(z, y, far))
    def top_y(k, x, z, high=2.): x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); return k.skin.rays(np.stack([x.ravel(), 0 * x.ravel() + high, z.ravel()], 1), [0, -1., 0])[0][:, 1].reshape(x.shape)
    def cut(k, rule, trim=True, every=False, paint=True):
        """Somewhere the kit takes over: rule(x, y, z) with x as on the right side gives how far a point lies outside of what goes; below nought it goes. trim, paint: from the car's other outer skins, and from its paint; every: and whatever else of the car lies wholly inside."""
        k.cuts.append((rule, trim, paint)); every and k.every.append(rule)
    def keep(k, P, paint=True): g = np.full(len(P), 1.); [np.minimum(g, r(abs(P[:, 0]), P[:, 1], P[:, 2]), out=g) for r, t, p in k.cuts if (p if paint else t)]; return g
    def off(k, mat, rule, plain=False):
        """Whole pieces of the car that come off: rule(low corner, high corner), with pieces of the left side reported as if on the right; or boxes [(low, high), ...] a piece has to lie in. plain: only for pictures (the maker's badges)."""
        hit = rule if callable(rule) else (lambda a, b: any((a > np.array(lo) - 1e-6).all() and (b < np.array(hi) + 1e-6).all() for lo, hi in rule))
        for i, p in enumerate(k.parts):
            if p['group'] != 'body' or p['mat'] != mat: continue
            if i == k.PI and not plain: # (the paint is in our own panels)
                c = k.P[k.I]; lo, hi = c.min(1), c.max(1); gone = np.zeros(len(k.I), bool)
                for l in np.unique(k.L): t = k.L == l; a, b = lo[t].min(0), hi[t].max(0); a, b = (np.r_[-b[0], a[1:]], np.r_[-a[0], b[1:]]) if b[0] < 0 else (a, b); gone[t] = bool(hit(a, b))
                k.I, k.L = k.I[~gone], k.L[~gone]; continue
            m = k.CUT.setdefault((i, 'plain' if plain else ''), np.zeros(len(p['idx']), bool)); T, a, b = pieces(p, True)
            for t, lo, hi in zip(T, a, b): m[t] |= bool(hit(lo, hi))

    # ---- the room the tires need
    def room(k, P, end, steer=0., lift=0., low=0.):
        """How far points of the car, right side, lie from the tire: negative inside it (shapes.tire_room)."""
        return tire_room(k.tire[end], k.z[end], k.hub[end], P, steer, lift, low)
    def states(k, end): return [(a, 0., l) for a in np.linspace(-k.lock, k.lock, LOCK_STEPS) for l in (0., k.drop)] + [(a, .025, 0.) for a in np.linspace(-.3, .3, 9)] if end == 0 else [(0., 0., k.drop), (0., 0., 0.), (0., .0125, 0.), (0., .025, 0.)] # turned from lock to lock standing, lowered and not, and 25 mm up its springs
    def least(k, P, end): return np.min([k.room(P, end, *s) for s in k.states(end)], 0)

    # ---- what comes off the car
    def strip(k):
        """Cuts the painted panels and the other skins where the kit takes over, takes out what the tires would touch, the old wheel houses, and what nobody can see any more."""
        print('cutting'); parts = k.parts; g = k.keep(k.P); mats = k.head['mats']; k.CUT[k.PI, ''] = np.ones(len(parts[k.PI]['idx']), bool); body = [fairing.clip((k.P, k.N, k.I[k.L == i]), g) for i in range(k.L.max() + 1)]
        for p in k.sheet['pieces']['badge']: k.off(p['mat'], [(np.array(p['low']) - 1e-3, np.array(p['high']) + 1e-3)], plain=True)
        for f in k.late: f(body)
        glass = [p for p in parts if mats[p['mat']].get('role') == 'glass']; gl, gh = (np.min([p['pos'].min(0) for p in glass], 0), np.max([p['pos'].max(0) for p in glass], 0)) if glass else (np.zeros(3), np.zeros(3)); cabin = lambda c: (c[:, 2] > gl[2]) & (c[:, 2] < gh[2]) & (abs(c[:, 0]) < .80)
        for i, p in enumerate(parts):
            if p['group'] != 'body' or i == k.PI: continue
            c = p['pos'][p['idx']]; q = np.concatenate([c, c.mean(1, keepdims=True), (c + np.roll(c, 1, 1)) / 2], 1); q[..., 0] = abs(q[..., 0]); go = np.zeros(len(c), bool); gone = k.CUT.get((i, ''), go.copy())
            if len(p['idx']) and i not in k.trim: # screws and badges that sat on what is cut away
                T, a, b = pieces(p); small = (b - a).max(1) < .08; m = (a + b)[small] / 2
                if small.any(): off_ = k.keep(m) <= 0; [go.__setitem__(t, True) for t, o in zip([t for t, s in zip(T, small) if s], off_) if o]
            for f in k.every: go |= (f(q[..., 0].ravel(), q[..., 1].ravel(), q[..., 2].ravel()).reshape(q.shape[:2]) < 0).all(1)
            for e in (0, 1):
                if e not in k.houses: continue
                (zc, yc), R, wall = k.houses[e]; r = np.hypot(q[..., 2] - zc, q[..., 1] - yc); near = np.flatnonzero((q[..., 0].max(1) > .50) & (r.min(1) < .50) & ~gone); go |= (q[..., 0].min(1) > wall - .02) & (r.max(1) < R + .035)
                if len(near): v = np.array([(a / 7, b / 7, 1 - (a + b) / 7) for a in range(8) for b in range(8 - a)]) @ c[near]; v[..., 0] = abs(v[..., 0]); go[near] |= k.least(v.reshape(-1, 3), e).reshape(len(near), -1).min(1) < .006 # (old wheel houses have triangles as long as a hand)
            if (go & ~gone).any(): k.CUT[i, ''] = gone | go; print('  %s: %d triangles go for the tires' % (p['mat'], (go & ~gone).sum()))
        for i in [i for i in k.trim if parts[i]['mat'] not in k.r.get('weave', ())]: # its own carbon and plastic is cut the same way, and goes along in the kit's file under its own name
            p = parts[i]; m = k.CUT.setdefault((i, ''), np.zeros(len(p['idx']), bool)); g = k.keep(p['pos'], False); hit = ((g[p['idx']] <= 0).any(1) | k.moved.get(i, False)) & ~m
            if hit.any(): q = p['pos']; touched = np.isin(lab := islands(q, p['idx']), np.unique(lab[hit])) & ~m; a, b, c = fairing.clip((q, p['nor'], p['idx'][touched]), g); m |= touched; u, j = np.unique(c, return_inverse=True); len(u) and k.WHOLE.append((('car:' if p['mat'] in OWN else '') + p['mat'], a[u], b[u], None, j.reshape(-1, 3)))
        for i in [i for i, p in enumerate(parts) if p['group'] == 'body' and p['mat'] in k.r.get('weave', ())]: # the car's own carbon in the kit's cloth, so that both are one material
            p = parts[i]; m = k.CUT.setdefault((i, ''), np.zeros(len(p['idx']), bool)); a, b, c = fairing.clip((p['pos'], p['nor'], p['idx'][~m]), k.keep(p['pos'], False)); m[:] = True
            for P, N, U, I in cloth(a, b, c): k.WHOLE.append(('carbon', P, N, np.concatenate([U, U], 1), I))
        k.kit = k.M.done(); eyes = k.r.get('eyes') or [(x, gh[1] - .10, z) for x, z in ((-.36, gl[2] + .75), (0, gl[2] + 1.), (.36, gl[2] + .75), (-.36, gh[2] - .5))]; s = fairing.scene(k.whole() + [(p, i) for p, n, i in body]); k.body = []; print('  painted triangles after cutting:', sum(len(i) for *_, i in body))
        for p, n, i in body:
            if len(i): i = i[fairing.seen(s, p, i, eyes, 60 if k.draft else 140)]
            if len(i): u, j = np.unique(i, return_inverse=True); k.body.append((p[u], n[u], j.reshape(-1, 3)))
        for p, n, i in k.body: # a bumper is one skin: where its inside shows through the grille and the intakes it is lined with black
            whole_ = i; i = i[(p[i][..., 2].max(1) < k.z[0] - .12) & (p[i][..., 1].min(1) < .80)]
            if len(i) > 50: i = i[fairing.inner(s, p, n, i, 60 if k.draft else 200)]
            if len(i) > 50: i = i if k.draft else fairing.lighter(p, np.c_[n, 0 * n[:, 0]], i, .20, .05); i = i[stays_under(p, n, i, Skin(p, n, whole_))]; u, j = np.unique(i, return_inverse=True); k.lining.add(len(k.WHOLE)); k.WHOLE.append(('dark', p[u] - n[u] * .0024, -n[u], None, j.reshape(-1, 3)[:, ::-1]))
        for i, p in enumerate(parts): # thin parts right under a hood show through it as rows of specks, and an engine alone is as many triangles as half a kit
            if p['group'] != 'body' or len(p['idx']) < 1500 or i in [k.PI, *k.trim] or mats[p['mat']].get('role') in ('glass', 'lens', 'brake', 'cluster', 'screen'): continue
            m = k.CUT.get((i, ''), np.zeros(len(p['idx']), bool)); c = p['pos'][p['idx']].mean(1); j = np.flatnonzero(~m & ~cabin(c))
            if len(j) > 800: hid = j[~fairing.seen(s, p['pos'], p['idx'][j], eyes, 40 if k.draft else 140, .10, 1)]; m = m.copy(); m[hid] = True; k.CUT[i, ''] = m; len(hid) > 500 and print('  %s: %d triangles nobody sees' % (p['mat'], len(hid)))
        print('  the car\'s own panels: %d triangles, %.0f s' % (sum(len(b[2]) for b in k.body), k.since()))
    def whole(k):
        """Everything that is there to be looked at or to cast shade, but the painted panels, both sides: (points, triangles). Without the maker's badges, whose shade would stay on the paint in pictures without them."""
        out = [(p['pos'], p['idx'][~(k.CUT.get((i, ''), False) | k.CUT.get((i, 'plain'), False))] if (i, '') in k.CUT or (i, 'plain') in k.CUT else p['idx']) for i, p in enumerate(k.parts) if p['group'] in ('body', 'window', 'steering', 'mirror0', 'mirror1', 'mirror2') and i != k.PI and k.head['mats'][p['mat']].get('role') not in ('glass', 'lens')] + [(w[1], w[4]) for w in k.WHOLE]
        return out + [(e['P'] * [s, 1, 1], e['I']) for n, e in k.kit.items() if not (isinstance(n, tuple) and n[1]) for s in (1, -1)] # (a choice, as a wing, may not leave its shade on the car for when it is not there)
    def wheels(k):
        """Simple wheels, for their shade."""
        th = np.linspace(0, 2 * np.pi, 49)[:-1]; a = np.arange(48); b = (a + 1) % 48; T = np.concatenate([np.concatenate([np.stack([a + p, b + p, b + q], 1), np.stack([a + p, b + q, a + q], 1)]) for p, q in ((0, 48), (0, 96), (96, 144), (48, 144))]); out = []
        for t, y, z in zip(k.tire, k.hub, k.z): ring = lambda r, x: np.stack([np.full(48, x), y + r * np.sin(th), z + r * np.cos(th)], 1); a0, b0 = t['x'] + t['width'] / 2, t['x'] - t['width'] / 2; V = np.concatenate([ring(t['R'], a0), ring(t['R'], b0), ring(t['R'] - .085, a0), ring(t['R'] - .085, b0 + .04)]); out += [(V * [s, 1, 1], T) for s in (1, -1)]
        return out

    # ---- out: mirrored, soft shadows baked in
    def write(k, out):
        quick, fine = k.draft, k.fine; u = lambda P, N, I, S, U=None: (lambda i, j: (P[i], N[i], j.reshape(-1, 3), S[i], None if U is None else U[i]))(*np.unique(I, return_inverse=True)); s = fairing.scene(k.whole() + [(p, i) for p, n, i in k.body] + k.wheels()); sky = (lambda P, N: np.ones(len(P))) if quick else (lambda P, N: fairing.light(s, P, N)); thin = not (quick or fine); parts = []
        near = [(e['P'] * [q, 1, 1], e['P'], e['I']) for n, e in k.kit.items() if n in ('paint', 'carbon', 'rubber') for q in (1, -1)]; near = Skin(*fuse(near)[:3]) if near else None; close = lambda P, d: near.near(P, d) < d if near else np.zeros(len(P), bool)
        for P, N, I in k.body:
            big = len(I) > 3000; S = sky(P, N)
            if big and not quick: S = fairing.calm(P, I, S, 14, close(P, .022))
            if big and thin: I = fairing.lighter(P, np.concatenate([N, S[:, None]], 1), I, k.r.get('light', .30), 6.) # (directions weigh heavily here: at the same number of triangles the reflections stray half as far)
            P, N, I, S, _ = u(P, N, I, S); parts.append(dict(P=P, N=N, I=I, S=S))
        o = np.cumsum([0] + [len(p['P']) for p in parts]); parts = [dict(mat='paint', U=None, I=np.concatenate([p['I'] + a for p, a in zip(parts, o)]), **{c: np.concatenate([p[c] for p in parts]) for c in 'PNS'})]
        for n, e in k.kit.items():
            mat, choice = n if isinstance(n, tuple) else (n, ''); P, N, I, U = e['P'], e['N'].copy(), e['I'], np.concatenate([e['U'], e['F']], 1) if mat in ('carbon', 'mesh') else None; N[abs(P[:, 0]) < 1e-6, 0] = 0; N = unit(N); S = sky(P, N) if mat != 'contact' else k.SHADES[choice].reshape(-1)
            if mat in ('paint', 'carbon') and not quick: S = fairing.calm(P, I, S, 2)
            if mat in ('paint', 'carbon', 'metal', 'steel', 'dark') and thin: I = fairing.lighter(P, np.concatenate([N, S[:, None]], 1), I, dict(paint=.6, carbon=.55, metal=.45, steel=.6, dark=.6)[mat], U=None if U is None else U[:, :2])
            P, N, I, S, U = u(P, N, I, S, U); both = lambda v: np.concatenate([v, v * [-1, 1, 1]]); parts.append(dict(mat=mat, set=choice, P=both(P), N=both(N), U=None if U is None else np.concatenate([U[:, :2], U[:, 2:]]), I=np.concatenate([I, I[:, ::-1] + len(P)]), S=np.concatenate([S, S])))
        for w, (mat, P, N, U, I) in enumerate(k.WHOLE): S = sky(P, N); I = fairing.lighter(P, np.concatenate([N, S[:, None]], 1), I, .55 if mat == 'carbon' else .8, U=None if U is None else U[:, :2]) if thin and len(I) > 2000 else I; P, N, I, S, U = u(P, N, I, S, U); parts.append(dict(mat=mat, P=P, N=N, U=None if U is None else U[:, :2], I=I, S=S, lining=w in k.lining))
        sheet_ = k.sheet
        cuts = [(i, c, m) for (i, c), m in k.CUT.items() if m.any()]; R = k.r; head = dict(v=1, id=k.id, name=k.name, car=k.car.id, low=k.drop, paint=sheet_['paint']['mat'], plate=sorted({p['mat'] for p in sheet_['pieces']['plate']}), wear=R.get('wear', {}), tires=k.tire, axles=k.z, choices=sorted({p.get('set') for p in parts} - {'', None}), fine=k.fine, arch=k.arch, opened=k.opened)
        total, size = pack.write(out, parts, cuts, head); print('%s: %d triangles, %.1f MB, %.0f s' % (out, total, size / 1e6, k.since())); tally = {}; [tally.__setitem__(n, tally.get(n, 0) + len(p['I'])) for p in parts for n in [p['mat'] + ((' (%s)' % p['set']) if p.get('set') else '')]]; print('  ', tally); print('   by part:', {n: 2 * v for n, v in k.M.count.items()})
        if quick or fine: return
        far = [] # a light version for cars further off: no bolts, a quarter of the triangles
        for p in parts:
            if p['mat'] in ('bolt', 'washer', 'contact') or p.get('lining'): continue # (the bumper's lining would come out through the coarser panels)
            if p['mat'] == 'dark': on = close(p['P'], .0045); p = {**p, 'I': p['I'][~on[p['I']].all(1)]} # panels need no backs there, and coarser ones would come out through their fronts
            if len(p['I']) == 0: continue
            if p['mat'] not in ('mesh', 'gloss', 'lamp'): I = fairing.lighter(p['P'], np.concatenate([p['N'], p['S'][:, None]], 1), p['I'], .36 if p['mat'] == 'carbon' else .30 if 'set' in p else .18, .25, U=p.get('U')); P, N, I, S, U = u(p['P'], p['N'], I, p['S'], p.get('U')); p = {**p, 'P': P, 'N': N, 'I': I, 'S': S, 'U': U}
            far.append(p)
        total, size = pack.write(out.replace('.bin', '-far.bin'), far, cuts, {**head, 'far': True}); print('   far: %d triangles, %.1f MB, %.0f s' % (total, size / 1e6, k.since()))


def stays_under(P, N, I, skin, deep=.0024):
    """Which triangles of a thinned lining stay below the panel they line, all over: coarse ones came out through a bumper's round corner as black shards."""
    q = P - N * deep; w = np.array([(1, 1, 1), (4, 1, 1), (1, 4, 1), (1, 1, 4), (4, 4, 1), (4, 1, 4), (1, 4, 4)]) / np.array([3, 6, 6, 6, 9, 9, 9])[:, None]; c, n = np.einsum('kj,njd->nkd', w, q[I]).reshape(-1, 3), unit(np.einsum('kj,njd->nkd', w, N[I]).reshape(-1, 3)); return np.isfinite(skin.rays(c, n, .010)[0][:, 0]).reshape(-1, 7).all(1)


def cloth(P, N, I):
    """Threads for carbon the car came with: laid on from the side, from above or from behind, whichever a piece faces most, so that the cloth runs on over the whole of it; only what stands nearly square to that takes another. Pieces: points, directions, cloth in metres, triangles."""
    n = abs(N[I].mean(1)); g = np.linalg.norm(np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]), axis=1); lab = np.unique(islands(P, I), return_inverse=True)[1].ravel(); most = np.stack([np.bincount(lab, g * n[:, i]) for i in range(3)], 1).argmax(1)[lab]; a = np.where(n[np.arange(len(I)), most] > .30, most, n.argmax(1))
    return [(P[u], N[u], P[u][:, c], j.reshape(-1, 3)) for v, c in ((0, [2, 1]), (1, [0, 2]), (2, [0, 1])) if (a == v).any() for u, j in (np.unique(I[a == v], return_inverse=True),)]


def build(r, out, draft=False, fine=False, own=None, only=None):
    """Runs a recipe: r['parts'] is a list of (function, its numbers), in the order they are drawn. own: functions of the kit's own folder, for what is special to its car. only: names of parts to draw, for a quick look."""
    import arch, grow, aero, vents, wing; k = Kit(r, draft, fine); tools = {n: f for m in (arch, grow, aero, vents, wing) for n, f in vars(m).items() if callable(f)} | dict(own or {}); settled = False
    for mat, boxes in r.get('off', []): k.off(mat, boxes)
    k.renew()
    for name, numbers in r['parts']:
        if only and name not in only: continue
        if name not in ('bolted', 'grown', 'swell') and not settled: settled = True; arch.settle_under(k)
        k.M.across = 0; k.M.set = ''; tools[name](k, **numbers)
    if not settled: arch.settle_under(k)
    if out: k.strip(); k.write(out)
    return k


def run(r, folder, own=None):
    """What a kit's own build.py calls: python build.py [out.bin] [--draft] [--fine] [--only wing,splitter]"""
    a = sys.argv[1:]; out = a[0] if a and a[0][0] != '-' else f"{folder}/kit/{r['id']}{'-fine' if '--fine' in a else ''}.bin"; return build(r, out, '--draft' in a, '--fine' in a, own, a[a.index('--only') + 1].split(',') if '--only' in a else None)
