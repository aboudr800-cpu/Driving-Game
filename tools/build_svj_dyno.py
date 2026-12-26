"""Gives the SVJ's engine, from 3,000 rpm up, the voice of an Aventador at full power on a dyno: two pulls of the recording listed in
CREDITS.md, 2,600 to 7,800 and 2,800 to 8,350 rpm. Rewrites those loops in svj.json: outside, the beats as measured; inside and when
slowing down, which a dyno does not have, the loops already there with the dyno's change of tone. The fans' hiss is left behind.

    python -I tools/build_svj_dyno.py dyno.wav src/engines/svj.json      (needs numpy, soundfile; run once, after build_svj_idle.py)"""
import base64, json, sys
import numpy as np, soundfile as sf
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from engine_measure import SR, HOP, windows, measure, envelope, orders
PULLS = [(1005, 1011.7), (1074.3, 1082)]; R = np.exp(np.linspace(np.log(2300), np.log(9000), 800)); f = np.linspace(20, 11000, 1100)
def revs(x):
    """Engine speed 100 times a second. A pull on a dyno only ever climbs, and steadily."""
    N = 8192; pad = np.pad(x, (N // 2, N)); f1 = SR / 4 / N; j = np.arange(len(R)); q = np.arange(-1, 9); k = np.ones(401) / 401
    L = np.log(np.array([np.abs(np.fft.rfft(pad[i * HOP:i * HOP + N] * np.hanning(N), 4 * N)[:5000]) ** 2 for i in range(len(x) // HOP)]) + 1e-9); L = np.clip(L - np.array([np.convolve(np.pad(s, 200, mode='edge'), k, 'valid') for s in L]), -1, 6)
    at = lambda o: L[:, np.minimum(np.round(R * o / 60 / f1).astype(int), 4999)]; sc = sum(w * at(o) for o, w in {6: 3, 12: 2, 3: 1.2, 9: .7, 18: .8}.items()) / 7.7 - .12 * sum(at(o) for o in (5.25, 5.75, 6.25, 6.75)); D = sc[0].copy(); B = []
    for t in range(1, len(sc)): c = np.stack([np.where((j - a >= 0) & (j - a < len(R)), D[np.clip(j - a, 0, len(R) - 1)], -1e9) - .02 * abs(a - 1) for a in q]); b = c.argmax(0); D = sc[t] + c[b, j]; B.append(np.clip(j - q[b], 0, len(R) - 1))
    p = [D.argmax()]
    for b in B[::-1]: p.append(b[p[-1]])
    return np.convolve(np.pad(R[np.array(p[::-1])], 5, mode='edge'), np.ones(11) / 11, 'valid')
back = lambda s: np.array([10 ** ((v - 255) / 51) if v else 0 for v in base64.b64decode(s)]); pack = lambda v, top: base64.b64encode(np.clip(np.round(255 + 51 * np.log10(np.maximum(v, 1e-9) / top)), 0, 255).astype('u1').tobytes()).decode()
unit = lambda a: a / np.sqrt((a ** 2).sum()); wide = lambda v: np.convolve(np.pad(v, 12, mode='edge'), np.ones(25) / 25, 'valid')
J = json.loads(Path(sys.argv[2]).read_text()); refs = sorted({l['rpm'] for l in J['outside']['loops'] if l['rpm'] >= 3000}); got = {r: [] for r in refs}
for a, b in PULLS:
    x, _ = sf.read(sys.argv[1], start=int(a * SR), stop=int(b * SR), always_2d=True); rpm = revs(x.mean(1)); print('pull', [int(v) for v in rpm[::60]]); X, when = windows(x, rpm)
    for r in refs:
        m = measure(X, when, rpm, r, lambda w: w == w, spread=.07)
        if m: got[r].append(unit(m[0])); print('@', r, 'cycles', m[2], 'hiss', round(20 * np.log10(np.sqrt((m[1] ** 2).sum() / (m[0] ** 2).sum())), 1), orders(m[0]))
new = {r: unit(np.sqrt(np.mean([g[:min(map(len, v))] ** 2 for g in v], 0))) for r, v in got.items() if v}; have = sorted(new); assert len(have) > 6, have
for r in refs:  # one voice all the way up, beat by beat; and beats lost in the noise brought back near their neighbours
    if r not in new: near = min(have, key=lambda h: abs(h - r)); new[r] = new[near].copy(); print('from', near, 'for', r)
even = {}
for i, r in enumerate(refs):
    A = np.log(new[r] + 1e-5); B = A.copy()
    for q in (refs[j] for j in (i - 1, i + 1) if 0 <= j < len(refs)): m = min(len(A), len(new[q])); B[:m] += .2 * (np.log(new[q][:m] + 1e-5) - A[:m])
    A = np.exp(B); near = np.sqrt(np.convolve(np.pad(A ** 2, 6, mode='edge'), np.ones(13) / 13, 'valid')); A = np.maximum(A, .3 * near); A[:4] = np.minimum(A[:4], np.array([.1, .2, .3, .5]) * A.max()); even[r] = unit(A ** .9)
change = {}
for l in J['outside']['loops']:
    r = l['rpm']
    if r in refs and not l['off']: old = back(l['A']); d = wide(np.log(envelope(even[r], r, f) / envelope(np.maximum(old, np.sort(old[old > 0])[len(old) // 20]), r, f))); change[r] = np.clip(d - np.median(d[:600]), -1.2, 1.2)  # its shape, not its loudness
for view in J:
    for l in J[view]['loops']:
        r = l['rpm']
        if r not in refs: continue
        A, N = back(l['A']), back(l['N']); s = np.sqrt((A ** 2).sum()); hz = lambda v: np.arange(1, len(v) + 1) * r / 120
        if view == 'outside' and not l['off']: n = min(len(A), len(even[r])); A2 = np.r_[unit(even[r][:n] * np.exp(-.55 * np.interp(hz(A)[:n], f, change[r]))), unit(A)[n:]]; A2 *= s / np.sqrt((A2 ** 2).sum())  # its microphone lost the deep end: about half of that comes back
        else: A2 = A * np.exp(np.interp(hz(A), f, change[r]) * (.25 if view == 'inside' else .4)); A2 *= s / np.sqrt((A2 ** 2).sum())
        N2 = N * np.clip(np.exp(np.interp(hz(N), f, change[r]) * .4), .5, 1); top = max(A2.max(), N2.max()); l['A'], l['N'] = pack(A2, top), pack(N2, top)
    print(view, 'tone change, dB, by Hz', {int(h): [round(float(np.interp(h, f, change[r])) * 8.7) for r in refs[::3]] for h in (80, 150, 300, 600, 1200, 2500, 5000)}) if view == 'outside' else 0
Path(sys.argv[2]).write_text(json.dumps(J, separators=(',', ':')))
