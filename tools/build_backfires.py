"""Builds the Lamborghini's backfires (pops/svj-NN.wav) and a low boom for the other cars (pops/boom-N.wav).
Usage: build_backfires.py outside.wav inside.wav out_dir   (the SVJ recordings listed in CREDITS.md)

The bangs on the SVJ's own gear changes are lifted out of the recordings. They are short and sit under the engine, so each
one is the top layer of a full-size backfire: a blast wave from one to three cylinders, ringing in a short straight pipe,
with the noise of the escaping gas shaped like the recorded bangs."""
import sys, wave, numpy as np, soundfile as sf
from scipy.signal import butter, sosfilt, stft, istft
SR = 44100; rng = np.random.default_rng(12)
def load(f):
    x, r = sf.read(f, always_2d=True); x = x.mean(1); return np.interp(np.arange(0, len(x), r / SR), np.arange(len(x)), x)
def lift(x, at, long):  # what stands out above the engine just before and after
    a = int((at - .15) * SR); y = x[a:a + int(.36 * SR)]; F, t, Z = stft(y, SR, nperseg=384, noverlap=336); m = np.abs(Z); on = (t > .14) & (t < .15 + long + .01)
    bg = np.percentile(m[:, ~on], 75, axis=1, keepdims=True); Z = Z * np.clip(1 - 1.6 * bg / np.maximum(m, 1e-9), 0, 1) * on; _, y = istft(Z, SR, nperseg=384, noverlap=336)
    y = sosfilt(butter(2, 90, 'high', fs=SR, output='sos'), y); e = np.abs(y); i = np.argmax(e > .25 * e.max()); return y[max(0, i - 20):i + int((long + .02) * SR)] / e.max()
out, ins = load(sys.argv[1]), load(sys.argv[2]); real = [lift(out, 10.632, .03), lift(out, 22.79, .025), lift(out, 13.64, .05), lift(ins, 8.35, .02), lift(ins, 14.83, .03)]
spec = np.mean([np.abs(np.fft.rfft(r, 4096)) / np.linalg.norm(r) for r in real[:3]], 0); spec = np.convolve(spec, np.ones(41) / 41, 'same'); spec /= spec.max()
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
    r = layer[:n]; y[:len(r)] += .8 * r; y = np.tanh(y * (1.5 + .9 * big))
    for ms, a in ((23, .16), (41, .11), (67, .08), (96, .05)): i = int(ms * rng.uniform(.9, 1.1) * SR / 1000); y[i:] += a * low(y, 1800)[:n - i]  # ground and body
    y *= np.minimum(1, (t[-1] - t) / .06); return sosfilt(butter(2, 38, 'high', fs=SR, output='sos'), y)
def save(name, y): y = y / np.abs(y).max() * .97; w = wave.open(f'{sys.argv[3]}/{name}.wav', 'w'); w.setparams((1, 2, SR, 0, 'NONE', '')); w.writeframes((y * 32767).astype('<i2').tobytes()); w.close()
for i in range(12): save(f'svj-{i:02}', bang(i / 11, real[i % len(real)]))  # small to big
for i in range(3):
    n = int(.36 * SR); t = np.arange(n) / SR; f = 62 + 75 * np.exp(-t / .028); y = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / .06) + .5 * low(rng.standard_normal(n), 420) * 6 * np.exp(-t / .04)
    save(f'boom-{i}', np.tanh(1.8 * y * np.minimum(1, t / .0015)) * np.minimum(1, (t[-1] - t) / .06))
