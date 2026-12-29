"""The hundred for the game, out of the model we were given: "(2-sided) $100 US Dollar Bill (Circa 2009)" by Nick Sklias, CC BY 4.0 (sketchfab.com/3d-models/49f31b8a421c4da1b9043fc53c9a5eb0).
Its two sides are photographs of a real one, taken in uneven light, the back off its middle. Here both printed frames are put in the middle with the same margins, and the light is evened out. Nothing is painted and nothing made finer than it was.
    python3 tools/unreal/make_notes.py <hundred.glb>        writes labels/notes/100_a.jpg (front) and 100_b.jpg (back)"""
import io, json, os, struct, sys
import numpy as np
from PIL import Image
from scipy.ndimage import map_coordinates
b = open(sys.argv[1], 'rb').read(); L = struct.unpack('<I', b[12:16])[0]; g = json.loads(b[20:20 + L]); v = g['bufferViews'][g['images'][0]['bufferView']]; o = 28 + L + v.get('byteOffset', 0)
All = np.asarray(Image.open(io.BytesIO(b[o:o + v['byteLength']])).convert('RGB')).astype(float)[::-1] / 255  # it lies upside down in the file
W, H = 1024, 436; MX, MY = 3.6 / 155.97, 3.3 / 66.29                                                          # margins of the real thing
for name, side, (l, t, r, d) in (('a', All[256:, :1024], (22.5, 10.5, 1005.5, 242)), ('b', All[:256, :1024], (28, 22.5, 993, 241))):
    u, w = np.meshgrid((np.arange(W) + .5) / W, (np.arange(H) + .5) / H); x = l + (u - MX) / (1 - 2 * MX) * (r - l); y = t + (w - MY) / (1 - 2 * MY) * (d - t)
    out = np.stack([map_coordinates(side[..., c], [y - .5, x - .5], order=3, mode='mirror') for c in range(3)], -1).clip(0, 1)
    # the light: the paper in every little square, and one smooth slope through it all
    pts = [(i, j, np.percentile(out[j:j + 40, i:i + 40].reshape(-1, 3), 80, axis=0)) for j in range(0, H - 40, 36) for i in range(0, W - 40, 36)]; keep = [q for q in pts if q[2].min() > .45 and np.ptp(q[2]) < .30]
    base = lambda i, j: np.stack([np.ones_like(i), i, j, i * i, i * j], -1); I = np.array([(q[0] + 20) / W * 2 - 1 for q in keep]); J = np.array([(q[1] + 20) / H * 2 - 1 for q in keep]); k = np.linalg.lstsq(base(I, J), np.log([q[2] for q in keep]), rcond=None)[0]
    light = np.exp(base(u * 2 - 1, w * 2 - 1) @ k); out = (out / light * np.array([.835, .835, .80])).clip(0, 1)
    Image.fromarray((out * 255 + .5).astype('u1')).save(f'{os.path.dirname(os.path.abspath(__file__))}/labels/notes/100_{name}.jpg', quality=95)
