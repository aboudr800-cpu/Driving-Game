"""The menu's pictures of the casino's two prize cars and of the Huracan: the car on a dark floor that mirrors it (T_Card_*) and its own wheel (T_Own_*), like those of the other cars. Needs prize_cars.py's cars, Blender's Python (pip install bpy) and Pillow; a few minutes a car. A car with a kit (huracan_twin) gives the picture of the kit (T_Kit_*), seen from behind when the kit is there.
    python tools/unreal/prize_pictures.py unreal/Import/Cars tools/unreal/pictures [ids]"""
import math, os, sys, tempfile, bpy, numpy as np
from mathutils import Vector
from PIL import Image
SRC, OUT = sys.argv[1:3]; C = lambda x, y, z: Vector((x, -z, y))  # the car's metres into Blender's
for cid in sys.argv[3:] or ['sp3', 'gt3r']:
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, cid + '.glb')); s = bpy.context.scene; s.render.engine = 'CYCLES'; s.cycles.samples = 96; s.cycles.use_denoising = True; s.cycles.max_bounces = 6; s.render.film_transparent = True; s.view_settings.view_transform = 'AgX'; s.view_settings.look = 'AgX - Medium High Contrast'
    w = bpy.data.worlds.new('w'); s.world = w; w.use_nodes = True; b = w.node_tree.nodes['Background']; b.inputs[0].default_value = (.55, .62, .75, 1); b.inputs[1].default_value = .18
    def lamp(at, to, wide, deep, power):
        l = bpy.data.lights.new('l', 'AREA'); l.shape = 'RECTANGLE'; l.size, l.size_y, l.energy = wide, deep, power; o = bpy.data.objects.new('l', l); o.location = C(*at); o.rotation_euler = (C(*to) - C(*at)).to_track_quat('-Z', 'Y').to_euler(); s.collection.objects.link(o)
    lamp((0, 4.2, -.4), (0, 0, 0), 1.6, 6.5, 420); lamp((-5.5, 2.2, -1), (0, .5, 0), 6, 1.1, 260); lamp((-1.5, 2.0, -6.5), (0, .5, 0), 4, 1.2, 230); lamp((5, 2.6, 4), (0, .6, 0), 4, 1.5, 260)
    roots = [o for o in s.objects if o.parent is None and o.type != 'LIGHT']; flip = bpy.data.objects.new('flip', None); s.collection.objects.link(flip)
    for o in roots: o.parent = flip
    def shot(at, to, lens, w_, h_):
        c = bpy.data.cameras.new('c'); c.lens = lens; c.clip_start = .02; o = bpy.data.objects.new('c', c); o.location = C(*at); o.rotation_euler = (C(*to) - C(*at)).to_track_quat('-Z', 'Y').to_euler(); s.collection.objects.link(o); s.camera = o; s.render.resolution_x, s.render.resolution_y = w_, h_
        s.render.filepath = os.path.join(tempfile.gettempdir(), 'prize_shot.png'); s.render.image_settings.color_mode = 'RGBA'; bpy.ops.render.render(write_still=True); return Image.open(s.render.filepath).convert('RGBA').copy()
    if '--wheels' not in sys.argv:
        kit = cid.partition('_')[2]; eye = ((-5.4, 2.0, 8.6), (0, .42, 0), 70, 1800, 1200) if kit else ((-6.6, 1.75, -8.0), (0, .42, 0), 70, 1800, 1200); up = shot(*eye); flip.scale = (1, 1, -1); down = shot(*eye); flip.scale = (1, 1, 1); bpy.context.view_layer.update()
        x0, y0, x1, y1 = up.getchannel('A').point(lambda v: 255 * (v > 100)).getbbox(); k = 604 / (x1 - x0); at = lambda p: (p.resize((round(p.width * k), round(p.height * k)), Image.LANCZOS)); dx, dy = round(124 - x0 * k), round(338 - y1 * k); card = Image.new('RGBA', (900, 414))
        low = Image.new('RGBA', card.size); q = at(down); low.paste(q, (dx, dy)); a = np.asarray(low).astype(float); rows = np.arange(414)[:, None]; a[..., 3] *= .30 * np.clip((430 - rows) / 150, 0, 1) ** 1.4; low = Image.fromarray(a.astype('uint8'))  # the floor's mirror, fainter the deeper it goes
        top = Image.new('RGBA', card.size); top.paste(at(up), (dx, dy)); card = Image.alpha_composite(Image.alpha_composite(card, low), top)
        if kit: card.resize((640, 294), Image.LANCZOS).save(os.path.join(OUT, f'T_Kit_{kit}.png')); print(cid, 'picture'); continue
        card.save(os.path.join(OUT, f'T_Card_{cid}.png'))
    for o in s.objects:
        if o.type == 'MESH':
            p, names = o, []
            while p: names.append(p.name); p = p.parent
            o.hide_render = not any(n in ('wheel_FL', 'caliper_FL') for n in names)
    hub = next(o for o in s.objects if o.name == 'wheel_FL').matrix_world.translation; h = (hub.x, hub.z, -hub.y); wheel = shot((h[0] - 2.6, h[1] + .25, h[2] - 1.15), h, 95, 640, 640); x0, y0, x1, y1 = wheel.getchannel('A').getbbox(); wheel = wheel.crop((x0, y0, x1, y1)); k = 232 / max(wheel.size); wheel = wheel.resize((round(wheel.width * k), round(wheel.height * k)), Image.LANCZOS); own = Image.new('RGBA', (256, 256)); own.paste(wheel, ((256 - wheel.width) // 2, (256 - wheel.height) // 2)); own.save(os.path.join(OUT, f'T_Own_{cid}.png')); print(cid, 'pictures')
