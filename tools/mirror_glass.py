"""Gives a finished car model door mirrors with proper glass: mirror_glass.py <model.bin>, run after adjust_cars.py. Used on the 400R, whose own
"glass" is only the flat back of the painted shell: its rough outline and the red paint showed through. That flat becomes a black plate, with a
rounded pane in a soft black frame standing a few millimetres in front of it. Needs numpy and scipy."""
import gzip, json, struct, sys, numpy as np
from scipy.spatial import ConvexHull

path = sys.argv[1]; raw = gzip.open(path).read(); n = struct.unpack('<I', raw[:4])[0]; head = json.loads(raw[4:4 + n]); data = bytearray(raw[4 + n:])
if head.get('panes'): sys.exit('already done')
def put(a): at = len(data); data.extend(a.tobytes()); data.extend(b'\0' * (-len(data) % 4)); return at
def add(group, mat, P, N):
    v, t = P.reshape(-1, 3), np.arange(len(P) * 3).astype('<u2'); lo, size = v.min(0), np.maximum(np.ptp(v, axis=0), 1e-6); m = N.reshape(-1, 3); m = m / np.linalg.norm(m, axis=1, keepdims=True)
    head['parts'].append(dict(group=group, mat=mat, lo=lo.tolist(), size=size.tolist(), verts=len(v), tris=len(P), wide=False, pos=put(np.concatenate([np.round((v - lo) / size * 65535), np.zeros((len(v), 1))], 1).astype('<u2')), nor=put(np.concatenate([np.round(m * 126), np.full((len(v), 1), 127)], 1).astype('i1')), uv=put(np.zeros((len(v), 2), '<f4')), idx=put(t)))
for g in ('mirror0', 'mirror2'):
    p = next(q for q in head['parts'] if q['group'] == g); v = np.frombuffer(bytes(data[p['pos']:p['pos'] + p['verts'] * 8]), '<u2').reshape(-1, 4)[:, :3] / 65535 * np.array(p['size']) + p['lo']
    mid = (v.min(0) + v.max(0)) / 2; _, _, W = np.linalg.svd(v - v.mean(0)); out = W[2] * np.sign(W[2][2]); up = np.array([0, 1, 0]) - out * out[1]; up /= np.linalg.norm(up); side = np.cross(up, out); q = np.stack([(v - mid) @ side, (v - mid) @ up], 1); flat = ((v - mid) @ out); print(g, 'uneven by', np.ptp(flat).round(4), 'size', np.ptp(q, axis=0).round(3))
    H = q[ConvexHull(q).vertices]; c = (H.min(0) + H.max(0)) / 2
    for k in (.13, .25, .25, .25, .25): H = np.stack([H * (1 - k) + np.roll(H, -1, 0) * k, H * k + np.roll(H, -1, 0) * (1 - k)], 1).reshape(-1, 2)  # corners cut round
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.r_[H, H[:1]], axis=0), axis=1))]; t = np.linspace(0, s[-1], 73)[:-1]; H = np.stack([np.interp(t, s, np.r_[H, H[:1]][:, k]) for k in (0, 1)], 1); d = np.roll(H, -1, 0) - np.roll(H, 1, 0); d /= np.linalg.norm(d, axis=1, keepdims=True); inn = np.stack([-d[:, 1], d[:, 0]], 1); inn *= np.sign(((c - H) * inn).sum())
    at = lambda gap, high: mid + (H + inn * gap) @ np.stack([side, up]) + out * (flat.max() + high); wall = lambda k: -inn @ np.stack([side, up]) * k + out * (1 - abs(k))
    rows = [(at(.001, -.004), wall(.95)), (at(.001, .005), wall(.8)), (at(.0035, .0075), wall(.1)), (at(.006, .0072), wall(-.3)), (at(.008, .004), wall(-.8))]; P, N = [], []
    for (a, na), (b, nb) in zip(rows, rows[1:]): A, NA, B, NB = [np.roll(x, -1, 0) for x in (a, na, b, nb)]; P += [np.stack([a, A, B], 1), np.stack([a, B, b], 1)]; N += [np.stack([na, NA, NB], 1), np.stack([na, NB, nb], 1)]
    P, N = np.concatenate(P), np.concatenate(N); f = (np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]) * N.sum(1)).sum(1) < 0; P[f], N[f] = P[f][:, ::-1], N[f][:, ::-1]; add('body', 'Plastic', P, N)
    e = at(.0075, .0045); m = np.broadcast_to(e.mean(0), e.shape); P = np.stack([m, e, np.roll(e, -1, 0)], 1); P = P if (np.cross(P[0, 1] - P[0, 0], P[0, 2] - P[0, 0]) @ out) > 0 else P[:, ::-1]; add(g, 'Mirror', P, np.broadcast_to(out, P.shape)); p['group'], p['mat'] = 'body', 'Plastic'
assert 'Plastic' in head['mats']; head['panes'] = 1; h = json.dumps(head, separators=(',', ':')).encode(); h += b' ' * (-(len(h) + 4) % 4); open(path, 'wb').write(gzip.compress(struct.pack('<I', len(h)) + h + bytes(data), 9, mtime=0))
