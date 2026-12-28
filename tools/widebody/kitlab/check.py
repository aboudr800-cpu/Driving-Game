"""Looks over a finished kit file as it will be shipped, and says what is wrong and where: everything that took hours by hand.
    python check.py <kit.bin> [report-prefix] [--quick]        -> <prefix>.json with the numbers and <prefix>.jpg with close-ups of the worst places (default: beside the kit's file)
Tests: the car's own paint that is gone with nothing in its place; the way every face looks; insides one can look at (holes); dark parts and mesh that come out through a panel; surfaces that flicker because they lie on each other; hairline cracks; the tires' room over their whole sweep;
left against right; how even the gaps along every seam are; carbon whose threads are stretched; lumps and pinches, as a mirror shows them; triangles and bytes."""
import gzip, json, os, struct, sys, time
import numpy as np
from body import *

SKINS = ('paint', 'carbon', 'gloss', 'metal') # what has to be flawless
LIMITS = dict(near=(360000, 4.0), far=(110000, 1.2)) # triangles, megabytes: a little above the finished M4 kit


def read(path):
    """A kit's file as arrays: its header, and for every part P, N, S (how much sky it sees), I and U; cut: {(part of the car, choice): which of its triangles come off}."""
    b = gzip.open(path).read(); n = struct.unpack('<I', b[:4])[0]; h = json.loads(b[4:4 + n]); o = 4 + n; f = lambda t, at, c: np.frombuffer(b, t, c, o + at)
    for p in h['parts']:
        v = p['verts']; q = f('<u2', p['pos'], v * 4).reshape(-1, 4).astype(float); p['P'] = np.array(p['lo']) + q[:, :3] / 65535 * np.array(p['size']); p['S'] = q[:, 3] / 65535; x, y = (f('<i2', p['nor'], v * 2).reshape(-1, 2) / 32767.).T; z = 1 - abs(x) - abs(y); m = z < 0; x, y = np.where(m, (1 - abs(y)) * np.where(x < 0, -1, 1), x), np.where(m, (1 - abs(x)) * np.where(y < 0, -1, 1), y); N = np.stack([x, y, z], 1); p['N'] = N / np.linalg.norm(N, axis=1, keepdims=True); p['I'] = f('<u4' if p['wide'] else '<u2', p['idx'], p['tris'] * 3).reshape(-1, 3).astype(np.int64)
        if 'uv' in p: p['U'] = np.array(p['uvLo']) + f('<u2', p['uv'], v * 2).reshape(-1, 2) / 65535 * np.array(p['uvSize'])
    h['cut'] = {(c['part'], c.get('set', '')): np.unpackbits(f('u1', c['at'], (c['tris'] + 7) // 8), bitorder='little')[:c['tris']].astype(bool) for c in h['cut']}; return h


def spots(P, how, n=8, apart=.05):
    """The worst places of many, no two closer together than `apart`: [(place, how bad), ...]."""
    out = []
    for i in np.argsort(-np.asarray(how)):
        if all(np.linalg.norm(P[i] - q) > apart for q, _ in out): out.append((P[i], float(how[i])))
        if len(out) == n: break
    return out


def scatter(P, N, I, n, seed=1):
    """Points spread evenly over a surface, with the way each faces and its triangle."""
    c = P[I]; a = np.linalg.norm(np.cross(c[:, 1] - c[:, 0], c[:, 2] - c[:, 0]), axis=1); r = np.random.default_rng(seed); t = r.choice(len(I), n, p=a / a.sum()); u, v = np.sqrt(r.random(n)), r.random(n); w = np.stack([1 - u, u * (1 - v), u * v], 1)[..., None]; return (c[t] * w).sum(1), unit((N[I[t]] * w).sum(1)), t


def lumps(P, N, group, reach=.022):
    """How far a mirror picture strays from an even run at points of a surface, in degrees: the way each faces against the straight-line trend of its neighbours within `reach`. Creases, and places that bend by more than 9 degrees over that distance, are meant and give 0."""
    from scipy.spatial import cKDTree; out = np.zeros(len(P))
    for g in np.unique(group):
        k = np.flatnonzero(group == g)
        if len(k) < 60: continue
        p, n = P[k], N[k]; d, j = cKDTree(p).query(p, 25, distance_upper_bound=reach); j = np.minimum(j, len(p) - 1); w = np.isfinite(d) & ((n[j] * n[:, None]).sum(2) > np.cos(np.radians(14))); full = w.sum(1) > 12
        a = unit(np.cross(n, np.where(abs(n[:, 1:2]) < .9, [[0, 1., 0]], [[1., 0, 0]]))); b = np.cross(n, a); e = p[j] - p[:, None]; T = np.stack([np.ones(d.shape), (e * a[:, None]).sum(2) / reach, (e * b[:, None]).sum(2) / reach], 2); W = w[..., None]; M = np.einsum('nki,nkj->nij', T * W, T) + 1e-6 * np.eye(3); c = np.linalg.solve(M, np.einsum('nki,nkj->nij', T * W, n[j])); calm = np.linalg.norm(c[:, 1:], axis=(1, 2)) < .16; r = np.linalg.norm(n[j] - np.einsum('nki,nij->nkj', T, c), axis=2); r = np.degrees(np.sqrt((r ** 2 * w).sum(1) / np.maximum(w.sum(1), 1))); out[k] = np.where(full & calm & (r < 5), r, 0)
    return out


def check(path, quick=False):
    t0 = time.time(); K = read(path); head, parts = load(K['car']); S = json.load(open(f"{HERE}/cars/{K['car']}.json")); R = dict(file=os.path.basename(path), id=K['id'], car=K['car']); found = []; say = lambda kind, at, how, what: found.append(dict(kind=kind, at=[round(float(v), 3) for v in at], how=round(float(how), 2), what=what)); choice = (K.get('choices') or sorted({p['set'] for p in K['parts'] if p.get('set')}) or [''])[-1]
    on = [p for p in K['parts'] if p['mat'] != 'contact' and p.get('set', '') in ('', choice)]; own = [(p['pos'], p['nor'], p['idx'][~K['cut'][i, '']] if (i, '') in K['cut'] else p['idx'], 'car ' + p['mat'], head['mats'][p['mat']].get('role')) for i, p in enumerate(parts) if p['group'] in ('body', 'window')]; M = [(p['P'], p['N'], p['I']) for p in on] + [o[:3] for o in own]; names = [p['mat'] for p in on] + [o[3] for o in own]; kinds = np.array([n in ('paint', 'carbon', 'metal') for n in names]); hid = np.array([n in ('dark', 'mesh') for n in names]); rub, pair = np.array([n == 'rubber' for n in names]), np.array([n.split(':')[-1].removeprefix('car ') for n in names]); P, N, I, which = fuse(M); keep = np.ones(len(I), bool); scene = Skin(P, N, I)

    # ---- faces
    R['triangles'], R['megabytes'] = sum(p['tris'] for p in K['parts']), round(os.path.getsize(path) / 1e6, 2); lim = LIMITS['far' if K.get('far') else 'near']; R['size'] = 'ok' if K.get('fine') or R['triangles'] < lim[0] and R['megabytes'] < lim[1] else 'TOO BIG (limits %d, %.1f MB)' % lim; R['by_material'] = {}
    for p in K['parts']: n = p['mat'] + (' (%s)' % p['set'] if p.get('set') else ''); R['by_material'][n] = R['by_material'].get(n, 0) + p['tris']
    turned = 0
    for p in on:
        c = p['P'][p['I']]; g = np.cross(c[:, 1] - c[:, 0], c[:, 2] - c[:, 0]); a = np.linalg.norm(g, axis=1); bad = ((unit(g) * unit(p['N'][p['I']].sum(1))).sum(1) < -.2) & (a > 1.2e-5); # (smaller ones nobody can see)
        turned += int(bad.sum())
        for q, h in spots(c[bad].mean(1), a[bad] * 5e5, 2) if bad.any() else []: say('turned face', q, h, p['mat'])
    R['turned_faces'] = turned

    # ---- what one sees from all around: rays, and where each goes on to
    from skin import ways; F = unit(np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]])); ns = unit(N[I].sum(1)); F *= np.where((F * ns).sum(1) < 0, -1, 1)[:, None]; sure = (F * ns).sum(1) > .6; mid = np.array([0, .6, (S['size']['low'][2] + S['size']['high'][2]) / 2]); L = (S['size']['high'][2] - S['size']['low'][2]) / 2 + .35; seen_in, through, fight, shown = [], [], [], []
    for d in ways(24 if quick else 60, .0): # from the horizon up
        a = unit(np.cross(d, [0, 0, 1.] if abs(d[2]) < .9 else [1., 0, 0])); b = np.cross(d, a); n = 120 if quick else 220; u, v = np.meshgrid(np.linspace(-L, L, n * 2), np.linspace(-1.3, 1.3, n)); o = mid + u.reshape(-1, 1) * b + v.reshape(-1, 1) * a + d * 6; h = scene.s.run(o.astype(np.float32), np.broadcast_to(-d, o.shape).astype(np.float32), output=True); t = h['primID']; ok = t >= 0; o, t, far = o[ok], t[ok], h['tfar'][ok]; q = o - d * far[:, None]; m = which[t]
        back = kinds[m] & (F[t] @ d < -.12) & sure[t]; shown.append(q[kinds[m]][::9]); seen_in.append(np.c_[q[back], m[back]]); o2 = q - d * 3e-5; h2 = scene.s.run(o2.astype(np.float32), np.broadcast_to(-d, o2.shape).astype(np.float32), np.full(len(o2), .03, np.float32), output=True); t2 = h2['primID']; ok2 = t2 >= 0; m2 = which[np.maximum(t2, 0)]; face = (F[np.maximum(t2, 0)] @ d) > .25
        out = ok2 & hid[m] & kinds[m2] & face & (h2['tfar'] < .025) & (F[t] @ d > .25) & (names_paint := np.isin(m2, np.flatnonzero([n == 'paint' for n in names]))); through.append(np.c_[q[out], m[out], 1e3 * h2['tfar'][out]]); z = ok2 & (m != m2) & (h2['tfar'] < 3e-4) & (m < len(on)) & (abs(F[t] @ d) > .3) & (abs(F[np.maximum(t2, 0)] @ d) > .3) & (kinds[m] | kinds[m2]) & (rub[m] == rub[m2]) & (pair[m] != pair[m2]); fight.append(np.c_[q[z], m[z], m2[z]])
    seen_in, through, fight = (np.concatenate(v) for v in (seen_in, through, fight))
    for kind, v, what in (('inside showing', seen_in, lambda r: 'one looks at the inside of ' + names[int(r[3])]), ('comes through', through, lambda r: '%s stands %.1f mm outside of the paint' % (names[int(r[3])], r[4])), ('flicker', fight, lambda r: '%s and %s lie on each other' % (names[int(r[3])], names[int(r[4])]))):
        R[kind.replace(' ', '_')] = len(v)
        if len(v): from scipy.spatial import cKDTree; near = cKDTree(v[:, :3]).query_ball_point(v[:, :3], .04, return_length=True); [say(kind, q, h, what(v[np.argmin(np.linalg.norm(v[:, :3] - q, axis=1))])) for q, h in spots(v[:, :3], near, 6, .10) if h > 12]

    # ---- paint that is gone: places of the car's own paint one sees on the bare car, and nothing at that height with the kit on
    pi = next(i for i, p in enumerate(parts) if p['group'] == 'body' and p['mat'] == S['paint']['mat']); bare = Skin(*fuse([(p['pos'], p['nor'], p['idx']) for p in parts if p['group'] in ('body', 'window')])[:3]); q, n, _ = scatter(parts[pi]['pos'], parts[pi]['nor'], parts[pi]['idx'], 30000 if quick else 90000); first = lambda s, o, d: (lambda h: np.where(h['primID'] >= 0, h['tfar'], 9.))(s.s.run(o.astype(np.float32), d.astype(np.float32), output=True)); gone = []
    for d in [(0, 1., 0), (1, .25, 0), (-1, .25, 0), (0, .3, -1), (0, .3, 1), (1, .5, -1), (-1, .5, -1), (1, .5, 1), (-1, .5, 1)]:
        d = unit(np.array(d, float)); k = (n @ d > .35); o = q[k] + d * 1.5; k_ = np.flatnonzero(k)[abs(first(bare, o, np.broadcast_to(-d, o.shape)) - 1.5) < .002]; o = q[k_] + d * 1.5; deep = first(scene, o, np.broadcast_to(-d, o.shape)) - 1.5; m = deep * (n[k_] @ d) > .014; gone.append(np.c_[q[k_][m], deep[m]]) # (first hits deeper than 14 mm below where the paint was; what a new part covers lies above it)
    v = np.concatenate(gone); meant = np.zeros(len(v), bool)
    for e, name in enumerate(('front', 'rear')): up, R_ = (K.get('arch') or [None, None])[e] or (0., S['arches'][name]['radius'] + .05); meant |= (abs(v[:, 0]) > .5) & (np.hypot(v[:, 2] - S['wheels'][name]['hub'][2], v[:, 1] - S['wheels'][name]['radius'] - up) < R_ + .012) # (the old arches' lips, inside the new openings)
    for lo, hi in K.get('opened', []): meant |= ((np.c_[abs(v[:, 0]), v[:, 1:3]] > lo) & (np.c_[abs(v[:, 0]), v[:, 1:3]] < hi)).all(1)
    v = v[~meant]; area = np.linalg.norm(np.cross(*(lambda c: (c[:, 1] - c[:, 0], c[:, 2] - c[:, 0]))(parts[pi]['pos'][parts[pi]['idx']])), axis=1).sum() / 2 / len(q); R['paint_gone_cm2'] = round(1e4 * area * len(np.unique(np.round(v[:, :3], 5), axis=0)))
    if len(v): from scipy.spatial import cKDTree; u = v[np.unique(np.round(v[:, :3], 5), axis=0, return_index=True)[1]]; near = cKDTree(u[:, :3]).query_ball_point(u[:, :3], .06, return_length=True); [say('paint gone', p, 1e4 * area * h, 'about %.0f cm2 of the car\'s paint is gone here and nothing covers the place' % (1e4 * area * h)) for p, h in spots(u[:, :3], near, 6, .15) if 1e4 * area * h > 8]

    # ---- the cloth: a metre of carbon has to carry a metre of threads each way, or the weave breaks into light teeth
    v = []
    for p in on:
        if p['mat'] != 'carbon' or p.get('U') is None: continue
        c, u = p['P'][p['I']], p['U'][p['I']]; a, b = c[:, 1] - c[:, 0], c[:, 2] - c[:, 0]; g = np.linalg.norm(np.cross(a, b), axis=1) / 2; ok = g > 1.5e-7; e1 = unit(a); e2 = b - e1 * (b * e1).sum(1, keepdims=True); e2 = unit(e2); X = np.stack([np.stack([(a * e1).sum(1), 0 * g], 1), np.stack([(b * e1).sum(1), (b * e2).sum(1)], 1)], 1)[ok]; s = np.linalg.svd(np.linalg.solve(X, np.stack([u[:, 1] - u[:, 0], u[:, 2] - u[:, 0]], 1)[ok]), compute_uv=False); bad = (s[:, 1] < .4) | (s[:, 0] > 2.5); v.append(np.c_[c[ok][bad].mean(1), g[ok][bad]])
    v = np.concatenate(v) if v else np.zeros((0, 4)); R['cloth_torn_cm2'] = round(1e4 * v[:, 3].sum(), 1)
    if len(v): from scipy.spatial import cKDTree; near = np.array([1e4 * v[j, 3].sum() for j in cKDTree(v[:, :3]).query_ball_point(v[:, :3], .05)]); [say('cloth torn', p, h, 'the weave is stretched or squeezed over %.1f cm2' % h) for p, h in spots(v[:, :3], near, 4, .15) if h > 2.5]

    # ---- cracks: borders of one skin that almost meet
    crack = 0
    for p in on:
        if p['mat'] not in ('paint', 'carbon'): continue
        e = np.concatenate([p['I'][:, [0, 1]], p['I'][:, [1, 2]], p['I'][:, [2, 0]]]); _, w = np.unique(np.round(p['P'] / 2e-6).astype(np.int64), axis=0, return_inverse=True); w = w.ravel(); s = np.sort(w[e], 1); _, i, c = np.unique(s, axis=0, return_index=True, return_counts=True); from scipy.spatial import cKDTree; v = p['P'][np.unique(e[i[c == 1]])]; d = cKDTree(v).query(v, 4, distance_upper_bound=2.5e-4)[0]; bad = ((d > 2e-5) & np.isfinite(d)).any(1); crack += int(bad.sum())
        for q, h in spots(v[bad], np.ones(bad.sum()), 2, .2) if bad.sum() > 40 else []: crack > 600 and say('crack', q, bad.sum(), 'borders of %s a hair apart' % p['mat'])
    R['crack_points'] = crack

    # ---- the tires
    if K.get('tires'):
        from shapes import tire_room; R['tire_room_mm'] = {}
        for end, name in enumerate(('front', 'rear')):
            T, z, hub = K['tires'][end], K['axles'][end], K['tires'][end]['R'] + K['low']; lock = S['lock']; cases = {'standing': [(0, 0, 0)], '25 mm up': [(0, .025, 0)], 'stock height': [(0, 0, K['low'])]} | ({} if end else {'lock to lock': [(a, 0, 0) for a in np.linspace(-lock, lock, 25)], '25 mm up, half a turn of the wheel': [(a, .025, 0) for a in (-.15, .15)]}); row = {}
            q, w = [], []
            for i, (p, n, t) in enumerate(M):
                c = p[t]; k = (c[..., 0].max(1) > .5) & (np.hypot(c[..., 1] - hub, c[..., 2] - z).min(1) < .5)
                if k.any(): v = scatter(p, n, t[k], min(60000, max(400, int(k.sum() * 6))))[0]; v = np.concatenate([v, c[k].reshape(-1, 3)]); v = v[v[:, 0] > .5]; q.append(v); w.append(np.full(len(v), i))
            q, w = np.concatenate(q), np.concatenate(w); near = tire_room(T | dict(R=T['R'] + .04, width=T['width'] + .08), z, hub, q) < .22; q, w = q[near], w[near]
            touch = {}
            for case, states in cases.items():
                v = np.min([tire_room(T, z, hub, q, *s) for s in states], 0); row[case] = round(1e3 * float(v.min()), 1)
                for i in np.unique(w[v < -.001]): m = np.flatnonzero(w == i); j = m[v[m].argmin()]; touch[i] = max(touch.get(i, (0,)), (-1e3 * float(v[j]), case, tuple(q[j])))
            R['tire_room_mm'][name] = row; [say('tire touches', p, h, '%s, %s: %.0f mm into %s' % (name, case, h, names[i])) for i, (h, case, p) in sorted(touch.items(), key=lambda t: -t[1][0])]

    # ---- left against right
    skins = [(p['P'], p['N'], p['I']) for p in on if p['mat'] in SKINS]; A = Skin(*fuse(skins)[:3]); q = np.concatenate(shown); q = q[np.random.default_rng(3).choice(len(q), min(len(q), 1500 if quick else 4000), False)]; d = A.near(q * [-1, 1, 1], .03); R['left_right_mm'] = dict(half=round(1e3 * float(np.median(d)), 2), most=round(1e3 * float(np.percentile(d, 99)), 2))
    for p, h in spots(q, d, 2, .3): h > .004 and say('uneven sides', p, 1e3 * h, 'left and right differ by %s mm' % ('more than 30' if h > .03 else '%.1f' % (1e3 * h)))

    # ---- seams: for every pair of panels that run along each other, how wide the gap is at every place
    from scipy.spatial import cKDTree; comps = []
    for p in on:
        if p['mat'] not in ('paint', 'carbon') or p.get('set'): continue
        lab = np.unique(islands(p['P'], p['I'], 5e-5), return_inverse=True)[1]; c = p['P'][p['I']]; size = np.bincount(lab, np.linalg.norm(np.cross(c[:, 1] - c[:, 0], c[:, 2] - c[:, 0]), axis=1) / 2)
        for g in np.flatnonzero(size > .012):
            t = p['I'][lab == g]
            if p['P'][t][..., 0].mean() < -.02: continue # (the right side, and what crosses the middle)
            v, _, _ = scatter(p['P'], p['N'], t, int(min(40000, 1500 + size[g] * 40000))); e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]); w = np.unique(np.round(p['P'] / 5e-5).astype(np.int64), axis=0, return_inverse=True)[1].ravel(); _, i, c_ = np.unique(np.sort(w[e], 1), axis=0, return_index=True, return_counts=True); e = p['P'][e[i[c_ == 1]]]; comps.append((p['mat'], np.concatenate([v, p['P'][np.unique(t)]]), cKDTree(np.concatenate([e[:, 0] * (1 - u) + e[:, 1] * u for u in (0, .33, .67)])) if len(e) else None))
    R['seams'] = []; trees = [cKDTree(c[1]) for c in comps]
    for a in range(len(comps)):
        for b in range(a + 1, len(comps)):
            d, _ = trees[b].query(comps[a][1], distance_upper_bound=.008); k = np.isfinite(d) & (comps[a][1][:, 0] > .02)
            if k.sum() < 60 or 'paint' not in (comps[a][0], comps[b][0]): continue
            q, d = comps[a][1][k], d[k]; rim = np.min([c[2].query(q)[0] if c[2] else np.full(len(q), 9.) for c in (comps[a], comps[b])], 0) < .009; q, d = q[rim], d[rim]
            if len(q) < 40: continue
            cell = np.unique(np.round(q / .03).astype(int), axis=0, return_inverse=True)[1].ravel(); w = np.full(cell.max() + 1, 9.); np.minimum.at(w, cell, d); full = np.bincount(cell) > 3; c = np.array([q[(cell == i) & (d == w[i])][0] for i in np.flatnonzero(full)]); w = w[full]
            if len(w) < 6: continue
            lo, half, hi_ = 1e3 * np.percentile(w, (10, 50, 90)); R['seams'].append(dict(between='%s / %s' % (comps[a][0], comps[b][0]), at=[round(float(v), 2) for v in c.mean(0)], long_m=round(len(w) * .03, 2), gap_mm=[round(float(v), 1) for v in (lo, half, hi_)])); j = int(np.argmax(w))
            if hi_ - lo > 3 and half < 6 and len(w) > 20 and sum(f['kind'] == 'uneven gap' for f in found) < 6: say('uneven gap', c[j], hi_ - lo, 'from %.1f to %.1f mm along %.1f m' % (lo, hi_, len(w) * .03))
    R['seams'].sort(key=lambda s: -s['long_m']); R['seams'] = R['seams'][:14]

    # ---- lumps, on what one sees of the skins
    worst = []; R['lumps_deg'] = {}
    for mat in ('paint', 'carbon'):
        P1, N1, I1, _ = fuse([(p['P'], p['N'], p['I']) for p in on if p['mat'] == mat]); lab = islands(P1, I1, 5e-5); q, n, t = scatter(P1, N1, I1, 40000 if quick else 120000); k = q[:, 0] > 0; q, n, t = q[k], n[k], t[k]; v = lumps(q, n, lab[t]); R['lumps_deg'][mat] = dict(half=round(float(np.median(v)), 2), most=round(float(np.percentile(v, 99)), 2), rough_share=round(float((v > 1.2).mean()), 3)); near = cKDTree(q[v > 1.2]).query_ball_point(q, .03, return_length=True) if (v > 1.2).any() else 0 * v; score = v * np.minimum(near, 30) / 30
        for p, h in spots(q, score, 4, .15): h > .8 and say('lump', p, h, '%s, %.1f degrees off an even run' % (mat, h))
    order = ['paint gone', 'turned face', 'inside showing', 'comes through', 'tire touches', 'uneven sides', 'flicker', 'uneven gap', 'cloth torn', 'lump', 'crack']; found.sort(key=lambda f: (order.index(f['kind']), -f['how'])); R['found'] = found; R['seconds'] = round(time.time() - t0); return R, K, head, parts, choice


def pictures(R, K, head, parts, choice, out, most=15):
    """Close-ups of the worst places, each from where one would look at it, with its number; lumps as a mirror with black and white bands shows them."""
    import view; from PIL import Image, ImageDraw; V = view.View(view.dressed(head, parts, K, choice), ground=K['low']); P, N, I, _ = fuse([(p['P'], p['N'], p['I']) for p in K['parts']]); from scipy.spatial import cKDTree; tree = cKDTree(P); count = {}; pics = []
    for f in R['found']:
        count[f['kind']] = count.get(f['kind'], 0) + 1
        if count[f['kind']] > 4 or len(pics) >= most: continue
        q = np.array(f['at']); n = unit(N[tree.query(q, 12)[1]].mean(0) + [.25 * np.sign(q[0] or 1), .18, 0]); n[1] = max(n[1], .02); eye = q + unit(n) * .75; eye[1] = max(eye[1], K['low'] + .05); im = Image.fromarray(V.shoot(eye, q, 22, 420, 300, mode='zebra' if f['kind'] == 'lump' else 'paint', rays=2)); d = ImageDraw.Draw(im); d.rectangle((0, 0, 420, 16), fill='#000'); d.text((4, 3), f"{len(pics) + 1}. {f['kind']}: {f['what']}"[:70], fill='#fd6'); d.ellipse((198, 138, 222, 162), outline='#fd6'); f['picture'] = len(pics) + 1; pics.append(im)
    if not pics: return
    c = 5; s = Image.new('RGB', (420 * min(c, len(pics)), 300 * ((len(pics) + c - 1) // c))); [s.paste(p, (i % c * 420, i // c * 300)) for i, p in enumerate(pics)]; s.save(out, quality=88)


if __name__ == '__main__':
    a = [v for v in sys.argv[1:] if v[0] != '-']; out = a[1] if len(a) > 1 else a[0].removesuffix('.bin') + '-check'; r = check(a[0], '--quick' in sys.argv); R = r[0]; pictures(*r, out + '.jpg'); json.dump(R, open(out + '.json', 'w'), indent=1)
    print(f"{R['id']} on the {R['car']}: {R['triangles']} triangles, {R['megabytes']} MB, {R['size']}; turned faces {R['turned_faces']}, insides seen {R['inside_showing']}, parts coming through {R['comes_through']}, flicker {R['flicker']}, paint gone {R['paint_gone_cm2']} cm2, cloth torn {R['cloth_torn_cm2']} cm2, crack points {R['crack_points']}"); print('  tires, mm of room:', R.get('tire_room_mm')); print('  left and right:', R['left_right_mm'], ' lumps, degrees:', R['lumps_deg'])
    for s in R['seams'][:8]: print('  seam %-16s %.1f m at %s: %s mm (10%%, half, 90%%)' % (s['between'], s['long_m'], s['at'], s['gap_mm']))
    for f in R['found']: print('  %2s %-15s %-24s %s' % (f.get('picture', ''), f['kind'], f['at'], f['what']))
    print('  %d s' % R['seconds'])
