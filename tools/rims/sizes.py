import sys; from make import *; import struct
# The same rim in another diameter: the hub keeps its size, the spokes grow with the rim, and the tyre keeps its outside, so its wall gets taller or shorter.
def resize(P, k): r = np.hypot(P[:, 0], P[:, 1]); a = .070; b = .2625; q = np.where(r < a, r, a + (r - a) * (b * k - a) / (b - a)); f = q / np.maximum(r, 1e-9); return np.c_[P[:, 0] * f, P[:, 1] * f, P[:, 2]]
def load(p): b = open(p, 'rb').read(); n = struct.unpack('<I', b[:4])[0]; h = json.loads(b[4:4 + n]); o = 4 + n; g = lambda e, k, c, t='<f4': np.frombuffer(b, t, e[{'P': 'n', 'N': 'n', 'U': 'n', 'I': 't'}[k]] * c, o + e[k]).reshape(-1, c); return {k: (g(e, 'P', 3).astype(float), g(e, 'I', 3, '<u4').astype(int), g(e, 'N', 3).astype(float), g(e, 'U', 2).astype(float) if 'U' in e else None) for k, e in h.items()}
for name, inch in (('Duo Ten', 18), ('Duo Ten', 22)):
    k = inch / 20
    for f in 'FR':
        T = load(f'cat/{fin(name)}{f}.bin'); W = .262 if f == 'F' else .308; zl = W / 2 + .001; so, tr, si = tyre3(zl, W, rim=.2625 * k); T.update(side=so, tread=tr, back=si); br = min(1, k * .985)
        for q in ('face', 'barrel', 'ring', 'bead'):
            if q in T: P, I, N, U = T[q]; T[q] = (resize(P, k), I, N, U)
        for q in ('disc', 'discback', 'vent', 'bell', 'caliper'): P, I, N, U = T[q]; T[q] = (np.c_[P[:, 0] * br, P[:, 1] * br, P[:, 2]], I, N, U)
        save(f'cat/{fin(name)}{inch}{f}.bin', T)
