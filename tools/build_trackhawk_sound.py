"""Measures the Trackhawk's sound from two recordings, inside and outside, and writes src/engines/trackhawk.json.

    python -I tools/build_trackhawk_sound.py <folder with inside.wav and outside.wav, 44.1 kHz> src/engines/trackhawk.json

Both start at idle, pull through the gears and then slow down. The supercharger turns 11.65 whines per engine turn, which
pins the engine speed exactly. Inside reaches 5,900 rpm and outside 4,100: outside, the top is built from the inside
recording, retuned by the difference between the two where both were recorded."""
import base64, json, sys
import numpy as np, wave
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from engine_measure import SR, HOP, windows, measure, envelope, moved
WHINE = 11.65; folder, out = Path(sys.argv[1]), sys.argv[2]


def load(n):
    w = wave.open(str(folder / f'{n}.wav')); return np.frombuffer(w.readframes(-1), np.int16).reshape(-1, w.getnchannels()).astype(float) / 32768


def revs(x, lo=650, hi=6600):
    """Engine speed 100 times a second, from how well the tones line up."""
    N = 8192; M = 5000; win = np.hanning(N); pad = np.pad(x, ((N // 2, N), (0, 0))); n = len(x) // HOP; f1 = SR / (4 * N); k = np.ones(401) / 401; R = np.exp(np.linspace(np.log(lo), np.log(hi), 1100)); q = np.arange(-14, 15); j = np.arange(1100)
    L = np.log(np.array([sum(np.abs(np.fft.rfft(pad[i * HOP:i * HOP + N, c] * win, 4 * N)[:M]) ** 2 for c in range(x.shape[1])) for i in range(n)]) + 1e-9); L = np.clip(L - np.array([np.convolve(np.pad(s, 200, mode='edge'), k, 'valid') for s in L]), -1, 5)
    at = lambda o: L[:, np.minimum(np.round(R * o / 60 / f1).astype(int), M - 1)] * (R * o / 60 / f1 < M - 1); ws = {4: 2, 3: 1.3, 5: 1.3, 1.5: .8, 2.5: 1, 2: .6, 1: .4, 3.5: .6, 6: .6, 5.5: .6, 8: 1, WHINE: 2.5, 2 * WHINE: 1.5}
    sc = sum(w * at(o) for o, w in ws.items()) / sum(ws.values()) - .06 * sum(at(o) for o in (4.25, 3.75, 2.75, 3.25, 5.25, WHINE - .6, WHINE + .6)); D = sc[0].copy(); B = []
    for t in range(1, n): c = np.stack([np.where((j + a >= 0) & (j + a < 1100), D[np.clip(j + a, 0, 1099)], -1e9) - .015 * abs(a) for a in q]); b = c.argmax(0); D = sc[t] + c[b, j]; B.append(np.clip(j + q[b], 0, 1099))
    p = [D.argmax()]
    for b in B[::-1]: p.append(b[p[-1]])
    return R[np.array(p[::-1])]


b64 = lambda v, top: base64.b64encode(np.clip(np.round(255 + 51 * np.log10(np.maximum(v, 1e-9) / top)), 0, 255).astype('u1').tobytes()).decode()
db = lambda v: round(float(20 * np.log10(v + 1e-9)), 1); total = lambda r: np.sqrt((r[0] ** 2).sum()); f = np.linspace(20, 11000, 1100)
LOOPS = [750, 1100, 1500, 2000, 2600, 3100, 3700, 4300, 5000, 5700, 6300]
idle = {'inside': (1.3, 2.05), 'outside': (1.9, 2.75)}; pull = {'inside': (2.2, 9.9), 'outside': (3.1, 14.6)}; slow = {'inside': (12.5, 20.2), 'outside': (20, 23)}; got = {}; phase = {}
for view in idle:
    x = load(view); rpm = revs(x); a, b = [int(v * 100) for v in idle[view]]; rpm[:b] = 750; t = np.arange(len(rpm)) / 100; slope = np.gradient(np.convolve(np.pad(rpm, 7, mode='edge'), np.ones(15) / 15, 'valid')) * 100; X, when = windows(x, rpm, fire=8); short = windows(x[:b * HOP + 9000], rpm, m=4, fire=8)
    up = lambda w: (np.interp(w, t, slope) > 60) & (w > pull[view][0]) & (w < pull[view][1]); dn = lambda w: (np.interp(w, t, slope) < -60) & (w > slow[view][0]) & (w < slow[view][1]); still = lambda w: (w > idle[view][0]) & (w < idle[view][1] - .33)  # clear of the launch
    g = got[view] = {False: {}, True: {}}
    for off, use in ((False, up), (True, dn)):
        for ref in LOOPS:
            r = measure(*short, rpm, ref, still, m=4, spread=.3, hum=2 * WHINE, least=2) if ref == 750 else measure(X, when, rpm, ref, use, spread=.08, hum=2 * WHINE)
            # At idle and off the gas much of the noise is wind, road and room, which the game adds itself.
            if r: near = np.sqrt(np.convolve(np.pad(r[0] ** 2, 6, mode='edge'), np.ones(13) / 13, 'valid')); r = (np.maximum(r[0], .15 * near), *r[1:]); g[off][ref] = (r[0], r[1] * (.35 if ref == 750 else .6 if off else 1), np.array(r[3])); print('@', view, 'slowing' if off else 'pulling', ref, 'cycles', r[2], 'level', db(total(r)), 'whine', [round(db(w) - db(total(r)), 1) for w in r[3]], 'half turns 1-10', [int(db(v / r[0].max())) for v in r[0][:10]], 'firing x2, noise', int(db(r[0][15] / r[0].max())), int(db(np.sqrt((r[1][:40] ** 2).sum()) / total(r))))
    w = np.where((np.abs(np.interp(when * 100, np.arange(len(rpm)), rpm) / 3700 - 1) < .08) & up(when))[0]; phase[view] = np.angle(X[0][w][:, np.arange(1, 1001) * 6].sum(0))
# How the outside differs from the inside where both were heard pulling.
both = [r for r in LOOPS if r > 2500 and r in got['inside'][False] and r in got['outside'][False]]; ins, outs = got['inside'], got['outside']; print('@ both views at', both)
tone = np.mean([np.log(envelope(outs[False][r][0], r, f) / envelope(ins[False][r][0], r, f)) for r in both], 0); air = np.mean([np.log(np.interp(f, np.arange(1, len(outs[False][r][1]) + 1) * r / 120, outs[False][r][1]) / np.interp(f, np.arange(1, len(ins[False][r][1]) + 1) * r / 120, ins[False][r][1])) for r in both], 0); hum = np.mean([np.log(outs[False][r][2] / ins[False][r][2]) for r in both], 0)
def retune(r, ref): k = lambda v: np.arange(1, len(v) + 1) * ref / 120; return r[0] * np.exp(np.interp(k(r[0]), f, tone)), r[1] * np.exp(np.interp(k(r[1]), f, air)), r[2] * np.exp(hum)
def fill(g, ref):
    """An engine speed that was not caught long enough: mixed from the nearest one either side, or moved from the nearest."""
    have = sorted(g); lo, hi = max((h for h in have if h < ref), default=None), min((h for h in have if h > ref), default=None); go = lambda h: (*moved(h, g[h][0], g[h][1], ref), g[h][2])
    if lo is None or hi is None: return go(lo or hi)
    a, b = go(lo), go(hi); w = np.log(ref / lo) / np.log(hi / lo); return tuple(np.exp(np.log(p + 1e-9) * (1 - w) + np.log(q + 1e-9) * w) for p, q in zip(a, b))
for off in (False, True):
    ins[off] = {r: ins[off].get(r) or fill(ins[off], r) for r in LOOPS}
for r in LOOPS:
    if r > max(outs[False]): outs[False][r] = retune(ins[False][r], r)
real = {k: set(outs[k]) for k in (False, True)}
for off in (False, True): outs[off] = {r: outs[off].get(r) or fill({h: outs[off][h] for h in real[off]}, r) for r in LOOPS}
# Outside, the same engine must keep its voice all the way up. Past 4,000 rpm the inside recording's beat differs, so most of
# the top comes from the outside's own best-recorded speeds, and every speed is evened out with its neighbours, beat by beat.
own = {r: outs[False][r] for r in (3100, 3700)}; mix = lambda a, b, w: tuple(np.exp(np.log(p + 1e-9) * (1 - w) + np.log(q + 1e-9) * w) for p, q in zip(a, b)); even = lambda r, k: (r[0] * k, r[1] * k, r[2] * k)
for r, w in ((4300, .55), (5000, .75), (5700, .7), (6300, .65)):
    up = moved(3700, *own[3700][:2], r); two = moved(3100, *own[3100][:2], r); mine = (*mix(even((*up, own[3700][2]), 1 / total(up)), even((*two, own[3100][2]), 1 / total(two)), .35)[:2], own[3700][2] / total(own[3700])); o = outs[False][r]; outs[False][r] = even(mix(even(o, 1 / total(o)), mine, w), total(o))
for off in (False, True):
    g = {r: even(v, 1 / total(v)) for r, v in outs[off].items()}; loud = np.array([20 * np.log10(total(outs[off][r])) for r in LOOPS]); fit = np.polyval(np.polyfit(np.log(LOOPS), loud, 2), np.log(LOOPS)); new = {}
    for i, r in enumerate(LOOPS):
        A = np.log(g[r][0] + 1e-6); n = min(len(A), 60); near = [np.log(g[LOOPS[j]][0] + 1e-6)[:60] for j in (i - 1, i + 1) if 0 < j < len(LOOPS) and i > 0]
        for q in near: m = min(n, len(q)); A[:m] = A[:m] + .27 * (q[:m] - np.log(g[r][0] + 1e-6)[:m])
        A = np.exp(A); h = np.arange(1, len(A) + 1) * r / 120; hn = np.arange(1, len(g[r][1]) + 1) * r / 120
        A = A * 10 ** ((5 / (1 + (h / 210) ** 3) - 3 / (1 + (2600 / h) ** 3)) / 20)  # the exhaust's rumble, which a small microphone loses, and less glare
        A[0] = min(A[0], .22 * A.max()); A[1] = min(A[1], .4 * A.max())  # no boom on the slowest beats
        N = g[r][1]; N = np.minimum(N, 1.3 * np.median([np.interp(hn, np.arange(1, len(g[q][1]) + 1) * q / 120, g[q][1]) for q in (2600, 3100, 3700, 5000)], 0)) * .5 / np.sqrt(1 + (hn / 3000) ** 2)  # wind and road, which the game adds itself
        new[r] = even((A, N, np.minimum(g[r][2], [.28, .11, .06])), 10 ** ((.4 * loud[i] + .6 * fit[i]) / 20))
    outs[off] = new
result = {}
for view, g in got.items():
    top = max(total(g[False][r]) for r in LOOPS); result[view] = dict(phase=base64.b64encode(np.round(phase[view] / np.pi * 127).astype('i1').tobytes()).decode(), loops=[])
    for off in (False, True):
        for r in LOOPS: A, N, W = g[off][r]; m = max(A.max(), N.max()); result[view]['loops'].append(dict(rpm=r, off=off, level=db(total(g[off][r]) / top), whine=[db(w / total(g[off][r])) for w in W], A=b64(A, m), N=b64(N, m)))
        print('@', view, 'slowing' if off else 'pulling', [(l['rpm'], l['level'], l['whine']) for l in result[view]['loops'] if l['off'] == off])
open(out, 'w').write(json.dumps(result, separators=(',', ':'))); print('@ size', len(json.dumps(result)) // 1024, 'KB')
