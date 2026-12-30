"""The race park's own pictures, all worked out here: the pebbles of the gravel beds and the wire of the fences. Part of park_parts.py.
    python tools/unreal/park_pictures.py unreal/Import/ParkParts [look]        look: also a small picture to check them by"""
import json, os, sys, numpy as np
from PIL import Image
from scipy.spatial import cKDTree
def srgb(c): c = np.clip(c, 0, 1); return np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055)
def save(out, name, a): Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype('u1'), 'RGBA').save(f'{out}/{name}.png', compress_level=4)

def pebbles(out, n=2048, metres=1.6):
    """River gravel, 8 to 25 mm, two layers of it, each stone round, turned its own way and of its own colour. Repeats every 1.6 m. T_Pebbles_C: colour and height; T_Pebbles_M: slope, roughness, shade."""
    r = np.random.default_rng(11); y, x = np.mgrid[0:n, 0:n].astype('f4') * (metres / n); high = np.full((n, n), -.012, 'f4'); colour = np.full((n, n, 3), (.16, .125, .085), 'f4'); at = np.column_stack([x.ravel(), y.ravel()])
    tints = np.array([(.60, .52, .40), (.50, .42, .31), (.66, .61, .52), (.42, .36, .29), (.55, .43, .29), (.36, .33, .30), (.70, .66, .58)])
    for layer, (gap, low) in enumerate(((.0165, -.007), (.0150, .0), (.0285, .001))):  # jittered squares, so that no two stones share a place
        k = int(round(metres / gap)); gap = metres / k; i, j = np.meshgrid(np.arange(k), np.arange(k)); c = (np.column_stack([i.ravel(), j.ravel()]) + .5 + r.uniform(-.42, .42, (k * k, 2))) * gap; much = r.random(len(c)) < (1, .92, .30)[layer]; c = c[much]; m = len(c)
        a = r.uniform(0, np.pi, m); long = gap * r.uniform(.44, .72, m); wide = long * r.uniform(.62, .95, m); tall = wide * r.uniform(.5, .8, m); own = tints[r.integers(0, len(tints), m)] * r.uniform(.72, 1.12, (m, 1)); up = low + r.uniform(-.002, .002, m); square = r.uniform(2, 2.9, m)
        near = cKDTree(np.mod(c, metres), boxsize=metres).query(np.mod(at, metres), 3, workers=-1)[1]
        for q in range(3):
            s = near[:, q]; d = at - c[s]; d -= np.round(d / metres) * metres; ca, sa = np.cos(a[s]), np.sin(a[s]); u = np.abs(d[:, 0] * ca + d[:, 1] * sa) / long[s]; v = np.abs(d[:, 1] * ca - d[:, 0] * sa) / wide[s]; e = u ** square[s] + v ** square[s]; h = np.where(e < 1, up[s] + tall[s] * np.sqrt(np.maximum(0, 1 - e)), -1).reshape(n, n); on = h > high; high[on] = h[on]; colour[on] = own[s].reshape(n, n, 3)[on]
    step = metres / n; gx = (np.roll(high, -1, 1) - np.roll(high, 1, 1)) / (2 * step); gy = (np.roll(high, -1, 0) - np.roll(high, 1, 0)) / (2 * step); ln = np.sqrt(1 + (gx * .55) ** 2 + (gy * .55) ** 2)
    import scipy.ndimage as nd
    open_ = np.clip(1 - np.maximum(0, nd.gaussian_filter(high, 9, mode='wrap') - high) * 95, .22, 1) * np.clip(1 - np.maximum(0, nd.maximum_filter(high, 7, mode='wrap') - high) * 40, .45, 1); veins = nd.gaussian_filter(r.random((n, n)).astype('f4'), 1.2, mode='wrap'); veins = 1 + (veins - veins.mean()) * 1.6
    lin = np.clip(colour * veins[..., None], 0, 1) * (.75 + .25 * open_[..., None]); tall = (high - high.min()) / np.ptp(high); save(out, 'T_Pebbles_C', np.dstack([srgb(lin), tall])); save(out, 'T_Pebbles_M', np.dstack([-gx * .55 / ln * .5 + .5, -gy * .55 / ln * .5 + .5, np.full((n, n), .82), open_])); return [round(float(v), 5) for v in lin.mean((0, 1))]

def wire(out, n=512):
    """Chain link: half a metre of it, ten meshes across, woven, galvanised. T_Wire_C: colour, and in its fourth channel where the wire is; T_Wire_M: slope, roughness, shade."""
    y, x = (np.mgrid[0:n, 0:n].astype('f4') + .5) / n * 10; a, b = x + y, x - y; high = np.zeros((n, n), 'f4'); nx, ny = high.copy(), high.copy(); w = .075  # the wire is 3.5 mm thick
    for u, v, sx, sy in ((a, b, .7071, .7071), (b, a, .7071, -.7071)):
        d = u - np.round(u); up = .5 + .5 * np.cos(np.pi * (v + np.round(u))); h = np.where(np.abs(d) < w, .35 + .4 * up + .25 * np.sqrt(np.maximum(0, 1 - (d / w) ** 2)), 0); on = h > high; high[on] = h[on]; nx[on] = (d / w * sx)[on]; ny[on] = (d / w * sy)[on]
    save(out, 'T_Wire_C', np.dstack([np.full((n, n, 3), .72) * (.6 + .4 * high[..., None]), np.clip((high > 0).astype('f4'), 0, 1)])); save(out, 'T_Wire_M', np.dstack([nx * .4 + .5, ny * .4 + .5, np.full((n, n), .42), .7 + .3 * high]))

def make(out): os.makedirs(out, exist_ok=True); wire(out); info = dict(Pebbles=dict(size=1.6, mean=pebbles(out))); json.dump(info, open(f'{out}/pictures.json', 'w'), indent=1); return info
if __name__ == '__main__':
    print(make(sys.argv[1]))
    if 'look' in sys.argv: c, m = (np.asarray(Image.open(f'{sys.argv[1]}/T_Pebbles_{k}.png'), 'f4') / 255 for k in 'CM'); l = np.clip((m[..., 0] * 2 - 1) * .5 + (m[..., 1] * 2 - 1) * .35 + .75, 0, 1.3) * m[..., 3]; Image.fromarray((np.clip(c[..., :3] * l[..., None] ** .5, 0, 1) * 255).astype('u1')).crop((0, 0, 900, 700)).save(f'{sys.argv[1]}/look.png')
