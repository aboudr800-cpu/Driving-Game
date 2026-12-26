"""Turns the downloaded CC0 tracks into small, evenly loud MP3s. Usage: build_music.py <folder with downloads> <output folder>"""
import sys, os, numpy as np, soundfile as sf
for f in sorted(os.listdir(sys.argv[1])):
    a, rate = sf.read(os.path.join(sys.argv[1], f), dtype='float32', always_2d=True); a = a[:, :2]
    loud = np.sqrt((a[:len(a) // rate * rate].reshape(-1, rate, a.shape[1]) ** 2).mean((1, 2))); loud = np.percentile(loud, 80)
    a = np.tanh(a * (.16 / loud) / .95) * .95  # same loudness for all, peaks rounded off
    if a.shape[1] == 1: a = np.repeat(a, 2, 1)
    out = os.path.join(sys.argv[2], os.path.splitext(f)[0] + '.mp3'); w = sf.SoundFile(out, 'w', rate, 2, format='MP3', subtype='MPEG_LAYER_III', compression_level=.55, bitrate_mode='CONSTANT')
    for i in range(0, len(a), rate): w.write(a[i:i + rate])
    w.close(); print(os.path.basename(out), f'{len(a) / rate:.0f} s, {os.path.getsize(out) / 1e6:.1f} MB, gain {.16 / loud:.2f}')
