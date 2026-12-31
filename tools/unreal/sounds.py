"""Cuts, levels and packs the real recordings of small things that tools/unreal/sounds/list.txt names, into unreal/Sounds, where the game reads them: sounds.bin (MP3 pieces, one behind the other) and sounds.txt (foley, name, where in it, how long, how loud, where from).
Only needed when list.txt changes; the packed files are in the repository.   python3 tools/unreal/sounds.py [npm=<unpacked game-sound-effects>/public/sounds] [bsb=<folder with files of BigSoundBank>] [wavs=<folder: every take as a WAV, to listen to>]
Needs numpy and ffmpeg. A name none of whose files can be found keeps the takes that are packed already."""
import os, re, subprocess, sys, wave
from concurrent.futures import ThreadPoolExecutor
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__)); PACK = os.path.join(HERE, '../../unreal/Sounds'); RATE = 48000
said = dict(a.split('=', 1) for a in sys.argv[1:])
def run(*args, data=None): return subprocess.run(['ffmpeg', '-v', 'error', *args, '-'], input=data, capture_output=True, check=True).stdout
def spread(t): m = re.search(r'\{(\d+)\.\.(\d+)\}', t); return [t] if not m else [t.replace(m[0], str(n)) for n in range(int(m[1]), int(m[2]) + 1)]
files = [os.path.join(d, f) for d, _, fs in os.walk(said['bsb']) for f in fs if f.lower().endswith(('.wav', '.mp3', '.flac', '.ogg'))] if 'bsb' in said else []


def found(source):
    kind, name = source.split(':', 1)
    if kind == 'npm': p = os.path.join(said.get('npm', ''), name + '.mp3'); return p if 'npm' in said and os.path.exists(p) else None
    return next((f for f in files if re.search(r'(?<!\d)0*' + name.lstrip('0') + r'(?!\d)', os.path.basename(f))), None)


def cut(path, a, b):
    y = np.frombuffer(run('-i', path, '-ac', '1', '-ar', str(RATE), '-f', 'f32le'), '<f4').astype(float); y = y[int(a * RATE):int(b * RATE) if b else None]; y = y - y.mean(); n = RATE // 100
    level = np.sqrt(np.convolve(y * y, np.ones(n) / n, 'same')); on = np.flatnonzero(level > level.max() * .015); y = y[max(0, on[0] - n // 4):on[-1] + n]; fade = min(len(y) // 4, n * 2); y[:24] *= np.linspace(0, 1, 24); y[-fade:] *= np.linspace(1, 0, fade); return y


def take(t, loud):
    source, _, part = t.partition('@'); path = found(source)
    if not path: return None
    a, _, b = part.partition('-'); y = cut(path, float(a or 0), float(b or 0)); y *= .89 / np.abs(y).max(); n = RATE // 25; most = np.sqrt(np.convolve(np.pad(y, n) ** 2, np.ones(n) / n, 'valid').max()); gain = min(loud / most, .6) # by the loudest 40 ms; and no click louder than a door
    mp3 = run('-f', 'f32le', '-ar', str(RATE), '-ac', '1', '-i', 'pipe:0', '-c:a', 'libmp3lame', '-b:a', '128k', '-write_xing', '0', '-id3v2_version', '0', '-f', 'mp3', data=y.astype('<f4').tobytes())
    if 'wavs' in said:
        os.makedirs(said['wavs'], exist_ok=True)
        with wave.open(os.path.join(said['wavs'], re.sub(r'\W', '_', t) + '.wav'), 'wb') as f: f.setnchannels(1); f.setsampwidth(2); f.setframerate(RATE); f.writeframes((y * 32767).astype('<i2').tobytes())
    return mp3, '%.3f' % (len(y) / RATE), '%.4f %s' % (gain, t)


many = ThreadPoolExecutor(4); old = {}; new = []
if os.path.exists(os.path.join(PACK, 'sounds.txt')):
    blob = open(os.path.join(PACK, 'sounds.bin'), 'rb').read()
    for row in open(os.path.join(PACK, 'sounds.txt'), encoding='utf-8'): _, name, at, size, long, words = row.rstrip('\n').split(' ', 5); old.setdefault(name, []).append((blob[int(at):int(at) + int(size)], long, words))
for row in open(os.path.join(HERE, 'sounds/list.txt'), encoding='utf-8'):
    if row[0] == '#' or not row.strip(): continue
    name, loud, *takes = row.split(); all_ = [u for t in takes for u in spread(t)]; made = [(name, *m) for m in many.map(lambda t: take(t, float(loud)), all_) if m]; new += made; got = len(made)
    if not got: new += [(name, *t) for t in old.get(name, [])]
    print('%-14s %2d takes%s' % (name, got or len(old.get(name, [])), '' if got else ' (as they were)' if name in old else ' MISSING'))
os.makedirs(PACK, exist_ok=True); at = 0
with open(os.path.join(PACK, 'sounds.bin'), 'wb') as b, open(os.path.join(PACK, 'sounds.txt'), 'w', encoding='utf-8') as t:
    for name, mp3, long, words in new: b.write(mp3); t.write('foley %s %d %d %s %s\n' % (name, at, len(mp3), long, words)); at += len(mp3)
print('%d takes of %d sounds, %.0f kB' % (len(new), len({n[0] for n in new}), at / 1024))
