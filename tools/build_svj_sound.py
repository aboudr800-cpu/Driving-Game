"""Measures the SVJ's sound from two recordings of one run, inside and outside the car, and writes src/engines/svj.json.

    python -I tools/build_svj_sound.py <folder with inside.wav, outside.wav and lp670.wav, 44.1 kHz> src/engines/svj.json

For each engine speed it stores how strong every engine harmonic is, and the noise between them, pulling and coasting.
src/audio.js builds seamless loops from that. The recordings start at 2,400 rpm: slower speeds use a Murcielago's idle
(lp670), with its tone matched to these recordings."""
import base64, json, sys
import numpy as np, wave
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
import track as T
from engine_measure import SR, HOP, windows, measure, orders, envelope, moved, coast
folder, out = Path(sys.argv[1]), sys.argv[2]


def load(n):
    w = wave.open(str(folder / f'{n}.wav')); return np.frombuffer(w.readframes(-1), np.int16).reshape(-1, w.getnchannels()).astype(float) / 32768


def ridge(x, near=None):
    """Engine speed 100 times a second, from how well the tones line up. `near` limits the search to a known run."""
    N = 8192; win = np.hanning(N); pad = np.pad(x, ((N // 2, N), (0, 0))); n = len(x) // HOP; S = []
    for i in range(n): S.append(sum(np.abs(np.fft.rfft(pad[i * HOP:i * HOP + N, c] * win, 4 * N)[:4000]) ** 2 for c in range(x.shape[1])))
    S = np.log(np.array(S) + 1e-9); k = np.ones(601) / 601; S = np.clip(S - np.array([np.convolve(np.pad(s, 300, mode='edge'), k, 'valid') for s in S]), -1, 5); f1 = SR / (4 * N)
    R = np.exp(np.linspace(np.log(2300), np.log(8900), 900)); at = lambda o: S[:, np.minimum(np.round(R * o / 60 / f1).astype(int), 3999)] * (R * o / 60 / f1 < 3999)
    sc = sum(w * at(o) for o, w in {6: 3.5, 3: 1.5, 1.5: .8, 4.5: 1, 7.5: .8, 9: 1.2, 12: 1}.items()) / 9.8 - .05 * sum(at(o) for o in (5.75, 6.25, 2.75, 3.25))
    if near is not None: sc = sc - 60 * np.maximum(0, np.abs(np.log(R[None] / near[:n, None])) - .025)
    D = sc[0].copy(); B = []; J = np.arange(-9, 10); j = np.arange(900)
    for t in range(1, n): c = np.stack([np.where((j + q >= 0) & (j + q < 900), D[np.clip(j + q, 0, 899)], -1e9) - .02 * abs(q) for q in J]); b = c.argmax(0); D = sc[t] + c[b, j]; B.append(np.clip(j + J[b], 0, 899))
    p = [D.argmax()]
    for b in B[::-1]: p.append(b[p[-1]])
    return R[np.array(p[::-1])]


T.load = lambda n: load(n)[:, 0]; import build_engine_loops as old; old.load = T.load
low = []
for a, b, lo, hi, N, targets, sec in [(5.5, 9, 1000, 1250, 16384, [1150], 2.2), (20.6, 22, 1300, 1500, 8192, [1360], .9), (36.4, 41.6, 1900, 3000, 8192, [1950, 2340], .6)]:
    for _, ref, _, _, (_, A, Nn, _) in old.one(('svj', ('lp670', a, b, 12, lo, hi, N, targets, sec))): low.append((ref, A, Nn * .35))
b64 = lambda v, top: base64.b64encode(np.clip(np.round(255 + 2.55 * 20 * np.log10(np.maximum(v, 1e-9) / top)), 0, 255).astype('u1').tobytes()).decode()  # 100 dB in 255 steps

PULL = [2550, 3000, 3500, 4100, 4800, 5500, 6300, 7100, 7800, 8250]; COAST = [3000, 3500, 4100, 4800, 5500, 6300]; result = {}
guide = ridge(load('outside')); late = 26
for view, x in (('outside', load('outside')), ('inside', load('inside'))):
    rpm = guide if view == 'outside' else ridge(x, np.r_[np.full(late, guide[0]), guide]); X, when = windows(x, rpm); slope = np.gradient(np.convolve(np.pad(rpm, 7, mode='edge'), np.ones(15) / 15, 'valid')) * 100
    t = np.arange(len(rpm)) / 100; end = 15.9 if view == 'outside' else 16.2
    up = lambda w: (np.interp(w, t, slope) > 60) & (w < end); dn = lambda w: (np.interp(w, t, slope) < -200) & (w > end) & (w < 25)
    rows = []; phase = None
    for ref in PULL:
        r = measure(X, when, rpm, ref, up); rows.append((ref, False, r[0], r[1])); print('@', view, 'pull', ref, 'cycles', r[2], 'orders dB', orders(r[0]))
    for ref in COAST:
        r = measure(X, when, rpm, ref, dn, spread=.07)
        if r: rows.append((ref, True, r[0], r[1])); print('@', view, 'coast', ref, 'cycles', r[2], 'orders dB', orders(r[0]))
        else: print('@', view, 'coast', ref, 'none')
    have = {r[0] for r in rows if r[1]}; base = next(r for r in rows if r[0] == PULL[0]); l0 = min(low, key=lambda r: abs(r[0] - 2340)); f = np.linspace(20, 11500, 1200)
    eq = np.log(envelope(base[2], base[0], f) / envelope(l0[1], l0[0], f)); eqn = np.log(np.interp(f, np.arange(1, len(base[3]) + 1) * base[0] / 120, base[3]) / np.interp(f, np.arange(1, len(l0[2]) + 1) * l0[0] / 120, l0[2]))
    for ref, A, Nn in low[:3]:
        k = np.arange(1, len(A) + 1) * ref / 120; g = np.exp(np.interp(k, f, np.clip(eq, -5, 5))); h = np.exp(np.interp(k, f, np.clip(eqn, -5, 5))); fall = (ref / base[0]) ** 1.2
        rows.append((round(ref), False, A * g * fall, Nn * h * fall)); rows.append((round(ref), True, *coast(A * g * fall, Nn * h * fall)))
    for ref in PULL:
        if ref not in have:
            src = [r for r in rows if r[1] and r[0] in have]; n = min(src, key=lambda r: abs(np.log(r[0] / ref))); rows.append((ref, True, *moved(n[0], n[2], n[3], ref)))
    j = np.where((np.abs(np.interp(when * 100, np.arange(len(rpm)), rpm) / 7100 - 1) < .05) & up(when))[0]; K = 1000; ph = np.angle((X[0][j][:, np.arange(1, K + 1) * 6] * 1).sum(0))
    result[view] = dict(phase=base64.b64encode((np.round(ph / np.pi * 127)).astype('i1').tobytes()).decode(), loops=[])
    for ref, off, A, Nn in sorted(rows, key=lambda r: (r[1], r[0])): top = max(A.max(), Nn.max()); result[view]['loops'].append(dict(rpm=int(ref), off=off, level=round(float(20 * np.log10(np.sqrt((A ** 2).sum()))), 1), A=b64(A, top), N=b64(Nn, top)))
    print('@', view, 'levels', [(r['rpm'], 'c' if r['off'] else 'p', r['level']) for r in result[view]['loops']])
open(out, 'w').write(json.dumps(result, separators=(',', ':'))); print('@ size', len(json.dumps(result)) // 1024, 'KB')
