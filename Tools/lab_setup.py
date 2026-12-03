# Asset Lab materials (/Game/AssetLab): a light grey floor with a 1 m grid, plain white for the cyclorama, and red / white
# for the 1.8 m height pole.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/lab_setup.py
import unreal

DST = '/Game/AssetLab'
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()


def fresh(name):
    if eal.does_asset_exist('%s/%s' % (DST, name)):
        eal.delete_asset('%s/%s' % (DST, name))
    return at.create_asset(name, DST, unreal.Material, unreal.MaterialFactoryNew())


def flat(name, rgb, rough):
    m = fresh(name)
    c = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0)
    c.set_editor_property('constant', unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1))
    r = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 200)
    r.set_editor_property('r', rough)
    mel.connect_material_property(c, '', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(r, '', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)


def grid():
    m = fresh('M_LabFloor')
    wp = mel.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -700, 0)
    c = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 0)
    c.set_editor_property('code', 'float2 f = frac(WP.xy / 100.0); float2 g = frac(WP.xy / 500.0);\n'
                                  'float line = (min(f.x, f.y) < 0.008 || max(f.x, f.y) > 0.992) ? 1.0 : 0.0;\n'
                                  'float major = (min(g.x, g.y) < 0.003 || max(g.x, g.y) > 0.997) ? 1.0 : 0.0;\n'
                                  'return lerp(float3(0.78, 0.78, 0.78), float3(0.42, 0.42, 0.45), max(line * 0.7, major));')
    c.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ci = unreal.CustomInput()
    ci.set_editor_property('input_name', 'WP')
    c.set_editor_property('inputs', [ci])
    mel.connect_material_expressions(wp, '', c, 'WP')
    r = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 200)
    r.set_editor_property('r', 0.75)
    mel.connect_material_property(c, '', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(r, '', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)


grid()
flat('M_LabWhite', (0.82, 0.82, 0.82), 0.8)
flat('M_LabRed', (0.7, 0.05, 0.04), 0.5)
unreal.log_warning('SB_LABSETUP done')
