from styles import *; from scipy.ndimage import gaussian_filter1d
# Every style: spokes (or windows), how they are worked, and the finish it leaves the works with (a name from FINISHES in src/rimKit.js). The depths are the usual ones for a front and a rear rim; `deep` is the most that still looks right.
S = {}
def add(name, *a, **k): S[name] = Style(name, *a, **k)
join = lambda f, sets: (lambda x, y, r, h: __import__('functools').reduce(lambda p, q: smin(p, q, .010), [f(x, y, p, w) for p, w in sets]))
B = lambda *sets: join(bar, sets); C = lambda *sets: join(lambda x, y, p, w: bar(x, y, p, w, True), sets)   # straight bars; curved ones
W = lambda f: (lambda x, y, r, h: -f(x, y, r, h))  # windows cut from a full face
def fork(rs, a, w, r1=.256, ease=.024):  # a spoke that parts in two at radius rs: one smooth line for each half, so that the light runs from the stem into both; w: half width at the hub, where it parts, and at the lip
    r = np.linspace(.05, r1, 48); k = ease * .5; f = lambda q: k * np.logaddexp(0, (q - rs) / k); s = (f(r) - f(.05)) / (f(r1) - f(.05)); q = np.linspace(.05 - .06, r1 + .06, 160); v = np.interp(r, q, gaussian_filter1d(PchipInterpolator([.05, rs, rs + ease * 1.3, r1], w)(np.clip(q, .05, r1)), 6)); return [(p, a * x) for p, x in zip(r, s)], tuple(v)
HUB = ('hub', .0396, .0028, 0.)  # where the works sign most of them
G = dict(group='Forged', text=HUB)
add('Duo Ten', 5, C(([(.05, 5.2), (.15, 11.2), (.256, 17.5)], (.0102, .0066, .0096))), edges=soft(.0052, .0013), lugoff=np.pi / 5, finish='brushed', **G)
add('Halo', 7, B(fork(.116, 13.5, (.0118, .0092, .0072, .0084))), pockets=[channel(.0044, .086, .138, .0024, .0040)], finish='black', **G)
add('Vanta', 5, B(fork(.102, 17, (.0165, .0138, .0096, .0118))), p=1.5, edges=soft(.0062, .0018), pockets=[channel(.0074, .084, .142, .0030, .0045)], finish='gunmetal', **G)
add('Needle', 20, C(([(.05, 0), (.15, 0), (.256, 0)], (.0068, .0040, .0066))), depth=(.064, .100), p=1.9, mill=.0010, edge=.0010, edges=dome(.0034, .0012), kh=.012, kr=.010, ring=.2352, steps=Profile([(0, 0, 0), (.2390, 0, .0006), (.2397, -.0014, .0006), (.2417, -.0014, .0006), (.2424, 0, .0006), (.2475, 0, 0)], 50), finish='silver', **G)
add('Strada', 5, C(([(.05, 0), (.14, 0), (.258, 0)], (.0270, .0205, .0310))), depth=(.056, .092), edge=.0030, edges=soft(.0085, .0034, .0030), kh=.026, kr=.022, pockets=[Pocket(lambda x, y, r, l: np.minimum(np.minimum(l - .0086, r - .092), .2300 - r), .0086, .0050, .0055, .0030)], finish='silver', **G)
add('Paddock', 6, B(([(.05, 7), (.256, 10)], (.0092, .0080))), edges=soft(.0052, .0015), finish='bronze', **G)
add('Trident', 5, B(([(.05, 0), (.256, 0)], (.0086, .0076)), ([(.095, 0), (.256, 19.5)], (.0062, .0080))), mill=.0022, edges=soft(.0046, .0011), finish='brushed', **G)
add('Fang', 5, B(([(.05, 0), (.115, .4), (.160, 2.6), (.205, 8.5), (.258, 19)], (.0180, .0128, .0096, .0088, .0092))), depth=(.056, .092), p=1.9, pockets=[channel(.0050, .084, .190, .0032, .0046)], finish='machined', **G)
add('Razor', 7, C(([(.05, 0), (.17, 0), (.258, 0)], (.0165, .0122, .0215))), edge=.0016, edges=soft(.0098, .0046, .0010, wide=lambda r: 1 + .55 * sm(.185, .245, r)), finish='machined-gunmetal', **G)
add('Monarch', 9, C(([(.05, 0), (.15, 0), (.256, 0)], (.0128, .0090, .0112))), edge=.0014, edges=dome(.0074, .0026), ring=.2352, finish='polished', **G)
add('Twin Five', 5, B(([(.05, 9.5), (.256, 9.5)], (.0098, .0108))), p=1.4, edges=soft(.0060, .0018), finish='satin-black', **G)
add('Atlas', 10, B(fork(.114, 9, (.0078, .0066, .0053, .0066))), mill=.0018, edge=.0020, finish='smoked', **G)
add('Cascade', 5, B(([(.05, 4), (.256, 8)], (.0078, .0072)), ([(.120, 7), (.256, 25)], (.0054, .0074))), mill=.0020, edge=.0022, finish='bronze', **G)
# A long slot through every spoke, and the sides cut right in under it: what is left of the block is what carries.
add('Meridian', 5, lambda x, y, r, h: smax(C(([(.05, 0), (.15, 0), (.258, 0)], (.0275, .0215, .0300)))(x, y, r, h), -C(([(.118, 0), (.17, 0), (.216, 0)], (.0052, .0070, .0125)))(x, y, r, h), .002), depth=(.064, .100), p=1.8, mill=.0050, thick=(.056, .034), edge=.0022, edges=soft(.0060, .0022, .0016), kh=.022, kr=.018, finish='smoked', **G)
add('Undertow', 10, C(([(.05, 0), (.14, 0), (.256, 0)], (.0112, .0074, .0092))), depth=(.074, .108), p=2.1, mill=.0044, thick=(.056, .036), edge=.0030, kh=.014, kr=.014, ring=.2344, steps=Profile([(0, 0, 0), (.2390, 0, .0008), (.2406, .0046, .0010), (.2438, .0050, .0012), (.2475, .0075, 0)], 24), inset=.020, finish='gloss-bronze', **G)
# Directional
G = dict(group='Directional', mirror=False)
sweep = lambda r0, a0, r1, a1, bend: (lambda r: np.radians(a0 + (a1 - a0) * (r - r0) / (r1 - r0) + bend * np.sin(np.pi * np.clip((r - r0) / (r1 - r0), 0, 1))))
add('Cyclone', 15, B((curve(.05, 0, .258, 26, 4), np.linspace(.0080, .0072, 5))), mill=.0016, edge=.0020, kh=.010, kr=.009, finish='hyper', **G)
add('Blade', 10, B((curve(.05, 0, .258, 17, -4), (.0110, .0094, .0088, .0100, .0140))), edge=.0016, relief=tilt(10, sweep(.05, 0, .258, 17, -4), -.0090, .0090), finish='graphite', **G)
add('Vortex', 5, B((curve(.05, 0, .258, 30, 6), (.0185, .0150, .0128, .0122, .0140)), (curve(.140, 22, .258, 55, 1.5), (.0070, .0074, .0078, .0084, .0096))), edges=soft(.0056, .0018), pockets=[channel(.0056, .084, .150, .0030, .0040)], finish='gunmetal', **G)
add('Talon', 7, B((curve(.05, -4, .258, 20, 5), (.0116, .0094, .0084, .0088, .0106)), ([(.165, 14), (.258, 1)], (.0056, .0080))), edges=soft(.0050, .0013), finish='bronze', **G)
add('Impeller', 12, B((curve(.05, 0, .258, 34, 8), (.0120, .0112, .0120, .0150, .0215))), depth=(.050, .084), p=1.6, edge=.0014, mill=.0020, relief=tilt(12, sweep(.05, 0, .258, 34, 8), -.0120, .0150, ends=(.078, .125, .200, .234)), kh=.010, kr=.008, finish='hyper', **G)
add('Crosswind', 7, B((curve(.05, -4, .258, 35, -3), (.0112, .0090, .0072, .0076, .0094)), (curve(.05, -4, .258, 13, 7), (.0112, .0090, .0072, .0076, .0094))), depth=(.062, .098), p=1.8, edge=.0022, mill=.0022, pockets=[channel(.0038, .084, .128, .0022, .0034)], finish='black', **G)
# Track
G = dict(group='Track', lock=True)
add('Track Six', 6, C(([(.045, 0), (.14, 0), (.262, 0)], (.0230, .0170, .0240))), thick=(.056, .032), edge=.0030, mill=.0036, kh=.024, kr=.020, pockets=[channel(.0056, .090, .226, .0042, .0075, .0018)], finish='bronze', **G)
add('Sprint', 6, B(([(.05, 11), (.256, 7)], (.0112, .0094))), edges=soft(.0056, .0016), thick=(.052, .030), finish='white', **G)
add('Endurance', 10, B(fork(.166, 10.5, (.0102, .0076, .0066, .0092), .258, .018)), p=1.5, edge=.0022, finish='gold', **G)
# Mesh
def hexes(n, wall, first, rows, q=.10):  # a honeycomb on a spiral-free polar chart: every ring of cells is the last one enlarged, so that a cell stays a true hexagon from hub to lip. Only whole cells are cut: `first` is where the middles of the innermost ring lie, `rows` how many rings there are
    A = 2 * np.pi / n; h = np.sqrt(3) / 2; v0 = np.log(first) / A
    def f(x, y, r, a):
        u, v = a / A, np.log(np.maximum(r, .01)) / A - v0; best = np.full(np.shape(x), -9.)
        for k in range(rows): p = (u - k * .5 + .5) % 1 - .5; p, w = np.abs(p), np.abs(v - k * h); best = np.maximum(best, .5 - smax(p, p * .5 + w * h, q))
        return best * A * r - wall(r)
    return f
def weave(n, k, w, first, rows):  # two sets of spirals, one each way, and the diamonds they leave, in whole rings only: `first` is where the middles of the innermost ring lie
    A = 2 * np.pi / n
    def f(x, y, r, a):
        u = k * np.log(np.maximum(r, .01) / first) / A * 2; c = A * r / np.sqrt(1 + k * k); best = np.full(np.shape(x), -9.)
        for m in range(rows): t = np.abs((a / A - m * .5 + .5) % 1 - .5) * 2; best = np.maximum(best, (1 - smax(t + np.abs(u - m), t - 2., .001)) * .5)   # along both spirals at once a diamond is a square
        return best * c - w(r)
    return f
G = dict(group='Mesh', text=HUB)
add('Lattice', 12, B(([(.05, 0), (.118, 15), (.178, 0), (.250, 15)], (.0070, .0058, .0058, .0072))), kh=.009, kr=.008, mill=.0012, edge=.0018, finish='gold', **G)
add('Honeycomb', 15, hexes(15, lambda r: .0036 + .0022 * sm(.09, .23, r), .1130, 3), whole=True, bars=False, depth=(.050, .086), p=1.7, edge=.0022, hub=.0800, kh=.004, kr=.006, mill=0, thick=(.034, .026), edges=soft(.0040, .0011, .0012), tool=.0040, finish='gunmetal', **G)
add('Snowflake', 10, B(([(.05, 0), (.250, 0)], (.0066, .0066)), ([(.100, 0), (.158, 18)], (.0056, .0052)), ([(.215, 0), (.158, 18)], (.0056, .0052))), kh=.009, kr=.009, mill=.0012, edge=.0018, finish='champagne', **G)
add('Filigree', 15, weave(15, .66, lambda r: .0036 + .0020 * sm(.09, .24, r), .1045, 4), whole=True, bars=False, depth=(.058, .094), p=1.8, edge=.0018, hub=.0800, kh=.004, kr=.006, mill=0, thick=(.040, .024), edges=soft(.0038, .0011, .0012), tool=.0034, finish='silver', **G)
# Classics
G = dict(group='Classic', text=HUB)
add('Petal', 5, C(([(.05, 0), (.085, 0), (.125, 0), (.165, 0), (.205, 0), (.250, 0)], (.0290, .0296, .0352, .0420, .0428, .0335))), depth=(.044, .076), p=1.4, edge=.0024, kh=.026, kr=.022, mill=0, thick=(.040, .026), edges=dome(.0095, .0034), pockets=[Pocket(lambda x, y, r, l: -bar(r * np.sin(around(x, y, 5)), r * np.cos(around(x, y, 5)), [(.096, 0), (.120, 0), (.150, 0), (.180, 0), (.206, 0)], (.0075, .0125, .0205, .0245, .0190)), .0070, .0075, .0066, .0036)], finish='polished', **G)
add('Dial', 10, W(lambda x, y, r, h: disk(x, y, .1690, 0, .0330)), bars=False, depth=(.040, .070), p=1.5, edge=.0012, mill=0, thick=(.034, .024), edges=Shoulder([(0, -.0075, 0), (.0062, -.0022, .0050), (.0112, 0, .0040), (.05, 0, 0)]), steps=Profile([(0, 0, 0), (.0890, 0, .0010), (.0904, -.0026, .0010), (.0960, -.0026, .0010), (.0974, 0, .0010), (.2210, 0, .0014), (.2228, .0050, .0014), (.2310, .0054, .0014), (.2328, .0094, .0014), (.2475, .0105, 0)], 40), inset=.022, finish='silver', **G)
# Turbofans
def vane(n, a0, a1, r0, r1, w0, w1): return W(lambda x, y, r, h: bar(x, y, curve(r0, a0, r1, a1, -1.5), np.linspace(w0, w1, 5)))
add('Turbofan', 24, vane(24, -5, 7, .108, .2270, .0036, .0060), mirror=False, bars=False, depth=(.012, .030), p=1., edge=.0014, mill=0, thick=(.022, .018), relief=tilt(24, lambda r: sweep(.108, -5, .2270, 7, -1.5)(r) + np.pi / 24, -.0062, .0062, ends=(.1035, .150, .186, .2290)), grain=.0032, steps=Profile([(0, 0, 0), (.0860, 0, .0010), (.0872, .0022, .0010), (.0935, .0022, .0010), (.0947, 0, .0010), (.2475, 0, 0)], 50), valve=(.2362, 194.5, .0060), tool=.0026, lock=True, deep=.045, finish='magnesium', group='Turbofan')
add('Aero Five', 5, B(([(.05, 0), (.105, 0), (.160, 0), (.205, 0), (.255, 0)], (.0200, .0365, .0555, .0660, .0640))), depth=(.040, .072), p=1.45, edge=.0022, kh=.010, kr=.010, mill=.0026, thick=(.040, .028), pockets=[Pocket(lambda x, y, r, l: np.minimum(np.minimum(l - .0068, r - .0920), np.minimum(np.abs(r * np.sin(around(x, y, 5))) - .0040 - .0030 * sm(.1, .23, r), .2310 - r)), .0032, .0080, .0022, .0012)], deep=.085, finish='machined-gunmetal', group='Turbofan', text=HUB)
# Multi-piece, with a bolted centre behind a deep lip
D = dict(multi=True, depth=(.030, .030), bolts=30, thick=(.034, .018), group='Multi-piece', deep=.060)
add('Lace', 10, B(([(.05, 0), (.134, 18), (.214, 0)], (.0084, .0064, .0072))), kh=.012, kr=.009, mill=.0010, edge=.0020, text=HUB, finish='gold', **D)
add('Star Three', 5, C(([(.05, 0), (.13, 0), (.216, 0)], (.0250, .0185, .0250))), kh=.024, kr=.018, edges=soft(.0085, .0034, .0020), pockets=[channel(.0100, .088, .188, .0040, .0042, .0018)], text=HUB, finish='brushed', **D)
add('Double Five', 5, B(([(.05, 9), (.216, 11)], (.0096, .0086))), edges=soft(.0056, .0016), text=HUB, finish='black', **D)
add('Fan Three', 15, B((curve(.05, 0, .216, 20, 3), np.linspace(.0074, .0062, 5))), mirror=False, kh=.010, kr=.008, mill=.0012, edge=.0020, finish='gunmetal', **D)
add('Split Seven', 7, B(fork(.112, 13, (.0110, .0088, .0064, .0074), .216, .020)), pockets=[channel(.0042, .084, .128, .0024, .0036)], text=HUB, finish='bronze', **D)
add('Terrace', 6, C(([(.05, 10), (.12, 10.5), (.200, 15)], (.0104, .0080, .0086))), multi=True, depth=(.034, .034), bolts=36, thick=(.036, .020), group='Multi-piece', deep=.064, rin=.1830, edges=soft(.0050, .0014), kr=.012, steps=Profile([(0, 0, 0), (.1862, 0, .0008), (.1876, .0042, .0010), (.1945, .0046, .0010), (.1958, .0086, .0010), (.2036, .0090, .0012), (.2056, .0004, .0010), (.2080, 0, .0010), (.2235, 0, 0)]), text=HUB, finish='brushed')
add('Beadlock', 8, C(([(.05, 0), (.15, 0), (.258, 0)], (.0200, .0175, .0235))), depth=(.026, .046), p=1.3, thick=(.050, .044), edge=.0030, kr=.014, mill=.0044, edges=soft(.0060, .0018), pockets=[channel(.0070, .088, .2260, .0044, .0060, .0020)], ring=.2352, face_bolts=(24, .2545), deep=.060, finish='magnesium', group='Multi-piece', text=HUB)
# Concave cast-and-flow-formed looks: forks, split pairs and swept twins
G = dict(group='Concave', text=HUB)
add('Apex Fork', 10, B(fork(.178, 9.5, (.0102, .0078, .0068, .0084), .258, .018)), depth=(.066, .100), p=1.9, edge=.0022, finish='machined', **G)
add('Hairpin', 9, B(fork(.094, 12, (.0098, .0080, .0060, .0074), .256, .018)), depth=(.064, .100), p=1.8, mill=.0020, edge=.0022, finish='silver', **G)
stem = [(.05, 7), (.090, 8.5), (.130, 10)]; add('Pit Lane', 5, C((stem + [(.170, 10.0), (.212, 7.2), (.258, 2.8)], (.0108, .0088, .0074, .0062, .0058, .0072)), (stem + [(.170, 13.0), (.212, 18.4), (.258, 24.6)], (.0108, .0088, .0074, .0062, .0058, .0072))), depth=(.064, .098), p=1.8, mill=.0022, edge=.0022, edges=soft(.0040, .0010, .0012), finish='graphite', **G)
add('Esses', 10, B((curve(.05, 3, .258, 22, 7), (.0090, .0078, .0072, .0074, .0088)), ([(.160, 18), (.258, 3)], (.0050, .0070))), mirror=False, reach=1, depth=(.062, .098), p=1.8, mill=.0020, edge=.0020, finish='gunmetal', group='Concave')
add('Kerb', 8, B(([(.05, 0), (.095, .2), (.130, 3.6), (.165, 9.6), (.205, 15.8), (.256, 22.4)], (.0130, .0104, .0080, .0072, .0058, .0070)), ([(.05, 0), (.095, .2), (.130, 3.6), (.165, 8.9), (.205, 9.0), (.256, 5.6)], (.0130, .0104, .0080, .0068, .0056, .0070))), depth=(.058, .094), kr=.010, mill=.0018, edge=.0020, pockets=[channel(.0048, .084, .128, .0026, .0038)], finish='gloss-bronze', **G)
add('Grid Twenty', 20, B(fork(.102, 4.45, (.0070, .0056, .0040, .0060), .256, .014)), depth=(.058, .094), kr=.008, kh=.012, mill=.0012, edge=.0018, finish='brushed', **G)
def fin(name): return name.lower().replace(' ', '-')
