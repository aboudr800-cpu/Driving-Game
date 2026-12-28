"""Works out the 400R's doors and writes nismo.json:  python tools/doors/nismo.py   then build as with the other cars.
Its outer panel is one skin with the body, with the shut line lying on it as a narrow strip. So the skin and the strip are cut along the strip's middle, and everything one sees in the gap (edges folded in, inner panel, sill, both posts, seal, hinges, stay, latch) is made here from that line.
Written for the left side; the car is the same left and right. The line lies in (z, y); x is read off the car's own skin."""
import json, os, sys, numpy as np
import build as B, shapes as B_
from scipy.spatial import ConvexHull
h, parts, _ = B.model('nismo'); skin = parts[11]; L, lo, hi, cnt = B.pieces(skin['V'], skin['F']); STRIP = skin['V'][skin['F'][L == [k for k in np.where(cnt == 459)[0] if lo[k, 0] < 0][0]]]
SKIN = np.concatenate([parts[i]['V'][parts[i]['F']] for i in (11, 8)]); SKIN = SKIN[(SKIN[..., 0].max(1) < -.68) & (SKIN[..., 2].min(1) < .8) & (SKIN[..., 2].max(1) > -1)]
def middle(ax, at, a, b):  # where the strip's middle crosses a level line
    o = 3 - ax; D = STRIP[..., ax] - at; R = []
    for t, q in zip(STRIP, D):
        if q.min() < 0 <= q.max():
            s = [t[i][o] + (t[j][o] - t[i][o]) * q[i] / (q[i] - q[j]) for i, j in ((0, 1), (1, 2), (2, 0)) if (q[i] < 0) != (q[j] < 0)]
            if a < min(s) and max(s) < b: R += s
    return (min(R) + max(R)) / 2
def xof(z, y):  # the outermost x of the car there
    a, b, c = (SKIN[:, k][:, [2, 1]] for k in range(3)); d = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0]); ok = np.abs(d) > 1e-12; d = np.where(ok, d, 1); u = ((z - a[:, 0]) * (c[:, 1] - a[:, 1]) - (y - a[:, 1]) * (c[:, 0] - a[:, 0])) / d; v = ((b[:, 0] - a[:, 0]) * (y - a[:, 1]) - (b[:, 1] - a[:, 1]) * (z - a[:, 0])) / d; k = ok & (u > -1e-3) & (v > -1e-3) & (u + v < 1.001); return float((SKIN[k, 0, 0] * (1 - u - v)[k] + SKIN[k, 1, 0] * u[k] + SKIN[k, 2, 0] * v[k]).min())

TOP = .8762; END = .8955
pts = [(middle(1, y, -.80, -.69), y) for y in np.r_[np.arange(.278, .355, .006), np.arange(.385, .872, .0125)]] + [(z, middle(2, z, .255, .285)) for z in np.arange(-.735, .36, .03)] + [(middle(1, y, .36, .60), y) for y in np.r_[np.arange(.279, .366, .006), np.arange(.40, .893, .0125)]]
fr = lambda y: middle(1, y, -.80, -.69); s = (fr(.872) - fr(.86)) / .012; A = (fr(.872) + s * (TOP - .872), TOP); s = (middle(1, .892, .36, .6) - middle(1, .88, .36, .6)) / .012; Z = (middle(1, .892, .36, .6) + s * (END - .892), END)
P = np.array(pts + [A, Z]); H = P[ConvexHull(P).vertices]; i = np.argmin(((H - A) ** 2).sum(1)); H = np.roll(H, -i, 0); H = H if H[1, 1] < H[-1, 1] else np.r_[H[:1], H[:0:-1]]  # from the front corner at the top down, along under the door and up behind
def some(Q, n): s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))]; t = np.linspace(0, s[-1], n); return np.c_[np.interp(t, s, Q[:, 0]), np.interp(t, s, Q[:, 1])]
def part(f0, f1, n):  # the stretch of the line between two of its corners, at even steps
    a, b = (int(np.argmin(((H - f) ** 2).sum(1))) for f in (f0, f1)); return some(H[a:b + 1], n)
FL, BF, BR, RL = (-.776, .31), (-.735, .266), (.35, .27), (.462, .318)
SEG = [np.array([(-.661, TOP), A]), part(A, FL, 20), part(FL, BF, 9), part(BF, BR, 5), part(BR, RL, 10), part(RL, Z, 20)]; RING = np.concatenate([SEG[0][:1]] + [q[1:] for q in SEG]); SEG[0][1] = SEG[1][0]
for a, b in zip(SEG[1:], SEG[2:]): b[0] = a[-1]
T = np.gradient(RING, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True); d1 = np.diff(RING, axis=0); d1 /= np.linalg.norm(d1, axis=1, keepdims=True); d1 = np.r_[d1[:1], d1, d1[-1:]]; T = d1[:-1] + d1[1:]; T /= np.linalg.norm(T, axis=1, keepdims=True); IN = np.c_[T[:, 1], -T[:, 0]]; mid = np.array([-.1, .6]); IN *= np.sign((IN * (mid - RING)).sum(1))[:, None]; MIT = 1 / np.maximum(.75, (IN * np.c_[d1[1:, 1], -d1[1:, 0]]).sum(1).__abs__()); X0 = np.array([xof(z, min(y, .9025)) for z, y in RING]); X0[0] = xof(-.66, .874); X0 += np.interp(RING[:, 1], [.84, .86, .885, .893], [.0006, .0012, .0012, .003]) * (RING[:, 1] > .7) + .0006 * (RING[:, 1] <= .7)  # a hair inside the skin, so that it never shows while the door is shut
Xi = lambda y: np.interp(y, [.362, .42], [-.772, -.7475])  # the inner face of the door shell: over the sill it is thinner
SEAL = .006; front = np.interp(RING[:, 1], [.268, .30, .82, .87], [0, 1, 1, 0]) * (RING[:, 0] < -.6)
def ring(depth, m):  # a line round the door: `depth` from the outer skin (or the x itself), drawn in by `m`
    m = np.broadcast_to(m, len(RING)) * MIT; q = RING + IN * m[:, None]; x = depth(q[:, 1]) if callable(depth) else X0 + depth; return np.c_[x, q[:, 1], q[:, 0]]
g = .004 + .021 * front; gb = .0025 + .0135 * front; gb[0] = gb[1] = .0008; inner = lambda e: (lambda y: np.maximum(Xi(y) + e, X0 + .0085))
DOOR = [ring(0, 0), ring(.003, .0004), ring(.0060 - .0036 * front, .0022), ring(.0068 - .0038 * front, g), ring(inner(-.006), g + .0015), ring(inner(-.0015), g + .003), ring(inner(0), g + .008), ring(inner(0), g + .022)]
BODY = [ring(0, 0), ring(.0008, -.0018 * np.sign(gb - .001).clip(0)), ring(.0035, -gb), ring(inner(SEAL - .008), -gb - .001), ring(inner(SEAL - .002), -gb + .001), ring(inner(SEAL), -gb + .006), ring(inner(SEAL), np.r_[.006, .006, np.full(len(RING) - 2, .026)])]
for R in (DOOR, BODY):  # and wherever the skin leans inward, further in
    for q in R[1:5]: x = np.array([xof(z, y) if y < .891 else -1 for _, y, z in q]); q[:, 0] = np.maximum(q[:, 0], np.where(np.abs(x + .8) < .1, x + .0022, -1))
made = []; r5 = lambda R: [[round(float(v), 5) for v in p] for p in R]
def add(why, kind, to, mat, **k): made.append(dict(why=why, kind=kind, to=to, mat=mat, **k))
def loft(why, to, mat, rows, out, **k): add(why, 'loft', to, mat, out=out, n=len(rows[0]), rows=[r5(r) for r in rows], **k)
PAINT = 'Mesheshood1Mtl'; at = 0
for i, q in enumerate(SEG):
    n = len(q); out = ([0, 1, 0], [0, 0, -1], [0, -.7, -.7], [0, -1, 0], [0, -.7, .7], [0, 0, 1])[i]
    loft('edge of the door, folded in', 'door', PAINT, [r[at:at + n] for r in DOOR], out, shade=.6, crease=50); loft('edge of the opening', 'body', PAINT, [r[at:at + n] for r in BODY], [-v for v in out], shade=.45, crease=50); at += n - 1
# Where a line round the door stands at a height, in front and behind.
def side_z(R, y, back): R = np.array(R); c = int(np.argmin(R[:, 1])); q = R[c:] if back else R[1:c + 1][::-1]; o = np.argsort(q[:, 1]); return float(np.interp(y, q[o, 1], q[o, 2]))
belt = lambda z: TOP + .0165 * (z + .71)
def under(R): R = np.array(R); k = np.where(R[:, 1] < R[:, 1].min() + .05)[0]; return R[k[0]:k[-1] + 1]  # its stretch along the bottom, front to back
ys = [.30, .33, .358, .362, .38, .40, .42, .50, .60, .70, .80, .868]; D = DOOR[-1]; m = 24; U = under(D); rows = [B_.along(U, m)] + [[(Xi(y), y, z) for z in np.linspace(side_z(D, y, 0) - .003, side_z(D, y, 1) + .003, m)] for y in ys[1:]]; rows.append([(Xi(.9), belt(z) - .003, z) for z in np.linspace(side_z(D, .868, 0) - .003, .547, m)])
loft('inner panel of the door, behind the card', 'door', PAINT, rows, [1, 0, 0], shade=.5)
# The card's lower board: the carpeted wall below it goes with the door from the sill up.
CARD = -.5212; BACK = lambda y: min(.4985, .4485 + .4034 * (y - WALL)); SILL = .3588; WALL = .3585; e = .0006
loft('underside of the board below the card', 'door', 'Carpet', [[(x, WALL + e, z) for z in (CARD + e, BACK(WALL) - e)] for x in (-.705, -.7709)], [0, -1, 0], shade=.3)
loft('front end of that board', 'door', 'Carpet', [[(x, y, CARD + e) for y in np.linspace(WALL + e, .62, 10)] for x in (-.705, -.72)] + [[(Xi(y), y, CARD + e) for y in np.linspace(WALL + e, .62, 10)]], [0, 0, -1], shade=.4)
loft('its rear end', 'door', 'Carpet', [[(-.705, y, BACK(y) - e) for y in np.linspace(WALL + e, .62, 10)], [(Xi(y), y, BACK(y) - e) for y in np.linspace(WALL + e, .62, 10)]], [0, 0, 1], shade=.4)
# The body behind the door.
E_ = BODY[-1]; Xb = lambda y: float(Xi(y)) + SEAL; TRIM = lambda y: (-.5385 if y > .845 else CARD - .0025)
yy = [.346, .354, .362, .37, .38, .40, .42, .46, .50, .55, .60, .65, .70, .75, .80, .8445, .8455, .8745]
loft('trim on the front post', 'body', 'Panel', [[(Xb(y) + (.0 if k else .003), y, z) for k, z in enumerate((side_z(E_, y, 0) - .008, side_z(E_, y, 0) + .001, (side_z(E_, y, 0) + TRIM(y)) / 2, TRIM(y) - .003))] for y in yy], [-1, 0, 0], shade=.5)
for Y in (np.linspace(.346, .8445, 26), np.linspace(.8455, .8745, 3)): loft('its edge towards the card', 'body', 'Panel', [[(Xb(y), y, TRIM(y) - .003) for y in Y], [(Xb(y) + .003, y, TRIM(y)) for y in Y], [(-.703, y, TRIM(y)) for y in Y]], [0, 0, 1], shade=.4)
loft('its step under the ledge of the card', 'body', 'Panel', [[(x, .8450, z) for z in (-.5395, -.5237)] for x in (-.7405, -.703)], [0, 1, 0], shade=.3)
zb = lambda y: min(.512, side_z(E_, y, 1) - .004)
loft('rear post', 'body', PAINT, [[(Xb(y), y, z) for z in np.linspace(side_z(E_, y, 1) + .008, zb(y), 3)] for y in yy[1:-1] + [.9035]], [-1, 0, 0], shade=.5)
loft('its edge towards the trim', 'body', PAINT, [[(Xb(y), y, zb(y)) for y in yy[1:-1] + [.9035]], [(-.735 if y > .48 else -.7045, y, zb(y) - .001) for y in yy[1:-1] + [.9035]]], [0, 0, -1], shade=.4)
SL = [(Xb(.3), .345), (Xb(.3) + .002, .353), (Xb(.3) + .006, .3574), (Xb(.3) + .011, SILL)]
loft('sill', 'body', PAINT, [B_.along(under(np.array(ring(inner(SEAL), .012))), 40)] + [[(x, y, z) for z in np.linspace(side_z(E_, y, 0) - .008, side_z(E_, y, 1) + .008, 40)] for x, y in SL], [-1, .3, 0], shade=.45, crease=60)
loft('top of the sill', 'body', 'Plastic', [[(x, y, z) for z in (-.76, 0, .5005)] for x, y in ((SL[-1][0] - .0005, SILL), (-.7046, SILL), (-.7044, .349))], [0, 1, 0], shade=.45, crease=60)
for x, y, w, t, m in ((-.722, .715, .05, .37, 'Panel'), (-.714, .872, .062, .05, 'Dash')):  # card and ledge reach a little way into the trim of the rear post: what is in there stays, and both ends are closed
    q = [(x + i * (w / 2 - .02) + .02 * np.cos(v), y + j * (t / 2 - .02) + .02 * np.sin(v)) for i, j, v0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)) for v in np.radians(np.linspace(v0, v0 + 90, 6))]
    for to, o, z in (('door', 1, -.0004), ('body', -1, .0004)): add('closed end where the card is cut at the rear post', 'plate', to, m, out=[.12 * o, 0, o], thick=.0005, soft=.0004, loop=r5([[u, v, .4985 - .12 * (u + .70) + z] for u, v in q]), shade=.4)
R = .006; c = lambda x, z, a0, a1: [[x + R * np.cos(t), SILL + .0006, z + R * np.sin(t)] for t in np.radians(np.linspace(a0, a1, 5))]
add('scuff plate', 'plate', 'body', 'Alloy', out=[0, 1, 0], thick=.001, soft=.0004, loop=r5(c(-.7145, .36, 0, 90) + c(-.7355, .36, 90, 180) + c(-.7355, -.43, 180, 270) + c(-.7145, -.43, 270, 360)), shade=.6)
loft('foot of the pillar behind the window', 'body', 'Liner', [[(x, .9044, z) for x in (-.7618, -.712)] for z in (.462, .5505)], [0, -1, 0], shade=.3)
loft('under the foot of the windscreen pillar', 'body', 'Liner', [[(-.7490, .8775, -.72), (-.7530, .8775, -.66), (-.7510, .8900, -.6155), (-.7470, .8970, -.605)], [(-.735, .880, -.72), (-.735, .8835, -.66), (-.735, .8885, -.6155), (-.735, .8950, -.605)], [(-.70, .882, -.72), (-.70, .886, -.66), (-.70, .889, -.6155), (-.70, .895, -.605)]], [0, -1, 0], shade=.35, crease=60)
S = np.array(ring(inner(SEAL - .0008), .014)); S = S[2:-1]; q = np.r_[0, np.cumsum(np.linalg.norm(np.diff(S, axis=0), axis=1))]; add('rubber seal round the opening', 'bar', 'body', 'Liner', r=.0042, sides=8, points=r5(S), shade=.35)
loft('end of the ledge under the window', 'door', 'Liner', [[(-.7618, .9032, .5505), (-.757, .9034, .5495), (-.7455, .8972, .5490)], [(-.7618, .8925, .5505), (-.757, .8925, .5495), (-.7455, .8925, .5490)]], [0, 0, 1], shade=.35)
loft('and its top there', 'door', 'Liner', [[(-.7622, .9032, z) for z in (.47, .51, .5505)], [(-.757, .9034, z) for z in (.47, .51, .5495)], [(-.7455, .8972, z) for z in (.47, .51, .5490)]], [0, 1, 0], shade=.4)
loft('the same end on the body', 'body', 'Liner', [[(-.7615, y, .5513), (-.757, y, .5498), (-.741, y, .5490)] for y in (.9044, .892)], [0, 0, -1], shade=.3)
b = -.495; add('end of the dash, open until now and seen past the post', 'plate', 'body', 'Dash', out=[-1, 0, 0], thick=.0006, soft=.0004, shade=.4, loop=r5([[-.7204, y, z] for z, y in [(-.675, .870), (-.645, .8715), (-.545, .8805), (-.525, .8775), (-.507, .867), (-.4985, .853), (b - .006, .835), (b - .014, .815), (b - .02, .80), (b - .006, .782), (b + .003, .765), (b + .001, .70), (b - .012, .64), (b - .035, .60), (b - .08, .575), (b - .2, .571)]]))
# Hinges, stay, latch. The axis stands in the gap in front of the door, close behind the skin.
AX, AZ = -.827, -.770
def turn(a, r): return [AX + r * np.cos(np.radians(a)), AZ + r * np.sin(np.radians(a))]
def level(why, to, mat, xz, y0, y1, **k): add(why, 'plate', to, mat, out=[0, 1, 0], thick=round(y1 - y0, 5), soft=.0008, loop=r5([[x, y1, z] for x, z in xz]), **k)
for y, k in ((.485, 1.), (.708, .7)):
    f = side_z(RING[:, [0, 1, 0]], y, 0); zp = f - .0165; zd = f + .0265
    add('hinge: plate on the post', 'plate', 'body', PAINT, out=[0, 0, 1], thick=.004, soft=.0008, loop=r5([[x, y + v, zp + .0035] for x, v in ((-.760, -.024), (-.760, .024), (-.790, .024), (-.806, .012), (-.806, -.012), (-.790, -.024))]), shade=.5)
    level('hinge: its arm', 'body', PAINT, [(-.776, zp + .001), (-.776, zp + .0055), (-.796, zp + .0075), (-.799, AZ - .006), (-.803, AZ + .0005), (-.822, AZ + .0055), (-.830, AZ + .0045), (-.8325, AZ - .001), (-.827, AZ - .0055), (-.810, AZ - .0055), (-.806, AZ - .010), (-.804, zp + .001)], y - .0105 * k, y + .0105 * k, shade=.5)
    add('hinge: plate on the door', 'plate', 'door', PAINT, out=[0, 0, -1], thick=.004, soft=.0008, loop=r5([[x, y + v, zd - .004] for x, v in ((-.764, -.028), (-.764, .028), (-.812, .028), (-.812, -.028))]), shade=.5)
    for a, b in ((-.026, -.0115), (.0115, .026)): level('hinge: its arms', 'door', PAINT, [(-.798, zd - .001), (-.798, zd - .0045), (-.814, AZ - .005), (-.822, AZ - .0055), (-.8305, AZ - .0035), (-.8325, AZ + .001), (-.825, AZ + .0055), (-.812, zd - .001)], y + a * k, y + b * k, shade=.5)
    add('hinge: pin', 'bar', 'body', 'Alloy', r=.0035, sides=10, points=r5([[AX, y - .030 * k, AZ], [AX, y + .030 * k, AZ]]), shade=.5)
    for x, v, to, z in ((-.768, .015, 'body', zp + .0035), (-.768, -.015, 'body', zp + .0035), (-.774, .018, 'door', zd - .004), (-.774, -.018, 'door', zd - .004)): w = 1 if to == 'body' else -1; add('hinge: bolt', 'plate', to, 'Alloy', out=[0, 0, w], thick=.004, soft=.0008, loop=r5([[x + .0055 * np.cos(t), y + v + .0055 * np.sin(t), z + w * .0035] for t in np.arange(6) * np.pi / 3]), shade=.5)
y = .59; f = side_z(RING[:, [0, 1, 0]], y, 0); level('stay: bent round the hinge line, so that it runs in and out of the post along itself', 'door', 'Alloy', [turn(a, .056) for a in np.linspace(16, -62, 14)] + [turn(a, .047) for a in np.linspace(-62, 16, 14)], y - .007, y + .007, shade=.5)
add('mouth of the stay in the post', 'plate', 'body', 'Plastic', out=[0, 0, 1], thick=.003, soft=.0008, loop=r5([[x, y + v, f - .0135] for x, v in ((-.765, -.018), (-.765, .018), (-.799, .018), (-.799, -.018))]), shade=.4)
add('bracket of the stay on the door', 'plate', 'door', PAINT, out=[0, 0, -1], thick=.003, soft=.0008, loop=r5([[x, y + v, f + .0235] for x, v in ((-.761, -.02), (-.761, .02), (-.788, .02), (-.788, -.02))]), shade=.5)
def face(R, x, y): return float(np.interp(x, [X0[-10], -.7475], [side_z(DOOR[3], y, 1), side_z(DOOR[4], y, 1)])) if R else side_z(BODY[3], y, 1)
y = .63; q = [(-.768, -.036), (-.768, .036), (-.800, .036), (-.812, .024), (-.812, -.024), (-.800, -.036)]
add('latch', 'plate', 'door', 'Gunmetal', out=[0, 0, 1], thick=.003, soft=.0008, loop=r5([[x, y + v, face(1, x, y + v) + .0022] for x, v in q]), shade=.5)
add('mouth of the latch', 'plate', 'door', 'Plastic', out=[0, 0, 1], thick=.002, soft=.0004, loop=r5([[x, y + v, face(1, x, y + v) + .0028] for x, v in ((-.768, -.007), (-.768, .007), (-.795, .007), (-.795, -.007))]), shade=.1)
for v in (-.022, .022): add('bolt', 'plate', 'door', 'Alloy', out=[0, 0, 1], thick=.002, soft=.0006, loop=r5([[-.782 + .0055 * np.cos(t), y + v + .0055 * np.sin(t), face(1, 0, y + v) + .0048] for t in np.arange(6) * np.pi / 3]), shade=.5)
add('striker: plate', 'plate', 'body', 'Gunmetal', out=[0, 0, -1], thick=.003, soft=.0008, loop=r5([[x, y + v, face(0, x, y + v) - .0022] for x, v in ((-.764, -.022), (-.764, .022), (-.802, .022), (-.802, -.022))]), shade=.5)
z = face(0, 0, y); add('striker', 'bar', 'body', 'Alloy', r=.0042, sides=10, points=r5([[-.772, y, z], [-.772, y, z - .016], [-.7735, y, z - .020], [-.777, y, z - .0215], [-.787, y, z - .0215], [-.7905, y, z - .020], [-.792, y, z - .016], [-.792, y, z]]), shade=.5)

# Which pieces go with the door, and the planes along the line.
def plane(a, b, keep):  # through two spots in (z, y), upright on the picture from the side; `keep` lies on the door's side
    d = np.subtract(b, a); n = np.array([d[1], -d[0]]) / np.linalg.norm(d); n *= -np.sign(n @ np.subtract(keep, a)); return [0, round(float(n[1]), 6), round(float(n[0]), 6), round(float(n @ np.array(a)), 6)]
C = RING[1:]; C = np.array([p for k, p in enumerate(C) if k in (0, len(C) - 1) or abs(np.cross(p - C[k - 1], C[k + 1] - p)) > 1e-7]); LINE = [plane(a, b, (-.1, .6)) for a, b in zip(C[:-1], C[1:])]; TOPP = [0, 1, -.0165, round(TOP + .0009 - .0165 * -.66, 6)]
D1 = plane((-.66, .873), (-.6155, .8895), (-.5, .8)); D2 = plane((-.6155, .8895), (-.4445, 1.0095), (-.5, .9)); n = np.array([2.83, 0, 1.]); k = np.linalg.norm(n); REAR = [*np.round(n / k, 6).tolist(), round(float((n @ [-.757, 0, .5495]) / k), 6)]
no = None; d = dict(sides=['L', 'R'], move=dict(hinge=[AX, .59, AZ], axis=[0, -1, 0], open=62), handle=dict(at=[-.682, .787, -.325], n=[1, 0, 0]),
    pieces=[dict(door=True, why='card with ledge, insert, armrest, switches, handle and speaker; the vent at the end of the dash and the seat stay', mat='Panel|Dash|Suede|Hide|Plastic|Gloss|Gunmetal|Alloy', **{'in': [[-.75, .44, -.54], [-.635, .91, .53]]}),
        dict(door=True, why='mirror with its foot', mat=PAINT + '|Plastic|Mirror', **{'in': [[no, .88, -.62], [-.68, 1.04, -.37]]}), dict(door=True, why='window glass', mat='Mesheswindows1Mtl', tris=[100, 400], **{'in': [[no, .85, -.5], [-.5, 1.3, .47]]}), dict(door=True, why='outer handle', mat='Meshestrim1Mtl', **{'in': [[no, .7, .2], [-.7, .9, .52]]})],
    cuts=[{'why': 'skin and shut line, cut along its middle; the pillar above stays', 'part': 11, 'clear': False, 'in': [[no, .15, -1.4], [-.69, .93, 1.4]], 'planes': LINE + [TOPP]}, {'why': 'stickers over the line', 'part': 9, 'in': [[no, .5, no], [-.6, .93, no]], 'planes': LINE},
        {'why': 'ledge under the window, with the window trim and the pillars one piece', 'part': 8, 'in': [[no, .85, -.75], [-.70, .915, 1.2]], 'planes': [D1, REAR, [0, 0, 1, .5508]]}, {'why': 'plate behind the mirror', 'part': 8, 'in': [[no, .87, -.63], [-.69, 1.03, -.44]], 'planes': [D2, [0, 0, 1, -.4436]]},
        {'why': 'ends of card and ledge inside the trim of the rear post', 'mat': 'Panel|Dash', 'in': [[-.75, .5, .30], [-.67, .91, .53]], 'planes': [[round(.12 / 1.0072, 6), 0, round(1 / 1.0072, 6), round((.4985 - .084) / 1.0072, 6)]]}, {'why': 'carpeted wall below the card', 'part': 2, 'in': [[-.7055, .2, -1.2], [-.7045, .7, 1.2]], 'planes': [[0, -1, 0, -WALL], [0, 0, -1, -CARD], plane((.4485, WALL), (.4955, .475), (0, .5)), [0, 0, 1, .4985]]}], made=made)
j = lambda v: json.dumps(v); open(os.path.join(B.HERE, 'nismo.json'), 'w').write('{\n  "why": "written by nismo.py",\n  ' + ',\n  '.join(f'"{k}": ' + ('[\n    ' + ',\n    '.join(map(j, v)) + ' ]' if k in ('pieces', 'cuts', 'made') else j(v)) for k, v in d.items()) + '\n}\n')
print('ring', len(RING), 'planes', len(LINE), 'A', A, 'Z', Z, 'x0', X0.round(3).tolist())
