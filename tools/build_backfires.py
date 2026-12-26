"""Builds the backfires of the Lamborghini and the McLaren (pops/<car>-NN.wav, pops/real.json) and, if missing, a low boom for the other cars (pops/boom-N.wav).
Usage: build_backfires.py svj_flames.wav svj_twin_turbo.wav mclaren_pops.wav out_dir   (the recordings are listed in CREDITS.md)

Each is a real bang or a quick run of them, cut out where the engine is off the gas and left as it is, with its own tail. Beware of the
blocks of roar in recordings of a car held at its limiter: those are the engine revving up again, not backfires."""
import json, sys, wave, numpy as np, soundfile as sf
from math import gcd
from pathlib import Path
from scipy.signal import butter, resample_poly, sosfiltfilt
SR = 44100; rng = np.random.default_rng(12); out = Path(sys.argv[4])
# Recording, start, last bang over, end of the tail, in seconds; small to big. The next one may start once the last bang is over.
F, T, M = 0, 1, 2
AT = dict(svj=[(F, 4.283, 4.30, 4.348), (F, 8.558, 8.58, 8.62), (F, 6.302, 6.32, 6.348), (F, 5.572, 5.61, 5.80), (F, 3.576, 3.60, 3.64), (F, 1.010, 1.03, 1.14), (F, 6.350, 6.45, 6.68), (F, 7.735, 7.76, 7.808), (F, 3.644, 3.68, 3.92),
               (F, 7.812, 7.84, 8.10), (F, 8.623, 8.72, 8.88), (F, 1.186, 1.24, 1.38), (F, 4.448, 4.50, 4.74), (T, 6.428, 6.465, 6.55), (F, 2.656, 2.71, 2.79), (T, 8.995, 9.045, 9.12), (F, 1.733, 1.85, 2.10), (F, 4.350, 4.50, 4.74), (T, 3.916, 3.955, 4.03), (F, 2.656, 2.84, 3.10)],
          mclaren=[(M, .603, .63, .690), (M, .698, .72, .80), (M, .503, .53, .598), (M, .822, .85, .94), (M, 1.500, 1.53, 1.585), (M, 1.452, 1.475, 1.498), (M, .393, .43, .498), (M, 1.292, 1.32, 1.44), (M, 1.144, 1.17, 1.28), (M, 1.452, 1.53, 1.585), (M, 1.588, 1.64, 1.70), (M, .393, .53, .598), (M, 1.292, 1.53, 1.585), (M, 1.452, 1.64, 1.70)])
def load(f): x, r = sf.read(f, always_2d=True); g = gcd(SR, r); return sosfiltfilt(butter(2, 45, 'high', fs=SR, output='sos'), resample_poly(x.mean(1), SR // g, r // g))
def save(name, y): w = wave.open(str(out / f'{name}.wav'), 'w'); w.setparams((1, 2, SR, 0, 'NONE', '')); w.writeframes((np.clip(y, -1, 1) * 32767).astype('<i2').tobytes()); w.close()
X = [load(f) for f in sys.argv[1:4]]; long = {}
for car, cuts in AT.items():
    for f in out.glob(f'{car}-*.wav'): f.unlink()
    for i, (k, a, b, c) in enumerate(cuts):
        x = X[k]; p = np.abs(x[int((a - .008) * SR):int((a + .02) * SR)]); s = max(0, np.argmax(p > .35 * p.max()) - 60) / SR + a - .008  # to the very start of the bang
        y = x[int(s * SR):int(c * SR)].copy(); t = np.arange(len(y)) / SR; end = t[-1] - t; y *= np.minimum(1, t / .0012) * np.minimum(1, end / max(.02, .7 * (c - b))) ** 1.4
        e = np.sqrt(np.convolve(y ** 2, np.ones(882) / 882, 'valid').max()); y *= .34 / e; y = np.where(np.abs(y) > .7, np.sign(y) * (.7 + .29 * np.tanh((np.abs(y) - .7) / .29)), y)
        save(f'{car}-{i:02}', y); long.setdefault(car, []).append(round(b - s, 3)); print(car, i, round(c - s, 2), 'peak', round(np.abs(y).max(), 2))
(out / 'real.json').write_text(json.dumps(long) + '\n')
for i in range(3):
    n = int(.36 * SR); t = np.arange(n) / SR; f = 62 + 75 * np.exp(-t / .028); v = rng.standard_normal(n); hum = np.convolve(v, np.hanning(180) / 90, 'same'); y = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / .06) + hum * 3 * np.exp(-t / .04)
    (out / f'boom-{i}.wav').exists() or save(f'boom-{i}', .97 * np.tanh(1.8 * y * np.minimum(1, t / .0015)) * np.minimum(1, (t[-1] - t) / .06))
