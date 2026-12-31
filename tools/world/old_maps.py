"""Heights and roads of the maps there are, read out of their .ride files for land.py and roads.py.
    python tools/world/old_maps.py WORK [unreal/Data]"""
import pickle, struct, sys, numpy as np
WORK = sys.argv[1]; DATA = sys.argv[2] if len(sys.argv) > 2 else 'unreal/Data'; out = {}
for name in ('highway', 'canyon', 'racepark'):
    b = open(f'{DATA}/{name}.ride', 'rb').read(); H = struct.unpack('<16i', b[:64]); size, low, step = struct.unpack('<3f', b[64:76]); lines = [struct.unpack('<3i5f', b[96 + 32 * r:128 + 32 * r]) for r in range(H[3])]; o = 96 + 32 * H[3]; points = np.frombuffer(b, np.dtype([('f', '<f4', 9), ('b', 'u1', 4)]), H[2], o)['f']; o += 40 * H[2]
    o += 24 * H[7] + 36 * H[8]; n = H[4]  # things that stand there, yards; then the coarse heights
    out[name] = (size, np.frombuffer(b, '<u2', n * n, o).reshape(n, n) * step + low, points, lines); print(name, size, n, out[name][1].min().round(), out[name][1].max().round())
pickle.dump(out, open(WORK + '/maps.pkl', 'wb'))
