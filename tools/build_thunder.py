"""Cuts the thunder in src/ambience from five public-domain recordings: build_thunder.py <folder of downloaded mp3s>
Each starts just before its crack, is brought to one loudness, has its harshest peaks rounded off, and fades out. Needs numpy and ffmpeg."""
import glob, os, subprocess, sys, numpy as np
R = 32000; TAKES = [('near-0', 446753, .3, 15), ('near-1', 194364, 14.2, 13), ('near-2', 434359, 1.2, 14), ('far-0', 267550, 4.6, 14), ('far-1', 347562, .2, 15)]
for name, take, start, long in TAKES:
    a = np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', '-i', glob.glob(f'{sys.argv[1]}/{take}_*.mp3')[0], '-ac', '1', '-ar', str(R), '-f', 'f32le', '-'], capture_output=True, check=True).stdout, 'f4')
    h = R // 100; w = a[int(start * R):][:int(4 * R)]; e = np.sqrt((w[:len(w) // h * h].reshape(-1, h) ** 2).mean(1)); at = int(start * R) + max(0, int(np.argmax(e > e.max() * .12)) - 6) * h if name[0] == 'n' else int(start * R)
    b = a[at:at + int(long * R)].astype(float); f = np.fft.rfftfreq(len(b), 1 / R); b = np.fft.irfft(np.fft.rfft(b) / np.sqrt(1 + (28 / np.maximum(f, .1)) ** 4), len(b))
    k = int(.4 * R); c = np.cumsum(b * b); s = np.sqrt((c[k:] - c[:-k]).max() / k); b = .9 * np.tanh(b * .22 / s / .9); n = len(b); t = np.arange(n) / R; b *= np.minimum(1, t / (.03 if name[0] == 'n' else .4)) * np.clip((long - t) / 5, 0, 1) ** 1.5
    out = f'src/ambience/thunder-{name}.mp3'; subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'f32le', '-ar', str(R), '-ac', '1', '-i', '-', '-b:a', '64k', out], input=b.astype('f4').tobytes(), check=True)
    print(name, 'crack at %.2f s' % (np.argmax(abs(b) > .3 * abs(b).max()) / R), 'peak %.2f' % abs(b).max(), os.path.getsize(out) // 1000, 'kB')
