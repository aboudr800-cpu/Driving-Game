"""Makes what the number plate and the badge of the GT2 RS are drawn with, into tools/unreal/plate. The font is the game's own, Barlow Condensed (SIL Open Font License), drawn after Californian plates.
    python tools/unreal/make_plate.py letters          (numpy, pillow, scipy, fonttools, brotli)
    python tools/unreal/make_plate.py badge            (bpy, numpy, fonttools; from badge_gt2rs_lines.npz)
T_Plate_Letters: every letter as the distance to its edge, 16 by 4 cells of 37.5 x 75 mm, .5 on the edge, 0 and 1 5 mm away. T_Plate_Print: the same for the whole plate, 304.8 x 152.4 mm: red the words at the top, green the line round the rim. badge_gt2rs.npz: the badge as raised letters, metres, u across, v up, w out."""
import os, sys, tempfile, numpy as np
from fontTools.ttLib import TTFont
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, 'plate'); FONTS = os.path.join(HERE, '..', '..', 'src', 'fonts'); os.makedirs(OUT, exist_ok=True); SIGNS = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-'  # in this order in UI/Menu.cpp
def plain(name): f = TTFont(f'{FONTS}/{name}.woff2'); f.flavor = None; to = os.path.join(tempfile.mkdtemp(), name + '.ttf'); f.save(to); return to
if sys.argv[1] == 'letters':
    from PIL import Image, ImageDraw, ImageFont
    from scipy.ndimage import distance_transform_edt as far
    MM, FINE, REACH = 128 / 37.5, 6, 5.
    def edge(ink, mm): on = ink > .5; d = far(on) - far(~on); return np.clip(.5 + (d - np.sign(d) * .5) / mm / (2 * REACH), 0, 1)  # mm: dots to the millimetre
    def less(a, n): return a.reshape(a.shape[0] // n, n, a.shape[1] // n, n).mean((1, 3))
    file = plain('barlow-600'); font = ImageFont.truetype(file, 1000); high = font.getbbox('H'); high = high[3] - high[1]; sheet = np.zeros((1024, 2048)); W, H = 128 * FINE, 256 * FINE; dot = MM * FINE
    for k, c in enumerate(SIGNS):
        a = font.getbbox(c); one = Image.new('L', (a[2] - a[0], high + 60), 0); ImageDraw.Draw(one).text((-a[0], -font.getbbox('H')[1] + 30), c, font=font, fill=255); s = 66 * dot / high; w = min(one.size[0] * s * 1.02, 32.2 * dot); one = one.resize((max(1, round(w)), round(one.size[1] * s)), Image.LANCZOS); cell = Image.new('L', (W, H), 0); cell.paste(one, ((W - one.size[0]) // 2, (H - one.size[1]) // 2))
        sheet[k // 16 * 256:k // 16 * 256 + 256, k % 16 * 128:k % 16 * 128 + 128] = less(edge(np.asarray(cell) / 255., dot), FINE)
    Image.fromarray((sheet * 255 + .5).astype('u1')).convert('RGBA').save(f'{OUT}/T_Plate_Letters.png')
    F = 4; w, h = 1024 * F, 512 * F; dot = w / 304.8; words = Image.new('L', (w, h), 0); d = ImageDraw.Draw(words); f = ImageFont.truetype(file, round(12.5 * dot / (high / 1000))); t = 'FOR A RIDE'; gap = 1.6 * dot; x = (w - sum(f.getlength(c) + gap for c in t) + gap) / 2
    for c in t: d.text((x, 21.5 * dot), c, font=f, fill=255, anchor='ls'); x += f.getlength(c) + gap
    line = Image.new('L', (w, h), 0); ImageDraw.Draw(line).rounded_rectangle((6 * dot, 6 * dot, w - 6 * dot, h - 6 * dot), 9 * dot, outline=255, width=round(1.7 * dot)); A = [less(edge(np.asarray(i) / 255., dot), F) for i in (words, line)]; Image.fromarray((np.stack([*A, A[0] * 0, A[0] * 0 + 1], 2) * 255 + .5).astype('u1')).save(f'{OUT}/T_Plate_Print.png')
else:
    import bpy
    L = np.load(f'{OUT}/badge_gt2rs_lines.npz'); P, N, T, base = [], [], [], 0; THICK, EDGE = .0011, .00022; S = 1000.  # the outlines, metres, traced from a photo of the real one; thin letters on the paint, their edges a little round
    for key in L.files:  # each letter alone: put together, Blender leaves some of them out
        bpy.ops.wm.read_factory_settings(use_empty=True); q = bpy.data.curves.new('b', 'CURVE'); q.dimensions = '2D'; q.fill_mode = 'BOTH'; line = q.splines.new('POLY'); a = L[key] * S; line.points.add(len(a) - 1); line.points.foreach_set('co', np.c_[a, a[:, :1] * 0, a[:, :1] * 0 + 1].ravel()); line.use_cyclic_u = True; q.offset = -EDGE * S; q.extrude = (THICK / 2 - EDGE) * S; q.bevel_depth = EDGE * S; q.bevel_resolution = 2; o = bpy.data.objects.new('b', q); bpy.context.collection.objects.link(o); bpy.context.view_layer.update()
        m = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); m.shade_smooth(); m.set_sharp_from_angle(angle=np.radians(38)); m.calc_loop_triangles(); co = np.array([p.co for p in m.vertices]); p = co[[l.vertex_index for l in m.loops]]; n = np.array([l.vector for l in m.corner_normals]); t = np.array([l.loops[:] for l in m.loop_triangles])
        c = p[t]; face = (c[:, :, 2].min(1) > p[:, 2].max() - 1e-3); have = np.linalg.norm(np.cross(c[face][:, 1] - c[face][:, 0], c[face][:, 2] - c[face][:, 0]), axis=1).sum() / 2; want = abs(np.sum(a[:, 0] * np.roll(a[:, 1], -1) - np.roll(a[:, 0], -1) * a[:, 1])) / 2; assert .8 < have / want < 1.02, (key, have / want); P.append(p / S); N.append(n); T.append(t + base); base += len(p)
    P, N, T = np.concatenate(P), np.concatenate(N), np.concatenate(T); P[:, 2] -= P[:, 2].min(); key = np.round(np.concatenate([P * 1e6, N * 1e3], 1)).astype('i8'); _, first, back = np.unique(key, axis=0, return_index=True, return_inverse=True); T = back.reshape(-1)[T]; keep = P[first][T][:, :, 2].max(1) > 1e-5  # nobody sees the back
    np.savez_compressed(f'{OUT}/badge_gt2rs.npz', P=P[first].astype('f4'), N=N[first].astype('f4'), T=T[keep].astype('i4')); print(len(first), 'points', keep.sum(), 'triangles', P.min(0) * 1000, P.max(0) * 1000)
