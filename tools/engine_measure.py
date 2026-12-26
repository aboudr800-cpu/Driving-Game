"""Measures engine harmonics from a recording. Shared by build_trackhawk_sound.py and build_765lt_sound.py."""
import numpy as np
SR = 44100; HOP = 441


def windows(x, rpm, m=6, P=2048, fire=12):
    """Resamples so every engine cycle has P samples, then takes the spectrum of m cycles at a time."""
    n = len(x); q = np.arange(n); ph = np.cumsum(np.interp(q / HOP, np.arange(len(rpm)), rpm) / 120 / SR)
    for _ in range(3):  # lock on to the firing tone exactly
        z = (x * np.exp(-2j * np.pi * fire * ph)[:, None]).sum(1); w = np.hanning(2205); w /= w.sum(); z = np.convolve(z, w, 'same')
        d = np.unwrap(np.angle(z)) / (2 * np.pi * fire); d = np.convolve(np.pad(d, 1102, mode='edge'), w, 'same')[1102:-1102]; ph = ph + d; ph = np.maximum.accumulate(ph + q * 1e-12)
    C = int(ph[-1]); at = np.interp(np.arange(C * P) / P, ph, q); win = np.hanning(m * P + 1)[:-1]; X, when = [], []
    for c in range(x.shape[1]):
        z = np.interp(at, q, x[:, c]); X.append(np.array([np.fft.rfft(z[k * P:(k + m) * P] * win)[:P * m // 2] for k in range(0, C - m)]) / win.sum())
    return np.array(X), at[(np.arange(C - m) + m / 2).astype(int) * P] / SR


def measure(X, when, rpm, ref, use, m=6, spread=.05, hum=None, least=5):
    r = np.interp(when * 100, np.arange(len(rpm)), rpm); ok = use(when) & (np.abs(np.log(r / ref)) < spread)
    if ok.sum() < least: return None
    K = min(int(11500 / (ref / 120)), X.shape[2] // m - 1); k = np.arange(1, K + 1); Y = np.abs(X[:, ok])
    A = np.sqrt((np.median(Y[..., k * m], 1) ** 2).mean(0)); N = np.sqrt((np.median(Y[..., k * m + m // 2], 1) ** 2).mean(0))
    if hum:  # a whine that is no harmonic of the engine (hum times each half turn of the crank): measured apart, and kept out of the noise
        j = [np.abs(X[:, ok][..., int(round(hum * h * m)) - 2:int(round(hum * h * m)) + 3]).max(-1) for h in (1, 2, 3)]; W = [np.sqrt((np.median(q, 1) ** 2).mean()) for q in j]; near = np.min([np.abs(k + .5 - hum * h) for h in range(1, 6)], 0) < 1.3; N = np.interp(k, k[~near], N[~near]); A = np.where(np.min([np.abs(k - hum * h) for h in range(1, 6)], 0) < .7, np.minimum(A, np.interp(k, k[~near], A[~near])), A)
    N = np.convolve(np.pad(N, 4, mode='edge'), np.ones(9) / 9, 'valid')
    return np.sqrt(np.maximum(A ** 2 - N ** 2, 0)), N * np.sqrt(m / 1.5), int(ok.sum()), *([W] if hum else [])


orders = lambda A: {o: int(20 * np.log10(A[int(o * 2) - 1] / A.max() + 1e-4)) for o in (.5, 1.5, 3, 4.5, 6, 7.5, 9, 12, 18, 24)}
smooth = lambda v, W=25: np.exp(np.convolve(np.pad(np.log(v + 1e-7), W // 2, mode='edge'), np.ones(W) / W, 'valid'))
def envelope(A, ref, f): k = np.arange(1, len(A) + 1) * ref / 120; return np.interp(f, k, smooth(A, 2 * int(150 / (ref / 120)) // 2 * 2 + 25))
def moved(ref, A, N, to):
    """A nearby engine speed: the harmonics move, while the exhaust's own tone mostly stays put."""
    K = int(11500 / (to / 120)); f = np.arange(1, K + 1) * to / 120; a = np.interp(np.arange(1, K + 1), np.arange(1, len(A) + 1), A, right=A[-20:].mean()); E = envelope(A, ref, np.arange(1, K + 1) * ref / 120)
    return a * (envelope(A, ref, f) / E) ** .6, np.interp(f, np.arange(1, len(N) + 1) * ref / 120, N)
def coast(A, N):  # only where no coasting was recorded
    k = np.arange(1, len(A) + 1); E = np.convolve(np.pad(A, 4, mode='edge'), np.ones(9) / 9, 'valid'); return (A * .62 + E * .38 * (k % 6 != 0)) / (1 + (k / 60) ** 1.2), N * .6
