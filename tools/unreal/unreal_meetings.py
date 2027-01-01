"""Makes only those squares of the big map's ground again where two roads meet that are far apart in length, and keeps all others. In the Output Log (Cmd): py "<this repository>/tools/unreal/unreal_meetings.py" """
import unreal
levels, actors = (unreal.get_editor_subsystem(k) for k in (unreal.LevelEditorSubsystem, unreal.EditorActorSubsystem)); levels.load_level('/Game/Maps/World'); land = next(a for a in actors.get_all_level_actors() if a.get_actor_label() == 'Land')
new = dict(reach=0., patch=True, meetings_only=True); old = {k: land.get_editor_property(k) for k in new}
for k, v in new.items(): land.set_editor_property(k, v)
land.bake()
for k, v in old.items(): land.set_editor_property(k, v)
levels.save_current_level()
