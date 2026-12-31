"""What several of the big map's scripts must agree on: where the highway runs level (past its rest areas, the casino and the street of the towers: a place in kilometres, and from and to how many metres along it), and where the city and the neighborhoods stand, for which the land is made even."""
import numpy as np
LEVEL = {'Bayside': (21.88, 13.46, -130, 240), 'Race Park': (31.61, 11.03, -120, 120), 'West Hills': (15.14, 10.61, -120, 120), 'Lakeside': (31.05, 3.82, -120, 120), 'Mountain View': (20.21, 6.9, -120, 120), 'Tower Street': (20.25, 11.72, -320, 320)}
WEST = [(14.2, 12.4), (15.4, 10.0), (18.4, 8.6), (20.9, 8.6), (21.6, 12), (22.4, 14), (21.4, 16.2), (18.3, 15.9), (16, 14.4)]
EAST = [(23.4, 8.8), (26.2, 9.4), (27.2, 11.4), (28.9, 13.4), (28.4, 16), (25.4, 15.8), (23.8, 12)]
HOMES = {'Cedar Ridge': (8.93, 6.5, .5), 'Meadow Creek': (6.63, 7.2, .5), 'Canyon Heights': (12.06, 10.14, .5), 'Oak Hills': (11.9, 12.75, .55), 'Harbor Point': (11.69, 13.91, .42), 'Shoreline': (13.7, 12.3, .45), 'Lake Heights': (25.72, 6.64, .5), 'Lakeview': (27.7, 6.9, .55), 'Highland Park': (27.3, 8.5, .5), 'Eastridge': (33.55, 8.1, .6), 'East Beach': (33.4, 12.8, .55), 'Pebble Cove': (30.83, 13.7, .5)}  # neighborhoods: middle and how far, km
def city_edge(x, z):
    """Kilometres to the edge of the city, above 0 within it."""
    best = np.full(np.shape(x), -99.)
    for poly in (WEST, EAST):
        p = np.array(poly); yes = np.zeros(np.shape(x), bool); far = np.full(np.shape(x), 99.)
        for (ax, az), (bx, bz) in zip(p, np.roll(p, -1, 0)): t = np.clip(((x - ax) * (bx - ax) + (z - az) * (bz - az)) / ((bx - ax) ** 2 + (bz - az) ** 2), 0, 1); far = np.minimum(far, np.hypot(x - ax - t * (bx - ax), z - az - t * (bz - az))); yes ^= ((az > z) != (bz > z)) & (x < (bx - ax) * (z - az) / (bz - az + 1e-12) + ax)
        best = np.maximum(best, np.where(yes, far, -far))
    return best
def even_land(x, z):
    """How much the land is made even for houses, 0 to 1."""
    s = lambda lo, hi, v: (lambda t: t * t * (3 - 2 * t))(np.clip((v - lo) / (hi - lo), 0, 1)); return np.max([s(-.35, -.05, city_edge(x, z))] + [s(1.45, 1.15, np.hypot(x - a, z - c) / r) for a, c, r in HOMES.values()], 0)
