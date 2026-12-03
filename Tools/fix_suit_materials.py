# The glTF suit materials are non-metallic (metallicFactor 0) but their packed metal/roughness textures carry ~1.0 in
# the metal channel; make sure every imported material instance multiplies it by 0, as the source file intends.
# run: UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/fix_suit_materials.py
import unreal

FOLDER = '/Game/Characters/Spiderman/spiderman/Materials'
mel = unreal.MaterialEditingLibrary
for path in unreal.EditorAssetLibrary.list_assets(FOLDER, recursive=False):
    mi = unreal.load_asset(path)
    if not isinstance(mi, unreal.MaterialInstanceConstant):
        continue
    before = mel.get_material_instance_scalar_parameter_value(mi, 'MetallicFactor')
    mel.set_material_instance_scalar_parameter_value(mi, 'MetallicFactor', 0.0)
    mel.update_material_instance(mi)
    unreal.EditorAssetLibrary.save_loaded_asset(mi)
    unreal.log_warning('SB_FIX %s MetallicFactor %s -> 0' % (mi.get_name(), before))
