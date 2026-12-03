# Loads the UE 4.23 traversal assets (copied to /Game/Character) in UE 5.8 and reports what converted.
import unreal
reg = unreal.AssetRegistryHelpers.get_asset_registry()
reg.scan_paths_synchronous(['/Game/Character'], True)
assets = reg.get_assets_by_path('/Game/Character', recursive=True)
by = {}
for a in assets:
    by.setdefault(str(a.asset_class_path.asset_name), []).append(a)
unreal.log_warning('SB_TR classes ' + ', '.join('%s:%d' % (k, len(v)) for k, v in sorted(by.items())))
ok = bad = 0
for a in by.get('AnimSequence', []):
    s = a.get_asset()
    if s and s.get_play_length() > 0:
        ok += 1
    else:
        bad += 1
unreal.log_warning('SB_TR anims loaded ok=%d bad=%d' % (ok, bad))
for a in by.get('SkeletalMesh', []):
    m = a.get_asset()
    names = [str(n) for n in unreal.AnimPoseExtensions.get_bone_names(unreal.AnimPoseExtensions.get_reference_pose(m.get_editor_property('skeleton')))]
    unreal.log_warning('SB_TR mesh %s bones=%d %s' % (a.package_name, len(names), ' '.join(names[:40])))
