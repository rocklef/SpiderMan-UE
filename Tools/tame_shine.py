# In direct sun the suit turned pale lavender and Rhino's armour went chrome. Logs the shading inputs of both and makes
# them less mirror-like: suit MI scalar params (roughness up, specular down), the armour material's constant inputs.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/tame_shine.py
import unreal

MEL = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary


def log(m):
    unreal.log_warning('SB_SHINE ' + m)


SUIT = '/Game/Character/Meshes/Spidey_OldSchool/Material/RED_CLASSIC_Mat_Inst'
ARMOUR = '/Game/Boss/M_BossArmour'

mi = unreal.load_asset(SUIT)
if mi:
    names = [str(n) for n in MEL.get_scalar_parameter_names(mi)]
    log('suit scalars: ' + ', '.join('%s=%.3f' % (n, MEL.get_material_instance_scalar_parameter_value(mi, n)) for n in names))
    for n in names:
        v = MEL.get_material_instance_scalar_parameter_value(mi, n)
        low = n.lower()
        if 'rough' in low and v < 0.65:
            MEL.set_material_instance_scalar_parameter_value(mi, n, 0.65); log('suit %s %.3f -> 0.65' % (n, v))
        elif ('spec' in low or 'sheen' in low or 'fresnel' in low) and v > 0.3:
            MEL.set_material_instance_scalar_parameter_value(mi, n, 0.3); log('suit %s %.3f -> 0.3' % (n, v))
        elif 'metal' in low and v > 0.1:
            MEL.set_material_instance_scalar_parameter_value(mi, n, 0.0); log('suit %s %.3f -> 0' % (n, v))
    MEL.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    parent = mi.get_editor_property('parent')
    log('suit parent: %s' % (parent.get_path_name() if parent else None))

m = unreal.load_asset(ARMOUR)
if m:
    for prop, want, rule in ((unreal.MaterialProperty.MP_METALLIC, 0.35, 'max'), (unreal.MaterialProperty.MP_ROUGHNESS, 0.55, 'min'),
                             (unreal.MaterialProperty.MP_SPECULAR, 0.35, 'max')):
        node = MEL.get_material_property_input_node(m, prop)
        if node is None:
            log('armour %s: not connected' % prop); continue
        cls = node.get_class().get_name()
        if cls == 'MaterialExpressionConstant':
            v = node.get_editor_property('r')
            nv = min(v, want) if rule == 'max' else max(v, want)
            node.set_editor_property('r', nv)
            log('armour %s constant %.3f -> %.3f' % (prop, v, nv))
        elif cls == 'MaterialExpressionScalarParameter':
            v = node.get_editor_property('default_value')
            nv = min(v, want) if rule == 'max' else max(v, want)
            node.set_editor_property('default_value', nv)
            log('armour %s param %.3f -> %.3f' % (prop, v, nv))
        else:
            log('armour %s driven by %s (left as is)' % (prop, cls))
    MEL.recompile_material(m)
    eal.save_loaded_asset(m)
log('done')
