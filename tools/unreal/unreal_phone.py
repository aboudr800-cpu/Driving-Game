"""Inside Unreal: brings in the phone of make_phone.py with its materials, as /Game/Phone/SM_Phone. Part of unreal_all.py. Its screen glows with whatever texture the game puts into Picture (Game/RideFoot.cpp)."""
import importlib, os, sys
import unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
FILE = os.path.join(ROOT, 'unreal', 'Import', 'Phone', 'SM_Phone.rmesh')
def plain(name, colour, rough, metal=0., spec=.5, **props): m = Mat(name, used_with_nanite=False, **props); m.sums(f'Color = float3({colour}); Rough = {rough}; Metal = {metal}; Spec = {spec};'); return m.m
kinds = dict(metal=plain('M_PhoneMetal', '0.50, 0.475, 0.44', .24, 1.), back=plain('M_PhoneBack', '0.030, 0.032, 0.036', .36), glass=plain('M_PhoneGlass', '0.004, 0.004, 0.005', .03), coat=plain('M_PhoneCoat', '0.055, 0.030, 0.17', .04, .85), dark=plain('M_PhoneDark', '0.006, 0.006, 0.007', .55), seam=plain('M_PhoneSeam', '0.010, 0.010, 0.010', .6), flash=plain('M_PhoneFlash', '0.62, 0.56, 0.38', .22), plastic=plain('M_PhonePlastic', '0.27, 0.255, 0.235', .42))
# the glass over the lenses is nothing but a reflection
m = Mat('M_PhoneLens', used_with_nanite=False, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING); m.sums('Color = 0.0; Rough = 0.03; Hole = 0.08;', dict(Hole=F1), dict(Shade=None, Hole=P.MP_OPACITY)); kinds['lens'] = m.m
# the screen: as bright next to the world as a good one is, by day and by night, since a phone follows the light too; and glass on top, which mirrors the sky at a glancing angle
m = Mat('M_PhoneScreen', used_with_nanite=False); m.map('Picture', f'{TEXS}/T_White_C'); m.give('Eye', m.node('EyeAdaptationInverse')); m.number('Lit', 1.); m.number('Bright', .85); m.sums('Color = 0.004; Rough = 0.04; Glow = Picture.rgb * Lit * Bright * Eye;', dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR)); kinds['screen'] = m.m
mesh = unreal.RideEditor.import_parts(FILE, '/Game/Phone/SM_Phone', False)
for s, k in kinds.items(): mesh.set_material(mesh.get_material_index(s), k)
assets.save_loaded_asset(mesh); unreal.log('made the phone')
