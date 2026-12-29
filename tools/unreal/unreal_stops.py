"""Puts the forest's stops into the level: their buildings and things, with their materials. After forest_stops.py and stop_parts.py, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_stops.py" <forest_stops.json> [land]        land: also makes the squares of land and road again that the stops changed"""
import importlib, json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
FOLDER = os.path.join(ROOT, 'unreal', 'Import', 'StopParts'); PLACE = '/Game/World/Stops'; INFO = json.load(open(os.path.join(FOLDER, 'parts.json'))); LIST = json.load(open(sys.argv[1])); actors, levels = (unreal.get_editor_subsystem(k) for k in (unreal.EditorActorSubsystem, unreal.LevelEditorSubsystem))
levels.load_level('/Game/Maps/Forest'); T['T_Macro'], T['T_Rock_C'], T['T_Rock_M'] = (unreal.load_asset(f'{TEXS}/{k}') for k in ('T_Macro', 'T_Rock_C', 'T_Rock_M')); mean = 'float3(%s)' % ', '.join(f'{v:.5f}' for v in json.load(open(os.path.join(PICTURES, 'surfaces.json')))['Rock']['mean'])
pictures(FOLDER, PLACE + '/Pictures', [f'T_{s}_{k}' for s in INFO['skins'] for k in 'CM'])
m = Mat('M_Block'); at = m.uv(1.3); [m.picture('Scan' + k, 'T_Rock_' + k, at) for k in 'CM']; m.picture('Macro', 'T_Macro', m.world('rg', 13.)); m.wet(); m.sums(f'Color = S.Built(ScanC, ScanM, {mean}, float3(0.20, 0.19, 0.17), Macro, 0.5, 0.7, Wet, Normal, Rough, Spec, Shade);'); block = m.m
wood = unreal.load_asset(f'{MATS}/M_Bark'); skins = {s: instance('MI_Stop_' + s, wood, PLACE + '/Materials', dict(Mossy=.35 if s in ('Shakes', 'Log') else .12), maps=dict(Map=T[f'T_{s}_C'], More=T[f'T_{s}_M'])) for s in INFO['skins']}
skins['Stone'] = block; skins['Pane'] = instance('MI_Stop_Pane', unreal.load_asset(f'{MATS}/M_CarGlass'), PLACE + '/Materials', dict(Tint=.1)); meshes = {}
for x in INFO['models']:
    glass = x['slots'] == ['Pane']; mesh = unreal.RideEditor.import_parts(os.path.join(FOLDER, x['file'] + '.rmesh'), f"{PLACE}/{x['file']}", False, not glass)
    for s in x['slots']: mesh.set_material(mesh.get_material_index(s), skins[s])
    assets.save_loaded_asset(mesh); meshes[x['file'][3:]] = mesh
for a in actors.get_all_level_actors():
    if 'RideStop' in [str(t) for t in a.tags]: actors.destroy_actor(a)
for name, x, y, z, turn, size in LIST['things']:
    for part in (name, name + 'Glass'):
        if part not in meshes: continue
        a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * 100, z * 100, y * 100), unreal.Rotator(roll=0, pitch=0, yaw=turn)); a.set_actor_scale3d(unreal.Vector(size, size, size)); a.set_actor_label(part); a.set_folder_path('Stops'); a.tags = ['RideStop']; c = a.static_mesh_component; c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION); c.set_static_mesh(meshes[part])
have = {a.get_actor_label(): a for a in actors.get_all_level_actors()}; V = lambda k: [unreal.Vector(*v) for v in LIST[k]]
have['Forest'].set_editor_property('clearings', V('clear')); have['Forest'].set_editor_property('views', V('views'))
if sys.argv[2:] == ['land']:
    land = have['Land']; land.set_editor_property('patch', True)
    for point in LIST['points']: land.set_editor_property('around_point', point); land.set_editor_property('reach', 130.); land.bake()
levels.save_current_level(); unreal.log(f"{len(LIST['things'])} things stand at the forest's stops")
