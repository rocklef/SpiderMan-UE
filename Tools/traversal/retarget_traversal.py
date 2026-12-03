# Retargets the traversal project's animations (UE 4.23 project "SpiderMan Traversal Project", content copied to
# /Game/Character; UE4-mannequin bone names) onto the Mixamo suit (rig untouched) into /Game/Characters/MX/Traversal,
# mirroring the source folders (several folders reuse clip names such as 3_2). One IK rig per source skeleton; the suit
# side reuses IK_MX_UAL (same chain names). No root-motion op: the source's top bone is a separate 'root', the suit's is
# the hips — the pelvis op carries the hips motion (same reason as Tools/import_ual.py).
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/traversal/retarget_traversal.py
import unreal

SRC = '/Game/Character'
DST = '/Game/Characters/MX/Traversal'
MX_MESH = '/Game/Characters/MX/Model/spiderman_mx/SkeletalMeshes/SpiderMan'
MX_RIG = '/Game/Characters/MX/UAL/Retarget/IK_MX_UAL'
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
reg = unreal.AssetRegistryHelpers.get_asset_registry()
AP = unreal.AnimPoseExtensions


def log(m):
    unreal.log_warning('SB_TRR ' + m)


reg.scan_paths_synchronous([SRC], True)
assets = reg.get_assets_by_path(SRC, recursive=True)
meshes = [a.get_asset() for a in assets if a.asset_class_path.asset_name == 'SkeletalMesh']
anims = [a for a in assets if a.asset_class_path.asset_name == 'AnimSequence']
dst_mesh = unreal.load_asset(MX_MESH)
dst_rig = unreal.load_asset(MX_RIG)

# a source mesh per skeleton (prefer the Spider-Man mannequin)
by_skel = {}
for m in sorted(meshes, key=lambda m: 0 if 'SpideyMannequin' in m.get_path_name() else 1):
    by_skel.setdefault(m.get_editor_property('skeleton').get_path_name(), m)
log('skeletons: ' + ', '.join('%s <- %s' % (k.split('.')[-1], v.get_name()) for k, v in by_skel.items()))

CHAINS = {'Spine': ('spine_01', 'spine_03'), 'Neck': ('neck_01', 'neck_01'), 'Head': ('head', 'head')}
for s, M in (('l', 'Left'), ('r', 'Right')):
    CHAINS[M + 'Clavicle'] = ('clavicle_' + s, 'clavicle_' + s)
    CHAINS[M + 'Arm'] = ('upperarm_' + s, 'hand_' + s)
    CHAINS[M + 'Leg'] = ('thigh_' + s, 'ball_' + s)

rtgs = {}
for i, (skel_path, mesh) in enumerate(by_skel.items()):
    bones = [str(n) for n in AP.get_bone_names(AP.get_reference_pose(mesh.get_editor_property('skeleton')))]
    tag = 'TR%d' % i
    for n in ('IK_' + tag, 'RTG_%s_to_MX' % tag):
        if eal.does_asset_exist('%s/Retarget/%s' % (DST, n)):
            eal.delete_asset('%s/Retarget/%s' % (DST, n))
    rig = at.create_asset('IK_' + tag, DST + '/Retarget', unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    c = unreal.IKRigController.get_controller(rig)
    c.set_skeletal_mesh(mesh)
    c.set_retarget_root('pelvis')
    for cn, (a, z) in CHAINS.items():
        if a in bones and z in bones:
            c.add_retarget_chain(cn, a, z, '')
        else:
            log('%s: chain %s missing (%s..%s)' % (tag, cn, a, z))
    eal.save_loaded_asset(rig)
    rtg = at.create_asset('RTG_%s_to_MX' % tag, DST + '/Retarget', unreal.IKRetargeter, unreal.IKRetargetFactory())
    rc = unreal.IKRetargeterController.get_controller(rtg)
    rc.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, rig)
    rc.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, dst_rig)
    rc.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, mesh)
    rc.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, dst_mesh)
    rc.add_default_ops()
    for k in reversed(range(rc.get_num_retarget_ops())):
        name = str(rc.get_op_name(k)) if hasattr(rc, 'get_op_name') else ''
        if 'root' in name.lower() and 'motion' in name.lower():
            rc.remove_op(k) if hasattr(rc, 'remove_op') else rc.remove_retarget_op(k)
    rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.SOURCE, rig)
    rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.TARGET, dst_rig)
    rc.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    rc.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    eal.save_loaded_asset(rtg)
    rtgs[skel_path] = (mesh, rtg)

# batch per (skeleton, folder) so every clip lands in the mirrored folder
groups = {}
for a in anims:
    seq = a.get_asset()
    sk = seq.get_editor_property('skeleton').get_path_name() if seq.get_editor_property('skeleton') else None
    if sk not in rtgs:
        log('no rig for %s (%s)' % (a.package_name, sk))
        continue
    groups.setdefault((sk, str(a.package_path)), []).append(a)
done = 0
for (sk, folder), group in sorted(groups.items(), key=lambda kv: kv[0][1]):
    mesh, rtg = rtgs[sk]
    rel = folder[len(SRC):].strip('/')
    target = DST + ('/' + rel if rel else '')
    inp = unreal.IKRetargetBatchOperationInputs()
    inp.assets_to_retarget = group
    inp.source_mesh = mesh
    inp.target_mesh = dst_mesh
    inp.ik_retarget_asset = rtg
    inp.target_path = target
    inp.use_source_path = False
    inp.include_referenced_assets = False
    inp.overwrite_existing_files = True
    res = unreal.IKRetargetBatchOperation.run_batch_retarget(inp)
    n = sum(1 for r in res if isinstance(r.get_asset(), unreal.AnimSequence))
    done += n
    log('%-70s %d clips' % (rel, n))
eal.save_directory(DST)
log('done: %d clips retargeted of %d' % (done, len(anims)))
