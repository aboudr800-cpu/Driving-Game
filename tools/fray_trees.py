"""Second step for the 3D trees: every branch picture from bake_trees3d.py ends in ragged tips instead of a straight cut.
    python -I tools/fray_trees.py baked_dir src/scenery/trees
"""
import glob, json, os, shutil, sys
import numpy as np
from PIL import Image

src, out = sys.argv[-2:]; rnd = np.random.default_rng(7)
def noise(h, w, cell): return np.array(Image.fromarray(rnd.random((h // cell + 3, w // cell + 3)).astype(np.float32)).resize((w + cell, h + cell), Image.BICUBIC))[:h, :w]
for f in sorted(glob.glob(f'{src}/*0.json') + glob.glob(f'{src}/*1.json')):
    name = os.path.basename(f)[:-5]; j = json.load(open(f)); a = np.array(Image.open(f'{src}/{name}.webp').convert('RGBA')); S = a.shape[0]; pos, uv = np.array(j['pos']), np.array(j['uv']); dense = name[0] in 'fy'; grow = 1.2 if dense else 1.06
    for i in range(j['cards']):
        q = uv[i * 4:i * 4 + 4] * S; x0, x1, y0, y1 = int(round(q[:, 0].min())), int(round(q[:, 0].max())), int(round(q[:, 1].min())), int(round(q[:, 1].max())); h, w = y1 - y0, x1 - x0
        v, u = np.meshgrid((np.arange(h) + .5) / h * 2 - 1, (np.arange(w) + .5) / w * 2 - 1, indexing='ij'); t = np.arctan2(v, u); k = rnd.random(3) * 6.3
        reach = 1 + .09 * np.sin(3 * t + k[0]) + .08 * np.sin(7 * t + k[1]) + .06 * np.sin(13 * t + k[2]); e = (np.abs(u) ** 2.6 + np.abs(v) ** 2.6) ** (1 / 2.6) / reach
        rough = (noise(h, w, 22) - .5) * .5 + (noise(h, w, 8) - .5) * .4 + (noise(h, w, 3) - .5) * .22; keep = np.clip(((1. if dense else 1.12) - e + rough * (1 if dense else .5) - .16 * dense) / .05, 0, 1); a[y0:y1, x0:x1, 3] = a[y0:y1, x0:x1, 3] * keep
        p = pos[i * 4:i * 4 + 4]; m = p.mean(0); pos[i * 4:i * 4 + 4] = m + (p - m) * grow
    j['pos'] = np.round(pos, 4).tolist(); json.dump(j, open(f'{out}/{name}.json', 'w'), separators=(',', ':')); Image.fromarray(a).save(f'{out}/{name}.webp', quality=78, method=5, exact=True); shutil.copy(f'{src}/{name}_n.webp', f'{out}/{name}_n.webp'); print(name, os.path.getsize(f'{out}/{name}.webp'))
