# Creates /Game/Maps/City: every imported browser-city mesh (/Game/City/<category>/*) as a static mesh actor at the
# origin (the export baked world positions in), the sky / sun / fog from GreyboxCity (geometry off), and a PlayerStart
# at the browser game's spawn point.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/make_city_map.py
import unreal

MAP = '/Game/Maps/City'
SPAWN = (250.0, 0.0, 170.3)   # browser world.spawn (three.js metres, Y up)

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if unreal.EditorAssetLibrary.does_asset_exist(MAP):   # rebuild in place (re-creating an existing map fails)
    les.load_level(MAP)
    for a in eas.get_all_level_actors():
        eas.destroy_actor(a)
else:
    les.new_level(MAP)

reg = unreal.AssetRegistryHelpers.get_asset_registry()
meshes = [a for a in reg.get_assets_by_path('/Game/City', recursive=True) if a.asset_class_path.asset_name == 'StaticMesh']
placed = 0
for a in meshes:
    sm = a.get_asset()
    if not sm:
        continue
    act = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    if not act:
        continue
    act.static_mesh_component.set_static_mesh(sm)
    act.set_actor_label(str(a.asset_name))
    act.set_folder_path('City/' + str(a.package_path).split('/')[3])
    placed += 1
unreal.log_warning('SB_MAP placed %d of %d meshes' % (placed, len(meshes)))

city_cls = unreal.load_class(None, '/Script/Spiderbench.GreyboxCity')
sky = eas.spawn_actor_from_class(city_cls, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
sky.set_editor_property('greybox_geometry', False)   # (editor property set -> construction reruns, boxes cleared)
# glTF (x, y, z) metres -> Unreal (x, z, y) centimetres (Interchange swaps Y / Z)
x, y, z = SPAWN
eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(x * 100, z * 100, y * 100 + 120), unreal.Rotator(0, 0, 0))
les.save_current_level()
unreal.log_warning('SB_MAP City saved with %d city meshes' % len(meshes))
