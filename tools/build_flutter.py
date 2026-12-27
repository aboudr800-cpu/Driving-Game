"""Makes the 400R's blow-off out of the clip the player chose: cuts the engine off its start and lets its end run on.

    python -I tools/build_flutter.py clip.mp3 src/turbo/nismo.wav      (needs numpy, scipy, soundfile)

The clip has the engine pulling until 0.85 s and stops dead at 2.12 s. The last chops are laid on again, each time slower, lower and quieter."""
import sys, numpy as np, soundfile as sf
from scipy.signal import butter, sosfiltfilt
x, sr = sf.read(sys.argv[1]); x = x.mean(1); x = sosfiltfilt(butter(2, 110, 'high', fs=sr, output='sos'), x)
low = sosfiltfilt(butter(4, 750, 'high', fs=sr, output='sos'), x); w = np.clip((np.arange(len(x)) / sr - 1.0) / .22, 0, 1); x = low * (1 - w) + x * w  # the engine still hums under the first chops
y = x[int(.85 * sr):int(2.10 * sr)].copy(); y[:int(.012 * sr)] *= np.linspace(0, 1, int(.012 * sr))
hiss = lambda a: sosfiltfilt(butter(2, 1500, 'high', fs=sr, output='sos'), a)  # what the ear follows here
env = lambda a: np.convolve(np.abs(a), np.hanning(int(.02 * sr)), 'same'); fade = int(.06 * sr)
last = x[int(1.40 * sr):int(2.08 * sr)]
def whistle(a): F = np.abs(np.fft.rfft(a * np.hanning(len(a)), 65536)); f = np.fft.rfftfreq(65536, 1 / sr); F[(f < 2000) | (f > 6500)] = 0; return f[F.argmax()]
for _ in range(2):
    slow = whistle(last[2 * fade:5 * fade]) / whistle(y[-3 * fade:]); print('whistle', round(whistle(y[-3 * fade:])), 'slower by', round(slow, 3))  # so the whistle carries on falling from where it was
    s = np.interp(np.arange(0, len(last) - 1, 1 / slow), np.arange(len(last)), last); a = env(y)[-3 * fade:]; a = a - a.mean(); e = env(s)  # join where the chops fall together
    score = [np.corrcoef(a, e[k:k + 3 * fade])[0, 1] for k in range(0, int(.25 * sr), 20)]; k = int(np.argmax(score)) * 20 + 2 * fade; s = s[k:k + int(.42 * sr)]; w = np.sin(np.linspace(0, np.pi / 2, fade))
    s = s * np.sqrt((hiss(y)[-5 * fade:] ** 2).mean() / (hiss(s)[:5 * fade] ** 2).mean()); print('joined at', round(len(y) / sr, 2), 'match', round(max(score), 2)); y = np.concatenate([y[:-fade], y[-fade:] * w[::-1] + s[:fade] * w, s[fade:]])
t = np.arange(len(y)) / sr; y *= np.where(t < 1.15, 1, np.exp(-(t - 1.15) * 2.6)); n = int(.25 * sr); y[-n:] *= np.cos(np.linspace(0, np.pi / 2, n)) ** 2
y *= .9 / np.abs(y).max(); sf.write(sys.argv[2], y, sr, 'PCM_16'); print('seconds', round(len(y) / sr, 2), 'loudness', round(20 * np.log10(np.sqrt((y[:int(1.2 * sr)] ** 2).mean())), 1))
