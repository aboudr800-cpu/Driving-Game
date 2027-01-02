"""The pictures of the ready trims on the cards of the garage's page Interior: each car's own seats, photographed in layers, one for every part that can be trimmed, so that the menu lays any colours on them.
    python3 tools/unreal/make_cabins.py [car ...]        needs bpy and unreal/Import/CarParts (car_parts.py, cabin_zones.py); writes tools/unreal/pictures/T_Cabin_<car>_<0 to 9>.png, 0 as the car came, and T_Hide_<0 to 10>.png, a piece of each material"""
import bpy, json, math, os, re, sys, tempfile, numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..', '..'); sys.path.insert(0, HERE); import cabin_zones as Z
OUT = os.path.join(HERE, 'pictures'); W, H = 480, 300; ONCE = 2  # drawn at twice the size
def eye(car):
    for f in ('Places.inc', 'PrizePlaces.inc'):
        m = re.search(r'\{"%s", \{([-\d., ]+)\}' % car, open(os.path.join(ROOT, 'unreal/Source/ForARide/Cabin', f)).read())
        if m: return [float(v) for v in m[1].split(',')]
def mat(name, m, pictures, zoned):
    k = bpy.data.materials.new(name); k.use_nodes = True; n, l = k.node_tree.nodes, k.node_tree.links; p = n['Principled BSDF']; col = [*m['colour'], 1]; p.inputs['Metallic'].default_value = m['metal']; p.inputs['Roughness'].default_value = m['rough']
    look = None
    if m['map']:
        t = n.new('ShaderNodeTexImage'); t.image = pictures[m['map']]; uv = n.new('ShaderNodeUVMap'); uv.uv_map = 'u'; l.new(uv.outputs[0], t.inputs[0]); look = t.outputs[0]
        if m['kind'] in ('Cut', 'AccentCut'): l.new(t.outputs[1], p.inputs['Alpha'])
    x = n.new('ShaderNodeMix'); x.data_type = 'RGBA'; x.blend_type = 'MULTIPLY'; x.inputs[0].default_value = 1; x.inputs[7].default_value = col
    if look: l.new(look, x.inputs[6])
    else: x.inputs[6].default_value = (1, 1, 1, 1)
    c = x.outputs[2]
    if zoned:  # a middling gray with the creases of its picture
        a = n.new('ShaderNodeVertexColor'); a.layer_name = 'z'; s = n.new('ShaderNodeSeparateColor'); l.new(a.outputs[0], s.inputs[0]); g = n.new('ShaderNodeRGBToBW'); l.new(c, g.inputs[0]); e = lambda op, a_, b_: (lambda q: ([l.new(v, q.inputs[i]) if hasattr(v, 'links') else setattr(q.inputs[i], 'default_value', v) for i, v in enumerate((a_, b_))], setattr(q, 'operation', op), q.outputs[0])[-1])(n.new('ShaderNodeMath'))
        k_ = e('MINIMUM', e('MAXIMUM', e('DIVIDE', g.outputs[0], e('MAXIMUM', s.outputs[1], .0005)), .05), 2.); gray = e('MULTIPLY', e('ADD', e('MULTIPLY', k_, .4), .6), .32); whole = n.new('ShaderNodeMix'); whole.data_type = 'FLOAT'; l.new(s.outputs[2], whole.inputs[0]); l.new(gray, whole.inputs[2]); whole.inputs[3].default_value = .32
        rgb = n.new('ShaderNodeCombineColor'); [l.new(whole.outputs[0], rgb.inputs[i]) for i in range(3)]; y = n.new('ShaderNodeMix'); y.data_type = 'RGBA'; on = e('GREATER_THAN', s.outputs[0], 9); on.node.name = 'on'; l.new(on, y.inputs[0]); l.new(c, y.inputs[6]); l.new(rgb.outputs[0], y.inputs[7]); c = y.outputs[2]
    l.new(c, p.inputs['Base Color']); return k
def cabin(car):
    bpy.ops.wm.read_factory_settings(use_empty=True); folder = f'{Z.PARTS}/{car}'; info = json.load(open(folder + '/parts.json')); M = {m['slot']: m for m in info['materials']}; pics = {}
    for m in M.values():
        if m['map'] and m['map'] not in pics: pics[m['map']] = bpy.data.images.load(f"{folder}/{m['map']}.png")
    mats = {s: mat(s, m, pics, s in info.get('zoned', ())) for s, m in M.items() if m['kind'] not in ('Glass', 'Tire')}; steer = np.array(info['steering']['at'])
    for part in info['parts']:
        name = part['name']
        if name.startswith(('wheel', 'spokes', 'still', 'fast', 'caliper', 'mod_', 'wiper', 'window', 'stars', 'strips')) or 'glass' in name: continue
        V, I, S, K = Z.read(f'{folder}/SM_{car}_{name}.rmesh'); off = steer if name.startswith(('steering', 'paddle')) else Z.hang(car, name); at, keep, which = 0, [], []
        for i, (s, c) in enumerate(S): keep.append(I[at // 3:(at + c) // 3]) if s in mats else None; which += [s] * (c // 3) if s in mats else []; at += c
        if not which: continue
        T = np.concatenate(keep); me = bpy.data.meshes.new(name); P = (V[:, :3] + off) * [1, -1, 1]; me.vertices.add(len(P)); me.vertices.foreach_set('co', P.astype('f4').ravel()); me.loops.add(T.size); me.loops.foreach_set('vertex_index', T.ravel()); me.polygons.add(len(T)); me.polygons.foreach_set('loop_start', np.arange(0, T.size, 3))
        order = sorted(set(which)); [me.materials.append(mats[s]) for s in order]; nr = {s: i for i, s in enumerate(order)}; me.update(); me.polygons.foreach_set('material_index', [nr[s] for s in which]); me.polygons.foreach_set('use_smooth', [True] * len(T)); L = T.ravel(); uv = me.uv_layers.new(name='u'); q = V[L][:, 6:8].copy(); q[:, 1] = 1 - q[:, 1]; uv.data.foreach_set('uv', q.ravel())
        z = me.color_attributes.new('z', 'FLOAT_COLOR', 'CORNER'); k = np.zeros((len(L), 4), 'f4'); k[:, 3] = 1
        if K is not None: v = K[L]; zone = v[:, 0].astype(int) & 15; bits = v[:, 0].astype(int) >> 4; k[:, 0] = zone / 10; k[:, 1] = np.maximum(v[:, 1], .0001) ** 2.2; k[:, 2] = (bits & 27) > 0
        z.data.foreach_set('color', k.ravel()); me.normals_split_custom_set((V[L][:, 3:6] * [1, -1, 1]).tolist()); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    e = np.array(eye(car)); there = np.array([-e[0] * .95, e[1] + .06, e[2] - .55]); to = np.array([e[0] * .95, e[1] - .45, e[2] + .35]); wide = 66
    if car == 'nascar': there, to, wide = np.array([e[0] + .3, e[1] + .14, e[2] - .62]), np.array([e[0], e[1] - .36, e[2] + .2]), 70
    b = lambda v: np.array([-v[2], -v[0], v[1]]); sc = bpy.context.scene; cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera = cam; from mathutils import Vector; cam.location = b(there); cam.rotation_euler = Vector(b(to) - b(there)).to_track_quat('-Z', 'Y').to_euler(); cam.data.angle = 2 * math.atan(math.tan(math.radians(wide / 2)) * W / H * .8); cam.data.clip_start = .02
    w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; n, l = w.node_tree.nodes, w.node_tree.links; n['Background'].inputs[0].default_value = (.78, .88, 1, 1); n['Background'].inputs[1].default_value = 1.5; out = n.new('ShaderNodeBackground'); out.inputs[0].default_value = (.20, .25, .30, 1); path = n.new('ShaderNodeLightPath'); two = n.new('ShaderNodeMixShader'); l.new(path.outputs[0], two.inputs[0]); l.new(n['Background'].outputs[0], two.inputs[1]); l.new(out.outputs[0], two.inputs[2]); l.new(two.outputs[0], n['World Output'].inputs[0])  # what one sees through the windows is darker than what comes in
    for kind, at, power, size in (('AREA', e + [-e[0], .16, -.25], 4, .35), ('SUN', e + [0, 3, -3], 5.5, .06)): d = bpy.data.lights.new(kind, kind); d.energy = power; setattr(d, 'size' if kind == 'AREA' else 'angle', size); o = bpy.data.objects.new(kind, d); o.location = b(at); o.rotation_euler = (0, 0, 0) if kind == 'AREA' else Vector(b(np.array([.5, -1, 1.1]))).to_track_quat('-Z', 'Y').to_euler(); sc.collection.objects.link(o)
    sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 40; sc.cycles.max_bounces = 4; sc.cycles.transparent_max_bounces = 6; sc.render.threads_mode = 'AUTO'; sc.cycles.use_denoising = True; sc.render.resolution_x, sc.render.resolution_y = W * ONCE, H * ONCE; sc.view_settings.view_transform = 'Standard'; sc.view_settings.exposure = .55; tmp = tempfile.mkdtemp()
    def shot(n): sc.render.filepath = f'{tmp}/{n}.png'; sc.render.image_settings.file_format = 'PNG'; bpy.ops.render.render(write_still=True); return np.asarray(Image.open(f'{tmp}/{n}.png').convert('RGB')).astype('f4') / 255
    came = shot('came')  # as the car came; then once more in gray, for the colours
    for m, k in mats.items():
        if m in info.get('zoned', ()): k.node_tree.nodes['on'].inputs[1].default_value = .02
    seen = shot('seen'); cover = np.zeros((H * ONCE, W * ONCE, 9), 'f4'); sc.cycles.samples = 16; sc.cycles.use_denoising = False; sc.view_settings.exposure = 0; sc.view_settings.view_transform = 'Raw'
    for r in range(3):  # where each part is, three at a time
        k = bpy.data.materials.new('mask'); k.use_nodes = True; n, l = k.node_tree.nodes, k.node_tree.links; n.clear(); a = n.new('ShaderNodeVertexColor'); a.layer_name = 'z'; s = n.new('ShaderNodeSeparateColor'); l.new(a.outputs[0], s.inputs[0]); rgb = n.new('ShaderNodeCombineColor')
        for i in range(3): q = n.new('ShaderNodeMath'); q.operation = 'COMPARE'; l.new(s.outputs[0], q.inputs[0]); q.inputs[1].default_value = (r * 3 + i + 1) / 10; q.inputs[2].default_value = .03; l.new(q.outputs[0], rgb.inputs[i])
        em = n.new('ShaderNodeEmission'); l.new(rgb.outputs[0], em.inputs[0]); o = n.new('ShaderNodeOutputMaterial'); l.new(em.outputs[0], o.inputs[0]); sc.view_layers[0].material_override = k; sc.world = None; cover[..., r * 3:r * 3 + 3] = shot(f'mask{r}')
    half = lambda a: a.reshape(H, ONCE, W, ONCE, -1).mean((1, 3)); cover = np.clip(cover, 0, 1); gray = seen @ [.2126, .7152, .0722]; save = lambda a, n: Image.fromarray(np.clip(a * 255 + .5, 0, 255).astype('u1')).save(f'{OUT}/{n}.png', optimize=True)
    save(half(came), f'T_Cabin_{car}_0'); used = []
    for k in range(9):
        a = cover[..., k]; c = half(a[..., None]); lit = half((gray * a)[..., None]) / np.maximum(c, .01)
        name = f'{OUT}/T_Cabin_{car}_{k + 1}.png'
        if c.mean() < .0004:
            Image.new('RGBA', (4, 4)).save(name); continue  # not to be seen from there, but the menu asks for it
        used.append(k + 1); top = .78; L = np.concatenate([np.clip(lit / top, 0, 1) * (c > .004), c], 2); save(L, f'T_Cabin_{car}_{k + 1}')
    print('CABIN', car, used)
def hides():
    """A piece of each material, lit from the side, white: the menu lays the colour on it."""
    for k, (weave, across, deep, shine) in enumerate([(0, 1.6, 1.0, .35), (1, 2.6, .9, .3), (2, 1.2, .5, .05), (3, 2.2, 1.1, .08), (4, 3.2, .3, .7), (6, 1., .35, .8), (-1, 1, 0, 1.), (5, .8, .3, .55), (7, 1.4, 1.2, .0), (8, 2.4, 1., .15), (9, 1, 1, .2)]):
        n = 512; y, x = np.mgrid[0:n, 0:n] / n; A = np.zeros((n, n, 4)); A[..., :2] = .5; A[..., 2:] = .5
        if weave == 9:  # threads beside one another, wound
            t = (x * 9 + 0.0) % 1 - .5; u = (y * 16 + t * 1.2 + np.floor(x * 9) * .37) % 1 - .5; A[..., 0] = .5 + t * .8; A[..., 1] = .5 + u * .55; A[..., 2] = .5 - np.abs(u) ** 2 * .9 - np.abs(t) ** 3 * 2
        elif weave >= 0: s = np.asarray(Image.open(f'{ROOT}/unreal/Import/Weaves/T_Weave_{weave}_M.png')).astype('f4') / 255; i = (np.stack([y, x], 2) * across * 512).astype(int) % 512; A = s[i[..., 0], i[..., 1]]
        N = np.stack([(A[..., 0] * 2 - 1) * deep * 1.6, (A[..., 1] * 2 - 1) * deep * 1.6, np.ones((n, n))], 2); bow = np.stack([(x - .5) * .5, (y - .5) * .5, np.zeros((n, n))], 2); N = N + bow; N /= np.linalg.norm(N, axis=2, keepdims=True); l = np.array([-.5, -.62, .6]); l /= np.linalg.norm(l); h = l + [0, 0, 1]; h /= np.linalg.norm(h)
        c = .30 + .62 * np.clip(N @ l, 0, 1) + (A[..., 2] - .5) * .5; c = np.clip(c / .84, 0, 1) ** .7; gloss = np.clip(N @ h, 0, 1) ** (18 + shine * 60) * shine * .45
        if weave == -1: gloss = .5 * np.exp(-((x + y - .7) / .10) ** 2) + .18 * np.exp(-((x + y - 1.05) / .04) ** 2)
        Image.fromarray(np.clip(c[..., None].repeat(3, 2) * 255, 0, 255).astype('u1')).resize((256, 256), Image.LANCZOS).save(f'{OUT}/T_Hide_{k}.png', optimize=True); Image.fromarray(np.concatenate([np.full((n, n, 3), 255), np.clip(gloss * 255, 0, 255)[..., None]], 2).astype('u1'), 'RGBA').resize((256, 256), Image.LANCZOS).save(f'{OUT}/T_Gleam_{k}.png', optimize=True)
if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if a in os.listdir(Z.PARTS)] or sorted(c for c in os.listdir(Z.PARTS) if '_' not in c and json.load(open(f'{Z.PARTS}/{c}/parts.json')).get('zoned')); hides(); [cabin(c) for c in args]
