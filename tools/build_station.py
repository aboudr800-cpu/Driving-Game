"""The petrol stations of the canyon map: canopy, pumps, a food mart with its inside, and the price sign's stand, into src/scenery/canyon/station.bin.
Free scans from Poly Haven (see CREDITS.md) for stone, plaster, tiles, sheet metal and the loose things; the rest is modelled and drawn here. Every brand is made up.
    python -I tools/build_station.py polyhaven_dir out_dir
Borrows its helpers from build_canyon_kit.py. The road is on the -X side, Y runs along it, Z is up; metres."""
import os, sys
here = os.path.dirname(os.path.abspath(__file__)); src = open(f'{here}/build_canyon_kit.py').read(); a, b = src.index('images, names, parts'), src.index('# Plants:'); c, d = src.index('# Things modelled here'), src.index('for n, k in dict(steel=')
import bpy, bmesh, gzip, io, json, math, mathutils
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
ph, out = sys.argv[-2:]; exec(src[a:b]); exec(src[c:d]); rnd = np.random.default_rng(11); clear()

# --- Pictures ---
def photo(name, folder, size, tint=(1, 1, 1), grey=0, bump=True, **k):
    x = np.asarray(Image.open(f'{ph}/tex/{folder}_Diffuse.jpg').convert('RGB').resize((size, size), Image.LANCZOS), np.float32); x = x * (1 - grey) + x.mean(2, keepdims=True) * grey; x = np.clip(x * np.array(tint), 0, 255).astype(np.uint8)
    m = dict(map=picture(name, Image.fromarray(x), size, 82)); m |= dict(bump=picture(name + '_n', Image.open(f'{ph}/tex/{folder}_nor_gl.jpg').convert('RGB'), size, 82)) if bump else {}; material(name, **(m | k))
photo('stone', 'stacked_stone_wall', 1024, (2.0, 2.05, 2.1), .5, rough=.95); photo('plaster', 'white_stucco_02', 1024, (.62, .63, .72), rough=.95); photo('tiles', 'floor_tiles_06', 1024, (1.15, 1.13, 1.08), .7, bump=False, rough=.28, glow=[.62, .6, .56]); photo('sheet', 'box_profile_metal_sheet', 512, (3.6, 3.6, 3.6), 1, rough=.5, metal=.1); photo('slab', 'concrete_floor_worn_001', 1024, (1.55, 1.5, 1.42), rough=.95)
F = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
def font(s, f=F):
    try: return ImageFont.truetype(f, int(s))
    except OSError: return ImageFont.load_default(int(s))
def text(d, at, s, size, fill, wide=None, anchor='mm'):
    f = font(size)
    while wide and d.textlength(s, f) > wide and size > 6: size *= .94; f = font(size)
    d.text(at, s, fill, f, anchor)
# 64 packets, boxes, cans and bottles' labels.
P = 1024; C = P // 8; I = Image.new('RGB', (P, P)); BRAND = 'CRISPO,Mesa,ZING!,Peak,Dusty\'s,Oakley Farm,NUTTA,Bolt,Sierra,Coyote,Sunny,Chomp,Rio,Frostee,Granny\'s,Trek,Salsa,Puffz,Maple,Kettle,Volt,Aloe,Citro,Berry,Cocoa,Honey,Ranch,Canyon,Lucky,Tango,Mint,Oat'.split(','); HUE = [(196, 24, 28), (232, 176, 22), (24, 92, 168), (34, 128, 62), (238, 110, 20), (96, 40, 130), (240, 236, 226), (20, 24, 30), (0, 140, 150), (214, 62, 118), (120, 76, 40), (150, 190, 40)]
for k in range(64):
    x, y = k % 8 * C, k // 8 * C; a, b = rnd.choice(len(HUE), 2, False); L = Image.new('RGB', (C * 2, C * 2), HUE[a]); d = ImageDraw.Draw(L); w = C * 2
    for j in range(w): t = .75 + .4 * math.sin(j / w * math.pi); d.line((0, j, w, j), tuple(min(255, int(v * t)) for v in HUE[a]))
    s = k % 4
    if s == 0: d.ellipse((-w * .1, w * .24, w * 1.1, w * .66), HUE[b])
    elif s == 1: d.polygon([(0, w * .2), (w, w * .34), (w, w * .7), (0, w * .56)], HUE[b])
    elif s == 2: d.rectangle((0, w * .27, w, w * .6), HUE[b])
    else: d.ellipse((w * .16, w * .1, w * .84, w * .78), HUE[b])
    for _ in range(14): cx, cy, r = rnd.uniform(.1, .9) * w, rnd.uniform(.7, .95) * w, rnd.uniform(.03, .08) * w; q = HUE[rnd.choice(len(HUE))]; d.ellipse((cx - r, cy - r, cx + r, cy + r), tuple(int(v * .8 + 30) for v in q))
    pale = sum(HUE[b]) > 480; text(d, (w / 2, w * .43), BRAND[k % 32], w * .26, (30, 26, 24) if pale else (255, 252, 244), w * .84); text(d, (w / 2, w * .64), ['ORIGINAL', 'NEW', 'CRUNCHY', 'ZERO SUGAR', 'FAMILY SIZE'][k % 5], w * .075, (255, 255, 255)); d.rectangle((0, 0, w, w * .035), (225, 225, 225)); I.paste(L.resize((C, C), Image.LANCZOS), (x, y))
material('goods', map=picture('goods', I, P, 88), rough=.45, glow=[.62, .6, .56])
# Everything printed: pump faces, posters, ice, propane, the open sign.
Q = 2048; I = Image.new('RGB', (Q, Q), (236, 235, 230)); d = ImageDraw.Draw(I); RED, INK, PAPER = (166, 18, 14), (24, 24, 26), (240, 238, 232); AT = {}
def region(name, x, y, w, h): AT[name] = (x / Q, y / Q, (x + w) / Q, (y + h) / Q); return x, y, w, h
x, y, w, h = region('pump', 0, 0, 768, 1536); d.rectangle((x, y, x + w, y + h), (214, 214, 210)); d.rectangle((x, y, x + w, y + 170), RED); text(d, (x + w / 2, y + 88), 'PAY HERE', 84, (255, 255, 255)); d.rectangle((x + 60, y + 210, x + w - 60, y + 520), (22, 23, 25)); d.rectangle((x + 84, y + 232, x + w - 84, y + 498), (150, 170, 138))
for k, (t, v) in enumerate((('THIS SALE  $', '00.00'), ('GALLONS', '0.000'))): text(d, (x + 110, y + 296 + k * 130), t, 34, (30, 36, 28), None, 'lm'); text(d, (x + w - 110, y + 296 + k * 130), v, 96, (22, 28, 20), None, 'rm')
for k, (n, o, v) in enumerate((('Regular', '87', '4.59'), ('Plus', '89', '4.79'), ('Premium', '91', '4.99'))):
    X = x + 62 + k * 218; q = [(250, 250, 246), (32, 74, 150), (190, 150, 40)][k]; d.rounded_rectangle((X, y + 560, X + 206, y + 860), 14, q, (90, 90, 90), 4); g = (24, 24, 24) if k == 0 else (255, 255, 255); text(d, (X + 103, y + 608), n, 40, g, 180); d.rectangle((X + 53, y + 648, X + 153, y + 742), (250, 214, 30), (20, 20, 20), 5); text(d, (X + 103, y + 697), o, 66, (20, 20, 20)); d.rectangle((X + 22, y + 768, X + 184, y + 838), (16, 17, 18)); text(d, (X + 103, y + 803), v, 56, (255, 170, 40))
d.rounded_rectangle((x + 62, y + 900, x + 360, y + 1220), 16, (40, 42, 46)); d.rectangle((x + 86, y + 922, x + 336, y + 1010), (90, 130, 150)); text(d, (x + 211, y + 966), 'INSERT CARD', 30, (240, 250, 255))
for k in range(12): X, Y = x + 98 + k % 3 * 82, y + 1032 + k // 3 * 44; d.rounded_rectangle((X, Y, X + 66, Y + 34), 6, (196, 198, 200)); text(d, (X + 33, Y + 17), '123456789*0#'[k], 24, (20, 20, 20))
d.rounded_rectangle((x + 400, y + 900, x + 706, y + 990), 8, (18, 18, 20)); d.rectangle((x + 424, y + 936, x + 682, y + 948), (70, 72, 76)); text(d, (x + 553, y + 916), 'RECEIPT', 20, (220, 220, 220)); d.rectangle((x + 400, y + 1014, x + 706, y + 1220), (246, 196, 24)); text(d, (x + 553, y + 1050), 'WARNING', 44, INK)
for k, t in enumerate(('NO SMOKING', 'STOP ENGINE', 'DO NOT LEAVE', 'PUMP UNATTENDED')): text(d, (x + 553, y + 1090 + k * 34), t, 26, INK, 280)
d.rectangle((x + 20, y + 1262, x + w - 20, y + 1520), (188, 188, 184), (120, 120, 118), 5); [d.line((x + 60, y + 1420 + k * 18, x + w - 60, y + 1420 + k * 18), (110, 110, 108), 7) for k in range(5)]; d.ellipse((x + 640, y + 1300, x + 680, y + 1340), (80, 80, 80)); text(d, (x + 300, y + 1330), 'UNLEADED FUEL ONLY', 40, (70, 70, 70))
x, y, w, h = region('ice', 800, 0, 600, 760); d.rectangle((x, y, x + w, y + h), (226, 238, 244)); d.rectangle((x, y, x + w, y + 260), (16, 78, 160)); text(d, (x + w / 2, y + 138), 'ICE', 250, (255, 255, 255)); [d.polygon([(X, Y - r), (X + r, Y - r * .4), (X + r, Y + r * .5), (X, Y + r), (X - r, Y + r * .5), (X - r, Y - r * .4)], tuple(int(v) for v in np.array([170, 210, 232]) * rnd.uniform(.85, 1.1)), (250, 254, 255)) for X, Y, r in [(x + 60 + rnd.random() * 480, y + 320 + rnd.random() * 330, 34 + rnd.random() * 30) for _ in range(46)]]; d.rectangle((x, y + 680, x + w, y + h), (16, 78, 160)); text(d, (x + w / 2, y + 720), '10 LB BAG  $3.99', 48, (255, 255, 255))
x, y, w, h = region('open', 1430, 0, 600, 300); d.rectangle((x, y, x + w, y + h), (10, 10, 14)); O = Image.new('RGB', (w, h)); e = ImageDraw.Draw(O); e.rounded_rectangle((18, 18, w - 18, h - 18), 60, None, (40, 90, 255), 12); text(e, (w / 2, h / 2 + 4), 'OPEN', 170, (255, 40, 30)); g = O.filter(ImageFilter.GaussianBlur(16)); I.paste(Image.fromarray(np.clip(np.asarray(O, int) + np.asarray(g, int) + 8, 0, 255).astype(np.uint8)), (x, y))
def poster(name, x, y, w, h, bg, big, small, price):
    region(name, x, y, w, h); d.rectangle((x, y, x + w, y + h), bg); fg = INK if sum(bg) > 460 else (255, 255, 255); d.rectangle((x + 10, y + 10, x + w - 10, y + h - 10), None, fg, 5); text(d, (x + w / 2, y + h * .16), big, h * .17, fg, w * .86); d.ellipse((x + w * .16, y + h * .3, x + w * .84, y + h * .3 + w * .68), (250, 206, 40)); text(d, (x + w / 2, y + h * .3 + w * .34), price, w * .27, RED, w * .6); text(d, (x + w / 2, y + h * .9), small, h * .075, fg, w * .86)
poster('p0', 1430, 330, 290, 430, RED, 'HOT COFFEE', 'any size, all day', '99¢'); poster('p1', 1740, 330, 290, 430, (22, 90, 60), '2 FOR', 'Coyote energy 16 oz', '$5'); poster('p2', 800, 790, 290, 430, (24, 70, 140), 'COLD DRINKS', 'fountain 44 oz', '$1.49'); poster('p3', 1110, 790, 290, 430, (245, 242, 230), 'BEEF JERKY', 'Dusty\'s original', '$6'); poster('p4', 1430, 790, 290, 430, (236, 120, 20), 'HOT DOGS', 'every one fresh', '2/$3')
x, y, w, h = region('propane', 1740, 790, 290, 430); d.rectangle((x, y, x + w, y + h), (245, 245, 242)); d.rectangle((x, y, x + w, y + 110), RED); text(d, (x + w / 2, y + 56), 'PROPANE', 50, (255, 255, 255)); text(d, (x + w / 2, y + 180), 'TANK', 60, INK); text(d, (x + w / 2, y + 245), 'EXCHANGE', 46, INK); d.polygon([(x + w / 2, y + 285), (x + w / 2 + 62, y + 347), (x + w / 2, y + 409), (x + w / 2 - 62, y + 347)], RED); text(d, (x + w / 2, y + 347), 'FLAMMABLE', 17, (255, 255, 255))
x, y, w, h = region('door', 800, 1250, 300, 280); d.rectangle((x, y, x + w, y + h), PAPER); [text(d, (x + w / 2, y + 40 + k * 48), t, 34, INK, 270) for k, t in enumerate(('STORE HOURS', 'OPEN', '24 HOURS', '7 DAYS', 'A WEEK'))]
x, y, w, h = region('cool', 1130, 1250, 900, 130); d.rectangle((x, y, x + w, y + h), (20, 86, 150)); text(d, (x + w / 2, y + 66), 'ICE COLD  ·  BEVERAGES  ·  ICE COLD', 66, (255, 255, 255), w * .96)
x, y, w, h = region('atm', 1130, 1400, 300, 130); d.rectangle((x, y, x + w, y + h), (18, 60, 140)); text(d, (x + w / 2, y + 66), 'ATM', 100, (255, 255, 255))
material('print', map=picture('print', I, Q, 88), rough=.4); material('lit', map=names['print'], rough=.4, glow=[.9, .88, .84])

for n, k in dict(alu=dict(color=[.46, .47, .48], metal=.85, rough=.32), white=dict(color=[.72, .72, .70], rough=.32), red=dict(color=[.42, .02, .016], rough=.28), black=dict(color=[.018, .018, .02], rough=.5), rubber=dict(color=[.012, .012, .012], rough=.75), glow=dict(color=[1, .98, .93], glow=[3, 2.9, 2.6], rough=1), pane=dict(color=[.05, .065, .06], rough=.03, clear=.16), inwall=dict(color=[.5, .48, .44], glow=[.24, .22, .19], rough=.9), inwhite=dict(color=[.6, .6, .58], glow=[.3, .29, .27], rough=.6), indark=dict(color=[.05, .05, .055], glow=[.02, .02, .022], rough=.5), yellow=dict(color=[.72, .43, .02], rough=.4), green=dict(color=[.02, .2, .07], rough=.4), blue=dict(color=[.02, .1, .36], rough=.4)).items(): material(n, **k)

# Dark panels and neon. Tubes are near white in the middle to the eye; the colour is what they give off.
for n, k in dict(dark=dict(color=[.035, .038, .05], metal=.35, rough=.3), ceil=dict(color=[.07, .1, .2], metal=.2, rough=.28), pink=dict(color=[.3, .02, .14], glow=[5, .3, 2.5], rough=.4), cyan=dict(color=[.01, .2, .3], glow=[.15, 2.9, 4.4], rough=.4), blue=dict(color=[.02, .05, .3], glow=[.3, .9, 5], rough=.4), cool=dict(color=[.7, .8, .9], glow=[3.2, 3.6, 4.6], rough=.6)).items(): material(n, **k)

# --- Building blocks with pictures of their own ---
own = []  # (material, positions, normals, uvs)
def quad(mat, a, b, c_, d_, r=(0, 0, 1, 1)):  # corners from the top left, clockwise as seen; r is a place in the picture
    a, b, c_, d_ = (np.array(v, float) for v in (a, b, c_, d_)); n = np.cross(d_ - a, b - a); n /= np.linalg.norm(n); u = [(r[0], r[1]), (r[2], r[1]), (r[2], r[3]), (r[0], r[3])]
    own.append((mat, np.array([[a, d_, c_], [a, c_, b]]), np.broadcast_to(n, (2, 3, 3)), np.array([[u[0], u[3], u[2]], [u[0], u[2], u[1]]])))
def card(mat, name, x, y, z, w, h, face=-1):  # a picture on a wall across the road's direction; face -1 looks at the road
    s = -face; quad(mat, (x, y + s * w / 2, z + h / 2), (x, y - s * w / 2, z + h / 2), (x, y - s * w / 2, z - h / 2), (x, y + s * w / 2, z - h / 2), AT[name])
def goods(x, y, z, w, dd, h, face=-1, k=None):
    k = rnd.integers(64) if k is None else k; e = .004; r = ((k % 8) / 8 + e, (k // 8) / 8 + e, (k % 8 + 1) / 8 - e, (k // 8 + 1) / 8 - e); s = -face; X = x + face * dd / 2; Y = x - face * dd / 2; side = (r[0], r[1] + .02, r[0] + .02, r[3] - .02)
    quad('goods', (X, y + s * w / 2, z + h), (X, y - s * w / 2, z + h), (X, y - s * w / 2, z), (X, y + s * w / 2, z), r); quad('goods', (Y, y + s * w / 2, z + h), (Y, y - s * w / 2, z + h), (X, y - s * w / 2, z + h), (X, y + s * w / 2, z + h), side)
    quad('goods', (Y, y + s * w / 2, z + h), (X, y + s * w / 2, z + h), (X, y + s * w / 2, z), (Y, y + s * w / 2, z), side); quad('goods', (X, y - s * w / 2, z + h), (Y, y - s * w / 2, z + h), (Y, y - s * w / 2, z), (X, y - s * w / 2, z), side)
def bottle(x, y, z, r, h, k, can=False):
    prof = [(r, 0), (r, h)] if can else [(r, 0), (r, h * .62), (r * .42, h * .86), (r * .42, h)]; n = 9; e = .004; q = ((k % 8) / 8 + e, (k // 8) / 8 + e, (k % 8 + 1) / 8 - e, (k // 8 + 1) / 8 - e); t = np.linspace(0, 2 * math.pi, n + 1)
    for (r0, z0), (r1, z1) in zip(prof, prof[1:]):
        for i in range(n):
            if math.cos((t[i] + t[i + 1]) / 2) > .35: continue  # the back is never seen
            p = lambda a, R, Z: np.array([x + math.cos(a) * R, y + math.sin(a) * R, z + Z]); A = [p(t[i], r0, z0), p(t[i + 1], r0, z0), p(t[i + 1], r1, z1), p(t[i], r1, z1)]; N = [np.array([math.cos(a), math.sin(a), .1]) for a in (t[i], t[i + 1], t[i + 1], t[i])]; f = lambda a: q[0] + (q[2] - q[0]) * (1 - ((a / math.pi) - .5)); v = (q[3], q[1] + .035) if z0 == 0 else (q[1] + .03, q[1] + .02); U = [(f(t[i]), v[0]), (f(t[i + 1]), v[0]), (f(t[i + 1]), v[1]), (f(t[i]), v[1])]; own.append(('goods', np.array([[A[0], A[1], A[2]], [A[0], A[2], A[3]]]), np.array([[N[0], N[1], N[2]], [N[0], N[2], N[3]]]), np.array([[U[0], U[1], U[2]], [U[0], U[2], U[3]]])))
def finish(group, tile, far):  # as in the kit, but all that shares a material is shaded at once, which takes seconds instead of minutes
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 32; sc.world = sc.world or bpy.data.worlds.new('w'); sc.world.light_settings.distance = far; dg = bpy.context.evaluated_depsgraph_get(); by, all_ = {}, []
    for mat, o in made: e = o.evaluated_get(dg); by.setdefault(mat, []).append(soup(e)[:2])
    clear(); stuff = bpy.data.materials.new('m')
    for mat, l in by.items():
        P_, N_ = (np.concatenate(v).astype(np.float32) for v in zip(*l)); n = len(P_); me = bpy.data.meshes.new(mat); me.vertices.add(n * 3); me.vertices.foreach_set('co', P_.ravel()); me.loops.add(n * 3); me.loops.foreach_set('vertex_index', np.arange(n * 3)); me.polygons.add(n); me.polygons.foreach_set('loop_start', np.arange(n) * 3); me.update(calc_edges=True); me.materials.append(stuff); me.color_attributes.new('ao', 'FLOAT_COLOR', 'CORNER'); me.color_attributes.active_color_index = 0; o = bpy.data.objects.new(mat, me); sc.collection.objects.link(o); o.select_set(True); bpy.context.view_layer.objects.active = o; all_.append((mat, o, P_, N_))
    bpy.ops.object.bake(type='AO', target='VERTEX_COLORS')
    for mat, o, P_, N_ in all_: a = np.empty(len(P_) * 12, np.float32); o.data.color_attributes['ao'].data.foreach_get('color', a); f = np.abs(np.cross(P_[:, 1] - P_[:, 0], P_[:, 2] - P_[:, 0])).argmax(1)[:, None, None]; add(group, mat, P_, N_, np.where(f == 0, P_[..., [1, 2]], np.where(f == 1, P_[..., [0, 2]], P_[..., [0, 1]])) / tile, a.reshape(-1, 3, 4)[..., 0])
    made.clear(); clear()
scans = {}
def scan(folder, faces, at, turn=0, scale=1, size=512):
    """A scanned thing from Poly Haven, stood on the floor at this place."""
    if folder not in scans:
        keep = list(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=f'{ph}/{folder}/{folder}.gltf'); new = [o for o in bpy.data.objects if o not in keep]; got = []; mats_ = {}
        meshes = [o for o in new if o.type == 'MESH']; total = sum(len(o.data.polygons) for o in meshes)
        for o in meshes:
            bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4); bm.to_mesh(o.data); bm.free(); n = len(o.data.polygons); o.data.polygons.foreach_set('use_smooth', [True] * n)
            for q in ('custom_normal', 'sharp_face', 'sharp_edge'):
                if q in o.data.attributes: o.data.attributes.remove(o.data.attributes[q])
            if faces < total: m = o.modifiers.new('d', 'DECIMATE'); m.ratio = faces / total
            P_, N_, U_ = soup(o); U_[..., 1] = 1 - U_[..., 1]; got.append((P_, N_, U_))
        for o in new: bpy.data.objects.remove(o)
        t = [f for f in os.listdir(f'{ph}/{folder}/textures')]; diff = next(f for f in t if '_diff' in f); nor = next((f for f in t if '_nor' in f and not f.endswith('.exr')), None); material(folder, map=picture(folder, Image.open(f'{ph}/{folder}/textures/{diff}').convert('RGB'), size), rough=.6, **(dict(bump=picture(folder + '_n', Image.open(f'{ph}/{folder}/textures/{nor}').convert('RGB'), size)) if nor else {}))
        P_, N_, U_ = (np.concatenate(v) for v in zip(*got)); V = P_.reshape(-1, 3); scans[folder] = P_ - np.array([*(V.min(0) + V.max(0))[:2] / 2, V[:, 2].min()]), N_, U_; print('@', folder, len(P_), np.ptp(V, axis=0).round(2))
    P_, N_, U_ = scans[folder]; R = np.array(mathutils.Matrix.Rotation(turn, 3, 'Z')); own.append((folder, P_ * scale @ R.T + np.array(at), N_ @ R.T, U_))
_finish = add
def done(group, tile=2.4, far=2):
    """Bakes the soft shading of what was modelled, and adds what has pictures of its own."""
    global add; box_ = []; add = lambda g, m, *r: box_.append((m, r)); finish(group, tile, far); add = _finish; by = {}
    for m, r in box_: by.setdefault(m, []).append(r)
    for m, P_, N_, U_ in own:
        sh = np.ones(P_.shape[:2])
        if m == 'goods': sh = np.full(P_.shape[:2], .92)
        by.setdefault(m, []).append((P_, N_, U_, sh))
    for m, l in by.items(): _finish(group, m, *(np.concatenate([np.asarray(t[i], float) for t in l]) for i in range(4)))
    print('@', group, sum(len(t[0]) for l in by.values() for t in l), 'triangles in', len(by), 'materials'); own.clear()

def bin_(x, y, z, k=1):  # a litter bin of stone chips in a frame, with a domed lid open on two sides
    b = lambda m, dx, dy, dz, w, d, h, r: box(m, x + dx * k, y + dy * k, z + dz * k, w * k, d * k, h * k, r * k)
    b('black', 0, 0, .04, .5, .5, .08, .01); b('slab', 0, 0, .43, .5, .5, .7, .03); [b('black', e * .24, f * .24, .43, .05, .05, .74, .01) for e in (-1, 1) for f in (-1, 1)]; b('black', 0, 0, .81, .56, .56, .06, .02); [b('black', 0, f * .24, .93, .52, .06, .2, .01) for f in (-1, 1)]; b('indark', 0, 0, .92, .4, .42, .16, .01); b('black', 0, 0, 1.06, .56, .56, .1, .045)

# --- The canopy ---
for x in (-5.4, 5.4):
    for y in (-8.2, 0, 8.2): box('dark', x, y, .5, .78, .78, 1.0, .03); box('slab', x, y, 1.03, .84, .84, .06, .015); box('dark', x, y, 3.15, .46, .46, 4.2, .04); box('alu', x, y, 5.1, .56, .56, .1, .01); [box('pink', x + s * .24, y, 3.1, .03, .05, 3.7, .01) for s in (-1, 1)]; [box('cyan', x, y + s * .24, 3.1, .05, .03, 3.7, .01) for s in (-1, 1)]
box('ceil', 0, 0, 5.27, 15.3, 25.1, .06, 0); box('black', 0, 0, 6.5, 15.2, 25, .06, 0)
for s in (-1, 1):  # the edge: dark panels with open joints, pink neon along the foot and three cyan lines round the top
    for k in range(10): y = -12.8 + (k + .5) * 2.56; box('dark', s * 7.78, y, 5.92, .1, 2.545, 1.42, .012)
    for k in range(6): x = -7.8 + (k + .5) * 2.6; box('dark', x, s * 12.78, 5.92, 2.585, .1, 1.42, .012)
    box('pink', s * 7.85, 0, 5.24, .06, 25.7, .07, .015); box('pink', 0, s * 12.85, 5.24, 15.7, .06, .07, .015)
    for z in (6.26, 6.4, 6.54): box('cyan', s * 7.85, 0, z, .05, 25.7, .045, .012); box('cyan', 0, s * 12.85, z, 15.7, .05, .045, .012)
    box('alu', s * 7.8, 0, 6.66, .22, 25.8, .05, .01); box('alu', 0, s * 12.8, 6.66, 15.8, .22, .05, .01)
for x in (-4, 4): box('alu', x, 0, 5.22, .2, 24, .05, .01); box('blue', x, 0, 5.185, .1, 23.6, .03, .008)
for i, x in enumerate((-6.6, -5.2, -2.7, -1.35, 0, 1.35, 2.7, 5.2, 6.6)):
    for y in np.linspace(-11.6, 11.6, 10): y += (i % 2) * 1.1 - .55; tube('alu', [(x, y, 5.215), (x, y, 5.25)], .095, 12); tube('pink' if (i * 3 + int(y + 20)) % 7 == 0 else 'cool', [(x, y, 5.205), (x, y, 5.22)], .062, 10)
for k in range(4):  # a ribbon of tubes that runs along the roof's end, turns a loop and runs on
    g = k * .13; a = np.linspace(-math.pi / 2, math.pi * 1.5, 48); R, Z = 2.1 - g, 1.5 - g; loop = [(3.6 + math.cos(t) * R + (t + math.pi / 2) * .12, 12.6 - k * .05 + .3 * math.sin((t + math.pi / 2) / 2), 8.36 + math.sin(t) * Z) for t in a]
    tube('pink', [(-7.6, 12.6 - k * .05, 6.86 + g), (-3, 12.6 - k * .05, 6.86 + g)] + loop + [(7.6, 12.6 - k * .05, 6.86 + g)], .032, 8)
for x in (-6, -3, 0, 2.4, 5.6, 7.2): tube('alu', [(x, 12.5, 6.6), (x, 12.5, 7.3)], .02, 6)
for x, y in ((-5.4, -8.2), (5.4, 8.2)): tube('alu', [(x + .24, y + .1, 1.2), (x + .24, y + .1, 5.2)], .035, 10)
scan('security_camera_01', 700, (-5.4, -7.8, 4.7), math.pi / 2, 1); scan('security_camera_01', 700, (5.4, 7.8, 4.7), -math.pi / 2, 1); scan('korean_fire_extinguisher_01', 900, (-5.4, .5, .02)); scan('korean_fire_extinguisher_01', 900, (5.4, -.5, .02), math.pi)
done('canopy', 2.4, 4)

# --- One island: two pumps, bollards, a bin and the squeegee ---
box('slab', 0, 0, .09, 1.35, 6.2, .18, .06); box('cyan', 0, 0, .1, 1.375, 6.225, .035, .012)
for y in (-1.55, 1.55):
    box('black', 0, y, .24, .6, .98, .14, .02); box('dark', 0, y, 1.2, .56, 1.0, 1.84, .07); [box('alu', 0, y + s * .505, 1.18, .5, .03, 1.86, .012) for s in (-1, 1)]; box('dark', 0, y, 2.24, .62, 1.08, .28, .04); [box('pink', e * .312, y, 2.24, .02, .98, .13, .008) for e in (-1, 1)]; [box('pink', 0, y + e * .542, 2.24, .52, .02, .13, .008) for e in (-1, 1)]; box('dark', 0, y, 2.39, .6, 1.06, .06, .02); box('black', 0, y, 2.45, .3, .3, .12, .02)
    for s in (-1, 1):
        card('lit', 'pump', s * .2835, y, 1.2, .8, 1.6, s); card('lit', ('p1', 'p4')[s > 0], s * .285, y - .0, 2.75, .52, .62, s); box('black', s * .27, y, 2.75, .02, .58, .68, .01)
        for e, col in ((-1, 'green'), (1, 'black')):  # nozzles in their holsters at the pump's ends, and hoses that hang from the arm above
            q = y + e * .57; box('black', s * .12, q, 1.12, .2, .1, .36, .025); tube('alu', [(s * .12, q + e * .06, 1.02), (s * .15, q + e * .08, .9), (s * .2, q + e * .1, .8)], [.014, .013, .011], 10); tube(col, [(s * .11, q + e * .06, 1.0), (s * .11, q + e * .075, 1.12), (s * .13, q + e * .08, 1.26)], [.03, .036, .028], 12); tube('alu', [(s * .15, q + e * .06, 1.02), (s * .2, q + e * .075, 1.08), (s * .19, q + e * .08, 1.2)], .007, 8)
            L = [(s * .13, q + e * .08, 1.26), (s * .14, q + e * .13, 1.36), (s * .17, q + e * .24, 1.2), (s * .19, q + e * .3, .8), (s * .17, q + e * .27, .46), (s * .12, q + e * .19, .5), (s * .07, q + e * .11, 1.0), (s * .05, q + e * .06, 1.7), (s * .05, q + e * .03, 2.2)]; t = np.linspace(0, len(L) - 1, 40); L = np.array(L); G = np.stack([np.interp(t, range(len(L)), L[:, k]) for k in range(3)], -1); [G.__setitem__(slice(1, -1), (G[:-2] + G[1:-1] * 2 + G[2:]) / 4) for _ in range(8)]; tube('rubber', G.tolist(), .016, 8)
for y in (-2.85, 2.85): tube('yellow', [(0, y, 0), (0, y, 1.0), (0, y, 1.05), (0, y, 1.08)], [.085, .085, .06, .02], 18); [tube('black', [(0, y, z), (0, y, z + .09)], .0865, 18) for z in (.45, .75)]
tube('alu', [(0, 0, .18), (0, 0, 1.15)], .03, 10); box('blue', 0, .0, .92, .26, .3, .3, .04); tube('black', [(.05, .04, 1.0), (.09, .12, 1.45)], .011, 8); box('black', .09, .12, 1.47, .02, .2, .05, .008); box('white', -.0, 0, 1.24, .2, .26, .2, .02); bin_(0, -.62, .18, .8)
done('pumps', 2.4, 1.2)

# --- The food mart ---
D, L_ = 9.5, 22; X = -D / 2; TOP = 4.35
box('slab', X - .95, 0, .08, 2.1, L_ + 1.2, .16, .03); [box('red', X - 1.99, y, .1, .04, 2.2, .13, .01) for y in np.linspace(-9.6, 9.6, 5)]
for s in (-1, 1): box('plaster', 0, s * (L_ / 2 - .12), 2.2, D, .24, 4.4, .01); box('stone', 0, s * (L_ / 2 + .03), .55, D + .12, .16, 1.1, .02); box('slab', 0, s * (L_ / 2 + .04), 1.13, D + .16, .22, .07, .01)
box('plaster', D / 2 - .1, 0, 2.2, .2, L_, 4.4, .01); box('plaster', X + .12, 0, 3.72, .24, L_, 1.36, 0); box('black', 0, 0, 4.42, D, L_, .1, 0)
for x in (X, D / 2): box('plaster', x + (.12 if x < 0 else -.12), 0, 4.85, .24, L_, .9, .01); box('alu', x + (.12 if x < 0 else -.12), 0, 5.32, .34, L_ + .1, .06, .01)
for s in (-1, 1): box('plaster', 0, s * (L_ / 2 - .12), 4.85, D, .24, .9, .01); box('alu', 0, s * (L_ / 2 - .12), 5.32, D + .1, .34, .06, .01)
bays = [(-10.9, -7.5), (-7.0, -3.6), (-3.1, -1.35), (1.35, 3.1), (3.6, 7.0), (7.5, 10.9)]
for y in (-10.98, -7.25, -3.35, 3.35, 7.25, 10.98): box('stone', X - .04, y, 1.55, .36, .5, 3.0, .02); box('slab', X - .05, y, 3.08, .42, .58, .08, .01)
for a, b in bays:
    m, w = (a + b) / 2, b - a; box('stone', X + .06, m, .36, .26, w, .5, .01); box('slab', X + .02, m, .64, .4, w, .07, .01); n = 2 if w > 2 else 1
    quad('pane', (X + .02, b, 3.0), (X + .02, a, 3.0), (X + .02, a, .68), (X + .02, b, .68)); [box('alu', X + .02, a + (b - a) * k / n, 1.84, .1, .06, 2.34, .008) for k in range(n + 1)]; [box('alu', X + .02, m, z, .1, w, .06, .008) for z in (.70, 2.42, 3.0)]
# Two sliding doors between smaller panes.
for k, y in enumerate((-.97, -.32, .32, .97)): quad('pane', (X + (.0 if k % 3 else .05), y + .32, 2.6), (X + (.0 if k % 3 else .05), y - .32, 2.6), (X + (.0 if k % 3 else .05), y - .32, .2), (X + (.0 if k % 3 else .05), y + .32, .2)); [box('alu', X + (.0 if k % 3 else .05), y + e * .315, 1.4, .05, .045, 2.44, .006) for e in (-1, 1)]; [box('alu', X + (.0 if k % 3 else .05), y, z, .05, .6, .06 if z > 1 else .12, .006) for z in (.24, 2.58)]
box('alu', X, 0, 2.72, .24, 2.72, .2, .01); quad('pane', (X, 1.3, 3.0), (X, -1.3, 3.0), (X, -1.3, 2.82), (X, 1.3, 2.82)); [tube('alu', [(X - .06, y, 1.0), (X - .06, y, 1.45)], .014, 8) for y in (-.09, .09)]; box('black', X - .8, 0, .17, 1.2, 1.9, .02, .005); card('print', 'door', X - .035, .97, 1.5, .28, .26)
# The canopy over the pavement: the roof's edge with its red stripe, lamps underneath, and the case that carries the name.
for k in range(9): y = -L_ / 2 - .4 + (k + .5) * (L_ + .8) / 9; box('dark', X - 1.15, y, 3.72, .1, (L_ + .8) / 9 - .015, .82, .012)
box('sheet', X - .55, 0, 3.33, 1.2, L_ + .8, .05, 0); box('alu', X - .55, 0, 4.15, 1.3, L_ + .9, .06, .01); [box('dark', X - .55, s * (L_ / 2 + .36), 3.72, 1.2, .08, .82, .01) for s in (-1, 1)]; [box('pink', X - 1.215, 0, z, .045, L_ + .7, .05, .012) for z in (3.4, 3.52)]; box('cyan', X - 1.215, 0, 4.06, .045, L_ + .7, .05, .012); [box(m, X - .55, s * (L_ / 2 + .41), z, 1.25, .035, .05, .01) for s in (-1, 1) for m, z in (('pink', 3.4), ('pink', 3.52), ('cyan', 4.06))]; [box('cyan', X - .09, y, 1.9, .03, .04, 2.6, .01) for y in (-10.98, -7.25, -3.35, 3.35, 7.25, 10.98) if 0]; [box('pink', X - .235, y, 1.6, .03, .05, 2.6, .01) for y in (-10.98, -7.25, -3.35, 3.35, 7.25, 10.98)]
for y in np.linspace(-9.4, 9.4, 6): tube('alu', [(X - .6, y, 3.27), (X - .6, y, 3.31)], .15, 20); tube('glow', [(X - .6, y, 3.262), (X - .6, y, 3.275)], .115, 20)
box('dark', X - 1.2, 0, 4.55, .34, 7.6, 1.24, .05); [box('pink', X - 1.375, 0, 4.55 + e * .58, .03, 7.4, .04, .01) for e in (-1, 1)]; [box('pink', X - 1.375, e * 3.7, 4.55, .03, .04, 1.2, .01) for e in (-1, 1)]; [box('alu', X - .8, y, 4.45, .5, .08, .08, .01) for y in (-3, -1, 1, 3)]
# Inside: floor, back wall, ceiling with lamps, cold cabinets, shelves and the counter.
B = 2.7; quad('tiles', (B, L_ / 2 - .25, .165), (B, -L_ / 2 + .25, .165), (X + .1, -L_ / 2 + .25, .165), (X + .1, L_ / 2 - .25, .165), (0, 0, 12, 4)); box('inwall', B + .75, 0, 1.75, .1, L_ - .5, 3.3, 0); [box('inwall', -.9, s * (L_ / 2 - .27), 1.75, 7.4, .06, 3.3, 0) for s in (-1, 1)]; box('inwhite', -.9, 0, 3.28, 7.5, L_ - .5, .05, 0)
for x in (-3.4, -1.2, 1): [(box('glow', x, y, 3.245, .3, 1.5, .02, 0), box('alu', x, y, 3.25, .36, 1.56, .02, 0)) for y in np.linspace(-9, 9, 7)]
for k in range(16):  # cold cabinets along the back
    y = -9.7 + k * .92; box('indark', B + .02, y + .46, 1.3, .06, .05, 2.2, .01) if k < 15 else None; [box('inwhite', B + .3, y, z, .5, .88, .02, 0) for z in (.42, .8, 1.18, 1.56, 1.94)]; lab = rnd.integers(64, size=8)
    for r, z in enumerate((.43, .81, 1.19, 1.57, 1.95)):
        can = r < 2 and k % 3 == 0; n = 8 if can else 7
        for j in range(n): bottle(B + .12, y - .4 + (j + .5) * .8 / n, z, .034 if can else .037, .16 if can else .26, int(lab[(j // 2 + r) % 8]), can)
    quad('pane', (B - .02, y + .43, 2.35), (B - .02, y - .43, 2.35), (B - .02, y - .43, .3), (B - .02, y + .43, .3)); tube('alu', [(B - .06, y - .36, 1.0), (B - .06, y - .36, 1.6)], .012, 6); box('glow', B + .06, y + .43, 1.32, .02, .02, 2.0, 0)
box('inwhite', B + .25, -2.8, 2.65, .6, 14.9, .5, .01); [card('lit', 'cool', B - .06, y, 2.65, 3.6, .4) for y in (-8, -4.2, -.4, 3.2)]; box('indark', B + .02, -2.8, .22, .1, 14.9, .16, 0); box('indark', B + .4, -2.8, 1.3, .3, 14.9, 2.2, 0)
for x, y0, y1 in ((-2.9, -9.6, -4.0), (-2.9, -3.2, -1.7), (-1.0, -9.6, -4.0), (-1.0, -3.2, 2.2), (-2.9, 1.7, 4.4), (.9, -8.8, 3.6)):  # shelves with goods on both sides
    box('inwhite', x, (y0 + y1) / 2, .9, .04, y1 - y0, 1.45, 0); box('indark', x, (y0 + y1) / 2, .24, .8, y1 - y0, .12, 0); [box('inwhite', x, y, .9, .1, .04, 1.5, 0) for y in (y0, y1)]
    for s in (-1, 1):
        for z, dd in ((.32, .36), (.66, .32), (1.0, .28), (1.32, .24)):
            box('inwhite', x + s * dd / 2, (y0 + y1) / 2, z - .012, dd, y1 - y0, .02, 0); y = y0 + .05
            if s > 0 and x > 0: continue
            while y < y1 - .1:
                w, h, k = rnd.uniform(.11, .24), rnd.uniform(.16, .28), int(rnd.integers(64)); n = int(rnd.integers(1, 5))
                for _ in range(n):
                    if y + w > y1 - .02: break
                    goods(x + s * (dd - .07 - rnd.uniform(0, .02)), y + w / 2, z, w * .95, .1, h, s, k); y += w
                y += .012
box('indark', -2.6, 7.5, .62, .7, 5.2, .92, .02); box('inwhite', -2.6, 7.5, 1.1, .82, 5.4, .05, .015); box('inwhite', -2.98, 7.5, .62, .03, 5.1, .85, .005); [card('lit', f'p{k}', -3.0, 5.6 + k * .95, .62, .5, .72) for k in range(5)]
scan('CashRegister_01', 1500, (-2.6, 6.3, 1.125), math.pi / 2, 1); scan('CashRegister_01', 1500, (-2.6, 8.7, 1.125), math.pi / 2, 1)
for r in range(5):  # behind the counter
    box('inwhite', B + .3, 8.0, .9 + r * .38, .4, 4.8, .02, 0)
    for j in range(30): goods(B + .2, 5.7 + j * .155, .91 + r * .38, .13, .1, .18 + .1 * rnd.random(), -1)
for j in range(12): goods(-2.9, 6.9 + j * .11, 1.13, .1, .1, .1, -1, int(j // 3 * 7 + 3))
box('indark', 1.6, 4.9, 1.0, .7, .7, 1.7, .03); card('lit', 'atm', 1.24, 4.9, 1.65, .5, .22); box('screen_' if 0 else 'inwhite', 1.24, 4.9, 1.25, .02, .4, .3, .01)
# In the windows and on the pavement.
card('lit', 'open', X + .1, 2.25, 2.05, 1.0, .5); [card('print', n, X + .07, y, 1.15, .52, .77) for n, y in (('p0', -9.6), ('p3', -4.4), ('p2', 4.5), ('p4', 9.9))]
box('white', X - .62, -9.3, 1.06, .84, 1.9, 1.78, .04); box('black', X - .62, -9.3, .2, .8, 1.86, .1, 0); [card('print', 'ice', X - 1.046, -9.3 + s * .465, 1.1, .9, 1.14) for s in (-1, 1)]; [tube('alu', [(X - 1.075, -9.3 + s * .07, .95), (X - 1.075, -9.3 + s * .07, 1.4)], .014, 8) for s in (-1, 1)]; box('alu', X - 1.04, -9.3, 1.1, .02, .02, 1.5, 0)
for s in (0, 1, 2): [box('alu', X - .62, 5.45, .2 + s * .72, .62, 1.7, .03, .005)]; [scan('small_lpg_tank', 700, (X - .62, 4.9 + k * .37, .22 + s * .72), k * 1.3 + s, 1) for k in range(4) if s < 2]
for dx in (-.32, .32): [tube('alu', [(X - .62 + dx, 4.6 + k * 1.7, .16), (X - .62 + dx, 4.6 + k * 1.7, 1.7)], .02, 8) for k in (0, 1)]
for k in range(12): tube('alu', [(X - .945, 4.66 + k * .145, .2), (X - .945, 4.66 + k * .145, 1.64)], .005, 5)
card('print', 'propane', X - .96, 5.45, 1.2, .42, .62)
bin_(X - .7, -2.4, .16); bin_(X - .7, 2.5, .16); scan('planter_box_01', 900, (X - .6, -6.4, .16), math.pi / 2); scan('WetFloorSign_01', 400, (-3.9, -.9, .17), .5); [scan('plastic_crate_01', 500, (X - .5, 7.2 + (k % 2) * .03, .16 + k * .27), math.pi / 2 + .05 * k) for k in range(3)]
for y in (-5.5, 6.0): scan('exterior_aircon_unit', 1500, (1.2, y, 4.47), math.pi / 2, 1.5)
box('alu', 1.5, 0, 4.95, 2.4, 2.8, .95, .04); [box('black', .29, dy, 4.95, .02, .8, .7, .005) for dy in (-.9, 0, .9)]; tube('alu', [(3.4, -3, 4.4), (3.4, -3, 5.7), (3.4, -3, 5.75)], [.1, .1, .16], 14); tube('alu', [(3.4, -9, 4.4), (3.4, -9, 5.5)], .06, 12)
for s in (-1, 1): box('alu', D / 2 - .5, s * (L_ / 2 + .06), 2.7, .09, .08, 3.2, .01); box('black', 0, s * (L_ / 2 + .06), 3.3, .3, .16, .2, .02); box('glow', 0, s * (L_ / 2 + .1), 3.19, .22, .12, .02, 0)
scan('security_camera_01', 700, (X - .1, 10.5, 2.75), -math.pi / 2)
for y in np.linspace(-10.15, 10.15, 8): box('slab', X - 2.75, y, .07, .18, 1.75, .14, .03)
done('shop', 2.4, 2.5)

# --- What carries the prices ---
box('stone', 0, 0, .7, 3.6, .9, 1.4, .02); box('slab', 0, 0, 1.44, 3.74, 1.04, .1, .015); [box('alu', x, 0, 3.2, .26, .26, 3.6, .02) for x in (-1.25, 1.25)]; box('dark', 0, 0, 7.0, 3.34, .42, 5.04, .06); [box('pink', e * 1.69, 0, 7.0, .05, .1, 5.1, .015) for e in (-1, 1)]; [box('pink', 0, 0, 7.0 + e * 2.55, 3.4, .1, .05, .015) for e in (-1, 1)]; [box('cyan', e * 1.25 + f * .14, 0, 3.1, .025, .06, 3.0, .01) for e in (-1, 1) for f in (-1, 1)]
done('totem', 2.4, 2)

# --- Raised letters: names on the canopies and over the shop's door ---
def letters(group, line, high, mat):
    c = bpy.data.curves.new('t', 'FONT'); c.body = line; c.font = bpy.data.fonts.load(F); c.size = high / .73; c.extrude = .035; c.bevel_depth = .006; c.bevel_resolution = 1; c.resolution_u = 4; c.shear = .16; c.align_x = 'CENTER'; c.space_character = 1.04; o = bpy.data.objects.new('t', c); bpy.context.scene.collection.objects.link(o)
    o.matrix_world = mathutils.Matrix(((0, 0, -1, 0), (-1, 0, 0, 0), (0, 1, 0, -high / 2), (0, 0, 0, 1))); bpy.context.view_layer.update(); P_, N_, _ = soup(o); front = N_[..., 0].mean(1) < -.8
    for k, m in ((front, mat), (~front, 'alu')): add(group, m, P_[k], N_[k], np.zeros((k.sum(), 3, 2)), np.ones((k.sum(), 3)))
    print('@', group, len(P_), 'triangles, wide', np.ptp(P_[..., 1]).round(2)); clear()
material('letter', color=[.02, .2, .3], glow=[.2, 2.6, 3.8], rough=.35); material('redletter', color=[.3, .02, .14], glow=[4.2, .3, 2.2], rough=.35)
letters('mart', 'FOOD MART', .74, 'letter'); letters('name0', 'SUMMIT GAS', .5, 'redletter'); letters('name1', 'COASTLINE GAS', .5, 'redletter')

head = dict(images=[], names=names, mats=mats, parts=parts, trees={}); blob = b''.join(data); o = len(blob)
for im in images: im += b'\0' * (-len(im) % 4); head['images'].append([o, len(im)]); data.append(im); o += len(im)
j = json.dumps(head).encode(); j += b' ' * (-len(j) % 4); z = gzip.compress(len(j).to_bytes(4, 'little') + j + b''.join(data), 9, mtime=0); open(f'{out}/station.bin', 'wb').write(z); print('@ station', round(len(z) / 1e6, 1), 'MB')
