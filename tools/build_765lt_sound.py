"""Measures the McLaren 765LT's sound from two recordings, inside and outside, and writes src/engines/mclaren.json.

    python -I tools/build_765lt_sound.py <folder with inside.wav and outside.wav, 44.1 kHz> src/engines/mclaren.json

The V8 fires four times a turn, a clear tone in both. Inside runs from 1,400 to 4,000 rpm, outside from 2,800 to the limiter at
8,500: each is filled in from the other, retuned by the difference between the two where both were recorded.
Only what turns with the engine is kept, so the wind on the outside recording is left behind; the engine's own hiss is taken
from the first seconds, before the car is moving fast."""
import base64, json, sys
import numpy as np, wave
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from engine_measure import SR, HOP, windows, measure, envelope, moved, orders
folder, out = Path(sys.argv[1]), sys.argv[2]


def load(n):
    w = wave.open(str(folder / f'{n}.wav')); return np.frombuffer(w.readframes(-1), np.int16).reshape(-1, w.getnchannels()).astype(float) / 32768


def revs(x, lo, hi):
    """Engine speed 100 times a second, from how well the tones line up."""
    N = 8192; M = 5000; win = np.hanning(N); pad = np.pad(x, ((N // 2, N), (0, 0))); n = len(x) // HOP; f1 = SR / (4 * N); k = np.ones(401) / 401; R = np.exp(np.linspace(np.log(lo), np.log(hi), 1100)); q = np.arange(-22, 23); j = np.arange(1100)
    L = np.log(np.array([sum(np.abs(np.fft.rfft(pad[i * HOP:i * HOP + N, c] * win, 4 * N)[:M]) ** 2 for c in range(x.shape[1])) for i in range(n)]) + 1e-9); L = np.clip(L - np.array([np.convolve(np.pad(s, 200, mode='edge'), k, 'valid') for s in L]), -1, 6)
    at = lambda o: L[:, np.minimum(np.round(R * o / 60 / f1).astype(int), M - 1)] * (R * o / 60 / f1 < M - 1); ws = {4: 4, 8: 1.5, 2: 1, 6: .7, 5: .4, 12: .6}
    sc = sum(w * at(o) for o, w in ws.items()) / sum(ws.values()) - .06 * sum(at(o) for o in (3.75, 4.25)); D = sc[0].copy(); B = []
    for t in range(1, n): c = np.stack([np.where((j + a >= 0) & (j + a < 1100), D[np.clip(j + a, 0, 1099)], -1e9) - .012 * abs(a) for a in q]); b = c.argmax(0); D = sc[t] + c[b, j]; B.append(np.clip(j + q[b], 0, 1099))
    p = [D.argmax()]
    for b in B[::-1]: p.append(b[p[-1]])
    return R[np.array(p[::-1])]


b64 = lambda v, top: base64.b64encode(np.clip(np.round(255 + 51 * np.log10(np.maximum(v, 1e-9) / top)), 0, 255).astype('u1').tobytes()).decode()
db = lambda v: round(float(20 * np.log10(v + 1e-9)), 1); total = lambda r: np.sqrt((r[0] ** 2).sum()); f = np.linspace(20, 11000, 1100); hz = lambda v, r: np.arange(1, len(v) + 1) * r / 120
mix = lambda a, b, w: tuple(np.exp(np.log(p + 1e-9) * (1 - w) + np.log(q + 1e-9) * w) for p, q in zip(a, b)); scale = lambda r, k: (r[0] * k, r[1] * k)
LOOPS = [1000, 1300, 1700, 2200, 2700, 3200, 3800, 4500, 5300, 6200, 7100, 7900, 8500]
span = {'inside': (1250, 4300), 'outside': (2600, 8700)}; heard = {'inside': (7.4, 45), 'outside': (3.1, 15.6)}; got, phase = {}, {}
for view in span:
    x = load(view); a, b = heard[view]; x = x[int(a * SR):int(b * SR)]; rpm = revs(x, *span[view]); t = np.arange(len(rpm)) / 100; X, when = windows(x, rpm, fire=8)
    if '-v' in sys.argv: print(view, [int(v) for v in rpm[::50]])
    slope = np.gradient(np.convolve(np.pad(rpm, 7, mode='edge'), np.ones(15) / 15, 'valid')) * 100; g = got[view] = {False: {}, True: {}}; quiet = {}
    up = lambda w: (np.interp(w, t, slope) > 40) & (np.interp(w, t, slope) < 6000); dn = lambda w: (np.interp(w, t, slope) < -90) & (np.interp(w, t, slope) > -2500)
    for off, use in ((False, up), (True, dn)):
        if off and view == 'outside': continue  # it pulls from start to finish
        for ref in LOOPS:
            r = measure(X, when, rpm, ref, use, spread=.09)
            if r: g[off][ref] = r[:2]; print('@', view, 'slowing' if off else 'pulling', ref, 'cycles', r[2], 'level', db(total(r)), 'hiss', db(np.sqrt((r[1] ** 2).sum()) / total(r)), 'orders', orders(r[0]))
    ref = 3200 if view == 'inside' else 6200; w = np.where((np.abs(np.interp(when * 100, np.arange(len(rpm)), rpm) / ref - 1) < .08) & up(when))[0]; phase[view] = np.angle(X[0][w][:, np.arange(1, 1001) * 6].sum(0))
    if view == 'outside':  # before the wind: how strong the hiss is beside the tones, by frequency
        early = lambda w: up(w) & (w < 2.6); rows = [(r, measure(X, when, rpm, r, early, spread=.12, least=3)) for r in LOOPS]; rows = [(r, m) for r, m in rows if m]; print('@ hiss measured at', [r for r, _ in rows])
        still = np.exp(np.mean([np.log(np.interp(f, hz(m[1], r), m[1]) / envelope(m[0], r, f)) for r, m in rows], 0))
ins, outs = got['inside'], got['outside']; both = [r for r in LOOPS if r in ins[False] and r in outs[False]]; print('@ both views at', both)
tone = np.convolve(np.pad(np.mean([np.log(envelope(outs[False][r][0], r, f) / envelope(ins[False][r][0], r, f)) for r in both], 0), 10, mode='edge'), np.ones(21) / 21, 'valid')
lift = np.mean([np.log(envelope(ins[True][r][0], r, f) / envelope(ins[False][r][0], r, f)) for r in LOOPS if r in ins[True] and r in ins[False]], 0)  # what coasting does to the tone
turned = lambda r, ref, by: tuple(v * np.exp(np.interp(hz(v, ref), f, by)) for v in r[:2])
def fill(g, ref):
    """An engine speed that was not caught long enough: mixed from the nearest one either side, or moved from the nearest."""
    have = sorted(g); lo, hi = max((h for h in have if h < ref), default=None), min((h for h in have if h > ref), default=None); go = lambda h: moved(h, *g[h], ref)
    if lo is None or hi is None: return go(lo or hi)
    return mix(go(lo), go(hi), np.log(ref / lo) / np.log(hi / lo))

own = {r: ins[False][r] for r in (3200,)}; unit = lambda r: scale(r, 1 / total(r))
for r in LOOPS:  # above what was heard inside: half the outside brought indoors, half the inside's own best speed moved up
    if r > 3500 and r in outs[False]: ins[False][r] = mix(unit(turned(outs[False][r], r, -np.clip(tone - tone.mean(), -2, 2))), unit(moved(3200, *own[3200], r)), .45)
for g in (ins, outs): g[False] = {r: g[False].get(r) or fill({k: v for k, v in g[False].items()}, r) for r in LOOPS}
ins[True] = {r: ins[True].get(r) or turned(ins[False][r], r, lift) for r in LOOPS}; outs[True] = {r: turned(outs[False][r], r, lift) for r in LOOPS}
result = {}
for view, g in got.items():
    result[view] = dict(phase=base64.b64encode(np.round(phase[view] / np.pi * 127).astype('i1').tobytes()).decode(), loops=[])
    for off in (False, True):
        g1 = {r: scale(v, 1 / total(v)) for r, v in g[off].items()}
        for i, r in enumerate(LOOPS):
            A = np.log(g1[r][0] + 1e-6)
            for q in (LOOPS[j] for j in (i - 1, i + 1) if 0 <= j < len(LOOPS)): m = min(len(A), len(g1[q][0]), 80); A[:m] += .22 * (np.log(g1[q][0] + 1e-6)[:m] - np.log(g1[r][0] + 1e-6)[:m])  # one voice all the way up, beat by beat
            A = np.exp(A); h = hz(A, r); near = np.sqrt(np.convolve(np.pad(A ** 2, 6, mode='edge'), np.ones(13) / 13, 'valid')); A = np.maximum(A, .3 * near)  # beats that were lost in the noise
            A[0] = min(A[0], .12 * A.max()); A[1] = min(A[1], .3 * A.max()); A[2] = min(A[2], .2 * A.max())  # wind, not engine
            A = A ** (.68 if view == 'inside' else .85); A /= np.sqrt((A ** 2).sum())  # the microphone sat where one tone drowned the rest: brings the others back up
            if view == 'outside': A *= 10 ** ((4 / (1 + (h / 230) ** 3)) / 20); N = envelope(A, r, hz(g1[r][1], r)) * np.interp(hz(g1[r][1], r), f, np.minimum(still, 1.2)); fn = hz(N, r); N *= .5 / np.sqrt(1 + (170 / fn) ** 4) / np.sqrt(1 + (fn / 5000) ** 2)
            else: N = np.minimum(g1[r][1], 1.4 * envelope(A, r, hz(g1[r][1], r))) * .4; fn = hz(N, r); N /= np.sqrt(1 + (120 / fn) ** 4)
            m = max(A.max(), N.max()); result[view]['loops'].append(dict(rpm=r, off=off, level=db(total(g[off][r])), A=b64(A, m), N=b64(N, m)))
        print('@', view, 'slowing' if off else 'pulling', [(l['rpm'], l['level']) for l in result[view]['loops'] if l['off'] == off])
open(out, 'w').write(json.dumps(result, separators=(',', ':'))); print('@ size', len(json.dumps(result)) // 1024, 'KB')
