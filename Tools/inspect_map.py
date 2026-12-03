# Prints how many actors of each class /Game/Maps/City holds.
import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level('/Game/Maps/City')
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
counts = {}
for a in eas.get_all_level_actors():
    k = a.get_class().get_name()
    counts[k] = counts.get(k, 0) + 1
unreal.log_warning('SB_INSPECT ' + ', '.join('%s=%d' % kv for kv in sorted(counts.items())))
w = unreal.EditorLevelLibrary.get_editor_world()
unreal.log_warning('SB_INSPECT world=%s' % w.get_path_name())
