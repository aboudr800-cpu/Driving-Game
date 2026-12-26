"""Builds the Lamborghini's backfires (pops/svj-NN.wav, pops/svj.json) and, if missing, a low boom for the other cars (pops/boom-N.wav).
Usage: build_backfires.py revs.wav out_dir   (the recording of an SVJ banging off its limiter listed in CREDITS.md)

The backfires are whole pieces of the recording, left as they are: a bang there is no short crack but a roar that starts at once,
holds for up to a quarter of a second and gurgles away. Only the ends are faded, and the pieces are evened out in loudness."""
import json, sys, wave, numpy as np, soundfile as sf
from math import gcd
from pathlib import Path
from scipy.signal import resample_poly
SR = 44100; rng = np.random.default_rng(12)
# Start, end of the bang itself, end of its tail, in seconds; small to big. The next bang may cut in once the first is over.
AT = [(5.372, 5.400, 5.500), (4.574, 4.600, 4.640), (6.108, 6.145, 6.195), (6.196, 6.240, 6.420), (6.888, 6.925, 6.955), (8.475, 8.560, 8.615), (8.028, 8.120, 8.230), (8.795, 8.895, 8.915),
      (9.175, 9.215, 9.245), (4.646, 4.730, 5.020), (6.942, 7.060, 7.260), (7.783, 7.880, 8.020), (6.006, 6.070, 6.105), (8.236, 8.340, 8.470), (8.915, 9.065, 9.170), (4.326, 4.500, 4.570),
      (9.412, 9.580, 9.640), (7.280, 7.440, 7.525), (6.593, 6.750, 6.880), (9.645, 9.860, 10.100), (5.508, 5.880, 5.995)]
def save(name, y): w = wave.open(f'{sys.argv[2]}/{name}.wav', 'w'); w.setparams((1, 2, SR, 0, 'NONE', '')); w.writeframes((np.clip(y, -1, 1) * 32767).astype('<i2').tobytes()); w.close()
x, r = sf.read(sys.argv[1], always_2d=True); g = gcd(SR, r); x = resample_poly(x.mean(1), SR // g, r // g)
for f in Path(sys.argv[2]).glob('svj-*.wav'): f.unlink()
long = []
for i, (a, b, c) in enumerate(AT):
    p = x[int((a - .012) * SR):int((a + .03) * SR)]; e = np.abs(p); a = a - .012 + max(0, np.argmax(e > .45 * e.max()) - 40) / SR  # to the very start of the bang
    y = x[int(a * SR):int(c * SR)].copy(); t = np.arange(len(y)) / SR; end = t[-1] - t; y *= np.minimum(1, t / .0007) * np.minimum(1, end / min(.09, .5 * (c - b) + .015)) ** 1.5
    y *= .30 / np.sqrt((y[:int((b - a) * SR)] ** 2).mean()); save(f'svj-{i:02}', y); long.append(round(b - a, 3)); print(i, round(c - a, 2), 'peak', round(np.abs(y).max(), 2))
Path(sys.argv[2], 'svj.json').write_text(json.dumps(long) + '\n')
for i in range(3):
    n = int(.36 * SR); t = np.arange(n) / SR; f = 62 + 75 * np.exp(-t / .028); v = rng.standard_normal(n); hum = np.convolve(v, np.hanning(180) / 90, 'same'); y = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / .06) + hum * 3 * np.exp(-t / .04)
    Path(sys.argv[2], f'boom-{i}.wav').exists() or save(f'boom-{i}', .97 * np.tanh(1.8 * y * np.minimum(1, t / .0015)) * np.minimum(1, (t[-1] - t) / .06))
