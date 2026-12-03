# Sets "Used with Nanite" on the city parent materials (without it every Nanite city mesh renders the default material).
import unreal
mel = unreal.MaterialEditingLibrary
for n in ('M_CityVC', 'M_CityTex', 'M_CityUnlit'):
    m = unreal.load_asset('/Game/City/Materials/' + n)
    m.set_editor_property('used_with_nanite', True)
    mel.recompile_material(m)
    unreal.EditorAssetLibrary.save_loaded_asset(m)
    unreal.log_warning('SB_FIX %s nanite=%s' % (n, m.get_editor_property('used_with_nanite')))
