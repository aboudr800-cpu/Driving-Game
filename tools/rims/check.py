# Is every exported face fit to be shown? python check.py [ids…] looks at the files the game gets; python check.py --depth [ids…] also cuts styles again at other depths and compares them with the game's formula.
import sys, os, json; from export import unpack, OUT, header; import numpy as np
def loops(E):  # directed edges → closed rings of points
    nxt = {int(a): int(b) for a, b in E}; out = []
    while nxt:
        a, b = nxt.popitem(); L = [a]
        while b in nxt and b != L[0]: L.append(b); b = nxt.pop(b)
        out.append(L)
    return out
def look(i, src=OUT):
    h, parts = unpack(f'{src}/{i}.bin'); P, I, N = parts['face']; bad = []; size = os.path.getsize(f'{src}/{i}.bin'); r = np.hypot(P[:, 0], P[:, 1]); front = -h['depth'] * (1 - np.clip((r - h['r0']) / (h['r1'] - h['r0']), 0, 1)) ** h['p']
    # Faces: not turned round, not squeezed to nothing, lit the way they lie.
    c = P[I]; x = np.cross(c[:, 1] - c[:, 0], c[:, 2] - c[:, 0]); a = np.linalg.norm(x, axis=1); side = np.max([np.linalg.norm(c[:, k] - c[:, k - 1], axis=1) for k in range(3)], 0); thin = a / np.maximum(side, 1e-12); whole = thin > 2e-4; g = x / np.maximum(a, 1e-15)[:, None]; dot = np.einsum('ij,ikj->ik', g, N[I]); worst = np.degrees(np.arccos(np.clip(dot[whole], -1, 1))); turned = int((dot[whole].mean(1) < 0).sum()); off = int((worst.max(1) > 60).sum()); nothing = int((a < 1e-13).sum())
    if turned: bad.append(f'{turned} faces turned round')
    if off > 4: bad.append(f'{off} faces lit over 60 degrees away from how they lie')
    if nothing > len(I) * .002: bad.append(f'{nothing} faces without any area')
    long_ = np.linalg.norm(N, axis=1); assert np.abs(long_ - 1).max() < 1e-3
    # Holes: an edge with one face only may lie deep in a window, a bore or behind the lip, never in the front.
    _, w = np.unique(np.round(P * 1e7), axis=0, return_inverse=True); J = w.ravel()[I]; J = J[(J[:, 0] != J[:, 1]) & (J[:, 1] != J[:, 2]) & (J[:, 0] != J[:, 2])]; E = np.vstack([J[:, [0, 1]], J[:, [1, 2]], J[:, [2, 0]]]); n = len(P); key = E[:, 0] * n + E[:, 1]; back = E[:, 1] * n + E[:, 0]; lone = E[~np.isin(key, back)]; Q = np.zeros((n, 3)); Q[w.ravel()] = P; F = np.zeros(n); F[w.ravel()] = front; R = np.hypot(Q[:, 0], Q[:, 1]); m = lone[:, 0]; under = F - Q[:, 2]
    seen = lone[(np.minimum(under[lone[:, 0]], under[lone[:, 1]]) < .0085) & (R[m] > .0300) & (R[m] < .2222 if h['multi'] else R[m] < .2455)]
    if len(seen): bad.append(f'{len(seen)} open edges in the front, first at {np.round(Q[seen[0, 0]] * 1000, 1).tolist()} mm')
    twice = len(key) - len(np.unique(key))
    if twice > 6: bad.append(f'{twice} edges shared the wrong way')
    # Outlines: the rings the windows end in must not turn to and fro.
    zig = 0; L = [q for q in loops(lone) if len(q) > 12]
    for q in L:
        p = Q[q][:, :2]; d = np.roll(p, -1, 0) - p; keep = np.linalg.norm(d, axis=1) > 2e-4; p = p[keep]; d = np.roll(p, -1, 0) - p; t = np.arctan2(d[:, 1], d[:, 0]); k = np.degrees(np.angle(np.exp(1j * (np.roll(t, -1) - t)))); zig += int(((k * np.roll(k, -1) < 0) & (np.roll(k, -1) * np.roll(k, -2) < 0) & (np.minimum(np.abs(k), np.minimum(np.abs(np.roll(k, -1)), np.abs(np.roll(k, -2)))) > 3.5)).sum())
    if zig: bad.append(f'{zig} zigzags in the outlines')
    if h.get('jump', 9) > .35: bad.append(f"the hollow in the spokes jumps by {h.get('jump', 'an unknown amount')} mm")
    if not 25000 <= len(I) <= 60000: bad.append(f'{len(I)} faces')
    if size > 420 * 1024: bad.append(f'{size // 1024} KB')
    hub = np.abs(P[(r > .0366) & (r < .0373), 2] + h['depth']).max() if ((r > .0366) & (r < .0373)).any() else 0
    if hub > 5e-5: bad.append(f'hub {hub * 1000:.2f} mm off its place')
    return dict(id=i, tris=len(I), kb=size // 1024, windows=len(L), worst=round(float(np.percentile(worst.max(1), 99.9)), 1), bad=bad)
def bend(i):  # the same style cut at other depths, against the formula
    from cnc import cut, S, orient; from catalog import fin; from render import remap; n = next(k for k in S if fin(k) == i); h = header(n); c, (P, I, N, _) = cut(n); f = c.fine; out = []
    for d in (.35 * h['depth'], h['deep']):
        c.depth = d; A, J, M, _ = c.build(); B, K = remap(h, P, N, d); r = np.hypot(P[:, 0], P[:, 1]); top = -h['depth'] * (1 - np.clip((r - h['r0']) / (h['r1'] - h['r0']), 0, 1)) ** h['p'] - P[:, 2] < .004
        if len(A) != len(B): out.append(f'{len(B)} points became {len(A)}'); continue
        e = np.degrees(np.arccos(np.clip((K * M).sum(1), -1, 1))); out.append(f'to {d * 1000:.0f} mm: points {np.abs(A - B).max() * 1e6:.3f} thousandths of a mm, light on the front {np.percentile(e[top], 99):.2f} degrees at 99%, {e[top].max():.2f} most, in the windows {e[~top].max():.1f} most, faces the same: {bool((I == J).all())}')
    return out
if __name__ == '__main__':
    a = sys.argv[1:]; src = os.environ.get('RIMS', OUT); ids = [q for q in a if q[0] != '-'] or [f[:-4] for f in sorted(os.listdir(src)) if f.endswith('.bin') and f != 'caliper.bin']; failed = 0
    if '--depth' in a:
        for i in ids: print(i, *bend(i), sep='\n   ', flush=True)
    else:
        for i in ids: q = look(i, src); failed += bool(q['bad']); print(f"{i:14} {q['tris']:6} faces {q['kb']:4} KB {q['windows']:3} rings  light within {q['worst']:5} deg  {'; '.join(q['bad']) or 'good'}", flush=True)
        print(f'{len(ids) - failed} of {len(ids)} good'); sys.exit(failed > 0)
