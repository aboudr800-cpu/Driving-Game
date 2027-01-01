"""The signs of the slot machines, as things of metal, enamel, glass and fruit photographed in a studio: seven, bell, diamond, cherries, plum, and the plate of a bar. Writes tools/unreal/casino/signs/*.png (512 by 512, see-through round them), which casino_pictures.mjs prints on reels and glass.
    python tools/unreal/casino_symbols.py <a Barlow Condensed italic 700 .ttf> <a Barlow Condensed 600 .ttf> [names] [rays=128]"""
import bpy, os, sys
from math import sin, cos, pi, radians
from mathutils import Vector
A = [a for a in sys.argv[1:] if '=' not in a]; O = dict(a.split('=') for a in sys.argv[1:] if '=' in a); OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'casino', 'signs'); os.makedirs(OUT, exist_ok=True)
def fresh(warm):
    bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; r = s.render; r.engine = 'CYCLES'; r.film_transparent = True; r.resolution_x = r.resolution_y = 512; r.image_settings.file_format = 'PNG'; r.image_settings.color_mode = 'RGBA'; c = s.cycles; c.device = 'CPU'; c.samples = int(O.get('rays', 128)); c.use_denoising = True; c.film_transparent_glass = False; c.max_bounces = 10; s.view_settings.view_transform = 'Standard' if warm else 'AgX'; s.view_settings.look = 'None' if warm else 'AgX - Medium High Contrast'; s.view_settings.exposure = -.35 if warm else .35
    cam = bpy.data.cameras.new('c'); cam.type = 'ORTHO'; cam.ortho_scale = 2.3; o = bpy.data.objects.new('c', cam); o.location = (0, -6, 0); o.rotation_euler = (pi / 2, 0, 0); s.collection.objects.link(o); s.camera = o
    w = bpy.data.worlds.new('w'); s.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.10, .11, .13, 1)
    if warm: T = w.node_tree; g = T.nodes.new('ShaderNodeTexGradient'); m = T.nodes.new('ShaderNodeMapping'); m.inputs['Rotation'].default_value = (0, radians(90), 0); m.inputs['Location'].default_value = (.5, 0, 0); m.inputs['Scale'].default_value = (.5, .5, .5); r = T.nodes.new('ShaderNodeValToRGB'); c_ = T.nodes.new('ShaderNodeTexCoord'); T.links.new(c_.outputs['Generated'], m.inputs[0]); T.links.new(m.outputs[0], g.inputs[0]); T.links.new(g.outputs[0], r.inputs[0]); T.links.new(r.outputs[0], T.nodes['Background'].inputs[0]); e = r.color_ramp.elements; e[0].color = (.5, .46, .4, 1); e[1].color = (.3, .28, .24, 1); [setattr(e.new(x), 'color', (v, v * .96, v * .9, 1)) for x, v in ((.36, .62), (.47, .04), (.53, .07), (.66, .80))] # gold is what it mirrors: a light room with a dark band
    def lamp(at, size, power, colour=(1, 1, 1)): l = bpy.data.lights.new('l', 'AREA'); l.shape = 'RECTANGLE'; l.size, l.size_y = size; l.energy = power; l.color = colour; o = bpy.data.objects.new('l', l); o.location = at; o.rotation_euler = (-Vector(at)).to_track_quat('-Z', 'Y').to_euler(); s.collection.objects.link(o)
    lamp((-2.6, -3.4, 3.0), (2.2, 2.2), 330, (1, .96, .90)); lamp((3.2, -2.4, .6), (.7, 3.2), 120, (.9, .95, 1)); lamp((0, -1.5, 4.2), (4, .9), 170); lamp((-3.4, -1.2, -1.2), (.5, 2.6), 60, (1, .8, .6)); return s
def mat(name, color, rough=.3, metal=0., coat=0., glass=0., sss=0., ior=1.5, bump=0., scale=40):
    m = bpy.data.materials.new(name); m.use_nodes = True; I = m.node_tree.nodes['Principled BSDF'].inputs
    for k, v in {'Base Color': (*color, 1), 'Roughness': rough, 'Metallic': metal, 'Coat Weight': coat, 'Coat Roughness': .04, 'Transmission Weight': glass, 'IOR': ior, 'Subsurface Weight': sss, 'Subsurface Radius': (.3, .06, .05), 'Subsurface Scale': .2}.items(): I[k].default_value = v
    if bump: n = m.node_tree.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value = scale; b = m.node_tree.nodes.new('ShaderNodeBump'); b.inputs['Strength'].default_value = bump; b.inputs['Distance'].default_value = .02; m.node_tree.links.new(n.outputs[0], b.inputs['Height']); m.node_tree.links.new(b.outputs[0], I['Normal'])
    return m
GOLD = lambda: mat('gold', (1., .70, .28), .14, 1., bump=.03, scale=90)
def link(o, m=None, smooth=True):
    bpy.context.scene.collection.objects.link(o)
    if m: o.data.materials.append(m)
    if smooth and hasattr(o.data, 'polygons'): o.data.polygons.foreach_set('use_smooth', [True] * len(o.data.polygons))
    return o
def mesh(name, P, F, m, smooth=True, sub=0): d = bpy.data.meshes.new(name); d.from_pydata(P, [], F); d.validate(); o = link(bpy.data.objects.new(name, d), m, smooth); (sub and setattr(o.modifiers.new('s', 'SUBSURF'), 'render_levels', sub)); return o
def lathe(name, prof, m, n=96, sub=1): k = len(prof); return mesh(name, [(r * cos(2 * pi * i / n), r * sin(2 * pi * i / n), z) for i in range(n) for r, z in prof], [(i * k + j, (i + 1) % n * k + j, (i + 1) % n * k + j + 1, i * k + j + 1) for i in range(n) for j in range(k - 1)], m, sub=sub)
def words(text, font, size, deep, bev, m, y, off=0., space=1.):
    c = bpy.data.curves.new('t', 'FONT'); c.body = text; c.font = bpy.data.fonts.load(font); c.size = size; c.extrude = deep; c.bevel_depth = bev; c.bevel_resolution = 5; c.resolution_u = 24; c.offset = off; c.align_x = 'CENTER'; c.align_y = 'CENTER'; c.space_character = space; o = link(bpy.data.objects.new('t', c), m); o.rotation_euler = (pi / 2, 0, 0); bpy.context.view_layer.update(); v = [o.matrix_world @ Vector(q) for q in o.bound_box]; o.location = (-(min(q.x for q in v) + max(q.x for q in v)) / 2, y, -(min(q.z for q in v) + max(q.z for q in v)) / 2); return o
def tube(name, pts, r0, r1, m):
    c = bpy.data.curves.new(name, 'CURVE'); c.dimensions = '3D'; s = c.splines.new('NURBS'); s.points.add(len(pts) - 1); s.use_endpoint_u = True; s.order_u = 3; c.bevel_depth = 1; c.bevel_resolution = 6
    for i, (p, q) in enumerate(zip(s.points, pts)): p.co = (*q, 1); p.radius = r0 + (r1 - r0) * i / (len(pts) - 1)
    return link(bpy.data.objects.new(name, c), m)
def leaf(at, turn, long, m, tip=-.25):
    n, k = 16, 8; P = []
    for i in range(n + 1):
        t = i / n; w = .30 * sin(pi * t ** .8) ** .9 * (1 - .25 * t)
        for j in range(k + 1): u = j / k * 2 - 1; P.append((t * long, -.10 * sin(pi * t) + .10 * abs(u) ** 1.3 * w * 3, u * w * long * .62 + .012 * sin(t * 42) * abs(u) ** 3 + tip * t * t * long))
    o = mesh('leaf', P, [(i * (k + 1) + j, (i + 1) * (k + 1) + j, (i + 1) * (k + 1) + j + 1, i * (k + 1) + j + 1) for i in range(n) for j in range(k)], m, sub=2); o.location = at; o.rotation_euler = (radians(-22), -radians(turn), 0); return o
GREEN = lambda: mat('green', (.045, .16, .018), .32, coat=.5, sss=.1, bump=.15, scale=14)
def seven(): words('7', A[0], 2.55, .16, .055, GOLD(), 0, .085); words('7', A[0], 2.55, .03, .018, mat('enamel', (.62, .004, .010), .18, coat=1.), -.215, .002)
def bell():
    g = GOLD(); o = lathe('bell', [(0, .84), (.10, .84), (.20, .815), (.29, .75), (.35, .64), (.385, .50), (.41, .32), (.44, .12), (.49, -.08), (.56, -.25), (.66, -.40), (.76, -.50), (.80, -.535), (.805, -.56), (.79, -.585), (.74, -.59), (.70, -.56), (.5, -.4), (.0, -.3)], g); o.rotation_euler = (radians(9), 0, 0)
    for r, z in ((.452, .06), (.60, -.325)): t = lathe('ring', [(r - .01, z - .02), (r + .012, z - .012), (r + .014, z + .012), (r - .012, z + .02)], g); t.rotation_euler = (radians(9), 0, 0)
    c = lathe('clapper', [(0, -.52)] + [(.15 * sin(a), -.70 + .15 * cos(a)) for a in [pi * i / 16 for i in range(1, 16)]] + [(0, -.85)], g); c.rotation_euler = (radians(6), 0, 0); k = bpy.data.objects.new('k', bpy.data.curves.new('k', 'CURVE')); d = k.data; d.dimensions = '3D'; s = d.splines.new('BEZIER'); s.bezier_points.add(3); s.use_cyclic_u = True
    for p, q in zip(s.bezier_points, ((-.12, 0, .90), (0, 0, 1.02), (.12, 0, .90), (0, 0, .78))): p.co = q; p.handle_left_type = p.handle_right_type = 'AUTO'
    d.bevel_depth = .042; d.bevel_resolution = 8; link(k, g); k.location = (0, -.06, 0)
def diamond(): # a round brilliant seen from the side, tipped a little towards us
    n = 16; R = 1.0; g, t, z = .035, .54, .36; P = []; ring = lambda r, h, off: P.extend([(r * cos(2 * pi * (i + off) / n), r * sin(2 * pi * (i + off) / n), h) for i in range(n)]); ring(t, z, 0); ring(.80, z * .55, .5); ring(R, g, 0); ring(R, -g, 0); ring(.55, -.42, .5); P.append((0, 0, -.90)); F = [tuple(range(n))]; q = lambda a, i: a * n + i % n
    for i in range(n): F += [(q(0, i), q(1, i), q(0, i + 1)), (q(1, i), q(2, i + 1), q(0, i + 1)) if 0 else (q(0, i + 1), q(1, i), q(1, i + 1)), (q(1, i), q(2, i), q(2, i + 1)), (q(1, i), q(2, i + 1), q(1, i + 1)), (q(2, i), q(3, i), q(3, i + 1), q(2, i + 1)), (q(3, i), q(4, i), q(3, i + 1)), (q(3, i + 1), q(4, i), q(4, i + 1)), (q(4, i), 5 * n, q(4, i + 1))]
    m = mat('ice', (.86, .95, 1.), .0, glass=1., ior=2.1); o = mesh('diamond', P, F, m, False); import bmesh; b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.recalc_face_normals(b, faces=b.faces); b.to_mesh(o.data); b.free(); o.rotation_euler = (radians(20), 0, radians(9)); o.location = (0, 0, .22)
    s = bpy.context.scene; T = s.world.node_tree; e = T.nodes.new('ShaderNodeTexChecker'); e.inputs['Scale'].default_value = 7; e.inputs[1].default_value = (.95, 1.0, 1.1, 1); e.inputs[2].default_value = (.015, .07, .16, 1); T.links.new(e.outputs[0], T.nodes['Background'].inputs[0]); s.view_settings.exposure = .1 # dark and light round it: that is what one sees in a diamond
def cherries():
    m = mat('cherry', (.42, .004, .010), .10, coat=1., sss=.15, bump=.02, scale=9); w = mat('stem', (.13, .17, .03), .45, bump=.2)
    for x, z, r, y in ((-.46, -.42, .48, 0), (.46, -.48, .47, -.12)):
        n, k = 64, 40; P = [((r * (1 + .03 * cos(a)) * sin(a)) * cos(2 * pi * i / n), r * sin(a) * sin(2 * pi * i / n) * .97, r * (cos(a) * .95 - .20 * max(0, cos(a)) ** 14)) for i in range(n) for a in [pi * j / k for j in range(k + 1)]]; o = mesh('cherry', P, [(i * (k + 1) + j, i * (k + 1) + j + 1, (i + 1) % n * (k + 1) + j + 1, (i + 1) % n * (k + 1) + j) for i in range(n) for j in range(k)], m); o.location = (x, y, z); o.rotation_euler = (radians(24), radians(10 if x < 0 else -10), 0); tube('stem', [(x + (.05 if x < 0 else -.05), y - .14, z + r * .72), (x * .75, y, z + .85), (.10, 0, .72), (.22, .0, .98)], .020, .034, w)
    leaf((.16, .05, .90), -8, .95, GREEN())
def plum():
    m = mat('plum', (.085, .008, .12), .24, coat=.7, sss=.08, bump=.03, scale=7); n, k = 96, 60; P = []
    for i in range(n):
        f = 2 * pi * i / n
        for j in range(k + 1): a = pi * j / k; d = .055 * pow(2.718, -((f - 1.62 * pi + .25 * cos(a)) / .13) ** 2) * sin(a) ** .6 if 0 < j < k else 0; r = .68 * (1 - d); P.append((r * sin(a) * cos(f), r * sin(a) * sin(f), .71 * (cos(a) - .16 * max(0, cos(a)) ** 16)))
    o = mesh('plum', P, [(i * (k + 1) + j, i * (k + 1) + j + 1, (i + 1) % n * (k + 1) + j + 1, (i + 1) % n * (k + 1) + j) for i in range(n) for j in range(k)], m); o.location = (0, 0, -.20); o.rotation_euler = (radians(20), 0, 0); tube('stem', [(0, -.20, .44), (.0, -.18, .62), (.06, -.12, .78), (.13, -.1, .90)], .036, .046, mat('wood', (.10, .05, .02), .7, bump=.4)); leaf((.05, -.14, .70), 16, .85, GREEN())
def bar(): # 2.1 wide, .60 high, in the middle of the picture
    def plate(w, h, r, y, deep, bev, m): c = bpy.data.curves.new('p', 'CURVE'); c.dimensions = '2D'; c.fill_mode = 'BOTH'; s = c.splines.new('POLY'); q = [(cx + r * cos(a), cz + r * sin(a), 0, 1) for cx, cz, b in ((w - r, h - r, 0), (-w + r, h - r, 1), (-w + r, -h + r, 2), (w - r, -h + r, 3)) for a in [(b + i / 12) * pi / 2 for i in range(13)]]; s.points.add(len(q) - 1); [setattr(p, 'co', v) for p, v in zip(s.points, q)]; s.use_cyclic_u = True; c.extrude = deep; c.bevel_depth = bev; c.bevel_resolution = 5; o = link(bpy.data.objects.new('p', c), m); o.rotation_euler = (pi / 2, 0, 0); o.location = (0, y, 0)
    plate(1.0, .27, .09, 0, .05, .035, GOLD()); plate(.945, .215, .06, -.085, .01, .006, mat('black', (.004, .005, .008), .12, coat=1.)); words('BAR', A[1], .50, .012, .008, mat('ivory', (.9, .84, .70), .25, .0, coat=.6), -.115, .004, 1.32)
for f in (seven, bell, diamond, cherries, plum, bar):
    if A[2:] and f.__name__ not in A[2:]: continue
    s = fresh(f.__name__ in ('seven', 'bell', 'bar')); f(); s.render.filepath = os.path.join(OUT, f.__name__ + '.png'); bpy.ops.render.render(write_still=True)
