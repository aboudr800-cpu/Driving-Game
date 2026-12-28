"""Checks the cars export_car.cjs saved against unreal/Reference/cars.js, with Blender's Python (pip install bpy).
    python check_cars.py [folder] [--sheet out.png]"""
import json, math, re, struct, sys
from pathlib import Path

import bpy
from mathutils import Vector

ROLES = {'paint', 'second', 'carbon', 'glass', 'chrome', 'rim', 'caliper', 'tyre', 'headlight', 'taillight', 'brakelight', 'screen', 'plate', 'interior', 'other'}
# Where the game's model itself differs from the real car's figure; the export keeps the model.
KNOWN = {('m4', 'width'): 'body as modelled', ('trackhawk', 'length'): 'body as modelled', ('svj', 'height'): 'model is low', ('nascar', 'height'): 'fitting above the roof'}
ROOT = Path(__file__).resolve().parents[2]
args = sys.argv[1:]
sheet = None
if '--sheet' in args:
    at = args.index('--sheet')
    sheet = Path(args[at + 1]).resolve()
    del args[at:at + 2]
folder = Path(args[0]) if args else ROOT / 'unreal/Import/Cars'

specs = {}
for block in re.split(r"\bid: '", (ROOT / 'unreal/Reference/cars.js').read_text(encoding='utf-8'))[1:]:
    values = {k: re.search(rf'\b{k}: ([\d.]+)', block) for k in ('wheelbase', 'track', 'length', 'width', 'height')}
    if all(values.values()):
        specs[block.split("'")[0]] = {k: float(m[1]) for k, m in values.items()}


def load(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(path))
    bpy.context.view_layer.update()
    return {o.name: o for o in bpy.context.scene.objects if o.type == 'MESH'}


def points(o):
    return [o.matrix_world @ v.co for v in o.data.vertices]


def check(car):
    spec, path = specs[car], folder / f'{car}.glb'
    info = json.loads((folder / f'{car}.json').read_text(encoding='utf-8'))
    raw = path.read_bytes()
    gltf = json.loads(raw[20:20 + struct.unpack_from('<I', raw, 12)[0]])
    bad, known = [], []
    if any('NORMAL' not in p['attributes'] for m in gltf['meshes'] for p in m['primitives']):
        bad.append('normals missing')
    roles = {m['name']: m['role'] for m in info['materials']}
    loose = [m['name'] for m in gltf['materials'] if roles.get(m['name']) not in ROLES]
    if loose:
        bad.append(f'no role: {loose}')

    meshes = load(path)
    every = [p for o in meshes.values() for p in points(o)]
    low = [min(p[i] for p in every) for i in range(3)]
    high = [max(p[i] for p in every) for i in range(3)]
    # Blender is z up, and the car's -z (forward) arrives as +y.
    under = [p.x for p in every if p.z < .6 * spec['height']]  # the figure for width leaves the mirrors out
    size = {'width': max(under) - min(under), 'length': high[1] - low[1], 'height': high[2] - low[2]}
    for k, v in size.items():
        if abs(v - spec[k]) > .06:
            (known if (car, k) in KNOWN else bad).append(f'{k} {v:.3f} for {spec[k]}')
    if low[2] < -.005:
        bad.append(f'{low[2]:.3f} below ground')
    wheels = {k: meshes.get(f'wheel_{k}') for k in ('FL', 'FR', 'RL', 'RR')}
    base = track = 0
    if all(wheels.values()):
        at = {k: o.matrix_world.translation for k, o in wheels.items()}
        base = (at['FL'].y + at['FR'].y - at['RL'].y - at['RR'].y) / 2
        track = (at['FR'].x - at['FL'].x + at['RR'].x - at['RL'].x) / 2
        if abs(base - spec['wheelbase']) > .06 or abs(at['FL'].y + at['RL'].y) > .01:
            bad.append(f'wheelbase {base:.3f} for {spec["wheelbase"]}')
        if abs(track - spec['track']) > .06:
            bad.append(f'track {track:.3f} for {spec["track"]}')
        for k, o in wheels.items():  # the origin is the hub: the tyre is round about it
            if 'tyre' not in {roles.get(m.name) for m in o.data.materials}:
                bad.append(f'wheel_{k} has no tyre')
            for i in (1, 2):
                vs = [v.co[i] for v in o.data.vertices]
                if abs(max(vs) + min(vs)) > .03:
                    bad.append(f'wheel_{k} off its hub by {(max(vs) + min(vs)) / 2:.3f}')
    else:
        bad.append('wheels missing')
    for name in ('body', 'steering_wheel'):
        if name not in meshes:
            bad.append(f'no {name}')
    tris = sum(len(p.vertices) - 2 for o in meshes.values() for p in o.data.polygons)
    print(f'{car:10} L {size["length"]:.3f} W {size["width"]:.3f} H {size["height"]:.3f} base {base:.3f} track {track:.3f} low {low[2]:.3f} '
          f'tris {tris} calipers {sum(n.startswith("caliper") for n in meshes)} roles {" ".join(sorted(set(roles.values())))} {"FAIL " + "; ".join(bad) if bad else "ok"}'
          + ''.join(f' (known: {k}, {KNOWN[car, k.split()[0]]})' for k in known))
    return not bad


def picture(car, out):
    load(folder / f'{car}.glb')
    scene = bpy.context.scene
    camera = bpy.data.objects.new('camera', bpy.data.cameras.new('camera'))
    scene.collection.objects.link(camera)
    camera.location = Vector((-5.2, 5.6, 2.4))
    camera.rotation_euler = (Vector((0, 0, .55)) - camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.lens = 62
    scene.camera = camera
    sun = bpy.data.objects.new('sun', bpy.data.lights.new('sun', 'SUN'))
    sun.data.energy, sun.rotation_euler = 3, (math.radians(35), math.radians(-30), 0)
    scene.collection.objects.link(sun)
    scene.world = bpy.data.worlds.new('sky')
    scene.world.use_nodes = True
    scene.world.node_tree.nodes['Background'].inputs['Color'].default_value = (.5, .55, .62, 1)
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 24
    scene.render.resolution_x = scene.render.resolution_y = 320
    scene.render.filepath = str(out)
    bpy.ops.render.render(write_still=True)


cars = [c for c in specs if (folder / f'{c}.glb').exists()]
passed = [check(c) for c in cars]
print(f'{sum(passed)} of {len(specs)} cars pass')
if sheet:
    import numpy
    tiles = []
    for car in cars:
        one = sheet.with_name(f'{car}_tile.png')
        picture(car, one)
        image = bpy.data.images.load(str(one))
        tiles.append(numpy.array(image.pixels[:], dtype=numpy.float32).reshape(320, 320, 4))
        one.unlink()
    tiles += [numpy.zeros((320, 320, 4), numpy.float32)] * (-len(tiles) % 3)
    rows = [numpy.hstack(tiles[i:i + 3]) for i in range(0, len(tiles), 3)]
    whole = numpy.vstack(rows[::-1])  # Blender's pictures start at the bottom
    image = bpy.data.images.new('sheet', whole.shape[1], whole.shape[0], alpha=True)
    image.pixels = whole.ravel().tolist()
    image.filepath_raw, image.file_format = str(sheet), 'PNG'
    image.save()
sys.exit(0 if len(passed) == len(specs) and all(passed) else 1)
