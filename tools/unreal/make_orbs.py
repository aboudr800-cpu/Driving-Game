"""The paint samples on the menu's cards: a ball in each of the twelve finishes, lit in the same studio as the cars' photographs. Two pictures each: T_Orb_<n>, which takes the paint's colour, and T_Shine_<n>, the varnish over it.
    python tools/unreal/make_orbs.py tools/unreal/pictures        (needs numpy and pillow)"""
import sys, numpy as np
from PIL import Image
FINISH = [(0., .35, 1.), (.62, .34, 1.), (.35, .24, 1.), (.35, .44, .22), (.1, .66, 0.), (1., .05, 1.), (.3, .36, 1.), (.3, .3, 1.), (1., .36, .15), (.92, .24, 1.), (.82, .26, 1.), (.8, .28, 1.)]; N, K = 320, 220; rng = np.random.default_rng(2)  # metal, roughness, varnish: Coats in UI/Menu.cpp
y, x = np.mgrid[0:N, 0:N]; X, Y = (x + .5) / N * 2.08 - 1.04, 1.04 - (y + .5) / N * 2.08; r2 = X * X + Y * Y; inside = r2 < 1; n = np.stack([X, Y, np.sqrt(np.clip(1 - r2, 0, 1))], -1)[inside]; view = np.array([0, 0, 1.])
def studio(d):  # a broad light above, a long strip to the left, a tall one to the right, a glow along the floor
    a, h = np.degrees(np.arctan2(d[..., 0], d[..., 2])), d[..., 1]; box = lambda h0, h1, a0, a1, s, e=.05: s * np.clip((h - h0) / e, 0, 1) * np.clip((h1 - h) / e, 0, 1) * np.clip((a - a0) / 6, 0, 1) * np.clip((a1 - a) / 6, 0, 1)
    return .035 + .10 * np.clip(h, 0, 1) + np.clip((h - .72) / .1, 0, 1) * 2.6 + box(-.05, .62, -100, -52, 3.4) + box(.05, .5, 60, 96, 4.4) + box(-.5, -.2, -170, 170, .16, .2) + box(.1, .6, 150, 181, 1.5) + box(.1, .6, -181, -150, 1.5)
def lobe(rough):  # what is mirrored, spread out by the roughness
    a = max(rough * rough, .002); out = np.zeros(len(n))
    for _ in range(K if rough > .05 else 24):
        u, p = rng.random(len(n)), rng.random(len(n)) * 2 * np.pi; c = np.sqrt((1 - u) / (1 + (a * a - 1) * u)); s = np.sqrt(1 - c * c); t = np.cross(np.array([0, 1., .001]), n); t /= np.linalg.norm(t, axis=1, keepdims=True); b = np.cross(n, t); h = t * (s * np.cos(p))[:, None] + b * (s * np.sin(p))[:, None] + n * c[:, None]; d = h * (2 * h[:, 2])[:, None] - view; out += studio(d) * ((d * n).sum(1) > 0)
    return out / (K if rough > .05 else 24)
def soft():
    out = np.zeros(len(n))
    for _ in range(K): z, p = 1 - 2 * rng.random(len(n)), rng.random(len(n)) * 2 * np.pi; s = np.sqrt(1 - z * z); d = n + np.stack([s * np.cos(p), z, s * np.sin(p)], -1); out += studio(d / np.linalg.norm(d, axis=1, keepdims=True))
    return out / K
tone = lambda v: np.clip(v * (2.51 * v + .03) / (v * (2.43 * v + .59) + .14), 0, 1) ** (1 / 2.2); diffuse, mirror = soft(), lobe(.03); fres = .045 + .955 * (1 - n[:, 2]) ** 5; edge = np.clip((1 - np.sqrt(r2)) * N / 2.08 + .5, 0, 1)[inside]; flat = np.clip(.35 + .65 * n[:, 1] * .5 + .5, 0, 1)
lon, lat = np.arctan2(n[:, 0], n[:, 2]), np.arcsin(np.clip(n[:, 1], -1, 1)); edge_ = 1 - n[:, 2]
def noise(a, b, seed=0): q = np.sin(a * 127.1 + b * 311.7 + seed * 74.7) * 43758.5453; return q - np.floor(q)
def twill():  # two threads over, two under
    q = np.stack([lon, lat], 1) / .082; i = np.floor(q); f = q - i - .5; s = (i[:, 0] + i[:, 1]) % 4; over = s < 2; side = np.where(over, f[:, 0], f[:, 1]); along = (np.where(over, s + f[:, 1], s - 2 + f[:, 0]) + .5) * .5 - .5; gap = np.clip((.5 - abs(side)) / .12, 0, 1) * np.clip((.5 - abs(along)) / .14, 0, 1); return np.where(over, 1.25, .55) * (.4 + .6 * gap)
def forged():
    best, tone_ = np.full(len(n), 9.), np.zeros(len(n))
    for k, size in enumerate((.30, .19)):
        q = np.stack([lon, lat], 1) / size + k * 7.3; i = np.floor(q)
        for y_ in (-1, 0, 1):
            for x_ in (-1, 0, 1): g = i + [x_, y_]; h = noise(g[:, 0], g[:, 1], k); t = h * 6.2832; d = q - g - np.stack([h, noise(g[:, 0], g[:, 1], 5)], 1); a, b = (d[:, 0] * np.cos(t) + d[:, 1] * np.sin(t)) * .65, (d[:, 1] * np.cos(t) - d[:, 0] * np.sin(t)) * 1.5; l = np.maximum(abs(a), abs(b)) + h * .3; m = l < best; best[m] = l[m]; tone_[m] = noise(g[:, 0], g[:, 1], 17)[m]
    return .35 + 1.1 * tone_ * tone_
PATTERN = {6: twill, 7: forged, 8: lambda: .78 + .44 * (noise(np.zeros(len(n)), np.floor(lat * 150)) * .6 + noise(np.zeros(len(n)), np.floor(lat * 47), 3) * .4), 9: lambda: 1.25 - .95 * edge_ ** 1.2, 10: lambda: 1.1 - .5 * edge_, 11: lambda: .8 + 1.5 * (noise(np.floor(lon * 60), np.floor(lat * 60)) > .86) * noise(np.floor(lon * 60), np.floor(lat * 60), 2)}
def shifted(k): h = (edge_ * 1.5 + .55) % 1; return np.clip(np.abs((h[:, None] * 6 + np.array([0, 4, 2])) % 6 - 3) - 1, 0, 1)  # colour that turns with the angle, for the varnish of number 10
for i, (metal, rough, coat) in enumerate(FINISH):
    body = diffuse * (1 - metal) * 1.15 + lobe(rough) * metal * 1.05; body = body * PATTERN[i]() if i in PATTERN else body; out = np.zeros((N, N, 4)); out[inside] = np.stack([tone(body)] * 3 + [edge], -1); Image.fromarray((out * 255 + .5).astype('u1'), 'RGBA').save(f'{sys.argv[1]}/T_Orb_{i}.png')
    shine = tone(mirror * fres * coat * 1.5 + lobe(max(rough, .3)) * .045 * (1 - coat) * 1.2); out[inside] = np.concatenate([1 - (1 - shifted(i)) * .6 * (1 - np.clip(shine, 0, 1))[:, None] if i == 10 else np.ones((len(n), 3)), (np.clip(shine + (.42 * edge_ ** .8 if i == 10 else 0), 0, 1) * edge)[:, None]], 1); Image.fromarray((out * 255 + .5).astype('u1'), 'RGBA').save(f'{sys.argv[1]}/T_Shine_{i}.png')
