"""The pictures the close-up trees share: twigs with clear gaps, which way they face, and bark. Usage: python -I tools/twig_sheets.py folder_of_scans outdir"""
import json, sys
import numpy as np
from PIL import Image, ImageDraw
src, out = sys.argv[1:]; im = lambda p, m='RGB': Image.open(f'{src}/{p}').convert(m)
def alpha(p): a = np.array(Image.open(f'{src}/{p}')).astype(float); a = a if a.ndim == 2 else a[..., 0]; return a / a.max()
def cut(a, size=2048):
    """The parts of the sheet the scan's leaves really use: the rest holds leftovers of the photographs."""
    g = json.load(open(f'{src}/{a}/{a}.gltf')); b = np.memmap(f"{src}/{a}/{g['buffers'][0]['uri']}", np.uint8, 'r'); k = next(i for i, m in enumerate(g['materials']) if 'leaves' in m['name']); T = {5126: np.float32, 5125: np.uint32, 5123: np.uint16}; p = next(p for p in g['meshes'][0]['primitives'] if p['material'] == k)
    def acc(i, n): c = g['accessors'][i]; v = g['bufferViews'][c['bufferView']]; return np.frombuffer(b, T[c['componentType']], c['count'] * {'SCALAR': 1, 'VEC2': 2}[c['type']], v.get('byteOffset', 0) + c.get('byteOffset', 0)).reshape(-1, n)
    t = np.unique((acc(p['attributes']['TEXCOORD_0'], 2)[acc(p['indices'], 3)] * size).round().astype(int).reshape(-1, 6), axis=0); m = Image.new('L', (size, size)); d = ImageDraw.Draw(m); [d.polygon(q.tolist(), fill=255) for q in t]; return np.array(m) / 255.
def bleed(c, a):
    k = (a > .5)[..., None].astype(float); tot, w = c * k, k.copy(); f = 1; h = len(a)
    while f < 256: f *= 2; H = h // f; r = (c * k).reshape(H, f, H, f, 3).mean((1, 3)); q = k.reshape(H, f, H, f, 1).mean((1, 3)); e = np.repeat(np.repeat(r, f, 0), f, 1); g = np.repeat(np.repeat(q, f, 0), f, 1); m = (w[..., 0] < 1e-3) & (g[..., 0] > 0); tot[m] = e[m]; w[m] = g[m]
    return np.clip(tot / np.maximum(w, 1e-6), 0, 255)
for name, d, n, a in (('fir', 'fir_tree_01/textures/fir_tree_01_twig_diff_2k.jpg', 'fir_tree_01/textures/fir_tree_01_twig_nor_gl_2k.jpg', 'fir_tree_01/textures/twig_alpha.png'), ('leaf', 'tree_small_02/textures/tree_small_02_leaves_diff_2k.jpg', 'tree_small_02/textures/tree_small_02_leaves_nor_gl_2k.jpg', 'tree_small_02/textures/leaves_alpha.png')):
    al = alpha(a) * (cut('tree_small_02') if name == 'leaf' else 1); c = bleed(np.array(im(d)).astype(float), al); rgba = np.dstack([c, al * 255]).round().astype(np.uint8); Image.fromarray(rgba).save(f'{out}/{name}_twig.webp', quality=84, method=6, exact=True); im(n).resize((1024, 1024), Image.LANCZOS).save(f'{out}/{name}_twig_n.webp', quality=80, method=6)
for name, p in (('fir', 'fir_tree_01/textures/fir_tree_01_bark'), ('leaf', 'tree_small_02/textures/tree_small_02')): im(f'{p}_diff_2k.jpg').resize((1024, 1024), Image.LANCZOS).save(f'{out}/{name}_bark.webp', quality=84, method=6); im(f'{p}_nor_gl_2k.jpg').resize((1024, 1024), Image.LANCZOS).save(f'{out}/{name}_bark_n.webp', quality=82, method=6)
