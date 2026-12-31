"""What the eye sees of the wheels cars come with when they turn fast (Wheels/WheelBlur.h): a strip once round each wheel, unreal/Data/Spins/<car>_<corner>.spin, and the same wheel in two, SM_<car>_still_<corner>.rmesh, which looks the same however far it has turned, and SM_<car>_spokes_<corner>.rmesh, whose place the strip takes, and SM_<car>_fast_<corner>.rmesh, the discs of the brakes with their slots run together. The wheels of the traffic need only the strip, which lies over them. After car_parts.py, prize_cars.py and traffic_parts.py; before unreal_cars.py.
    python tools/unreal/wheel_spins.py [ids of cars | traffic]        (needs numpy, pillow and scipy)"""
import glob, json, os, struct, sys, numpy as np
from concurrent.futures import ProcessPoolExecutor
from PIL import Image
from scipy import ndimage
CARS, CITY, OUT = 'unreal/Import/CarParts', 'unreal/Import/City', 'unreal/Data/Spins'; ROUND, ROWS, SIDE = 512, 64, 860
def rmesh(path):
    b = open(path, 'rb').read(); nv, ns = struct.unpack('<2i', b[4:12]); S = [(b[12 + k * 68:76 + k * 68].rstrip(b'\0').decode(), struct.unpack('<i', b[76 + k * 68:80 + k * 68])[0]) for k in range(ns)]; V = np.frombuffer(b, '<f4', nv * 8, 12 + ns * 68).reshape(-1, 8); I = np.frombuffer(b, '<i4', sum(c for _, c in S), 12 + ns * 68 + nv * 32).reshape(-1, 3); return V, I, S, np.repeat(np.arange(ns), [c // 3 for _, c in S])
def store(path, V, I, S, of):  # only the sections and corners that are left
    keep = [k for k in range(len(S)) if (of == k).any()]; use = np.unique(I); new = np.zeros(len(V), int); new[use] = np.arange(len(use)); T = [new[I[of == k]] for k in keep]
    open(path, 'wb').write(b'RMSH' + struct.pack('<2i', len(use), len(keep)) + b''.join(S[k][0].encode().ljust(64, b'\0') + struct.pack('<i', t.size) for k, t in zip(keep, T)) + V[use].astype('<f4').tobytes() + np.concatenate(T).astype('<i4').tobytes()); return [S[k][0] for k in keep], sum(len(t) for t in T)
lin = lambda s: np.where(s <= .04045, s / 12.92, ((s + .055) / 1.055) ** 2.4); srgb = lambda x: np.where(x <= .0031308, x * 12.92, 1.055 * np.maximum(x, 1e-9) ** (1 / 2.4) - .055); byte = lambda x: (np.clip(x, 0, 1) * 255 + .5).astype('u1'); PICS = {}
def picture(path, uv):
    if path not in PICS: PICS[path] = np.asarray(Image.open(path).convert('RGBA')).astype('f4') / 255
    a = PICS[path]; h, w = a.shape[:2]; return a[(np.floor(uv[:, 1] * h).astype(int)) % h, (np.floor(uv[:, 0] * w).astype(int)) % w]
def points(P, I):  # spots all over every triangle, no further apart than STEP: which triangle, and where in it. In rows from the corner opposite its shortest side, so that long thin ones need no more than others
    e = np.stack([np.linalg.norm(P[I[:, (k + 1) % 3]] - P[I[:, (k + 2) % 3]], axis=1) for k in range(3)], 1); tip = e.argmin(1); long, short = (np.clip(2 ** np.ceil(np.log2(np.maximum(x / STEP, 1))), 1, 2048).astype(int) for x in (e.max(1), e.min(1))); key = (tip * 4 ** 6 + np.log2(long).astype(int) * 64 + np.log2(short).astype(int)); T, L = [], []
    for k in np.unique(key):
        t = np.flatnonzero(key == k); n, m, c = long[t[0]], short[t[0]], tip[t[0]]; v, u = (x.ravel() for x in np.meshgrid((np.arange(n) + .5) / n, (np.arange(m) + .5) / m, indexing='ij')); w = np.zeros((len(v), 3), 'f4'); w[:, c] = 1 - v; w[:, (c + 1) % 3] = v * (1 - u); w[:, (c + 2) % 3] = v * u; T.append(np.repeat(t, len(v))); L.append(np.tile(w, (len(t), 1)))
    T, L = np.concatenate(T), np.concatenate(L); return T, L[:, 0], L[:, 1]
def strip(name, W, N, I, look, metal, reach, out, everything=False):
    """W: places in the wheel's own measure, x to the right as seen from outside, y up, z outwards. look(triangles, a, b): colour, metal and roughness of spots. metal: which triangles are spokes."""
    global STEP; STEP = 2.04 * reach / SIDE * .7; near = (np.hypot(W[I][:, :, 0], W[I][:, :, 1]).min(1) < reach * 1.02 + np.linalg.norm(W[I] - W[np.roll(I, 1, 1)], axis=2).max(1)) & (W[I][:, :, 2].max(1) > (0 if everything else -9)); J = np.flatnonzero(near); full = np.zeros((SIDE * SIDE, 8), 'f4'); Z = np.full(SIDE * SIDE, -9.); is_ = np.zeros(SIDE * SIDE, bool)
    e = np.sort(np.stack([np.linalg.norm(W[I[J, k]] - W[I[J, (k + 1) % 3]], axis=1) for k in range(3)], 1), 1); much = np.cumsum(np.maximum(1, 2 * e[:, 0] / STEP) * np.maximum(1, 2 * e[:, 2] / STEP)) // 1.5e6  # a million and a half spots at once, or it takes gigabytes
    for part in np.unique(much):
        j = J[much == part]; t, a, b = points(W, I[j]); t = j[t]; c = 1 - a - b; q = I[t]; at = W[q[:, 0]] * a[:, None] + W[q[:, 1]] * b[:, None] + W[q[:, 2]] * c[:, None]; px = (at[:, :2] / (2.04 * reach) + .5) * SIDE; ok = ((px >= 0) & (px < SIDE)).all(1); t, a, b, at, px = (z[ok] for z in (t, a, b, at, px)); spot = px[:, 1].astype(int) * SIDE + px[:, 0].astype(int)
        order = np.argsort(at[:, 2], kind='stable'); first = np.full(SIDE * SIDE, -1); first[spot[order]] = order; seen = np.flatnonzero(first >= 0); f = first[seen]; better = at[f, 2] > Z[seen]; seen, f = seen[better], f[better]
        if not len(f): continue
        q = I[t[f]]; Z[seen] = at[f, 2]; is_[seen] = metal[t[f]]; n = N[q[:, 0]] * a[f, None] + N[q[:, 1]] * b[f, None] + N[q[:, 2]] * (1 - a - b)[f, None]; n /= np.linalg.norm(n, axis=1, keepdims=True).clip(1e-6); n *= np.where(n[:, 2:] < 0, -1, 1); C, M, R = look(t[f], a[f], b[f]); full[seen] = np.c_[C, M, R, n]
    th = (np.arange(ROUND * 3) + .5) / (ROUND * 3) * 2 * np.pi; r = .004 + (reach - .004) * (np.arange(ROWS * 2) + .5) / (ROWS * 2); X, Y = (np.clip((f_(th)[None] * r[:, None] / (2.04 * reach) + .5) * SIDE, 0, SIDE - 1).astype(int) for f_ in (np.cos, np.sin)); g = Y * SIDE + X; m = is_[g] | (everything & (Z[g] > -9)); D = full[g] * m[..., None]; nt = D[..., 6] * np.cos(th) - D[..., 5] * np.sin(th); nr = D[..., 5] * np.cos(th) + D[..., 6] * np.sin(th); down = lambda x: x.reshape(ROWS, 2, ROUND, 3).mean((1, 3)); much = down(m.astype('f4'))
    zs, un = np.full(ROWS, np.nan), np.zeros(ROWS)
    for k in range(ROWS):
        mm = m[2 * k:2 * k + 2]
        if mm.any(): zs[k] = np.quantile(Z[g][2 * k:2 * k + 2][mm], 1. if everything else .9); u, v = nt[2 * k:2 * k + 2][mm], nr[2 * k:2 * k + 2][mm]; un[k] = np.sqrt(max(0, (u * u + v * v).mean() - u.mean() ** 2 - v.mean() ** 2))
    if np.isnan(zs).all(): return 0.
    ok = np.flatnonzero(~np.isnan(zs)); zs = np.interp(np.arange(ROWS), ok, zs[ok]); wide = np.pad(zs, 3, 'edge')
    zs = np.max([wide[k:ROWS + k] for k in range(1, 6)], 0) + .003 if everything else np.convolve(wide, np.array([1, 2, 3, 4, 3, 2, 1]) / 16, 'valid')
    col = np.dstack([srgb(np.clip(down(D[..., k]), 0, 1)) for k in range(3)] + [much]); kind = np.dstack([.5 + down(nt) / 2, .5 + down(nr) / 2, down(D[..., 4]), down(D[..., 3])]); os.makedirs(OUT, exist_ok=True)
    open(f'{OUT}/{name}.spin', 'wb').write(b'SPIN' + struct.pack('<2i2f', ROUND, ROWS, .004, reach) + zs.astype('<f4').tobytes() + un.astype('<f4').tobytes() + byte(col).tobytes() + byte(kind).tobytes()); return much.mean()
def ringed(at, name, spots, kind, end):  # a picture where every ring round the axle has one value; spots: (place in the picture, number of the ring)
    src = Image.open(f'{at}/{name}.png').convert('RGBA'); src.thumbnail((1024, 1024)); pic = np.asarray(src).astype('f4') / 255; h, w = pic.shape[:2]; uv, ring = (np.concatenate(x) for x in zip(*spots)); spot = (np.floor(uv[:, 1] * h).astype(int) % h) * w + np.floor(uv[:, 0] * w).astype(int) % w; C = pic.reshape(-1, 4)[spot, :3]; C = lin(C) if kind == 'C' else C; n = np.bincount(ring).clip(1)
    mean = np.stack([np.bincount(ring, C[:, k]) / n for k in range(3)], 1); times = np.bincount(spot, minlength=h * w); new = np.stack([np.bincount(spot, mean[ring, k], h * w) for k in range(3)], 1) / times[:, None].clip(1); new = srgb(new) if kind == 'C' else new; new = np.full_like(new, .5) + [0, 0, .5] if kind == 'N' else new; far, near = ndimage.distance_transform_edt((times == 0).reshape(h, w), return_indices=True)
    out = pic.copy(); out[..., :3] = np.where((far < 3)[..., None], new.reshape(h, w, 3)[near[0], near[1]], pic[..., :3]); Image.fromarray(byte(out)).save(f'{at}/{name[:-2]}{end}_{kind}.png'); return f'{name[:-2]}{end}_{kind}'
def car(cid):
    at = f'{CARS}/{cid}'; info = json.load(open(at + '/parts.json')); info['materials'] = [m for m in info['materials'] if not m['slot'].endswith('_fast')]; mats = {m['slot']: m for m in info['materials']}; parts = [p for p in info['parts'] if not p['name'].startswith(('still_', 'spokes_', 'fast_'))]; said = []; mine, plates = {}, {}
    for corner in ('FL', 'FR', 'RL', 'RR'):
        path = f'{at}/SM_{cid}_wheel_{corner}.rmesh'
        if not os.path.exists(path): return f'{cid}: no wheel {corner}'
        V, I, S, of = rmesh(path); right = corner[1] == 'R'; turn = lambda v: np.stack([v[:, 0], v[:, 2], v[:, 1]], 1) if right else np.stack([-v[:, 0], v[:, 2], -v[:, 1]], 1); W, N = turn(V[:, :3].astype('f8')), turn(V[:, 3:6].astype('f8')); R = np.hypot(W[:, 0], W[:, 1]); tire = np.array([mats[s]['role'] == 'tyre' for s, _ in S])[of]; black = np.array([mats[s]['colour'][0] < .06 and not mats[s]['metal'] for s, _ in S])[of]
        big = R.max(); inner = R[I[tire]].min() if tire.any() else big * .72; rim = min(max(inner, big * .6), big * .82) + .004
        # What looks the same however far the wheel has turned stays: cut into rings a few millimetres across, a lip or a barrel fills them all the way round, a spoke does not.
        global STEP; STEP = .0035; t, a, b = points(W, I); q = I[t]; p = W[q[:, 0]] * a[:, None] + W[q[:, 1]] * b[:, None] + W[q[:, 2]] * (1 - a - b)[:, None]; rr = np.hypot(p[:, 0], p[:, 1]); cell = (rr / .006).astype(int) * 4096 + ((p[:, 2] + 1) / .006).astype(int); u, cell = np.unique(cell, return_inverse=True); slices = 48; hit = np.zeros((len(u), slices), bool); hit[cell, ((np.arctan2(p[:, 1], p[:, 0]) / 2 / np.pi % 1) * slices).astype(int) % slices] = True; full = hit.mean(1)[cell]; ring = np.bincount(t, full, len(I)) / np.bincount(t, minlength=len(I)).clip(1); out_ = np.bincount(t, rr, len(I)) / np.bincount(t, minlength=len(I)).clip(1); poor = np.bincount(t, full < .9, len(I)) / np.bincount(t, minlength=len(I)).clip(1); spoke = ~tire & (poor > .12) & (R[I].max(1) < min(big * .86, rim + .012))
        behind = np.zeros(len(I), bool); clamp = f'{at}/SM_{cid}_caliper_{corner}.rmesh'  # a spoke has to pass in front of the caliper: whatever lies further in where the caliper is belongs to the brake, and is seen through the spokes
        if os.path.exists(clamp):
            Q, QI = rmesh(clamp)[:2]; Q = turn(Q[:, :3].astype('f8')); ct, ca, cb = points(Q, QI); qi = QI[ct]; Q = Q[qi[:, 0]] * ca[:, None] + Q[qi[:, 1]] * cb[:, None] + Q[qi[:, 2]] * (1 - ca - cb)[:, None]; most = np.full(200, -9.); np.maximum.at(most, (np.hypot(Q[:, 0], Q[:, 1]) / .006).astype(int).clip(0, 199), Q[:, 2]); edge = most[(rr / .006).astype(int).clip(0, 199)]; behind = np.bincount(t, p[:, 2] < edge, len(I)) > .5 * np.bincount(t, edge > -9, len(I))  # judged only where the caliper reaches: the long faces of a disc run on to the hub
        behind &= ~np.array([mats[s]['role'] == 'rim' for s, _ in S])[of]; spoke &= ~behind  # a dished wheel can have its face further in than the front of the caliper
        front = np.quantile(p[spoke[t], 2], .9) if spoke.any() else 0; ours = ~tire & ~behind & (R[I].max(1) < min(big * .86, rim + .02)) & (np.bincount(t, p[:, 2], len(I)) / np.bincount(t, minlength=len(I)).clip(1) > front - .045)
        for _ in range(6):  # a lip that a spoke runs into cannot be cut in pieces: whatever lies in the same ring near the front goes with it, and the strip shows all of it
            held = np.bincount(cell, spoke[t], len(u)) > 0; more = ours & (np.bincount(t, held[cell], len(I)) / np.bincount(t, minlength=len(I)).clip(1) > .3) & ~spoke
            if not more.any(): break
            spoke |= more
        reach = max(R[I[spoke]].max() + .0005, .1) if spoke.any() else rim
        def rings(which, into):  # where in its picture every spot of these triangles lies, and in which ring; and which of them are not the same all the way round
            global STEP; STEP = .0011 if corner[1] == 'L' else .003; tt, a2, b2 = points(W, I[which]); tt = which[tt]; i = I[tt]; mix = lambda X: X[i[:, 0]] * a2[:, None] + X[i[:, 1]] * b2[:, None] + X[i[:, 2]] * (1 - a2 - b2)[:, None]; g = mix(W); ring_ = (np.hypot(g[:, 0], g[:, 1]) / .0015).astype(int) * 2 + (g[:, 2] > 0) + (2000 if corner[0] == 'R' else 0); uv = mix(V[:, 6:8].astype('f8'))
            for k, (s, _) in enumerate(S): j = of[tt] == k; j.any() and corner[1] == 'L' and into.setdefault(s, []).append((uv[j], ring_[j]))
        wall = np.flatnonzero(tire & (abs(N[I][:, :, 2]).mean(1) > .55)); has = np.array([bool(mats[s].get('map')) for s, _ in S])[of]; disc = ~tire & ~spoke & has & (abs(N[I][:, :, 2]).mean(1) > .6)
        if len(wall): rings(wall, mine)
        if disc.any(): rings(np.flatnonzero(disc), plates)
        def look(t, a, b):
            C, M, Q = np.zeros((len(t), 3)), np.zeros(len(t)), np.zeros(len(t)); c = 1 - a - b
            for k, (s, _) in enumerate(S):
                j = np.flatnonzero(of[t] == k)
                if not len(j): continue
                m = mats[s]; i = I[t[j]]; uv = V[i[:, 0], 6:8] * a[j, None] + V[i[:, 1], 6:8] * b[j, None] + V[i[:, 2], 6:8] * c[j, None]; C[j] = np.array(m['colour']) * (lin(picture(f"{at}/{m['map']}.png", uv)[:, :3]) if m.get('map') else 1); w = picture(f"{at}/{m['worn']}.png", uv) if m.get('worn') else None; M[j] = m['metal'] * (w[:, 2] if w is not None else 1); Q[j] = m['rough'] * (w[:, 1] if w is not None else 1) * (1 - .35 * m.get('coat', 0))
            return C, M, Q
        metal = spoke | (~tire & (out_ < .06)); much = strip(f'{cid}_{corner}', W, N, I, look, metal, reach, corner)
        if not spoke.any() or much < .1: said.append(f'{corner} has no spokes'); os.path.exists(f'{OUT}/{cid}_{corner}.spin') and os.remove(f'{OUT}/{cid}_{corner}.spin'); continue
        slots, n = store(f'{at}/SM_{cid}_still_{corner}.rmesh', V, I[~spoke & ~disc], S, of[~spoke & ~disc]); parts.append(dict(name='still_' + corner, triangles=n, slots=slots)); slots, n = store(f'{at}/SM_{cid}_spokes_{corner}.rmesh', V, I[spoke | disc], S, of[spoke | disc]); parts.append(dict(name='spokes_' + corner, triangles=n, slots=slots))
        if disc.any(): slots, n = store(f'{at}/SM_{cid}_fast_{corner}.rmesh', V, I[disc], [(s + '_fast', c) for s, c in S], of[disc]); parts.append(dict(name='fast_' + corner, triangles=n, slots=slots))
        said.append(f'{corner} {spoke.sum()} of {len(I)} triangles are spokes, {much * 100:.0f}% metal, to {reach * 1000:.0f} of {big * 1000:.0f} mm')
    for slot, m in list(mats.items()):  # the letters on the tires run into rings as well: the same pictures, with every ring of the wall one colour
        if m['role'] == 'tyre' and m.get('map') and mine.get(slot): m['fast'] = ringed(at, m['map'], mine[slot], 'C', '_fast'); m['fast_normal'] = m.get('normal') and ringed(at, m['normal'], mine[slot], 'N', '_fast')
    for slot in sorted(plates):  # and so do the slots and holes of a brake disc that are only painted on
        m = mats[slot]; new = dict(m, slot=slot + '_fast', map=ringed(at, m['map'], plates[slot], 'C', '_disc'), normal=m.get('normal') and ringed(at, m['normal'], plates[slot], 'N', '_disc'), worn=m.get('worn') and ringed(at, m['worn'], plates[slot], 'M', '_disc')); info['materials'] = [x for x in info['materials'] if x['slot'] != new['slot']] + [new]
    info['parts'] = parts; json.dump(info, open(at + '/parts.json', 'w'), indent=1); return f'{cid}: ' + '; '.join(said)
def axle(name):  # both wheels of an axle; its own picture on them. What is seen from the right is seen from the left as well, the other way round
    V, I, S, of = rmesh(f'{CITY}/{name}.rmesh'); lo, hi = V[:, :3].min(0), V[:, :3].max(0); mid = (lo + hi) / 2; W = np.stack([V[:, 0] - mid[0], V[:, 2] - mid[2], V[:, 1]], 1).astype('f8'); N = np.stack([V[:, 3], V[:, 5], V[:, 4]], 1).astype('f8')
    def look(t, a, b):
        C = np.zeros((len(t), 3)); c = 1 - a - b
        for k, (s, _) in enumerate(S):
            j = np.flatnonzero(of[t] == k); i = I[t[j]]
            if len(j): C[j] = lin(picture(f'{CITY}/T_{s}_C.png', V[i[:, 0], 6:8] * a[j, None] + V[i[:, 1], 6:8] * b[j, None] + V[i[:, 2], 6:8] * c[j, None])[:, :3])
        L = C.mean(1); return C, np.zeros(len(t)), np.where(L > .12, .4, .75)
    return f"{name}: {strip(name, W, N, I, look, np.ones(len(I), bool), (hi[2] - lo[2]) / 2 * .74, 'R', True) * 100:.0f}% covered"
if __name__ == '__main__':
    asked = sys.argv[1:]; cars = [os.path.basename(os.path.dirname(p)) for p in sorted(glob.glob(CARS + '/*/parts.json'))]; cars = [c for c in cars if c in asked or not asked]; axles = [m['file'] for m in json.load(open(CITY + '/cars.json'))['moving'] if m['file'].startswith('SM_Axle_')] if (not asked or 'traffic' in asked) and os.path.exists(CITY + '/cars.json') else []
    with ProcessPoolExecutor(3) as pool: [print(' ', s) for s in list(pool.map(car, cars)) + list(pool.map(axle, axles))]
    print(f'{len(cars)} cars, {len(axles)} axles of the traffic')
