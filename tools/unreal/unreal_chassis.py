"""Inside Unreal: brings in the coilovers, rods and posts of the suspension page (make_chassis.py) as /Game/Chassis/SM_<thing>, and the material that makes the car see-through there. Part of unreal_all.py; or alone, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_chassis.py\""""
import importlib, json, os, sys
import unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
FOLDER = os.path.join(ROOT, 'unreal', 'Import', 'Chassis'); INTO = '/Game/Chassis'; INFO = json.load(open(os.path.join(FOLDER, 'chassis.json')))
m = Mat('M_Chassis', two_sided=True); m.colour('Colour', (.8, .8, .8, 1)); m.number('Metal0', 1); m.number('Rough0', .3); m.sums('Color = Colour; Metal = Metal0; Rough = Rough0;'); metal = m.m
# The car itself: thin as smoke where one looks straight through it, brighter along its edges. Made of dots that the picture blends into one another, so that it also works for Nanite.
m = Mat('M_XRay', two_sided=True, blend_mode=unreal.BlendMode.BLEND_MASKED, dither_opacity_mask=True); m.away(); m.number('Thin', .05); m.number('Edge', .55); m.sums('float F = saturate(Away); float E = F * F * F; Color = float3(0.02, 0.03, 0.04); Rough = 0.35; Hole = Thin + Edge * E; Glow = float3(0.35, 0.62, 1.0) * (0.6 + 26.0 * E);', dict(Hole=F1, Glow=F3), dict(Hole=P.MP_OPACITY_MASK, Glow=P.MP_EMISSIVE_COLOR))
made = {n: instance('MI_Chassis_' + n, metal, INTO + '/Materials', dict(Metal0=k['metal'], Rough0=k['rough']), dict(Colour=tuple(k['colour']))) for n, k in INFO['skins'].items()}
for x in INFO['things']:
    mesh = unreal.RideEditor.import_parts(os.path.join(FOLDER, f"SM_{x['name']}.rmesh"), f"{INTO}/SM_{x['name']}", False)
    for s in x['slots']: mesh.set_material(mesh.get_material_index(s), made[s])
    assets.save_loaded_asset(mesh)
unreal.log('made what is under the cars')
