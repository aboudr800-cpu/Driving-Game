"""Stocks the shelves of the gas stations with the real products (goods.py): sorts side by side the way a shop faces them, several deep, a gap here and there, nothing quite straight.
    python tools/unreal/fill_shops.py unreal/Import/Store unreal/Data/goods.txt        (after make_store.py)
Writes for each of the two sizes of shop, for each product, where every one stands: x into the building, y to the right, z up (metres, from the shop's middle), and which way it looks (degrees, 0 = into the building)."""
import json, sys, numpy as np
from goods import GSO, SKETCH
SIZE = {t['name'][5:]: t['size'] for t in json.load(open(sys.argv[1] + '/store.json'))['things'] if t['name'].startswith('Good_')}; SORT = {n: v[1] for n, v in GSO.items()} | {n: v[2] for n, v in SKETCH.items()}; ROUND = {'can', 'bottle'} 
of = lambda *s: [n for n in SIZE if SORT[n] in s]
def layout(half):
    R = np.random.default_rng(11); out = []; end = half - (.30 if half > 10 else .36)
    def put(n, x, y, z, yaw): out.append((n, round(x, 4), round(y, 4), round(z, 4), round(yaw % 360, 1)))
    def run(front, look, y0, y1, z, depth, clear, sorts, wide=.42, most=4, high=2, gaps=.05, pull=.012):
        """One board from y0 to y1. front: where its edge is; look: 1 looks along +x, -1 along -x; wide: metres of one sort before the next."""
        y1 = min(y1, end); y0 = max(y0, -end); y = y0 + .012; pick = list(R.permutation(sorts)); last = None
        while pick or sorts:
            if not pick: pick = list(R.permutation(sorts))
            n = pick.pop()
            if n == last and len(sorts) > 1: continue
            d, w, h = SIZE[n]; gap = .004 + .004 * R.random(); fit = int((y1 - y - .006) // (w + gap))
            if h > clear or d > depth: sorts = [q for q in sorts if q != n]; continue
            if fit < 1:
                if not any(SIZE[q][1] + .012 < y1 - y for q in pick): break
                continue
            many = min(fit, max(1, round(wide * (.75 + .6 * R.random()) / w))); deep = min(most, max(1, int(depth // (d + .003)))); up = min(high, int(clear // (h + .002))) if SORT[n] in ('case', 'bar', 'cake') and h < .17 or n in ('TapeGrey', 'TapeGreen', 'Sponges', 'Bowls', 'Gloves', 'GlovesBlue', 'Butterfinger') else 1; up = max(1, min(up if n not in ('TapeGreen', 'Sponges', 'Butterfinger') else 5, int(clear // h)))
            for i in range(many):
                gone = 0 if R.random() > gaps else R.integers(1, deep + 1)
                for j in range(gone, deep):
                    for u in range(up - (R.random() < .25 and j == gone and up > 1)):
                        turn = R.normal() * 1.1 if SORT[n] not in ROUND else R.normal() * 16; put(n, front - look * (.006 + pull * R.random() * (j == gone) + d / 2 + j * (d + .003)), y + w / 2 + R.normal() * .0012, z + u * (h + .0005), (0 if look > 0 else 180) + turn)
                y += w + gap
            y += .010; last = n
    boards = [(.32, .36, .30), (.66, .32, .30), (1.0, .28, .29)]                             # height, half its width, how tall things may be
    def island(cx, parts, left, right):
        for y0, y1 in parts:
            for look, sorts in ((-1, left), (1, right)):
                for i, (z, w, clear) in enumerate(boards): run(cx + look * w, look, y0, y1, z + .001, w - .024, clear, sorts[min(i, len(sorts) - 1)])
    sweet, cakes, chips, brew = of('candy') + ['OrbitCup', 'Butterfinger'], of('cake', 'snack'), of('chips'), of('coffee')
    whole = half > 10; far = 5.6 if whole else 5.4; more = ((7.2, 9.2),) if whole else ()                      # shop_inside.py's ROWS
    island(-2.05, ((2., far),), [chips, cakes, sweet], [cakes, chips, sweet]); island(-2.05, more, [of('car', 'home'), brew, brew], [of('food'), of('food', 'snack'), of('food', 'coffee')])
    island(.45, ((-3.2, -1.),), [of('case'), chips, sweet], [of('case'), cakes, sweet]); island(.45, ((1., far),), [chips, of('food', 'snack'), of('food', 'coffee')], [of('case'), of('food'), brew]); island(.45, more, [of('home', 'health', 'food'), of('health', 'home'), of('health')], [of('case'), of('home', 'food'), of('health')])
    for i in range(5): run(2.80, -1, -10.4, -5.6, .911 + .38 * i, .38, .34, (['MotorOil'], ['MotorOil', 'WheyJar'], of('car'), of('car', 'home'), of('health', 'home'))[i], .55, 2)
    drinks = [['Pepsi', 'Coke'], ['Sprite', 'Dew'], ['Monster', 'RedBull'], ['CokeBottle', 'PepsiLime'], ['Coke', 'Pepsi'], ['Monster'], ['CokeBottle'], ['Dew', 'Sprite', 'PepsiLime'], ['RedBull', 'Monster'], ['CokeBottle', 'PepsiLime']]
    for k in range(6, 16):                                                                                      # the cooler, from the seventh door on; the beer behind the first six is the game's own, bottle for bottle
        y = -4.54 + .92 * k
        if y + .88 > end + .1: break
        for i in range(5):
            z = .431 + .38 * i; s = drinks[(k - 6) % 10]
            run(2.775, -1, y, y + .88, z, .46, .35, s if i else of('case'), .44 if len(s) > 1 else .9, 6 if i else 3, 2, .09, .03)
    run(-2.99, -1, -8.3 if half > 10 else -6.9, -6.9 if half > 10 else -6.6, 1.121, .30, .4, ['OrbitCup', 'Orbit18', 'Raisinets', 'Butterfinger'], .20, 2, 5, 0)
    return out
if __name__ == '__main__':
    L = []
    for name, half in (('whole', 11), ('small', 7.25)):
        o = layout(half); by = {}; [by.setdefault(q[0], []).append(q[1:]) for q in o]; print(name, len(o), 'things of', len(by), 'sorts'); L.append(f'shop {name}'); [L.extend([f'good {n} {len(v)}'] + ['%g %g %g %g' % q for q in v]) for n, v in by.items()]
    open(sys.argv[2], 'w').write('\n'.join(L) + '\n')
