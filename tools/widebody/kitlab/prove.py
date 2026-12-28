"""Does the library draw what was drawn by hand? Builds the M4 kit's parts from recipes/apex.py and measures how far their surfaces lie from the finished file, part by part and both ways.
    python prove.py ../apex/kit/apex.bin [--pictures out.jpg]"""
import sys
import numpy as np
from body import *
import kit, check
from recipes.apex import KIT

if __name__ == '__main__':
    shot = sys.argv[sys.argv.index('--pictures') + 1] if '--pictures' in sys.argv else None; k = kit.build(KIT, f'{WORK}/prove.bin' if shot else None, draft=True); done = check.read(sys.argv[1]); was = {}
    for p in done['parts']: was.setdefault((p['mat'], p.get('set', '')), []).append((p['P'], p['N'], p['I']))
    print('%-28s %9s %9s %9s %9s   (millimetres between the surfaces; the finished file was thinned out and rounded to .08 mm)' % ('', 'half', '95%', '99%', 'most')); skins = {m: Skin(*fuse(v)[:3]) for m, v in was.items()}
    for (part, mat, choice), (P, I) in sorted(k.M.bypart().items()):
        if (mat, choice) not in skins or mat in ('contact', 'dark'): continue
        c = P[I]; w = np.random.default_rng(1).dirichlet((1, 1, 1), 1500); a = np.linalg.norm(np.cross(c[:, 1] - c[:, 0], c[:, 2] - c[:, 0]), axis=1); q = (c[np.random.default_rng(2).choice(len(c), 1500, p=a / a.sum())] * w[..., None]).sum(1); d = skins[mat, choice].near(q, .05); print('%-28s %9.2f %9.2f %9.2f %9.2f' % (part + ', ' + mat, *(1e3 * np.percentile(d, v) for v in (50, 95, 99, 100))), '' if d.max() < .004 else '  at %.2f %.2f %.2f' % tuple(q[d.argmax()]))
    if shot: # both side by side, from six places
        import view; from PIL import Image, ImageDraw; V = k.sheet['views']; names = 'arch_front arch_rear nose back wing rear'.split(); o = Image.new('RGB', (6 * 480, 2 * 286)); d = ImageDraw.Draw(o)
        for r, (file, text) in enumerate(((sys.argv[1], 'the finished M4 kit, drawn by hand'), (f'{WORK}/prove.bin', 'the same out of the library'))):
            K = check.read(file); K.setdefault('axles', k.z); S = view.View(view.dressed(k.head, k.car.parts, K, 'wing'), ground=K['low']); d.text((8, r * 286 + 2), text, fill='#fd6'); [o.paste(Image.fromarray(S.shoot(*V[n], w=480, h=270)), (i * 480, r * 286 + 16)) for i, n in enumerate(names)]
        o.save(shot, quality=90)
