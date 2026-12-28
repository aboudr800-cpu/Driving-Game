"""The forest map's land with its roads cut into it, as used by the pictures (unreal/map_view.py) and by the driving map (forest_ride.py)."""
import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
MAP = SIZE = H = CELL = roads = None
def load(folder):
    """Reads land.npz and roads.npz from the work folder. Call it before anything else."""
    global MAP, SIZE, H, CELL, roads, line, near_road, some, near_some, decks, near_deck, gx, gz, STEEP
    MAP = folder; SIZE = 12288.; H = np.load(MAP + '/land.npz')['h'].astype('f'); CELL = SIZE / len(H)
    roads = dict(np.load(MAP + '/roads.npz')); line = np.concatenate(list(roads.values())); line = line[line[:, 3] == 0]; near_road = cKDTree(line[:, :2]); some = line[::6]; near_some = cKDTree(some[:, :2]); decks = np.concatenate(list(roads.values())); decks = decks[decks[:, 3] > 0]; near_deck = cKDTree(decks[:, :2]) if len(decks) else None
    gz, gx = np.gradient(nd.gaussian_filter(H, 2.), CELL); STEEP = np.hypot(gx, gz)

pick = lambda g, x, z, order=1: nd.map_coordinates(g, [(z + SIZE / 2) / CELL - .5, (x + SIZE / 2) / CELL - .5], order=order, mode='nearest'); smooth = lambda v: v * v * (3 - 2 * v); step = lambda a, b, v: smooth(np.clip((v - a) / (b - a), 0, 1))
def noise(x, z, size, seed, octaves=4):
    out, amp = 0, 1; g = np.random.default_rng(seed).random((256, 256)).astype('f')
    for o in range(octaves): out = out + amp * (nd.map_coordinates(g, [(z / size + 31.7 * o) % 256, (x / size + 17.3 * o) % 256], order=1, mode='grid-wrap') - .5); amp *= .5; size /= 2.03
    return out * 1.6

def crags(x, z):  # broken faces, ledges and gullies where the slope is too steep to hold soil
    s = step(.62, 1.1, pick(STEEP, x, z)); w = 26 * noise(x, z, 150, 13); out = 0
    for size, tall, seed in ((210, 52, 18), (74, 30, 14), (31, 12, 15), (12, 4.2, 16), (4.6, 1.3, 17)): out = out + tall * (.55 - 1.9 * np.abs(noise(x + w, z - w, size, seed, 2)))
    return s * out
def ground(x, z, r):
    h = pick(H, x, z); h = h + crags(x, z); fine = np.clip(1 - r / 1500, 0, 1); h = h + fine * step(1, 5, h) * (noise(x, z, 5., 9) * .9 + noise(x, z, 1.1, 10) * .22); d, i = near_road.query(np.stack([x, z], -1), workers=-1, distance_upper_bound=140); on = np.isfinite(d); g = h.copy(); q = line[np.minimum(i, len(line) - 1), 2]
    # Every stretch within reach has its say, the nearest the last word, so that the land between two legs of a hairpin suits both.
    fall, rise = lambda e: -.12 - .75 * e - (e / 22) ** 4, lambda e: -.12 + 1.15 * e + (e / 22) ** 4; e = np.clip(d - 5.6 - .006 * r, 0, None)
    j = np.nonzero(d < 75)[0]
    if len(j):
        D_, I = near_some.query(np.stack([x, z], -1)[j], k=20, workers=-1, distance_upper_bound=95); w = np.isfinite(D_); E = np.clip(D_ - 5.6 - .006 * r[j, None], 0, None); Q = some[np.minimum(I, len(some) - 1), 2]; a = np.where(w, Q + fall(E), -1e9).max(1); b = np.where(w, Q + rise(E), 1e9).min(1); mid = (a + b) / 2; g[j] = np.clip(h[j], np.where(a > b, mid, a), np.where(a > b, mid, b))
    g[on] = np.clip(g[on], q[on] + fall(e[on]), q[on] + rise(e[on])); d = np.where(on, d, 1e3)
    if near_deck is not None:  # a bridge: room beneath it and beside it, and no trees up through it
        u, i = near_deck.query(np.stack([x, z], -1), workers=-1, distance_upper_bound=60); v = np.isfinite(u); e = np.clip(u[v] - 6, 0, None); g[v] = np.minimum(g[v], decks[i[v], 2] - 2.1 + 1.15 * e + (e / 22) ** 4); d = np.minimum(d, np.minimum(u, 1e3) + 2)
    return g, d
