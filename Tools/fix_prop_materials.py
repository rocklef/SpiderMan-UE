# Street props drew with the grey default material on UE 5.9: they are instances of the engine's Interchange glTF
# materials, which lack the Nanite / instanced-mesh usage flags. Copies that parent chain into the project, sets the
# flags on the copy and reparents the prop instances to it (their own textures / values are kept).
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/fix_prop_materials.py
import unreal

DST = '/Game/CityLife/Materials/GltfParents'
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
FLAGS = ('used_with_nanite', 'used_with_instanced_static_meshes')
copies = {}


def local_copy(mat):
    """The project copy of an engine material (and of its parents), with the usage flags on the base."""
    src = mat.get_path_name().split('.')[0]
    if src.startswith('/Game/'):
        return mat
    if src in copies:
        return copies[src]
    dst = '%s/%s' % (DST, src.rsplit('/', 1)[-1])
    c = EAL.load_asset(dst) if EAL.does_asset_exist(dst) else EAL.duplicate_asset(src, dst)
    if not c:
        raise RuntimeError('could not copy %s' % src)
    if isinstance(c, unreal.MaterialInstanceConstant):
        MEL.set_material_instance_parent(c, local_copy(mat.get_editor_property('parent')))
    else:
        for f in FLAGS:
            c.set_editor_property(f, True)
        MEL.recompile_material(c)
    EAL.save_loaded_asset(c)
    copies[src] = c
    return c


reg = unreal.AssetRegistryHelpers.get_asset_registry()
flt = unreal.ARFilter(package_paths=['/Game/CityLife/PropsHQ', '/Game/CityLife/Props'], recursive_paths=True,
                      class_paths=[unreal.TopLevelAssetPath('/Script/Engine', 'MaterialInstanceConstant')])
changed = skipped = failed = 0
for a in reg.get_assets(flt):
    m = EAL.load_asset(str(a.package_name))
    base = m.get_base_material() if m else None
    if not base or all(base.get_editor_property(f) for f in FLAGS):
        skipped += 1
        continue
    parent = m.get_editor_property('parent')
    if parent.get_path_name().startswith('/Game/'):   # parent already ours: only the base needs the flags
        for f in FLAGS:
            base.set_editor_property(f, True)
        MEL.recompile_material(base)
        ok = EAL.save_loaded_asset(base)
    else:
        MEL.set_material_instance_parent(m, local_copy(parent))
        ok = EAL.save_loaded_asset(m)
    if ok:
        changed += 1
    else:
        failed += 1
        unreal.log_warning('SB_MAT save failed %s' % a.package_name)
unreal.log('SB_MAT done: changed=%d already_ok=%d failed=%d parent_copies=%d' % (changed, skipped, failed, len(copies)))
