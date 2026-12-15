# Copies every AnimSequence of the SpiderMan Traversal Project clips (already in /Game/Character) into ONE flat folder,
# /Game/Character/TraversalClips, so they can all be browsed in one place. Originals stay where they are (the anim
# blueprints reference them); these are duplicates. Re-runnable: existing copies are skipped.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/traversal/gather_clips.py
import unreal

SRC = '/Game/Character'
DST = '/Game/Character/TraversalClips'

reg = unreal.AssetRegistryHelpers.get_asset_registry()
flt = unreal.ARFilter(package_paths=[SRC], recursive_paths=True, class_paths=[unreal.TopLevelAssetPath('/Script/Engine', 'AnimSequence')])
assets = reg.get_assets(flt)
unreal.log('SB_GATHER found %d AnimSequences under %s' % (len(assets), SRC))

used = set()   # lower-cased: asset paths are case-insensitive (LandInperch vs LandInPerch)
made = skipped = failed = 0
for a in sorted(assets, key=lambda x: str(x.package_name)):
    pkg = str(a.package_name)
    if pkg.startswith(DST + '/'):
        continue
    name = str(a.asset_name)
    new = name
    if new.lower() in used:   # same clip name in two folders: keep both, tag the second with its folder
        folder = pkg.rsplit('/', 2)[-2]
        new = '%s__%s' % (name, folder)
        n = 2
        while new.lower() in used:
            new = '%s__%s%d' % (name, folder, n); n += 1
    used.add(new.lower())
    dest = '%s/%s' % (DST, new)
    if unreal.EditorAssetLibrary.does_asset_exist(dest):
        skipped += 1
        continue
    if unreal.EditorAssetLibrary.duplicate_asset(pkg, dest):
        made += 1
    else:
        failed += 1
        unreal.log_warning('SB_GATHER failed %s' % pkg)

unreal.EditorAssetLibrary.save_directory(DST, only_if_is_dirty=True, recursive=False)
unreal.log('SB_GATHER done: copied=%d skipped=%d failed=%d total_in_folder=%d' % (
    made, skipped, failed, len(unreal.EditorAssetLibrary.list_assets(DST, recursive=False, include_folder=False))))

