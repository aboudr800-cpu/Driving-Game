"""Puts sharper photographs into src/scenery/kit.bin without rebuilding its models (see CREDITS.md for where they come from):
    python -I tools/sharpen_kit.py kit.bin ground_dir facade_zip_dir out.bin road_dir
The road itself is far sharper: four 4K pictures, about a millimetre to the pixel, which go into road_dir on their own.
Ground surfaces: 2K pictures; their second picture holds the surface's slope in red and green and its roughness in blue.
Building fronts: each of the eight has a 2K colour picture, a 1K one of night light, roughness and metal, and a 1K one of slope and depth.
"""
import gzip, io, json, struct, sys, zipfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image

src, ground, fronts, out, road = sys.argv[-5:]
raw = gzip.decompress(open(src, 'rb').read()); n = struct.unpack('<I', raw[:4])[0]; head = json.loads(raw[4:4 + n]); base = 4 + n
old = [raw[base + a:base + a + l] for a, l in head['images']]; names = head['names']; start = min(a for a, _ in head['images']); data = raw[base:base + start]
def webp(im, q): b = io.BytesIO(); im.convert('RGB').save(b, 'WEBP', quality=q, method=5, exact=True); return b.getvalue()
tex = lambda f, m: Image.open(f'{ground}/{f}_{m}.jpg')
def surface(f, size, k=''):  # slope and roughness together
    a, r = tex(f, 'nor_gl' + k).convert('RGB').resize((size, size), Image.LANCZOS), tex(f, 'rough' + k).convert('L').resize((size, size), Image.LANCZOS); x, y, _ = a.split(); return Image.merge('RGB', (x, y, r))
jobs = {}
for name, f, size, q in (('grass', 'leafy_grass', 2048, 66), ('floor', 'forest_ground_04', 2048, 64), ('rock', 'marble_cliff_05', 2048, 76)):
    jobs[name] = lambda f=f, size=size, q=q: webp(tex(f, 'diff').resize((size, size), Image.LANCZOS), q); jobs[name + '_n'] = lambda f=f: webp(surface(f, 1024 if f in ('leafy_grass', 'forest_ground_04') else 2048), 74)
for name, f in (('asphalt', 'asphalt_04'), ('worn', 'asphalt_02')):
    jobs[name] = lambda f=f: webp(tex(f, 'diff_4k'), 74); jobs[name + '_n'] = lambda f=f: webp(surface(f, 4096, '_4k'), 74)
jobs['concrete'] = lambda: webp(tex('concrete_layers_02', 'diff'), 78); jobs['concrete_n'] = lambda: webp(tex('concrete_layers_02', 'nor_gl').convert('RGB'), 78)
def front(i, f, part):
    z = zipfile.ZipFile(f'{fronts}/F{f}.zip'); get = lambda k: next((Image.open(io.BytesIO(z.read(n))) for n in z.namelist() if n.endswith(f'_{k}.jpg') or n.endswith(f'_{k}.png')), None); L = lambda im, d=0: (im.convert('L') if im else Image.new('L', (8, 8), d)).resize((1024, 1024), Image.LANCZOS)
    if part == 'c': return webp(get('Color').resize((2048, 2048), Image.LANCZOS), 78)
    if part == 'm': return webp(Image.merge('RGB', (L(get('Emission')), L(get('Roughness'), 200), L(get('Metalness')))), 78)
    d = get('Displacement'); d = np.asarray(d.convert('I') if d.mode.startswith('I') else d.convert('L')).astype(float); lo, hi = np.percentile(d, [.5, 99.5]); d = Image.fromarray((np.clip((d - lo) / max(hi - lo, 1), 0, 1) * 255).astype(np.uint8)).resize((1024, 1024), Image.LANCZOS)
    x, y, _ = get('NormalGL').convert('RGB').resize((1024, 1024), Image.LANCZOS).split(); return webp(Image.merge('RGB', (x, y, d)), 84)
for i, f in enumerate(['006', '018A', '019A', '020A', '021A', '023A', '025A', '001']):
    for part in 'cmn': jobs[f'front{i}{part}'] = lambda i=i, f=f, part=part: front(i, f, part)
with ThreadPoolExecutor(4) as e: made = dict(zip(jobs, e.map(lambda j: j(), jobs.values())))
if 'facade' in names: names['front0c'], names['front0m'] = names.pop('facade'), names.pop('facade_m')  # the places in the list stay as they are, since materials point at them
for k in ('asphalt', 'asphalt_n', 'worn', 'worn_n'):
    open(f'{road}/{k}.webp', 'wb').write(made.pop(k))
    if k in names: old[names.pop(k)] = webp(Image.new('RGB', (4, 4)), 50)
for k, b in made.items():
    if k in names: old[names[k]] = b
    else: names[k] = len(old); old.append(b)
at, pics = len(data), []
for b in old: pics.append([at, len(b)]); b += b'\0' * (-len(b) % 4); data += b; at += len(b)
head['images'] = pics; h = json.dumps(head, separators=(',', ':')).encode(); h += b' ' * (-(len(h) + 4) % 4)
open(out, 'wb').write(gzip.compress(struct.pack('<I', len(h)) + h + data, 6, mtime=0)); print('bytes', len(open(out, 'rb').read()), {k: pics[v][1] // 1024 for k, v in names.items()})
