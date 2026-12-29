"""The phone one pulls out on foot, in the size of a real one (77.6 x 163 x 8.3 mm), as unreal/Import/Phone/SM_Phone.rmesh: every edge rounded, a metal band, glass that curves into it, three lenses one can look into, buttons, port and speakers.
    python tools/unreal/make_phone.py unreal/Import/Phone        (needs numpy. .rmesh is described in car_parts.py; unreal_phone.py brings it in)
Metres. As it stands: up along z, its right to y, and the screen looks towards -x, at whoever holds it. No maker's name or sign is on it."""
import os, struct, sys, numpy as np
OUT = sys.argv[1]; os.makedirs(OUT, exist_ok=True); W, H, T = 77.6, 163.0, 8.25; N = 288; slots = {}
def outline(inset, w=W, h=H, r=13.5, n=N, bend=2.45):
    """A rectangle whose corners begin to bend early and softly, as they do on a phone; counted to the right from the top. Points and the way out of it."""
    a, b = w / 2 - inset, h / 2 - inset; r = max(r - inset, .15); t = np.linspace(0, np.pi / 2, n // 4 + 1)[:-1]; c, s = np.cos(t) ** (2 / bend), np.sin(t) ** (2 / bend); k = 1.28 if bend > 2 else 1.; q = np.stack([r * k * s, r * k * c], 1); core = np.array([a - r * k, b - r * k]); p = []
    for i, (sx, sy) in enumerate(((1, 1), (1, -1), (-1, -1), (-1, 1))): e = q if i % 2 == 0 else q[::-1]; p.append((e + core) * (sx, sy))
    p = np.concatenate(p); 
    if len(p) != len(np.unique(p.round(6), axis=0)): p += np.arange(len(p))[:, None] * 1e-9
    d = np.roll(p, -1, 0) - np.roll(p, 1, 0); o = np.stack([-d[:, 1], d[:, 0]], 1); o /= np.linalg.norm(o, axis=1, keepdims=True) + 1e-12; o *= np.sign((o * p).sum(1).mean()); return p, o
def add(slot, P, Nn, UV, I): s = slots.setdefault(slot, [[], [], [], [], 0]); s[0].append(P); s[1].append(Nn); s[2].append(UV); s[3].append(I + s[4]); s[4] += len(P)
def rings(slot, prof, at=(0, 0), other=False, **kw):
    """Sweeps a profile [(inset, height)] round an outline, told from the front to the back; other: told the other way."""
    prof = np.array(prof, float); P = []; M = []; d = np.gradient(prof, axis=0); L = 0; U = []
    for k, (i, z) in enumerate(prof):
        p, o = outline(i, **kw); nn = np.array([d[k, 1], d[k, 0]]) ; nn = nn / (np.linalg.norm(nn) + 1e-12); side, front = (nn[0], nn[1]) if other else (-nn[0], -nn[1])
        if k: L += np.hypot(*(prof[k] - prof[k - 1]))
        P.append(np.column_stack([p + at, np.full(len(p), z)])); M.append(np.column_stack([o * side, np.full(len(p), front)])); U.append(np.column_stack([np.arange(len(p)) / len(p) * 20, np.full(len(p), L / 10)]))
    P, M, U = map(np.concatenate, (P, M, U)); n = len(outline(0, **kw)[0]); m = len(prof); a = np.arange(n); I = []
    for k in range(m - 1): q, r = k * n, (k + 1) * n; b = np.roll(a, -1); I += [np.column_stack([q + a, q + b, r + a]), np.column_stack([q + b, r + b, r + a])]
    finish(slot, P, M, U, np.concatenate(I))
def finish(slot, P, M, U, I):
    f = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); good = np.linalg.norm(f, axis=1) > 1e-9; I, f = I[good], f[good]; w = (f * M[I].sum(1)).sum(1) < 0; I = I.copy(); I[w] = I[w][:, ::-1]; add(slot, P, M, U, I)
def cap(slot, inset, z, face=1, at=(0, 0), uv=None, **kw):
    """A flat lid inside an outline, in rings, so that no triangle is a sliver."""
    p, _ = outline(inset, **kw); fs = (1, .94, .8, .55, .25); P = np.concatenate([p * f for f in fs] + [np.zeros((1, 2))]); n = len(p); a = np.arange(n); b = np.roll(a, -1); I = []
    for k in range(len(fs) - 1): q, r = k * n, (k + 1) * n; I += [np.column_stack([q + a, q + b, r + a]), np.column_stack([q + b, r + b, r + a])]
    I.append(np.column_stack([(len(fs) - 1) * n + a, (len(fs) - 1) * n + b, np.full(n, len(P) - 1)])); lo, hi = p.min(0), p.max(0); U = (P - lo) / (hi - lo); U[:, 1] = 1 - U[:, 1]; U = U if uv else P / 20; finish(slot, np.column_stack([P + at, np.full(len(P), z)]), np.tile([0, 0, float(face)], (len(P), 1)), U, np.concatenate(I))
disc = lambda r: dict(w=2 * r, h=2 * r, r=r, n=96, bend=2.)
# ---- the body: glass, a hair of a gap, metal, a gap, glass
arc = lambda c, z, r, a0, a1, m, s=1: [(c - r * np.sin(a), s * (z - r + r * np.cos(a))) for a in np.radians(np.linspace(a0, a1, m))]
F = T / 2; edge = [(2.6, F)] + arc(1.75, F, 1.45, 0, 78, 9); rings('glass', edge); rings('seam', [(edge[-1][0], edge[-1][1]), (edge[-1][0] + .09, edge[-1][1] - .10), (.24, edge[-1][1] - .16)])
z0 = edge[-1][1] - .16; band = [(.24, z0), (.13, z0 - .05), (.05, z0 - .16), (.012, z0 - .32), (0, z0 - .55), (0, z0 - 1.2), (0, 0), (0, -z0 + 1.2), (0, -z0 + .55), (.012, -z0 + .32), (.05, -z0 + .16), (.13, -z0 + .05), (.24, -z0)]; rings('metal', band)
rings('seam', [(.24, -z0), (edge[-1][0] + .09, -edge[-1][1] + .10), (edge[-1][0], -edge[-1][1])]); rings('back', [(i, -z) for i, z in edge[::-1]]); cap('back', 2.6, -F, -1)
BEZEL = 3.35; rings('glass', [(BEZEL, F), (3.0, F), (2.6, F)]); cap('screen', BEZEL, F, uv=True)
# ---- the front camera, seen in the black pill the screen leaves free for it
cap('coat', 0, F + .004, at=(11.2 / 2, H / 2 - BEZEL - 7.6), **disc(1.35))
# ---- the back: a raised plate and three lenses in it. x is mirrored, because it is seen from behind
Q = dict(w=39.5, h=41, r=10.5, n=N, bend=2.45); qx, qy = W / 2 - 23.2, H / 2 - 24.2; rings('back', [(-.9, -F), (-.35, -F - .10), (-.08, -F - .32), (0, -F - .75), (.03, -F - 1.25), (.2, -F - 1.52), (.55, -F - 1.65), (1.1, -F - 1.68)], at=(qx, qy), **Q); cap('back', 1.1, -F - 1.68, -1, at=(qx, qy), **Q)
B = -F - 1.68
for x, y in ((9.4, 9.9), (9.4, -9.9), (-9.6, 0)):
    at = (qx + x, qy + y); r = 8.35; rings('metal', [(-.25, B), (-.06, B - .06), (0, B - .3), (0, B - 1.05), (.07, B - 1.28), (.28, B - 1.42), (.95, B - 1.45), (1.12, B - 1.40), (1.18, B - 1.28)], at=at, **disc(r)); cap('lens', 1.18, B - 1.26, -1, at=at, **disc(r))
    rings('dark', [(1.5, B - .9), (2.1, B - .85), (2.25, B - .3), (3.2, B - .2), (3.35, B + .4), (4.3, B + .5), (4.45, B + 1.2), (5.0, B + 1.3)], at=at, **disc(r)); cap('coat', 5.0, B + 1.25, -1, at=at, **disc(r))
at = (qx - 10.4, qy + 13.0); rings('metal', [(-.1, B), (0, B - .12), (.25, B - .16)], at=at, **disc(3.1)); cap('flash', .25, B - .13, -1, at=at, **disc(3.1)); at = (qx - 10.4, qy - 13.4); cap('dark', 0, B - .02, -1, at=at, **disc(2.9)); cap('dark', 0, B - .02, -1, at=(qx - 15.5, qy - .2), **disc(.55))
# ---- on the band: buttons, port, speakers, and the plastic that lets the aerials out. Built flat, then stood against the side
def stand(build, side, y):
    keep = {k: (len(v[0])) for k, v in slots.items()}; build()
    for k, v in slots.items():
        for j in range(keep.get(k, 0), len(v[0])):
            p, m = v[0][j], v[1][j]; f = (lambda a: np.column_stack([a[:, 2] * side, a[:, 1], a[:, 0] * -side])) if abs(side) == 1 else (lambda a: np.column_stack([a[:, 1], -a[:, 2], a[:, 0]])); q = f(p); q += [W / 2 * side, y, 0] if abs(side) == 1 else [y, -H / 2, 0]; v[0][j] = q; v[1][j] = f(m)
def button(l, tall=.42, w=3.1): b = dict(w=w, h=l, r=w / 2, n=96, bend=2.); rings('seam', [(-.18, .012), (0, .012)], other=True, **b); rings('metal', [(0, -.2), (0, tall - .14), (.05, tall - .04), (.16, tall)], other=True, **b); cap('metal', .16, tall, **b)
for side, y, l, t in ((-1, 49.5, 9.2, .42), (-1, 33.2, 12.6, .42), (-1, 16.8, 12.6, .42), (1, 27.5, 19.5, .42), (1, -21, 19, .03)): stand(lambda: button(l, t), side, y)
def port(): b = dict(w=2.9, h=9.0, r=1.45, n=96, bend=2.); rings('metal', [(-.22, .012), (-.1, .02), (0, .008)], other=True, **b); cap('dark', 0, .008, **b)
stand(port, 2, 0)
for i in range(6): stand(lambda: cap('dark', 0, .012, **disc(.78)), 2, 12.4 + i * 2.75)
for i in range(4): stand(lambda: cap('dark', 0, .012, **disc(.78)), 2, -12.4 - i * 2.75)
stand(lambda: cap('metal', 0, .015, **disc(.7)), 2, 9.0); stand(lambda: cap('metal', 0, .015, **disc(.7)), 2, -9.0)
aerial = dict(w=4.6, h=.85, r=.02, n=16, bend=2.)
for side in (-1, 1):
    for y in (H / 2 - 17.5, -H / 2 + 17.5): stand(lambda: cap('plastic', 0, .009, **aerial), side, y)
# ---- written down, in Unreal's axes
parts = [(k, *(np.concatenate(v[j]) for j in range(4))) for k, v in slots.items()]; turn = lambda a: np.column_stack([-a[:, 2], a[:, 0], a[:, 1]]); Vs, Is, base = [], [], 0; wrong = 0
for k, P, M, U, I in parts:
    p, m = turn(P) / 1000, turn(M); m /= np.maximum(np.linalg.norm(m, axis=1, keepdims=True), 1e-9); f = np.cross(p[I[:, 1]] - p[I[:, 0]], p[I[:, 2]] - p[I[:, 0]]); w = (f * m[I].sum(1)).sum(1) > 0; I = I.copy(); I[w] = I[w][:, ::-1]; Vs.append(np.hstack([p, m, U])); Is.append(I + base); base += len(p)  # Unreal counts corners the other way round
V, I = np.concatenate(Vs).astype('<f4'), np.concatenate(Is).astype('<i4'); assert np.isfinite(V).all(); size = (V[:, :3].max(0) - V[:, :3].min(0)) * 1000
with open(f'{OUT}/SM_Phone.rmesh', 'wb') as f: f.write(b'RMSH' + struct.pack('<2i', len(V), len(parts))); [f.write(k.encode().ljust(64, b'\0') + struct.pack('<i', len(i) * 3)) for (k, *_), i in zip(parts, Is)]; f.write(V.tobytes()); f.write(I.tobytes())
print(f'{len(I)} triangles, {size[1]:.1f} x {size[2]:.1f} x {size[0]:.1f} mm with buttons and lenses:', ', '.join(f'{k} {len(i)}' for (k, *_), i in zip(parts, Is)))
