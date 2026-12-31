"""Works out what the casino's things are made of: walnut, leather, marble, limestone, cloth. No photographs: noise with its own grain, and every picture goes on without a seam.
    python tools/unreal/casino_surfaces.py unreal/Import/Casino          (numpy and pillow; about ten seconds)
Writes T_Ca<name>_C.png, the colour, and T_Ca<name>_M.png: slope across and down as Unreal has them, roughness, and how much light the hollows get."""
import os, sys, numpy as np
from PIL import Image
OUT = sys.argv[1]; os.makedirs(OUT, exist_ok=True); N = 1024; fx, fy = np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N); yy, xx = np.mgrid[0:N, 0:N] / N
def noise(seed, across, along=None, rough=1.6):
    """Soft noise with about so many waves over the picture each way, finer ones ever weaker; -1 to 1 or so."""
    along = along or across; r = np.random.default_rng(seed); q = np.hypot(fx / across, fy / along); w = np.where(q > 0, np.minimum(1, np.maximum(q, 1e-9) ** -rough) * np.minimum(1, q * q), 0) * (np.hypot(fx, fy) < N * .46); a = np.fft.ifft2(np.fft.fft2(r.normal(size=(N, N))) * w).real; return a / a.std() / 2.2
def look(a, x, y): i, j = np.floor(x * N).astype(int) % N, np.floor(y * N).astype(int) % N; return a[j, i]
S = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1)); mix = lambda a, b, t: np.asarray(a) * (1 - t[..., None]) + np.asarray(b) * t[..., None]
def save(name, color, high, rough, metres, deep=1.):
    """high: millimetres. color: as light, 0 to 1. metres: across the picture."""
    k = N / (metres * 1000) * deep; sx, sy = (np.roll(high, -1, 1) - np.roll(high, 1, 1)) * k / 2, (np.roll(high, -1, 0) - np.roll(high, 1, 0)) * k / 2; l = np.sqrt(sx * sx + sy * sy + 1); soft = sum(np.roll(high, (a, b), (0, 1)) for a in (-6, 0, 6) for b in (-6, 0, 6)) / 9; shade = np.clip(1 + (high - soft) * k * .22, .35, 1)
    M = np.stack([.5 - sx / l / 2, .5 - sy / l / 2, np.clip(np.broadcast_to(rough, (N, N)), 0, 1), shade], -1); Image.fromarray((np.clip(M, 0, 1) * 255 + .5).astype('u1'), 'RGBA').save(f'{OUT}/T_Ca{name}_M.png')
    if color is not None: c = np.clip(color, 0, 1); c = np.where(c < .0031, c * 12.92, 1.055 * np.maximum(c, 1e-6) ** (1 / 2.4) - .055); Image.fromarray((c * 255 + .5).astype('u1'), 'RGB').save(f'{OUT}/T_Ca{name}_C.png')

# walnut, .6 m across the grain and 2.4 m along it: cathedral arches where the saw cut the rings, fine dark pores, a shimmer that lies across
bend = noise(1, 1.6, .9, 2.2); u = xx + bend * .085 + noise(2, 6, 1.2) * .010; ring = np.sin(2 * np.pi * (4 * u + 2.2 * noise(3, 1.3, .7, 2.4))); fine = np.sin(2 * np.pi * (17 * u + 1.4 * bend)); pore = S(.62, 1.15, noise(4, 260, 9, .6)); long_ = noise(5, 90, 1.6, .9); fig = noise(6, 5, 14, 1.8)
t = np.clip(.50 + .22 * ring + .09 * fine + .16 * long_ + .10 * fig + .16 * noise(7, 1.2, .6, 2.), 0, 1); c = np.where((t < .5)[..., None], mix((.040, .0165, .0078), (.112, .050, .022), t * 2), mix((.112, .050, .022), (.225, .112, .052), t * 2 - 1)); save('Walnut', c * (1 - .55 * pore[..., None]), -.05 * pore + .012 * long_, .34 + .20 * pore + .05 * fig, .6, .8)
# leather, .16 m: pebbles of every size with creases between them, and a few long folds
g = np.random.default_rng(8); from_ = g.random((2600, 2)); d1 = np.full((N, N), 9.); d2 = d1.copy()
for px, py in from_:  # the two closest of many points
    R = 44; i0, j0 = int(px * N), int(py * N); I, J = np.arange(i0 - R, i0 + R) % N, np.arange(j0 - R, j0 + R) % N; dd = np.hypot((np.arange(i0 - R, i0 + R) / N - px)[None], (np.arange(j0 - R, j0 + R) / N - py)[:, None]) * N; ix = np.ix_(J, I); a, b = d1[ix] * 1., d2[ix]; a_ = np.where(a > 8.99, 99, a) if False else a; new1 = np.minimum(np.where(a == 9., 99, a), dd); new2 = np.where(dd < np.where(a == 9., 99, a), np.where(a == 9., 99, a), np.minimum(np.where(b == 9., 99, b), dd)); d1[ix] = np.where(new1 == 9., 9.001, new1); d2[ix] = np.where(new2 == 9., 9.001, new2)
gap = S(0, 5.5, d2 - d1 + noise(9, 90) * 1.2); fold = S(.05, 0, np.abs(noise(10, 2.4, 3.4, 2.4))) * S(.2, .9, noise(11, 2)); save('Leather', np.clip(.86 + .10 * noise(12, 5)[..., None] - .13 * (1 - gap)[..., None] - .10 * fold[..., None], 0, 1) * np.ones(3), .05 * gap + .012 * noise(13, 160) - .07 * fold, .40 + .12 * (1 - gap) + .06 * noise(14, 7), .16)
# marble: black with white veins, 1.6 m; cream with soft brown clouds, 1.6 m
def veins(seed, k, thin): w = noise(seed, k, k, 2.9) + .10 * noise(seed + 1, 9, 9, 2.4) + .012 * noise(seed + 3, 60); return S(thin, 0, np.abs(w)) * S(-.5, .8, noise(seed + 2, 3))
v = np.clip(veins(20, 1.5, .030) + .55 * veins(24, 2.6, .014) + .30 * veins(28, 4.5, .010), 0, 1); base = mix((.0085, .0085, .010), (.022, .022, .025), S(-1, 1, noise(33, 3))); save('MarbleDark', mix(base, base, v * 0) * (1 - v[..., None]) + np.array((.55, .53, .49)) * v[..., None], noise(34, 40) * .002, .07 + .03 * noise(35, 6), 1.6)
v = np.clip(.75 * veins(40, 1.6, .045) + .5 * veins(44, 3.2, .02), 0, 1); base = mix((.50, .42, .32), (.68, .60, .49), S(-1.1, 1.1, noise(50, 2.4) + .3 * noise(51, 22))); save('MarbleLight', base * (1 - .62 * v[..., None] * np.array((.7, .9, 1.1))), noise(52, 40) * .002, .09 + .03 * noise(53, 6), 1.6)
# limestone in slabs of 1.2 by .6 m, two across and four up, 2.4 m: each its own shade, small holes, thin joints
sx_, sy_ = np.floor(xx * 2 + .5 * (np.floor(yy * 4) % 2)) % 2, np.floor(yy * 4); jx, jy = ((xx * 2 + .5 * (sy_ % 2)) % 1), (yy * 4) % 1; edge = np.minimum(np.minimum(jx, 1 - jx) * 1200, np.minimum(jy, 1 - jy) * 600); own = np.random.default_rng(60).random((4, 2))[sy_.astype(int), sx_.astype(int)]; joint = S(5, 2.5, edge); hole = S(.95, 1.5, noise(61, 95, 60, .8)); strat = noise(62, 3, 17, 1.7)
c = np.array((.53, .465, .375)) * (.88 + .16 * own + .07 * strat + .05 * noise(63, 60))[..., None]; save('Stone', c * (1 - .45 * hole - .62 * joint)[..., None], -1.3 * joint * 1.6 - .55 * hole + .10 * noise(64, 120), .74 + .1 * hole, 2.4)
# plaster, 1.5 m, trowelled smooth; cloth, .06 m: threads over and under one another
save('Plaster', None, noise(70, 9, 9, 1.8) * .22 + noise(71, 130) * .05, .72 + .05 * noise(72, 8), 1.5)
q = 24; a, b = xx * q * 2 * np.pi, yy * q * 2 * np.pi; over = np.where(np.sin(a / 2 * 2) * np.sin(b) > 0, 1., .0); weave = np.abs(np.sin(a)) * over + np.abs(np.sin(b)) * (1 - over); save('Cloth', None, .09 * weave + .05 * noise(80, 170, 170, .7), .93, .06, .8)
tuft = np.abs(np.sin(a / 2)) * np.abs(np.sin(b / 2)); save('Pile', None, 1.0 * tuft + .55 * noise(81, 120, 120, .7), .97, .22, .7)
print('made of', len(os.listdir(OUT)), 'pictures')
