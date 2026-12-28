"""Puts a car's doors into src/doors/<car>.bin: gzip of a length, a head in JSON and blobs of plain numbers, as with the other files. Called by build.py."""
import os, sys, json, gzip, struct, numpy as np
import build as B, shapes

class Blob:
    def __init__(self): self.b = bytearray()
    def put(self, a): self.b += b'\0' * (-len(self.b) % 4); at = len(self.b); self.b += np.ascontiguousarray(a).tobytes(); return at
bits = lambda t: np.packbits(t, bitorder='little')
def mesh(o, m):
    n = np.zeros((len(m['V']), 4), 'i1'); N = m['N'] / (np.linalg.norm(m['N'], axis=1, keepdims=True) + 1e-9); n[:, :3] = np.round(N * 127); n[:, 3] = np.round(np.clip(m['S'], 0, 1) * 127)
    r = dict(to=m['to'], mat=m['mat'], verts=len(m['V']), tris=len(m['F']), pos=o.put(m['V'].astype('<f4')), nor=o.put(n), idx=o.put(m['F'].astype('<u2')))
    if m.get('U') is not None: r['uv'] = o.put(m['U'].astype('<f4'))
    if 'part' in m: r['part'] = m['part']; r['src'] = o.put(m['src'].astype('<u4'))
    return r

def lists(o, sel): return [dict(part=i, tris=n, **{k: o.put(bits(v)) for k, v in s.items()}, **({'gone': o.put(bits(g))} if g.any() else {})) for i, n, s, g in sel]

def gather(car):
    d = json.load(open(f'{B.HERE}/{car}.json')); h, parts, raw = B.model(car); sel, cut = B.choose(d, parts); kits = {}; vote = B.like(d, parts, sel)
    for k in B.kits_of(car):
        _, kp, gone = B.kit(k); s, c = B.choose(d, kp, k, vote); kits[k] = (s, c, kp, gone, kits[k[:-4]][4] if k.endswith('-far') else back(d, parts, sel, kp, gone, s))
    return d, h, parts, raw, sel, cut, kits

# A body kit leaves out whatever nobody sees while the doors are shut: the insides of the frame, the door's own edges. Those of the car's own triangles are shown again while a door is open:
# they lie round a door, the kit has nothing in their place, and with the doors shut there is no line of sight to them from outside.
def back(d, parts, sel, kp, gone, ksel):
    from scipy.spatial import cKDTree
    import bpy; from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    by = {i: (s, g) for i, _, s, g in sel}; solid = lambda m: 'glass' not in m and m not in ('contact',); K = [p for p in kp if p['group'] in ('kit', 'wing') and solid(p['mat'])]
    def spots(V, F, n):  # points spread evenly over triangles
        a = V[F]; area = np.linalg.norm(np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]), axis=1) / 2; k = np.maximum(1, np.ceil(area * n)).astype(int); t = np.repeat(np.arange(len(F)), k); r = np.random.default_rng(1).random((len(t), 2)); f = r.sum(1) > 1; r[f] = 1 - r[f]; return t, a[t, 0] + (a[t, 1] - a[t, 0]) * r[:, :1] + (a[t, 2] - a[t, 0]) * r[:, 1:]
    tree = cKDTree(np.concatenate([spots(p['V'], p['F'][B.close(p['V'][p['F']], d)], 3e5)[1] for p in K if B.close(p['V'][p['F']], d).any()])); VV, FF, o = [], [], 0
    for p in parts + K:
        if p in parts and (p['group'] not in ('body', 'window') or p['i'] in gone and gone[p['i']].all()): continue
        F = p['F'][~gone[p['i']]] if p in parts and p['i'] in gone else p['F']; VV.append(p['V']); FF.append(F + o); o += len(p['V'])
    bvh = BVHTree.FromPolygons(np.concatenate(VV).tolist(), np.concatenate(FF).tolist()); g = np.arange(48) + .5; y = 1 - 2 * g / 48; r = np.sqrt(1 - y * y); a = g * np.pi * (3 - 5 ** .5); rays = [Vector(v) for v in np.stack([r * np.cos(a), np.abs(y), r * np.sin(a)], 1).tolist()]
    out = []
    for p in parts:
        if p['i'] not in gone or p['group'] != 'body': continue
        T = p['V'][p['F']]; near = np.zeros(len(T), bool)
        for side in d['sides']: lo, hi = B.box(d['frame'], side); near |= ((T.max(1) >= lo) & (T.min(1) <= hi)).all(1)
        near &= gone[p['i']]; ids = np.where(near)[0]
        if not len(ids): continue
        t, P = spots(p['V'], p['F'][ids], 2e5); bare = tree.query(P, distance_upper_bound=.0029)[0] > .0028; share = np.bincount(t, bare, len(ids)) / np.bincount(t, minlength=len(ids)); keep = np.zeros(len(T), bool)
        for k in np.where(share > .015)[0]:
            c = Vector(T[ids[k]].mean(0).tolist()); free = sum(bvh.ray_cast(c + v * .003, v, 6)[0] is None for v in rays)
            if free <= 3: keep[ids[k]] = True
        s, g_ = by.get(p['i'], ({}, np.zeros(len(T), bool))); q = {k: keep & s[k] for k in B.SIDES if k in s}; q['body'] = keep & ~g_ & ~sum(s.values(), np.zeros(len(T), int)).astype(bool)
        if keep.any(): out.append((p['i'], len(T), {k: v for k, v in q.items() if v.any()}, np.zeros(1, bool)))
    return out

# The soft shadowing baked into the models knows the doors shut: frame and door edges are pitch dark in it. This works it out again with the doors wide open, in the same way as build_cars.py (how much of the half sphere is free
# within 70 cm), for everything on a door and in the frame around it. The game goes from the one to the other as a door opens. Panels that see about as much as before keep what they had.
def turned(q, side):
    a = np.array(q['axis'], float); a /= np.linalg.norm(a); t = np.radians(q['open']); K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]]); return np.eye(3) + np.sin(t) * K + (1 - np.cos(t)) * K @ K, np.array(q['hinge'], float), np.array(q.get('slide', [0, 0, 0]), float)
def light(d, sides, layers):
    """layers: [(key, part, {'L': bits, 'R': bits}, shown)], everything there is to be seen with the doors open; key None: only stands in the way. Gives back for each key the corners whose shade changes, and their new shade."""
    import bpy
    solid = lambda p: not any(k in p['mat'].lower() for k in ('glass', 'lens', 'contact')) and p['group'] != 'window'; pose = {s: turned(sides[s], s) for s in sides}; goal, rest = [], []
    for key, p, w, shown in layers:
        if not solid(p): continue
        T = p['V'][p['F']]; left = shown.copy()
        for s in (*pose, 'body'):
            m = left if s == 'body' else w.get(s, np.zeros(len(T), bool)) & shown; left = left & ~m; dark = (p['S'][p['F']] < .8).any(1) & (key is not None)
            if s == 'body': near = np.zeros(len(T), bool); [near.__ior__(((T >= lo) & (T <= hi)).all(2).all(1)) for lo, hi in (B.box(d['frame'], k) for k in pose)]; dark &= near
            for on, m_ in ((True, m & dark), (False, m & ~dark)):
                if not m_.any(): continue
                X, N = T[m_], p['N'][p['F'][m_]]
                if s != 'body': R, H, sl = pose[s]; X = (X - H) @ R.T + H + sl; N = N @ R.T
                (goal if on else rest).append((key, p, p['F'][m_], X, N))
    if not goal: return {}
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
    def solid_(list_, name):
        X = np.concatenate([g[3] for g in list_]).reshape(-1, 3); N = np.concatenate([g[4] for g in list_]).reshape(-1, 3); N = N / (np.linalg.norm(N, axis=1, keepdims=True) + 1e-9); n = len(X); me = bpy.data.meshes.new(name); me.vertices.add(n); me.vertices.foreach_set('co', X.ravel()); me.loops.add(n); me.loops.foreach_set('vertex_index', np.arange(n)); me.polygons.add(n // 3); me.polygons.foreach_set('loop_start', np.arange(n // 3) * 3); me.update(calc_edges=True); me.normals_split_custom_set(N.tolist()); ob = bpy.data.objects.new(name, me); sc.collection.objects.link(ob); return ob
    if rest: solid_(rest, 'rest')
    ob = solid_(goal, 'goal'); me = ob.data; me.color_attributes.new('ao', 'FLOAT_COLOR', 'CORNER'); me.color_attributes.active_color_index = 0; me.materials.append(bpy.data.materials.new('m')); bpy.context.view_layer.objects.active = ob; ob.select_set(True); sc.render.engine = 'CYCLES'; sc.cycles.samples = 48; sc.world = bpy.data.worlds.new('w'); sc.world.light_settings.distance = .7
    bpy.ops.object.bake(type='AO', target='VERTEX_COLORS'); a = np.empty(len(me.loops) * 4, np.float32); me.color_attributes['ao'].data.foreach_get('color', a); a = a.reshape(-1, 4)[:, 0]; P = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get('co', P); N = np.concatenate([g[4] for g in goal]).reshape(-1, 3)
    _, inv = np.unique(np.concatenate([np.round(P.reshape(-1, 3) * 1000), np.round(N * 4)], 1), axis=0, return_inverse=True); inv = inv.ravel(); a = (np.bincount(inv, a) / np.bincount(inv))[inv]; out, at, sums = {}, 0, {}
    for key, p, F, X, _ in goal:
        n = F.size; q = sums.setdefault(key, (p, np.zeros(len(p['V'])), np.zeros(len(p['V'])))); np.add.at(q[1], F.ravel(), a[at:at + n]); np.add.at(q[2], F.ravel(), 1); at += n
    for key, (p, s, c) in sums.items():
        v = np.where(c > 0)[0]; new, was = s[v] / c[v], p['S'][v]; t = np.clip((new - was - .04) / .16, 0, 1); t = t * t * (3 - 2 * t); k = t > 0
        if k.any(): out[key] = (v[k].astype('<u4'), np.round((was + (new - was) * t)[k] * 255).astype('u1'))
    return out
# The same for what is new, which has no shade of its own yet.
as_part = lambda m: dict(i=-1, group='body', mat=m['mat'], V=m['V'], F=m['F'], N=m['N'] / (np.linalg.norm(m['N'], axis=1, keepdims=True) + 1e-9), S=np.zeros(len(m['V'])), U=None)

# Which buttons of the cabin sit on a door: those whose nearest spot of the car goes with it.
def buttons(car, parts, sel):
    from scipy.spatial import cKDTree
    keys = json.load(open(f'{B.SRC}/cabinButtons.json')).get(car, []); C, own = [], []
    by = {i: s for i, _, s, _ in sel}
    for p in parts:
        if p['group'] != 'body': continue
        c = p['V'][p['F']].mean(1); w = np.zeros(len(c), int)
        for k, s in enumerate(B.SIDES): w[by.get(p['i'], {}).get(s, np.zeros(len(c), bool))] = k + 1
        C.append(c); own.append(w)
    C = np.concatenate(C); own = np.concatenate(own); tree = cKDTree(C); out = {}
    for b in keys:
        k = own[tree.query(b['at'])[1]]
        if k: out.setdefault(B.SIDES[k - 1], []).append(b['do'])
    return out

def car(name):
    d, h, parts, raw, sel, cut, kits = gather(name); o = Blob(); made = shapes.make(d, parts, sel, cut)
    sides = {}
    for s in d['sides']: m = d['move']; sides[s] = m if s == 'L' else {**m, **mirror(m), **d.get('moveR', {})}
    fresh = made + cut; whole = lambda F: np.ones(len(F), bool); of = lambda t: {i: s for i, _, s, _ in t}; dead = lambda t: {i: g for i, _, _, g in t}; lit, klit = {}, {}
    if 'quick' not in sys.argv and 'frame' in d:
        bits_ = of(sel); gone_ = dead(sel); own = [(p['i'], p, bits_.get(p['i'], {}), ~gone_.get(p['i'], np.zeros(len(p['F']), bool))) for p in parts if p['group'] in ('body', 'window', 'mirror0', 'mirror2')]; new = [(('new', k), as_part(m), {m['to']: whole(m['F'])} if m['to'] in B.SIDES else {}, whole(m['F'])) for k, m in enumerate(fresh)]
        lit = light({**d, 'frame': d['frame']}, sides, own + new)
        for k, m in enumerate(made):
            S = np.zeros(len(m['V'])); q = lit.get(('new', k)); S[q[0]] = q[1] / 255 if q else 0; m['S'] = np.maximum(S, .02)
        for k, (s, c, kp, gone, bk) in kits.items():
            if k.endswith('-far'): continue
            again = {i: np.any([v for v in q.values()], 0) for i, _, q, _ in bk}; kb, kg = of(s), dead(s); layers = []
            for key, p, w, shown in own:
                if p['i'] in gone: shown = shown & (~gone[p['i']] | again.get(p['i'], np.zeros(len(p['F']), bool)))
                layers.append((None, p, w, shown))
            klit[k] = light(d, sides, layers + [(None, *n[1:]) for n in new] + [(p['i'], p, kb.get(p['i'], {}), ~kg.get(p['i'], np.zeros(len(p['F']), bool))) for p in kp if p['group'] in ('kit', 'wing')])
    lights = lambda t: [dict(part=int(i), n=len(ix), ix=o.put(ix), val=o.put(v)) for i, (ix, v) in t.items() if not isinstance(i, tuple)]
    head = dict(car=name, light=lights(lit), parts=lists(o, sel), cut=[mesh(o, m) for m in cut], made=[mesh(o, m) for m in made], kits={k: dict(parts=lists(o, s), cut=[mesh(o, m) for m in c], back=lists(o, a), light=lights(klit.get(k, {}))) for k, (s, c, _, _, a) in kits.items()})
    j = json.dumps(head, separators=(',', ':')).encode(); j += b' ' * (-len(j) % 4); b = gzip.compress(struct.pack('<I', len(j)) + j + bytes(o.b), 9, mtime=0); open(f'{B.SRC}/doors/{name}.bin', 'wb').write(b)
    # What the game has to know before anyone opens a door: how it moves, and where its handle and its buttons are.
    path = f'{B.SRC}/doors/list.json'; all_ = json.load(open(path)) if os.path.exists(path) else {}; on = buttons(name, parts, sel); line = {}
    for s in d['sides']:
        m = d['move']; q = m if s == 'L' else {**m, **mirror(m), **d.get('moveR', {})}; H = d['handle'] if s == 'L' else {**flip(d['handle'], ('at', 'n')), **d.get('handleR', {})}
        line[s] = dict(hinge=q['hinge'], axis=q['axis'], open=q['open'], **{k: q[k] for k in ('slide', 'soft', 'steps') if k in q}, handle=H, keys=on.get(s, []), **({'strap': (d['strap'] if s == 'L' else {**flip(d['strap'], ('pin', 'hole')), 'axis': pseudo(d['strap']['axis'])})} if 'strap' in d else {}))
    all_[name] = line; open(path, 'w').write('{\n' + ',\n'.join(f'  {json.dumps(k)}: {json.dumps(all_[k])}' for k in sorted(all_)) + '\n}\n')
    for i, n, s, g in sel: print(i, parts[i]['mat'], {k: int(v.sum()) for k, v in s.items()}, 'cut', int(g.sum()))
    print('kits', {k: [(i, {a: int(v.sum()) for a, v in s.items()}, int(g.sum())) for i, n, s, g in v[0]] + ['back'] + [(i, {a: int(v.sum()) for a, v in s.items()}) for i, n, s, _ in v[4]] for k, v in kits.items()}); print('new', [(m['mat'], m['to'], len(m['F'])) for m in made], len(b), 'bytes', on)
flip = lambda d, keys: {k: ([-v[0], *v[1:]] if k in keys else v) for k, v in d.items()}
pseudo = lambda a: [a[0], -a[1], -a[2]]  # an axis one turns about, seen in the mirror
def mirror(m): return dict(hinge=[-m['hinge'][0], *m['hinge'][1:]], axis=pseudo(m['axis']), **({'slide': [-m['slide'][0], *m['slide'][1:]]} if 'slide' in m else {}))
