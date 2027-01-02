"""Pictures of every material the houses are made of, taken off Blender's own, so that Unreal shows the same marble, oak and leather: T_Ho<name>_C (color, and what one sees through) and T_Ho<name>_M (slope, roughness, shade). Used by build_houses.py."""
from house_parts import *; from PIL import Image; import glob
nice = lambda n: re.sub(r'\W+', '_', n)
import re
BLEND = .14; GRID = {'Checker': (1.2, -.01), 'Stone': None}  # grids meet by themselves; everything else is faded into itself at the edges
def tile(m):
    n = m.name; q = m.get('tile')
    if n.startswith('Tiles'): return 1., 1., -.013, False
    if n == 'Checker': return 1.2, 1.2, -.01, False
    if n in ('Boards', 'WalnutBoards'): return .19 * 12, 4.4, 0., False
    if q is not None and not isinstance(q, (int, float)): return q[0], q[1], 0., False
    q = dict(Marble=3.4, BlackMarble=3.4, Calacatta=3.4, Onyx=4., Terrazzo=2., Green=3.4).get(n, q or 1.5); return q, q, 0., True
def shot(m, socket, W, H, x0, y0, w, h, own):
    """One input of a material as a picture: laid on a plane and glowing with nothing else."""
    s = bpy.context.scene; s.render.engine = 'CYCLES'; s.cycles.device = 'CPU'; s.cycles.samples = 4 if socket != 'Normal' else 2; s.cycles.use_denoising = False; s.render.bake.margin = 0
    i = bpy.data.images.new('shot', W, H, float_buffer=True, alpha=False); i.colorspace_settings.name = 'Non-Color'; t = m.node_tree; n = t.nodes.new('ShaderNodeTexImage'); n.image = i; t.nodes.active = n; b = t.nodes['Principled BSDF']; out = next(q for q in t.nodes if q.type == 'OUTPUT_MATERIAL'); was = out.inputs[0].links[0].from_socket
    o = mesh('plane', [(x0, y0, 0), (x0 + w, y0, 0), (x0 + w, y0 + h, 0), (x0, y0 + h, 0)], [(0, 1, 2, 3)], m); u = o.data.uv_layers.new(name='UVMap').data; [setattr(u[k], 'uv', q) for k, q in enumerate(((0, 0), (1, 0), (1, 1), (0, 1)))]; bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    if socket == 'Normal': t.links.new(b.outputs[0], out.inputs[0]); bpy.ops.object.bake(type='NORMAL', normal_space='TANGENT')
    else:
        e = t.nodes.new('ShaderNodeEmission'); k = b.inputs[socket]
        if k.links: t.links.new(k.links[0].from_socket, e.inputs[0])
        else: v = k.default_value; e.inputs[0].default_value = tuple(v) if hasattr(v, '__len__') else (v, v, v, 1)
        t.links.new(e.outputs[0], out.inputs[0]); bpy.ops.object.bake(type='EMIT'); t.nodes.remove(e)
    t.links.new(was, out.inputs[0]); t.nodes.remove(n); a = np.empty(W * H * 4, 'f4'); i.pixels.foreach_get(a); bpy.data.images.remove(i); bpy.data.objects.remove(o, do_unlink=True); return a.reshape(H, W, 4)[::-1, :, :3]
srgb = lambda a: np.where(a <= .0031308, a * 12.92, 1.055 * np.maximum(a, 1e-8) ** (1 / 2.4) - .055)
def fade(a, W, H): # the picture is a little larger than its tile: its far edge fades into the near one
    k, l = a.shape[1] - W, a.shape[0] - H; f = np.linspace(0, 1, k)[None, :, None]; f = f * f * (3 - 2 * f); g = np.linspace(0, 1, l)[:, None, None]; g = g * g * (3 - 2 * g); a = a.copy()
    a[:, :k] = a[:, :k] * f + a[:, W:] * (1 - f); a = a[:, :W]; a[-l:] = a[-l:] * 1.; a[:l] = a[:l] * g + a[H:] * (1 - g); return a[:H]
def keep(out, name, C=None, A=None, N=None, Q=None):
    if C is not None: c = (np.clip(srgb(np.clip(C, 0, 1)), 0, 1) * 255 + .5).astype('u1'); Image.fromarray(np.dstack([c, (np.clip(A, 0, 1) * 255 + .5).astype('u1')]) if A is not None else c).save(f'{out}/T_Ho{name}_C.png', compress_level=4)
    if N is not None or Q is not None: h, w = (N if N is not None else Q).shape[:2]; n = N if N is not None else np.full((h, w, 3), (.5, .5, 1.)); q = Q if Q is not None else np.full((h, w), .5); Image.fromarray((np.clip(np.dstack([n[..., 0], 1 - n[..., 1], q, np.ones((h, w))]), 0, 1) * 255 + .5).astype('u1')).save(f'{out}/T_Ho{name}_M.png', compress_level=4)
FOLIAGE = {'SheerCloth', 'LinenCloth'}
def look(out, m):
    """What Unreal needs to know about one material, and its pictures."""
    t = m.node_tree; b = t.nodes.get('Principled BSDF'); n = nice(m.name); q = dict(color=(1, 1, 1), rough=.5, metal=0., coat=0., surf=None, size=(1, 1), bump=0., glow=0., own=False, picture=False, leaf=False, glass=False, sheen=0., water=False, fire=False, clear=1.)
    if b is None: k = next((x for x in t.nodes if x.type == 'BSDF_TRANSPARENT'), None); return q | dict(glass=True, color=tuple(k.inputs[0].default_value)[:3] if k else (.9, .95, .94), rough=.02)
    I = b.inputs; v = lambda k: I[k].default_value; q.update(rough=round(v('Roughness'), 3), metal=round(v('Metallic'), 3), coat=round(v('Coat Weight'), 3), sheen=round(v('Sheen Weight'), 3), clear=round(v('Alpha'), 3), leaf=n != 'Pebble' and any(x.type == 'BSDF_TRANSLUCENT' for x in t.nodes)); g = v('Emission Strength') if any(v('Emission Color')[:3]) or I['Emission Color'].links else 0; g = .6 if I['Emission Strength'].links else g
    if n == 'HomeWater': return q | dict(water=True, color=tuple(v('Base Color'))[:3])
    if n == 'HomeFire': return q | dict(fire=True, color=(1, .34, .06), glow=8)
    source = 'Emission Color' if g > 0 and (I['Emission Color'].links or not I['Base Color'].links) else 'Base Color'; q['glow'] = round(g, 3); own = m.name in IMAGES or any(x.type == 'UVMAP' for x in t.nodes); drawn = [k for k in (source, 'Roughness', 'Normal') if I[k].links]
    if source not in drawn: q['color'] = tuple(round(x, 4) for x in tuple(v(source))[:3])
    if not drawn: return q
    if m.name in IMAGES: # drawn already
        S_IM = next(x for x in t.nodes if x.type == 'TEX_IMAGE').image; w, h = S_IM.size; a = np.empty(w * h * 4, 'f4'); S_IM.pixels.foreach_get(a); a = a.reshape(h, w, 4)[::-1, :, :3]; Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype('u1')).save(f'{out}/T_Ho{n}_C.png'); return q | dict(surf=n, picture=True, color=(1, 1, 1))
    x0 = y0 = 0.; w = h = 1.; W = H = 512; soft = False
    if not own: w, h, o, soft = tile(m); x0 = y0 = o; r = (1024 if max(w, h) <= 1.05 else 2048) // int(OPT.get('small', 1)); W, H = (r, int(round(r * h / w / 4)) * 4) if w >= h else (int(round(r * w / h / 4)) * 4, r)
    f = 1 + BLEND if soft else 1; w_, h_, W_, H_ = w * f, h * f, int(W * f), int(H * f); get = lambda k: (lambda a: fade(a, W, H) if soft else a)(shot(m, k, W_, H_, x0, y0, w_, h_, own)); C = get(source) if source in drawn else None; Q = get('Roughness')[..., 0] if 'Roughness' in drawn else None; N = get('Normal') if 'Normal' in drawn else None
    if N is not None: d = np.abs(N[..., :2] - .5).mean(); N = N if d > .0025 else None
    keep(out, n, C, None, N, Q); more = N is not None or Q is not None; return q | dict(surf=n, picture=C is not None, more=more, size=(w, h) if not own else (1, 1), bump=1. if N is not None else 0., own=Q is not None, rough=.5 if Q is not None else q['rough'], color=(1, 1, 1) if C is not None else q['color'])
def slots(out): return {s for f in glob.glob(f'{out}/home_*.json') if 'things' not in f and 'parts' not in f and 'looks' not in f for s in json.load(open(f))['slots']}
CHOSEN = {}
def everything(B):
    def away(): bpy.data.batch_remove([o for g in GROUPS.values() for o in g['objs']]); GROUPS.clear(); PROPS_.clear(); LAMPS_.clear() # only the materials are wanted; with everything standing about, each new thing takes longer
    if 'house' in OPT: B.HOUSES[OPT['house']](); return  # only what stands in that one, with only=: a few new materials without building everything
    for f in [*B.HOUSES.values(), *[(lambda k=k: choices([k])) for k in KINDS], movers]: f(); away()
    for p in SLOTTED:
        for c in PARTS[p]: CHOSEN.setdefault(p, {})[c] = chosen(p, c).name
def looks(out, B):
    os.makedirs(out, exist_ok=True)
    everything(B); [setattr(m, 'use_fake_user', True) for m in bpy.data.materials]; bpy.data.batch_remove([*bpy.data.objects, *bpy.data.meshes]); a, b = map(int, OPT.get('part', '1/1').split('/')); names = sorted({s for s in slots(out) if s[0] != '@'} | {n for L_ in CHOSEN.values() for n in L_.values()} | {'PaneDim'}); L_ = {}
    for n in names[a - 1::b]:
        t = time.time(); m = bpy.data.materials.get(n)
        if m is None: print('NO MATERIAL', n); continue
        if 'only' in OPT and n not in OPT['only'].split(','): continue
        L_[nice(n)] = look(out, m); print('%-16s %.1f s' % (n, time.time() - t), {k: v for k, v in L_[nice(n)].items() if k in ('size', 'rough', 'glow', 'surf')}, flush=True) if time.time() - t > 6 else None
    json.dump(dict(looks=L_, chosen={p: {c: nice(n) for c, n in q.items()} for p, q in CHOSEN.items()}), open(f'{out}/looks{a if b > 1 else ""}.json', 'w')); print(len(L_), 'looks')

# ================ scanned things: their own pictures
def scan_look(out, m, most):
    t = m.node_tree; b = next((x for x in t.nodes if x.type == 'BSDF_PRINCIPLED'), None); n = nice(m.name); I = b.inputs
    def image(k):
        s = I[k].links[0].from_node if I[k].links else None; seen = 0
        while s is not None and s.type != 'TEX_IMAGE' and seen < 8: l = next((x for x in s.inputs if x.links), None); s = l.links[0].from_node if l else None; seen += 1
        if s is None or s.image is None: return None
        i = s.image; i = i if max(i.size) <= most else i.copy(); f = most / max(i.size); f < 1 and i.scale(int(i.size[0] * f), int(i.size[1] * f)); w, h = i.size; a = np.empty(w * h * 4, 'f4'); i.pixels.foreach_get(a); return a.reshape(h, w, 4)[::-1]
    c, r, g = image('Base Color'), image('Roughness'), image('Normal'); a = image('Alpha') if I['Alpha'].links else None; cut = a is not None and (a[..., 3] if a[..., 3].min() < .9 else a[..., 0]).min() < .5; more = r is not None or g is not None
    if c is not None: C = c[..., :3]; alpha = (a[..., 3] if a[..., 3].min() < .9 else a[..., 0]) if cut else None; Image.fromarray((np.clip(np.dstack([C, alpha]) if cut else C, 0, 1) * 255 + .5).astype('u1')).save(f'{out}/T_Ho{n}_C.png', compress_level=4)
    if more:
        h, w = max((x.shape[:2] for x in (r, g) if x is not None)); fit = lambda x: x if x is None or x.shape[:2] == (h, w) else np.asarray(Image.fromarray((np.clip(x, 0, 1) * 255).astype('u1')).resize((w, h))) / 255.; r, g = fit(r), fit(g); keep(out, n, N=g[..., :3] if g is not None else None, Q=r[..., 1] if r is not None else None)
    green_ = cut or any(k in n for k in ('leaf', 'leaves', 'fern', 'grass', 'shrub', 'plant', 'foliage')); metal = I['Metallic']
    return dict(color=(1, 1, 1) if c is not None else tuple(I['Base Color'].default_value)[:3], rough=.5 if r is not None else I['Roughness'].default_value, metal=0. if metal.links else metal.default_value, coat=0., surf=n, size=(1, 1), bump=1. if g is not None else 0., glow=0., own=r is not None, picture=c is not None, more=more, leaf=bool(green_), cut=bool(cut), glass=False, sheen=0., water=False, fire=False, clear=1.)
# How many triangles a scanned thing may have. They come with up to 1.6 million; there are hundreds of them in a house, and leaves are what costs a picture most
MOST = dict(island_tree_01=230000, island_tree_02=170000, quiver_tree_01=45000, quiver_tree_02=40000, shrub_04=2600, shrub_01=26000, shrub_03=3600, potted_plant_01=36000, potted_plant_02=24000, anthurium_botany_01=20000, calathea_orbifolia_01=7000, horse_statue_01=16000, Pebbles=3200, Turf=3000, fern_02_1=1300, fern_02_2=1300)
def lighter(P, k):
    """Takes triangles away where they show least, evenly over the whole thing."""
    has = sum(len(p.vertices) - 2 for o, _ in P for p in o.data.polygons); most = MOST.get(k, 12000)
    if has <= most * 1.1: return
    for o, _ in P:
        if o.data.users > 1: o.data = o.data.copy()
        d = o.modifiers.new('Lighter', 'DECIMATE'); d.ratio = most / has; bpy.context.view_layer.update(); me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); o.modifiers.remove(d); o.data = me
    print('%-26s %8d -> %d' % (k, has, sum(len(p.vertices) - 2 for o, _ in P for p in o.data.polygons)))
def things(out, B):
    used = {}; [used.update(json.load(open(f))['props']) for f in glob.glob(f'{out}/home_*.json') if 'home_things' not in f and 'home_parts' not in f]; a, b = map(int, OPT.get('part', '1/1').split('/')); M_, L_, todo = [], {}, sorted(used.items(), key=lambda k: k[0])[a - 1::b]
    for k, (name, part_) in todo:
        P = B.piece(name, part_); lighter(P, k); q = B.arrays(P); m = B.store(out, '_' + k, q) if q else None
        if not m: print('nothing in', k); continue
        M_.append(m)
        for o, _ in P:
            for s in o.material_slots:
                if s.material and nice(s.material.name) not in L_: L_[nice(s.material.name)] = look(out, s.material) if name in OWN_PROPS else scan_look(out, s.material, 2048 if 'tree' in name else 1024)
    json.dump(dict(models=M_, looks=L_), open(f'{out}/things{a if b > 1 else ""}.json', 'w')); print(len(M_), 'things', sum(m['triangles'] for m in M_), 'triangles'); [print('  %-30s %8d' % (m['file'][5:], m['triangles'])) for m in sorted(M_, key=lambda m: -m['triangles'])[:9]]
def weigh(B, H, models):
    """What the heaviest house of each kind costs, whatever its owner has chosen: what would be drawn if nothing of it were hidden or far away."""
    tri = {m['file'][5:]: m['triangles'] for m in models}; G = {k: v for q in H for k, v in q['groups'].items()}; heavy = lambda g: (sum(tri[n] for n in g['mesh']) + sum(tri.get('_' + p[0], 0) for p in g['props']), len(g['props']), len(g['lamps']))
    for h in B.HOUSES:
        t, n, l = heavy(G[h + '_body']); at = {}
        for g, q in G.items():
            m = re.match(rf'{h}_(\w+?)_', g) or re.match(r'(fire|chairs|feature|art|bench|lounge|garden|sign|plants|rug)(?:wide)?_', g)
            if m and m[1] not in ('body', 'gdoor') and not (h == 'tower' and m[1] == 'garden') and not (g.startswith('featurewide') and h != 'glass') and not (g.startswith('feature_') and h == 'glass'): w = heavy(q); at[m[1]] = max(at.get(m[1], (0, 0, 0, '')), (*w, g))
        print('%s: at most %.1f million triangles, %d things, %d lamps; the heaviest: %s' % (h, (t + sum(a[0] for a in at.values())) / 1e6, n + sum(a[1] for a in at.values()), l + sum(a[2] for a in at.values()), ', '.join('%s %.1f' % (a[3], a[0] / 1e6) for a in sorted(at.values(), reverse=True)[:3])))
def gather(out, B):
    """One file for the scripts inside Unreal (home_parts.json), one for the game (home_parts.txt)."""
    J = lambda k: [json.load(open(f)) for f in sorted(glob.glob(f'{out}/{k}*.json')) if 'home_parts' not in f]; H = J('home_'); L_ = J('looks'); O = J('things'); models = [m for q in H + O for m in q['models']]; looks_ = {}; [looks_.update(q['looks']) for q in L_ + O]; wears = L_[0]['chosen']; groups = {k: v for q in H for k, v in q['groups'].items()}; num = lambda v: ' '.join('%.5g' % x for x in v)
    need = {s for m in models for s in m['slots'] if s[0] != '@'} | {n for q in wears.values() for n in q.values()}; lost = need - set(looks_); assert not lost, lost; txt = ['# written by tools/unreal/houses/build_houses.py: what the houses are made of, in Unreal\'s axes and metres', *[f'wear {p} {c} {n}' for p, q in wears.items() for c, n in q.items()]]; files = {m['file'][5:] for m in models}
    for g, q in groups.items():
        txt.append(f"group {g} {int(g in q['mesh'])}"); txt += [f'prop {n} 0 0 0 0 0 0 1 1 1 1' for n in q['mesh'] if n != g]; txt += ['prop _' + ' '.join((x[0], num(x[1:]))) for x in q['props'] if '_' + x[0] in files]; txt += [f"lamp {x['kind']} {num(x['at'])} {num(x['way'])} {num(x['up'])} {num((x['sx'], x['sy'], x['power'], *x['color'], x['angle']))}" for x in q['lamps']]
    [txt.append(f'letter {c} {w}') for q in H for c, w in q.get('widths', {}).items()]
    for f in sorted(glob.glob(f'{out}/home_*.json')):
        h = os.path.basename(f)[5:-5].rstrip('0123456789')
        if h in B.HOUSES: txt += [f'thing {h} {p} {c} {m} {num(X)}' for p, c, m, *X in json.load(open(f))['things']]
    open(f'{out}/home_parts.txt', 'w').write('\n'.join(txt) + '\n'); json.dump(dict(models=models, looks=looks_, wears=wears), open(f'{out}/home_parts.json', 'w')); print(len(models), 'models', sum(m['triangles'] for m in models), 'triangles', len(looks_), 'looks', len(groups), 'groups', len(txt), 'lines'); weigh(B, H, models)
