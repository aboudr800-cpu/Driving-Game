"""Turns the vehicles of the browser game's traffic (src/scenery/traffic.bin, credited in CREDITS.md) into parts for Unreal: SM_Car_<kind>.rmesh for those that stand, SM_Body_<kind> and SM_Axle_<kind>_<n> for those that drive, their pictures T_Car<layer>_C.png and cars.json.
    python tools/unreal/traffic_parts.py src/scenery/traffic.bin unreal/Import/City
A vehicle looks along +X, its right side is +Y and its wheels stand at height 0. In a picture's alpha 1 is paint, 0 glass and a half neither."""
import gzip, io, json, struct, sys, numpy as np
from PIL import Image
from city_parts import keep, paint
r = gzip.decompress(open(sys.argv[1], 'rb').read()); OUT = sys.argv[2]; n = struct.unpack('<I', r[:4])[0]; D = json.loads(r[4:4 + n]); b = r[4 + n:]; out, moving = [], []; used = set()
for m in D['models']:
    if '~' in m['name']: continue
    q = np.frombuffer(b, '<u2', m['verts'] * 4, m['pos']).reshape(-1, 4); at = np.array(m['lo']) + q[:, :3] / 65535. * np.array(m['size']); N = np.frombuffer(b, 'i1', m['verts'] * 4, m['nor']).reshape(-1, 4)[:, :3] / 127.; uv = np.frombuffer(b, '<i2', m['verts'] * 2, m['uv']).reshape(-1, 2) / 4096.; I = np.frombuffer(b, '<u2', m['tris'] * 3, m['idx']).reshape(-1, 3).astype(int); turn = lambda v: np.stack([-v[:, 2], v[:, 0], v[:, 1]], 1); at, N = turn(at), turn(N); N /= np.linalg.norm(N, axis=1, keepdims=True).clip(1e-6)
    face = -np.cross(at[I[:, 1]] - at[I[:, 0]], at[I[:, 2]] - at[I[:, 0]]); wrong = (face * N[I].sum(1)).sum(1) < 0
    if wrong.mean() > .5: I = I[:, ::-1]; wrong = ~wrong
    layer = q[I[:, 0], 3]; slots = np.unique(layer); used |= set(slots.tolist()); V = np.c_[at, N, uv].astype('<f4'); parts = [I[layer == s] for s in slots]
    def save(name, keep_):  # the triangles asked for, and only the corners they use
        ps = [(k, p) for k, p in ((k, I[(layer == k) & keep_]) for k in slots) if len(p)]; use = np.unique(np.concatenate([p.ravel() for _, p in ps])); new = np.zeros(len(V), int); new[use] = np.arange(len(use))
        keep(f'{OUT}/{name}.rmesh', b'RMSH' + struct.pack('<2i', len(use), len(ps)) + b''.join(f'Car{k}'.encode().ljust(64, b'\0') + struct.pack('<i', p.size) for k, p in ps) + V[use].tobytes() + np.concatenate([new[p] for _, p in ps]).astype('<i4').tobytes()); moving.append(dict(file=name, slots=[f'Car{k}' for k, _ in ps]))
    hub = np.frombuffer(b, '<f4', m['verts'] * 3, m['hub']).reshape(-1, 3).round(2); on = hub[I[:, 0]]; save('SM_Body_' + m['name'], on[:, 2] == 0)  # one that drives: its body, and each pair of wheels where it belongs on it
    for k, h in enumerate(sorted({tuple(q) for q in on[on[:, 2] > 0].tolist()}, key=lambda q: q[1])): save(f"SM_Axle_{m['name']}_{k}", (on == np.array(h, on.dtype)).all(1))
    keep(f"{OUT}/SM_Car_{m['name']}.rmesh", b'RMSH' + struct.pack('<2i', len(V), len(parts)) + b''.join(f'Car{k}'.encode().ljust(64, b'\0') + struct.pack('<i', p.size) for k, p in zip(slots, parts)) + V.tobytes() + np.concatenate(parts).astype('<i4').tobytes())
    out.append(dict(file='SM_Car_' + m['name'], slots=[f'Car{s}' for s in slots], length=round(m['length'], 2), width=round(m['width'], 2))); print(m['name'], m['tris'], 'triangles, %.1f%% look the other way' % (100 * wrong.mean()), 'x %.2f to %.2f' % (at[:, 0].min(), at[:, 0].max()))
for k in sorted(used): a, l = D['images'][k]; paint(Image.open(io.BytesIO(b[a:a + l])).convert('RGBA'), f'{OUT}/T_Car{k}_C.png')
json.dump(dict(models=out, moving=moving, letters=D['letters'], pictures=sorted(used)), open(f'{OUT}/cars.json', 'w'), indent=1)
