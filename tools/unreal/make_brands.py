"""Real labels for the beer bottles and real packs for the wall behind the clerk, cut out of the models fetch_people.py brings (goods.py: LABELS). Nothing is drawn here.
    python tools/unreal/make_brands.py unreal/Import/People/goods        writes labels/label_*.png and neck_*.png (clear where the glass shows), caps.png, packs.png"""
import io, json, os, struct, sys
import numpy as np
from PIL import Image
from scipy.ndimage import map_coordinates
SRC, OUT = sys.argv[1], os.path.dirname(os.path.abspath(__file__)) + '/labels'
def tex(n, i): b = open(f'{SRC}/{n}.glb', 'rb').read(); L = struct.unpack('<I', b[12:16])[0]; g = json.loads(b[20:20 + L]); v = g['bufferViews'][g['images'][i]['bufferView']]; o = 28 + L + v.get('byteOffset', 0); return np.asarray(Image.open(io.BytesIO(b[o:o + v['byteLength']])).convert('RGBA')).astype('f4')[::-1] / 255
def take(a, x, y): return np.stack([map_coordinates(a[..., c], [y - .5, x - .5], order=1 if c == 3 else 3, mode='nearest') for c in range(4)], -1).clip(0, 1)
def save(n, a, **k): Image.fromarray((a.clip(0, 1) * 255 + .5).astype('u1'), 'RGBA').save(f'{OUT}/{n}.png', optimize=True)
W, H, MM = 2048, 896, 2048 / 191.6                                                                                # once round the bottle, 84 mm high
gx, gy = np.meshgrid((np.arange(W) + .5) / MM - 95.8, (np.arange(H) + .5) / H * 84); nw, nh = 1024, 512; na, nv = np.meshgrid((np.arange(nw) + .5) / nw * 360 - 180, (np.arange(nh) + .5) / nh); soft = lambda d: np.clip(d + .5, 0, 1)
# ---- Corona Extra: printed on the glass, what the law wants said on its back
c = tex('corona', 0); c[..., 3] = np.clip((c[..., 3] - .30) / .4, 0, 1); f = 72 / 306.; front = take(c, 575 + gx / f, 628 + (gy - 5) / f); front[..., 3] *= (np.abs(gx) < 34) & (gy > 4.5) & (gy < 78); t = (gy - 5.3) / 71.8; paper = ((t > 0) & (t < 1) & (np.abs(gx) < np.where(t < .5, 28.4 + 5.0 * t / .5, 33.4 - 5.0 * (t - .5) / .5)))[..., None]; front = np.where(paper, np.concatenate([front[..., :3] * front[..., 3:] + np.array([.72, .55, .24]) * (1 - front[..., 3:]), np.ones_like(gx)[..., None]], -1), front * [1, 1, 1, 0]); b = (gx + 191.6) % 191.6 - 95.8; back = take(c, 172 + b / .235, 600 + (gy - 4) / .235); back[..., 3] *= (np.abs(b) < 27) & (gy < 80); lab = np.where(np.abs(gx)[..., None] < 40, front, back); save('label_corona', lab); save('neck_corona', np.zeros((8, 16, 4), 'f4'))
# ---- Heineken: a photograph of the bottle, unrolled; only its paper is kept, the glass is ours
h = tex('heineken', 0); half = 191.6 / 2; u = (gx + half / 2) % half - half / 2; q = (u / 38) ** 2; X = 193 + u / 38 * 181; Y = 478 + (gy - 4) / 76 * 416; lab = take(h, X, Y); lab[..., 3] = soft((Y - (489 + 40 * q)) / 1.2) * soft(((886 - 36 * q) - Y) / 1.2) * soft((38 - np.abs(u)) * MM); save('label_heineken', lab)
a = (na + 90) % 180 - 90; Y = 150 + nv * 245; hw = 84 + (Y - 150) / 245 * 40; X = 194 + a / 90 * hw * .86; lab = take(h, X, Y); q = (a / 90) ** 2; lab[..., 3] = soft((Y - 158 - 4 * q) / 1.2) * soft((388 - 60 * q * q - Y) / 1.2); save('neck_heineken', lab)
# ---- Bud Light: a sheet of blue paper, not quite round the bottle, and a band about its neck
l = tex('budlight', 1); f = 82 / 1024.; lab = take(l, 505 + np.clip(gx / f, -480, 480), gy / 84 * 1024); lab[..., 3] = soft((78 - np.abs(gx)) * MM); save('label_budlight', lab)
l = tex('budlight', 3); g = l[262:762, 340:688]; lab = take(np.pad(l, 0), 512 + np.clip((na + 60) % 120 - 60, -45, 45) / 45 * 190, 250 + (nv - .30) / .52 * 520); lab[..., 3] = soft((nv - .28) * nh) * soft((.84 - nv) * nh); save('neck_budlight', lab)
# ---- crown caps: Heineken's as photographed; the others carry their own marks on their own colours
k = np.ones((1024, 1024, 4), 'f4'); x, y = np.meshgrid(np.arange(512) - 255.5, np.arange(512) - 255.5)
c0 = np.ones((512, 512, 4), 'f4') * [.93, .92, .88, 1]; m = take(c, 172 + x / 512 * 290, 650 + y / 512 * 290 + 6); m[..., 3] *= (np.abs(x) < 215) & (np.abs(y) < 125); c0[..., :3] = c0[..., :3] * (1 - m[..., 3:]) + m[..., :3] * m[..., 3:]; k[:512, :512] = c0
k[:512, 512:] = take(h, 854 + x / 255 * 158, 185 + y / 255 * 158); k[512:, :512] = take(l, 512 + x * 1.35, 512 + y * 1.35 * 1.35); k[512:, 512:] = c0; save('caps', k)
# ---- cigarette packs: six in a row, a front each
P = np.ones((512, 2048, 4), 'f4'); w = 341; mar, cam, spi, cha = tex('marlboro', 0), tex('camel', 3), tex('spirit', 0), tex('chapman', 2); u, v = np.meshgrid((np.arange(w + 1) + .5) / w, (np.arange(512) + .5) / 512)
box = lambda t, x0, x1, y0, y1, u=u, v=v: take(t, x0 + u * (x1 - x0), y0 + v * (y1 - y0)); red = box(mar, 114, 474, 2, 412); camel = np.where(v[..., None] < .27, box(cam, 360, 146, 712, 634, u, v / .27), box(cam, 374, 138, 1000, 722, u, (v - .27) / .73)); spirit = take(spi, 1004 - v * 466, 27 + u * 294)
for i, t in enumerate((red, camel, spirit, box(cha, 4, 1020, 4, 1020), red, camel)): x0 = round(2048 * i / 6); P[:, x0:x0 + w + 1] = t[:, :2048 - x0]
save('packs', P)
