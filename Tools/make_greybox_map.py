# Creates /Game/Maps/Greybox: the procedural greybox city (with its own sun / sky / fog) and a PlayerStart at the
# midtown intersection, facing north up the avenue.
# run: UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/make_greybox_map.py
import unreal

MAP = '/Game/Maps/Greybox'

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if unreal.EditorAssetLibrary.does_asset_exist(MAP):
    les.load_level(MAP)
else:
    les.new_level(MAP)

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for a in eas.get_all_level_actors():
    eas.destroy_actor(a) if a.get_class().get_name() in ('GreyboxCity', 'PlayerStart') else None

city_cls = unreal.load_class(None, '/Script/Spiderbench.GreyboxCity')
eas.spawn_actor_from_class(city_cls, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 120), unreal.Rotator(0, 0, 0))
les.save_current_level()
unreal.log('SPIDER_MAP saved ' + MAP)
