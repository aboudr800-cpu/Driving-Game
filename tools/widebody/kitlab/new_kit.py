"""Makes the folder of a new kit, with a recipe of plain numbers that already fits the car, and builds a first draft of it.
    python new_kit.py rx7 Tempest --from race [--at folder] [--draft | --no-build]
--from: race (bolted over-fenders, tall wing: the M4 kit's family), long (the car's own fenders grown, low wing, no bolts), or apex (that kit's own recipe, to change by hand).
What comes out is whole but plain: a starting point. The character is made afterwards, by changing the numbers in recipe.py and by the functions in own.py."""
import json, os, re, sys, time
import numpy as np
from scipy.ndimage import gaussian_filter1d, maximum_filter1d
from body import *
from arch import crest, polar
from shapes import *


def propose(id, style='race'):
    """All numbers of a first draft, worked out from the car's sheet and a few rays: {'KIT': ..., 'notes': [...]}. Offsets that make it look right are those of the finished kits."""
    car = Car(id); S = car.sheet; notes = []; drop = .035; r3 = lambda v: round(float(v), 3); r4 = lambda v: round(float(v), 4); p2 = lambda q: [(r3(a), r3(b)) for a, b in q]; race = style == 'race'; own = S['own_wing']
    skin = Skin(*fuse([(p['pos'], p['nor'], p['idx']) for i, p in enumerate(car.parts) if i == S['paint']['part'] or i in [t['part'] for t in S['trim'] if t['seen'] > .02]])[:3]); glass = [p for p in car.parts if car.role(p) == 'glass']; G = Skin(*fuse([(p['pos'], p['nor'], p['idx']) for p in glass])[:3]) if glass else None
    A = [S['arches'][e] for e in ('front', 'rear')]; H = [S['wheels'][e]['hub'] for e in ('front', 'rear')]; Rt = [S['wheels'][e]['radius'] for e in ('front', 'rear')]; stock = [float(np.median([r[1] for r in a['lip'] if 40 <= r[0] <= 140])) for a in A]; Z = [h[2] for h in H]; hub = [r + drop for r in Rt]; add = (.044, .049) if race else (.040, .046); L = [r3(s + a) for s, a in zip(stock, add)]; R = [r4(r + .0205) for r in Rt]; width = [r3(np.clip(Rt[0] * .83, .265, .30))]; width.append(r3(width[0] + .045)); camber = 1.6
    KIT = dict(car=id, stance=dict(drop=drop, line=r3(hub[0] * .69), stand=.0062, flange=.024), tires={e: dict(R=r4(Rt[i]), width=width[i], x=r3(L[i] - .008 - width[i] / 2), pivot=H[i][0], camber=camber) for i, e in enumerate(('front', 'rear'))}); line = KIT['stance']['line']; parts = []
    rim = [int(np.clip(round((r - (.075 if race else .070)) / .0127), 18, 21)) for r in Rt]; KIT['wear'] = dict(size=rim, width=[round((w / .0254 - 1.1) * 2) / 2 for w in width], edge=L, tuck=[.008, .009], camber=[-camber] * 2, flare=list(add), tire='semi', style='apex-fork' if race else 'talon', concave=.8)
    low = min(v for v in S['nose']['bottom'][:14] if v); blade = r3(np.clip(min(low, min(S['sill']['bottom'])) + .010, drop + .045, .113))

    # ---- arches
    door = np.array(S['door']['front']) if S['door']['front'] else None
    boxes = [((o['low'][0] - .012, o['low'][1] - .012), (o['high'][0] + .012, o['high'][1] + .012)) for o in S['openings']['side'] if o['deep'] < .5]; inbox = lambda z, y: np.any([(z > a[0]) & (z < b[0]) & (y > a[1]) & (y < b[1]) for a, b in boxes], 0) if boxes else np.zeros(np.shape(z), bool)
    for e, name in enumerate(('front', 'rear')):
        zc = Z[e]; ed = np.array(A[e]['edge']); t = np.radians(ed[:, 0]); f, u = ed[:, 1] * np.cos(t), ed[:, 1] * np.sin(t) + H[e][1] - hub[e]; a = np.degrees(np.arctan2(u, f)); a = np.where(a < -90, a + 360, a); hole = lambda d: np.interp(d, a[a.argsort()], np.hypot(f, u)[a.argsort()])
        if not race:
            reach = [(-40, .42), (8, .42), (30, .28), (55, .24), (80, .26), (110, .32), (150, .40), (220, .46)] if e == 0 else [(-40, .70), (0, .66), (20, .62), (45, .60), (75, .52), (100, .46), (120, .36), (160, .40), (220, .42)]; end_ = abs(S['nose' if e == 0 else 'tail']['low'][0][1] - zc)
            parts.append(('grown', dict(end=e, R=R[e], wide=[(-40, add[e]), (220, r3(add[e] + .002))], reach=[(d, r3(min(v, end_ * .85))) for d, v in reach]))); continue
        yy = np.arange(hub[e] + .20, hub[e] + .62, .004); firm = lambda x: (np.nan_to_num(x) > stock[e] - .18) & (np.nan_to_num(np.roll(x, 5) - x, nan=9.) < .020 * 2.0) | (np.nan_to_num(x) > stock[e] - .03); over_ = [yy[np.flatnonzero(firm(skin.side(0 * yy + zc + dz, yy, .3)))[-1]] for dz in (-.06, 0, .06)]; high = min(over_) - hub[e]; room = r4(np.clip(high - .062 - R[e], -.045, .0045 if e == 0 else 0)) # a low fender has no height for a full arch: then the opening runs flatter over the top and covers a little of the tire, as the car's own does
        if room < -.020: t_ = KIT['tires'][name]; t_['width'] = r3(t_['width'] - .010); t_['x'] = r3(L[e] - .018 - t_['width'] / 2); KIT['wear']['tuck'][e] = .018; KIT['wear']['width'][e] -= .5 # and the wheel stands a little further in
        if room < -.003: notes.append(f'{name} over-fender: the fender is low, so its opening runs {-1e3 * room:.0f} mm flatter over the top')
        for narrow in ((1., .85, .7) if room > -.003 else (.75, .65)): # the panel's face gets narrower where a fender is too low for it
            c, b = crest(R[e], narrow, sag=max(0., -room)); Cl = smooth_poly([(zc - x, hub[e] + y) for x, y in c], b, soft=.03); deg = np.array([-90, -10, 10, 32, 50, 65, 80, 90, 100, 115, 130, 145, 160, 175, 190, 270.]); rC = polar(Cl, np.array([zc, hub[e] - .005]), np.radians(np.clip(deg, -35, 215))); base = np.interp(deg, *np.array([(-90, .066), (10, .064), (50, .046), (80, .038), (100, .041), (120, .052), (145, .066), (170, .080), (190, .084), (270, .086)] if e == 0 else [(-90, .16), (-10, .14), (8, .115), (32, .082), (58, .062), (90, .058), (118, .060), (140, .074), (165, .094), (182, .100), (270, .100)]).T); w = np.maximum(base, hole(deg) + .024 - rC)
            rr = np.arange(R[e], .72, .004); most = []
            for d, r0 in zip(deg, rC): # how far out the car's side still goes on in that direction, before it turns over into a hood, or ends
                if not 5 <= d <= 175: most.append(9.); continue
                x = skin.side(zc - rr * np.cos(np.radians(d)), hub[e] - .005 + rr * np.sin(np.radians(d)), stock[e] - .22); ok = firm(x) & ~inbox(zc - rr * np.cos(np.radians(d)), hub[e] - .005 + rr * np.sin(np.radians(d))) | (rr < hole(d) + .012); most.append(rr[np.argmin(ok)] - .006 if not ok.all() else 9.)
            most = np.array(most) - rC; tight = np.flatnonzero(most < np.maximum(.032, hole(deg) + .020 - rC))
            if len(tight) == 0: break
        if len(tight): notes.append(f'{name} over-fender: the fender is hardly high enough for a flange at {[int(d) for d in deg[tight]]} degrees; look at arch_{name} there, and lower the crest or lift that stretch free')
        w = np.clip(w, .034, np.maximum(most, .034)); far = 1.
        if e == 0 and door is not None:
            for i, d in enumerate(deg):
                if 95 < d < 200: s, c_ = np.sin(np.radians(d)), np.cos(np.radians(d)); r = rC[i] + w[i]; z_ = np.interp(hub[0] + r * s, *door[door[:, 1].argsort()][:, ::-1].T); lim = (z_ - .014 - zc) / max(-c_, .05) - rC[i]; w[i] = np.clip(w[i], .030, max(lim, .030)); far = min(far, lim)
        g = np.arange(-90, 271, 2.); smooth_ = gaussian_filter1d(-maximum_filter1d(-np.interp(g, deg, w), 9), 4.5, mode='nearest'); w = np.maximum(np.interp(deg, g, smooth_), hole(deg) + .020 - rC) # one calm line, inside of every limit
        q = dict(end=e, R=R[e], crest=c, bends=b, wide=[(int(d), r3(v)) for d, v in zip(deg, w)], room=room, skip=[(tuple(map(r3, a)), tuple(map(r3, b))) for a, b in boxes if zc - .55 < a[0] < zc + .55], foot=(r3(blade + .015), r3(blade + (.015 if e == 0 else .040))), bolts_=(2, 168, 9) if e == 0 else (4, 176, 10), house_floor=r3(blade + (0 if e == 0 else .025)), wall=r3(max(.50, L[e] - width[e] - .16)), floor=(None, r3(line - .02)) if e == 0 else (None, None), inside=(r3(zc + .28), 9) if e == 0 else None)
        q |= dict(crest_x=[r3(L[0] - .014), (.014, 0, 100), (-.004, 150, 215)], lip_x=[r3(L[0] - .016), (.018, 0, 100), (-.003, 150, 215)]) if e == 0 else dict(crest_x=[r3(L[1] - .014), (.012, 10, 95), (-.012, 115, 205)], lip_x=[r3(L[1] - .010), (.012, 10, 95), (-.014, 115, 205)])
        if far < .030 and door is not None: q['split'] = p2(door[::max(1, len(door) // 6)]); q['bolts_'] = (2, 118, 6); notes.append('the front over-fender runs over the door\'s shut line and is cut there: its rear leg moves with the door')
        if e == 0: y0 = hub[0] + .70 * R[0]; q['gills'] = [[(r3(zc + .19 + .030 * i), r3(y)), (r3(zc + .315 + .012 * i), r3(y - .010)), (r3(zc + .325 + .012 * i), r3(y + .002)), (r3(zc + .184 + .030 * i), r3(y + .014))] for i, y in enumerate((y0 + .105, y0 + .078, y0 + .051))]; q['gills'] = [g for g in q['gills'] if all(hole(180 - np.degrees(np.arctan2(v - hub[0], h - zc))) + 0 * v < 9 and R[0] + .030 < np.hypot(h - zc, v - hub[0]) < R[0] + .115 for h, v in g)]
        parts.append(('bolted', q))
    leg = Z[0] - R[0] - .11 if race else Z[0] - R[0] - .02 # where the front fenders' front edge lies

    # ---- nose
    out = lambda k, d: (lambda q, n: q + n * np.broadcast_to(np.asarray(d, float), len(q))[:, None])(*(lambda q: (q, outward(q)[1]))(np.array(S[k]['low']))); N = np.array(S['nose']['low']); tip = N[0, 1]; ahead = .082 if race else .055; q = out('nose', ahead); q = q[(q[:, 1] < leg - .10) & (q[:, 0] < L[0] - .02)]; q = q[np.unique(np.linspace(0, len(q) - 1, 8).astype(int))]; q = np.concatenate([[[-.25, float(np.interp(.25, q[:, 0], q[:, 1]))]], q[q[:, 0] > .12], [[L[0] + .010, leg], [L[0] + .013, Z[0] - R[0] - .001]]]); parts.append(('splitter', dict(line=p2(q), wide=.26, y=blade, up=.100 if race else .060, over=(.42, -.02))))
    front = S['openings']['front']; base = blade + .085 if race else blade + .060; corner_x = float(np.interp(leg, N[:, 1], N[:, 0])); xs = np.linspace(0, corner_x, 12); top = [min([base] + [o['low'][1] - .004 for o in front if o['low'][0] - .03 < x < o['high'][0] + .03]) for x in xs]; top = np.maximum(top, blade + .030); top[-1] = line - .0015; top[-2] = max(top[-2], (top[-1] + top[-3]) / 2) # below the intakes, and up to the shut line at the corner
    f = through(list(zip(xs, top))); th = np.radians(np.linspace(0, 80, 14)); d = np.stack([np.sin(th), 0 * th, -np.cos(th)], 1); y_ = f(np.interp(th, np.arctan2(N[:, 0], -(N[:, 1] - Z[0])), N[:, 0])); hit = skin.rays(np.stack([0 * th, y_ + .010, 0 * th + Z[0]], 1) + d * 2.4, -d, 1.95)[0][:, [0, 2]]; ok = np.isfinite(hit[:, 0]); rN = np.hypot(N[:, 0], N[:, 1] - Z[0]); rh = np.hypot(hit[:, 0], hit[:, 1] - Z[0]); r = np.where(ok & (rh > np.interp(th, np.arctan2(N[:, 0], -(N[:, 1] - Z[0])), rN) - .05), rh, np.interp(th, np.arctan2(N[:, 0], -(N[:, 1] - Z[0])), rN) - .004); r = np.maximum(np.polyval(np.polyfit(th, r, 5), th), r - .006); q = np.stack([(r + .003) * np.sin(th), Z[0] - (r + .003) * np.cos(th)], 1); q = q[q[:, 1] < leg - .03]; e_ = q[-1] + (q[-1] - q[-2]) / np.linalg.norm(q[-1] - q[-2]) * max(.02, leg + .015 - q[-1, 1]); q = np.concatenate([[[-q[1, 0], q[1, 1]]], q[1:], [e_]])
    parts.append(('lip', dict(line=p2(q), top=p2(zip(xs, top)), y0=r3(blade + .002), ease=.03, end=r3(leg + .06))))
    if race: # two dive planes a side, wherever the corner has room for them
        lamps = [p for p in S['pieces']['lamp'] if p['low'][2] < 0]; put = []
        for y in np.arange(line + .055, .60, .02):
            z0, z1 = leg - .33, leg - .045; x = skin.side(np.linspace(z0, z1, 12), np.linspace(y, y + .05, 12), .35); clear = all(o['high'][0] < z0 or o['low'][0] > z1 or o['high'][1] < y - .01 or o['low'][1] > y + .07 for o in S['openings']['side']) and all(p['low'][1] > y + .07 or p['high'][2] < z0 for p in lamps)
            if clear and np.isfinite(x).all() and abs(np.diff(x, 2)).max() < .02 and (not put or y > put[-1] + .085) and len(put) < 2: put.append(float(y))
        for i, y in enumerate(put): parts.append(('canard', dict(z=(r3(leg - .33 + .05 * i), r3(leg - .045)), y=(r3(y), r3(y + .05)), wide=r3(.084 - .012 * i))))
        put or notes.append('no room was found for dive planes')

    # ---- sides
    z0, z1 = Z[0] + R[0] + .018, Z[1] - R[1] - .018; zs = np.linspace(z0, z1, 8); sx = np.interp(zs, S['sill']['z'], S['sill']['x']); x = np.minimum(sx + (.095 if race else .075), min(L) - .025); x[0], x[-1] = L[0] - .002, L[1] + .006; x[1], x[-2] = (x[0] + 2 * x[2]) / 3, (x[-1] + 2 * x[-3]) / 3; parts.append(('skirt', dict(line=p2(zip(zs, x)), wide=.24, y=blade, front=(.018, r3(z0), r3(z0 + .24)), rear=(.108 if race else .060, r3(z1 - .62), r3(z1)))))
    parts.append(('sill', dict(ends=(r3(z0 + (.015 if race else -.020)), r3(z1 - (.045 if race else -.020))), look=tuple(r3(line + v) for v in (0, .010, .020, .030, .038)), rows=((.0055, r4(line + .038)), (.0135, r4(line + .0195)), (.0285, r4(line - .020)), (.020, r4(blade + .4 * (line - .02 - blade))), (-.012, r4(blade + .0045))), cut=r3(line + .006), far=r3(min(S['sill']['x']) - .13))))

    # ---- tail
    T = np.array(S['tail']['low']); end = T[0, 1]; pipes = [p for p in S['exhausts'] if p['y'] - p['r'] < .34]; half, inner, h = .60, .60, .315 if race else .285
    if pipes:
        a, b = min(p['x'] - p['r'] for p in pipes), max(p['x'] + p['r'] for p in pipes)
        if a > .22: half, inner = r3(min(a - .045, .62)), r3(b + .035)
        else: h = r3(max(blade + .09, min(p['y'] - p['r'] for p in pipes) - .025)); notes.append('the exhausts lie in the middle: the diffuser stays below them')
    ez = lambda v, d: float(np.interp(v, T[:, 0], T[:, 1])) + d; back = Z[1] + R[1] + .11 if race else Z[1] + R[1] + .02; q = out('tail', .040); q = q[(q[:, 1] > back + .06) & (q[:, 0] > min(half, inner) - .10)]; q = q[np.unique(np.linspace(0, len(q) - 1, 7).astype(int))][::-1]; q = np.concatenate([[[L[1] - .016, Z[1] + R[1] + .009], [L[1] - .020, back]], q[q[:, 0] < L[1] - .03]]); parts.append(('tray', dict(line=p2(q), wide=.16, y=(r3(blade + .022), (.030, 0, .75)), up=(.0855 if race else .050, (-.085 if race else -.050, .015, .40)), start=half)))
    y_ = line - .010; g = np.linspace(back - .02, ez(inner, 0) + .05, 40); o = np.radians(np.linspace(4, 84, 30)); d = np.stack([np.sin(o), 0 * o, np.cos(o)], 1); hit = skin.rays(np.stack([0 * o, 0 * o + y_, 0 * o + Z[1]], 1) + d * 2.4, -d, 1.95)[0][:, [0, 2]]; hit = hit[np.isfinite(hit[:, 0]) & (hit[:, 0] > inner) & (hit[:, 1] > back - .03)]
    if len(hit) > 5: q = hit[np.unique(np.linspace(0, len(hit) - 1, 8).astype(int))][::-1]; q = q - outward(q)[1] * .004; parts.append(('corner', dict(line=p2(q), top=r3(line - .0015), back=.045, cut=(r3(inner), r3(back - .05)))))
    else: notes.append('no bumper corner was found behind the rear wheels: nothing closes it down to the tray')
    x = np.linspace(0, half, 5); start = end - .62; flat = pipes and half < .55; parts.append(('diffuser', dict(half=half, edge=p2([(v, ez(v, .018)) for v in x]), height=p2([(0, h), (half * .55, h), (half * .85, h - (.02 if flat else .06)), (half, h - (.03 if flat else .11))]), start=p2([(0, start), (half * .6, start), (half, start + .10)]), floor=r3(blade + .004), deep=r3(max(drop + .045, blade - .026)), fins=[r3(half * v) for v in ((.17, .44, .73) if race else (.26, .62))], side=r3(half * .985))))
    if race: parts.append(('rain_light', dict(outline=p2([(-.0265, h - .147), (.0265, h - .147), (.0445, h - .030), (-.0445, h - .030)]), z=r3(ez(0, .012)), slope=.065, cells=4)))
    if blade - .004 > min(low, min(S['sill']['bottom'])): parts.append(('belly', dict(y=r3(blade - .004))))

    # ---- wing
    off = []; X = (.40 if race else .44) * L[1] / 1.076; busy = lambda *_: False
    if own and own['gap'] > .09: # a wing of the car's own goes, if it is a piece of its own (one that lies in the body, as on the 765LT, stays)
        lo, hi = np.array(own['low']) - [0, .03, .06], np.array(own['high']) + [.7, .06, .08]; gone = []
        for i, p in enumerate(car.parts):
            if p['group'] != 'body' or car.role(p) in ('glass',): continue
            _, a, b = pieces(p, True); m = (b[:, 2] < hi[2]) & (a[:, 2] > lo[2] - .1) & (a[:, 1] > lo[1] - .32) & (b[:, 1] > lo[1] + .03) & (b[:, 1] < hi[1]) # (its uprights reach down to the deck)
            if m.any(): bx = {(tuple(np.round(u - .003, 3)), tuple(np.round(v + .003, 3))) for u, v in zip(a[m], b[m])}; gone.append((p['mat'], [(tuple(map(r3, u)), tuple(map(r3, v))) for u, v in sorted(bx)] if len(bx) < 7 else [(tuple(map(r3, a[m].min(0) - .003)), tuple(map(r3, b[m].max(0) + .003)))], ((b - a)[m, 0] > .35).any()))
        if any(g[2] for g in gone): off = [(m, bx) for m, bx, _ in gone]
    free = Skin(*(lambda f: (f[0], f[1], f[2]))(fuse([(p['pos'], p['nor'], p['idx'][np.concatenate([t for t, a, b in zip(*pieces(p, True)) if not (off and any(m == p['mat'] and any((a > np.array(u)).all() and (b < np.array(v)).all() for u, v in bx) for m, bx in off))] or [np.zeros(0, int)])]) for i, p in enumerate(car.parts) if i == S['paint']['part'] or i in [t['part'] for t in S['trim'] if t['seen'] > .02]])))
    if off: gx, gz = np.meshgrid(np.linspace(0, L[1], 40), np.linspace(own['low'][2], own['high'][2], 20)); y = free.rays(np.stack([gx.ravel(), 0 * gx.ravel() + 2.2, gz.ravel()], 1), [0, -1., 0])[0][:, 1]; (np.nan_to_num(y) > own['low'][1] - .02).sum() > 2 and notes.append('uprights of the car\'s own wing are one piece with its tail and still stand there: cut them in own.py')
    best = None
    for z in np.arange(end - .70, end - .13, .01): # the smoothest place on the deck for a foot, clear of the glass
        gx, gz = np.meshgrid(np.linspace(X - .05, X + .05, 5), np.linspace(z, z + .186, 9), indexing='ij'); o = np.stack([gx.ravel(), 0 * gx.ravel() + 2.2, gz.ravel()], 1); y = free.rays(o, [0, -1., 0])[0][:, 1]; g = G.rays(o, [0, -1., 0])[0][:, 1] if G else y * np.nan
        if np.isnan(y).any() or (np.nan_to_num(g) > y - .004).any(): continue
        Q = np.stack([np.ones(45), gx.ravel() - X, gz.ravel() - z, (gx.ravel() - X) ** 2, (gz.ravel() - z) ** 2], 1); c = np.linalg.lstsq(Q, y, rcond=None)[0]; e = abs(y - Q @ c).max() + .02 * abs(c[2]) + .015 * abs(z - (end - .56)); best = min(best, (e, float(z), float(y.mean()))) if best else (e, float(z), float(y.mean()))
    if own and not off: notes.append('the car\'s own wing is part of a larger piece and stays; no new one is set on top of it (take it off by hand with `off` or a cut, then add wing, endplates and necks)')
    elif best is None: notes.append('no place on the deck for a wing\'s feet was found')
    elif race:
        _, zf, yd = best; dz, dy = end - .37 - 2.150, yd + .270 - 1.262; push = zf - 1.962 - dz; m = lambda q: [(r3(a + dz + push * np.clip((1.24 - b) / .22, 0, 1)), r3(b + dy)) for a, b in q]; halfw = r3(.88 * stock[1]); lead, hw = r3(2.150 + dz), r3(1.262 + dy)
        parts.append(('wing', dict(half=halfw, chord=[.285, (-.030, .35, 1)], angle=[9, (-3.5, .30, .75)], lead=[lead, (.018, 0, 1.3)], height=[hw, (.012, .25, .8)]))); parts.append(('endplates', dict(outline=p2([(a + dz, b + dy) for a, b in [(2.118, 1.196), (2.170, 1.158), (2.330, 1.132), (2.452, 1.142), (2.488, 1.236), (2.494, 1.360), (2.300, 1.318), (2.132, 1.292), (2.106, 1.248)]]), bow=(r3(1.2 + dy), .07, .010), bolts_=p2([(2.20 + dz, 1.262 + dy), (2.32 + dz, 1.285 + dy)]))))
        parts.append(('necks', dict(x=r3(X), foot=(r3(zf), r3(zf + .186)), under=m([(2.150, 1.075), (2.120, 1.180), (2.108, 1.262), (2.128, 1.318), (2.165, 1.334), (2.192, 1.318)]), hold=tuple(r3(v + dz) for v in (2.206, 2.250, 2.316)), over=m([(2.262, 1.350), (2.180, 1.381), (2.105, 1.366), (2.055, 1.300), (2.045, 1.190)]), eyes=[(m([(2.056, 1.076), (2.100, 1.070), (2.112, 1.094), (2.090, 1.165), (2.074, 1.165)]), .012)], bolts_=[(r3(2.226 + dz), r3(1.335 + dy)), (r3(2.288 + dz), None)])))
    else:
        _, zf, yd = best; y = yd + .165; lead = end - .34; s = r3(.90 * stock[1]); deck = lambda z: float(np.nanmean(free.rays([[X, 2.2, z]], [0, -1., 0])[0][:, 1])); z = lambda v: r3(v + zf - 1.735); u = lambda v: r3(v + lead - 1.985)
        parts.append(('low_wing', dict(path=p2([(-.3, y), (s * .62, y), (s - .030, y - .014), (s, y - .150)]), bends=[.9, .075], lead=r3(lead), stands=(r3(X), [(z(1.740), r3(deck(zf + .005) - .006)), (z(1.915), r3(deck(zf + .180) - .006)), (z(1.985), r3(yd + .048)), (u(2.080), r3(y - .068)), (u(2.135), r3(y - .046)), (u(2.165), None), (u(2.020), None), (u(1.965), r3(y - .061)), (z(1.868), r3(yd + .053))], .045))))
    if not own or off: parts.append(('ducktail', dict(edge=tail_edge(free, end, stock[1]), choice='tail'))) if race and best else None
    if off: KIT['off'] = off
    parts = [p for p in parts if p]; KIT['parts'] = parts; return dict(KIT=KIT, notes=notes)


def tail_edge(skin, end, wide):
    """Where a trunk ends, seen from above: the places a painted tail grows out of."""
    out = []
    for x in np.array([0, .15, .30, .45, .52, .57, .61, .66, .70, .74]) * wide / 1.026: z = np.arange(end - .75, end + .02, .004); y = skin.rays(np.stack([0 * z + x, 0 * z + 2.2, z], 1), [0, -1., 0])[0][:, 1]; y = np.nan_to_num(y); d = np.gradient(y, z); ok = (y > np.max(y) - .20) & (d > -.6); out.append((x, float(z[np.flatnonzero(ok)[-1]]) - .010))
    x, z = np.array(out).T; f = np.polyfit(x ** 2, z, 3); return [(round(float(a), 3), round(float(np.polyval(f, a * a)), 3)) for a in x]


def say(v, deep=1):
    """Numbers as a person would write them down."""
    if isinstance(v, dict): return 'dict(' + ', '.join(f'{k}={say(x, deep + 1)}' for k, x in v.items() if x is not None) + ')'
    if isinstance(v, (list, tuple)): return ('[%s]' if isinstance(v, list) else '(%s,)' if len(v) == 1 else '(%s)') % ', '.join(say(x) for x in v)
    if isinstance(v, (float, np.floating)): return re.sub(r'^(-?)0\.', r'\1.', '%g' % v)
    return repr(int(v) if isinstance(v, np.integer) else v)


HINTS = dict(bolted='wide: how far the flange reaches beyond the crest, by angle (0 forward, 90 up, 180 back); crest_x, lip_x: how far out', grown='wide: how much width, reach: over what length it runs out, by angle', splitter='line: its outer edge from above (out, along)', lip='line: where the wall stands; top: its height by distance from the middle', canard='', skirt='line: (along, out)', sill='rows: its section, (out from the body, height)', tray='', corner='', diffuser='edge, height, start: by distance from the middle', wing='numbers, or [middle, (change, from, to)] along the half span', endplates='outline in side view (along, up)', necks='foot: from, to along the car', ducktail='only shown when the wing is off')


def write(folder, id, name, got):
    k = got['KIT']; os.makedirs(folder, exist_ok=True); lines_ = [f'"""{name}, a kit for the {json.load(open(f"{HERE}/cars/{k["car"]}.json"))["name"]}, in plain numbers: metres, x out from the middle, y up, z back, in the body\'s own heights (the road is at y = drop).', '    python build.py --draft    a quick look            python build.py    the finished files, kit/*.bin', 'The list of parts is drawn from top to bottom. What each number means stands with the function of the same name in ../kitlab (arch.py, grow.py, aero.py, vents.py, wing.py); what is not in the library is a function in own.py."""', 'KIT = dict(id=%r, name=%r, car=%r,' % (id, name, k['car'])] + [f'  {n}={say(k[n])},' for n in ('stance', 'tires', 'wear', 'off') if n in k] + ['  parts=[']
    for n, v in k['parts']: h = HINTS.pop(n, None); h and lines_.append(f'    # {n}: {h}'); s = say(v); lines_.append(f'    ({n!r}, {s}),')
    lines_[-1] = lines_[-1][:-1] + '])'; text = '\n'.join(lines_) + '\n'; open(f'{folder}/recipe.py', 'w').write(text + (('\n# What the tool was not sure about:\n' + '\n'.join('# - ' + n for n in got['notes']) + '\n') if got['notes'] else ''))
    if not os.path.exists(f'{folder}/own.py'): open(f'{folder}/own.py', 'w').write(f'"""What is special to {name}: parts and changes no other kit has. Every function here can be named in recipe.py\'s list of parts: it is given the kit (kitlab/kit.py) and its numbers."""\nimport numpy as np\nfrom shapes import *\n')
    open(f'{folder}/build.py', 'w').write(f'"""Builds {name}: python build.py [out.bin] [--draft] [--fine] [--only wing,splitter]"""\nimport os, sys\nHERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, {os.path.relpath(HERE, folder)!r})]\nimport kit, own, recipe\nkit.run(recipe.KIT, HERE, vars(own))\n')


if __name__ == '__main__':
    a = sys.argv[1:]; get = lambda n, d=None: a[a.index(n) + 1] if n in a else d; car, name, style = a[0], a[1], get('--from', 'race'); id = re.sub(r'[^a-z0-9]+', '-', name.lower()); folder = os.path.abspath(get('--at', os.path.join(HERE, '..', id))); t = time.time()
    if os.path.exists(f'{folder}/recipe.py') and '--again' not in a: sys.exit(f'{folder} has a recipe already (--again writes it anew)')
    if style == 'apex': from recipes.apex import KIT; got = dict(KIT={**KIT, 'car': car}, notes=['copied from the M4 kit: its numbers fit the M4 only'])
    else: got = propose(car, style)
    write(folder, id, name, got); print('%s: %d parts, %.0f s' % (folder, len(got['KIT']['parts']), time.time() - t)); [print('  look at this:', n) for n in got['notes']]
    if '--no-build' not in a: sys.stdout.flush(); os.execv(sys.executable, [sys.executable, f'{folder}/build.py'] + (['--draft'] if '--draft' in a else []))
