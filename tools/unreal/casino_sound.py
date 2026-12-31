"""What one hears in the casino without anybody near: people talking all over the room, glasses, chips, slot machines further off, quiet music. Made here, but for the music, which is the game's own Cat Caffe (Snabisch, CC0). One loop: its last quarter of a second is its first again.
    python tools/unreal/casino_sound.py        writes tools/unreal/ambience/casino.wav, which make_ambience.mjs puts beside the others (numpy, scipy and ffmpeg)"""
import os, subprocess, wave, numpy as np
from scipy.signal import butter, fftconvolve, lfilter, sosfilt
R, LONG = 24000, 48.; N = int(LONG * R); HERE = os.path.dirname(os.path.abspath(__file__)); r = np.random.default_rng(12); T = np.arange(N) / R
def add(out, at, x): i = (int(at * R) + np.arange(len(x))) % N; out[i] += x  # round the end to the beginning: a loop
def ring(fs, dies, long=.6): t = np.arange(int(long * R)) / R; return sum(a * np.sin(2 * np.pi * f * t + r.random() * 6) * np.exp(-t / (dies / (1 + k * .5))) for k, (f, a) in enumerate(fs)) * np.minimum(1, t / .001)
def peak(x, f, q): w = 2 * np.pi * f / R; a = np.sin(w) / (2 * q); return lfilter([a, 0, -a], [1 + a, -2 * np.cos(w), 1 - a], x)
VOWELS = ((730, 1090, 2440), (530, 1840, 2480), (270, 2290, 3010), (570, 840, 2410), (300, 870, 2240), (660, 1720, 2410), (490, 1350, 1690), (400, 2000, 2550))
def talker(f0, girl): # phrases of syllables: a buzz through the mouth's three resonances, hiss between
    out = np.zeros(N); at = r.random() * 6
    while at < LONG - 1.5:
        lift = r.uniform(.9, 1.15)
        for k in range(r.integers(3, 13)):
            l = r.uniform(.10, .24); n = int(l * R); t = np.arange(n) / R; f = f0 * lift * (1 + .10 * np.sin(k * 1.3 + t * 9) - .012 * k); ph = np.cumsum(f) / R; buzz = 2 * (ph % 1) - 1; v = VOWELS[r.integers(len(VOWELS))]; s = 1.17 if girl else 1.; x = sum(g * peak(buzz, v[i] * s, 7) for i, g in enumerate((1, .7, .35))) * np.hanning(n) ** .6 * r.uniform(.5, 1.1); add(out, at, x)
            if r.random() < .45: h = int(.06 * R); add(out, at + l, peak(r.normal(size=h), r.uniform(2600, 4600), 1.5) * np.hanning(h) * .10)
            at += l * r.uniform(.85, 1.15)
        at += r.exponential(1.7) + .3
    return out
talk = np.zeros(N)
for k in range(34): girl = k % 2; talk += np.roll(talker(r.uniform(165, 230) if girl else r.uniform(88, 135), girl), r.integers(N)) * r.uniform(.25, 1) ** 1.5
talk = sosfilt(butter(2, (170, 2300), 'band', fs=R, output='sos'), np.tile(talk, 2))[N:]; talk /= talk.std()
bits = np.zeros(N)
for _ in range(15): f = r.uniform(2100, 3600); add(bits, r.random() * LONG, ring(((f, 1), (f * 1.53, .6), (f * 2.31, .3)), .16) * r.uniform(.15, .6))  # glasses
for _ in range(46): at = r.random() * LONG; [add(bits, at + i * r.uniform(.035, .07), ring(((r.uniform(2500, 3300), 1), (r.uniform(4800, 6100), .5)), .010, .08) * r.uniform(.12, .5)) for i in range(r.integers(1, 7))]  # chips
C = 523.25 * 2 ** (np.array([0, 2, 4, 7, 9, 12, 14, 16]) / 12)
for _ in range(17): # the machines: all of them in one key, as in real casinos
    at = r.random() * LONG; g = r.uniform(.10, .34); up = r.random() < .5; n = r.integers(4, 13); [add(bits, at + i * .105, ring(((C[(i if up else 7 - i) % 8] * (2 if i > 7 else 1), 1), (C[i % 8] * 2, .25)), .20, .5) * g) for i in range(n)]
raw = subprocess.run(['ffmpeg', '-v', 'error', '-ss', '8', '-t', str(LONG + 3), '-i', os.path.join(HERE, '..', '..', 'public', 'music', 'cat-caffe.mp3'), '-ac', '1', '-ar', str(R), '-f', 'f32le', '-'], capture_output=True, check=True).stdout; m = np.frombuffer(raw, '<f4').astype(float); over = 3 * R; song = m[:N].copy(); u = np.linspace(0, 1, over); song[:over] = song[:over] * np.sqrt(u) + m[N:N + over] * np.sqrt(1 - u); song = sosfilt(butter(2, (110, 3000), 'band', fs=R, output='sos'), np.tile(song, 2))[N:]; song /= song.std()
tail = np.exp(-np.arange(int(1.1 * R)) / R / .20) * r.normal(size=int(1.1 * R)); tail = sosfilt(butter(1, 3200, fs=R, output='sos'), tail); tail /= np.sqrt((tail ** 2).sum()); room = lambda x, dry, wet: x * dry + fftconvolve(np.tile(x, 2), tail)[N:2 * N] * wet  # a large room with carpet
mix = room(talk, .35, .75) * .052 + room(bits, .5, .6) * .16 + room(song, .55, .35) * .036; mix *= .11 / mix.std(); mix = np.tanh(mix * 1.1) / 1.1; mix = np.concatenate([mix, mix[:int(.3 * R)]])
with wave.open(os.path.join(HERE, 'ambience', 'casino.wav'), 'wb') as f: f.setnchannels(1); f.setsampwidth(2); f.setframerate(R); f.writeframes((np.clip(mix, -1, 1) * 32767).astype('<i2').tobytes())
print('%.1f s, loudest %.2f, even %.3f' % (len(mix) / R, np.abs(mix).max(), mix.std()))
