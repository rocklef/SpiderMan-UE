# Fills the Mixamo suit's missing moves from Quaternius' Universal Animation Library (Standard, CC0; downloaded to
# C:/Users/ASUS/anim-libs/ual): imports its glTF rig + clips to /Game/Characters/UAL and retargets the chosen clips
# onto the suit's Mixamo rig (rig untouched) into /Game/Characters/MX/UAL as "ual<Clip>".
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/import_ual.py
import re
import unreal

SRC = r'C:/Users/ASUS/anim-libs/ual/extracted/Animation Library[Standard]/Godot/AnimationLibrary_Godot_Standard.glb'
LIB = '/Game/Characters/UAL'
DST = '/Game/Characters/MX/UAL'
MX_MESH = '/Game/Characters/MX/Model/spiderman_mx/SkeletalMeshes/SpiderMan'
WANT = ['Idle_Loop', 'Walk_Loop', 'Jog_Fwd_Loop', 'Sprint_Loop', 'Jump_Start', 'Jump_Loop', 'Jump_Land', 'Roll', 'Crouch_Idle_Loop', 'Crouch_Fwd_Loop']
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
reg = unreal.AssetRegistryHelpers.get_asset_registry()
AP = unreal.AnimPoseExtensions


def log(m):
    unreal.log_warning('SB_UAL ' + m)


if not [a for a in reg.get_assets_by_path(LIB, recursive=True) if a.asset_class_path.asset_name == 'SkeletalMesh']:
    t = unreal.AssetImportTask()
    t.filename = SRC
    t.destination_path = LIB
    t.automated = True
    t.save = True
    t.replace_existing = True
    at.import_asset_tasks([t])
src_mesh = [a for a in reg.get_assets_by_path(LIB, recursive=True) if a.asset_class_path.asset_name == 'SkeletalMesh'][0].get_asset()
dst_mesh = unreal.load_asset(MX_MESH)


def bones(mesh):
    return [str(n) for n in AP.get_bone_names(AP.get_reference_pose(mesh.get_editor_property('skeleton')))]


sb, db = bones(src_mesh), bones(dst_mesh)
log('source bones: ' + ' '.join(sb[:60]))


def find(names, *pats):
    for p in pats:
        for n in names:
            if re.fullmatch(p, n, re.I):
                return n
    return None


def ual(part, side=''):   # DEF-upper_arm.L / DEF_upper_arm_L
    s = ('[._]' + side) if side else ''
    return find(sb, r'DEF[-_]%s%s' % (part, s))


def mx(part):             # mixamorig_LeftArm (any suffix)
    return find(db, r'mixamorig[_:]%s(_\d+)?' % part)


CH = {'Spine': ((ual(r'spine[._]001'), ual(r'spine[._]003')), (mx('Spine'), mx('Spine2'))),
      'Neck': ((ual('neck'),) * 2, (mx('Neck'),) * 2), 'Head': ((ual('head'),) * 2, (mx('Head'),) * 2)}
for S, M in (('L', 'Left'), ('R', 'Right')):
    CH[M + 'Clavicle'] = ((ual('shoulder', S),) * 2, (mx(M + 'Shoulder'),) * 2)
    CH[M + 'Arm'] = ((ual('upper_arm', S), ual('hand', S)), (mx(M + 'Arm'), mx(M + 'Hand')))
    CH[M + 'Leg'] = ((ual('thigh', S), ual('toe', S) or ual('foot', S)), (mx(M + 'UpLeg'), mx(M + 'ToeBase')))
missing = [k for k, (a, b) in CH.items() if None in a + b]
log('chains missing: %s' % missing)
for k in missing:
    CH.pop(k)


def make_rig(name, mesh, root, chains):
    path = '%s/Retarget/%s' % (DST, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    rig = at.create_asset(name, DST + '/Retarget', unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    c = unreal.IKRigController.get_controller(rig)
    c.set_skeletal_mesh(mesh)
    c.set_retarget_root(root)
    for cn, (a, z) in chains.items():
        c.add_retarget_chain(cn, a, z, '')
    eal.save_loaded_asset(rig)
    return rig


src_rig = make_rig('IK_UAL', src_mesh, ual('hips'), {k: v[0] for k, v in CH.items()})
dst_rig = make_rig('IK_MX_UAL', dst_mesh, mx('Hips'), {k: v[1] for k, v in CH.items()})
rtg = at.create_asset('RTG_UAL_to_MX', DST + '/Retarget', unreal.IKRetargeter, unreal.IKRetargetFactory())
rc = unreal.IKRetargeterController.get_controller(rtg)
rc.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, src_rig)
rc.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, dst_rig)
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, src_mesh)
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, dst_mesh)
rc.add_default_ops()
# no root-motion op: the library's top bone is a separate static 'root', the suit's top bone is the hips itself, so the
# op would write the library's (zero) root motion onto the suit's hips and pin them to the floor
ops = [m for m in dir(rc) if 'op' in m.lower()]
log('retarget op api: ' + ', '.join(ops))
try:
    for i in reversed(range(rc.get_num_retarget_ops())):
        name = str(rc.get_op_name(i)) if hasattr(rc, 'get_op_name') else ''
        if 'root' in name.lower() and 'motion' in name.lower():
            rc.remove_op(i) if hasattr(rc, 'remove_op') else rc.remove_retarget_op(i)
            log('removed op %d %s' % (i, name))
except Exception as e:
    log('op removal: %s' % e)
rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.SOURCE, src_rig)
rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.TARGET, dst_rig)
rc.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
rc.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
eal.save_loaded_asset(rtg)

clips = [a for a in reg.get_assets_by_path(LIB, recursive=True) if a.asset_class_path.asset_name == 'AnimSequence'
         and any(str(a.asset_name) == 'AnimationLibrary_Godot_Standard' + w for w in WANT)]
log('source clips: ' + ', '.join(str(a.asset_name) for a in clips))
inp = unreal.IKRetargetBatchOperationInputs()
inp.assets_to_retarget = clips
inp.source_mesh = src_mesh
inp.target_mesh = dst_mesh
inp.ik_retarget_asset = rtg
inp.target_path = DST
inp.use_source_path = False
inp.include_referenced_assets = False
inp.overwrite_existing_files = True
res = unreal.IKRetargetBatchOperation.run_batch_retarget(inp)
for ad in res:
    if not isinstance(ad.get_asset(), unreal.AnimSequence):
        continue
    base = str(ad.asset_name)
    w = next((w for w in WANT if base == 'AnimationLibrary_Godot_Standard' + w), None)
    if w:
        new = '%s/ual%s' % (DST, w.replace('_', ''))
        if eal.does_asset_exist(new):
            eal.delete_asset(new)
        eal.rename_asset(str(ad.package_name), new)
        log('clip %s <- %s' % (new.split('/')[-1], base))
eal.save_directory(DST)
log('done')
