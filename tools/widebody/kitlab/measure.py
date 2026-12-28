"""Measures one of the game's cars and writes its sheet, cars/<id>.json, with a picture to check it by eye, cars/<id>.jpg.
    python measure.py m4 [rx7 ...] | all
Metres, seen from the right side: x out, y up, z back, origin on the ground between the axles, the car at its own ride height. Angles round a wheel: 0 forward, 90 up, 180 back.
What the measuring cannot know or gets wrong is said by hand in cars/fixes.json; those values win, and the sheet lists them under `by hand`."""
import json, re, sys, time
import numpy as np
from scipy import ndimage
from body import *

R3 = lambda v: np.round(np.asarray(v, float), 4).tolist()
rows = lambda *v: [[round(float(a), 4) for a in r] for r in zip(*v) if np.isfinite(r).all()]
NAMES = dict(plate=r'plate|licen|nummer', badge=r'badg|logo|emblem|script|decal|sticker', lamp=r'light|lamp|led\b|signal|fog|drl|lens', exhaust=r'exh|pipe|muffl|paiqi|tailpipe', wing=r'wing|spoiler')


def lines(points, tol, least):
    """Links marks found row by row, [(row, place), ...] with rows evenly spaced, into lines: each goes on to the nearest mark of the next row."""
    open_, done = [], []
    for y in sorted({p[0] for p in points}):
        here = [p for p in points if p[0] == y]; free = here[:]; still = []
        for l in open_:
            near = sorted(free, key=lambda p: abs(p[1] - l[-1][1] - (l[-1][1] - l[-2][1] if len(l) > 1 else 0) * .7)); (l.append(near[0]), free.remove(near[0]), still.append(l)) if near and abs(near[0][1] - l[-1][1]) < tol else done.append(l)
        open_ = still + [[p] for p in free]
    return [l for l in done + open_ if len(l) >= least]


def measure(id):
    head, parts = load(id); H = handling(id); mats = head['mats']; role = lambda p: mats[p['mat']].get('role'); half = H['wheelbase'] / 2; S = dict(car=id, name=H['name'], wheelbase=H['wheelbase'], lock=H['lock']); body = [i for i, p in enumerate(parts) if p['group'] in ('body', 'window')]
    fix = json.load(open(f'{HERE}/cars/fixes.json')).get(id, {})
    pi = [i for i in body if role(parts[i]) == 'paint' and parts[i]['group'] == 'body']; PI = max(pi, key=lambda i: len(parts[i]['idx']))

    # what one sees of the car from outside, and how much of it is which material
    P, N, I, M = fuse([(parts[i]['pos'], parts[i]['nor'], parts[i]['idx']) for i in body]); whole = Skin(P, N, I, np.array(body)[M]); lo, hi = P.min(0), P.max(0); see = np.zeros(len(parts)); from skin import ways
    for d in ways(26, .05): a = unit(np.cross(d, [0, 0, 1.])); b = np.cross(d, a); u, v = np.meshgrid(np.linspace(-2.8, 2.8, 150), np.linspace(-1.6, 1.6, 90)); _, _, m = whole.rays(np.array([0, .6, 0]) + u.reshape(-1, 1) * b + v.reshape(-1, 1) * a + d * 6, -d); np.add.at(see, m[m >= 0], 1)
    see /= see.sum(); trim = [i for i in np.argsort(-see) if see[i] > .008 and i not in pi and role(parts[i]) not in ('glass', 'lens', 'brake', 'mirror') and parts[i]['group'] == 'body']
    p = parts[PI]; q = p['pos'][np.random.default_rng(1).choice(len(p['pos']), min(3000, len(p['pos'])), False)] * [-1, 1, 1]; off = Skin(p['pos'], p['nor'], p['idx']).near(q); S['paint'] = dict(part=PI, mat=p['mat'], tris=len(p['idx']), pieces=len(pieces(p)[0]), seen=round(float(see[PI]), 3), also=[dict(part=i, mat=parts[i]['mat'], seen=round(float(see[i]), 3)) for i in pi if i != PI], apart_mm=dict(half_below=round(1e3 * float(np.median(off)), 2), most_below=round(1e3 * float(np.percentile(off, 95)), 2)))
    S['trim'] = [dict(part=int(i), mat=parts[i]['mat'], seen=round(float(see[i]), 3)) for i in trim[:12]]; S['size'] = dict(low=R3(lo), high=R3(hi)); outer = Skin(*(lambda f: (f[0], f[1], f[2], np.array(pi + trim)[f[3]]))(fuse([(parts[i]['pos'], parts[i]['nor'], parts[i]['idx']) for i in pi + trim])))

    # ---- wheels and their openings
    S['wheels'], S['arches'] = {}, {}; ang = np.arange(-40, 221, 10.); rr = np.arange(.25, .64, .0025)
    for e, (k, end) in enumerate((('F', 'front'), ('R', 'rear'))):
        w = head[end]; z0 = (-half, half)[e]; W = [q for q in parts if q['group'] == 'wheel' + k]; cal = [q for q in parts if q['group'] == 'caliper' + k]; S['wheels'][end] = dict(hub=R3([w['x'], w['radius'], z0]), radius=round(w['radius'], 4), width=round(w['width'], 4))
        A, Rr = np.meshgrid(np.radians(ang), rr, indexing='ij'); X = outer.side(z0 - (Rr * np.cos(A)).ravel(), w['radius'] + (Rr * np.sin(A)).ravel(), .35).reshape(A.shape); edge, lip, face = np.full((3, len(ang)), np.nan)
        for i, x in enumerate(X):
            near = np.where(rr < .56, x, np.nan)
            if not np.isfinite(near).any() or w['radius'] + .3 * np.sin(np.radians(ang[i])) < .1: continue
            top = np.nanpercentile(near, 92); on = np.nan_to_num(x) > top - .075; run = np.convolve(on, np.ones(8), 'valid') >= 8 # (the first place from which the outer skin goes on without a gap)
            if run.any() and top > .75 * w['x'] + .1: j = int(run.argmax()); edge[i] = rr[j]; lip[i] = np.nanmax(x[j:j + 5]); face[i] = x[min(j + 24, len(x) - 1)]
        med = ndimage.median_filter(np.where(np.isfinite(edge), edge, np.nanmedian(edge)), 3, mode='nearest'); edge = np.where(abs(edge - med) > .035, np.nan, edge); ok = np.isfinite(edge) & (ang > 0) & (ang < 180); a = np.radians(ang[ok]); f, u = edge[ok] * np.cos(a), edge[ok] * np.sin(a); c = np.linalg.lstsq(np.stack([2 * f, 2 * u, np.ones(len(f))], 1), f * f + u * u, rcond=None)[0]; rad = float(np.sqrt(c[2] + c[0] ** 2 + c[1] ** 2))
        S['arches'][end] = dict(center=R3([z0 - c[0], w['radius'] + c[1]]), radius=round(rad, 4), off_round_mm=round(1e3 * float(np.sqrt(np.mean((np.hypot(f - c[0], u - c[1]) - rad) ** 2))), 1), edge=rows(ang, edge), lip=rows(ang, lip), above=rows(ang, face))

    # ---- the outline of nose and tail as seen from above, low down (below the lamps) and as a whole, by the direction one looks from the axle's middle
    th = np.radians(np.r_[np.arange(0, 40, 2.), np.arange(40, 91, 2.5)]); ys = np.arange(.05, .80, .01)
    for name, z0, s in (('nose', -half, -1), ('tail', half, 1)):
        T, Y = np.meshgrid(th, ys, indexing='ij'); d = np.stack([np.sin(T), 0 * T, s * np.cos(T)], -1).reshape(-1, 3); hit = outer.rays(np.stack([0 * Y.ravel(), Y.ravel(), 0 * Y.ravel() + z0], 1) + d * 2.4, -d, 1.95)[0]; r = np.linalg.norm(hit[:, [0, 2]] - [0, z0], axis=1).reshape(T.shape); low, tall = np.nanmax(np.where(Y < .38, r, np.nan), 1), np.nanmax(r, 1); gone = np.flatnonzero(np.diff(low) < -.12); low[gone[0] + 1 if len(gone) else len(low):] = np.nan; # (from there on one looks into the wheel house)
        at = lambda r: rows(r * np.sin(th), z0 + s * r * np.cos(th)); under = np.array([ys[k.argmax()] if k.any() else np.nan for k in np.nan_to_num(r) > (low - .10)[:, None]])
        S[name] = dict(low=at(low), whole=at(tall), bottom=[round(float(v), 3) if np.isfinite(v) else None for v in under], heights={'%.2f' % ys[j]: at(r[:, j]) for j in range(5, len(ys), 10)})

    # ---- the car's side between the wheels: how far out it lies at every place, its sill, its gaps, its bends
    zs = np.arange(round(-half + .30, 2), half - .28, .05); yy = np.arange(.06, .92, .005); Z, Y = np.meshgrid(zs, yy, indexing='ij'); X = outer.side(Z, Y, .45).reshape(Z.shape); most = np.nanmax(np.where(Y < .45, X, np.nan), 1); low = np.array([yy[(np.nan_to_num(x) > m - .06).argmax()] for x, m in zip(X, most)]); on = np.array([all(abs(z - a['center'][0]) > a['radius'] + .02 for a in S['arches'].values()) for z in zs]); S['sill'] = dict(z=R3(zs[on]), x=R3(most[on]), bottom=R3(low[on])); S['side'] = dict(z=R3(zs), y=R3(yy[8::10]), x=[[None if not np.isfinite(v) else round(float(v), 4) for v in x[8::10]] for x in X])
    bends = []
    for z, x in zip(zs, X):
        sm = ndimage.gaussian_filter1d(np.where(np.isfinite(x), x, np.nanmedian(x)), 2.); turn = abs(np.gradient(np.degrees(np.arctan(np.gradient(sm, yy)))))
        for j in range(20, len(yy) - 6):
            if turn[j] == turn[max(0, j - 5):j + 6].max() and turn[j] > 1.6 and np.isfinite(x[j - 4:j + 5]).all(): bends.append((round(float(z), 3), float(yy[j])))
    S['character_lines'] = [[[z, round(y, 3)] for z, y in l] for l in sorted(lines(bends, .03, 7), key=len, reverse=True)[:6]]

    # ---- openings to stay clear of: places that lie deeper than everything around them, from the side, from the front and from behind
    S['openings'] = {}
    for face, u, v, o, d in (('side', np.arange(-2.6, 2.7, .01), np.arange(.1, .84, .01), lambda a, b: np.stack([0 * a + 1.6, b, a], 1), [-1., 0, 0]), ('front', np.arange(0, 1.0, .01), np.arange(.08, .85, .01), lambda a, b: np.stack([a, b, 0 * a - 3.2], 1), [0, 0, 1.]), ('back', np.arange(0, 1.0, .01), np.arange(.08, 1.0, .01), lambda a, b: np.stack([a, b, 0 * a + 3.2], 1), [0, 0, -1.])):
        A, B = np.meshgrid(u, v, indexing='ij'); p = whole.rays(o(A.ravel(), B.ravel()), [d], 2.2)[0]; ax = 0 if face == 'side' else 2; D = (p[:, ax] * -d[ax]).reshape(A.shape); far = ~np.isfinite(D); F = np.where(far, np.nanmin(D), D); hole = (ndimage.grey_closing(F, (22, 22)) - F > .035) & (ndimage.grey_closing(F, (22, 22)) - F < .55) & ~far; hole = ndimage.binary_opening(hole, np.ones((2, 2)))
        if face == 'side':
            for e in S['wheels'].values(): hole &= np.hypot(A - e['hub'][2], B - e['hub'][1]) > e['radius'] + .06
        lab, n = ndimage.label(hole); S['openings'][face] = [dict(low=R3([u[a.start], v[b.start]]), high=R3([u[a.stop - 1], v[b.stop - 1]]), deep=round(float((ndimage.grey_closing(F, (22, 22)) - F)[lab == k + 1].max()), 3)) for k, (a, b) in enumerate(ndimage.find_objects(lab)) if (lab == k + 1).sum() > 25 and b.stop < len(v) and (a.stop - a.start) < 100 and (face == 'side' or a.stop < len(u) - 8)]

    fine = np.arange(-half + .25, half - .25, .0015); marks = []
    for y in np.arange(.28, .84, .02):
        x = outer.side(fine, y, .45); b = np.nan_to_num(x); m9 = ndimage.maximum_filter1d(b, 9); around = np.minimum(np.roll(m9, 7), np.roll(m9, -7)); lab, n = ndimage.label(around - b > .0035)
        for k in range(1, n + 1):
            t = np.flatnonzero(lab == k)
            if len(t) <= 12 and not any(b['deep'] > .06 and b['low'][0] - .02 < fine[t[0]] < b['high'][0] + .02 and b['low'][1] - .02 < y < b['high'][1] + .02 for b in S['openings']['side']) and min(np.hypot(fine[t[0]] - w['hub'][2], y - w['hub'][1]) / a['radius'] for w, a in zip(S['wheels'].values(), S['arches'].values())) > 1.12: marks.append((round(float(y), 3), float(fine[t].mean())))
    gaps = lines(marks, .035, 9); S['shut_lines'] = [dict(points=[[round(z, 4), y] for y, z in l]) for l in gaps]; mid = lambda l: np.mean([z for _, z in l]); front, back = [l for l in gaps if -half + .3 < mid(l) < -.25], [l for l in gaps if mid(l) > .15]
    S['door'] = dict(front=[[round(z, 4), y] for y, z in max(front, key=len)] if front else None, rear=[[round(z, 4), y] for y, z in max(back, key=len)] if back else None)

    # ---- pieces with a job: lamps, plate, badges, pipes, a wing of its own
    S['pieces'] = {}
    for job, rule in NAMES.items():
        lit_ = any(role(p) == 'lens' for p in parts) and any(role(p) == 'brake' for p in parts)
        out = []
        for i, p in enumerate(parts):
            if p['group'] != 'body' or not (re.search(rule, p['mat'], re.I) or job == 'lamp' and role(p) in ('lens', 'brake')) or job == 'lamp' and lit_ and role(p) not in ('lens', 'brake'): continue
            T, a, b = pieces(p, True); k = [j for j in range(len(T)) if (job == 'badge' and not re.match('int_', p['mat'], re.I)) or len(T[j]) > 3 and (a[j][2] < -half - .1 or b[j][2] > half - .2) and (job != 'lamp' or a[j][1] > .15 and b[j][1] < 1.2 and (b[j] - a[j]).max() < 1.)]
            if k: a, b = a[k], b[k]; front = a[:, 2] < 0; out += [dict(part=i, mat=p['mat'], low=R3(a[w].min(0)), high=R3(b[w].max(0))) for w in (front, ~front) if w.any()]
        S['pieces'][job] = out
    pipes = [] # round things that stick out low at the back, whatever they are called
    for i in body:
        T, a, b = pieces(parts[i], True); s = b - a; k = (s[:, 0] > .05) & (s[:, 0] < .17) & (s[:, 1] > .05) & (s[:, 1] < .17) & (abs(np.log(s[:, 0] / np.maximum(s[:, 1], 1e-6))) < .35) & (b[:, 2] > hi[2] - .45) & (b[:, 1] < .62) & (s[:, 2] > .02)
        for j in np.flatnonzero(k):
            c = (a[j] + b[j]) / 2; q = parts[i]['pos'][parts[i]['idx'][T[j]]].reshape(-1, 3); r = np.hypot(abs(q[:, 0]) - c[0], q[:, 1] - c[1]); R = max(s[j, :2]) / 2
            t = np.linspace(0, 2 * np.pi, 13)[:-1]; m = whole.rays(np.stack([c[0] + .94 * R * np.cos(t), c[1] + .94 * R * np.sin(t), 0 * t + 3.5], 1), [0, 0, -1.])[2]
            if (r < .6 * R).mean() < .3 and len(T[j]) > 20 and (m == i).mean() > .5: pipes.append((float(c[0]), float(c[1]), float(R), float(b[j][2]), i)) # (and it can be seen from behind)
    seen_ = []
    for c in sorted(pipes, key=lambda c: -c[2]):
        if all(np.hypot(c[0] - o[0], c[1] - o[1]) > .03 for o in seen_): seen_.append(c)
    S['exhausts'] = [dict(x=round(c[0], 4), y=round(c[1], 4), r=round(c[2], 4), end=round(c[3], 4), part=int(c[4])) for c in seen_[:3]]
    xw, zw = np.meshgrid(np.linspace(0, .5, 6), np.arange(half - .1, hi[2] + .05, .01), indexing='ij'); o = np.stack([xw.ravel(), 0 * xw.ravel() + 2.2, zw.ravel()], 1); a = whole.rays(o, [0, -1., 0])[0]; b = whole.rays(np.where(np.isnan(a), 9, a) - [0, .055, 0], [0, -1., 0])[0]; c = whole.rays(np.where(np.isnan(b), 9, b) + [0, .002, 0], [0, 1., 0], .5)[0]; gap = c[:, 1] - b[:, 1]; w = (gap > .05) & (a[:, 1] - c[:, 1] < .10) & (a[:, 1] > .7); y = (b[:, 1] + c[:, 1]) / 2; w &= ~np.isfinite(whole.rays(np.stack([o[:, 0], np.nan_to_num(y), 0 * y + 3.5], 1), [0, 0, -1.], 3.5 - o[:, 2])[0][:, 0]) # (air one can see through from behind)
    w &= abs(y - np.median(y[w])) < .12 if w.any() else w # (one blade, not what else the light falls through)
    S['own_wing'] = dict(low=R3(np.nanmin(c[w], 0)), high=R3(np.nanmax(a[w], 0)), gap=round(float(np.median(gap[w])), 3)) if w.sum() > 40 else None; S['hide'] = sorted({p['group'] for p in parts if p['group'] in ('kit', 'wing')})
    deck = whole.rays(np.stack([np.full(80, .4), np.full(80, 2.2), np.linspace(half - .6, hi[2], 80)], 1), [0, -1., 0])[0]; S['deck'] = rows(deck[:, 2], deck[:, 1]); foot = whole.rays(np.stack([np.repeat([0, .3, .6], 60), np.zeros(180) - .05, np.tile(np.linspace(lo[2], hi[2], 60), 3)], 1), [0, 1., 0])[0]; S['clearance'] = dict(nose=round(float(np.nanmin(np.where(foot[:, 2] < -half, foot[:, 1], np.nan))), 3), middle=round(float(np.nanmin(np.where(abs(foot[:, 2]) < half, foot[:, 1], np.nan))), 3), tail=round(float(np.nanmin(np.where(foot[:, 2] > half, foot[:, 1], np.nan))), 3))
    from view import views; S['views'] = {n: [list(map(lambda x: round(float(x), 3), a)), list(map(lambda x: round(float(x), 3), b)), f] for n, (a, b, f) in views(S).items()}
    def lay_over(a, b): return {**a, **{k: lay_over(a[k], v) if isinstance(v, dict) and isinstance(a.get(k), dict) else v for k, v in b.items()}}
    S = lay_over(S, fix); S['by hand'] = sorted(fix); json.dump(S, open(f'{HERE}/cars/{id}.json', 'w'), separators=(',', ':')); return S, whole, outer


def picture(id, S, whole, outer):
    """The four sides of the car with all that was found drawn on it."""
    import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt; hue = {S['paint']['part']: (.62, .64, .68), **{t['part']: (.40, .55, .70) for t in S['trim']}, **{t['part']: (.72, .66, .55) for t in S['paint']['also']}}; fig = plt.figure(figsize=(19, 12.2), facecolor='#15171a'); g = fig.add_gridspec(2, 3, width_ratios=(2.7, 1.12, 1.12), left=.02, right=.995, top=.97, bottom=.02, wspace=.05, hspace=.06)
    for ax, title, (u0, u1), (v0, v1), o, d in ((fig.add_subplot(g[0, 0]), f"{S['name']}, side", (-2.7, 2.7), (0, 1.75), lambda a, b: np.stack([0 * a + 3, b, a], 1), [-1., 0, 0]), (fig.add_subplot(g[0, 1]), 'front', (-1.12, 1.12), (0, 1.75), lambda a, b: np.stack([a, b, 0 * a - 4], 1), [0, 0, 1.]), (fig.add_subplot(g[0, 2]), 'back', (-1.12, 1.12), (0, 1.75), lambda a, b: np.stack([a, b, 0 * a + 4], 1), [0, 0, -1.]), (fig.add_subplot(g[1, 0]), 'from above', (-2.7, 2.7), (0, 1.75), lambda a, b: np.stack([b, 0 * a + 3, a], 1), [0, -1., 0])):
        w = int((u1 - u0) * 260); h = int((v1 - v0) * 260); A, B = np.meshgrid(np.linspace(u0, u1, w), np.linspace(v0, v1, h)); P, N, M = whole.rays(o(A.ravel(), B.ravel()), [d]); col = np.array([hue.get(m, (.22, .23, .25)) for m in M]); col[M < 0] = (.08, .09, .10); sh = np.where(M >= 0, .35 + .65 * abs(N @ unit(np.array([.5, .62, -.4 if title != 'back' else .6]))), 1); ax.imshow((col * sh[:, None]).reshape(h, w, 3).clip(0, 1), origin='lower', extent=(u0, u1, v0, v1)); ax.set_title(title, color='w', fontsize=11, loc='left'); ax.tick_params(colors='#778', labelsize=7); ax.set_xticks(np.arange(np.ceil(u0 * 5) / 5, u1, .2)); ax.set_yticks(np.arange(0, 1.75, .2)); ax.grid(color='w', alpha=.10, lw=.5); ax.set_ylim(v0, v1); ax.set_xlim(u0, u1); L = lambda q, c, **k: len(q) and ax.plot(*np.array(q).T, color=c, **{'lw': 1.4, **k})
        box = lambda a, b, c, t='': (ax.add_patch(plt.Rectangle(a, b[0] - a[0], b[1] - a[1], fill=False, ec=c, lw=1)), t and ax.text(a[0], b[1] + .01, t, color=c, fontsize=7))
        if 'side' in title:
            for e in ('front', 'rear'): w, a = S['wheels'][e], S['arches'][e]; t = np.radians([r[0] for r in a['edge']]); r = np.array([r[1] for r in a['edge']]); L(np.stack([w['hub'][2] - r * np.cos(t), w['hub'][1] + r * np.sin(t)], 1), '#40e0ff', marker='.', ms=4); t = np.linspace(0, 6.3, 80); L(np.stack([w['hub'][2] + w['radius'] * np.cos(t), w['hub'][1] + w['radius'] * np.sin(t)], 1), '#fff', lw=.7); L(np.stack([a['center'][0] + a['radius'] * np.cos(t), a['center'][1] + a['radius'] * np.sin(t)], 1), '#40e0ff', lw=.5, ls=':')
            for l in S['shut_lines']: L(l['points'], '#7f7', lw=.8)
            for k in ('front', 'rear'): S['door'][k] and L(S['door'][k], '#3f3', lw=2.2)
            for l in S['character_lines']: L(l, '#fa5', lw=1)
            L(np.stack([S['sill']['z'], S['sill']['bottom']], 1), '#f5f'); [box(b['low'], b['high'], '#ff5', '%.0f mm' % (1e3 * b['deep'])) for b in S['openings']['side']]
            for job, c in (('lamp', '#f77'), ('wing', '#8cf')): [box((p['low'][2], p['low'][1]), (p['high'][2], p['high'][1]), c, job) for p in S['pieces'][job]]
            if S['own_wing']: box(S['own_wing']['low'][:0:-1], S['own_wing']['high'][:0:-1], '#8cf', 'its own wing')
        elif 'above' in title: L([(z, x) for x, z in S['nose']['low']], '#40e0ff', marker='.', ms=3); L([(z, x) for x, z in S['nose']['whole']], '#fff', lw=.6); L([(z, x) for x, z in S['tail']['low']], '#40e0ff', marker='.', ms=3); L([(z, x) for x, z in S['tail']['whole']], '#fff', lw=.6); L(np.stack([S['sill']['z'], S['sill']['x']], 1), '#f5f')
        else:
            f = title == 'front'; [box(b['low'], b['high'], '#ff5', '%.0f' % (1e3 * b['deep'])) for b in S['openings']['front' if f else 'back']]
            for job, c in (('lamp', '#f77'), ('plate', '#7f7'), ('badge', '#f5f')): [box(p['low'], p['high'], c, job) for p in S['pieces'][job] if (p['low'][2] < 0) == f]
            if not f:
                for e in S['exhausts']: t = np.linspace(0, 6.3, 50); L(np.stack([e['x'] + e['r'] * np.cos(t), e['y'] + e['r'] * np.sin(t)], 1), '#40e0ff', lw=2)
    ax = fig.add_subplot(g[1, 1:]); ax.axis('off'); a = S['arches']; ax.text(0, 1, '\n'.join([f"wheelbase {S['wheelbase']:.3f}   lock {S['lock']}", *(f"{e}: hub {S['wheels'][e]['hub']}  tire {S['wheels'][e]['radius']:.3f} x {S['wheels'][e]['width']:.3f}\n   opening r {a[e]['radius']:.3f} at {a[e]['center']}, {a[e]['off_round_mm']} mm off round, lip out to {max(r[1] for r in a[e]['lip']):.3f}" for e in ('front', 'rear')), f"clearance {S['clearance']}", f"paint {S['paint']['mat']}: {S['paint']['tris']} triangles, {S['paint']['pieces']} pieces, {S['paint']['seen']:.0%} of what one sees", f"   left and right apart: half below {S['paint']['apart_mm']['half_below']} mm, 95% below {S['paint']['apart_mm']['most_below']} mm", *(f"   also paint: {t['mat']} {t['seen']:.0%}" for t in S['paint']['also']), 'other outside (blue): ' + ', '.join(f"{t['mat']} {t['seen']:.0%}" for t in S['trim'][:7]), f"door gaps: front {'yes' if S['door']['front'] else 'NOT FOUND'}, rear {'yes' if S['door']['rear'] else 'NOT FOUND'}; {len(S['shut_lines'])} in all", f"exhausts {[(e['x'], e['y'], e['r']) for e in S['exhausts']]}", f"plate {sorted({p['mat'] for p in S['pieces']['plate']})}", f"badges {sorted({p['mat'] for p in S['pieces']['badge']})}", f"hides {S['hide']}, its own wing {S['own_wing']}", f"by hand: {S['by hand']}"]), va='top', color='#dde', fontsize=9.5, family='monospace', wrap=True)
    fig.savefig(f'{HERE}/cars/{id}.jpg', dpi=100, facecolor=fig.get_facecolor(), pil_kwargs=dict(quality=88)); plt.close(fig)


if __name__ == '__main__':
    for id in CARS if 'all' in sys.argv else sys.argv[1:]: t = time.time(); r = measure(id); picture(id, *r); print(id, '%.0f s' % (time.time() - t))
