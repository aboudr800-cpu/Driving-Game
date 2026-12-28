"""The kit's own file: gzip of [u32 length of the header][JSON, padded with spaces][numbers]. For every part: pos Uint16 x 4 (x, y, z mapped lo + v / 65535 * size, and how much of the
sky it sees), nor Int16 x 2 (octahedral), uv Uint16 x 2 (mapped the same way, metres of cloth), idx Uint16 or, if `wide`, Uint32. `set`: which choice it belongs to, if any.
cut: which triangles of the car's own model come off, a bit for each; `set` 'plain' are its badges, which only come off for pictures."""
import gzip, json, os, struct
import numpy as np
from skin import joined


def octa(n):
    n = n / np.maximum(abs(n).sum(1, keepdims=True), 1e-9); f = (1 - abs(n[:, [1, 0]])) * np.where(n[:, :2] >= 0, 1, -1); return np.round(np.where(n[:, 2:] < 0, f, n[:, :2]) * 32767).astype('<i2')


def steady(P, N, I, S, U, thin=.0005, turn=8.):
    """Gives triangles thinner than half a millimetre one direction and one shade each. A graphics card draws such a sliver where it covers only part of a pixel, and reads its directions at the pixel's middle, far outside of it: along
    tightly rolled edges that came out as a row of dark dots."""
    t = P[I]; H = np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1) / np.maximum(np.linalg.norm(t - np.roll(t, 1, 1), axis=2).max(1), 1e-9); n = N[I]; k = np.flatnonzero((H < thin) & ((n * np.roll(n, 1, 1)).sum(2).min(1) < np.cos(np.radians(turn))))
    if len(k) == 0: return P, N, I, S, U
    m = n[k].sum(1); m /= np.maximum(np.linalg.norm(m, axis=1, keepdims=True), 1e-9); q = I[k].ravel(); I = I.copy(); I[k] = len(P) + np.arange(len(q)).reshape(-1, 3); P, N, S, U = np.concatenate([P, P[q]]), np.concatenate([N, np.repeat(m, 3, 0)]), np.concatenate([S, np.repeat(S[q].reshape(-1, 3).mean(1), 3)]), None if U is None else np.concatenate([U, U[q]]); used, j = np.unique(I, return_inverse=True); return P[used], N[used], j.reshape(-1, 3), S[used], None if U is None else U[used]


def write(path, parts, cuts, extra):
    blob = bytearray(); H = []
    def put(a):
        blob.extend(b'\0' * (-len(blob) % 4)); at = len(blob); blob.extend(a.tobytes()); return at
    def to16(a): lo, size = a.min(0), np.maximum(np.ptp(a, axis=0), 1e-6); return lo.round(6).tolist(), size.round(6).tolist(), np.round((a - lo) / size * 65535)
    for p in parts:
        if p['mat'] in ('paint', 'carbon'): p = {**p, **dict(zip('PNISU', steady(joined(p['P']), p['N'], p['I'], p['S'], p.get('U'))))}
        P, I = p['P'], p['I'].copy(); g = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); against = (g * p['N'][I].sum(1)).sum(1) < 0; I[against] = I[against][:, [0, 2, 1]]; p = {**p, 'I': I} # thinning turns a few hair-thin triangles over; seen from the front they were lit from behind, as rows of dark dots
        lo, size, q = to16(joined(p['P'])) # what lies on one spot must also round to one spot, or a seam opens by a hair
        wide = len(q) > 65535; d = dict(mat=p['mat'], verts=len(q), tris=len(p['I']), lo=lo, size=size, wide=wide, pos=put(np.concatenate([q, np.round(np.clip(p['S'], 0, 1) * 65535)[:, None]], 1).astype('<u2')), nor=put(octa(p['N'])), idx=put(p['I'].astype('<u4' if wide else '<u2')))
        if p.get('U') is not None: d['uvLo'], d['uvSize'], q = to16(p['U']); d['uv'] = put(q.astype('<u2'))
        if p.get('set'): d['set'] = p['set']
        H.append(d)
    C = [dict(part=int(i), tris=len(c), at=put(np.packbits(c, bitorder='little')), **({'set': s} if s else {})) for i, s, c in cuts]
    h = json.dumps({**extra, 'parts': H, 'cut': C}, separators=(',', ':')).encode(); h += b' ' * (-len(h) % 4); os.makedirs(os.path.dirname(path) or '.', exist_ok=True); open(path, 'wb').write(gzip.compress(struct.pack('<I', len(h)) + h + bytes(blob), 9, mtime=0)); return sum(len(p['I']) for p in parts), os.path.getsize(path)
