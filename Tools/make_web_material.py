# /Game/FX/M_Web: the web strand material (SpiderCharacter's spline-mesh web). Pearly off-white with a twisted-fibre
# spiral along the strand (scalar "Tiles" = spiral turns over the strand's length, set per frame from its length).
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/make_web_material.py
import unreal
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
PATH = '/Game/FX/M_Web'
if eal.does_asset_exist(PATH):
    m = unreal.load_asset(PATH); mel.delete_all_material_expressions(m)
else:
    m = at.create_asset('M_Web', '/Game/FX', unreal.Material, unreal.MaterialFactoryNew())
E = lambda cls, x, y: mel.create_material_expression(m, cls, x, y)
uv = E(unreal.MaterialExpressionTextureCoordinate, -900, 0)
u = E(unreal.MaterialExpressionComponentMask, -750, 0); u.set_editor_property('r', True); u.set_editor_property('g', False)
v = E(unreal.MaterialExpressionComponentMask, -750, 100); v.set_editor_property('r', False); v.set_editor_property('g', True)
mel.connect_material_expressions(uv, '', u, ''); mel.connect_material_expressions(uv, '', v, '')
tiles = E(unreal.MaterialExpressionScalarParameter, -900, 200); tiles.set_editor_property('parameter_name', 'Tiles'); tiles.set_editor_property('default_value', 20.0)
vt = E(unreal.MaterialExpressionMultiply, -600, 120); mel.connect_material_expressions(v, '', vt, 'A'); mel.connect_material_expressions(tiles, '', vt, 'B')
u3 = E(unreal.MaterialExpressionMultiply, -600, 0); mel.connect_material_expressions(u, '', u3, 'A'); u3.set_editor_property('const_b', 3.0)   # 3 twisted fibres round the strand
sp = E(unreal.MaterialExpressionAdd, -450, 60); mel.connect_material_expressions(u3, '', sp, 'A'); mel.connect_material_expressions(vt, '', sp, 'B')
fr = E(unreal.MaterialExpressionFrac, -320, 60); mel.connect_material_expressions(sp, '', fr, '')
# fibre profile: bright crest, darker groove between fibres
sub = E(unreal.MaterialExpressionSubtract, -200, 60); mel.connect_material_expressions(fr, '', sub, 'A'); sub.set_editor_property('const_b', 0.5)
ab = E(unreal.MaterialExpressionAbs, -80, 60); mel.connect_material_expressions(sub, '', ab, '')
groove = E(unreal.MaterialExpressionMultiply, 40, 60); mel.connect_material_expressions(ab, '', groove, 'A'); groove.set_editor_property('const_b', 2.0)
dark = E(unreal.MaterialExpressionConstant3Vector, 40, -120); dark.set_editor_property('constant', unreal.LinearColor(0.52, 0.55, 0.6, 1))
light = E(unreal.MaterialExpressionConstant3Vector, 40, -220); light.set_editor_property('constant', unreal.LinearColor(0.93, 0.94, 0.96, 1))
col = E(unreal.MaterialExpressionLinearInterpolate, 220, -120)
mel.connect_material_expressions(light, '', col, 'A'); mel.connect_material_expressions(dark, '', col, 'B'); mel.connect_material_expressions(groove, '', col, 'Alpha')
mel.connect_material_property(col, '', unreal.MaterialProperty.MP_BASE_COLOR)
rough = E(unreal.MaterialExpressionConstant, 220, 60); rough.set_editor_property('r', 0.42)
mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
spec = E(unreal.MaterialExpressionConstant, 220, 140); spec.set_editor_property('r', 0.55)
mel.connect_material_property(spec, '', unreal.MaterialProperty.MP_SPECULAR)
# a faint pearly rim so the thin strand still reads against bright sky
fres = E(unreal.MaterialExpressionFresnel, 40, 260)
glow = E(unreal.MaterialExpressionMultiply, 220, 260); mel.connect_material_expressions(fres, '', glow, 'A'); glow.set_editor_property('const_b', 0.35)
mel.connect_material_property(glow, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
m.set_editor_property('used_with_spline_meshes', True)
mel.recompile_material(m)
eal.save_loaded_asset(m)
unreal.log_warning('SB_WEB material saved')
