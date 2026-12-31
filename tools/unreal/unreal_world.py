"""The big map in Unreal, one step after the other: its level, the whole ground, stops, city, race park and casino. After prepare.mjs world, unreal_all.py, unreal_traffic.py and unreal_homes.py, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_world.py" [car] [first step] [last step]        for example: gt2rs 1 2        or, to go on after something went wrong: gt2rs 6
Steps 1 and 2 make only the ground round the start: press Play and look before going on; step 3 then makes all of it, some seven thousand meshes, which may take an hour or more."""
import os, sys, unreal
HERE = os.path.dirname(os.path.abspath(__file__)); car = sys.argv[1] if len(sys.argv) > 1 else 'gt2rs'; begin = int(sys.argv[2]) if len(sys.argv) > 2 else 1; last = int(sys.argv[3]) if len(sys.argv) > 3 else 99
def ground():
    levels, actors = (unreal.get_editor_subsystem(k) for k in (unreal.LevelEditorSubsystem, unreal.EditorActorSubsystem)); levels.load_level('/Game/Maps/World'); land = next(a for a in actors.get_all_level_actors() if a.get_actor_label() == 'Land'); land.set_editor_property('reach', 0.); land.bake(); levels.save_current_level()
STEPS = [('unreal_park.py', ['parts']), ('unreal_scene.py', ['evening', 'world', '781', car]), (ground, []), ('unreal_stops.py', [os.path.join(HERE, '..', '..', 'unreal', 'Import', 'StopParts', 'world_stops.json')]), ('unreal_city.py', ['world']), ('unreal_park.py', ['world']), ('unreal_casino.py', ['world'])]
for k, (script, more) in enumerate(STEPS, 1):
    if not begin <= k <= last: continue
    unreal.log(f'big map, step {k} of {len(STEPS)}: {script if isinstance(script, str) else "the ground"}')
    if callable(script): script(); continue
    path = os.path.join(HERE, script); sys.argv = [path, *more]; exec(compile(open(path, encoding='utf-8').read(), path, 'exec'), {'__file__': path, '__name__': '__main__'})
