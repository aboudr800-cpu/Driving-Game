"""Makes a steady loop of the turbo spooling out of the same clip as build_flutter.py, for the game to play faster and slower.

    python -I tools/build_spool.py clip.mp3 src/turbo/nismo-spool.wav      (needs numpy, scipy, soundfile)

In the clip the whistle climbs from about 3.5 to 7.7 kHz between 0.18 and 0.85 s. It is followed, the clip is stretched so that it stands
still at 5 kHz, and everything of the engine below is left out. Short pieces of that in random order make a loop with no audible repeat."""
import sys, numpy as np, soundfile as sf
from scipy.signal import butter, sosfiltfilt, firwin, fftconvolve
x, sr = sf.read(sys.argv[1]); x = x.mean(1)[int(.18 * sr):int(.86 * sr)]; BASE = 5000; rng = np.random.default_rng(400); N = 2048; H = 256
F = np.fft.rfftfreq(8 * N, 1 / sr); at = np.arange(N // 2, len(x) - N // 2, H); S = np.array([np.log(np.abs(np.fft.rfft(x[a - N // 2:a + N // 2] * np.hanning(N), 8 * N)) + 1e-6) for a in at]); lo = np.searchsorted(F, 3000); hi = np.searchsorted(F, 8200); S = S[:, lo:hi]
D = S[0].copy(); back = []; j = np.arange(hi - lo); q = np.arange(-2, 40)  # the clearest line that only climbs
for s in S[1:]: P = np.stack([np.pad(D, 40, constant_values=-1e9)[j + 40 - k] for k in q]); m = P.argmax(0); D = s + P[m, j]; back.append(np.clip(j - q[m], 0, len(j) - 1))
p = [D.argmax()]
for b in back[::-1]: p.append(b[p[-1]])
f = np.interp(np.arange(len(x)), at, np.polyval(np.polyfit(at / sr, F[lo + np.array(p[::-1])], 4), at / sr)); print('whistle', f[::sr // 10].round())
turn = np.cumsum(f) / BASE; y = np.interp(np.arange(0, turn[-1]), turn, x); t = np.arange(len(y)) / sr  # now it stands still
z = y * np.exp(-2j * np.pi * BASE * t); w = firwin(1601, 60, fs=sr); env = 2 * fftconvolve(z, w, 'same'); tone = (env * np.exp(2j * np.pi * BASE * t)).real
air = sosfiltfilt(butter(4, [2600, 9500], 'band', fs=sr, output='sos'), y - tone); env = env[2000:-2000]; air = air[2000:-2000]; env = env / (.35 * np.abs(env).mean() + .65 * fftconvolve(np.abs(env), np.ones(4001) / 4001, 'same')) * np.abs(env).mean()
rms = lambda a: np.sqrt((np.abs(a) ** 2).mean()); print('tone to air', round(20 * np.log10(rms(tone) / rms(air)), 1), 'dB')
L = 4 * sr; g = int(.16 * sr); h = g // 2; win = np.sin(np.pi * (np.arange(g) + .5) / g); A = np.zeros(L); E = np.zeros(L, complex); W = np.zeros(L); last = 0
for a in range(0, L - h + 1, h):
    i = (a + np.arange(g)) % L; k = rng.integers(0, len(air) - g); A[i] += air[k:k + g] * win; k = rng.integers(0, len(env) - g); e = env[k:k + g] * np.exp(-1j * np.angle(env[k:k + g].mean())); E[i] += e * win ** 2; W[i] += win ** 2
n = np.arange(L) / sr; out = 1.0 * (E / np.maximum(W, .3) * np.exp(2j * np.pi * BASE * n)).real / rms(tone) * rms(tone) + A; out *= .5 / np.abs(out).max(); sf.write(sys.argv[2], out, sr, 'PCM_16'); print('seconds', L / sr, 'loudness', round(20 * np.log10(rms(out)), 1))
