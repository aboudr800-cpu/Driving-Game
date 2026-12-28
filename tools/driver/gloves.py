"""Draws the driver's gloves anew, straight into a finished driver.bin:   python gloves.py <driver.bin> [out.bin]
Dark suede, seams on the outside along the fingers and round the thumb, stretch ribs over the joints, printed grip in the palm and on the fingertips, soft fins along the back of the hand, and a cuff with a ribbed wrist.
Everything is laid out in millimetres on the hand itself: for every point of the glove's picture it is first worked out where on the hand it lies. The edges of the light patches on the shoulders are made even too."""
import gzip, io, json, os, struct, sys
import numpy as np
from PIL import Image
from scipy import ndimage as nd
FONTS = ['/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', '/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf', 'C:/Windows/Fonts/arialbd.ttf']
DASH = 260; src = sys.argv[1]; out = sys.argv[2] if len(sys.argv) > 2 else src; b = gzip.decompress(open(src, 'rb').read()); n = struct.unpack('<I', b[:4])[0]; head = json.loads(b[4:4 + n]); o = 4 + n; N = 1024
p = next(x for x in head['parts'] if x['group'] == 'cloth'); c = p['verts']; read = lambda k, t, w: np.frombuffer(b, t, c * w, o + p[k]).reshape(-1, w)
V = (np.array(p['lo']) + read('pos', '<u2', 4)[:, :3] / 65535 * np.array(p['size'])) * 1000; nor = read('nor', 'i1', 4)[:, :3] / 127.; uv = read('uv', '<f4', 2); J = read('bone', 'u1', 4); W = read('weight', 'u1', 4) / 255.; F = np.frombuffer(b, '<u4' if p['wide'] else '<u2', p['tris'] * 3, o + p['idx']).reshape(-1, 3).astype(int)
names = [x['name'] for x in head['bones']]; at = {x['name']: np.array(x['p']) * 1000 for x in head['bones']}; share = lambda bones: sum((W * (J == names.index(k))).sum(1) for k in bones)
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9); step = lambda a, d, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (d - a), 0, 1)); band = lambda x, half, soft=.35: 1 - step(half - soft, half + soft, abs(x))

# The left hand: both hands share one picture. along: wrist to knuckles, across: from the little finger to the index, back: out of the back of the hand.
wrist, elbow = at['handL'], at['farmL']; along = unit((at['m1L'] + at['r1L']) / 2 - wrist); across = at['i1L'] - at['p1L']; across = unit(across - along * (across @ along)); back = np.cross(along, across); curl = (at['m2L'] - at['m1L']) @ back; back = -back if curl > 0 else back; arm = unit(wrist - at['twistL'])
left = (V[:, 0] * at['handL'][0] > 0) & (uv[:, 0] < 1 / 3) & (uv[:, 1] > .5); T = F[left[F].all(1)]
f = {'x': V[:, 0], 'y': V[:, 1], 'z': V[:, 2], 'nx': nor[:, 0], 'ny': nor[:, 1], 'nz': nor[:, 2], **{k: share([k + '1L', k + '2L', k + '3L']) for k in 'timrp'}}; K = list(f); D = np.stack([f[k] for k in K], 1)
# Every point of the picture: where it lies and which way it faces. Points beside the drawn part take the nearest one's.
P = np.full((N, N, D.shape[1]), np.nan); U = np.stack([uv[:, 0] * 3 % 1, uv[:, 1] * 2 % 1], 1) * N - .5
for t in T:
    q = U[t]; lo = np.maximum(np.floor(q.min(0)).astype(int) - 1, 0); hi = np.minimum(np.ceil(q.max(0)).astype(int) + 2, N); e1, e2 = q[1] - q[0], q[2] - q[0]; d = e1[0] * e2[1] - e1[1] * e2[0]
    if abs(d) < 1e-9 or (hi <= lo).any(): continue
    X, Y = np.meshgrid(np.arange(lo[0], hi[0]), np.arange(lo[1], hi[1])); x, y = X - q[0][0], Y - q[0][1]; u = (x * e2[1] - y * e2[0]) / d; v = (e1[0] * y - e1[1] * x) / d; k = (u > -.06) & (v > -.06) & (u + v < 1.06); P[Y[k], X[k]] = (1 - u[k] - v[k])[:, None] * D[t[0]] + u[k][:, None] * D[t[1]] + v[k][:, None] * D[t[2]]
bad = np.isnan(P[..., 0]); i = nd.distance_transform_edt(bad, return_distances=False, return_indices=True); P = P[i[0], i[1]]; g = {k: nd.gaussian_filter(P[..., j], 1.2 if k[0] == 'n' or k in 'timrp' else .5) for j, k in enumerate(K)}; Q = np.stack([g['x'], g['y'], g['z']], -1); M = unit(np.stack([g['nx'], g['ny'], g['nz']], -1))
dx, dy = [np.clip(nd.gaussian_filter(np.linalg.norm(np.gradient(Q, axis=a), axis=-1), 2), .08, 3) for a in (1, 0)] # millimetres from one point of the picture to the next
flat = lambda a: a / np.maximum(np.hypot(np.gradient(a, axis=1) / dx, np.gradient(a, axis=0) / dy), 1e-3) # a number that grows over the hand, as a distance in millimetres from where it is 0

R = Q - wrist; al, ac, ar = R @ along, R @ across, -(Q - wrist) @ arm; col = np.ones((N, N, 3)) * [37, 38, 41.]; h = np.zeros((N, N)); LIGHT, MID, DEEP = np.array([206, 207, 210.]), np.array([116, 118, 123.]), np.array([19, 20, 22.])
def paint(k, tone, high=0.):
    global col, h
    col = col * (1 - k[..., None]) + tone * k[..., None]; h = h + high * k
def seam(d, on=1., raised=.55): # two edges of leather sewn together on the outside, with a thread to both sides
    global h, col
    k = band(d, .75, .3) * on; paint(k, np.array([58, 60, 64.]), raised); h = h - .25 * band(abs(d) - 1.35, .35, .3) * on
hand = 1 - np.clip(sum(g[k] for k in 'timrp'), 0, 1); digits = np.stack([g[k] for k in 'timrp'], -1); who = digits.argmax(-1); some = digits.max(-1); bk = M @ back; dots = lambda a, c_, pitch=3.1: band(np.hypot((a + pitch / 2) % pitch - pitch / 2, (c_ + pitch * .866) % (pitch * 1.732) - pitch * .866), .85, .35) + band(np.hypot(a % pitch - pitch / 2, c_ % (pitch * 1.732) - pitch * .866), .85, .35)

# The palm: print where it holds the rim, not on the ball of the thumb's back or the wrist.
palm = step(.30, .55, -bk) * step(12, 17, al) * (1 - step(.5, .65, g['t'])) * (1 - step(.45, .6, some)); paint(palm, DEEP); paint(palm * dots(al, ac), MID * .72, .22)
# The fingers, each along its own bones.
for j, k in enumerate('timrp'):
    q = [at[f'{k}{i}L'] for i in (1, 2, 3)]; tip = q[2] + unit(q[2] - q[1]) * (26 if k in 'tmr' else 23); q.append(tip); on = (who == j) * step(.42, .58, some); best = np.full((N, N), 1e9); s = np.zeros((N, N)); up = np.zeros((N, N)); so = np.zeros((N, N)); gone = 0; side0 = across if k != 't' else unit(np.cross(q[1] - q[0], q[2] - q[1])); marks = []
    if k == 't' and np.cross(q[1] - q[0], side0) @ ((at['p1L'] + wrist) / 2 - q[0]) > 0: side0 = -side0 # its back looks away from the palm
    for a, e in zip(q, q[1:]):
        l = np.linalg.norm(e - a); w = (e - a) / l; t = np.clip((Q - a) @ w, 0, l); dist = np.linalg.norm(Q - a - t[..., None] * w, axis=-1); sd = unit(side0 - w * (side0 @ w)); bk_ = np.cross(w, sd); bk_ = bk_ if k == 't' or bk_ @ back > -.2 or gone else -bk_
        if k != 't': bk_ = np.cross(w, sd); bk_ *= np.sign(np.cross(along, across) @ back)
        near = dist < best; best = np.where(near, dist, best); s = np.where(near, gone + t, s); up = np.where(near, M @ bk_, up); so = np.where(near, M @ sd, so); marks.append(gone); gone += l
    up, so = nd.gaussian_filter(up, 1.5), nd.gaussian_filter(so, 1.5); r = np.clip(nd.gaussian_filter(best, 3), 6, 12); turn = np.arctan2(so, up); under = step(1.75, 1.95, abs(turn)); start = marks[1] * .30 if k != 't' else marks[1] * .35
    pad = on * under * step(start, start + 3, s); paint(pad, DEEP); paint(pad * dots(s, turn * r), MID * .72, .22) # print under the finger
    for m, wide_, many in ((marks[1], 7.6, 4), (marks[2], 4.4, 2)): # ribs over the joints
        z = on * band(s - m, wide_, .5) * (1 - step(1.0, 1.2, abs(turn))); paint(z, DEEP * 1.25, -.12); h += z * .5 * (.5 + .5 * np.cos((s - m) * 2 * np.pi / (2 * wide_ / (many + .5))))
    seam((abs(turn) - 1.62) * r, on * step(2, 6, s))
    nail = on * step(gone - 15, gone - 13.5, s) * (1 - step(1.0, 1.15, abs(turn))); paint(nail, np.array([50, 52, 56.]), .3); seam(s - (gone - 14.2), on * (1 - step(1.1, 1.3, abs(turn))), .3) # a tougher cap over the tip
# The outer edge of the hand and the thumb, which is set in with a seam of its own.
seam(flat(bk + .05), hand * step(16, 22, al) * step(.2, .5, -(M @ across)) * (1 - step(.25, .45, some))); seam(flat(g['t'] - .5), step(8, 14, al) * (1 - step(.3, .5, g['i'])))
# Fins along the back of the hand, one towards each finger.
for k, tone in zip('imrp', (LIGHT, MID, MID, MID)):
    a = wrist + along * (38 if k == 'p' else 22) + across * ((at[k + '1L'] - wrist) @ across) * (.5 if k == 'p' else .62); e = at[k + '1L'] - along * 15; w = unit(e - a); l = (e - a) @ w; t = np.clip((Q - a) @ w, 0, l); y = np.linalg.norm(np.cross(Q - a - t[..., None] * w, back), axis=-1); half = 1.7 + 1.9 * t / l; d = y - half; z = (1 - step(-.35, .35, d)) * step(.35, .5, bk); paint((1 - step(1.1, 1.8, d)) * step(.35, .5, bk), DEEP, -.1); paint(z, tone, .75); h -= z * .35 * band((t % 7) - 3.5, .55, .4) * step(.4, .6, bk)
# The wrist: ribbed, with a strap; then the cuff over the sleeve, light bands near its end.
end = np.percentile(ar[~bad], 99.7); w = step(-9, -7, ar) * (1 - step(17, 19, ar)); paint(w, DEEP * 1.15, -.35); h += w * .55 * (.5 + .5 * np.cos(ar * 2 * np.pi / 3.2)); seam(ar + 8, 1., .4); seam(ar - 18, 1., .4)
paint(step(end - 26, end - 25.4, ar) * (1 - step(end - 15.6, end - 15, ar)), LIGHT, .25); paint(band(ar - (end - 11.5), 1.1, .3), LIGHT, .2); paint(step(end - 5, end - 4.4, ar), DEEP, .5); print('cuff ends', round(float(end)), 'mm from the wrist')

pics = [Image.open(io.BytesIO(b[o + a:o + a + l])).convert('RGB') for a, l in head['images']]; color, bump = [np.asarray(x, float).copy() for x in pics]
h = nd.gaussian_filter(h, .7); gx, gy = np.gradient(h, axis=1) / dx, np.gradient(h, axis=0) / dy; v = unit(np.stack([-gx, -gy, np.ones_like(h)], -1)); bump[N:, :N] = 127.5 + 127.5 * v
shade = np.clip(1 + (h - nd.gaussian_filter(h, 5)) * .55, .6, 1.25); col = np.clip(col * shade[..., None], 0, 250); color[N:, :N] = col
# The torso: ragged edges between light and dark are drawn again as smooth lines, thin seams stay.
t = color[:N, :N]; l = t.mean(2) / 255; big = nd.binary_opening(l > .5, iterations=3); big |= nd.binary_dilation(big, iterations=4) & (l > .5); z = nd.zoom(nd.gaussian_filter(big.astype(float), 3.4), 1); soft = step(.40, .60, z)[..., None]; near = nd.binary_dilation(big, iterations=9) & (np.arange(N)[:, None] < 265)
small = nd.binary_dilation(big, iterations=9); new = 219 * soft * np.array([1, 1.005, 1.014]) + np.array([20, 20, 22.]) * (1 - soft); k = nd.gaussian_filter(near.astype(float), 2)[..., None]; seams = np.where((l < .75) & nd.binary_erosion(big, iterations=6), l / .86, 1)[..., None]; color[:N, :N] = t * (1 - k) + new * np.where(soft > .5, seams, 1) * k

# Where front and back meet on the shoulders the light patches stop just short of the cloth's edge, which showed as black teeth along the seam: they are carried over it.
drawn = np.zeros((N, N), bool); T0 = uv * [3, 2] * N - .5; inside = (uv[F][..., 0] < 1 / 3).all(1) & (uv[F][..., 1] < .5).all(1)
im = Image.new('1', (N, N)); from PIL import ImageDraw, ImageFont; pen = ImageDraw.Draw(im)
for q in T0[F[inside]]: pen.polygon([tuple(x) for x in q], fill=1)
drawn = np.asarray(im); rim = ~nd.binary_erosion(drawn, iterations=13); lit = color[:N, :N].mean(2) > 150; lit = nd.binary_opening(lit, iterations=3); far, j = nd.distance_transform_edt(~lit, return_indices=True); k = rim & (far < 15) & (np.arange(N)[:, None] < 150); color[:N, :N][k | (rim & nd.binary_dilation(k, iterations=5) & (far < 15))] = [218, 219, 221]
# The bird on the chest with smooth edges, and the word on the back in clean letters (the picture is seen from behind there).
q = color[236:300, 215:300]; k = step(.27, .47, nd.gaussian_filter(q.mean(2) / 255, 1.7))[..., None]; color[236:300, 215:300] = np.array([20, 20, 22.]) * (1 - k) + np.array([219, 220, 222.]) * k
im = Image.new('L', (190 * 4, 50 * 4)); pen = ImageDraw.Draw(im); font = ImageFont.truetype(next(x for x in FONTS if os.path.exists(x)), 27 * 4); wide = [pen.textlength(x, font=font) for x in 'LINEA']; x = (190 * 4 - sum(wide) - 4 * 36) / 2
for a, l in zip('LINEA', wide): pen.text((x, 100), a, 255, font=font, anchor='lm'); x += l + 36
k = np.asarray(im.transpose(Image.FLIP_LEFT_RIGHT).resize((190, 50), 1), float)[..., None] / 255; color[250:300, 675:865] = np.array([20, 20, 22.]) * (1 - k) + np.array([219, 220, 222.]) * k

# On the back of the helmet the thin lines had fallen apart into dashes, as there are fewer points there than they need: such bits take the colour around them.
body = bytearray(b); q = next(x for x in head['parts'] if x['group'] == 'helmet'); c = np.frombuffer(b, 'u1', q['verts'] * 4, o + q['col']).reshape(-1, 4).copy(); t = np.frombuffer(b, '<u4' if q['wide'] else '<u2', q['tris'] * 3, o + q['idx']).reshape(-1, 3).astype(int); X = np.array(q['lo']) + np.frombuffer(b, '<u2', q['verts'] * 4, o + q['pos']).reshape(-1, 4)[:, :3] / 65535 * np.array(q['size'])
_, w = np.unique(np.round(X * 2e4).astype(int), axis=0, return_inverse=True); w = w.ravel(); light = np.zeros(w.max() + 1); np.maximum.at(light, w, c[:, :3].max(1) / 255.); on = light > .35; e = np.concatenate([w[t[:, [0, 1]]], w[t[:, [1, 2]]], w[t[:, [2, 0]]]]); e = e[on[e].all(1)]
from scipy.sparse import coo_matrix; from scipy.sparse.csgraph import connected_components
m = len(on); lab = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (m, m)), False)[1]; size = np.bincount(lab, minlength=lab.max() + 1); rear = X[:, 2] > np.quantile(X[:, 2], .62); dash = (on & (size[lab] < DASH))[w] & rear; dark = np.median(c[(~on)[w] & rear], 0); c[dash] = dark.astype('u1'); body[o + q['col']:o + q['col'] + c.size] = c.tobytes(); b = bytes(body); print('helmet', dash.sum(), 'points of', q['verts'], 'pieces', np.sort(size[np.unique(lab[on])])[-12:])

data = bytearray(b[o:head['images'][0][0] + o]); first = head['images'][0][0]; assert first == min(a for a, _ in head['images']) and all(q.get(s_, 0) < first for q in head['parts'] for s_ in ('pos', 'nor', 'bone', 'weight', 'uv', 'col', 'idx')); images = []
for a, ql in ((color, 91), (bump, 92)):
    s_ = io.BytesIO(); Image.fromarray(np.clip(a + .5, 0, 255).astype('uint8')).save(s_, 'webp', quality=ql, method=6); x = s_.getvalue(); images.append([len(data), len(x)]); data += x + b'\0' * (-len(x) % 4)
head['images'] = images; j = json.dumps(head, separators=(',', ':')).encode(); j += b' ' * (-len(j) % 4); z = gzip.compress(struct.pack('<I', len(j)) + j + bytes(data), 9, mtime=0); open(out, 'wb').write(z); print('bytes', len(z))
