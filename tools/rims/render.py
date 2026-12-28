# Pictures of the exported faces in a small studio: python render.py <out folder> <view> [ids…]; views: front, side, close, hub, deep (at the greatest depth). Everything is read back from src/rims, so that a picture shows what the game gets.
import bpy, sys, os; from parts import *; from export import unpack, OUT; from mathutils import Matrix, Vector
FIN = {'black': (.012, .013, .015, .6, .3, 1), 'bronze': (.20, .092, .035, .95, .30, .7), 'brushed': (.36, .38, .41, 1, .27, .5), 'silver': (.58, .60, .63, .95, .24, 1), 'polished': (.80, .81, .83, 1, .07, 0), 'gold': (.50, .26, .055, .95, .28, .6), 'white': (.80, .80, .78, 0, .3, 1), 'gunmetal': (.052, .057, .066, .95, .30, 1)}
TWO = {'machined': ('polished-cut', 'black'), 'machined-gunmetal': ('polished-cut', 'gunmetal'), 'machined-bronze': ('polished-cut', 'bronze')}  # bare metal in front, paint in every pocket
FIN['polished-cut'] = (.62, .63, .65, 1, .16, .6); FIN['hyper'] = (.27, .29, .31, 1, .19, 1)
FIN.update({'graphite': (.036, .040, .044, .9, .42, .2), 'satin-black': (.010, .010, .012, .55, .46, .22), 'smoked': (.115, .117, .125, 1, .27, .8), 'magnesium': (.185, .170, .145, .85, .52, 0), 'gloss-bronze': (.23, .095, .026, .95, .27, 1), 'champagne': (.52, .42, .27, .93, .31, .8)})
def below(h, P): r = np.hypot(P[:, 0], P[:, 1]); return h['z0'] - h['depth'] * (1 - np.clip((r - h['r0']) / (h['r1'] - h['r0']), 0, 1)) ** h['p'] - P[:, 2]   # how far under the front of the face
def mat(name, r, g, b, metal, rough, coat):
    m = bpy.data.materials.get(name)
    if m: return m
    m = bpy.data.materials.new(name); m.use_nodes = True; p = m.node_tree.nodes['Principled BSDF']; p.inputs['Base Color'].default_value = (r, g, b, 1); p.inputs['Metallic'].default_value = metal; p.inputs['Roughness'].default_value = rough; p.inputs['Coat Weight'].default_value = coat; p.inputs['Coat Roughness'].default_value = .04; return m
def thing(name, P, I, N, m, at=(0, 0, 0)):
    I = orient(P, I, N); e = bpy.data.meshes.new(name); e.from_pydata(P.tolist(), [], I.tolist()); e.polygons.foreach_set('use_smooth', [True] * len(e.polygons)); e.normals_split_custom_set_from_vertices(N.tolist()) if len(e.polygons) == len(I) else print('faces lost', name); o = bpy.data.objects.new(name, e); o.location = at; e.materials.append(m); bpy.context.scene.collection.objects.link(o); return o
def remap(h, P, N, depth):  # another depth, by the formula the game uses
    r = np.hypot(P[:, 0], P[:, 1]); t = np.clip((r - h['r0']) / (h['r1'] - h['r0']), 0, 1); k = h['depth'] - depth; z = P[:, 2] + k * (1 - t) ** h['p']; s = np.where((t > 0) & (t < 1), -k * h['p'] * np.maximum(1 - t, 1e-9) ** (h['p'] - 1) / (h['r1'] - h['r0']), 0); n = N.copy(); q = s * N[:, 2] / np.maximum(r, 1e-9); n[:, 0] -= q * P[:, 0]; n[:, 1] -= q * P[:, 1]; return np.c_[P[:, :2], z], n / np.linalg.norm(n, axis=1, keepdims=True)
def studio(px=900, samples=48):
    bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; s.render.engine = 'CYCLES'; s.cycles.samples = samples; s.cycles.use_denoising = True; s.cycles.max_bounces = 5; s.cycles.use_adaptive_sampling = True; s.cycles.adaptive_threshold = .03; s.render.resolution_x = s.render.resolution_y = px; s.view_settings.view_transform = 'AgX'; s.view_settings.look = 'AgX - Very High Contrast'; s.view_settings.exposure = .1; s.render.image_settings.file_format = 'JPEG'; s.render.image_settings.quality = 92
    # A white room with a dark floor line and a few long lamps: what is polished needs something to show.
    w = bpy.data.worlds.new('w'); s.world = w; w.use_nodes = True; T = w.node_tree; N = T.nodes; L = T.links.new; bg = N['Background']; co = N.new('ShaderNodeTexCoord'); xyz = N.new('ShaderNodeSeparateXYZ'); m = N.new('ShaderNodeMapRange'); m.inputs[1].default_value = -1; ramp = N.new('ShaderNodeValToRGB'); L(co.outputs['Generated'], xyz.inputs[0]); L(xyz.outputs[1], m.inputs[0]); L(m.outputs[0], ramp.inputs[0]); e = ramp.color_ramp.elements
    for p, v in ((0, .05), (.40, .035), (.485, .05), (.50, .42), (.58, .13), (.75, .07), (.80, .95), (1, 1.15)):
        q = e[0] if p == 0 else e[1] if p == 1 else e.new(p); q.position = p; q.color = (v, v * 1.01, v * 1.03, 1)
    mix = N.new('ShaderNodeMixShader'); path = N.new('ShaderNodeLightPath'); plain = N.new('ShaderNodeBackground'); plain.inputs[0].default_value = (.20, .204, .212, 1); L(ramp.outputs[0], bg.inputs[0]); L(path.outputs['Is Camera Ray'], mix.inputs[0]); L(bg.outputs[0], mix.inputs[1]); L(plain.outputs[0], mix.inputs[2]); L(mix.outputs[0], N['World Output'].inputs[0])
    def lamp(at, size, power, to=(0, 0, 0)): l = bpy.data.lights.new('l', 'AREA'); l.shape = 'RECTANGLE'; l.size, l.size_y = size; l.energy = power; o = bpy.data.objects.new('l', l); o.location = at; o.rotation_euler = (Vector(to) - Vector(at)).to_track_quat('-Z', 'Y').to_euler(); s.collection.objects.link(o)
    lamp((-1.7, .2, .9), (.30, 1.9), 20); lamp((1.5, .7, 1.4), (.35, 1.6), 18); lamp((-.3, 1.5, 1.6), (1.8, .30), 16)
def corner(h, parts, depth=None, W=.262, tire=True):
    inset = h['inset']; zl = W / 2 + .001; zo = zl - inset; depth = h['depth'] if depth is None else depth; two = TWO.get(h['finish']); f = mat('face', *FIN[two[1] if two else h['finish']]); zh = zo - depth
    for k, (P, I, N) in parts.items():
        if k == 'face':
            low = below({**h, 'z0': 0}, P)[I].max(1) > .0008; P, N = remap(h, P, N, depth); o = thing(k, P, I, N, f, (0, 0, zo))
            if two: o.data.materials.append(mat('cut', *FIN[two[0]])); o.data.polygons.foreach_set('material_index', (~low).astype(int))
        elif k == 'cap': P, N = remap(h, P, N, depth); thing(k, P, I, N, mat('cap', .02, .021, .024, .6, .25, 1), (0, 0, zo))
        else: thing(k, P, I, N, mat('dark', .03, .03, .032, .8, .35, 0), (0, 0, zo))
    P, I, N, _ = turn(lathe(barrel(zl, W, step=lip3(zl, zo) if h['multi'] else None), 160)); thing('barrel', P, I, N, mat('polished', *FIN['polished']) if h['multi'] else f)
    if tire:
        for q in tyre3(zl, W): thing('tyre', *q[:3], mat('tyre', .012, .012, .013, 0, .62, 0))
    zd = zh - .062; a, b, c = disc3(zd); [thing('disc', *q[:3], mat('disc', .16, .16, .165, .8, .42, 0)) for q in (a, b, c)]; q = bell(zd); thing('bell', *q[:3], mat('dark', .03, .03, .032, .8, .35, 0))
    if h['lock']: q = lock(zh - .008); thing('lock', *q[:3], mat('red', .32, .012, .016, .95, .28, .6))
    else: q = bolts(None, 5, .056, np.pi / 5, zh - .0165, .0074, .015); thing('lugs', *q[:3], mat('bolt', .10, .105, .115, 1, .3, 0))
    if not h['lock'] and 'cap' not in parts: q = cap(zh - .0045); thing('cap', *q[:3], mat('cap', .02, .021, .024, .6, .25, 1))
    if h['bolts']: q = bolts(None, h['bolts'], .2140, np.pi / h['bolts'], zo + .0002, .0034, .0036); thing('ring', *q[:3], mat('steel', .55, .56, .58, 1, .22, 0))
    if h['faceBolts']: n, R = h['faceBolts']; q = bolts(None, n, R, 0, zl + .0050, .0046, .0050); thing('ring', *q[:3], mat('steel', .55, .56, .58, 1, .22, 0)); q = turn(lathe(fillet([(.2480, zl - .012, 0), (.2480, zl + .0050, .0015), (.2615, zl + .0050, .0015), (.2670, zl - .0010, .002), (.2670, zl - .008, 0)], 3), 128)); thing('bead', *q[:3], mat('bead', *FIN['gunmetal']))
def shoot(path, at, to, lens=85, look=None):
    s = bpy.context.scene; c = bpy.data.cameras.new('c'); c.lens = lens; c.clip_start = .01; o = bpy.data.objects.new('c', c); s.collection.objects.link(o); s.camera = o; f = (Vector(at) - Vector(to)).normalized(); x = Vector((0, 1, 0)).cross(f).normalized(); y = f.cross(x); o.matrix_world = Matrix((x, y, f)).transposed().to_4x4(); o.location = at; s.render.filepath = path; bpy.ops.render.render(write_still=True)
VIEW = {'front': ((-.95, .28, 1.75), (0, 0, .06), 85, None), 'side': ((0, 0, 2.1), (0, 0, 0), 92, None), 'close': ((-.34, .30, .62), (.03, .13, .09), 62, None), 'hub': ((-.16, .12, .50), (.0, .012, .05), 80, None), 'low': ((-1.35, -.15, 1.15), (0, 0, .06), 85, None)}
if __name__ == '__main__':
    out, views = sys.argv[1], sys.argv[2].split(','); ids = sys.argv[3:] or [f[:-4] for f in sorted(os.listdir(OUT)) if f.endswith('.bin')]; os.makedirs(out, exist_ok=True); px = int(os.environ.get('PX', 900)); src = os.environ.get('RIMS', OUT)
    for i in ids:
        h, parts = unpack(f'{src}/{i}.bin')
        for v in views:
            studio(px, int(os.environ.get('SAMPLES', 40))); deep = v == 'deep'; corner(h, parts, h['deep'] if deep else None, W=.308 if deep else .262); at, to, lens, _ = VIEW['front' if deep else v]; shoot(f'{out}/{i}-{v}.jpg', at, to, lens)
        print(i, flush=True)
