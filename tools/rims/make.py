import sys, time; from catalog import *; from cnc import Cut
def build(name, f, out='cat'):
    s = S[name]; W = .262 if f == 'F' else .308; depth = s.depth[f != 'F']; inset = (.046 if f == 'F' else .082) if s.multi else s.inset; zl = W / 2 + .001; zo = zl - inset; t = time.time(); r = Made(s, zo, depth, (0, 1)); c = Cut(s, zo, depth, 1.2); c.measure(); face = c.build(); zh = zo - depth; zd = zh - .058; q = caliper(zd, turn=np.radians(72 if f == 'F' else -72), half=.056); lo = 0
    while r.at(q[0] - [0, 0, lo]).min() < .004: lo += .001
    zd -= lo; q = (q[0] - [0, 0, lo],) + q[1:]; (so, tr, si), (a, b, e) = tyre3(zl, W), disc3(zd)
    T = {'face': face, 'barrel': turn(lathe(barrel(zl, W, step=(lip3(zl, zo)) if s.multi else None), 128)), 'side': so, 'tread': tr, 'back': si, 'disc': a, 'discback': b, 'vent': e, 'bell': bell(zd), 'caliper': q}
    if s.lock: T['lock'] = lock(zh - .008)
    else: T['lugs'] = bolts(None, 5, .056, np.pi / 5, zh - .0165, .0074, .015); T['cap'] = cap(zh - .0035)
    if s.bolts: T['ring'] = bolts(None, s.bolts, .2140, np.pi / s.bolts, zo + .0002, .0034, .0036)
    if s.face_bolts: n, R = s.face_bolts; ringp = turn(lathe(fillet([(.2480, zl - .012, 0), (.2480, zl + .0050, .0015), (.2615, zl + .0050, .0015), (.2670, zl - .0010, .002), (.2670, zl - .008, 0)], 3), 128)); T['ring'] = bolts(None, n, R, 0, zl + .0050, .0046, .0050); T['bead'] = ringp
    save(f'{out}/{fin(name)}{f}.bin', T); print(name, f, 'face', len(face[1]), 'brakes back %d mm' % (lo * 1000), 'gap %.1f mm' % (r.at(q[0]).min() * 1000), round(time.time() - t, 1), 's', flush=True)
if __name__ == '__main__':
    k, m = int(sys.argv[1]), int(sys.argv[2]); ends = sys.argv[3] if len(sys.argv) > 3 else 'F'; only = sys.argv[4].split(',') if len(sys.argv) > 4 else list(S)
    for i, n in enumerate(only):
        if i % m == k:
            for f in ends:
                try: build(n, f)
                except Exception as e: print('FAILED', n, f, repr(e)[:200], flush=True)
