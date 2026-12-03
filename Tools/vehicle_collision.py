# Box collision on every traffic model (/Game/CityLife/Vehicles): CityLife's instanced cars block the pawn (he can land on
# them) but stay out of the visibility / camera channels (webs and the camera ignore cars).
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/vehicle_collision.py
import unreal
reg = unreal.AssetRegistryHelpers.get_asset_registry()
sub = unreal.EditorStaticMeshLibrary   # (the editor subsystem is not up in a commandlet)
n = 0
for a in reg.get_assets_by_path('/Game/CityLife/Vehicles', recursive=True):
    if a.asset_class_path.asset_name != 'StaticMesh':
        continue
    m = a.get_asset()
    sub.remove_collisions(m)
    sub.add_simple_collisions(m, unreal.ScriptCollisionShapeType.BOX)
    unreal.EditorAssetLibrary.save_loaded_asset(m)
    n += 1
    unreal.log_warning('SB_VCOL %s boxes=%d' % (m.get_name(), sub.get_simple_collision_count(m)))
unreal.log_warning('SB_VCOL done %d' % n)
