"""Pictures of a car with its doors open, from the files the game reads:  python tools/doors/look.py <car> <left> <right> <name> <views> [kit]   (python with bpy, scipy, pillow; the pictures land in the folder it is run from)
<left>, <right>: degrees. <views>: names out of VIEWS, or eye and target in metres and the angle of view, such as -2/1/.5>-.8/.6/-.7@40; with an R in front it is the same from the other side. `ask=x,y`: what is at that spot of the last picture. `holes`: everything grey and the backs of panels red, which shows where one looks into a gap."""
import os, sys, io, math, json, gzip, struct, numpy as np, bpy
from PIL import Image; from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import build as B
car, left, right, out, views = sys.argv[1:6]; more = sys.argv[6:]; ask = [tuple(map(float, m[4:].split(','))) for m in more if m.startswith('ask=')]; holes = 'holes' in more; kit = next((m for m in more if not m.startswith('ask=') and m != 'holes'), '')
VIEWS = dict(q='-4/1.55/1.9>-.7/.66/-.05@40', IN='-2.35/1.35/1.55>-.75/.62/-.15@46', f='-3.2/1.5/-3>-.9/.66/0@42', jamb='-1.75/1.1/-.35>-.72/.55/-.1@62', edge='-2/1/.9>-1.1/.62/-.3@42', top='-2.1/3/.6>-.9/.5/-.1@42', side='-4.4/1.1/0>-.8/.72/0@36', hinge='-1.6/.95/-.1>-.86/.6/-.74@34', back='-1.7/1.1/1.5>-.85/.75/.5@36', seat='-.37/1.12/.12>-.8/.7/-.35@62', shut='-2.2/1.2/1.4>-.9/.75/.2@40')
h, parts, (b, o) = B.model(car); db, dh, do = B.unpack(f'{B.SRC}/doors/{car}.bin'); move = json.load(open(f'{B.SRC}/doors/list.json'))[car]; swap = lambda v: np.stack([v[..., 0], -v[..., 2], v[..., 1]], -1)
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; imgs = {}
def pic(i):
    if i not in imgs: a, l = h['images'][i][:2]; f = os.path.abspath(f'.im-{car}-{i}.png'); os.path.exists(f) or Image.open(io.BytesIO(b[o + a:o + a + l])).convert('RGBA').save(f); imgs[i] = bpy.data.images.load(f)
    return imgs[i]
KIT = dict(paint=None, dark=(.02, .02, .022, .7, 0), carbon=(.02, .02, .022, .3, 0), gloss=(.01, .01, .01, .2, 0), rubber=(.02, .02, .02, .8, 0), metal=(.4, .4, .42, .35, 1), steel=(.4, .4, .42, .35, 1), washer=(.4, .4, .42, .35, 1), bolt=(.3, .3, .32, .35, 1), mesh=(.02, .02, .02, .6, 0))
def material(name, paint=(.02, .055, .22), own=True):
    d = h['mats'].get(name, {}) if own else {}; m = bpy.data.materials.new(name); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; P = N['Principled BSDF']; c = d.get('color') or [.2, .2, .2]; P.inputs['Base Color'].default_value = (*c[:3], 1); P.inputs['Roughness'].default_value = max(.05, d.get('rough', .6)); P.inputs['Metallic'].default_value = d.get('metal', 0)
    if d.get('role') == 'paint' or name == 'paint': P.inputs['Base Color'].default_value = (*paint, 1); P.inputs['Metallic'].default_value = .45; P.inputs['Roughness'].default_value = .35; P.inputs['Coat Weight'].default_value = 1
    elif d.get('map') is not None:
        t = N.new('ShaderNodeTexImage'); t.image = pic(d['map']); L.new(t.outputs[0], P.inputs['Base Color'])
        if d.get('alpha') or d.get('cut'): L.new(t.outputs[1], P.inputs['Alpha'])
    if not own and KIT.get(name): r, g, b_, rough, metal = KIT[name]; P.inputs['Base Color'].default_value = (r, g, b_, 1); P.inputs['Roughness'].default_value = rough; P.inputs['Metallic'].default_value = metal
    if d.get('role') in ('glass', 'lens') or 'glass' in name.lower(): P.inputs['Base Color'].default_value = (.05, .06, .07, 1); P.inputs['Alpha'].default_value = .28; P.inputs['Roughness'].default_value = .02
    if holes: g = N.new('ShaderNodeNewGeometry'); x = N.new('ShaderNodeMixRGB'); x.inputs[1].default_value = (.35, .35, .35, 1); x.inputs[2].default_value = (.9, 0, .02, 1); L.new(g.outputs['Backfacing'], x.inputs[0]); L.new(x.outputs[0], P.inputs['Base Color']); L.new(x.outputs[0], P.inputs['Emission Color']); L.new(g.outputs['Backfacing'], P.inputs['Emission Strength']); P.inputs['Metallic'].default_value = 0; P.inputs['Roughness'].default_value = .8; P.inputs['Coat Weight'].default_value = 0; return m
    if d.get('role') == 'mirror': P.inputs['Metallic'].default_value = 1; P.inputs['Base Color'].default_value = (.8, .8, .8, 1); P.inputs['Roughness'].default_value = .02
    return m
def turned(side, deg):  # how a door stands at that many degrees: turned about its line, and moved along `slide` by the same share
    q = move[side]; a = np.array(q['axis'], float); a /= np.linalg.norm(a); t = math.radians(deg); K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]]); return np.eye(3) + math.sin(t) * K + (1 - math.cos(t)) * K @ K, np.array(q['hinge']), np.array(q.get('slide', [0, 0, 0])) * deg / q['open']
sign = {'L': -1, 'R': 1}; pose = {'L': turned('L', float(left)), 'R': turned('R', float(right))}
def pose_strap(side):
    q = move[side].get('strap')
    if not q: return None
    R, H, s = pose[side]; pin, hole = np.array(q['pin']), np.array(q['hole']); to = R @ (hole - H) + H + s - pin; was = hole - pin; ax = np.array(q['axis'], float); ax /= np.linalg.norm(ax); flat = lambda v: v - ax * (v @ ax); u, v = flat(was), flat(to); t = math.atan2(np.cross(u, v) @ ax, u @ v); K = np.array([[0, -ax[2], ax[1]], [ax[2], 0, -ax[0]], [-ax[1], ax[0], 0]]); return np.eye(3) + math.sin(t) * K + (1 - math.cos(t)) * K @ K, pin, np.zeros(3)
for s in B.SIDES: pose['strap' + s] = pose_strap(s) if s in move else None
mats = {}; tell = {}
def put(V, F, N, U, mat, to, own, note):
    if not len(F): return
    used, inv = np.unique(F, return_inverse=True); G = inv.reshape(-1, 3); P, NN = V[used], N[used]
    if pose.get(to): R, H, s = pose[to]; P = (P - H) @ R.T + H + s; NN = NN @ R.T
    me = bpy.data.meshes.new(mat); me.vertices.add(len(P)); me.vertices.foreach_set('co', swap(P).ravel()); me.loops.add(G.size); me.loops.foreach_set('vertex_index', G.ravel()); me.polygons.add(len(G)); me.polygons.foreach_set('loop_start', np.arange(len(G)) * 3); me.update(calc_edges=True); me.polygons.foreach_set('use_smooth', [True] * len(G))
    if U is not None: u = me.uv_layers.new(name='uv'); t = U[used][G.ravel()].copy(); t[:, 1] = 1 - t[:, 1]; u.data.foreach_set('uv', t.ravel().astype('f4'))
    NN = NN / (np.linalg.norm(NN, axis=1, keepdims=True) + 1e-9); me.normals_split_custom_set(swap(NN)[G.ravel()].tolist()); k = (mat, own); mats[k] = mats.get(k) or material(mat, own=own); me.materials.append(mats[k]); x = bpy.data.objects.new(note, me); sc.collection.objects.link(x)
bit = lambda bb, oo, at, n: np.unpackbits(np.frombuffer(bb, 'u1', (n + 7) // 8, oo + at), bitorder='little')[:n].astype(bool)
def lay(ps, table, cuts, gone, own, tag):
    by = {q['part']: q for q in table}
    for p in ps:
        if p['group'] in ('kit' if own else '-', 'wing' if own else '-', 'wheelF', 'wheelR', 'caliperF', 'caliperR', 'contact'): continue
        V = p['V'] + (np.array(h['steering']['at']) if own and p['group'] == 'steering' else 0); n = len(p['F']); rest = ~gone.get(p['i'], np.zeros(n, bool)); q = by.get(p['i'], {})
        for to in ('L', 'R', 'strapL', 'strapR', 'gone'):
            if to in q: t = bit(db, do, q[to], n); (put(V, p['F'][t & rest], p['N'], p['U'], p['mat'].replace('car:', ''), to, own or p['mat'].startswith('car:'), f"{tag}{p['i']} {p['group']} {p['mat']} door {to}") if to != 'gone' else None); rest &= ~t
        put(V, p['F'][rest], p['N'], p['U'], p['mat'].replace('car:', ''), 'body', own or p['mat'].startswith('car:'), f"{tag}{p['i']} {p['group']} {p['mat']}")
    for m in cuts: G = lambda k, t, w: np.frombuffer(db, t, m['verts'] * w, do + m[k]).reshape(-1, w); put(G('pos', '<f4', 3).astype(float), np.frombuffer(db, '<u2', m['tris'] * 3, do + m['idx']).reshape(-1, 3).astype(int), G('nor', 'i1', 4)[:, :3] / 127., G('uv', '<f4', 2) if 'uv' in m else None, m['mat'], m['to'], own, f"{tag} {'cut ' + str(m['part']) if 'part' in m else 'new'} {m['mat']} {m['to']}")
if kit:
    _, kp, gone = B.kit(kit); q = dh['kits'][kit]
    for r in q['back']: gone[r['part']] = gone[r['part']] & ~np.any([bit(db, do, r[k], r['tris']) for k in ('L', 'R', 'body') if k in r], 0)
    lay(parts, dh['parts'], [m for m in dh['cut'] if not (m['part'] in gone and gone[m['part']].all())] + dh['made'], gone, True, ''); lay([p for p in kp if p['group'] in ('kit', 'wing')], q['parts'], q['cut'], {}, False, 'kit ')
else: lay(parts, dh['parts'], dh['cut'] + dh['made'], {}, True, '')
ground = min(p['V'][:, 1].min() for p in parts if p['group'] == 'body') - .1; g = bpy.data.meshes.new('g'); g.from_pydata([(-9, -9, ground), (9, -9, ground), (9, 9, ground), (-9, 9, ground)], [], [(0, 1, 2, 3)]); gm = bpy.data.materials.new('g'); gm.use_nodes = True; gm.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (.11, .115, .125, 1); g.materials.append(gm); sc.collection.objects.link(bpy.data.objects.new('ground', g))
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.62, .72, .9, 1); w.node_tree.nodes['Background'].inputs[1].default_value = .8
def aim(ob, to): ob.rotation_euler = (Vector(swap(np.array(to, float)).tolist()) - ob.location).to_track_quat('-Z', 'Y').to_euler()
for s in (-1, 1):
    for at, to, size, e in (((-4, 3.6, -2.5), (-.8, .6, 0), 2., 330), ((-2, 3.8, 3.5), (-.8, .6, 0), 2.5, 200)): l = bpy.data.lights.new('l', 'AREA'); l.size = size; l.energy = e if any(v.startswith('R') for v in views.split(',')) == (s > 0) else e * .15; x = bpy.data.objects.new('l', l); x.location = swap(np.array(at, float) * [-s, 1, 1]).tolist(); aim(x, np.array(to) * [-s, 1, 1]); sc.collection.objects.link(x)
sc.render.engine = 'CYCLES'; sc.cycles.samples = 14; sc.cycles.use_denoising = True; W, H = 1000, 640; sc.render.resolution_x, sc.render.resolution_y = W, H; sc.view_settings.view_transform = 'AgX'; ims = []
for i, v in enumerate(views.split(',')):
    r = v[0] == 'R'; e, t = VIEWS.get(v[r:], v[r:]).split('>'); t, f = t.split('@'); e, t = (np.array([float(q) for q in k.split('/')]) * ([-1, 1, 1] if r else 1) for k in (e, t)); cam = bpy.data.cameras.new('c'); cam.angle = math.radians(float(f)); cam.clip_start = .02; x = bpy.data.objects.new('c', cam); x.location = swap(e).tolist(); aim(x, t); sc.collection.objects.link(x); sc.camera = x; file = os.path.abspath(f'{out}-{i}.png')
    if not ask: sc.render.filepath = file; bpy.ops.render.render(write_still=True); ims.append(Image.open(file).convert('RGB')); os.remove(file)
if ask:  # what lies at a spot of the picture, and the loose piece it is part of
    bpy.context.view_layer.update(); dg = bpy.context.evaluated_depsgraph_get(); M = x.matrix_world
    for px, py in ask:
        z = -(W / 2) / math.tan(cam.angle / 2); at = M.translation.copy(); d = (M.to_3x3() @ Vector((px - W / 2, H / 2 - py, z))).normalized()
        for _ in range(4):
            hit, loc, nor, face, ob, _m = sc.ray_cast(dg, at, d)
            if not hit: print('nothing'); break
            me = ob.data; near = {ob.name}; V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', V); V = V.reshape(-1, 3); F = np.empty(len(me.loops), int); me.loops.foreach_get('vertex_index', F); L, lo, hi, cnt = B.pieces(V, F.reshape(-1, 3)); k = L[face]; back = lambda v: np.round([v[0], v[2], -v[1]], 3).tolist(); print((px, py), ob.name, 'at', back(loc), 'piece', int(cnt[k]), back(lo[k]), back(hi[k])); at = loc + d * .002
            if 'glass' not in ob.name.lower(): break
else: w_ = 2 if len(ims) > 1 else 1; sh = Image.new('RGB', (W * w_, H * -(-len(ims) // w_))); [sh.paste(m, (i % w_ * W, i // w_ * H)) for i, m in enumerate(ims)]; sh.save(out + '.png')
