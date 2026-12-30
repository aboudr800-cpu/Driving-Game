"""Makes the road and the land round some road points again and leaves all other squares as they are: after a change in World/RideMesh that only shows there. In the Output Log (Cmd):
    unreal_again.py canyon tunnels      or      unreal_again.py highway 2924 3493 4108-4392"""
import sys, unreal
MAP = sys.argv[1]; levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
TUNNELS = dict(canyon='3827-4034 4179-4344 4387-4560 8076-8137 8882-8948 8965-8996 9036-9069 9083-9136 9192-9364 9904-9948 10324-10528 10838-10972 11334-11359 12421-12686 12770-12800 12993-13018 13640-13898 13929-13988',
    highway='2924-3493 4108-4392 4513-4909 5117-5619 5877-6085 6288-6328 7586-7779 7870-7933 8042-8145 8218-8392 8557-8610 8898-9008 9619-9659 9946-10024')
step = dict(canyon=36, highway=27, forest=54)[MAP]; points = []  # about 108 metres
for w in (TUNNELS[MAP].split() if sys.argv[2:] == ['tunnels'] else sys.argv[2:]):
    a, _, b = w.partition('-'); a, b = int(a), int(b or a); points += [*range(a, b, step), b]
levels.load_level('/Game/Maps/' + MAP.capitalize()); land = next(a for a in actors.get_all_level_actors() if a.get_actor_label() == 'Land'); kept = {k: land.get_editor_property(k) for k in ('patch', 'around_point', 'reach')}
land.set_editor_property('patch', True); land.set_editor_property('reach', 60.)
for p in points: land.set_editor_property('around_point', p); land.bake()
for k, v in kept.items(): land.set_editor_property(k, v)
levels.save_current_level(); unreal.log(f'{MAP}: the land round {len(points)} points is new')
