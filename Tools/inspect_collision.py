# Prints the collision setup of the city meshes per category (trace flag, collision enabled on the body setup).
import unreal
reg = unreal.AssetRegistryHelpers.get_asset_registry()
stats = {}
for a in reg.get_assets_by_path('/Game/City', recursive=True):
    if a.asset_class_path.asset_name != 'StaticMesh':
        continue
    cat = str(a.package_path).split('/')[3]
    if cat not in ('facade', 'detail', 'roofs', 'hero'):
        continue
    m = a.get_asset()
    bs = m.get_editor_property('body_setup')
    flag = str(bs.get_editor_property('collision_trace_flag')) if bs else 'NO_BODYSETUP'
    resp = str(bs.get_editor_property('default_instance').get_editor_property('collision_enabled')) if bs else '-'
    nan = m.get_editor_property('nanite_settings').get_editor_property('enabled')
    k = (cat, flag, resp, nan)
    stats[k] = stats.get(k, 0) + 1
for k, v in sorted(stats.items()):
    unreal.log_warning('SB_COL %s x%d' % (k, v))
