"""Inside Unreal: how a low beam spreads its light, for the headlights of every car (World/RideLamps.h, RideBeam). Part of unreal_all.py.
Real ones are no round floodlights: a sharp line just under the horizon, brightest a degree below it, a wide weak carpet to the sides, and little right before the bumper. Written as a lamp maker's file (.ies), which Unreal reads."""
import importlib, math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
def beam(side, up): # degrees; 1 is the brightest spot
    cut = 1 / (1 + math.exp(-(-.57 - up) / .13)); bell = lambda v, w: math.exp(-(v / w) ** 2)
    return cut * (bell(side, 8) * bell(up + 1.3, 1.9) + .24 * bell(side, 21) * bell(up + 2., 4.2) + .035 * bell(side, 38) * bell(up + 6., 11.)) + .004 * bell(side, 30) * bell(up, 14)
down = [k * .25 for k in range(41)] + [10.5 + k * .5 for k in range(40)] + [31. + k for k in range(60)]; round_ = [k * 1.5 for k in range(241)]
rows = lambda v: '\n'.join(' '.join(f'{x:g}' for x in v[k:k + 12]) for k in range(0, len(v), 12))
file = os.path.join(ROOT, 'unreal', 'Import', 'T_Beam.ies'); peak = 1000.
with open(file, 'w') as f:
    f.write(f'IESNA:LM-63-2002\n[TEST] low beam\n[MANUFAC] For a Ride\nTILT=NONE\n1 -1 1 {len(down)} {len(round_)} 1 2 0 0 0\n1 1 1\n{rows(down)}\n{rows(round_)}\n')
    for a in round_: f.write(rows([round(peak * beam(t * math.cos(math.radians(a)), -t * math.sin(math.radians(a))), 3) for t in down]) + '\n')  # a quarter turn round is down
t = unreal.AssetImportTask()
for k, v in dict(filename=file, destination_path=TEXS, destination_name='T_Beam', automated=True, replace_existing=True, save=True).items(): t.set_editor_property(k, v)
tools.import_asset_tasks([t]); made = unreal.load_asset(f'{TEXS}/T_Beam'); print('beam:', type(made).__name__, made.get_editor_property('brightness') if made else 'nothing came in')
