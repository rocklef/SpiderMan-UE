# Realistic street props: Patch asset library scans (Poly Haven, CC0; Import/patch_props/credits.json has the credit
# lines) and the *HQ models built in Patch cloud Blender by Tools/blender/street_props.py, -> /Game/CityLife/PropsHQ/<name>/, one folder per prop with its own PBR materials and textures.
# Pivots are bottom centre (Patch prepared them), metres -> cm by Interchange. glTF +Z (the model's front) lands on UE +Y,
# the same axis the browser props use for "toward the roadway", so StreetProps places both kinds with one yaw rule.
# Multi-part files (open lid beside the trash can, modular kits) keep one static mesh per node so the placer can pick.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/import_patch_props.py
import json
import os
import unreal

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Import', 'patch_props', 'assets', 'models')
DST = '/Game/CityLife/PropsHQ'
at = unreal.AssetToolsHelpers.get_asset_tools()
reg = unreal.AssetRegistryHelpers.get_asset_registry()
eal = unreal.EditorAssetLibrary


def log(m):
    unreal.log_warning('SB_PHQ ' + m)


def setp(obj, name, val):
    try:
        obj.set_editor_property(name, val)
    except Exception as e:
        log('  (no property %s: %s)' % (name, e))


GLASS = {'busShelterHQ', 'newsboxesHQ'}   # translucent glass: Nanite doesn't draw it, keep these regular meshes


def pipe(nanite=True):
    p = unreal.InterchangeGenericAssetsPipeline()
    mp = p.get_editor_property('mesh_pipeline')
    setp(mp, 'build_nanite', nanite)
    setp(mp, 'generate_lightmap_u_vs', False)
    setp(mp, 'collision', False)
    return p


out = {}
for f in sorted(os.listdir(SRC)):
    if not f.endswith('.glb'):
        continue
    name = f[:-4]
    dest = '%s/%s' % (DST, name)
    if not eal.does_directory_exist(dest) or not [a for a in reg.get_assets_by_path(dest, recursive=True) if a.asset_class_path.asset_name == 'StaticMesh']:
        t = unreal.AssetImportTask()
        t.filename = os.path.join(SRC, f)
        t.destination_path = dest
        t.automated = True
        t.save = False
        t.replace_existing = True
        t.set_editor_property('options', pipe(name not in GLASS))
        at.import_asset_tasks([t])
    meshes = []
    for a in reg.get_assets_by_path(dest, recursive=True):
        if a.asset_class_path.asset_name != 'StaticMesh':
            continue
        sm = a.get_asset()
        unreal.EditorStaticMeshLibrary.remove_collisions(sm)
        unreal.EditorStaticMeshLibrary.add_simple_collisions(sm, unreal.ScriptCollisionShapeType.BOX)
        bb = sm.get_bounding_box()
        eal.save_loaded_asset(sm)
        meshes.append({'path': str(a.package_name), 'min': [round(bb.min.x, 1), round(bb.min.y, 1), round(bb.min.z, 1)],
                       'max': [round(bb.max.x, 1), round(bb.max.y, 1), round(bb.max.z, 1)],
                       'tris': unreal.EditorStaticMeshLibrary.get_number_verts(sm, 0)})
    out[name] = meshes
    log('%s: %d meshes' % (name, len(meshes)))
eal.save_directory(DST)
with open(os.path.join(os.path.dirname(SRC), '..', 'meshes.json'), 'w') as fp:
    json.dump(out, fp, indent=1)
log('done')
