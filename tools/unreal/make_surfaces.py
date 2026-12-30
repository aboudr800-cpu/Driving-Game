"""Makes the pictures the materials of the road and the ground are built from: scans from Poly Haven (CC0), packed two to a surface, and the slow stains, cracks and ruts of a road.
    python tools/unreal/make_surfaces.py unreal/Import/Surfaces      (about 400 MB is downloaded once; needs numpy, scipy, pillow)
T_<name>_C is the colour with the height in its fourth channel, T_<name>_M the slope (two channels), roughness and shade. surfaces.json holds each scan's size in metres and its average colour."""
import concurrent.futures as cf, io, json, os, sys, urllib.request, numpy as np
from PIL import Image
from scipy import ndimage as nd
from scipy.spatial import cKDTree
Image.MAX_IMAGE_PIXELS = None; OUT = sys.argv[1]; SMALL = 'small' in sys.argv; RAW = OUT + '/raw'; os.makedirs(RAW, exist_ok=True)
SCANS = dict(Asphalt=('asphalt_pit_lane', '4k', 2.), Needles=('forest_leaves_04', '4k', 1.5), Straw=('forrest_ground_03', '2k', 2.), Moss=('forrest_ground_01', '2k', 2.), Soil=('forest_ground_04', '2k', 3.15), Rock=('rock_face_03', '2k', 4.), Concrete=('concrete_floor_02', '2k', 2.), Stone=('stacked_stone_wall', '2k', 2.))

SKIES = ('overcast_soil_puresky', 'kloofendal_28d_misty_puresky')

def get(url): return urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'asset-fetch/1.0'}), timeout=300).read()
def pick(files, names, res):
    for n in names:
        if n in files: r = files[n].get(res) or files[n].get('2k') or files[n]['1k']; return (r.get('jpg') or r['png'])['url']
def slow(a, part):
    """Blurred over a part of its width, worked out small and enlarged again."""
    n = 256; h, w = a.shape; s = a.reshape(n, h // n, n, w // n).mean((1, 3)); s = nd.gaussian_filter(s, n / part, mode='wrap'); at = lambda k: (np.arange(k) + .5) * n / k - .5; i, j = at(h), at(w); a0, b0 = np.floor(i).astype(int), np.floor(j).astype(int); u, v = (i - a0)[:, None].astype('f'), (j - b0)[None].astype('f'); g = lambda p, q: s[(a0 + p) % n][:, (b0 + q) % n]
    return (g(0, 0) * (1 - v) + g(0, 1) * v) * (1 - u) + (g(1, 0) * (1 - v) + g(1, 1) * v) * u
def scan(job):
    name, (slug, res, size) = job; res = '1k' if SMALL else res; files = None; out = {}
    for part, names in dict(diff=('Diffuse', 'diffuse', 'col_01', 'coll1', 'col1', 'col_1'), nor=('nor_dx',), rough=('Rough',), disp=('Displacement',), ao=('AO',)).items():
        path = f'{RAW}/{slug}_{part}_{res}.img'
        if not os.path.exists(path):
            files = files or json.loads(get('https://api.polyhaven.com/files/' + slug)); url = pick(files, names, res)
            if not url: out[part] = None; continue
            open(path + '.part', 'wb').write(get(url)); os.replace(path + '.part', path)
        im = Image.open(path); a = np.asarray(im).astype('f'); out[part] = a / (65535. if a.max() > 255 else 255.)
    c = out['diff'][..., :3]; h, w = c.shape[:2]; one = lambda a, v: np.full((h, w), v, 'f') if a is None else (a if a.ndim == 2 else a[..., 0]); hgt = one(out['disp'], .5); lo, hi = np.percentile(hgt, (1, 99)); hgt = np.clip((hgt - lo) / max(hi - lo, 1e-4), 0, 1)
    hgt = np.clip(hgt - slow(hgt, 8) + .5, 0, 1)  # only what is small: slow dips are the road's own
    lin = np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4); flat = lin / np.maximum(np.dstack([slow(lin[..., k], 6) for k in range(3)]), 1e-4) * lin.mean((0, 1)); lin = lin * .35 + flat * .65  # bright and dark corners would show as a pattern over a long road
    if name == 'Asphalt': out['nor'] = np.dstack([out['nor'][..., k] - slow(out['nor'][..., k], 24) + .5 for k in (0, 1)])  # a road is flat: the scan leans three degrees, over and over, and headlights, which come in flatter than that, drew a stripe across the road every two metres
    save(f'T_{name}_C', np.dstack([srgb(lin), hgt])); save(f'T_{name}_M', np.dstack([out['nor'][..., :2], one(out['rough'], .8), one(out['ao'], 1.)])); return name, dict(size=size, mean=[round(float(v), 5) for v in np.clip(lin, 0, 1).mean((0, 1))], rough=round(float(one(out['rough'], .8).mean()), 3))
srgb = lambda v: np.where(v <= .0031308, v * 12.92, 1.055 * np.clip(v, 0, 1) ** (1 / 2.4) - .055)
def save(name, a): Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype('u1'), 'RGBA').save(f'{OUT}/{name}.png', compress_level=3)

def sky(name):
    """A photographed sky as it is, and how bright it is on average, so that the level can be lit to a brightness measured outdoors."""
    path = f'{OUT}/{name}.hdr'
    if not os.path.exists(path): open(path + '.part', 'wb').write(get(f'https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/{"1k" if SMALL else "4k"}/{name}_{"1k" if SMALL else "4k"}.hdr')); os.replace(path + '.part', path)
    b = open(path, 'rb').read(); at = b.index(b'\n\n') + 2; end = b.index(b'\n', at); h, w = (int(v) for v in b[at:end].split()[1::2]); p = end + 1; rows = []
    for y in range(h):  # run-length coded, one channel after another
        assert b[p] == 2 and b[p + 1] == 2; p += 4; line = np.empty((4, w), 'u1')
        for c in range(4):
            x = 0
            while x < w:
                n = b[p]
                if n > 128: line[c, x:x + n - 128] = b[p + 1]; x += n - 128; p += 2
                else: line[c, x:x + n] = np.frombuffer(b, 'u1', n, p + 1); x += n; p += n + 1
        if y % 8 == 4: rows.append((y, line[:, ::8].astype('f4')))
    lum = np.stack([(r[:3] * np.array((.2126, .7152, .0722))[:, None]).sum(0) * 2. ** (r[3] - 136) for _, r in rows]); tall = np.cos((np.array([y for y, _ in rows]) / h - .5) * np.pi)[:, None]; up = lum[:len(lum) // 2]; t = tall[:len(lum) // 2]
    return name, dict(mean=round(float((up * t).sum() / (t.sum() * lum.shape[1])), 5))

rng = np.random.default_rng(11)
def cloud(h, w, size, power=1.9, stretch=1.):
    """Slow noise that repeats at its edges. size: how many waves the largest shapes make across the picture."""
    fy, fx = np.fft.fftfreq(h)[:, None] * h, np.fft.rfftfreq(w)[None] * w; r = np.hypot(fy / stretch, fx); f = np.where(r < size * .5, 0, np.maximum(r, 1e-6) ** -power); a = np.fft.irfft2(np.fft.rfft2(rng.normal(size=(h, w))) * f, (h, w)); a = nd.zoom(a, 1); rank = (a - a.mean()) / a.std(); return .5 + .5 * np.tanh(rank * .75)
def macro(n):  # four slow noises, 64 m across
    return np.dstack([cloud(n, n, 3, 1.6), cloud(n, n, 5, 1.7), cloud(n, n, 24, 1.5), cloud(n, n, 8, 2.2)])
def wear(w):  # 8 m across the road, 16 m along it
    h = w * 2; px = w / 8.; crack = np.zeros((h, w), 'f'); tar = np.zeros((h, w), 'f')
    def walk(x, y, ang, long, wide, to, wild, split=0.):
        step = .04; pts = []; a = ang
        for k in range(int(long / step)):
            a += rng.normal(0, wild) + (ang - a) * .12; x += np.cos(a) * step; y += np.sin(a) * step; pts.append((x, y))
            if split and rng.random() < split * step: walk(x, y, a + rng.choice((-1, 1)) * rng.uniform(.5, 1.2), long * rng.uniform(.15, .4), wide * .7, to, wild, 0)
        p = np.array(pts); w_ = wide * np.interp(np.arange(len(p)), np.linspace(0, len(p), 12), rng.uniform(.35, 1.3, 12)) * np.sin(np.linspace(.05, np.pi - .05, len(p))) ** .4; fine = np.linspace(0, len(p) - 1, int(long * px * 1.5)); X = np.interp(fine, np.arange(len(p)), p[:, 0]) * px; Y = np.interp(fine, np.arange(len(p)), p[:, 1]) * px; X += np.interp(fine, np.linspace(0, len(p), len(p) * 2), rng.normal(0, .003, len(p) * 2)) * px; Wd = np.interp(fine, np.arange(len(p)), w_) * px / 2
        r = int(np.ceil(Wd.max() + 1)); 
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                i, j = (np.floor(Y).astype(int) + dy), (np.floor(X).astype(int) + dx); d = np.hypot(i + .5 - Y, j + .5 - X); np.maximum.at(to, (i % h, j % w), np.clip(Wd + .5 - d, 0, 1))
    for _ in range(7): walk(rng.uniform(0, 8), rng.uniform(0, 16), np.pi / 2 + rng.normal(0, .12), rng.uniform(2, 9), rng.uniform(.005, .010), crack, .13, .5)     # along the road
    for _ in range(8): walk(rng.uniform(0, 8), rng.uniform(0, 16), rng.normal(0, .15), rng.uniform(1.2, 5), rng.uniform(.004, .009), crack, .15, .35)                 # across it
    for _ in range(3): walk(rng.uniform(0, 8), rng.uniform(0, 16), rng.choice((0, np.pi / 2)) + rng.normal(0, .2), rng.uniform(3, 7), rng.uniform(.05, .08), tar, .10)      # sealed with tar
    g = 48; cells = (np.stack(np.meshgrid(np.arange(g), np.arange(2 * g)), -1).reshape(-1, 2) + rng.uniform(.05, .95, (2 * g * g, 2))) * 8 / g; tree = cKDTree(cells, boxsize=(8, 16)); y, x = np.mgrid[0:h, 0:w]; bend = cloud(h, w, 40, 1.6) - .5; q = np.stack([(x + .5) / px + bend * .10, (y + .5) / px + bend[::-1] * .10], -1).reshape(-1, 2) % (8, 16)
    d = tree.query(q, k=2, workers=-1)[0].reshape(h, w, 2); net = np.clip(1.3 - (d[..., 1] - d[..., 0]) * px * .55, 0, 1) * np.clip((cloud(h, w, 4, 1.8) - .80) * 9, 0, 1); crack = np.maximum(crack, net)                   # broken like a dry lake bed, in places
    ruts = cloud(h, w, 6, 2.4, .35); stain = np.clip(cloud(h, w, 10, 1.35, .3) * .75 + cloud(h, w, 60, 1.2) * .25, 0, 1); drops = np.zeros((h, w), 'f'); k = 500; yy, xx = rng.integers(0, h, k), rng.integers(0, w, k); drops[yy, xx] = rng.uniform(.3, 1, k); drops = nd.maximum_filter(drops, max(1, int(.012 * px)), mode='wrap'); drops = nd.gaussian_filter(drops, .008 * px, mode='wrap'); stain = np.clip(stain * .8 + drops, 0, 1)
    return np.dstack([nd.gaussian_filter(crack, .45, mode='wrap'), nd.gaussian_filter(tar, 1., mode='wrap'), ruts, stain])
with cf.ThreadPoolExecutor(3) as pool: info = dict(pool.map(scan, SCANS.items())); info.update(pool.map(sky, SKIES))
save('T_Macro', macro(512)); save('T_RoadWear', wear(512 if SMALL else 2048)); save('T_White_C', np.ones((8, 8, 4))); save('T_Flat_M', np.ones((8, 8, 4)) * (.5, .5, 1, 1)); info['Macro'] = dict(size=64.); info['RoadWear'] = dict(size=8.); json.dump(info, open(OUT + '/surfaces.json', 'w'), indent=1); print(json.dumps(info))
