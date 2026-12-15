# Gives the traversal Spider-Man (OldSchool, mannequin-style bones) real strikes: retargets Quaternius' UAL punches, the
# guard and hit reactions (CC0, already imported at /Game/Characters/UAL) into /Game/Character/Animation/Combat as
# "ual<Clip>", where SpiderCharacter picks them up as "tr:Combat/ual<Clip>".
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/retarget_combat.py
import re
import unreal

LIB = '/Game/Characters/UAL'
DST = '/Game/Character/Animation/Combat'
TR_MESH = '/Game/Character/Meshes/Spidey_OldSchool/OldSchool'
WANT = ['Punch_Jab', 'Punch_Cross', 'Punch_Enter', 'Hit_Chest', 'Hit_Head', 'Roll']
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
reg = unreal.AssetRegistryHelpers.get_asset_registry()
AP = unreal.AnimPoseExtensions


def log(m):
    unreal.log_warning('SB_COMBAT ' + m)


src_mesh = [a for a in reg.get_assets_by_path(LIB, recursive=True) if a.asset_class_path.asset_name == 'SkeletalMesh'][0].get_asset()
dst_mesh = unreal.load_asset(TR_MESH)


def bones(mesh):
    return [str(n) for n in AP.get_bone_names(AP.get_reference_pose(mesh.get_editor_property('skeleton')))]


sb, db = bones(src_mesh), bones(dst_mesh)
log('target bones: ' + ' '.join(db))


def find(names, *pats):
    for p in pats:
        for n in names:
            if re.fullmatch(p, n, re.I):
                return n
    return None


def ual(part, side=''):
    s = ('[._]' + side) if side else ''
    return find(sb, r'DEF[-_]%s%s' % (part, s))


def tr(*pats):
    return find(db, *pats)


spines = sorted(n for n in db if re.fullmatch(r'spine_?\d+', n, re.I))
CH = {'Spine': ((ual(r'spine[._]001'), ual(r'spine[._]003')), (spines[0] if spines else None, spines[-1] if spines else None)),
      'Neck': ((ual('neck'),) * 2, (tr(r'neck_?0*1', r'neck.*'),) * 2),
      'Head': ((ual('head'),) * 2, (tr(r'head'),) * 2)}
for S, s in (('L', 'l'), ('R', 'r')):
    side = 'Left' if S == 'L' else 'Right'
    CH[side + 'Clavicle'] = ((ual('shoulder', S),) * 2, (tr(r'clavicle_?%s' % s),) * 2)
    CH[side + 'Arm'] = ((ual('upper_arm', S), ual('hand', S)), (tr(r'upper_?arm_?%s' % s), tr(r'hand_?%s' % s)))
    CH[side + 'Leg'] = ((ual('thigh', S), ual('toe', S) or ual('foot', S)), (tr(r'thigh_?%s' % s), tr(r'ball_?%s' % s, r'foot_?%s' % s)))
missing = [k for k, (a, b) in CH.items() if None in a + b]
log('chains: %s  missing: %s' % ({k: v[1] for k, v in CH.items()}, missing))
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


src_rig = make_rig('IK_UAL_C', src_mesh, ual('hips'), {k: v[0] for k, v in CH.items()})
dst_rig = make_rig('IK_TR', dst_mesh, tr(r'pelvis', r'hips'), {k: v[1] for k, v in CH.items()})
rp = '%s/Retarget/RTG_UAL_to_TR' % DST
if eal.does_asset_exist(rp):
    eal.delete_asset(rp)
rtg = at.create_asset('RTG_UAL_to_TR', DST + '/Retarget', unreal.IKRetargeter, unreal.IKRetargetFactory())
rc = unreal.IKRetargeterController.get_controller(rtg)
rc.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, src_rig)
rc.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, dst_rig)
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, src_mesh)
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, dst_mesh)
rc.add_default_ops()
try:   # no root motion: the punches are played in place
    for i in reversed(range(rc.get_num_retarget_ops())):
        name = str(rc.get_op_name(i)) if hasattr(rc, 'get_op_name') else ''
        if 'root' in name.lower() and 'motion' in name.lower():
            rc.remove_op(i) if hasattr(rc, 'remove_op') else rc.remove_retarget_op(i)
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
