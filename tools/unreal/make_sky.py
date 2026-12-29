"""Works out an evening sky the way light really goes through air: a low sun, haze by the horizon, high thin clouds and a few banks far out, lit from the side. Written as a round picture (.hdr) that lights the game like a photographed one.
    python tools/unreal/make_sky.py <unreal/Import/Surfaces> [picture.jpg to look at] [dusk: the sun just gone, only the highest clouds still lit]        its average light goes into surfaces.json, as for the photographed skies"""
import json, os, sys
import numpy as np
DUSK = sys.argv[-1] == 'dusk'; NAME, HIGH, W, H = *(('dusk_sky', -2.1) if DUSK else ('evening_sky', 9.)), 4096, 2048; SUN_U = .5  # the sun stands `HIGH` degrees up, in the middle of the picture
rng = np.random.default_rng(12); R0, RT = 6360e3, 6460e3; BR = np.array([5.802, 13.558, 33.1]) * 1e-6; BM = 3.996e-6 * 2.3; BO = np.array([.650, 1.881, .085]) * 1e-6; LIGHT = np.array([1., .98, .95]) * 20.
sun = np.array([np.cos(np.radians(HIGH)), 0., np.sin(np.radians(HIGH))])

def dens(h): return np.exp(-h / 8000.), np.exp(-h / 1200.), np.clip(1 - np.abs(h - 25e3) / 15e3, 0, None)
def out(p, d, r):
    """How far to the edge of a ball of radius r."""
    b = (p * d).sum(-1); return -b + np.sqrt(np.maximum(b * b - (p * p).sum(-1) + r * r, 0))
def through(p, d, n=72 if DUSK else 24):
    """What is left of sunlight that comes through the air to p from the way d."""
    L = out(p, d, RT); t = np.zeros(p.shape[:-1] + (3,)); shade = np.ones(p.shape[:-1])
    for k in range(n): q = p + d * (L * (k + .5) / n)[..., None]; h = np.sqrt((q * q).sum(-1)) - R0; shade *= 1 / (1 + np.exp(-(h + 200) / 200.).clip(0, 1e6)); a, m, o = dens(np.maximum(h, 0)); t += (a[..., None] * BR + (m * BM * 1.11)[..., None] + o[..., None] * BO) * (L / n)[..., None]
    return np.exp(-t) * shade[..., None]
def air(d, n=40):
    """The light that comes from the way d, and what the air leaves of what is behind it."""
    p0 = np.array([0, 0, R0 + 60.]); p0 = np.broadcast_to(p0, d.shape); L = out(p0, d, RT); b = (p0 * d).sum(-1); g = b * b - (p0 * p0).sum(-1) + R0 * R0; hit = (g > 0) & (b < 0); L = np.where(hit, -b - np.sqrt(np.maximum(g, 0)), L)
    mu = (d * sun).sum(-1); pr = 3 / (16 * np.pi) * (1 + mu * mu); G = .76; pm = 3 / (8 * np.pi) * ((1 - G * G) * (1 + mu * mu)) / ((2 + G * G) * (1 + G * G - 2 * G * mu) ** 1.5); got = np.zeros(d.shape); left = np.ones(d.shape); at = 0.
    for k in range(n):
        e = ((k + 1) / n) ** 2.2; ds = (e - at) * L; q = p0 + d * ((at + e) / 2 * L)[..., None]; at = e; h = np.maximum(np.sqrt((q * q).sum(-1)) - R0, 0); a, m, o = dens(h); s = through(q, np.broadcast_to(sun, q.shape), 72 if DUSK else 14); up = through(q, np.broadcast_to([0, 0, 1.], q.shape), 6)
        ray, mie = a[..., None] * BR, (m * BM)[..., None]; ext = ray + mie * 1.11 + o[..., None] * BO; many = LIGHT * .22 * np.array([.30, .62, 1.15] if DUSK else [.62, .78, 1.]) * up * max(np.sin(np.radians(HIGH)), .010) / (4 * np.pi) * 2.2  # light that has been thrown about more than once
        put = LIGHT * s * (ray * pr[..., None] + mie * pm[..., None]) + many * (ray + mie); step = np.exp(-ext * ds[..., None]); got += left * put * (1 - step) / np.maximum(ext, 1e-12); left = left * step
    return got, left

def noise(x, y, seed):
    """Smooth hills between -1 and 1."""
    r = np.random.default_rng(seed); g = r.uniform(0, 2 * np.pi, (256, 256)); gx, gy = np.cos(g).astype(np.float32), np.sin(g).astype(np.float32); i, j = np.floor(x), np.floor(y); u, v = (x - i).astype(np.float32), (y - j).astype(np.float32); i, j = i.astype(np.int64), j.astype(np.int64); a, b = u * u * u * (u * (u * 6 - 15) + 10), v * v * v * (v * (v * 6 - 15) + 10)
    c = lambda di, dj: gx[(j + dj) & 255, (i + di) & 255] * (u - di) + gy[(j + dj) & 255, (i + di) & 255] * (v - dj); return 1.5 * ((c(0, 0) * (1 - a) + c(1, 0) * a) * (1 - b) + (c(0, 1) * (1 - a) + c(1, 1) * a) * b)
def heap(x, y, seed, n, lose=.5, more=2.03):
    s, a, w = 0, 1., 0
    for k in range(n): s = s + a * noise(x, y, seed + k); w += a; a *= lose; x, y = (x * .8 - y * .6) * more, (x * .6 + y * .8) * more
    return s / w
ease = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))

if __name__ == '__main__':
    from scipy.ndimage import zoom
    OUT = sys.argv[1]; m = 160; el = np.radians(np.linspace(0, 1, m) ** 2 * 91.5 - 1.5); az = np.radians(np.linspace(0, 180, 97)); E, A = np.meshgrid(el, az, indexing='ij'); got, left = air(np.stack([np.cos(E) * np.cos(A), np.cos(E) * np.sin(A), np.sin(E)], -1))
    ys = np.pi / 2 - (np.arange(H) + .5) / H * np.pi; xs = ((np.arange(W) + .5) / W - SUN_U) * 2 * np.pi; r = np.sqrt(np.clip((np.degrees(np.maximum(ys, np.radians(-1.5))) + 1.5) / 91.5, 0, 1)) * (m - 1); c = np.abs((xs + np.pi) % (2 * np.pi) - np.pi) / np.pi * 96
    from scipy.ndimage import map_coordinates; RR, CC = np.meshgrid(r, c, indexing='ij'); full = lambda f: np.stack([map_coordinates(f[..., k], [RR, CC], order=1, mode='nearest') for k in range(3)], -1).astype(np.float32); sky, clear = full(got), full(left)
    n = H // 2; e = ys[:n, None]; d = np.stack([np.cos(e) * np.cos(xs), np.cos(e) * np.sin(xs), np.broadcast_to(np.sin(e), (n, W))], -1).astype(np.float32); mu = (d * sun).sum(-1); top = sky[:n]
    def layer(high): z = d[..., 2]; L = -R0 * z + np.sqrt(R0 * R0 * z * z + 2 * R0 * high + high * high); return d[..., 0] * L, d[..., 1] * L, L
    # Ice clouds nine kilometres up: combed by the wind into threads, thick in some places and gone in others.
    x, y, L = layer(9000.); c0, s0 = np.cos(.62), np.sin(.62); u, v = (x * c0 + y * s0) / 1000, (-x * s0 + y * c0) / 1000; wx, wy = heap(u / 26, v / 26, 5, 4), heap(u / 26 + 9, v / 26 - 4, 25, 4); body = heap(u / 44 + wx * .5, v / 30 + wy * .5, 45, 4); thread = heap(u / 30 + wx * .9, v / 3.4 + wy * 2.1, 65, 7, .56); fine = heap(u / 7 + wx, v / .8 + wy * 5, 85, 5, .6)
    ice = ease(.0, .46, body + .06) * ease(-.22, .60, thread * 1.2 + .30 * fine); ice = (ice * (.75 + .5 * fine)).clip(0, 1); lit = LIGHT * through(np.array([[0, 0, R0 + 9000.]]), sun[None])[0]; g = .72; phase = .55 * (1 - g * g) / (1 + g * g - 2 * g * mu) ** 1.5 / (4 * np.pi) + .45 / (4 * np.pi) * 1.6
    thick = 1 - np.exp(-1.15 * ice * np.minimum(1 / np.maximum(d[..., 2], .12), 3.2)); far = clear[:n] ** (.85) ; top = top * (1 - thick[..., None]) + thick[..., None] * (lit * phase[..., None] * (.62 if DUSK else 1.55) * far + top * .72)
    # Heaped banks low over the horizon, their sunny sides bright and their undersides blue.
    x, y, L = layer(2600.); u, v = x / 1000, y / 1000; k = lambda u, v: heap(u / 9 + .35 * heap(u / 21, v / 21, 105, 3), v / 6.5, 125, 7, .53) + .55 * heap(u / 60, v / 60, 145, 2); a = k(u, v); b = k(u + .9 * sun[0], v); see = ease(18, 55, L / 1000) * ease(260, 120, L / 1000); bank = ease(.13, .40, a) * see; shine = np.clip(.52 + (a - b) * 1.9, .1, 1.25); lit2 = LIGHT * through(np.array([[0, 0, R0 + 2600.]]), sun[None])[0]
    shade = top.mean((0, 1)) * .75; col = (lit2 * .105 * shine[..., None] * (1 + 1.6 * np.clip(mu, 0, 1)[..., None] ** 8) + shade * .55); hid = np.exp(-L / 95e3)[..., None]; col = col * hid + sky[:n] * (1 - hid); top = top * (1 - .93 * bank[..., None]) + .93 * bank[..., None] * col
    sky[:n] = top; line = sky[n - 3:n - 1].mean(0); line = np.stack([np.convolve(np.r_[line[-60:, i], line[:, i], line[:60, i]], np.ones(121) / 121, 'valid') for i in range(3)], -1); down = np.exp(np.degrees(ys[n:, None, None]) / 5.); sky[n:] = line * down * (np.array([.10, .16, .3]) if DUSK else 1) + (sky[:n].mean((0, 1)) if DUSK else line.mean(0)) * np.array([.09, .11, .13] if DUSK else [.20, .165, .13]) * (1 - down)  # below the horizon: haze, then dry land
    if DUSK: high = ease(3, 40, np.degrees(ys[:n]))[:, None, None]; t = thick[..., None]; sky[:n] *= ((1 - high) * np.array([.92, 1.24, 1.0]) + high * ((1 - t) * np.array([.36, 1.22, 1.45]) + t * np.array([.74, 1.18, 1.05]))).astype(np.float32); sky[n:] *= np.array([.60, 1.05, 1.], np.float32)  # as the eye sees it after a few minutes: deep blue overhead, rose and gold only where the sun went and on the clouds
    w = np.sin(ys[:n]) * np.cos(ys[:n]); mean = (sky[:n].mean((1, 2)) * w).sum() / w.sum(); sky /= mean; knee = 3.; peak = sky.max(-1, keepdims=True); sky *= np.where(peak > knee, (knee + 4.5 * (1 - np.exp(-(peak - knee) / 14.))) / np.maximum(peak, 1e-6), 1)  # the glow round the sun, held back as a camera's filter would
    ang = np.degrees(np.arccos(np.clip(mu, -1, 1))); sky[:n] += (np.array([1., .80, .52]) * (not DUSK) * (38 * ease(.42, .24, ang) + 5. * np.exp(-ang / .7) + .8 * np.exp(-ang / 3.))[..., None] * (1 - .6 * thick[..., None])).astype(np.float32)
    top8 = sky.max(-1).clip(1e-9); ex = np.ceil(np.log2(top8)).astype(int); px = np.empty((H, W, 4), np.uint8); px[..., :3] = (sky / np.exp2(ex)[..., None] * 255.99).clip(0, 255); px[..., 3] = ex + 128
    rows = []  # each colour of each row apart, in short unpacked runs, as every reader knows it
    for q in px: rows.append(bytes([2, 2, W >> 8, W & 255])); [rows.append(b''.join(bytes([128]) + q[s:s + 128, i].tobytes() for s in range(0, W, 128))) for i in range(4)]
    open(f'{OUT}/{NAME}.hdr', 'wb').write(b'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %d +X %d\n' % (H, W) + b''.join(rows)); f = f'{OUT}/surfaces.json'; info = json.load(open(f)); info[NAME] = dict(mean=1.); json.dump(info, open(f, 'w'), indent=1); print(NAME, 'top', top[0].mean(0) / mean, 'horizon by the sun', sky[n - 20, W // 2], 'behind', sky[n - 20, 0])
    if len(sys.argv) > 2: from PIL import Image; q = sky[::2, ::2] * .42; q = q * (2.51 * q + .03) / (q * (2.43 * q + .59) + .14); Image.fromarray((q.clip(0, 1) ** (1 / 2.2) * 255).astype(np.uint8)).save(sys.argv[2], quality=90)
