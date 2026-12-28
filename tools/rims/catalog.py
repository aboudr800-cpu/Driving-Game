from styles import *
S = {}
def add(name, *a, **k): S[name] = Style(name, *a, **k)
B = lambda *sets: (lambda x, y, r, h: __import__('functools').reduce(lambda p, q: smin(p, q, .010), [bar(x, y, p, w) for p, w in sets]))
W = lambda f: (lambda x, y, r, h: -f(x, y, r, h))  # windows cut from a full face
# Forged monoblocks
add('Duo Ten', 5, B(([(.05, 5.2), (.15, 11.2), (.256, 17.5)], (.0098, .0062, .0092))), lugoff=np.pi / 5, finish='brushed')
add('Halo', 7, B(([(.05, 0), (.120, 0)], (.0105, .0082)), ([(.120, 0), (.256, 13.5)], (.0066, .0078))), finish='black')
add('Vanta', 5, B(([(.05, 0), (.105, 0)], (.0150, .0125)), ([(.105, 0), (.256, 17)], (.0085, .0110))), p=1.5, finish='gunmetal')
add('Needle', 20, B(([(.05, 0), (.15, 0), (.256, 0)], (.0060, .0044, .0062))), mill=.0014, edge=.0016, kh=.010, kr=.008, finish='silver')
add('Strada', 5, B(([(.05, 0), (.14, 0), (.258, 0)], (.0230, .0180, .0245))), crown=.0022, kh=.030, kr=.024, finish='silver')
add('Paddock', 6, B(([(.05, 7), (.256, 10)], (.0088, .0074))), finish='bronze')
add('Trident', 5, B(([(.05, 0), (.256, 0)], (.0078, .0070)), ([(.095, 0), (.256, 19.5)], (.0058, .0074))), mill=.0022, finish='brushed')
add('Fang', 5, B(([(.05, 0), (.165, 0)], (.0170, .0110)), ([(.165, 0), (.2, 6), (.258, 21)], (.0100, .0092, .0075))), depth=(.056, .092), p=1.9, groove=.0030, gw=.0055, finish='black')
add('Razor', 7, B(([(.05, 0), (.17, 0), (.258, 0)], (.0150, .0112, .0190))), edge=.0040, crown=.0016, finish='gunmetal')
add('Monarch', 9, B(([(.05, 0), (.256, 0)], (.0108, .0086))), crown=.0024, edge=.0018, finish='polished')
add('Twin Five', 5, B(([(.05, 9.5), (.256, 9.5)], (.0092, .0100))), p=1.4, finish='black')
add('Atlas', 10, B(([(.05, 0), (.118, 0)], (.0072, .0064)), ([(.118, 0), (.256, 9)], (.0050, .0064))), mill=.0018, finish='brushed')
add('Cascade', 5, B(([(.05, 4), (.256, 8)], (.0072, .0066)), ([(.120, 7), (.256, 25)], (.0050, .0068))), mill=.0020, finish='bronze')
# Directional
add('Cyclone', 15, B((curve(.05, 0, .258, 26, 4), np.linspace(.0072, .0066, 5))), mirror=False, mill=.0016, kh=.010, kr=.009, finish='silver')
add('Blade', 10, B((curve(.05, 0, .258, 17, -4), (.0098, .0080, .0072, .0085, .0125))), mirror=False, edge=.0034, finish='black')
add('Vortex', 5, B((curve(.05, 0, .258, 30, 6), (.0175, .0140, .0120, .0115, .0130)), ([(.150, 24), (.205, 40), (.258, 57)], (.0070, .0072, .0088))), mirror=False, finish='gunmetal')
add('Talon', 7, B((curve(.05, -4, .258, 20, 5), (.0110, .0088, .0078, .0082, .0100)), ([(.165, 14), (.258, 1)], (.0052, .0074))), mirror=False, finish='bronze')
# Track
add('Track Six', 6, B(([(.045, 0), (.14, 0), (.262, 0)], (.0215, .0155, .0225))), groove=.0075, gw=.0085, thick=(.056, .032), edge=.0032, mill=.0036, lock=True, hub=.064, kh=.026, kr=.020, finish='bronze')
add('Sprint', 6, B(([(.05, 11), (.256, 7)], (.0105, .0088))), lock=True, hub=.064, thick=(.052, .030), finish='white')
add('Endurance', 10, B(([(.05, 0), (.170, 0)], (.0095, .0070)), ([(.170, 0), (.258, 10.5)], (.0062, .0085))), lock=True, hub=.064, p=1.5, finish='gold')
add('Rally Eight', 8, B(([(.05, 0), (.258, 0)], (.0165, .0190))), depth=(.018, .040), p=1.2, thick=(.050, .040), edge=.0030, kh=.014, kr=.014, mill=.0040, finish='white')
add('Slab', 5, lambda x, y, r, h: smax(B(([(.05, 0), (.258, 0)], (.0310, .0400)))(x, y, r, h), -(np.minimum(disk(x, y, .196, 0, .0125), disk(x, y, .150, 0, .0085))), .0015), p=1.3, kh=.016, kr=.014, edge=.0030, finish='gunmetal')
# Mesh
add('Lattice', 12, B(([(.05, 0), (.118, 15), (.178, 0), (.250, 15)], (.0064, .0052, .0052, .0066))), kh=.009, kr=.008, mill=.0014, edge=.0018, crown=.0010, finish='gold')
add('Honeycomb', 12, W(lambda x, y, r, h: np.minimum.reduce([np.maximum(np.maximum(np.abs(xx) * .866 + np.abs(yy) * .5, np.abs(yy)) - q, -9) for R, a, q in ((.098, 0, .0175), (.140, 15, .0225), (.190, 0, .0285), (.224, 15, .0125)) for xx, yy in [((x - pol(R, a)[0]) * np.cos(np.radians(a)) - (y - pol(R, a)[1]) * np.sin(np.radians(a)), (x - pol(R, a)[0]) * np.sin(np.radians(a)) + (y - pol(R, a)[1]) * np.cos(np.radians(a)))]])), bars=False, p=1.3, edge=.0016, mill=0, thick=(.040, .022), finish='black')
add('Snowflake', 10, B(([(.05, 0), (.250, 0)], (.0060, .0060)), ([(.100, 0), (.158, 18)], (.0050, .0046)), ([(.215, 0), (.158, 18)], (.0050, .0046))), kh=.009, kr=.009, mill=.0014, edge=.0018, finish='silver')
# Classics
add('Petal', 5, W(lambda x, y, r, h: bar(x, y, [(.130, 36), (.205, 36)], (.0060, .0330))), bars=False, depth=(.030, .060), p=1.1, edge=.0050, mill=0, thick=(.036, .024), finish='polished')
add('Dial', 5, W(lambda x, y, r, h: np.minimum(disk(x, y, .165, 0, .0440), 9)), bars=False, depth=(.020, .050), p=1.1, edge=.0060, mill=0, thick=(.030, .022), finish='silver')
add('Dish Twenty', 20, W(lambda x, y, r, h: disk(x, y, .203, 0, .0165)), bars=False, depth=(.012, .040), p=1., edge=.0045, mill=0, thick=(.024, .018), finish='white')
# Turbofans
add('Turbofan', 20, W(lambda x, y, r, h: bar(x, y, [(.185, -3), (.232, 5)], (.0055, .0080))), mirror=False, bars=False, depth=(-.004, .016), p=1., edge=.0020, mill=0, thick=(.016, .012), lock=True, hub=.064, finish='white')
add('Aero Five', 5, lambda x, y, r, h: np.minimum(-smax(bar(x, y, [(.120, 36), (.225, 36)], (.0100, .0360)), .012 - np.abs(np.hypot(x, y) * np.sin(h) * 0 + 1), .001), 9), bars=False, depth=(.014, .040), p=1.2, crown=.0, edge=.0040, mill=0, thick=(.026, .020), finish='black')
# Multi-piece, with a bolted centre behind a deep lip
D = dict(multi=True, depth=(.026, .026), bolts=30, thick=(.034, .018))
add('Lace', 10, B(([(.05, 0), (.134, 18), (.214, 0)], (.0078, .0058, .0066))), crown=.0016, kh=.012, kr=.009, mill=.0012, **D, finish='gold')
add('Star Three', 5, B(([(.05, 0), (.13, 0), (.216, 0)], (.0225, .0165, .0215))), crown=.0020, kh=.026, kr=.018, **D, finish='brushed')
add('Double Five', 5, B(([(.05, 9), (.216, 11)], (.0088, .0078))), **D, finish='black')
add('Fan Three', 15, B((curve(.05, 0, .216, 20, 3), np.linspace(.0066, .0056, 5))), mirror=False, kh=.010, kr=.008, mill=.0012, **D, finish='gunmetal')
add('Split Seven', 7, B(([(.05, 0), (.115, 0)], (.0098, .0078)), ([(.115, 0), (.216, 13)], (.0058, .0068))), **D, finish='bronze')
add('Beadlock', 8, B(([(.05, 0), (.258, 0)], (.0190, .0170))), depth=(.010, .026), p=1.1, thick=(.050, .044), edge=.0036, kr=.016, mill=.0040, finish='gunmetal', face_bolts=(24, .2545))
# Concave cast-and-flow-formed looks: forks, split pairs and swept twins
add('Apex Fork', 10, B(([(.05, 0), (.182, 0)], (.0096, .0072)), ([(.182, 0), (.258, 9.5)], (.0062, .0078))), depth=(.066, .100), p=1.9, finish='gunmetal')
add('Hairpin', 9, B(([(.05, 0), (.098, 0)], (.0090, .0072)), ([(.098, 0), (.256, 12)], (.0054, .0068))), depth=(.064, .100), p=1.8, mill=.0020, finish='silver')
add('Pit Lane', 5, B(([(.05, 7), (.170, 11)], (.0092, .0074)), ([(.170, 11), (.258, 4)], (.0056, .0070)), ([(.170, 11), (.258, 24)], (.0056, .0074))), depth=(.064, .098), p=1.8, mill=.0022, finish='black')
add('Esses', 10, B((curve(.05, 3, .258, 22, 7), (.0082, .0070, .0064, .0068, .0082)), ([(.160, 18), (.258, 3)], (.0046, .0064))), mirror=False, reach=1, depth=(.062, .098), p=1.8, mill=.0020, finish='gunmetal')
add('Kerb', 8, B(([(.05, 0), (.112, 0)], (.0120, .0096)), ([(.112, 0), (.180, 13)], (.0074, .0064)), ([(.180, 13), (.256, 6)], (.0050, .0062)), ([(.180, 13), (.256, 22.5)], (.0050, .0062))), depth=(.058, .094), kr=.010, mill=.0018, finish='bronze')
add('Grid Twenty', 10, B(([(.05, 9), (.110, 9)], (.0070, .0060)), ([(.110, 9), (.256, 4.6)], (.0044, .0056)), ([(.110, 9), (.256, 13.4)], (.0044, .0056))), depth=(.058, .094), kr=.008, kh=.012, mill=.0014, edge=.0018, finish='brushed')
def fin(name): return name.lower().replace(' ', '-')
