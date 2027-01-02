"""The three houses and the custom shop as models to walk through, built from plan.py: the bare house, everything one can choose as a model of its own, doors, lifts and the elevator as parts that move.
    pip install bpy numpy pillow, or run it inside Blender 5; after fetch.py
    python build_houses.py write FOLDER [glass tower estate shop choices looks things gather] [part=1/3] [small=4: pictures a quarter as fine, for a quick try]     .rmesh files (see car_parts.py), T_Ho*.png, and one home_*.json for each; no names: all of it, in this order
    python build_houses.py paint PICTURE.jpg glass|tower|estate|shop VIEW[,VIEW] [look=coast] [Part=choice ...] [width=1280 rays=48] [name=Night_Shift logo=3: what stands on the front]
Instead of choices: movers and any of KINDS, each on its own, to run several at a time.
In the game a slot called @walls wears whatever the owner has chosen for the walls: home_things.json says which look that is. Game axes in the .rmesh: -z ahead is x there, right is y, up is z."""
import re, shutil; from house_bodies import *; from PIL import Image
C_ = Matrix(((0, 1, 0, 0), (1, 0, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)))  # Blender's axes to Unreal's
nice = lambda n: re.sub(r'\W+', '_', n)

# ================ pictures
def paint(out, house, views):
    views = views.split(','); view = views[0]
    theme = THEMES.get(OPT.get('look', 'coast'), {}); look = {p: theme.get(p, L_[0]) for p, L_ in PARTS.items()}; look.update({k: v for k, v in OPT.items() if k in PARTS}); [PARTS.__setitem__(k, [look[k]]) for k in PARTS]; p = HOUSES[house](); choices([k for k in KINDS if k not in ('letters', 'logos') and k != ('feature' if house == 'glass' else 'featurewide')]); movers(); OPT.get('name') and named(OPT['name'].replace('_', ' '), int(OPT.get('logo', 1)))
    cars = ['sp3', 'gt3r']; show = [(f'{house}_body', Matrix(), None)] + [(g, Matrix(), None) for g in GROUPS if (m := re.match(rf'{house}_(\w+?)_(\w+)$', g)) and m[1] in look and look[m[1]] == m[2] and m[1] != 'gdoor'] + [(m, X, None) for part_, c, m, X in THINGS[house] if look[part_] == c]
    z = {'glass': -5.4, 'tower': 100., 'estate': 0., 'shop': .02}[house]; mine = [q for q in p.spots]
    for i, (x, y, yaw, lift, turn) in enumerate(mine):
        X = T(x, y, z, math.degrees(yaw)); up = 0.
        if turn: show += [('Turntable', X, None), ('TurntableRing', X, None)]
        elif lift and i % 3 == 1: up = 1.95; show += [('LiftPosts', X, None), ('LiftDeck', X @ T(0, 0, up), None)]
        if i % 5 != 4 and OPT.get('cars') != '0': kit.car(cars[i % 2], x, y, z + (.03 if turn else up), 180 + math.degrees(yaw), (None, (.6, .6, .58), (.012, .013, .016), (.8, .42, .01), (.015, .06, .16), (.35, .36, .38))[i % 6], 0 if i % 3 else .35)
    for k, x, y, along, half, lo, hi in p.doors:
        A_ = 0 if along == 'x' else 90
        if k == 0: [show.append((f"{house}_slider{'12' if half > 1.1 else '10'}", T(x, y, lo, A_) @ T(s * half / 2, 0), None)) for s in (-1, 1)]
        if k == 1: [show.append((f"{house}_gdoor_{look['gdoor']}", T(x, y, lo + (hi - lo) / 6 * i, A_ if house != 'glass' else -90), None)) for i in range(6)]
        if k in (2, 3): [show.append(('ElevatorDoor', T(x, y, lo + 1.75 * i), None)) for i in (0, 1)]
    if house == 'tower': show.append(('Elevator', T(11.5, 11.3, z), None))
    keep = {o for g, *_ in show for o in GROUPS.get(g, {}).get('objs', ())}; bpy.context.view_layer.update(); warmth = {}
    for g in GROUPS.values():
        for o in g['objs']: o.hide_render = True
    swap = {'@' + q: chosen(q, look[q]) for q in SLOTTED}; near = Vector(VIEWS[house][view][0])
    seen = [(q, X) for g, X, _ in show if g in GROUPS for q in GROUPS[g]['objs']]
    for o, X in seen:
        c = o.copy(); c.hide_render = False; bpy.context.scene.collection.objects.link(c); c.matrix_world = X @ o.matrix_world
        if any(s.material and s.material.name in swap for s in c.material_slots): c.data = c.data.copy(); [c.data.materials.__setitem__(i, swap[m.name]) for i, m in enumerate(c.data.materials) if m and m.name in swap]
    n = 0
    for g, X, _ in show:
        if g not in GROUPS: print('no', g); continue
        for q in GROUPS[g]['props']:
            for o, w in piece(q['name'], q['part']): c = bpy.data.objects.new('p', o.data); bpy.context.scene.collection.objects.link(c); c.matrix_world = X @ q['M'] @ w; [c.modifiers.new('b', 'BEVEL') for m in ()]; n += 1
        for q in GROUPS[g]['lamps']:
            at = X @ q['at']; way = X.to_3x3() @ q['way']
            if (at - near).length > 60: continue
            if q['kind'] == 'area': real['lamp'](*at, q['sx'], q['sy'], q['power'], q['color'], way, spread=q['angle']); L_ = bpy.context.scene.collection.objects[-1]; L_.rotation_euler = Matrix((X.to_3x3() @ q['up'], way.cross(X.to_3x3() @ q['up']) * -1, -way)).transposed().to_euler()
            else: real['spot'](*at, q['power'], way, q['angle'], q['color'], q['sx'])
    print(n, 'scanned things', len(seen), 'pieces'); at, to, lens, ex = VIEWS[house][view]; indoors = view not in ('outside', 'street', 'garden', 'pool', 'drive')
    if house == 'tower': kit.lamp, kit.spot = real['lamp'], real['spot']; city(low=0., near=60) if view != 'x' else None
    else: box(-600, 600, -600, 600, -.35, -.3, S.UNDER(), 0) if house in ('estate', 'shop') else [box(*q, -40, -.12, mat('Rock', (.36, .27, .19), .95, scan='rock_face_03', size=7, dull=.42, tint=(.6, .59, .53)), 0) for q in ((-140, -57, -14, 200), (-57, 100, 7.4, 200), (27.3, 100, -14, 7.4), (-57, -20.4, -14, -6))]
    if house == 'glass': box(-900, 900, -1500, -14, -40.2, -40, water('Sea', (.01, .04, .055), .3, 3.), 0)
    sky(*dict(glass=('belfast_sunset_puresky.hdr',), tower=('qwantani_dusk_1_puresky.hdr',), estate=('belfast_sunset_puresky.hdr',), shop=('qwantani_dusk_1_puresky.hdr',))[house], strength=float(OPT.get('sky', .14 if house in ('tower', 'shop') else .3)), turn=float(OPT.get('turn', dict(glass=114, tower=60, estate=-62, shop=60)[house])))
    w = int(OPT.get('width', 1280))
    for view in views: at, to, lens, ex = VIEWS[house][view]; picture(out if len(views) == 1 else out.replace('.jpg', f'_{view}.jpg'), at, to, lens, (w, w * 9 // 16), int(OPT.get('rays', 48)), float(OPT.get('expo', ex)), texture=1024)
F_, G5 = .07, -5.4
VIEWS = dict(glass=dict(living=((3.2, -6.3, 1.65), (-10.5, 3.4, 1.35), 21, .75), wall=((-15.2, -6.2, 1.7), (3.2, 0., 1.4), 21, .75), hall=((9.6, -4.6, 1.75), (5.8, 5.5, 2.2), 19, .8), garage=((9.0, 5.6, -3.9), (-10, -4, -4.4), 19, .4), corner=((-6, 5.4, -3.8), (8.6, -8, -4.5), 21, .4), bedroom=((6.9, -4.1, 6.3), (14, 3.6, 5.3), 19, .8), pool=((15.5, -12.6, 1.75), (23.5, -8.6, -.5), 24, .9), bed=((9.2, .6, 6.2), (12.9, 4.9, 5.35), 24, .8), stairs=((7.4, -5.0, -3.9), (9.3, 2.5, -3.0), 20, .4), terrace=((26, -13, 2.3), (0, -3, 2.2), 20, .9), garden=((18.6, -8, 1.8), (18.6, 3, 1.), 22, .9), outside=((-46, -10, 9), (0, 0, 1), 26, .9), drive=((-55.5, -2, .8), (-20, -2, -4.2), 24, .9)),
    tower=dict(living=((-.6, -8.2, 101.65), (-12.5, 4.5, 101.4), 20, .8), garage=((21.4, 4.8, 101.6), (3, -4, 100.9), 19, .4), corner=((1, 3, 101.7), (19, 7.6, 101), 20, .4), street=((-14, 48, 3), (8, 10, 34), 22, 1.)),
    estate=dict(living=((37.2, -8.9, 1.65), (24, 1, 1.4), 20, .75), garage=((-25.4, -8.2, 1.7), (12, 6, 1.3), 19, .4), corner=((-3, 0, 1.6), (12, 9, 1.4), 21, .4), bedroom=((24.6, 3.2, 5.6), (32.5, -7, 4.7), 20, .8), garden=((30.6, 5.6 + 1.0, 1.75), (30.8, 17, 1.), 22, .9), outside=((-30, -40, 9), (10, -4, 2.4), 24, .9)),
    shop=dict(outside=((-19, -26.5, 1.75), (1, -9, 2.5), 22, .6), showroom=((-18.6, -12.2, 1.7), (4, -4, 1.5), 19, .5), workshop=((-7.6, -.6, 1.7), (9, 12, 1.7), 19, .3), booth=((17, 1.2, 1.7), (-2, 13, 1.7), 19, .3), office=((-19, 7.4, 4.9), (2, 11, 2.0), 20, .4), desk=((-7.5, -12.4, 1.65), (-17, -3, 1.6), 22, .5)))
MADE = {}
def piece(name, part):
    """The meshes of a scanned thing, or of a small piece of ground, as they stand on their foot."""
    if (name, part) in MADE: return MADE[name, part]
    if name in OWN_PROPS:
        with moved() as g: OWN_PROPS[name]()
        out = [(o, o.matrix_world.copy()) for o in g['objs']]
        for o, _ in out: o.hide_render = True
    else:
        L_ = scanned(name); L_ = [L_[part % len(L_)]] if part is not None else L_; B = [q for _, _, b in L_ for q in b]; a = [min(q[i] for q in B) for i in range(3)]; b = [max(q[i] for q in B) for i in range(3)]; X = Matrix.Translation((-(a[0] + b[0]) / 2, -(a[1] + b[1]) / 2, -a[2])); out = [(o, X @ w) for o, w, _ in L_]
    MADE[name, part] = out; return out

# ================ for the game
OWN_UV = lambda m: m.name in IMAGES or any(n.type == 'UVMAP' for n in m.node_tree.nodes) or m.get('scan')
def arrays(objs, props_too=()):
    """All triangles of these, by material: place, normal and picture coordinates. Metres of the thing itself, seen from the side it faces, unless the picture has its own."""
    D = bpy.context.evaluated_depsgraph_get(); parts = {}
    for o, X in objs:
        own_ = o.type != 'MESH' or len(o.modifiers) > 0; me = bpy.data.meshes.new_from_object(o.evaluated_get(D), depsgraph=D, preserve_all_data_layers=True) if own_ else o.data; me.calc_loop_triangles(); n = len(me.loops); nt = len(me.loop_triangles)
        if not nt: continue
        X = np.array(X); V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', V); V = V.reshape(-1, 3) @ X[:3, :3].T + X[:3, 3]; N = np.empty(n * 3); me.corner_normals.foreach_get('vector', N); N = N.reshape(-1, 3) @ np.linalg.inv(X[:3, :3]); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
        L_ = np.empty(n, 'i4'); me.loops.foreach_get('vertex_index', L_); T_ = np.empty(nt * 3, 'i4'); me.loop_triangles.foreach_get('loops', T_); mi = np.empty(nt, 'i4'); me.loop_triangles.foreach_get('material_index', mi); P = V[L_][T_].reshape(-1, 3, 3); Q = N[T_].reshape(-1, 3, 3); f = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); size = np.linalg.norm(f, axis=1); ok = size > 1e-11; f = f / np.maximum(size, 1e-12)[:, None]; own = None
        if me.uv_layers: U = np.empty(n * 2); (me.uv_layers.get('Own') or me.uv_layers[0]).data.foreach_get('uv', U); own = U.reshape(-1, 2)[T_].reshape(-1, 3, 2)
        a = np.abs(f); side = np.where(a[:, 2] >= np.maximum(a[:, 0], a[:, 1]) * .999, 2, np.where(a[:, 1] >= a[:, 0], 1, 0)); flat_ = np.stack([np.where((side == 0)[:, None], P[:, :, 1], P[:, :, 0]), np.where((side == 2)[:, None], P[:, :, 1], P[:, :, 2])], -1); flat_ = np.where(((side == 1) & (f[:, 1] > 0) | (side == 0) & (f[:, 0] < 0) | (side == 2) & (f[:, 2] < 0))[:, None, None], flat_ * (-1, 1), flat_)
        for i, m in enumerate(me.materials):
            k = ok & (mi == i) if len(me.materials) > 1 else ok
            if not k.any() or m is None: continue
            u = own if own is not None and OWN_UV(m) else flat_ + (0, 1); # (0, 1): save turns it upside down, and a floor's tiles shall begin at 0
            parts.setdefault(m.name, []).append(np.concatenate([P[k], Q[k], u[k]], 2))
        if own_: bpy.data.meshes.remove(me)
    return parts
SLOTS_SEEN = set()
def through(slot): m = bpy.data.materials.get(slot); return slot in ('@curtains', 'HomeWater', 'HomeFire', 'SheerCloth') or (slot[0] != '@' and m is not None and 'Principled BSDF' not in m.node_tree.nodes)
def save(out, name, objs):
    """What one sees through goes into a mesh of its own, so that Unreal can take the rest as fine as it is (Nanite)."""
    parts = arrays(objs); see = {k: v for k, v in parts.items() if through(k)}; rest = {k: v for k, v in parts.items() if k not in see}; return [m for n, q in ((name, rest), (name + '_see', see)) if q for m in [store(out, n, q)]]
def store(out, name, parts):
    S_, Vs, Is, base = [], [], [], 0
    for slot, q in sorted(parts.items()):
        q = np.concatenate(q); q = np.stack([q[..., 1], q[..., 0], q[..., 2], q[..., 4], q[..., 3], q[..., 5], q[..., 6], 1 - q[..., 7]], -1); f = np.cross(q[:, 1, :3] - q[:, 0, :3], q[:, 2, :3] - q[:, 0, :3]); w = (f * q[:, :, 3:6].sum(1)).sum(1) > 0; q[w] = q[w][:, ::-1]; v, i = np.unique(np.round(q.reshape(-1, 8), 5).astype('<f4'), axis=0, return_inverse=True); Vs.append(v); Is.append(i.reshape(-1) + base); base += len(v); S_.append((nice(slot) if slot[0] != '@' else slot, i.size)); SLOTS_SEEN.add(slot)
    V, I = np.concatenate(Vs).astype('<f4'), np.concatenate(Is).astype('<i4'); assert np.isfinite(V).all(), name
    with open(f'{out}/SM_Ho{name}.rmesh', 'wb') as f: f.write(b'RMSH' + struct.pack('<2i', len(V), len(S_))); [f.write(s.encode().ljust(64, b'\0') + struct.pack('<i', c)) for s, c in S_]; f.write(V.tobytes() + I.tobytes())
    return dict(file='SM_Ho' + name, slots=[s for s, _ in S_], triangles=I.size // 3, low=V[:, :3].min(0).round(3).tolist(), high=V[:, :3].max(0).round(3).tolist(), see=name.endswith('_see'))
def where(X): # as Unreal has it, in metres: place, turn, scale
    Y = C_ @ X @ C_; p, q, s = Y.decompose(); return [round(v, 4) for v in (*p, q.x, q.y, q.z, q.w, *s)]
def key(q): return nice(q['name']) + (f"_{q['part']}" if q['part'] is not None else '')
def write(out, what):
    os.makedirs(out, exist_ok=True); t = time.time(); models, groups = [], {}
    if what in HOUSES: p = HOUSES[what](); names = [n for n in GROUPS]
    elif what == 'movers': movers(); names = list(GROUPS)
    elif what == 'choices': choices(); movers(); names = list(GROUPS)
    else: choices([what]); names = list(GROUPS)
    a, b = map(int, OPT.get('part', '1/1').split('/')); names = names[a - 1::b]; bpy.context.view_layer.update(); used = {}
    for n in names:
        g = GROUPS[n]; m = save(out, n, [(o, o.matrix_world) for o in g['objs']]) if g['objs'] else []; models += m
        for q in g['props']: used[key(q)] = (q['name'], q['part'])
        groups[n] = dict(mesh=[q['file'][5:] for q in m], props=[[key(q), *where(q['M'])] for q in g['props']], lamps=[dict(kind=q['kind'], at=[round(v, 3) for v in (q['at'].y, q['at'].x, q['at'].z)], way=[round(v, 4) for v in (q['way'].y, q['way'].x, q['way'].z)], up=[round(v, 4) for v in (q['up'].y, q['up'].x, q['up'].z)], sx=q['sx'], sy=q['sy'], power=round(q['power'], 1), color=[round(v, 3) for v in q['color']], angle=q['angle']) for q in g['lamps']])
    things = [[p_, c, m, *where(X)] for p_, c, m, X in THINGS.get(what, ())]
    json.dump(dict(models=models, groups=groups, things=things, props=used, slots=sorted(SLOTS_SEEN), widths=WIDTHS), open(f'{out}/home_{what}{a if b > 1 else ""}.json', 'w')); print(what, len(models), 'models,', sum(m['triangles'] for m in models), 'triangles, %d lamps, %d scanned things of %d kinds, %.0f s' % (sum(len(g['lamps']) for g in groups.values()), sum(len(g['props']) for g in groups.values()), len(used), time.time() - t)); [print('  %-26s %8d' % (m['file'][5:], m['triangles'])) for m in sorted(models, key=lambda m: -m['triangles'])[:7]]

if __name__ == '__main__':
    WORDS = [a for a in ARGS if '=' not in a]
    if PAINT: paint(*WORDS[1:4])
    else:
        import house_looks; [getattr(house_looks, w)(WORDS[1], sys.modules[__name__]) if w in ('looks', 'things', 'gather') else write(WORDS[1], w) for w in WORDS[2:] or ('glass', 'tower', 'estate', 'shop', 'choices', 'looks', 'things', 'gather')]
