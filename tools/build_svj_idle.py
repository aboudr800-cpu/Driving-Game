"""Makes the SVJ idle from a recording of one: a seamless loop of the recording itself, src/engines/idle/svj-<rpm>.wav, and in
svj.json the loops just above idle, so the sound keeps its character as the revs lift: at 1,360 and
2,100 rpm from the second recording, a car revved at a standstill, whose first three seconds climb and fall through them.

    python -I tools/build_svj_idle.py idle.wav revs.wav src/engines      (needs numpy and scipy; run after build_svj_sound.py)"""
import base64, json, sys, wave
import numpy as np
from math import gcd
from pathlib import Path
from scipy.signal import resample_poly, butter, sosfiltfilt
sys.path.insert(0, str(Path(__file__).parent))
from engine_measure import SR, HOP, windows, measure, envelope, moved
src, out = sys.argv[1], Path(sys.argv[3]); w = wave.open(src); rate = w.getframerate(); x = np.frombuffer(w.readframes(-1), '<i2').reshape(-1, w.getnchannels()).astype(float) / 32768
loud = np.convolve(np.abs(x).mean(1), np.ones(4800) / 4800, 'same'); on = np.where(loud > .5 * np.median(loud[loud > .001]))[0]; x = x[on[0] + rate // 3:on[-1] - rate // 3]
to = lambda r: resample_poly(x, r // gcd(r, rate), rate // gcd(r, rate), axis=0)
# Engine speed: the twelfth order is the strongest line, near 181 Hz.
y = to(SR); N = 16384; rpm = []
for i in range(0, len(y) - N, HOP): S = sum(np.abs(np.fft.rfft(y[i:i + N, c] * np.hanning(N), 8 * N)) for c in range(y.shape[1])); f = np.arange(len(S)) * SR / 8 / N; k = (f > 168) & (f < 196); rpm.append(5 * f[k][S[k].argmax()])
rpm = np.array(rpm); mid = float(np.median(rpm)); print('length', round(len(y) / SR, 2), 's; rpm', round(mid, 1), 'from', rpm.min().round(), 'to', rpm.max().round())
# The loop: the two moments that match best, a whole number of engine cycles apart, blended over a third of a second.
R = 32000; z = to(R).mean(1); z = sosfiltfilt(butter(2, 25, 'high', fs=R, output='sos'), z); F = R // 3; low = sosfiltfilt(butter(4, 400, fs=R, output='sos'), z); best = (-2,)
for a in range(0, R, 640):
    A = low[a:a + F]; E = len(z) - F; seek = low[E - R:E + F]; c = np.correlate(seek, A, 'valid'); e = np.sqrt(np.convolve(seek ** 2, np.ones(F), 'valid') * (A ** 2).sum()); j = int((c / e).argmax()); best = max(best, (float((c / e)[j]), a, E - R + j))
q, a, b = best; loop = z[a:b].copy(); k = np.linspace(0, 1, F); print('loop', round((b - a) / R, 2), 's, match', round(q, 3))
loop[:F] = z[a:a + F] * np.sqrt(k + (1 - k) * k * (1 - q)) + z[b:b + F] * np.sqrt((1 - k) + (1 - k) * k * (1 - q)) if q < .5 else z[a:a + F] * k + z[b:b + F] * (1 - k)
loop *= .15 / np.sqrt((loop ** 2).mean()); print('peak', np.abs(loop).max().round(2)); d = out / 'idle'; d.mkdir(exist_ok=True)
with wave.open(str(d / f'svj-{round(mid)}.wav'), 'wb') as o: o.setnchannels(1); o.setsampwidth(2); o.setframerate(R); o.writeframes((np.clip(loop, -1, 1) * 32767).astype('<i2').tobytes())
# The loops just above idle.
back = lambda s: np.array([10 ** ((v - 255) / 51) if v else 0 for v in base64.b64decode(s)]); pack = lambda v, top: base64.b64encode(np.clip(np.round(255 + 51 * np.log10(np.maximum(v, 1e-9) / top)), 0, 255).astype('u1').tobytes()).decode()
X, when = windows(y, np.r_[rpm, np.full(40, rpm[-1])]); A, Nn, n = measure(X, when, np.r_[rpm, np.full(40, rpm[-1])], mid, lambda w: w * 0 == 0, spread=.05)[:3]; print('cycles', n)
w = wave.open(sys.argv[2]); rate = w.getframerate(); g = np.frombuffer(w.readframes(-1), '<i2').reshape(-1, w.getnchannels())[int(.85 * rate):int(3.55 * rate)].astype(float) / 32768; g = resample_poly(g, SR // gcd(SR, rate), rate // gcd(SR, rate), axis=0).mean(1)[:, None]
# Its engine speed, from the firing tone and its octaves.
M = 8192; pad = np.pad(g[:, 0], (M // 2, M)); S = np.log(np.array([np.abs(np.fft.rfft(pad[i * HOP:i * HOP + M] * np.hanning(M), 4 * M))[:3000] for i in range(len(g) // HOP)]) + 1e-9); S -= np.array([np.convolve(np.pad(q, 200, mode='edge'), np.ones(401) / 401, 'valid') for q in S]); R1 = np.exp(np.linspace(np.log(850), np.log(4000), 500)); j = np.arange(500)
sc = sum(k * np.clip(S, -1, 6)[:, np.round(R1 * o / 60 * 4 * M / SR).astype(int)] for o, k in {6: 2.5, 12: 1.5, 3: 1, 9: .7, 18: .5, 24: .4, 5: -.5, 7: -.5}.items()); D = sc[0].copy(); B = []; q = np.arange(-7, 8)
for t in range(1, len(sc)): c = np.stack([np.where((j + a >= 0) & (j + a < 500), D[np.clip(j + a, 0, 499)], -1e9) - .1 * abs(a) for a in q]); b = c.argmax(0); D = sc[t] + c[b, j]; B.append(np.clip(j + q[b], 0, 499))
path = [D.argmax()]
for b in B[::-1]: path.append(b[path[-1]])
run = R1[np.array(path[::-1])]; print('revving', [int(v) for v in run[::12]]); X, when = windows(g, run)
got = {}
for r in (1358, 2115):
    m = measure(X, when, run, r, lambda w: w * 0 == 0, spread=.16, least=4); print(r, 'cycles', m and m[2]); got[r] = moved(mid, A, Nn, r) if not m else m[:2]
J = json.loads((out / 'svj.json').read_text()); f = np.linspace(20, 11000, 1100); ref = {v: next(l for l in J[v]['loops'] if l['rpm'] > 2400 and not l['off']) for v in J}
smooth = lambda v: np.convolve(np.pad(v, 30, mode='edge'), np.ones(61) / 61, 'valid')  # part of the way to the tone of the first loop above, so nothing jumps
for v in J:
    J[v]['loops'] = [l for l in J[v]['loops'] if l['rpm'] > 1200]
    for l in J[v]['loops']:
        if l['rpm'] > 2400: continue
        a1, n1 = got[min(got, key=lambda r: abs(r - l['rpm']))]
        e = smooth(np.log(envelope(back(ref[v]['A']), ref[v]['rpm'], f) / envelope(a1, l['rpm'], f))); e = (e - np.median(e)) * (.6 if l['rpm'] > 1900 else .35) * (1 if v == 'inside' else .8); a1, n1 = (s * np.exp(np.interp(np.arange(1, len(s) + 1) * l['rpm'] / 120, f, np.clip(e, -1.1, 1.1))) for s in (a1, n1))
        top = max(a1.max(), n1.max()); l['A'], l['N'] = pack(a1, top), pack(n1, top)
(out / 'svj.json').write_text(json.dumps(J, separators=(',', ':')))
