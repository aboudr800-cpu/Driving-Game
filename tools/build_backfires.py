"""Builds the Lamborghini's backfires (pops/svj-NN.wav) and, if missing, a low boom for the other cars (pops/boom-N.wav).
Usage: build_backfires.py revs.wav out_dir   (the recording of an SVJ banging off its limiter listed in CREDITS.md)

Each backfire is one or two of the cracks in the recording with the engine's own note taken out, as loud as the rest put together.
Under it sits what a phone cannot record: the blast wave from one to three cylinders, ringing in a short straight pipe."""
import sys, wave, numpy as np, soundfile as sf
from scipy.signal import butter, sosfilt, stft, istft
from scipy.ndimage import median_filter
from pathlib import Path
SR = 44100; rng = np.random.default_rng(12)
def load(f):
    x, r = sf.read(f, always_2d=True); x = x.mean(1); return np.interp(np.arange(0, len(x), r / SR), np.arange(len(x)), x)
def cracks(x):  # tones stay level over time and cracks stand upright across the pitches, which tells the two apart
    F, t, Z = stft(x, SR, nperseg=1024, noverlap=896); m = np.abs(Z); tone, hit = median_filter(m, (1, 41)), median_filter(m, (31, 1)); return istft(Z * np.where(hit > tone, hit ** 2 / (hit ** 2 + tone ** 2 + 1e-12), 0), SR, nperseg=1024, noverlap=896)[1]
AT = [(4.600, .05), (5.395, .04), (6.215, .06), (6.125, .06), (8.815, .05), (8.500, .055), (8.550, .06), (6.900, .075), (8.940, .08), (9.200, .08), (7.545, .125), (9.665, .14)]  # start and length in seconds, small to big
def lift(x, at, long):
    y = x[int(at * SR):int((at + long) * SR)].copy(); e = np.abs(y); i = max(0, np.argmax(e > .3 * e.max()) - 30); y = y[i:]; t = np.arange(len(y)) / SR; y *= np.minimum(1, t / .0004) * np.minimum(1, (t[-1] - t) / (.45 * long)) ** 1.3; return y / np.abs(y).max()
hits = cracks(load(sys.argv[1])); real = [lift(hits, *a) for a in AT]
spec = np.mean([np.abs(np.fft.rfft(r, 4096)) / np.linalg.norm(r) for r in real], 0); spec = np.convolve(spec, np.ones(41) / 41, 'same'); spec /= spec.max()
def gas(n): return np.fft.irfft(np.fft.rfft(rng.standard_normal(n)) * np.interp(np.fft.rfftfreq(n), np.linspace(0, .5, len(spec)), .12 + spec), n)
def low(x, f, k=2): return sosfilt(butter(k, f, 'low', fs=SR, output='sos'), x)
def bang(big, layer):
    n = int((.3 + .22 * big) * SR); t = np.arange(n) / SR; x = np.zeros(n)
    for k, d in enumerate(np.cumsum([0] + [rng.uniform(.004, .015) for _ in range(rng.integers(0, 3))])):  # Friedlander blast waves
        s = np.maximum(t - d, 0); w = rng.uniform(.0008, .0016) * (1 + 1.2 * big); x += (t >= d) * (1 - s / w) * np.exp(-s / w) * (.75 ** k)
    D = int(SR * 2 * rng.uniform(.62, .8) / 480); y = x.copy()  # hot gas: sound runs at about 480 m/s in the pipe
    for k in range(1, 9): y[k * D:] += (-.62) ** k * low(x, 5200 / k, 1)[:n - k * D] * 1.1
    y /= np.abs(y).max(); g = gas(n); g /= np.abs(g).max()
    y += 1.1 * g * np.exp(-t / (.009 + .012 * big)) + .6 * low(g, 3000) * np.exp(-t / (.035 + .03 * big))
    f = 72 + 70 * np.exp(-t / .03); y += (.2 + .24 * big) * np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / (.035 + .035 * big)) * np.minimum(1, t / .002)
    y *= .5 / np.abs(y).max(); r = layer[:n]; y[:len(r)] += 1.1 * r; y /= np.abs(y).max(); y = np.tanh(y * (1.5 + .9 * big))
    for ms, a in ((23, .16), (41, .11), (67, .08), (96, .05)): i = int(ms * rng.uniform(.9, 1.1) * SR / 1000); y[i:] += a * low(y, 1800)[:n - i]  # ground and body
    y *= np.minimum(1, (t[-1] - t) / .06); return sosfilt(butter(2, 38, 'high', fs=SR, output='sos'), y)
def save(name, y): y = y / np.abs(y).max() * .97; w = wave.open(f'{sys.argv[2]}/{name}.wav', 'w'); w.setparams((1, 2, SR, 0, 'NONE', '')); w.writeframes((y * 32767).astype('<i2').tobytes()); w.close()
for i in range(12): save(f'svj-{i:02}', bang(i / 11, real[i % len(real)]))  # small to big
for i in range(3):
    n = int(.36 * SR); t = np.arange(n) / SR; f = 62 + 75 * np.exp(-t / .028); y = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / .06) + .5 * low(rng.standard_normal(n), 420) * 6 * np.exp(-t / .04)
    Path(sys.argv[2], f'boom-{i}.wav').exists() or save(f'boom-{i}', np.tanh(1.8 * y * np.minimum(1, t / .0015)) * np.minimum(1, (t[-1] - t) / .06))
