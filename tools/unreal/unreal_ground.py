"""Makes only those squares of the big map's ground again that tools/world/changed.py has found to be different, and keeps all others. For build.mjs; by hand in the Output Log (Cmd): py "<this repository>/tools/unreal/unreal_ground.py" """
import json, os, unreal
R = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'unreal', 'Import', 'ground.json')))
if R['how'] == 'all': raise RuntimeError('all of the ground is different: unreal_world.py gt2rs 3 3')
if R['how'] == 'spots':
    levels, actors = (unreal.get_editor_subsystem(k) for k in (unreal.LevelEditorSubsystem, unreal.EditorActorSubsystem)); levels.load_level('/Game/Maps/World'); land = next(a for a in actors.get_all_level_actors() if a.get_actor_label() == 'Land'); old = {k: land.get_editor_property(k) for k in ('patch', 'around_point', 'reach')}
    land.set_editor_property('patch', True)
    for point, reach in R['spots']: land.set_editor_property('around_point', point); land.set_editor_property('reach', reach); land.bake()
    for k, v in old.items(): land.set_editor_property(k, v)
    levels.save_current_level(); unreal.log(f"the ground at {len(R['spots'])} places is new")
