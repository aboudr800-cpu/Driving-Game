"""Photographs multi-million-triangle trees into layered cards the game can draw by the thousand. Run in Blender's Python:
    python -I tools/bake_trees.py tree.gltf outdir name [object ...] [--canopy]
Each object becomes a 2048x1024 picture: three slices through the tree at 60 degree steps, then the whole tree from the side.
--canopy also makes a seamless picture of a forest seen from above.
"""
import bpy, json, math, mathutils, sys
import numpy as np
from PIL import Image

src, out, name, *names = sys.argv[sys.argv.index('--') + 1 if '--' in sys.argv else 1:]
canopy = '--canopy' in names; names = [n for n in names if n != '--canopy']
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=src); sc = bpy.context.scene
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; b = w.node_tree.nodes['Background'].inputs; b[0].default_value = (1, 1, 1, 1); b[1].default_value = 1
sc.render.engine = 'CYCLES'; sc.cycles.samples = 24; sc.cycles.use_denoising = False; sc.cycles.max_bounces = 3; sc.cycles.transparent_max_bounces = 24; sc.render.film_transparent = True; sc.view_settings.view_transform = 'Standard'
cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); cam.data.type = 'ORTHO'; sc.collection.objects.link(cam); sc.camera = cam
trees = [o for o in sc.objects if o.type == 'MESH' and (not names or any(o.name.startswith(n) for n in names))]
for o in sc.objects: o.hide_render = o not in trees

def shot(pos, look, wide, tall, w_, h_, near, far):
    cam.location = pos; cam.rotation_euler = mathutils.Vector(look).to_track_quat('-Z', 'Y').to_euler(); cam.data.ortho_scale = max(wide, tall); cam.data.clip_start = near; cam.data.clip_end = far
    sc.render.resolution_x, sc.render.resolution_y = w_, h_; sc.render.filepath = f'{out}/_{name}.png'; bpy.ops.render.render(write_still=True)
    return np.array(Image.open(sc.render.filepath).convert('RGBA')).astype(np.float32)

def bleed(a):
    """Spread the leaf colours into the clear parts, so edges never show a dark or light rim."""
    rgb, k = a[..., :3] * (a[..., 3:] / 255), a[..., 3:] / 255; tot, wt = rgb.copy(), k.copy(); h, w_ = k.shape[:2]; f = 1
    while f < 256:
        f *= 2; H, W = h // f, w_ // f; r = rgb.reshape(H, f, W, f, 3).sum((1, 3)); q = k.reshape(H, f, W, f, 1).sum((1, 3)); m = np.where(wt < 1e-3)[0:2]; e = 1e-4
        tot[m] += (r[m[0] // f, m[1] // f] * e); wt[m] += q[m[0] // f, m[1] // f] * e
    a[..., :3] = np.where(k > .98, a[..., :3], tot / np.maximum(wt, 1e-9)); return np.clip(a, 0, 255)

info = {}
for i, o in enumerate(trees):
    for p in trees: p.hide_render = p is not o
    P = np.empty(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get('co', P); M = np.array(o.matrix_world); P = P.reshape(-1, 3) @ M[:3, :3].T + M[:3, 3]
    base = P[P[:, 2] < P[:, 2].min() + .06 * np.ptp(P[:, 2])]; x, y = np.median(base[:, 0]), np.median(base[:, 1]); H = P[:, 2].max(); r = np.percentile(np.hypot(P[:, 0] - x, P[:, 1] - y), 99.5); r = max(r, H / 4)
    tall = max(H, 2 * r); half = tall / 2; r2 = tall / 4; sheet = np.zeros((1024, 2048, 4), np.float32)
    for k in range(4):
        t = k * math.pi / 3 if k < 3 else .4; d = np.array([math.cos(t), math.sin(t), 0]); slab = (r2 * .42, r2 * .42) if k < 3 else (99, 99)
        s = shot(mathutils.Vector((x, y, half)) - mathutils.Vector(d) * 200, d, 2 * r2, tall, 512, 1024, 200 - slab[0], 200 + slab[1]); sheet[:, k * 512:k * 512 + 512] = s
    Image.fromarray(bleed(sheet).astype(np.uint8)).save(f'{out}/{name}{i}.png'); info[f'{name}{i}'] = dict(tall=float(tall), wide=float(2 * r2)); print('@', name, i, o.name, 'tall', round(float(tall), 1), 'crown', round(float(r), 1), flush=True)
if canopy:
    rnd = np.random.default_rng(3); T = 40.; made = []
    for i in range(64):
        o = trees[rnd.integers(len(trees))]; c = o.copy(); sc.collection.objects.link(c); c.parent = None; a = rnd.uniform(0, 6.3); s = rnd.uniform(.7, 1.15); gx, gy = (i % 8 + rnd.uniform(-.1, .9)) * T / 8, (i // 8 + rnd.uniform(-.1, .9)) * T / 8
        base = o.matrix_world.translation
        for u in (-1, 0, 1):
            for v in (-1, 0, 1):
                e = c if (u, v) == (0, 0) else c.copy()
                if e is not c: sc.collection.objects.link(e)
                e.hide_render = False; e.matrix_world = mathutils.Matrix.Translation((gx + u * T, gy + v * T, rnd.uniform(-1, 1) * 0)) @ mathutils.Matrix.Rotation(a, 4, 'Z') @ mathutils.Matrix.Scale(s, 4) @ mathutils.Matrix.Translation(-base) @ o.matrix_world
    for p in trees: p.hide_render = True
    s = shot((T / 2, T / 2, 60), (0, 0, -1), T, T, 1024, 1024, 1, 200); k = s[..., 3:] / 255; Image.fromarray((s[..., :3] * k + np.array([26, 30, 16]) * (1 - k)).astype(np.uint8)).save(f'{out}/canopy.png'); print('@ canopy', k.mean())
json.dump(info, open(f'{out}/{name}.json', 'w'))
