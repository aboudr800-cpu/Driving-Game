"""What is special to Afterburner: parts and changes no other kit has. Every function here can be named in recipe.py's list of parts: it is given the kit (kitlab/kit.py) and its numbers."""
import numpy as np
from shapes import *


def closing(k, x=(.915, .735), y=.252, top=.2405, foot=.1262, back=.012):
    """The wall that closes the rear bumper down to the tray, a finger's breadth in from the painted ledge above it: it runs on under the bumper and dies out where the diffuser's roof has climbed up to it. x: from and to, y: the height at which the bumper is asked how far back it reaches."""
    from aero import band; roofy, _, half = k.roof; xe = np.linspace(*x, 20); ze = k.skin.rays(np.stack([xe, 0 * xe + y, 0 * xe + 3.], 1), [0, 0, -1.])[0][:, 2]; ok = np.isfinite(ze) & (ze > 1.7); c = np.polyfit(xe[ok], ze[ok], 3); q = np.stack([xe - .004, np.polyval(c, xe) - back], 1); e = q[-1]; p = resample(np.concatenate([q[:-1], smooth_poly([e, e + [-.070, .040], e + [-.175, .055]], .2, soft=.01)]), .010, .02)
    k.M.part = 'corner'; y0 = np.maximum(foot, np.where(p[:, 0] < half, roofy(p[:, 0], p[:, 1]) + .0015, 0)); s = np.linspace(0, 1, len(p)); y1 = top - (top - y0 - .006) * step(.66, 1, s); on = y1 > y0 + .004; band(k.M, p[on], y0[on], y1[on], back=.05 - .04 * step(.6, 1, s[on]), rake=.012 * (1 - step(.66, 1, s[on])), soft=np.minimum(.010, (y1 - y0)[on] * .4))
