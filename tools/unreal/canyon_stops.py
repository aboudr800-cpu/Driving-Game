"""Puts the canyon's stops into its map file, as forest_stops.py does for the forest: two gas stations, a diner above the sea and three places with a view. The file's own two stations are laid out anew.
    python tools/unreal/canyon_stops.py <canyon.ride as export_map.mjs makes it> <canyon.ride to write> <canyon_stops.json to write>"""
from forest_stops import *

def wall(s, most=100.):
    """A low stone wall round the far side of the paving, as far round its ends as `most` degrees, with a pier at each end."""
    r, half = s.deep + .55, s.along - s.deep; n = max(1, round(2 * half / 4.0)); [s.put('WallS', u, s.mid + r - .03, up=0) for u in (np.arange(n) - (n - 1) / 2) * 2 * half / n]; bend = s.deep < 8; step = np.degrees(3.3 / r) if not bend else 20.4
    for e in (-1, 1):
        a0 = 8. if bend else np.degrees(2.0 / r); k = 0
        while a0 + step * k <= most: a = np.radians(a0 + step * k); s.put('WallBend' if bend else 'WallS', e * (half + r * np.sin(a)), s.mid + r * np.cos(a) - (0 if bend else .03), e * np.degrees(a), up=0); k += 1
        a = np.radians(a0 + step * (k - 1) + (step * .5 + 6 if bend else np.degrees(2.35 / r))); s.put('Pier', e * (half + r * np.sin(a)), s.mid + r * np.cos(a), e * np.degrees(a) + 90, up=0)
def bays(s, us, v): [(s.put('StopLog', u, v + 2.4 + s.rng.normal() * .05, s.rng.normal() * 1.5, up=0), s.put('Bay', u + 1.5, v, up=0)) for u in us]
def station(name, i, kind, eye=1):
    """The browser game's station: roof, four pumps and shop on a wide lot, its prices on a tall board."""
    s = Stop(name + ' Gas', i, 1, 44, 24, .55, .62); c, v0 = s.mid - 8.5, s.mid + 17.2; s.put('Canopy' + kind, 0, c, up=0); s.put('DesertShop', 0, v0, up=0); solids.append((*s.at(0, v0), *s.d, 11.2, 5.9)); s.put('Totem' + kind, 37 * eye, s.mid - 18.5, 90, up=0, block=(.7, 1.8))
    for a in (-5.4, 5.4):
        for u in (-4.1, 4.1): s.put('DesertPumps', u, c + a, up=0); solids.append((*s.at(u, c + a), *s.d, 3.1, .7)); s.light(u, c + a * .55, 4.7, 1.9, 13, 0)
        [solids.append((*s.at(u, c + a), *s.d, .42, .42)) for u in (-8.2, 0, 8.2)]
    for u in np.arange(-9, 9.1, 3.0): s.put('Bay', u, v0 - 9.4, up=0)
    [s.light(u, v0 - 6.6, 3.0, .9, 9, 0) for u in (-8, 0, 8)]; s.put('Bin', 7.4, v0 - 6.9, up=0); s.put('Tyre', 13.2, v0 + 1.0, 20); s.put('Barrel', 13.4, v0 + 2.2, 0); s.put('Barrel', 13.0, v0 + 3.0, 70); [s.put('Table', e, v0 - 1, 90) for e in (-18, -23)]; s.put('LampPost', -20.5, v0 - 4.6, 0, up=0); s.light(-20.5, v0 - 4.2, 2.2, .8, 9)
    s.rocks(16, (-52, 52), (s.mid + 27, s.mid + 36), (.5, 1.3), .25); s.photo((-1.5, c - 8.0), 90, (-10.5, c - 14.5, 1.25), (4.5, c + 4, 2.3)); return s
def overlook(s, scopes=(9.2,), seats=(11.8,), most=100.):
    wall(s, most); r = s.mid + s.deep; [s.put('Scope', e * u, r - .55, e * 6, up=0) for u in scopes for e in (-1, 1)]; [s.put('Seat', e * u, r - .7, up=0) for u in seats for e in (-1, 1)]; [views.append((*s.at(u, w), 14)) for u in range(-45, 46, 15) for w in (r + 13, r + 32, r + 54)]
def canyon_rim():
    s = Stop('Canyon Rim', 4744, -1, 20, 5.5, .8, 1.35); overlook(s); s.put('ArchRim', 0, s.mid + 3, up=0); [solids.append((*s.at(e * 3.8, s.mid + 3), *s.d, .7, .65)) for e in (-1, 1)]; [s.light(e * 3.0, s.mid + 3, 4.0, 1., 10) for e in (-1, 1)]
    s.put('Cairn', 26.5, s.mid - 1.4, 0, room=2.5); s.put('Bin', -14.2, s.mid + 4.3, up=0); s.rocks(22, (-30, 30), (s.mid + 9, s.mid + 26), (.7, 1.7), .3); s.photo((0, s.mid + 1.3), 90, (-5.6, s.mid - 9.2, 1.15), (1.2, s.mid + 4.4, 2.3)); return s
def bluff_point():
    s = Stop('Bluff Point', 2520, -1, 30, 22, .5, .62); overlook(s, (3.0, 12.0), (6.5, 16.0), 74); r = s.mid + s.deep; bays(s, np.arange(-7.5, 7.6, 3.0), r - 8.2); s.put('SignBluff', 34.5, s.mid - 17.5, 180 - 20, room=3.5)
    [(s.put('LampPost', u, r - 1.2, 180, up=0), s.light(u, r - 1.7, 2.2, .9, 10)) for u in (-9.3, 9.3)]; s.put('FirePit', -36, s.mid + 14, room=3.5); [s.put('Seat', -36 + 3.0 * np.cos(a), s.mid + 14 + 3.0 * np.sin(a), np.degrees(np.arctan2(-np.cos(a), -np.sin(a)))) for a in (-2.4, -1.57, -.7)]; s.put('Bin', 19.2, r - 3.6, up=0)
    s.rocks(26, (-44, 44), (r + 3, r + 24), (.6, 1.8), .3); s.photo((0, r - 6.0), 62, (-6.5, r - 15.0, 1.2), (4.0, r + 4, 1.1)); return s
def eagle_pass():
    s = Stop('Eagle Pass', 11938, -1, 18, 5.5, .8, 1.3); overlook(s, (7.5,), (10.4,)); s.put('SignEagle', 23.5, s.mid - 2.0, 180 - 18, room=3); s.put('Cairn', -23.5, s.mid - .5, 0, room=2.5); s.rocks(20, (-28, 28), (s.mid + 9, s.mid + 24), (.8, 1.9), .3); s.photo((0, s.mid + 1.2), 78, (-6.0, s.mid - 7.4, 1.2), (3.0, s.mid + 6, 1.7)); return s
def seaside_diner():
    s = Stop('Seaside Diner', 2248, -1, 36, 14, .5, .6, [(0, 42.4, 13, 7, .02), (22, 40, 8, 6, 0)]); v0 = s.mid + s.deep + 5.4; s.put('Diner', 0, v0, up=0); solids.append((*s.at(0, v0), *s.d, 9.4, 3.2)); solids.append((*s.at(0, v0 - 3.9), *s.d, 1.35, .9)); clear.extend((*s.at(u, v0), 6.5) for u in (-6, 0, 6)); s.put('DinerSign', 32.5, s.mid - 11, 90, up=0, block=(.6, 1.9)); [views.append((*s.at(u, w), 13)) for u in range(-42, 43, 14) for w in (v0, v0 + 16, v0 + 34)]
    e = s.mid + s.deep; bays(s, [u for u in np.arange(-16.5, 17, 3.0) if abs(u) > 1.6], e - 3.4); [s.put('Table', u, w, a, room=3) for u, w, a in ((18, v0 - 1, 80), (23.5, v0 + 1.5, 95), (20.5, v0 + 4.4, 70))]; [(s.put('LampPost', u, e + 1.2, 180), s.light(u, e + .7, 2.2, .9, 10)) for u in (-13, 13)]; s.put('Bin', 3.4, e + .5); s.put('Hydrant', -21, e + .8, 180, room=1)
    [s.light(u, v0 - 1.4, 2.35, 1.3, 7) for u in (-6.5, -2.2, 2.2, 6.5)]; [s.light(u, v0 - 4.4, 3.2, .8, 8) for u in (-6, 6)]; s.photo((-7.5, e - 9.0), 80, (-17.5, e - 17.0, 1.2), (1.5, e + 3, 2.6)); s.rocks(14, (-42, 42), (v0 + 10, v0 + 24), (.5, 1.4), .3); return s

if __name__ == '__main__':
    station('Coastline', 3144, 'Coast'); station('Summit', 7441, 'Summit'); seaside_diner(); bluff_point(); canyon_rim(); eagle_pass(); lake(os.path.join(os.path.dirname(LIST), 'SM_Sea.rmesh')); write(((n, .35) for n in ('Seaside Diner', 'Bluff Point', 'Canyon Rim', 'Eagle Pass')))
