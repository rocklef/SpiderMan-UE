# Prints the imported suit materials' parent and parameter values (roughness / metallic / textures).
# run: UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/inspect_suit_material.py
import unreal

BASE = '/Game/Characters/Spiderman/spiderman/Materials/'
for name in ('SpiderSuit', 'SpiderSuitBlue', 'SpiderSuitWebs'):
    m = unreal.load_asset(BASE + name)
    unreal.log_warning('SB_MAT %s class=%s parent=%s' % (name, m.get_class().get_name(),
                       m.get_editor_property('parent') if hasattr(m, 'parent') or m.get_class().get_name().startswith('Material') else ''))
    if isinstance(m, unreal.MaterialInstanceConstant):
        for p in m.get_editor_property('scalar_parameter_values'):
            unreal.log_warning('SB_MAT   scalar %s = %s' % (p.parameter_info.name, p.parameter_value))
        for p in m.get_editor_property('vector_parameter_values'):
            unreal.log_warning('SB_MAT   vector %s = %s' % (p.parameter_info.name, p.parameter_value))
        for p in m.get_editor_property('texture_parameter_values'):
            unreal.log_warning('SB_MAT   texture %s = %s' % (p.parameter_info.name, p.parameter_value.get_name() if p.parameter_value else None))
