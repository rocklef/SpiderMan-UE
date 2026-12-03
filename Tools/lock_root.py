# The original FBX walk / run clips carry root motion (Bip01 travels 1.1-2.1 m a cycle). The crowd moves people itself,
# so every locomotion clip is played in place: force root lock on, under every /fbx person.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/lock_root.py
import unreal
reg = unreal.AssetRegistryHelpers.get_asset_registry()
n = 0
for a in reg.get_assets_by_path('/Game/CityLife/People', recursive=True):
    name = str(a.asset_name)
    if a.asset_class_path.asset_name != 'AnimSequence' or '/fbx/' not in str(a.package_path) + '/':
        continue
    if 'walk' in name or 'run' in name:
        s = a.get_asset()
        s.set_editor_property('force_root_lock', True)
        unreal.EditorAssetLibrary.save_loaded_asset(s)
        n += 1
unreal.log_warning('SB_LOCK root-locked %d locomotion clips' % n)
