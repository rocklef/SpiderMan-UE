# Props / vehicles render with the default grey material in game when their base material lacks the usage flags for
# how we draw them (Nanite, instanced static meshes). Set the flags on every base material under the given folders,
# resave the instances, and keep the two translucent-glass props off Nanite (Nanite draws opaque / masked only).
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/fix_material_usage.py
import unreal
reg = unreal.AssetRegistryHelpers.get_asset_registry()
eal = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
ROOTS = ['/Game/CityLife', '/Game/CitySampleVehicles']
FLAGS = [unreal.MaterialUsage.MATUSAGE_NANITE, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES]
bases, insts = set(), []
for r in ROOTS:
    for a in reg.get_assets_by_path(r, recursive=True):
        c = str(a.asset_class_path.asset_name)
        if c == 'Material':
            bases.add(str(a.package_name))
        elif c == 'MaterialInstanceConstant':
            insts.append(str(a.package_name))
# base materials reached through instance parents (some live outside the roots)
for p in insts:
    m = unreal.load_asset(p)
    while isinstance(m, unreal.MaterialInstance):
        m = m.get_editor_property('parent')
    if m:
        bases.add(m.get_path_name().split('.')[0])
changed = 0
for p in sorted(bases):
    m = unreal.load_asset(p)
    if not isinstance(m, unreal.Material):
        continue
    dirty = False
    for f in FLAGS:
        need = [False]
        ok = unreal.MaterialEditingLibrary.get_material_usage if hasattr(MEL, 'get_material_usage') else None
        # set_material_usage returns whether the flag needed recompiling
        if m.set_material_usage(f) if hasattr(m, 'set_material_usage') else False:
            dirty = True
    for prop in ('used_with_nanite', 'used_with_instanced_static_meshes'):
        try:
            if not m.get_editor_property(prop):
                m.set_editor_property(prop, True); dirty = True
        except Exception as e:
            unreal.log_warning('SB_MATFIX no %s on %s: %s' % (prop, p, e))
    if dirty:
        MEL.recompile_material(m)
        eal.save_loaded_asset(m)
        changed += 1
for p in insts:
    eal.save_asset(p, only_if_is_dirty=False)
for name in ('busShelterHQ', 'newsboxesHQ'):
    for a in reg.get_assets_by_path('/Game/CityLife/PropsHQ/%s' % name, recursive=True):
        if str(a.asset_class_path.asset_name) == 'StaticMesh':
            sm = a.get_asset()
            ns = sm.get_editor_property('nanite_settings')
            if ns.enabled:
                ns.enabled = False
                sm.set_editor_property('nanite_settings', ns)
                eal.save_loaded_asset(sm)
                unreal.log_warning('SB_MATFIX Nanite off: ' + str(a.package_name))
unreal.log_warning('SB_MATFIX bases=%d changed=%d instances resaved=%d' % (len(bases), changed, len(insts)))
