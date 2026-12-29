"""Builds what stands at the forest's stops: every board, log, roof shake and stone a shape of its own with worn edges. Writes .rmesh files (see car_parts.py), the pictures of their surfaces and parts.json.
    python tools/unreal/stop_parts.py unreal/Import/Props unreal/Import/StopParts [name ...]        (after fetch_props.py; needs numpy and pillow)
Lengths are metres in Unreal's own way round: X ahead, Y to the right, Z up, 0 on the ground."""
import json, os, struct, sys, numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
SRC, OUT = sys.argv[1:3]; only = sys.argv[3:]; os.makedirs(OUT, exist_ok=True); V3 = lambda *a: np.array(a, 'f8'); unit = lambda v: v / max(np.linalg.norm(v), 1e-9)
# slot: (scan, metres across and along, where its single planks lie in the picture, turned so that the grain runs along, tint, how grey). Planks are cut out of the scans and laid side by side without their gaps, so that no gap runs across a log.
SKINS = dict(Planks=('weathered_planks', None, ((830, 1008), (360, 560), (1060, 1240)), 0, (1.15, 1.08, 1.), .2), Brown=('weathered_brown_planks', None, ((727, 850), (570, 690), (1510, 1640)), 1, (.95, .82, .72), .1), Deck=('old_planks_02', None, ((350, 600), (660, 910), (955, 1190)), 0, (1.1, 1.05, 1.), 0), Rough=('old_planks_02', None, ((1240, 1500), (660, 910), (1545, 1720)), 0, (1.4, 1.28, 1.14), .3),
    Log=('old_planks_02', None, ((660, 910), (350, 600), (1240, 1500), (955, 1190)), 0, (1.42, 1.34, 1.24), .45), Shakes=('roof_planks', None, ((275, 400), (450, 560), (1140, 1250)), 0, (.62, .66, .72), .72), Tin=('corrugated_iron_02', (2., 2.), None, 0, (1, 1, 1), 0), Rust=('rusty_metal_sheet', (2., 2.), None, 0, (1.12, .66, .42), .35))
spread = lambda k: (1., 1.) if k not in SKINS else SKINS[k][1] or (sum(b - a - 14 for a, b in SKINS[k][2]) / 1024, 2.)

class Kit:
    def __init__(s, seed): s.parts = {}; s.r = np.random.default_rng(seed); s.frames = [(np.eye(3), np.zeros(3))]
    def add(s, slot, P, N, U, T):
        p = s.parts.setdefault(slot, [[], [], [], [], 0]); R, o = s.frames[-1]; p[0].append(np.asarray(P) @ R.T + o); p[1].append(np.asarray(N) @ R.T); p[2].append(np.asarray(U)); p[3].append(np.asarray(T, 'i4') + p[4]); p[4] += len(P)
    def at(s, x=0, y=0, z=0, turn=0):
        """Everything built inside `with` stands here, turned by so many degrees."""
        kit = s
        class In:
            def __enter__(q): a = np.radians(turn); M = np.array([[np.cos(a), -np.sin(a), 0], [np.sin(a), np.cos(a), 0], [0, 0, 1]]); R, o = kit.frames[-1]; kit.frames.append((R @ M, R @ V3(x, y, z) + o))
            def __exit__(q, *a): kit.frames.pop()
        return In()
    def box(s, slot, mid, half, axes=None, worn=.006, rough=0.):
        """A sawn piece: its edges worn round, its grain along its longest side, a little of its own in place and size."""
        A = np.eye(3) if axes is None else np.array(axes, 'f8'); A[1] *= 1 if np.linalg.det(A) > 0 else -1; h = np.asarray(half, 'f8'); w = min(worn, h.min() * .45); P, N, U = [], [], []; long = int(h.argmax()); off = s.r.random(2) * 7; at = {}
        jig = s.r.normal(size=(2, 2, 2, 3)) * rough
        for ax in range(3):
            b, c = [k for k in range(3) if k != ax]
            for sg in (-1, 1):
                n = np.zeros(3); n[ax] = sg
                for i in (-1, 1):
                    for j in (-1, 1):
                        q = np.zeros(3); q[ax] = sg * h[ax]; q[b] = i * (h[b] - w); q[c] = j * (h[c] - w); key = [0] * 3; key[ax], key[b], key[c] = sg, i, j; at[ax, *key] = len(P); q = q + jig[tuple((np.array(key) + 1) // 2)]
                        P.append(q); N.append(n); across = [k for k in (b, c) if k != long]; U.append((q[across[0]] + off[0], q[long] + off[1]) if long != ax else (q[b] + off[0], q[c] + off[1]))
        T = []; SG = [(i, j) for i in (-1, 1) for j in (-1, 1)]
        def quad(a, b, c, d, out):
            pa, pb, pc = (P[k] for k in (a, b, c)); T.extend([(a, b, c), (a, c, d)] if np.dot(np.cross(pb - pa, pc - pa), out) < 0 else [(a, c, b), (a, d, c)])
        for ax in range(3):
            b, c = [k for k in range(3) if k != ax]
            for sg in (-1, 1): k = lambda i, j: at[ax, *[{ax: sg, b: i, c: j}[m] for m in range(3)]]; n = np.zeros(3); n[ax] = sg; quad(k(-1, -1), k(1, -1), k(1, 1), k(-1, 1), n)
            for i, j in SG:  # the worn edge along this side
                k = lambda f, e: at[f, *[{ax: e, b: i, c: j}[m] for m in range(3)]]; n = np.zeros(3); n[b], n[c] = i, j; quad(k(b, -1), k(b, 1), k(c, 1), k(c, -1), n)
        for x in (-1, 1):
            for y in (-1, 1):
                for z in (-1, 1): a, b, c = (at[f, x, y, z] for f in range(3)); T.append((a, b, c) if np.dot(np.cross(P[b] - P[a], P[c] - P[a]), (x, y, z)) < 0 else (a, c, b))
        s.add(slot, np.array(P) @ A + np.asarray(mid), np.array(N) @ A, U, T)
    def beam(s, slot, a, b, wide, high, up=(0, 0, 1), worn=.006, sag=.002):
        """From a to b, wide across and high towards `up`."""
        a, b = np.asarray(a, 'f8') + s.r.normal(size=3) * sag, np.asarray(b, 'f8') + s.r.normal(size=3) * sag; x = unit(b - a); y = np.cross(np.asarray(up, 'f8'), x); y = unit(y if np.linalg.norm(y) > 1e-3 else np.cross((1, 0, 0), x)); s.box(slot, (a + b) / 2, (np.linalg.norm(b - a) / 2, wide / 2, high / 2), (x, y, np.cross(x, y)), worn)
    def log(s, slot, a, b, r0, r1=None, sides=22, knots=.035):
        """A peeled trunk: never quite round nor quite straight, its cut ends flat."""
        r1 = r0 if r1 is None else r1; a, b = np.asarray(a, 'f8'), np.asarray(b, 'f8'); L = np.linalg.norm(b - a); x = unit(b - a); y = unit(np.cross((0, 0, 1) if abs(x[2]) < .9 else (1, 0, 0), x)); z = np.cross(x, y); n = max(3, int(L / .22)); ph = s.r.random(6) * 6.28; P, N, U, T = [], [], [], []; split, s0, s1 = s.r.integers(sides), *np.sort(s.r.uniform(-.2, 1.2, 2)); off = s.r.random(2) * 5
        for i in range(n + 1):
            t = i / n; bow = (np.sin(t * np.pi) * .012 * np.sin(ph[0]) * L * .3) * y + np.sin(t * np.pi) * .012 * np.cos(ph[0]) * L * .3 * z
            for j in range(sides + 1):
                q = 2 * np.pi * (j % sides) / sides; r = (r0 + (r1 - r0) * t) * (1 + knots * (np.sin(2 * q + ph[1] + t * L * .5) + .6 * np.sin(3 * q + ph[2] - t * L * 1.3) + .35 * np.sin(7 * q + ph[3] + t * L * 2.6))); d = np.cos(q) * y + np.sin(q) * z; r *= .86 if j % sides == split and s0 < t < s1 and knots else 1; P.append(a + x * (t * L) + bow + d * r); N.append(d); U.append((j / sides * 2 * np.pi * r0 + off[0], t * L + off[1]))
        for i in range(n):
            for j in range(sides): k = i * (sides + 1) + j; T += [(k, k + sides + 2, k + 1), (k, k + sides + 1, k + sides + 2)]
        for e, sg in ((0, -1), (n, 1)):
            m = len(P); P.append(np.mean(P[e * (sides + 1):e * (sides + 1) + sides], 0)); N.append(x * sg); U.append(off)
            for j in range(sides + 1): q = P[e * (sides + 1) + j]; P.append(q); N.append(x * sg); U.append((off[0] + (q - P[m]) @ y, off[1] + (q - P[m]) @ z))
            for j in range(sides): T.append((m, m + 1 + j, m + 2 + j) if sg < 0 else (m, m + 2 + j, m + 1 + j))
        P, T = np.array(P), np.array(T); f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); wrong = (f * np.array(N)[T[:, 0]]).sum(1) > 0; T[wrong] = T[wrong][:, ::-1]; s.add(slot, P, N, U, T)
    def boards(s, slot, a, b, c, wide, thick, gap=.006, cut=None):
        """Covers the sheet with corners a, a+b, a+c with boards that lie along b, laid side by side along c."""
        a, b, c = (np.asarray(v, 'f8') for v in (a, b, c)); L, W = np.linalg.norm(b), np.linalg.norm(c); x, y = b / L, c / W; z = np.cross(x, y); n = max(1, round(W / wide)); w = W / n
        for k in range(n):
            m = (k + .5) * w; lo, hi = (0, L) if cut is None else cut(m)
            if hi - lo > .03: s.box(slot, a + x * ((lo + hi) / 2 + s.r.normal() * .003) + y * m + z * s.r.normal() * .0015, ((hi - lo) / 2, (w - gap) / 2, thick / 2), (x, y, z), .004)
    def shakes(s, a, b, c, d, slot='Shakes', show=.17, long=.46):
        """Split shakes on the roof side with its eave from a to b and its ridge from d to c, each row over the last."""
        a, b, c, d = (np.asarray(v, 'f8') for v in (a, b, c, d)); up = (c + d) / 2 - (a + b) / 2; H = np.linalg.norm(up); up /= H; along = unit(b - a); out = np.cross(along, up); out = out if out[2] > 0 else -out; rows = int(np.ceil(H / show))
        for i in range(rows + 1):
            t0 = min(1, i * show / H); l, r = a + (d - a) * t0, b + (c - b) * t0; W = (r - l) @ along; p = -s.r.random() * .1
            while p < W:
                w = s.r.uniform(.09, .2); lo, hi = max(p, 0), min(p + w, W); p += w + .004
                if hi - lo < .03: continue
                n = min(long, (H - i * show) + .06 + .1); tilt = unit(up * long - out * .022); q = l + along * ((lo + hi) / 2) + up * (n / 2 - s.r.uniform(.0, .025)) + out * (.022 + s.r.uniform(0, .006)); s.box(slot, q, (n / 2, (hi - lo) / 2, s.r.uniform(.006, .011)), (tilt, along, np.cross(tilt, along)), .003)
    def stones(s, line, high, thick, slot='Stone', cap=True):
        """A dry wall along a line of points: rows of rough blocks, each its own size, and flat stones on top."""
        line = np.asarray(line, 'f8'); seg = np.linalg.norm(np.diff(line, axis=0), axis=1); run = np.r_[0, np.cumsum(seg)]; L = run[-1]; at = lambda t: np.array([np.interp(t, run, line[:, k]) for k in range(3)]); z = 0; row = 0; m = max(1, int(L / .5))
        for i in range(m): q0, q1 = at(L * i / m), at(L * (i + 1) / m); x = unit(q1 - q0); y = unit(np.cross((0, 0, 1), x)); s.box(slot, (q0 + q1) / 2 + V3(0, 0, high / 2), (np.linalg.norm(q1 - q0) / 2 + .02, thick / 2 - .035, high / 2 - .01), (x, y, np.cross(x, y)), .002)  # earth and small stones behind the joints, so that no light comes through
        while z < high - .04:
            h = s.r.uniform(.13, .21); h = high - z if high - z - h < .11 else h; p = -s.r.random() * .3
            while p < L:
                w = s.r.uniform(.22, .55); lo, hi = max(0, p), min(L, p + w); p += w + .012
                if hi - lo < .13: continue
                q0, q1 = at(lo), at(hi); x = unit(q1 - q0); y = unit(np.cross((0, 0, 1), x)); s.box(slot, (q0 + q1) / 2 + V3(0, 0, z + h / 2) + y * s.r.normal() * .012, (np.linalg.norm(q1 - q0) / 2, thick / 2 * s.r.uniform(.93, 1.05), h / 2 - .004), (x, y, np.cross(x, y)), .028, .011)
            z += h; row += 1
        if cap:
            p = 0
            while p < L:
                w = s.r.uniform(.45, .8); q0, q1 = at(p), at(min(L, p + w)); p += w + .01
                if np.linalg.norm(q1 - q0) > .1: x = unit(q1 - q0); y = unit(np.cross((0, 0, 1), x)); s.box(slot, (q0 + q1) / 2 + V3(0, 0, high + .035), (np.linalg.norm(q1 - q0) / 2, thick / 2 + .05, .04), (x, y, np.cross(x, y)), .022, .008)
    def pane(s, a, b, c, slot='Glass'):
        a, b, c = (np.asarray(v, 'f8') for v in (a, b, c)); n = unit(np.cross(b, c)); s.add(slot, [a, a + b, a + b + c, a + c], [n] * 4, [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 2, 1), (0, 3, 2)])
    def save(s, name):
        glass = s.parts.pop('Glass', None); more = []
        if glass: g = Kit(0); g.parts['Pane'] = glass; more = g.save(name + 'Glass')[0]
        ps = [(k, *(np.concatenate(v) for v in p[:4])) for k, p in s.parts.items()]; V = np.concatenate([np.c_[P, N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9), U / spread(k)] for k, P, N, U, T in ps]).astype('<f4'); base = np.cumsum([0] + [len(p[1]) for p in ps]); I = np.concatenate([p[4].ravel() + b for p, b in zip(ps, base)]).astype('<i4')
        with open(f'{OUT}/SM_{name}.rmesh', 'wb') as f: f.write(b'RMSH' + struct.pack('<2i', len(V), len(ps))); [f.write(p[0].encode().ljust(64, b'\0') + struct.pack('<i', p[4].size)) for p in ps]; f.write(V.tobytes()); f.write(I.tobytes())
        J = I.reshape(-1, 3); face = -np.cross(V[J[:, 1], :3] - V[J[:, 0], :3], V[J[:, 2], :3] - V[J[:, 0], :3]); own = np.concatenate([np.full(p[4].size // 3, not p[0].startswith(('X_', 'G_'))) for p in ps]); wrong = float((((face * V[J, 3:6].sum(1)).sum(1) < -1e-12) & own).mean()); size = np.ptp(V[:, :3], 0); print(f'{name}: {size[0]:.1f} x {size[1]:.1f} x {size[2]:.1f} m, {len(J):,} triangles, {100 * wrong:.1f}% face the wrong way', flush=True); return [dict(file='SM_' + name, slots=[p[0] for p in ps]), *more], wrong < .002

# ---- The Lookout's fire tower: a glazed cabin on four battered log legs, with a stair up inside and a walk all round
def tower(k):
    H, lo, hi = 9.2, 2.75, 1.95; leg = lambda i, j, z: V3(i, j, 0) * (lo + (hi - lo) * z / H) + V3(0, 0, z); ring = [(-1, -1), (1, -1), (1, 1), (-1, 1)]; levels = [0.35, 3.3, 6.25, H - .25]
    for i, j in ring: k.log('Log', leg(i, j, -.9), leg(i, j, H), .175, .145); k.box('Stone', leg(i, j, 0) + V3(0, 0, -.15), (.42, .42, .42), None, .05, .02)
    for n in range(4):
        (a, b), (c, d) = ring[n], ring[(n + 1) % 4]
        for m, z in enumerate(levels): k.log('Log', leg(a, b, z), leg(c, d, z), .095, .085)
        for z0, z1 in zip(levels, levels[1:]):
            if n == 0 and z0 < 1: continue  # the way in
            o = unit(V3((a + c) / 2, (b + d) / 2, 0)) * .13; k.beam('Rough', leg(a, b, z0) + o, leg(c, d, z1) + o, .045, .19, o); k.beam('Rough', leg(c, d, z0) + o * 1.4, leg(a, b, z1) + o * 1.4, .045, .19, o)
    # the stair: four flights round the inside
    r, rise = 1.15, H / 4; turn = [(-r, -r), (r, -r), (r, r), (-r, r), (-r, -r)]
    for f in range(4):
        (x0, y0), (x1, y1) = turn[f], turn[f + 1]; a, b = V3(x0, y0, rise * f), V3(x1, y1, rise * (f + 1)); d = unit(V3(x1 - x0, y1 - y0, 0)); side = V3(-d[1], d[0], 0); a2, b2 = a + d * .42, b - d * .42
        for g in (-.4, .4):
            k.beam('Rough', a2 + side * g, b2 + side * g, .05, .24); k.beam('Planks', a2 + side * g + V3(0, 0, 1.02), b2 + side * g + V3(0, 0, 1.02), .045, .09)
            for t in (.06, .5, .94): q = a2 + (b2 - a2) * t + side * g; k.beam('Planks', q, q + V3(0, 0, 1.02), .07, .07, d)
        for t in np.linspace(.06, .97, 10): q = a2 + (b2 - a2) * t; k.box('Deck', q + V3(0, 0, .03), (.14, .43, .021), (d, side, V3(0, 0, 1)))
        if f < 3: k.boards('Deck', b + V3(-.44, -.44, 0), V3(.88, 0, 0), V3(0, .88, 0), .145, .04)
    # the walk: joists, boards round the hatch, and a railing
    W, C = 3.35, 2.15; zf = H + .02
    for x in np.linspace(-W + .1, W - .1, 11): k.beam('Rough', (x, -W, H - .02), (x, W, H - .02), .06, .2)
    for y in (-W, W): k.beam('Rough', (-W, y, H - .02), (W, y, H - .02), .05, .22)
    k.boards('Deck', (-W, -W, zf + .13), (2 * W, 0, 0), (0, W - r - .5, 0), .145, .036); k.boards('Deck', (-W + r + 1.6, -r - .5, zf + .13), (2 * W - r - 1.6, 0, 0), (0, W + r + .5, 0), .145, .036); k.boards('Deck', (-W, -r + .55, zf + .13), (r + 1.6, 0, 0), (0, W + r - .55, 0), .145, .036)
    z = zf + .15; run = np.linspace(-W + .05, W - .05, 6)
    for sg in (-1, 1):
        for ax in (0, 1):
            pt = lambda t, h: V3(*((sg * (W - .05), t) if ax else (t, sg * (W - .05))), z + h)
            for t in run: k.beam('Planks', pt(t, -.3), pt(t, 1.08), .085, .085, (1, 0, 0))
            k.beam('Planks', pt(-W, 1.1), pt(W, 1.1), .14, .04); [k.beam('Planks', pt(-W + .05, h), pt(W - .05, h), .03, .1) for h in (.2, .5, .8)]
    # the cabin: boarded to the sill, glass all round, its shutters propped open as shades
    sill, head = z + .95, z + 2.15
    for sg in (-1, 1):
        for ax in (0, 1):
            pt = lambda t, h, o=0.: V3(*((sg * (C + o), t) if ax else (t, sg * (C + o))), h); out = pt(0, 0, 1) - pt(0, 0); door = ax == 0 and sg == 1; way = pt(1, 0) - pt(0, 0); lay = lambda a, b, h: [k.box('Brown', pt((a + b) / 2, h + .08 + n * .15, .012 + .006 * (n % 2)), ((b - a) / 2, .082, .011), (way, unit(V3(0, 0, 1) + out * .09), np.cross(way, unit(V3(0, 0, 1) + out * .09))), .003) for n in range(6)]
            spans = [(-C, .55), (1.42, C)] if door else [(-C, C)]
            for a, b in spans: lay(a, b, z)
            [k.beam('Planks', pt(a, sill, .03), pt(b, sill, .03), .15, .045) for a, b in spans]; k.beam('Planks', pt(-C, head), pt(C, head), .1, .12)
            for t in ([-C, -1.25, -.35, .55, 1.42, C] if door else np.linspace(-C, C, 6)): k.beam('Planks', pt(t, z if t in (-C, C, .55, 1.42) else sill), pt(t, head), .085, .085, out)
            for a, b in ([(-C, -1.25), (-1.25, -.35), (-.35, .55), (1.42, C)] if door else list(zip(np.linspace(-C, C, 6), np.linspace(-C, C, 6)[1:]))):
                k.pane(pt(a, sill), pt(b, 0) - pt(a, 0), V3(0, 0, head - sill)); k.beam('Planks', pt((a + b) / 2, sill), pt((a + b) / 2, head), .022, .03, out); k.beam('Planks', pt(a, (sill + head) / 2), pt(b, (sill + head) / 2), .03, .022)
            if door: k.boards('Brown', pt(.6, z + .04, -.02), V3(0, 0, 2.03), way * .78, .13, .035); k.box('Rust', pt(1.27, z + 1.02, .035), (.018, .018, .055), None, .008)
            else:
                q0, q1 = pt(-C, head + .04, .08), pt(C, head + .04, .08); down = unit(out * .93 - V3(0, 0, .22)); k.boards('Planks', q0, down * 1.12, q1 - q0, .16, .022)
                for t in (-C + .25, 0, C - .25): k.beam('Rough', pt(t, sill + .25, .03), pt(t, head + .04, .08) + down * 1.0, .035, .05)
    k.boards('Deck', (-C, -C, z + .012), (2 * C, 0, 0), (0, 2 * C, 0), .1, .02)
    k.box('Planks', (0, 0, z + .82), (.42, .42, .022)); [k.beam('Planks', (i * .34, j * .34, z), (i * .34, j * .34, z + .8), .06, .06, (1, 0, 0)) for i in (-1, 1) for j in (-1, 1)]; k.log('Rust', (0, 0, z + .845), (0, 0, z + .875), .3, .3, 40, 0.); k.box('Rust', (0, 0, z + .93), (.29, .012, .05), None, .003)  # the table to take bearings from
    k.box('Planks', (-1.55, -1.2, z + .38), (.42, .9, .03)); k.box('Tin', (-1.55, -1.2, z + .47), (.4, .88, .07), None, .05); [k.beam('Planks', (x, y, z), (x, y, z + .4), .07, .07, (1, 0, 0)) for x in (-1.92, -1.18) for y in (-2.02, -.38)]
    # the roof: rafters, boards and split shakes, with a pipe through it
    E, top, eave = C + 1.0, head + 1.45, head + .1; cor = [V3(i * E, j * E, eave) for i, j in ring]; peak = V3(0, 0, top)
    for n in range(4):
        a, b = cor[n], cor[(n + 1) % 4]; k.beam('Rough', a - V3(0, 0, .07), peak - V3(0, 0, .07), .07, .14); k.beam('Planks', a, b, .03, .17)
        for t in (.2, .35, .5, .65, .8): foot = a + (b - a) * t; u = 1 - 2 * abs(t - .5); k.beam('Rough', foot - V3(0, 0, .06), foot + (peak - (a + b) / 2) * u - V3(0, 0, .06), .05, .11)
        m = (a + b) / 2; up = peak - m; L = np.linalg.norm(up); k.boards('Rough', a, b - a, up, .15, .018, .004, lambda q, S=np.linalg.norm(b - a): (S / 2 * q / L, S - S / 2 * q / L)); k.shakes(a, b, peak, peak)
    for n in range(4):  # the hips
        a = cor[n]; way = peak - a; L = np.linalg.norm(way)
        for q in np.arange(0, L - .1, .2): k.beam('Shakes', a + way * (q / L) + V3(0, 0, .055 + .004 * (q / L)), a + way * (min(L, q + .4) / L) + V3(0, 0, .075), .15, .018)
    k.log('Rust', (.9, -.8, head + .3), (.9, -.8, top + .35), .075, .075, 24, 0.); k.log('Rust', (.9, -.8, top + .4), (.9, -.8, top + .47), .13, .05, 24, 0.); k.log('Rust', (0, 0, top - .05), (0, 0, top + 1.1), .012, .006, 10, 0.)

# ---- a picnic shelter: six log posts on stone feet, a heavy frame and a shake roof
def shelter(k):
    X, Y, h = 3.3, 2.2, 2.45; ridge = 4.1; over = .75
    for x in (-X, 0, X):
        for y in (-Y, Y): k.stones([(x - .33, y, 0), (x + .33, y, 0)], .5, .62); k.log('Log', (x, y, .55), (x, y, h), .14, .125)
        for y in (-Y, Y):
            for sg in (-1, 1):
                if abs(x + sg * .8) < X + .5: k.beam('Rough', (x, y, h - .8), (x + sg * .72, y, h), .09, .12)
        k.log('Log', (x, -Y - .3, h + .12), (x, Y + .3, h + .12), .125, .115); k.log('Log', (x, 0, h + .2), (x, 0, ridge - .2), .1, .1); [k.beam('Rough', (x, sg * 1.25, h + .2), (x, .1 * sg, ridge - .55), .09, .13) for sg in (-1, 1)]
    for y in (-Y, Y): k.log('Log', (-X - over, y, h + .33), (X + over, y, h + .33), .12, .11)
    k.log('Log', (-X - over, 0, ridge - .13), (X + over, 0, ridge - .13), .12, .11); E = Y + .75; drop = (ridge - h - .43) / Y; ze = ridge - drop * E
    for sg in (-1, 1):
        for x in np.linspace(-X - over + .05, X + over - .05, 12): k.beam('Rough', (x, sg * E, ze), (x, 0, ridge), .06, .13)
        a, b, up = V3(-X - over, sg * E, ze + .08), V3(2 * (X + over), 0, 0), V3(0, -sg * E, ridge - ze); k.boards('Rough', a, b, up, .16, .02); k.shakes(a, a + b, a + b + up, a + up)
        for x in (-X - over, X + over): k.beam('Planks', (x, sg * E, ze + .03), (x, 0, ridge + .03), .03, .2)
    for q in np.arange(-X - over, X + over, .2): [k.box('Shakes', (q + .15, sg * .07, ridge + .135), (.21, .085, .009), (V3(1, 0, 0), unit(V3(0, sg, -.62)), np.cross((1, 0, 0), unit(V3(0, sg, -.62)))), .003) for sg in (-1, 1)]

def wall(k):  # a stretch of the wall round the car park: 4 m on a circle of 16 m, with its own end stones
    a = np.linspace(-2.12, 2.12, 9) / 16.25; k.stones(np.c_[16.25 * np.cos(a) - 16.25, 16.25 * np.sin(a), np.full(9, -.35)], 1.0, .46)
def sign(k, name='SignLookout'):  # two posts and a board of thick planks, its letters cut in
    for y in (-1.25, 1.25): k.log('Log', (0, y, -.9), (0, y, 2.15), .12, .105)
    k.box('Rough', (0, 0, 1.42), (.045, 1.16, .5), None, .012); k.add(name, [(.0465, 1.12, .96), (.0465, -1.12, .96), (.0465, -1.12, 1.88), (.0465, 1.12, 1.88)], [(1, 0, 0)] * 4, [(0, 1), (1, 1), (1, 0), (0, 0)], [(0, 1, 2), (0, 2, 3)]); k.beam('Planks', (0, -1.45, 2.02), (0, 1.45, 2.02), .2, .06); k.stones([(0, -1.6, -.55), (0, 1.6, -.55)], 1.0, .62)
def stop_log(k): k.log('Log', (0, -1.15, .13), (0, 1.15, .13), .15, .14); [k.box('Rough', (0, y, .02), (.17, .07, .05)) for y in (-.8, .8)]

def pier(k): k.stones([(-.36, 0, -.35), (.36, 0, -.35)], 1.32, .72)  # ends the wall
def step(k): k.log('Log', (0, -.8, 0), (0, .8, 0), .09, .085); [k.log('Rough', (-.1, y, -.3), (-.1, y, .1), .025, .025, 8) for y in (-.55, .55)]
def bay(k): k.box('Paint', (0, 0, 0), (2.3, .05, .004), None, .001)
def seam(k):  # where the lot's paving meets the road's, sealed with tar
    y = np.arange(-3.58, 3.6, .325); w = np.cumsum(k.r.normal(0, .012, len(y))) * .7
    for a, b, p, q in zip(y, y[1:], w, w[1:]): k.beam('Tar', (p, a, 0), (q, b, 0), k.r.uniform(.05, .085), .008, worn=.001, sag=0)
def seat(k):  # a plain park bench of thick boards, looking the way of X
    for y in (-.72, .72): k.beam('Rough', (.2, y, -.25), (.2, y, .42), .1, .1, (1, 0, 0)); k.beam('Rough', (-.2, y, -.25), (-.34, y, .92), .1, .1, (1, 0, 0)); k.beam('Rough', (-.27, y, .39), (.26, y, .41), .07, .1)
    for n in range(3): k.box('Planks', (-.14 + n * .17, 0, .465), (.079, .95, .022), None, .006)
    for n in range(2): u = unit(V3(-.12, 0, 1)); k.box('Planks', V3(-.215, 0, .64) + u * n * .18, (.021, .95, .078), (np.cross((0, 1, 0), u), (0, 1, 0), u), .006)

def picture(name, lines):
    """Letters routed into brown boards and painted cream, as the parks do. Colour with height, then slope, roughness and shade."""
    W, H = 2048, 840; base = Image.open(f'{SRC}/surfaces/weathered_brown_planks/diff.jpg').convert('RGB').resize((2048, 2048)).crop((0, 0, W, H)); b = np.asarray(base, 'f4') / 255; b = b * (.92, .68, .48); mask = Image.new('L', (W, H)); d = ImageDraw.Draw(mask); y = 0
    font = lambda s: ImageFont.truetype(next(p for p in ('C:/Windows/Fonts/rockb.ttf', 'C:/Windows/Fonts/georgiab.ttf', '/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf') if os.path.exists(p)), s)
    d.rounded_rectangle((36, 36, W - 36, H - 36), 46, outline=255, width=12)
    for text, s, at in lines: d.text((W / 2, H * at), text, font=font(s), fill=255, anchor='mm')
    m = np.asarray(mask.filter(ImageFilter.GaussianBlur(1.6)), 'f4') / 255; deep = np.asarray(mask.filter(ImageFilter.GaussianBlur(4)), 'f4') / 255; rng = np.random.default_rng(3); worn = np.asarray(Image.fromarray((rng.random((H // 6, W // 6)) * 255).astype('u1')).resize((W, H), Image.BICUBIC), 'f4') / 255; paint = m * np.clip(1.25 - worn * .55, 0, 1)
    c = b * (1 - paint[..., None]) + np.array((.97, .93, .80)) * (.85 + .15 * b.mean(2, keepdims=True)) * paint[..., None]; gy, gx = np.gradient(deep); n = np.dstack([np.clip(.5 + gx * 3, 0, 1), np.clip(.5 + gy * 3, 0, 1)]); im = lambda a: Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype('u1'), 'RGBA'); im(np.dstack([c, 1 - deep])).save(f'{OUT}/T_{name}_C.png', compress_level=3); im(np.dstack([n, np.full((H, W), .75), 1 - .35 * deep * (1 - m)])).save(f'{OUT}/T_{name}_M.png', compress_level=3)
def skin(name):
    scan, _, cuts, turned, tint, grey = SKINS[name]; pic = lambda k: Image.open(f'{SRC}/surfaces/{scan}/{k}.jpg'); c = np.asarray(pic('diff').convert('RGB')); one = lambda k, v: np.asarray(pic(k).convert('L').resize(c.shape[1::-1])) if os.path.exists(f'{SRC}/surfaces/{scan}/{k}.jpg') else np.full(c.shape[:2], v, 'u1')
    M = np.dstack([np.asarray(pic('nor').convert('RGB').resize(c.shape[1::-1]))[..., :2], one('rough', 200), one('ao', 255)]); C = np.dstack([c, one('disp', 128)])
    if turned: C, M = np.rot90(C), np.rot90(M); M = np.dstack([M[..., 1], 255 - M[..., 0], M[..., 2:]])
    def lay(a, f=14):  # the planks beside one another, each fading into the next over a few pixels
        a = a.astype('f4'); strips = [a[:, l:r] for l, r in cuts]; t = np.linspace(0, 1, f)[None, :, None]; return np.concatenate([np.concatenate([strips[k - 1][:, -f:] * (1 - t) + q[:, :f] * t, q[:, f:-f]], 1) for k, q in enumerate(strips)], 1)
    if cuts: C, M = lay(C), lay(M)
    C = C.astype('f4'); C[..., :3] = (C[..., :3] * (1 - grey) + C[..., :3].mean(2, keepdims=True) * grey) * tint; wide = 1024 if cuts else C.shape[1]; im = lambda a, k: Image.fromarray(np.clip(a, 0, 255).astype('u1'), 'RGBA').resize((wide, 2048), Image.LANCZOS).save(f'{OUT}/T_{name}_{k}.png', compress_level=3); im(C, 'C'); im(M, 'M')

def scanned(name, slug, shapes):
    """One of Poly Haven's things as it is, standing on 0."""
    d = f'{SRC}/models/{slug}'; g = json.load(open(f'{d}/{slug}.gltf')); bufs = [np.memmap(f"{d}/{b['uri']}", 'u1', 'r') for b in g['buffers']]; TY = {5121: 'u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}; WD = dict(SCALAR=1, VEC2=2, VEC3=3, VEC4=4); k = Kit(0); turn = lambda v: np.stack([-v[:, 2], v[:, 0], v[:, 1]], 1)
    def read(i): a = g['accessors'][i]; v = g['bufferViews'][a['bufferView']]; w = WD[a['type']]; assert v.get('byteStride', w * np.dtype(TY[a['componentType']]).itemsize) == w * np.dtype(TY[a['componentType']]).itemsize; return np.frombuffer(bufs[v['buffer']][v.get('byteOffset', 0) + a.get('byteOffset', 0):], TY[a['componentType']], a['count'] * w).reshape(-1, w)
    for n in g['nodes']:
        if 'mesh' not in n or (shapes and n['name'] not in shapes): continue
        x, y, z, w = n.get('rotation', (0, 0, 0, 1)); R = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]); S = np.array(n.get('scale', (1, 1, 1)))
        for p in g['meshes'][n['mesh']]['primitives']:
            m = g['materials'][p['material']]; slot = 'X_' + m['name']; at = p['attributes']; P = turn((read(at['POSITION']) * S) @ R.T + np.array(n.get('translation', (0, 0, 0)))); N = turn((read(at['NORMAL']) / S) @ R.T); T = read(p['indices']).reshape(-1, 3).astype('i4'); f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); T = T if (f * N[T[:, 0]]).sum() < 0 else T[:, ::-1]; k.add(slot, P, N, read(at['TEXCOORD_0']), T)
            if slot in seen: continue
            seen.add(slot); b = m['pbrMetallicRoughness']; pic = lambda ref, v: Image.open(f"{d}/{g['images'][g['textures'][ref['index']]['source']]['uri']}").convert('RGB') if ref else Image.new('RGB', (64, 64), v); c = pic(b.get('baseColorTexture'), (128, 128, 128)); nor, arm = (np.asarray(pic(r, v).resize(c.size)) for r, v in ((m.get('normalTexture'), (128, 128, 255)), (b.get('metallicRoughnessTexture'), (255, 200, 0))))
            Image.fromarray(np.dstack([np.asarray(c), np.full(c.size[::-1], 255, 'u1')]), 'RGBA').save(f'{OUT}/T_{slot}_C.png', compress_level=3); Image.fromarray(np.dstack([nor[..., 0], 255 - nor[..., 1], arm[..., 1], arm[..., 0]]), 'RGBA').save(f'{OUT}/T_{slot}_M.png', compress_level=3)
    V = np.concatenate([np.concatenate(p[0]) for p in k.parts.values()]); off = V3((V[:, 0].min() + V[:, 0].max()) / 2, (V[:, 1].min() + V[:, 1].max()) / 2, V[:, 2].min())
    for p in k.parts.values(): p[0] = [q - off for q in p[0]]
    return k.save(name)
SCANS = dict(Table=('wooden_picnic_table', None), FirePit=('stone_fire_pit', None), Bench=('painted_wooden_bench', None), Bin=('metal_trash_can', ('metal_trash_can', 'metal_trash_can_lid', 'metal_trash_can_handle_left', 'metal_trash_can_handle_right')))

THINGS = dict(Tower=tower, Shelter=shelter, Wall=wall, SignLookout=sign, StopLog=stop_log, WallB=wall, WallC=wall, Pier=pier, Step=step, Bay=bay, Seam=seam, Seat=seat)
seen = set()
def build(things, scans, signs, first=100, skins=()):
    """Makes the things asked for and adds them to the list the level is built from."""
    old = json.load(open(f'{OUT}/parts.json')) if os.path.exists(f'{OUT}/parts.json') else dict(models=[], skins=[]); listed, good = [], True
    for i, (name, make) in enumerate(things.items()):
        if only and name not in only: continue
        k = Kit(first + i); make(k); x, ok = k.save(name); listed += x; good &= ok
    for name, (slug, shapes) in scans.items():
        if not only or name in only: x, ok = scanned(name, slug, shapes); listed += x; good &= ok
    if not only or 'skins' in only: [skin(n) for n in skins]; [picture(n, lines) for n, lines in signs.items()]
    names = [*SKINS, *signs, *[s for s in old['skins'] if not s.startswith('X_')], *sorted({s for m in listed + old['models'] for s in m['slots'] if s.startswith('X_')})]
    json.dump(dict(models=[m for m in old['models'] if m['file'] not in {x['file'] for x in listed}] + listed, skins=list(dict.fromkeys(names))), open(f'{OUT}/parts.json', 'w'), indent=1); return good
if __name__ == '__main__': sys.exit(0 if build(THINGS, SCANS, dict(SignLookout=[('THE LOOKOUT', 235, .36), ('ELEVATION 2,124 FT', 104, .70)]), 100, SKINS) else 1)
