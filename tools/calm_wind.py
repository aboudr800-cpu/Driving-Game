"""Turns down the wind and road hiss that was recorded along with an engine: calm_wind.py <car> <dB off the gas> <dB pulling>. Run once, after build_turns.py.

An engine's sound lies on lines half a turn's tone apart; hiss fills the gaps between them. Above 700 Hz what is as loud as the gaps comes down by that
many decibels, and what stands out above it stays. Every loop keeps its length, so it still closes on itself and stays in step with the others."""
import sys, wave
import numpy as np
from pathlib import Path
from scipy.ndimage import median_filter
car, off, on = sys.argv[1], float(sys.argv[2]), float(sys.argv[3])
for f in sorted((Path(__file__).parent.parent / 'src/engines' / car).glob('o*.wav')):
    kind, rpm = f.stem.split('-'); w = wave.open(str(f)); head = w.getparams(); x = np.frombuffer(w.readframes(1 << 24), '<i2') / 32768; Y = np.fft.rfft(x); q = np.fft.rfftfreq(len(x), 1 / head.framerate); P = np.abs(Y) ** 2
    hiss = median_filter(P, max(5, round(int(rpm) / 120 / q[1]))) * 1.44; g = 10 ** (-(off if kind == 'off' else on) / 20); want = 1 - (1 - g) * np.clip((q - 700) / 700, 0, 1)
    Y *= np.sqrt(np.maximum(want ** 2, 1 - (1 - want ** 2) * hiss / np.maximum(P, 1e-20))); y = np.fft.irfft(Y, len(x)); w = wave.open(str(f), 'wb'); w.setparams(head); w.writeframes((np.clip(y, -1, 1) * 32767).astype('<i2').tobytes()); w.close(); print(f.stem, round(float(np.sqrt((y ** 2).sum() / (x ** 2).sum())), 3))
