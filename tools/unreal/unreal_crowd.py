"""The crowd of the race park: takes the MetaHumans that unreal_humans.py has built, dresses sixteen of them as spectators, and keeps each in eight poses as a light model, /Game/World/Crowd. The game puts some eleven thousand of these into the stands (Data/racecrowd.txt) and brings the nearest few to life. After unreal_humans.py (build, dress, note) and unreal_park.py. In the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_crowd.py" [number]        number: only this one of the sixteen, 0 to 15, to have a look first"""
import importlib, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
PLACE = '/Game/World/Crowd'; only = int(sys.argv[1]) if len(sys.argv) > 1 else -1; cap, phone, basic = (unreal.load_asset(p) for p in ('/Game/World/Park/SM_Cap', '/Game/Phone/SM_Phone', '/Game/World/Materials/M_Park'))
if not cap or not basic: raise RuntimeError('the cap is not there yet: unreal_park.py parts comes first')
made = unreal.RideEditor.bake_crowd(cap, phone, only)
if not made: raise RuntimeError('nobody could be taken: build the people first, unreal_humans.py build, dress and note')
# Caps, and hair as one piece: colours of our own.
CAPS = ((.012, .013, .016), (.40, .015, .02), (.60, .59, .56), (.015, .035, .11), (.72, .13, .01), (.10, .13, .07)); HAIR = ((.010, .008, .007), (.028, .016, .010), (.075, .038, .018), (.19, .10, .04), (.34, .21, .10), (.44, .33, .18), (.22, .05, .02), (.26, .26, .26))
hats = [instance(f'MI_Crowd_Cap{k}', basic, PLACE + '/Skins', dict(Rough0=.85, Metal0=0, Worn=.25), dict(Colour=c)) for k, c in enumerate(CAPS)]; hairs = [instance(f'MI_Crowd_Hair{k}', basic, PLACE + '/Skins', dict(Rough0=.46, Metal0=0, Worn=.1), dict(Colour=c)) for k, c in enumerate(HAIR)]
for path in assets.list_assets(PLACE, False):
    name = path.split('/')[-1].split('.')[0]
    if not name.startswith('SM_Fan'): continue
    mesh = unreal.load_asset(path); who = int(name.split('_')[2])
    for slot, m in (('Cap', hats[who * 5 % 6]), ('Hair', hairs[who * 3 % 8])):
        k = mesh.get_material_index(slot)
        if k >= 0: mesh.set_material(k, m)
    assets.save_loaded_asset(mesh)
unreal.log(f'{made} models of spectators are ready')
