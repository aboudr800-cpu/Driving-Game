"""Quick pictures of surfaces without a browser: rays through a pinhole camera, shaded from each point's own normal. Meant for one question only, whether a surface is
fair: `zebra` draws the reflection of black and white bands (as lab.js does), `gloss` a dark lacquer under the soft boxes of the lab's studio."""
import numpy as np
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


class View:
    def __init__(self, meshes): # (P, N, I, color or None) each; a color of its own turns the bands off for that part
        from embreex import rtcore_scene; from embreex.mesh_construction import TriangleMesh; self.P, self.N, self.I, self.C, n = [], [], [], [], 0
        for P, N, I, c in meshes: self.P.append(P); self.N.append(N); self.I.append(I + n); n += len(P); self.C.append(np.tile(np.array([-1., 0, 0] if c is None else c), (len(I), 1)))
        self.P, self.N, self.I, self.C = (np.concatenate(x) for x in (self.P, self.N, self.I, self.C)); self.scene = rtcore_scene.EmbreeScene(); TriangleMesh(self.scene, self.P[self.I].astype(np.float32))
    def shoot(self, at, to, fov=30, w=1200, h=675, mode='zebra', bands=9., grid=2):
        at, to = np.array(at, float), np.array(to, float); f = unit(to - at); r = unit(np.cross(f, [0, 1., 0])); u = np.cross(r, f); k = np.tan(np.radians(fov) / 2); W, H = w * grid, h * grid; x, y = np.meshgrid((np.arange(W) + .5) / W * 2 - 1, 1 - (np.arange(H) + .5) / H * 2)
        d = unit(f + x.reshape(-1, 1) * r * k * w / h + y.reshape(-1, 1) * u * k); hit = self.scene.run(np.tile(at, (len(d), 1)).astype(np.float32), d.astype(np.float32), output=True); t = hit['primID']; ok = t >= 0; a, b = hit['u'][:, None], hit['v'][:, None]; i = self.I[np.maximum(t, 0)]; n = unit(self.N[i[:, 0]] * (1 - a - b) + self.N[i[:, 1]] * a + self.N[i[:, 2]] * b); c = -(n * d).sum(1); n = np.where(c[:, None] < 0, -n, n); m = unit(d + 2 * abs(c)[:, None] * n)
        if mode == 'zebra': s = np.arctan2(m[:, 1], np.hypot(m[:, 0], m[:, 2])) * bands / (np.pi / 2); v = np.where((s % 1) > .5, .93, .04) * (.75 + .25 * abs(c)); v = np.repeat(v[:, None], 3, 1)
        elif mode == 'clay': v = np.repeat((.25 + .6 * np.clip(n @ unit(np.array([-.5, .8, -.4])), 0, 1))[:, None], 3, 1)
        else: v = (.03 + self.room(m) * (.05 + .95 * (1 - np.clip(abs(c), 0, 1)) ** 5 + .12)[:, None] + np.array([.03, .035, .045]) * np.clip(n[:, 1:2] * .5 + .5, 0, 1)); v = v ** (1 / 2.2)
        own = self.C[np.maximum(t, 0)]; v = np.where(own[:, :1] >= 0, own * (.35 + .65 * abs(c)[:, None]), v); v = np.where(ok[:, None], v, [.16, .17, .19]); return (np.clip(v, 0, 1).reshape(h, grid, w, grid, 3).mean((1, 3)) * 255).astype(np.uint8)
    @staticmethod
    def room(n):
        def box(c, up, s): c = unit(np.array(c, float)); f = n @ c; a = unit(np.cross(up, c)); b = np.cross(c, a); g = np.maximum(f, 1e-6); e = lambda v, s: np.clip((s - abs(v)) / (s * .18), 0, 1); return np.where(f > 0, e(n @ a / g, s[0]) * e(n @ b / g, s[1]), 0)
        v = .05 + .12 * np.clip((n[:, 1] + .2) / 1.1, 0, 1); v = v + 4.6 * box((-.55, 1, 0), (0, 0, 1.), (.5, 1.15)) + 3.5 * box((-1, .42, 0), (0, 1., 0), (1.1, .13)) + 3.4 * box((-.55, .3, -1), (0, 1., 0), (.5, .16)) + 3 * box((-.55, .3, 1), (0, 1., 0), (.5, .16)) + 2.3 * box((1, .5, 0), (0, 1., 0), (.9, .2)); return np.repeat(v[:, None], 3, 1)


VIEWS = dict(f34=((-3.6, 1.5, -4.6), (0, .55, -.3), 29), r34=((-3.6, 1.55, 4.7), (0, .6, .3), 29), side=((-8.4, .62, 0), (0, .72, .04), 23), front=((0, .8, -7), (0, .6, 0), 20), rear=((0, .8, 7), (0, .62, 0), 20), fa=((-2.3, .75, -2.3), (-.95, .5, -1.4), 28), ra=((-2.3, .75, 2.5), (-.95, .5, 1.4), 28), tail=((-1.6, 1.3, 4.), (-.3, .6, 2.), 28),
             diff=((-.9, .3, 4.6), (-.1, .35, 2.2), 26), nose=((-1.9, .6, -4.2), (-.4, .45, -2), 27), vent=((-2.2, .7, -.2), (-.95, .45, -1.), 24), top=((-1.4, 1.7, -2.6), (-.85, .75, -1.3), 30), along=((-1.75, .95, -3.9), (-.95, .6, 0), 30), alongr=((-1.75, 1., 4.), (-.95, .6, .2), 30), door=((-3.4, .9, .1), (-.9, .62, .1), 30), hood=((-2.2, 2.2, -3.4), (0, .85, -1.4), 30), deck=((-1.9, 1.9, 3.6), (0, 1., 2.1), 32), skirt=((-2.4, .5, .1), (-.95, .25, .75), 30))


def sheet(pics, cols=2):
    from PIL import Image; h, w = pics[0].shape[:2]; rows = (len(pics) + cols - 1) // cols; o = np.zeros((rows * h, cols * w, 3), np.uint8)
    for i, p in enumerate(pics): o[i // cols * h:(i // cols + 1) * h, i % cols * w:(i % cols + 1) * w] = p
    return Image.fromarray(o)
