"""The logos a player can choose for their custom shop, drawn once as shapes and used everywhere: on the building (houses/house_parts.py reads the json), on the license plate frames and in the menu.
    python tools/unreal/shop_logos.py          (numpy, pillow, scipy, shapely)
writes plate/shop_logos.json (outlines, -.5 to .5, y up; of each piece first the outside, then its holes), plate/T_Plate_Logos.png (the distance to the edge, 4 by 3 cells, .5 on the edge, 0 and 1 an eighth of a cell away) and pictures/T_Logos.png (white, for the menu). A new logo goes to the end: what a player has chosen is kept by its number (Homes/Home.h, Logos)."""
import json, math, os, numpy as np
from shapely.geometry import Polygon, Point, LineString, box, MultiPolygon
from shapely.affinity import rotate, scale, translate
from shapely.ops import unary_union as U
HERE = os.path.dirname(os.path.abspath(__file__)); D = math.radians
def at(r, a): return (r * math.cos(D(a)), r * math.sin(D(a)))
def disc(x, y, r): return Point(x, y).buffer(r, 48)
def ring(r, w, x=0, y=0): return disc(x, y, r) - disc(x, y, r - w)
def line(p, w, cap=1): return LineString(p).buffer(w / 2, 24, cap_style=cap, join_style=1)
def soft(g, r): return g.buffer(-r, 24).buffer(2 * r, 24).buffer(-r, 24)  # corners a little round, as if cut from sheet metal
def turned(g, n): return U([rotate(g, 360 * k / n, origin=(0, 0)) for k in range(n)])
def mirror(g): return U([g, scale(g, -1, 1, origin=(0, 0))])
def curve(p, n=40):  # through the points, closed, as a draftsman's spline
    P = np.array(p, float); out = []
    for i in range(len(P)):
        a, b, c, d = P[i - 1], P[i], P[(i + 1) % len(P)], P[(i + 2) % len(P)]
        for t in np.linspace(0, 1, n, endpoint=False): out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return Polygon(out).buffer(0)

def bolt(): return soft(ring(1, .1) | Polygon([(.24, .78), (-.46, -.1), (-.06, -.1), (-.24, -.78), (.46, .12), (.06, .12)]), .015)
def piston():
    head = box(-.46, .28, .46, .92) - box(-.5, .72, .5, .765) - box(-.5, .6, .5, .645) - box(-.5, .48, .5, .525); skirt = Polygon([(-.46, .3), (.46, .3), (.46, 0), (.28, -.02), (.2, .14), (-.2, .14), (-.28, -.02), (-.46, 0)])
    rod = Polygon([(-.1, .12), (.1, .12), (.17, -.5), (-.17, -.5)]); return soft((head | skirt) - disc(0, .2, .17), .012) | ((ring(.13, .055, 0, .2) | rod | disc(0, -.62, .33)) - disc(0, -.62, .19) - disc(0, .2, .07))
def wheel():
    spoke = Polygon([(-.13, .12), (-.3, .86), (-.14, .88), (0, .34), (.14, .88), (.3, .86), (.13, .12)]); return ring(1, .13) | ring(.84, .05) | soft(turned(spoke, 5) | disc(0, 0, .25), .02) - disc(0, 0, .085) - turned(disc(0, .165, .03), 5)
def wrenches():
    jaw = disc(0, .72, .27) - translate(rotate(box(-.115, 0, .115, .5), 0), 0, .7); one = soft(jaw | box(-.095, -.62, .095, .6) | disc(0, -.74, .2), .02) - Polygon([(.1 * math.cos(D(a)), -.74 + .1 * math.sin(D(a))) for a in range(0, 360, 60)]) - box(-.03, -.42, .03, .38)
    a, b = rotate(one, 45, origin=(0, 0)), rotate(one, -45, origin=(0, 0)); return (b - a.buffer(.05)) | a
def turbo():
    pts_ = [at(.95 - .36 * t, 70 - 330 * t) for t in np.linspace(0, 1, 90)]; house = Polygon(pts_ + [(.1, .0)]).buffer(0) | disc(0, 0, .6); out = Polygon([(.18, .5), (.18, .93), (1.0, .93), (1.0, .5)]); body = soft((house | out) - disc(0, 0, .5), .03); lip = box(.9, .42, 1.02, 1.0)
    def blade(k): a = [at(r, 40 * r + k) for r in np.linspace(.12, .44, 14)]; b = [at(r, 40 * r + k + 24 - 8 * r) for r in np.linspace(.44, .12, 14)]; return Polygon(a + b)
    return scale(body | lip | U([blade(k * 45) for k in range(8)]) | disc(0, 0, .13), .98, .98, origin=(0, 0)) - disc(0, 0, .05)
def wings():
    f = []
    for k in range(5): y = .30 - .165 * k; L = 1.3 - .2 * k; f.append(Polygon([(.3, y), (.3, y - .115), (.3 + (L - .42), y - .115 + .01), (.3 + (L - .3), y + .06 + .02 * (4 - k)), (.3 + (L - .55), y)]))
    w = mirror(U(f)); shield = curve([(0, .52), (.27, .45), (.3, .05), (0, -.58), (-.3, .05), (-.27, .45)]); return soft((scale(w, .78, 1, origin=(0, 0)) - shield.buffer(.06)), .012) | (shield - shield.buffer(-.055)) | soft(Polygon([(.07, .36), (-.15, -.02), (-.02, -.02), (-.07, -.34), (.15, .05), (.02, .05)]), .01)
def crown():
    c = Polygon([(-.84, .42), (-.66, -.42), (.66, -.42), (.84, .42), (.4, .02), (0, .62), (-.4, .02)]); return soft(c, .025) | box(-.66, -.64, .66, -.5) | disc(-.84, .52, .1) | disc(.84, .52, .1) | disc(0, .74, .11)
def flame():
    o = curve([(-.02, 1.0), (.14, .62), (.5, .3), (.66, -.2), (.5, -.72), (.02, -.96), (-.5, -.74), (-.66, -.24), (-.5, .16), (-.34, .3), (-.28, .02), (-.1, .42)]); i = curve([(.05, .2), (.16, -.06), (.34, -.34), (.26, -.68), (.0, -.82), (-.28, -.68), (-.34, -.38), (-.18, -.16), (-.06, -.3)]); return soft(o - i, .01)
def shield():
    o = curve([(0, .98), (.34, .86), (.78, .84), (.74, .1), (.46, -.52), (0, -.98), (-.46, -.52), (-.74, .1), (-.78, .84), (-.34, .86)]); i = o.buffer(-.1); return (o - o.buffer(-.055)) | soft(i & U([rotate(box(x, -2, x + w, 2), -24, origin=(0, 0)) for x, w in ((-.36, .2), (-.08, .2), (.2, .2))]), .012) | (i & box(-1, .5, 1, 1) & box(-1, .56, 1, 1)) - box(-1, .44, 1, .5)
def flag():
    def q(u, v): x = -.72 + 1.62 * u; return (x + .06 * v, .86 - .98 * v + .11 * math.sin(u * 5.2 + .4) - .1 * u)
    def cell(i, j, n=6, m=4): a = [q((i + t) / n, j / m) for t in np.linspace(0, 1, 9)]; b = [q((i + 1 - t) / n, (j + 1) / m) for t in np.linspace(0, 1, 9)]; return Polygon(a + b)
    cells = U([cell(i, j).buffer(.002) for i in range(6) for j in range(4) if (i + j) % 2 == 0]); edge = Polygon([q(t, 0) for t in np.linspace(0, 1, 40)] + [q(1 - t, 1) for t in np.linspace(0, 1, 40)]); return cells | (edge - edge.buffer(-.035)) | line([(-.8, .96), (-.56, -.98)], .09)
def gauge():
    t = U([line([at(.8, a), at(.62 if k % 2 == 0 else .7, a)], .055 if k % 2 == 0 else .035, 2) for k, a in enumerate(np.linspace(225, -45, 13))]); need = Polygon([at(.1, 130), at(.66, 32), at(.1, -66)]); red = Polygon([at(.86, a) for a in np.linspace(-45, 5, 20)] + [at(.74, a) for a in np.linspace(5, -45, 20)])
    return ring(1, .09) | t | red | box(-.24, -.62, .24, -.52) | ((need | disc(0, 0, .13)) - disc(0, 0, .05))
def coupe():  # a low coupe from the side, in a few strokes
    def way(p, n=24): P = [p[0], *p, p[-1]]; return [tuple(.5 * (2 * np.array(P[i]) + (np.array(P[i + 1]) - P[i - 1]) * t + (2 * np.array(P[i - 1]) - 5 * np.array(P[i]) + 4 * np.array(P[i + 1]) - P[i + 2]) * t * t + (3 * np.array(P[i]) - P[i - 1] - 3 * np.array(P[i + 1]) + P[i + 2]) * t ** 3)) for i in range(1, len(P) - 2) for t in np.linspace(0, 1, n)]
    def brush(p, w): q = np.array(way(p)); d = np.gradient(q, axis=0); d /= np.linalg.norm(d, axis=1)[:, None] + 1e-9; h = w / 2 * np.sin(np.linspace(.12, math.pi - .12, len(q)))[:, None] * np.c_[-d[:, 1], d[:, 0]]; return Polygon(np.r_[q + h, (q - h)[::-1]]).buffer(0)  # thin at both ends
    return U([brush([(-1, .05), (-.86, .17), (-.5, .28), (-.14, .42), (.14, .41), (.44, .22), (.74, .13), (1, -.06)], .085), brush([(-.34, .2), (-.1, .31), (.1, .31), (.32, .16), (.02, .15), (-.34, .2)], .035), brush([(-.3, -.16), (0, -.19), (.34, -.17)], .06), brush([(-.98, .02), (-1, -.1), (-.86, -.16)], .05), brush([(.99, -.08), (.98, -.17), (.86, -.18)], .045), *[brush([(x + .25 * math.cos(D(a)), -.17 + .25 * math.sin(D(a))) for a in range(-14, 200, 26)], .06) for x in (-.6, .6)]])
LOGOS = [('Bolt', bolt), ('Piston', piston), ('Wheel', wheel), ('Wrenches', wrenches), ('Turbo', turbo), ('Wings', wings), ('Crown', crown), ('Flame', flame), ('Racing shield', shield), ('Checkered flag', flag), ('Rev counter', gauge), ('Coupe', coupe)]

def shapes(f):
    g = f().buffer(0).simplify(.0018); x0, y0, x1, y1 = g.bounds; s = 1 / max(x1 - x0, y1 - y0); g = scale(translate(g, -(x0 + x1) / 2, -(y0 + y1) / 2), s, s, origin=(0, 0)); return [[[[round(a, 4), round(b, 4)] for a, b in r.coords[:-1]] for r in (p.exterior, *p.interiors)] for p in (g.geoms if isinstance(g, MultiPolygon) else [g]) if p.area > 2e-5]
def main():
    from PIL import Image, ImageDraw
    from scipy.ndimage import distance_transform_edt as far
    N, F, MARGIN = 256, 6, .84; all_ = [dict(name=n, pieces=shapes(f)) for n, f in LOGOS]; json.dump(all_, open(f'{HERE}/plate/shop_logos.json', 'w'), separators=(',', ':')); ed, ink = np.zeros((3 * N, 4 * N)), np.zeros((3 * N, 4 * N))
    for k, L in enumerate(all_):
        im = Image.new('L', (N * F, N * F)); d = ImageDraw.Draw(im); to = lambda r: [((.5 + x * MARGIN) * N * F, (.5 - y * MARGIN) * N * F) for x, y in r]
        for p in L['pieces']: d.polygon(to(p[0]), fill=255); [d.polygon(to(h), fill=0) for h in p[1:]]
        a = np.asarray(im) > 127; less = lambda q: q.reshape(N, F, N, F).mean((1, 3)); dist = far(a) - far(~a); y, x = k // 4 * N, k % 4 * N; ed[y:y + N, x:x + N] = less(np.clip(.5 + dist / (N * F) / .25, 0, 1)); ink[y:y + N, x:x + N] = less(a.astype(float))
    u8 = lambda a: (np.clip(a, 0, 1) * 255 + .5).astype('u1'); Image.fromarray(u8(ed)).convert('RGBA').save(f'{HERE}/plate/T_Plate_Logos.png'); Image.fromarray(np.dstack([np.full((3 * N, 4 * N, 3), 255, 'u1'), u8(ink)])).save(f'{HERE}/pictures/T_Logos.png'); print(len(all_), 'logos', sum(len(r) for L in all_ for p in L['pieces'] for r in p), 'points')
if __name__ == '__main__': main()
