# (import_mx.py: the same, for the Mixamo-rigged suit from SpiderMan_Mixamo_Animation_Test.blend, exported by
#  Tools/blender/export_mx.py to Import/mx/spiderman_mx.glb with its Mixamo clips; output /Game/Characters/MX)
# Imports the "Spider-Man Brand New Day" model (Sketchfab, Eskze, CC-BY-4.0; Import/bnd, textures cut to 2K) and
# retargets every Spider-Man clip (the browser set + the GASP mocap) from the SpiderRig skeleton onto its Mixamo rig.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/import_bnd.py
# Output: /Game/Characters/BND (mesh "SpiderMan", materials, textures) and /Game/Characters/BND/Anims (same clip names),
# which SpiderCharacter loads when present.
import os
import re
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.normpath(os.path.join(HERE, '..', 'Import', 'mx', 'spiderman_mx.glb'))
DST = '/Game/Characters/MX'
OLD = '/Game/Characters/Spiderman'
OLD_MESH = OLD + '/spiderman/SkeletalMeshes/SpiderMan'
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
reg = unreal.AssetRegistryHelpers.get_asset_registry()


def log(m):
    unreal.log_warning('SB_MX ' + m)


# ------------------------------------------------------------------ import
# scene_ue.gltf (made from scene.gltf): the 16 part meshes merged into one skinned mesh, the root scaled x0.185 so
# the ~9.65 m Sketchfab export is ~1.8 m like the old suit (skeleton, clips and the procedural cm numbers all match)
pipe = None

if not [a for a in reg.get_assets_by_path(DST + '/Model', recursive=True) if a.asset_class_path.asset_name == 'SkeletalMesh']:
    t = unreal.AssetImportTask()
    t.filename = SRC
    t.destination_path = DST + '/Model'
    t.automated = True
    t.save = True
    t.replace_existing = True
    at.import_asset_tasks([t])
    log('imported %d objects' % len(t.imported_object_paths))
meshes = [a for a in reg.get_assets_by_path(DST + '/Model', recursive=True) if a.asset_class_path.asset_name == 'SkeletalMesh']
log('skeletal meshes: ' + ', '.join(str(a.asset_name) for a in meshes))
mesh = None
for a in meshes:
    if str(a.asset_name) == 'SpiderMan':
        mesh = a.get_asset()
if mesh is None and meshes:
    a = max(meshes, key=lambda a: 0)
    new = '%s/SpiderMan' % str(a.package_path)
    eal.rename_asset(str(a.package_name), new)
    mesh = unreal.load_asset(new)
b = mesh.get_bounds()
log('mesh %s bounds extent=%s origin=%s' % (mesh.get_path_name(), b.box_extent, b.origin))
skel = mesh.get_editor_property('skeleton')
names = [str(n) for n in unreal.AnimPoseExtensions.get_bone_names(unreal.AnimPoseExtensions.get_reference_pose(skel))]
log('bones (%d): %s' % (len(names), ' '.join(names)))


def core(n):
    n = n.split(':')[-1]
    n = re.sub(r'^mixamorig_?', '', n)
    return re.sub(r'_\d+$', '', n)


by_core = {core(n): n for n in names}

# ------------------------------------------------------------------ IK rigs (same chain names on both)
CH = {'Spine': ('spine', 'spine2', 'Spine', 'Spine2'), 'Neck': ('neck', 'neck', 'Neck', 'Neck'), 'Head': ('head', 'head', 'Head', 'Head')}
for side, s, m in (('Left', 'L', 'Left'), ('Right', 'R', 'Right')):
    CH[side + 'Clavicle'] = ('shoulder_' + s, 'shoulder_' + s, m + 'Shoulder', m + 'Shoulder')
    CH[side + 'Arm'] = ('upperArm_' + s, 'hand_' + s, m + 'Arm', m + 'Hand')
    CH[side + 'Leg'] = ('thigh_' + s, 'toe_' + s, m + 'UpLeg', m + 'ToeBase')
    for f, F in (('index', 'Index'), ('middle', 'Middle'), ('ring', 'Ring'), ('pinky', 'Pinky'), ('thumb', 'Thumb')):
        CH[side + F] = ('%s1_%s' % (f, s), '%s3_%s' % (f, s), '%sHand%s1' % (m, F), '%sHand%s3' % (m, F))


def make_rig(name, sk_mesh, root, chains):
    path = '%s/Retarget/%s' % (DST, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    rig = at.create_asset(name, DST + '/Retarget', unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    c = unreal.IKRigController.get_controller(rig)
    c.set_skeletal_mesh(sk_mesh)
    c.set_retarget_root(root)
    for cn, (a, z) in chains.items():
        c.add_retarget_chain(cn, a, z, '')
    eal.save_loaded_asset(rig)
    return rig


old_mesh = unreal.load_asset(OLD_MESH)
src_rig = make_rig('IK_SpiderRig', old_mesh, 'hips', {k: (v[0], v[1]) for k, v in CH.items()})
missing = [k for k, v in CH.items() if v[2] not in by_core or v[3] not in by_core]
log('target chains missing: %s' % missing)
dst_rig = make_rig('IK_MX', mesh, by_core['Hips'], {k: (by_core[v[2]], by_core[v[3]]) for k, v in CH.items() if k not in missing})

rtg_path = DST + '/Retarget/RTG_SpiderRig_to_MX'
if eal.does_asset_exist(rtg_path):
    eal.delete_asset(rtg_path)
rtg = at.create_asset('RTG_SpiderRig_to_MX', DST + '/Retarget', unreal.IKRetargeter, unreal.IKRetargetFactory())
rc = unreal.IKRetargeterController.get_controller(rtg)
rc.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, src_rig)
rc.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, dst_rig)
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, old_mesh)
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, mesh)
rc.add_default_ops()
rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.SOURCE, src_rig)
rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.TARGET, dst_rig)
rc.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
rc.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
# (the SpiderRig clips carry a shoulder shrug its helper bones used to hide: SpiderAnimInstance levels the shoulders at
# runtime, keeping each arm where the clip puts it; dropping the clavicle chains here bent the arms into the torso)
eal.save_loaded_asset(rtg)
log('retargeter ready')

# ------------------------------------------------------------------ batch retarget every clip
clips = [a for a in reg.get_assets_by_path(OLD, recursive=True) if a.asset_class_path.asset_name == 'AnimSequence']
inputs = unreal.IKRetargetBatchOperationInputs()
inputs.assets_to_retarget = clips
inputs.source_mesh = old_mesh
inputs.target_mesh = mesh
inputs.ik_retarget_asset = rtg
inputs.target_path = DST + '/Anims'
inputs.use_source_path = False
inputs.include_referenced_assets = False
inputs.overwrite_existing_files = True
results = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
log('retargeted %d of %d clips' % (len(results), len(clips)))
log('sample names: ' + ', '.join(str(a.asset_name) for a in list(results)[:6]))
eal.save_directory(DST)
log('done')
