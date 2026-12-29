"""Turns the canyon's scans, which the browser game has already (src/scenery/canyon), into pictures for Unreal: colour with height, then slope, roughness and shade, as make_surfaces.py does for the forest.
    python tools/unreal/canyon_surfaces.py src/scenery/canyon unreal/Import/Surfaces"""
import json, os, sys, numpy as np
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageFilter
SRC, OUT = sys.argv[1:3]; SCANS = dict(Strata=('strata', 6., .86), Crag=('crag', 6., .84), Dirt=('dirt', 3.7, .92), Gravel=('gravel', 2.3, .9), Scrub=('scrub', 3.1, .92), Masonry=('masonry', 3., .88))
def height(nx, ny):
    """The height whose slopes a normal map holds, worked out through its waves; the picture repeats without a seam, and so does this."""
    h, w = nx.shape; kx, ky = np.meshgrid(np.fft.fftfreq(w), np.fft.fftfreq(h)); k = kx * kx + ky * ky; k[0, 0] = 1; F = (-1j * kx * np.fft.fft2(nx) - 1j * ky * np.fft.fft2(ny)) / k; F *= k > (1.5 / w) ** 2; return np.real(np.fft.ifft2(F))
def one(item):
    name, (file, size, rough) = item; c = Image.open(f'{SRC}/{file}.webp').convert('RGB'); wide = c.size[0]; n = np.asarray(Image.open(f'{SRC}/{file}_n.webp').convert('RGB'), 'f4') / 127.5 - 1; h = height(-n[..., 0] / np.maximum(n[..., 2], .2), n[..., 1] / np.maximum(n[..., 2], .2)); lo, hi = np.percentile(h, (1, 99)); h = np.clip((h - lo) / (hi - lo), 0, 1); H = Image.fromarray((h * 255).astype('u1'))
    near = np.asarray(H.filter(ImageFilter.GaussianBlur(9)), 'f4') / 255; shade = np.clip(1 - np.maximum(near - h, 0) * 2.6, .25, 1); C = np.dstack([np.asarray(c), np.asarray(H.resize(c.size, Image.BICUBIC))]); Image.fromarray(C, 'RGBA').save(f'{OUT}/T_{name}_C.png', compress_level=2)
    grain = np.asarray(c.convert('L').resize(H.size), 'f4') / 255; M = np.dstack([n[..., 0] * .5 + .5, .5 - n[..., 1] * .5, np.clip(rough + (grain - grain.mean()) * .25, 0, 1), shade]); Image.fromarray((np.clip(M, 0, 1) * 255 + .5).astype('u1'), 'RGBA').save(f'{OUT}/T_{name}_M.png', compress_level=2)
    v = np.asarray(c.resize((512, 512)), 'f4') / 255; lin = np.where(v < .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4); return name, dict(size=size, mean=[round(float(q), 5) for q in lin.mean((0, 1))], rough=rough)
if __name__ == '__main__':
    with ThreadPoolExecutor(3) as pool: made = dict(pool.map(one, SCANS.items()))
    f = f'{OUT}/surfaces.json'; d = json.load(open(f)); d.update(made); json.dump(d, open(f, 'w'), indent=1); print(made)
