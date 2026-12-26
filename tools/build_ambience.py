"""Makes the background sounds in src/ambience from three free recordings (see CREDITS.md):
    python -I tools/build_ambience.py city.mp3 freeway.mp3 diesel.mp3 out_dir
city: 26 s of a quiet city at night, going round without a seam. tyres: a steady roar with the tone of cars passing on a freeway.
diesel: a bus engine ticking over. Every file repeats its first and last quarter second, so a loop inside it is seamless wherever the decoder puts it.
"""
import sys
import numpy as np, soundfile as sf
from scipy.signal import butter, resample_poly, sosfiltfilt

city, freeway, diesel, out = sys.argv[-4:]; R, PAD = 44100, 11025; rng = np.random.default_rng(4)
def read(p): x, sr = sf.read(p, always_2d=True); return resample_poly(x, R, sr, axis=0) if sr != R else x
def ring(x, cross):  # melt the end into the beginning
    k = np.sin(np.linspace(0, np.pi / 2, cross))[:, None]; y = x[cross:].copy(); y[-cross:] = y[-cross:] * k[::-1] + x[:cross] * k; return np.roll(y, cross // 2, axis=0)
def save(name, y, peak): y = y / np.abs(y).max() * peak; sf.write(f'{out}/{name}.mp3', np.r_[y[-PAD:], y, y[:PAD]], R, format='MP3', subtype='MPEG_LAYER_III'); print(name, round(len(y) / R, 4), 's rms', round(20 * np.log10(y.std()), 1))
x = read(city)[52 * R:80 * R]; x = sosfiltfilt(butter(2, 45, 'high', fs=R, output='sos'), x, axis=0); save('city', ring(x, 2 * R), .7)
# The tone of the passing cars at their loudest, played by even noise.
m = read(freeway).mean(1); n = 4096; w = np.hanning(n); F = np.array([np.abs(np.fft.rfft(m[i:i + n] * w)) ** 2 for i in range(0, len(m) - n, n // 2)]); loud = F[:, 20:].sum(1); S = np.sqrt(F[loud > np.quantile(loud, .9)].mean(0)); S = np.convolve(S, np.ones(9) / 9, 'same'); N = 4 * R
f = np.fft.rfftfreq(N, 1 / R); mag = np.interp(f, np.fft.rfftfreq(n, 1 / R), S) * (f > 40); save('tyres', np.fft.irfft(mag * np.exp(1j * rng.uniform(0, 2 * np.pi, len(f))), N)[:, None], .7)
x = read(diesel).mean(1, keepdims=True); save('diesel', ring(x, R // 4), .7)
