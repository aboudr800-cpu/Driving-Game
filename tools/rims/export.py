# Writes the faces for the game: python export.py [ids…] → src/rims/<id>.bin and src/rims/index.json.
# A .bin is gzip of [header length, u32][JSON header][blobs]; what is in it stands in README.md. Every face is stored once, in its canonical shape; other depths and sizes are worked out from it exactly.
import sys, os, gzip, json, struct, time; from scipy.spatial import cKDTree; from catalog import *; from cnc import cut
OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../src/rims'))
def oct16(N):  # a direction in two numbers: the octahedron laid flat
    n = N / np.maximum(np.abs(N).sum(1, keepdims=True), 1e-12); x, y = n[:, 0], n[:, 1]; k = n[:, 2] < 0; sx, sy = np.where(x >= 0, 1, -1), np.where(y >= 0, 1, -1); u = np.where(k, (1 - np.abs(y)) * sx, x), np.where(k, (1 - np.abs(x)) * sy, y); return (np.round(np.clip(np.stack(u, 1), -1, 1) * 2047) * 16).astype('<i2')  # 12 of the 16 bits: a fortieth of a degree, and it packs far better
def unoct(o): q = o / 32767; x, y = q[:, 0], q[:, 1]; z = 1 - np.abs(x) - np.abs(y); t = np.maximum(-z, 0); n = np.stack([x - np.where(x >= 0, t, -t), y - np.where(y >= 0, t, -t), z], 1); return n / np.linalg.norm(n, axis=1, keepdims=True)
STEP = 2  # of the 65536 places along each side every second one is used: 16 thousandths of a millimetre
def weld(P, I, N):  # the same point with the same light is stored once; faces that have shrunk to nothing go
    near = cKDTree(P).query_ball_point(P, 1e-6, return_sorted=True); P = P[[q[0] for q in near]]  # what is meant to be one place becomes exactly one, before rounding can part it
    k = np.c_[np.round(P * 2e6), np.round(N * 400)].astype(np.int64); _, first, inv = np.unique(k, axis=0, return_index=True, return_inverse=True); I = inv.ravel()[I]; P, N = P[first], N[first]; I = I[(I[:, 0] != I[:, 1]) & (I[:, 1] != I[:, 2]) & (I[:, 0] != I[:, 2])]; a = np.linalg.norm(np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]), axis=1); I = I[a > 1e-12]
    use, inv = np.unique(I, return_inverse=True); return P[use], inv.reshape(-1, 3), N[use]
def places(P): lo = P.min(0); size = np.maximum(P.max(0) - lo, 1e-6); return np.minimum(np.round((P - lo) / size * 65535 / STEP) * STEP, 65535), lo, size
def alive(P, I, N):  # rounding leaves some faces with two corners in one place, mostly where the hollow in a spoke fades to nothing: they go
    q = places(P)[0][I]; I = I[~((q[:, 0] == q[:, 1]).all(1) | (q[:, 1] == q[:, 2]).all(1) | (q[:, 0] == q[:, 2]).all(1))]; use, inv = np.unique(I, return_inverse=True); return P[use], inv.reshape(-1, 3), N[use]
def order(P, I, N):  # each face next to its neighbour, and the points in the order the faces ask for them: a graphics card likes that, and it packs a tenth smaller
    E = {}; T = I.tolist()
    for f, (a, b, c) in enumerate(T):
        for u, v in ((a, b), (b, c), (c, a)): E.setdefault((u, v) if u < v else (v, u), []).append(f)
    done = [False] * len(T); way = []
    for s in range(len(T)):
        todo = [s]
        while todo:
            f = todo.pop()
            if done[f]: continue
            done[f] = True; way.append(f); a, b, c = T[f]
            for u, v in ((a, b), (b, c), (c, a)): todo += [g for g in E[(u, v) if u < v else (v, u)] if not done[g]]
    I = I[way]; u, first = np.unique(I.ravel(), return_index=True); p = u[np.argsort(first)]; q = np.empty(len(P), int); q[p] = np.arange(len(p)); I = q[I]; return P[p], np.take_along_axis(I, (I.argmin(1)[:, None] + np.arange(3)) % 3, 1), N[p]
def back(P, I):  # the innermost metal at each radius, 1.25 mm to either side of it included
    R = np.arange(.07, .2451, .0025); E = np.vstack([I[:, [0, 1]], I[:, [1, 2]], I[:, [2, 0]]]); r = np.hypot(P[:, 0], P[:, 1]); a, b = r[E].T; z, w = P[E, 2].T; d = np.where(np.abs(b - a) < 1e-9, 1e-9, b - a); out = []
    for q in R: m = np.minimum.reduce([np.where((np.minimum(a, b) <= s) & (np.maximum(a, b) >= s), z + (w - z) * np.clip((s - a) / d, 0, 1), 9) for s in (q - .00125, q, q + .00125)] + [np.where(np.abs(a - q) < .00125, z, 9)]).min(); out.append(round(float(m), 5) if m < 8 else out[-1])  # behind the lip of a bolted rim there is no more of it
    return {'r': [round(float(q), 4) for q in R], 'z': out}
def pack(head, parts, path):
    blob = bytearray(); head = {**head, 'parts': {}}
    def put(a): b = a.tobytes(); at = len(blob); blob.extend(b + b'\0' * (-len(b) % 4)); return at
    for k, (P, I, N) in parts.items():
        q = np.zeros((len(P), 4), '<u2'); q[:, :3], lo, size = places(P); wide = len(P) > 65535
        head['parts'][k] = dict(verts=len(P), tris=len(I), lo=[round(float(v), 7) for v in lo], size=[round(float(v), 7) for v in size], pos=put(q), nor=put(oct16(N)), idx=put(I.astype('<u4' if wide else '<u2').ravel()), wide=wide)
    h = json.dumps(head, separators=(',', ':')).encode(); h += b' ' * (-len(h) % 4); b = gzip.compress(struct.pack('<I', len(h)) + h + bytes(blob), 9, mtime=0); open(path, 'wb').write(b); return len(b)
def unpack(path):
    b = gzip.decompress(open(path, 'rb').read()); n = struct.unpack('<I', b[:4])[0]; h = json.loads(b[4:4 + n]); o = 4 + n; out = {}
    for k, e in h['parts'].items(): q = np.frombuffer(b, '<u2', e['verts'] * 4, o + e['pos']).reshape(-1, 4)[:, :3]; out[k] = np.array(e['lo']) + q / 65535 * np.array(e['size']), np.frombuffer(b, '<u4' if e['wide'] else '<u2', e['tris'] * 3, o + e['idx']).reshape(-1, 3).astype(int), unoct(np.frombuffer(b, '<i2', e['verts'] * 2, o + e['nor']).reshape(-1, 2).astype(float))
    return h, out
def header(name):
    s = S[name]; r0, r1 = s.span(); return dict(v=1, id=fin(name), name=name, group=s.group, finish=s.finish, lock=bool(s.lock), multi=bool(s.multi), bolts=s.bolts, faceBolts=list(s.face_bolts) if s.face_bolts else None, spokes=s.n, depth=s.depth[0], p=s.p, r0=r0, r1=r1, hub=s.hub, inset=.046 if s.multi else s.inset, deep=s.deep, usual=list(s.depth), swept=not s.mirror, signed=bool(s.text), **({'valve': [s.valve[0], s.valve[1]]} if s.valve else {}))
def export(name, out=OUT):
    t = time.time(); s = S[name]; c, (P, I, N, _) = cut(name); P, I, N = order(*alive(*weld(P, I, N))); h = {**header(name), 'back': back(P, I), 'jump': c.info['jump']}; n = pack(h, {'face': (P, I, N)}, f'{out}/{fin(name)}.bin'); print(f'{name:14} {len(I):6} faces {len(P):6} points {n / 1024:5.0f} KB  lines {c.fine:.2f} apart{", plain walls" if c.lean else ""} {time.time() - t:5.1f} s', flush=True); return h
def index(out=OUT): L = [{k: v for k, v in {**header(n), 'size': os.path.getsize(f'{out}/{fin(n)}.bin')}.items() if k != 'v'} for n in S if os.path.exists(f'{out}/{fin(n)}.bin')]; open(f'{out}/index.json', 'w').write('[\n' + ',\n'.join(json.dumps(e, separators=(',', ':')) for e in L) + '\n]\n')
if __name__ == '__main__':
    from multiprocessing import Pool; a = sys.argv[1:]; todo = [n for n in S if not a or fin(n) in a]
    with Pool(int(os.environ.get('JOBS', 3))) as p: p.map(export, todo, 1)
    index()
