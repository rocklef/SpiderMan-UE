# City Sample Vehicles (Epic, Fab; cars + vans copied from the launcher vault into /Game/CitySampleVehicles): give each
# body (SM_*_No_Wheel) one box collision so Spider-Man can land on roofs, the way the old traffic models worked.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/prep_csv_vehicles.py
import unreal
reg = unreal.AssetRegistryHelpers.get_asset_registry()
for a in reg.get_assets_by_path('/Game/CitySampleVehicles', recursive=True):
    p = str(a.package_name)
    if a.asset_class_path.asset_name != 'StaticMesh' or not p.endswith('_No_Wheel'):
        continue
    sm = a.get_asset()
    unreal.EditorStaticMeshLibrary.remove_collisions(sm)
    unreal.EditorStaticMeshLibrary.add_simple_collisions(sm, unreal.ScriptCollisionShapeType.BOX)
    unreal.EditorAssetLibrary.save_loaded_asset(sm)
    unreal.log_warning('SB_CSVPREP box collision on ' + p)
