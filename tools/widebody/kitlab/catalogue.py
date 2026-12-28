"""One picture of everything in the library, each part on its own: python catalogue.py  ->  catalogue.jpg. The parts are drawn from the recipes named beside them, so the numbers under a picture can be copied from there."""
import sys, time
import numpy as np
from PIL import Image, ImageDraw
from body import *
import kit, view
import skin as fairing

# title, function, recipe, the parts of it to show, from where (out, up, along), what of the car to show with it
SHOW = [('Bolted arch, front', 'arch.bolted', 'apex', ['front flare', 'bolts', 'liners'], (1, .25, -.55), None), ('Bolted arch, rear', 'arch.bolted', 'apex', ['rear flare', 'bolts', 'liners'], (1, .25, .5), None), ('Grown arch, front', 'grow.grown', 'drafts765', ['front arch', 'liners'], (1, .25, -.6), 'front'), ('Grown arch, rear', 'grow.grown', 'drafts765', ['rear arch', 'liners'], (1, .3, -.45), 'rear'),
    ('Vent behind the wheel', 'vents.side_vent', 'apex', ['side vent'], (1, .2, .5), None), ('Louvres over the wheel', 'vents.louvres', 'drafts765', ['louvres'], (.75, .9, -.5), 'top'), ('Splitter with end plate, lip', 'aero.splitter, aero.lip', 'apex', ['splitter', 'lip'], (.6, .55, -1), None), ('Dive plane', 'aero.canard', 'afterburner', ['canards'], (.8, .5, -.8), None), ('Blade and vanes in the intake', 'aero.mouth_blade', 'drafts765', ['mouth'], (.45, .3, -1), None),
    ('Sill and skirt', 'aero.sill, aero.skirt', 'apex', ['sill', 'skirt'], (1, .45, .55), None), ('Vane on the skirt', 'aero.vane', 'drafts765', ['skirt', 'vane'], (1, .35, -.45), None), ('Tray and corner', 'aero.tray, aero.corner', 'apex', ['tray', 'corner'], (.9, .4, .8), None), ('Exhaust panel and pipes', 'aero.exhaust_panel, aero.pipes', 'apex', ['valance', 'exhausts'], (.45, .25, 1), None), ('Diffuser, boxed, with rain light', 'aero.boxed_diffuser', 'apex', ['fins', 'rain light'], (.4, .12, 1), None), ('Diffuser, open', 'aero.diffuser', 'drafts765', ['diffuser'], (.45, .10, 1), None),
    ('Wing, end plates, swan necks', 'wing.wing, endplates, necks', 'apex', ['wing', 'endplates', 'necks'], (.8, .35, .9), None), ('Neck and foot', 'wing.necks', 'apex', ['necks'], (.9, .45, .6), None), ('Low wide wing on stands', 'wing.low_wing', 'drafts765', ['wing', 'stands'], (.8, -.12, -1), None), ('Ducktail', 'wing.ducktail', 'apex', ['ducktail'], (.6, .45, 1), None), ('Blades behind the wheel', 'vents.corner_vanes', 'afterburner', ['corner vanes'], (1, .15, .75), None), ('Diffuser with fins, screen, rain light', 'aero.diffuser, aero.screen', 'afterburner', ['diffuser', 'screen', 'rain light'], (.45, .12, 1), None), ('Splitter rods', 'aero.stays', 'afterburner', ['stays'], (.6, .3, -1), None), ('Wing with a second element', 'wing.wing, endplates, necks', 'afterburner', ['wing', 'endplates', 'necks'], (.8, .35, .9), None), ('Bolt and washer', 'surf.bolt', 'apex', ['one bolt'], (1, .3, -.3), None)]

if __name__ == '__main__':
    t = time.time(); kits = {}
    sys.path.append(f'{HERE}/../afterburner')
    for n in ('apex', 'drafts765', 'afterburner'): R = __import__('recipe' if n == 'afterburner' else 'recipes.' + n, fromlist=['KIT']).KIT; kits[n] = kit.build(R, None, draft=True, own=vars(__import__('own')) if n == 'afterburner' else None)
    w, h, cols = 480, 300, 5; out = Image.new('RGB', (cols * w, -(-len(SHOW) // cols) * (h + 34)), '#121315'); d = ImageDraw.Draw(out)
    for i, (title, fn, src, names, way, body) in enumerate(SHOW):
        k = kits[src]; meshes, count = [], 0; D = k.M.normals()
        for (part, mat, choice), (P, I) in k.M.bypart().items():
            if part not in names and not (names == ['one bolt'] and part == 'bolts') or mat == 'contact': continue
            if part == 'liners' or part == 'bolts': z = k.z[0 if 'front' in names[0] or names == ['one bolt'] else 1]; I = I[abs(P[I][..., 2].mean(1) - z) < .62]
            if names == ['one bolt']: q = P[I].mean(1); I = I[np.linalg.norm(q - q[0], axis=1) < .02]
            count += 0 if part == 'liners' else len(I)
            for s in (1, -1) if P[I][..., 0].min() < .3 and names[0] not in ('necks', 'side vent') else (1,): meshes.append((P * [s, 1, 1], D[mat, choice] * [s, 1, 1], I, mat))
        meshes += [(p, n, i, m) for m, p, n, u, i in k.WHOLE if 'rain light' in names]; B = np.concatenate([p[i].reshape(-1, 3) for p, n, i, _ in meshes])
        if body: m = B.mean(0); near = np.linalg.norm(k.P[k.I].mean(1) - m, axis=1) < .85; g = np.minimum.reduce([k.keep(k.P), .70 - np.linalg.norm(k.P - m, axis=1), k.P[:, 0] - .3]); p, n, j = fairing.clip((k.P, k.N, k.I[near]), g); meshes.append((p, n, j, 'paint')); B = np.concatenate([B, p[j].reshape(-1, 3)]) if body != 'top' else B
        lo, hi = B.min(0), B.max(0); c = (lo + hi) / 2; v = unit(np.array(way, float)); f = unit(-v); r = unit(np.cross(f, [0, 1., 0])); u = np.cross(r, f); q = B[:: max(1, len(B) // 20000)] - c; k_ = np.tan(np.radians(11)); far = max((abs(q @ r) / (k_ * w / h) - q @ f).max(), (abs(q @ u) / k_ - q @ f).max()) * 1.06
        im = Image.fromarray(view.View(meshes, ground=lo[1] - (.02 if hi[1] < .8 else .5)).shoot(c + v * far, c, 22, w, h, rays=5, color='gray')); x, y = i % cols * w, i // cols * (h + 34); out.paste(im, (x, y)); d.text((x + 8, y + h + 4), title, fill='#eef'); d.text((x + 8, y + h + 17), f'{fn}   from {"../afterburner/recipe" if src == "afterburner" else "recipes/" + src}.py   ' + (f'{count} triangles a side' if count else 'no parts: the car\'s own panels'), fill='#889'); print(title, count, '%.0f s' % (time.time() - t))
    out.save(f'{HERE}/catalogue.jpg', quality=88)
