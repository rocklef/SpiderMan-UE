# Rocketbox people from Microsoft's original FBX avatars (Import/rocketbox/fbx/<id>.fbx) instead of the Hugging Face GLB
# conversion: the GLB's bone axes / bind pose do not match the FBX clips, which twisted every head and waist (Asset Lab).
# Same exporter as the clips -> same skeleton conventions. Materials are reused from the GLB import (same textures).
#   SB_FBX_ONLY=<id,id> (optional) limits the avatars; SB_FBX_DST=<content path> (default /Game/CityLife/People)
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/import_rocketbox_fbx.py
import os
import unreal

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Import', 'rocketbox')
DST = os.environ.get('SB_FBX_DST', '/Game/CityLife/People')
OLD = '/Game/CityLife/People'
ONLY = [x for x in os.environ.get('SB_FBX_ONLY', '').split(',') if x]
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
reg = unreal.AssetRegistryHelpers.get_asset_registry()


def log(m):
    unreal.log_warning('SB_RBFBX ' + m)


def run(f, dest, ui):
    t = unreal.AssetImportTask()
    t.filename = f
    t.destination_path = dest
    t.automated = True
    t.save = False
    t.replace_existing = True
    t.set_editor_property('options', ui)
    at.import_asset_tasks([t])
    return [unreal.load_asset(p) for p in t.imported_object_paths]


def mesh_ui():
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', True)
    ui.set_editor_property('import_as_skeletal', True)
    ui.set_editor_property('import_animations', False)
    ui.set_editor_property('import_materials', False)
    ui.set_editor_property('import_textures', False)
    ui.set_editor_property('create_physics_asset', False)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.set_editor_property('automated_import_should_detect_type', False)
    sm = ui.get_editor_property('skeletal_mesh_import_data')
    sm.set_editor_property('import_morph_targets', False)
    return ui


def anim_ui(skel):
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', False)
    ui.set_editor_property('import_animations', True)
    ui.set_editor_property('import_materials', False)
    ui.set_editor_property('import_textures', False)
    ui.set_editor_property('skeleton', skel)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_ANIMATION)
    ui.set_editor_property('automated_import_should_detect_type', False)
    return ui


def old_materials(avatar):
    """the GLB import's materials for this avatar, by name (m002_body, m002_head, m002_opacity ...)"""
    out = {}
    for a in reg.get_assets_by_path('%s/%s' % (OLD, avatar), recursive=True):
        if a.asset_class_path.asset_name in ('MaterialInstanceConstant', 'Material'):
            out[str(a.asset_name).lower()] = a.get_asset()
    return out


fbxs = sorted(f[:-4] for f in os.listdir(os.path.join(ROOT, 'fbx')) if f.endswith('.fbx'))
clips = sorted(f for f in os.listdir(os.path.join(ROOT, 'anims')) if f.endswith('.fbx'))
for avatar in fbxs:
    if ONLY and avatar not in ONLY:
        continue
    dest = '%s/%s/fbx' % (DST, avatar)
    mats = old_materials(avatar)
    if eal.does_directory_exist(dest):
        eal.delete_directory(dest)
    got = [o for o in run(os.path.join(ROOT, 'fbx', avatar + '.fbx'), dest, mesh_ui()) if isinstance(o, unreal.SkeletalMesh)]
    if not got:
        log('FAILED %s' % avatar)
        continue
    sm = got[0]
    # materials: match each FBX slot to the GLB import's material of the same name
    slots = list(sm.get_editor_property('materials'))
    named = []
    for s in slots:
        n = str(s.get_editor_property('material_slot_name')).lower()
        m = mats.get(n) or next((v for k, v in mats.items() if k in n or n in k), None)
        if m:
            s.set_editor_property('material_interface', m)
        named.append('%s->%s' % (n, m.get_name() if m else 'NONE'))
    sm.set_editor_property('materials', slots)
    skel = sm.get_editor_property('skeleton')
    n = 0
    for f in clips:
        clip = 'A_' + f[:-4]
        objs = run(os.path.join(ROOT, 'anims', f), dest + '/Anims', anim_ui(skel))
        for o in objs:
            if isinstance(o, unreal.AnimSequence):
                if o.get_name() != clip:
                    eal.rename_asset(o.get_path_name(), '%s/Anims/%s' % (dest, clip))
                n += 1
            elif o is not None and eal.does_asset_exist(o.get_path_name()):
                eal.delete_asset(o.get_path_name())
    eal.save_directory(dest)
    b = sm.get_bounds()
    log('%s: bounds %.0f x %.0f x %.0f, %d clips, materials %s' % (avatar, b.box_extent.x * 2, b.box_extent.y * 2, b.box_extent.z * 2, n, ', '.join(named)))
log('done')
