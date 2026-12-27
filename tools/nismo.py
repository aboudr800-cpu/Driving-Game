"""The Nismo 400R for build_cars.py (needs src/models/gt2rs.bin, for the seats). The downloaded model is a fine body with next to nothing inside, so this sorts its layers and
builds the cabin: dash, dials, wheel, console, doors, floor. The bucket seats come from the Porsche already in src/models.
Game coordinates throughout: metres, x to the right, y up, nose to -Z, origin on the ground between the axles. Right-hand drive, as every 400R was.
"""
import gzip, io, json, struct
import numpy as np
from PIL import Image, ImageDraw, ImageFont

SCALE = 2.72 / 9.336; MID = np.array([170.56, 0, -471.70]); D = .325  # D: how far right the driver sits
WHEEL = np.array([D, .80, -.39]); TILT = np.radians(22)  # the steering wheel's middle, and how far its top leans away

FIX = {
    'Meshesunderbody1Mtl': dict(metal=0, rough=.5), 'Meshescarbon1Mtl': dict(metal=0, rough=.35, coat=1), 'Meshestrim21Mtl': dict(metal=0, rough=.5), 'Meshestrim1Mtl': dict(metal=.1, rough=.4), 'Meshesbodytex1Mtl': dict(metal=0, rough=.3, coat=1),
    'Tyre': dict(metal=0, rough=.9), 'Rim': dict(metal=.35, rough=.3), 'Tail': dict(metal=0, rough=.2, coat=1), 'Head': dict(metal=.25, rough=.2), 'Disc': dict(color=[.3, .3, .31], metal=.9, rough=.35), 'Calliper': dict(color=[.5, .012, .012], metal=.1, rough=.35, coat=1),
    'Dash': dict(color=[.021, .021, .022], metal=0, rough=.7, grain=1), 'Panel': dict(color=[.034, .034, .036], metal=0, rough=.75, grain=1), 'Plastic': dict(color=[.012, .012, .013], metal=0, rough=.42), 'Gloss': dict(color=[.008, .008, .009], metal=0, rough=.12),
    'Hide': dict(color=[.013, .013, .014], metal=0, rough=.55, grain=1), 'Suede': dict(color=[.045, .045, .048], metal=0, rough=.92, grain=1), 'Carpet': dict(color=[.012, .012, .013], metal=0, rough=1, grain=1), 'Alloy': dict(color=[.42, .42, .44], metal=.9, rough=.32), 'Gunmetal': dict(color=[.06, .06, .065], metal=.85, rough=.35),
    'Liner': dict(color=[.03, .03, .031], metal=0, rough=.85, grain=1), 'Red': dict(color=[.42, .006, .008], metal=0, rough=.6), 'Mirror': dict(color=[.8, .8, .8], metal=1, rough=0), 'Badge': dict(metal=0, rough=.3), 'Seat': dict(color=[.02, .02, .021], metal=0, rough=.85, grain=1), 'SeatShell': dict(color=[.014, .014, .015], metal=0, rough=.35, coat=1), 'Lamp': dict(color=[.35, .06, .02], metal=0, rough=.5),
}
ROLES = {'Mesheshood1Mtl': 'paint', 'Mesheswindows1Mtl': 'glass', 'Tail': 'brake', 'Rim': 'rim'}

def smooth(P, crease=42):
    """Normals for a triangle soup: soft across gentle bends, crisp at edges."""
    F = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); A = np.linalg.norm(F, axis=1); k = A > 1e-11; P, F, A = P[k], F[k], A[k]; n = F / A[:, None]
    _, v = np.unique(np.round(P.reshape(-1, 3) * 2e4), axis=0, return_inverse=True); v = v.ravel(); order = np.argsort(v, kind='stable'); ends = np.flatnonzero(np.diff(v[order])) + 1; out = np.empty((len(v), 3)); c = np.cos(np.radians(crease))
    for g in np.split(order, ends): f = g // 3; q = n[f]; out[g] = ((q @ q.T > c)[..., None] * F[f]).sum(1)
    out /= np.linalg.norm(out, axis=1, keepdims=True) + 1e-12; return P, out.reshape(-1, 3, 3)
def sheet(V, round_=False):
    """Triangles between rows of points, each row the same length."""
    V = np.asarray(V, float)
    if round_: V = np.concatenate([V, V[:, :1]], 1)
    a, b, c, d = V[:-1, :-1], V[1:, :-1], V[1:, 1:], V[:-1, 1:]; return np.concatenate([np.stack([a, b, c], 2).reshape(-1, 3, 3), np.stack([a, c, d], 2).reshape(-1, 3, 3)])
def outward(P, at=None):
    at = P.reshape(-1, 3).mean(0) if at is None else np.asarray(at, float); F = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); return P if (F * (P.mean(1) - at)).sum() > 0 else P[:, ::-1]
def turned(P, at, x=0, y=0, z=0):
    """Turned about `at`, by angles in degrees."""
    for i, a in ((0, x), (1, y), (2, z)):
        if a: j, k = (i + 1) % 3, (i + 2) % 3; s, c = np.sin(np.radians(a)), np.cos(np.radians(a)); Q = P - at; R = Q.copy(); R[..., j] = Q[..., j] * c - Q[..., k] * s; R[..., k] = Q[..., j] * s + Q[..., k] * c; P = R + at
    return P
def block(at, size, r=.01, n=3, **turn):
    """A box with rounded edges."""
    at, h = np.asarray(at, float), np.asarray(size, float) / 2; r = min(r, *(h * .98)); out = []
    for i in range(3):
        j, k = (i + 1) % 3, (i + 2) % 3; e = lambda m: np.concatenate([-h[m] + r * (1 - np.cos(np.linspace(0, np.pi / 2, n + 1))), h[m] - r * (1 - np.cos(np.linspace(np.pi / 2, 0, n + 1)))])
        for s in (-1, 1):
            U, V = np.meshgrid(e(j), e(k), indexing='ij'); q = np.empty(U.shape + (3,)); q[..., i] = s * h[i]; q[..., j] = U; q[..., k] = V; c = np.clip(q, -(h - r), h - r); d = q - c; out.append(outward(sheet(c + r * d / np.maximum(np.linalg.norm(d, axis=-1, keepdims=True), 1e-9)), (0, 0, 0)))
    return turned(np.concatenate(out) + at, at, **turn)
def frame(d):
    d = np.asarray(d, float) / np.linalg.norm(d); a = np.cross(d, [0, 1, 0] if abs(d[1]) < .9 else [1, 0, 0]); a /= np.linalg.norm(a); return d, a, np.cross(d, a)
def lathe(at, d, line, n=32):
    """Turned about the direction `d`: `line` lists (distance along, radius)."""
    d, a, b = frame(d); t = np.linspace(0, 2 * np.pi, n + 1); return outward(sheet([[np.asarray(at) + d * z + r * (np.cos(q) * a + np.sin(q) * b) for q in t] for z, r in line]))
def pipe(path, r, n=10, flat=1):
    """A bar along a path; `r` may change along the way."""
    path = np.asarray(path, float); r = np.broadcast_to(r, len(path)); t = np.linspace(0, 2 * np.pi, n + 1); rows = []
    for i, p in enumerate(path): _, a, b = frame(path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]); rows.append([p + r[i] * (np.cos(q) * a + flat * np.sin(q) * b) for q in t])
    rows = [[path[0]] * (n + 1)] + rows + [[path[-1]] * (n + 1)]; P = sheet(rows); return outward(P) if len(path) < 4 else P
def ring(at, d, R, r, n=48, m=12, flat=1):
    d, a, b = frame(d); t = np.linspace(0, 2 * np.pi, n + 1); u = np.linspace(0, 2 * np.pi, m + 1); P = sheet([[np.asarray(at) + (R + r * np.cos(v)) * (np.cos(q) * a + np.sin(q) * b) + flat * r * np.sin(v) * d for v in u] for q in t]); F = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); C = P.mean(1) - at; C -= np.outer(C @ d, d); C *= R / np.linalg.norm(C, axis=1, keepdims=True); return P if (F * (P.mean(1) - at - C)).sum() > 0 else P[:, ::-1]
def disc(at, d, R, n=40): d, a, b = frame(d); t = np.linspace(0, 2 * np.pi, n + 1); E = np.asarray(at) + R * (np.outer(np.cos(t), a) + np.outer(np.sin(t), b)); P = np.stack([np.broadcast_to(at, (n, 3)), E[:-1], E[1:]], 1); return P if (np.cross(P[0, 1] - P[0, 0], P[0, 2] - P[0, 0]) @ d) > 0 else P[:, ::-1]
def arch(cx, w, lo, hi, r, n=10):
    """The outline of a dial hood, seen from the seat: square feet, a broad round top."""
    t = np.linspace(0, np.pi / 2, n + 1); f = .02; R = [(cx + w - f + f * np.sin(q), lo + f - f * np.cos(q)) for q in t] + [(cx + w - r + r * np.cos(q), hi - r * .8 + r * .8 * np.sin(q)) for q in t]; top = [(cx + x, hi + .006 * (1 - (x / (w - r)) ** 2)) for x in np.linspace(w - r, r - w, 9)[1:-1]]; L = [(2 * cx - x, y) for x, y in R[::-1]]; return np.array(R + top + L)

def cabin(add):
    put = lambda m, *Ps: [add('body', m, *smooth(P)) for P in Ps]; H = np.array([0, 0, 1.])
    # The dash: one skin from the foot of the windscreen, over the top and down to the knees.
    X = np.linspace(-.72, .72, 61); rows = []
    for x in X:
        zf = -.945 + .30 * (abs(x) / .72) ** 4.5; b = -.525 + .03 * (abs(x) / .72) ** 3; side = .012 * (abs(x) / .72) ** 6; top = .893 - side
        q = [(zf - .03, .87), (zf, .884 - side)] + [(zf + (b - .05 - zf) * k, .884 - side + (top - .884 + side) * k) for k in (.25, .5, .75, 1)] + [(b - .05 + .05 * np.sin(a), top - .045 + .045 * np.cos(a)) for a in np.radians((20, 40, 60, 80, 95))]
        q += [(b - .006, .835), (b - .014, .815), (b - .02, .80), (b - .006, .782), (b + .004, .765), (b + .002, .70), (b - .012, .64), (b - .035, .60), (b - .08, .575), (b - .2, .57)]; rows.append([(x, y, z) for z, y in q])
    P = outward(sheet(rows), (0, .7, -.8)); c = P.mean(1); h = len(c) // 2; c = np.tile((c[:h] + c[h:]) / 2, (2, 1)); put('Dash', P[~((np.abs(c[:, 0] - D) < .19) & (c[:, 1] > .772) & (c[:, 2] > -.70))])  # open behind the dials
    # The hood over the dials.
    zs = [(-.80, .80, .90), (-.72, .90, .925), (-.62, 1, .945), (-.53, 1.02, .957), (-.492, 1.025, .960)]; O = [np.c_[arch(D, .212 * w, .762, h, .085), np.full(len(arch(0, 1, 0, 1, .1)), z)] for z, w, h in zs]
    lip = [np.c_[arch(D, .212 * 1.025 - e, .762 + e, .960 - e, .085 - e * .7), np.full(len(O[0]), z)] for e, z in ((.003, -.485), (.008, -.482), (.013, -.486))]; inner = [np.c_[arch(D, .212 - e, .762 + e, .945 - e * .6, .075), np.full(len(O[0]), z)] for e, z in ((.016, -.53), (.018, -.575))]
    put('Dash', outward(sheet(O + lip), (D, .85, -.65))); put('Plastic', sheet(lip[-1:] + inner))
    face = inner[-1].copy(); face[:, 2] = -.562 - (face[:, 1] - .78) * .28; c = face.mean(0); C = np.broadcast_to(c, face.shape); r = np.roll(face, -1, 0); P = np.stack([C, face, r], 1); P = P if np.cross(face[0] - c, r[0] - c)[2] > 0 else P[:, ::-1]; add('body', 'cluster', *smooth(P))
    n = np.array([0, .27, .963]); on = lambda x, y, e=.0: np.array([x, y, -.562 - (y - .78) * .28 + e])
    for x, y, R in ((D - .072, .853, .066), (D + .068, .853, .066), (D - .160, .823, .031), (D + .158, .823, .031)): put('Gunmetal', ring(on(x, y, .002), n, R + .003, .0032, 56, 8))
    put('Plastic', block([D, .79, -.50], [.1, .075, .17], .022)); [put('Plastic', pipe([[D + s * .04, .805, -.47], [D + s * .10, .815, -.462], [D + s * .165, .822, -.45]], [.007, .006, .009], 10, .7)) for s in (-1, 1)]
    # Three dials over the middle, turned a little to the driver.
    put('Dash', block([0, .876, -.575], [.262, .092, .16], .026, 5))
    for i in (-1, 0, 1):
        a = np.array([i * .079, .880, -.482]); d = np.array([.12, .14, .98]); d /= np.linalg.norm(d); put('Plastic', lathe(a, d, [(-.03, .037), (.006, .0375), (.0085, .0355), (.006, .0325), (-.004, .032)], 40)); add('body', 'cluster', *smooth(disc(a - d * .002, d, .0325)))
    # The middle of the dash: vents, screen, heater, and a panel that leans back to the console.
    lean = lambda y: -.497 + (.80 - y) * .10; put('Panel', block([0, .69, lean(.69) - .03], [.232, .285, .06], .014, x=-5.7)); f = np.array([0, .10, 1.])
    def vent(x, y, z, w, h, slats=5):
        put('Plastic', block([x, y, z], [w, h, .014], .006)); put('Gloss', block([x, y, z + .0045], [w - .012, h - .012, .008], .003)); [put('Plastic', block([x, y + (k - (slats - 1) / 2) * (h - .016) / slats, z + .008], [w - .016, .0022, .009], .001, 1, x=18)) for k in range(slats)]; put('Plastic', block([x, y, z + .012], [.005, .014, .008], .002, 1))
    for s in (-1, 1): vent(s * .056, .797, lean(.797) + .001, .100, .048); vent(s * .625, .842, -.494, .118, .058)
    y0, y1 = .664, .766; q = np.array([[-.087, y0, lean(y0) + .0052], [.087, y0, lean(y0) + .0052], [.087, y1, lean(y1) + .0052], [-.087, y1, lean(y1) + .0052]]); put('Gloss', block([0, .715, lean(.715)], [.192, .114, .008], .003, x=-5.7)); add('body', 'screen', *smooth(q[[[0, 1, 2], [0, 2, 3]]]))
    for i in (-1, 0, 1): a = np.array([i * .064, .620, lean(.62) + .0]); put('Gunmetal', ring(a + f * .001, f, .0215, .002, 32, 8)); put('Plastic', lathe(a, f, [(0, .0185), (.012, .0175), (.0145, .0155), (.0145, .0001)], 28)); put('Alloy', block(a + f * .0148 + [0, .009, 0], [.0022, .010, .0014], .0005, 1))
    for i in range(6): put('Plastic', block([(i - 2.5) * .032, .5815, lean(.5815) + .001], [.026, .013, .008], .002, 2, x=-5.7))
    put('Red', block([.080, .5815, lean(.5815) + .0052], [.010, .0025, .001], .0004, 1))
    put('Panel', block([-.385, .688, -.523], [.43, .145, .022], .012)); put('Plastic', block([-.385, .742, -.509], [.075, .014, .008], .004)); put('Panel', block([D, .655, -.525], [.40, .125, .024], .012, x=-6))
    q = np.array([[-.555, .650, -.5112], [-.475, .650, -.5112], [-.475, .690, -.5112], [-.555, .690, -.5112]]); add('body', 'Badge', *smooth(q[[[0, 1, 2], [0, 2, 3]]]), np.array([[0, 0], [1, 0], [1, .5], [0, .5]])[[[0, 1, 2], [0, 2, 3]]])
    # Console, shifter, handbrake.
    rows = []
    for z, w, h in ((-.56, .108, .585), (-.47, .108, .572), (-.38, .104, .535), (-.28, .100, .518), (0, .098, .512), (.2, .098, .515), (.24, .100, .555), (.30, .102, .580), (.48, .102, .578), (.505, .098, .565), (.51, .09, .5)): rows.append([(-w - .02, .24, z), (-w - .008, .42, z), (-w, h - .02, z), (-w + .005, h - .007, z), (-w + .017, h, z), (0, h + .002, z), (w - .017, h, z), (w - .005, h - .007, z), (w, h - .02, z), (w + .008, .42, z), (w + .02, .24, z)])
    P = outward(sheet(rows), (0, .3, 0)); k = P.mean(1)[:, 2] > .235; put('Hide', P[k]); put('Panel', P[~k])
    put('Gloss', block([.0, .5155, -.115], [.15, .008, .24], .004)); g = np.array([.0, .518, -.16]); put('Hide', lathe(g, [0, 1, .06], [(0, .052), (.006, .050), (.02, .043), (.026, .044), (.045, .031), (.05, .032), (.075, .017), (.08, .013)], 28)); put('Alloy', ring(g + [0, .002, 0], [0, 1, 0], .053, .003, 40, 8), pipe([g + [0, .07, .004], g + [0, .125, .008]], .006)); put('Alloy', lathe(g + [0, .115, .007], [0, 1, .06], [(0, .010), (.004, .017), (.018, .0225), (.034, .0225), (.046, .016), (.05, .0001)], 32)); put('Red', ring(g + [0, .1335, .008], [0, 1, .06], .0214, .0012, 32, 6))
    b = np.array([.055, .52, .13]); put('Hide', lathe(b, [0, .5, -.6], [(-.02, .028), (.02, .021), (.05, .016)], 20)); put('Plastic', pipe([b, b + [0, .045, -.09], b + [0, .075, -.17]], [.011, .012, .012], 14), pipe([b + [0, .05, -.10], b + [0, .083, -.19]], [.0165, .0155], 16)); put('Alloy', pipe([b + [0, .083, -.19], b + [0, .087, -.2]], .008))
    # Floor, sides under the doors, pedals.
    F = np.array([[(x, y, z) for x in (-.70, .70)] for z, y in ((-1.02, .60), (-.98, .42), (-.86, .30), (-.74, .255), (.62, .255), (.64, .40), (1.12, .44))]); put('Carpet', sheet(F)[:, ::-1])
    for s in (-1, 1): put('Carpet', sheet([[(s * .705, y, z) for y in (.24, .62)] for z in (-1.03, 1.12)]), block([s * .69, .30, -.1], [.08, .1, 1.3], .02)); put('Carpet', block([s * D, .262, -.42], [.42, .012, .62], .005)); put('Red', block([s * D, .2665, -.115], [.40, .004, .004], .001, 1))
    for x, w in ((D - .115, .055), (D, .06), (D + .105, .05)): put('Alloy', block([x, .40, -.80], [w, .075 if w > .05 else .14, .008], .003, x=-28)); put('Gunmetal', pipe([[x, .42, -.81], [x, .52, -.87], [x, .60, -.90]], .008)); [put('Plastic', block([x, .40 + k * .02, -.795 + k * .0095], [w - .012, .006, .004], .002, 1, x=-28)) for k in (-1, 0, 1)]
    put('Alloy', block([D - .225, .37, -.815], [.06, .16, .01], .004, x=-34))
    # Doors, and the panels beside the back seat.
    for s in (-1, 1):
        put('Panel', block([s * .722, .715, -.005], [.05, .37, 1.03], .02, 4)); put('Dash', block([s * .714, .872, -.005], [.062, .05, 1.06], .02, 4)); put('Suede', block([s * .702, .775, .0], [.026, .115, .86], .012)); put('Hide', block([s * .678, .672, .03], [.075, .048, .58], .02, 4)); put('Panel', block([s * .70, .55, -.08], [.03, .13, .76], .014))
        put('Plastic', block([s * .672, .698, -.14], [.045, .008, .15], .003)); [put('Gloss', block([s * .672, .7035, -.19 + k * .045], [.02, .006, .026], .002, 2)) for k in (0, 1)]; put('Gunmetal', block([s * .687, .785, -.33], [.012, .045, .105], .006)); put('Alloy', block([s * .680, .788, -.325], [.008, .018, .075], .004)); a = np.array([s * .685, .545, -.36]); d = [-s, 0, 0]; put('Plastic', lathe(a, d, [(-.01, .076), (.004, .075), (.006, .070), (.001, .066), (.001, .02), (.005, .001)], 40)); put('Gunmetal', ring(a + [-s * .004, 0, 0], d, .0725, .002, 40, 6))
        put('Panel', block([s * .70, .70, .82], [.06, .42, .62], .03)); put('Panel', block([s * .712, .60, .525], [.05, .60, .05], .012))
    put('Suede', *[block([x, .47, .88], [.50, .17, .44], .05, 4, x=-7) for x in (-.27, .27)], *[block([x, .71, 1.085], [.50, .48, .12], .045, 4, x=-20) for x in (-.27, .27)]); put('Hide', block([0, .46, .88], [.14, .15, .42], .04, 3, x=-7), block([0, .70, 1.09], [.14, .46, .1], .035, 3, x=-20))
    # Middle mirror.
    m = np.array([0, 1.152, -.330]); put('Plastic', block(m, [.212, .062, .022], .010, 4, x=-3, y=19)); q = np.array([[-.099, -.025, .0118], [.099, -.025, .0118], [.099, .025, .0118], [-.099, .025, .0118]]); put('Mirror', turned(q[[[0, 1, 2], [0, 2, 3]]] + m, m, x=-3, y=19))
    # The steering wheel, laid out flat and then tilted.
    lay = lambda P: turned(P + WHEEL, WHEEL, x=-np.degrees(TILT)); st = lambda m, *Ps: [add('steering', m, *smooth(lay(P))) for P in Ps]; o = np.zeros(3)
    t = np.linspace(0, 2 * np.pi, 97); u = np.linspace(0, 2 * np.pi, 17); R = .1705; th = lambda q: .0148 + .0022 * (np.exp(-((np.cos(q) ** 2 - .82) / .1) ** 2) if np.sin(q) > 0 else 0)
    P = sheet([[((R + th(q) * np.cos(v)) * np.cos(q), (R + th(q) * np.cos(v)) * np.sin(q), th(q) * 1.08 * np.sin(v)) for v in u] for q in t]); k = np.abs(np.arctan2(P.mean(1)[:, 0], P.mean(1)[:, 1])) < .055; st('Hide', P[~k]); st('Red', P[k])
    for a in np.radians((-8, 188, 270)):
        e = np.array([np.cos(a), np.sin(a), 0]); w = np.array([-e[1], e[0], 0]); rows = [[e * r + w * h * s_ + H * (z + y) for s_, y in ((-1, 0), (-.92, .002), (.92, .002), (1, 0), (.92, -.002), (-.92, -.002))] for r, h, z in ((.035, .027, -.030), (.06, .021, -.028), (.10, .0165, -.018), (.14, .0165, -.006), (.163, .021, -.001))]; st('Gunmetal', outward(sheet(rows, True), e * .1 + H * -.015)); st('Hide', block(e * .157 + H * -.002, [.03, .046, .017] if abs(e[0]) > .5 else [.046, .03, .017], .007))
        for h in ((-1, 1) if abs(e[0]) > .5 else (0,)): st('Plastic', lathe(e * .085 + w * h * .0 + H * -.022, H, [(0, .0105), (.002, .0095), (.0021, .0001)], 20))
    st('Gunmetal', lathe(H * -.055, H, [(0, .034), (.02, .036), (.024, .049), (.031, .050), (.033, .047)], 48)); st('Plastic', lathe(H * -.03, H, [(0, .044), (.014, .0425), (.018, .0385), (.0165, .036)], 48)); [st('Alloy', lathe(np.array([np.cos(a) * .0445, np.sin(a) * .0445, -.0225]), H, [(0, .0028), (.0022, .0026), (.0023, .0001)], 10)) for a in np.linspace(0, 2 * np.pi, 7)[:-1]]
    c = disc(H * -.0132, H, .0365, 48); uv = np.stack([.25 + c[..., 0] / .073 * .5, .5 + .25 + c[..., 1] / .073 * .5], -1); add('steering', 'Badge', *smooth(lay(c)), uv)

def badges():
    """The horn button (top left) and a build plate (bottom left), drawn here. 400R lettering in the red and white of the car's own."""
    n = 512; I = Image.new('RGB', (n * 2, n * 2), (10, 10, 11)); d = ImageDraw.Draw(I)
    try: f = lambda s: ImageFont.truetype('DejaVuSans-Bold.ttf', s); f(10)
    except OSError: f = lambda s: ImageFont.load_default(s)
    def word(t, s, fill, at, box=(n, n)): L = Image.new('L', (n * 2, n)); ImageDraw.Draw(L).text((n, n // 2), t, 255, f(s), 'mm'); L = L.transform(L.size, Image.AFFINE, (1, .28, -.28 * n / 2, 0, 1, 0), Image.BICUBIC); I.paste(Image.new('RGB', L.size, fill), (at[0] - n, at[1] - n // 2), L)
    d.ellipse((6, 6, n - 6, n - 6), (14, 14, 15), (150, 150, 155), 7); word('400', 150, (235, 235, 235), (n // 2 + 12, 185)); word('R', 215, (205, 14, 22), (n // 2, 350))
    J = Image.new('RGB', (n * 2, n), (118, 120, 124)); I.paste(J, (0, n)); d.rectangle((14, n + 14, n * 2 - 14, n * 2 - 14), (15, 15, 17)); word('400R', 220, (225, 225, 225), (n, n + 190)); d.rectangle((90, n + 330, n * 2 - 90, n + 338), (205, 14, 22)); word('RB-X GT2', 90, (170, 172, 176), (n, n + 410)); return np.array(I.convert('RGBA'))

def seats(add, path):
    """The Porsche model's bucket seats, one each side."""
    raw = gzip.open(path).read(); n = struct.unpack('<I', raw[:4])[0]; head = json.loads(raw[4:4 + n]); base = 4 + n; took = 0
    for p in head['parts']:
        if p['group'] != 'body' or p['mat'] not in ('Carbon1', 'Coloured', 'interior', 'color2', 'color2_o', 'interior_o'): continue
        v = np.frombuffer(raw, '<u2', p['verts'] * 4, base + p['pos']).reshape(-1, 4)[:, :3] / 65535 * p['size'] + p['lo']; N = np.frombuffer(raw, 'i1', p['verts'] * 4, base + p['nor']).reshape(-1, 4)[:, :3] / 126.; T = np.frombuffer(raw, '<u4' if p['wide'] else '<u2', p['tris'] * 3, base + p['idx']).reshape(-1, 3); lab = pieces(v[T])
        for l in np.unique(lab):
            t = T[lab == l]; a, b = v[t].min((0, 1)), v[t].max((0, 1))
            if a[0] > -.66 and b[0] < -.045 and a[2] > -.27 and b[2] < .72 and b[1] < 1.2 and a[1] > .2 and b[1] > .3 and np.abs((a + b)[0] / 2 + .33) < .29:
                took += len(t); m = 'SeatShell' if p['mat'] == 'Carbon1' else 'Plastic' if p['mat'] == 'Coloured' else 'Suede' if p['mat'].startswith('color2') else 'Seat'
                for s in (-1, 1): P = v[t] * [1, 1, 1] + [.332 + s * D, .035, -.015]; add('body', m, P, N[t])
    print('@ seat triangles', took)
def pieces(P):
    _, k = np.unique(np.round(P.reshape(-1, 3), 3), axis=0, return_inverse=True); k = k.reshape(-1, 3); lab = np.arange(k.max() + 1)
    while True:
        m = lab[k].min(1); new = lab.copy()
        for j in range(3): np.minimum.at(new, k[:, j], m)
        new = new[new]
        if (new == lab).all(): return lab[k[:, 0]]
        lab = new

def build(gltf, blob, porsche):
    """Everything as {(group, material): [(corners, normals, uvs), ...]} in Blender's axes, with uvs counted from the bottom."""
    def read(i):
        a = gltf['accessors'][i]; v = gltf['bufferViews'][a['bufferView']]; t = {5126: '<f4', 5125: '<u4', 5123: '<u2'}[a['componentType']]; c = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3}[a['type']]; at = v.get('byteOffset', 0) + a.get('byteOffset', 0); s = v.get('byteStride') or np.dtype(t).itemsize * c
        return np.stack([np.frombuffer(blob, t, c, at + k * s) for k in range(a['count'])]).astype(float if t == '<f4' else int)
    place = {}
    def walk(i, M):
        x = gltf['nodes'][i]; M = M @ np.array(x.get('matrix', np.eye(4).ravel())).reshape(4, 4).T
        if 'mesh' in x: place[x['mesh']] = M
        for c in x.get('children', []): walk(c, M)
    for r in gltf['scenes'][0]['nodes']: walk(r, np.eye(4))
    G = {}; back = lambda V: np.stack([-V[..., 0], V[..., 2], V[..., 1]], -1)
    def add(g, m, P, N, U=None):
        if len(P): G.setdefault((g, m), []).append((back(P), back(N), np.zeros(P.shape[:2] + (2,)) if U is None else U))
    raw = {}
    for i, m in enumerate(gltf['meshes']):
        for p in m['primitives']: a = p['attributes']; T = read(p['indices']).reshape(-1, 3); M = place[i]; P = (read(a['POSITION']) @ M[:3, :3].T + M[:3, 3] - MID) * SCALE; N = read(a['NORMAL']) @ M[:3, :3].T; U = read(a['TEXCOORD_0']); raw[gltf['materials'][p['material']]['name']] = P[T], N[T], np.stack([U[T][..., 0], 1 - U[T][..., 1]], -1)
    pic = lambda i: np.array(Image.open(io.BytesIO(blob[(v := gltf['bufferViews'][gltf['images'][gltf['textures'][i]['source']]['bufferView']]).get('byteOffset', 0):][:v['byteLength']])).convert('RGBA'))
    for name, (P, N, U) in raw.items():
        c = P.mean(1); u = U.mean(1); take = lambda g, m, k: add(g, m, P[k], N[k], U[k])
        if 'wheel' in name:
            if c[:, 0].mean() > 0 or c[:, 2].mean() < 0: continue  # the left rear one serves all round: the front pair were drawn turned
            hub = np.array([0, (P[..., 1].min() + P[..., 1].max()) / 2, (P[..., 2].min() + P[..., 2].max()) / 2]); r = np.hypot(c[:, 1] - hub[1], c[:, 2] - hub[2]); T = pic(gltf['materials'][[m['name'] for m in gltf['materials']].index(name)]['pbrMetallicRoughness']['baseColorTexture']['index']); shade = T[((1 - u[:, 1]) * T.shape[0]).astype(int) % T.shape[0], (u[:, 0] * T.shape[1]).astype(int) % T.shape[1], :3].max(1)
            tyre = np.hypot(P[..., 1] - hub[1], P[..., 2] - hub[2]).min(1) > .234  # whole rings at a time, or the edge of the rim comes out in teeth
            hole = ~tyre & (shade < 12) & (r > .06) & (r < .19); print('@ wheel', 'tyre', tyre.sum(), 'holes', hole.sum(), 'rim', (~tyre & ~hole).sum(), 'hub', hub)
            # The original turns only 24 sides: halve every edge twice, bending the outer ones round the hub, so tyre and rim come out round.
            def rounder(p, n, u):
                for _ in range(2):
                    # The picture is laid on flat from the side, so it must be bent along with the metal: `flat` says how far it moves for a step across the wheel.
                    e1, e2, u1, u2 = p[:, 1, 1:] - p[:, 0, 1:], p[:, 2, 1:] - p[:, 0, 1:], u[:, 1] - u[:, 0], u[:, 2] - u[:, 0]; det = e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]; faces = np.abs(det) > .35 * np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1); det = np.where(faces & (np.abs(det) > 1e-12), det, np.inf)
                    flat = np.stack([(u1 * e2[:, 1:] - u2 * e1[:, 1:]) / det[:, None], (u2 * e1[:, :1] - u1 * e2[:, :1]) / det[:, None]], 1)
                    def mid(x, y):
                        q = (p[:, x] + p[:, y]) / 2; d = [p[:, k, 1:] - hub[1:] for k in (x, y)]; rr = [np.hypot(*e.T) for e in d]; m = q[:, 1:] - hub[1:]; k = (rr[0] > .19) & (rr[1] > .19); chord = q[:, 1:].copy(); q[k, 1:] = hub[1:] + m[k] * ((rr[0] + rr[1])[k] / 2 / np.hypot(*m[k].T))[:, None]; w = n[:, x] + n[:, y]; return q, w / np.maximum(np.linalg.norm(w, axis=-1, keepdims=True), 1e-9), (u[:, x] + u[:, y]) / 2 + np.einsum('ni,nij->nj', q[:, 1:] - chord, flat)
                    A, B, C = [(p[:, k], n[:, k], u[:, k]) for k in range(3)]; D, E, F = mid(0, 1), mid(1, 2), mid(2, 0); p, n, u = [np.concatenate([np.stack([t[k] for t in tri], 1) for tri in ((A, D, F), (D, B, E), (F, E, C), (D, E, F))]) for k in range(3)]
                return p, n, u
            whole = {'Tyre': rounder(P[tyre], N[tyre], U[tyre]), 'Rim': rounder(P[~tyre & ~hole], N[~tyre & ~hole], U[~tyre & ~hole])}
            for g, z in (('wheelR', 0), ('wheelF', -2.72)): [add(g, k, p + [0, 0, z], n, u) for k, (p, n, u) in whole.items()]; add(g, 'Disc', *smooth(lathe(hub + [-.755, 0, z], [-1, 0, 0], [(-.014, .10), (-.014, .163), (.014, .163), (.014, .085), (.05, .08), (.05, .001)], 48)))
            for g, z, a in (('caliperR', 0, -35), ('caliperF', -2.72, 35)): add(g, 'Calliper', *smooth(turned(block(hub + [-.755, 0, z + (.135 if z == 0 else -.135) * -1], [.085, .17, .055], .02), hub + [-.755, 0, z], x=a)))
            continue
        if 'hood' in name:
            k = (np.abs(c[:, 0]) > .7) & (np.abs(c[:, 1] - .955) < .07) & (np.abs(c[:, 2] + .5) < .13) & (N.mean(1)[:, 2] > .8); take('body', 'Mirror', k); take('body', name, ~k)
        elif 'underbody' in name:
            lab = pieces(P); old = np.zeros(len(P), bool); tub = old.copy()
            for l in np.unique(lab):
                w = lab == l; a, b = P[w].min((0, 1)), P[w].max((0, 1))
                if b[2] < .45 and a[2] > -.7 and np.abs(a[0]) < .6 and b[0] < .6 and a[1] > .4: old |= w  # its seats, wheel and mirror
                if w.sum() > 800: tub |= w; old |= w & ((c[:, 1] < .86) & (c[:, 2] < 1.1) | (c[:, 2] < -.42) & (c[:, 1] < .93) & (np.abs(c[:, 0]) < .60) & (P[..., 2].min(1) > -.93))  # its dash, doors and floor
            tail = (np.abs(u - [.333, .792]) < [.06, .06]).all(1) & (c[:, 2] > 1.8); head = (np.abs(u - [.14, .69]) < [.075, .05]).all(1) & (c[:, 2] < -1.8); print('@ old cabin', old.sum(), 'tail', tail.sum(), 'head', head.sum())
            take('body', 'Tail', tail & ~old); take('body', 'Head', head & ~old); take('body', name, ~old & ~tail & ~head & ~tub); take('body', 'Liner', tub & ~old)
        elif 'windows' in name: k = (c[:, 2] < -1.5) | (c[:, 2] > 2.1); take('body', 'lens', k); take('body', name, ~k)
        elif 'bodytex' in name: T = pic(0)[..., 3]; near = np.stack([T[((1 - v[:, 1]) * T.shape[0]).astype(int) % T.shape[0], (v[:, 0] * T.shape[1]).astype(int) % T.shape[1]] for v in (np.einsum('k,tkd->td', b, U) for b in np.array([(i, j, 6 - i - j) for i in range(7) for j in range(7 - i)]) / 6)]).max(0) > 20; take('body', name, near)
        else: take('body', name, ~((np.abs(c[:, 0] - D) < .1) & (np.abs(c[:, 2] + .37) < .05) & (c[:, 1] < .9)))
    cabin(add); seats(add, porsche); return G
