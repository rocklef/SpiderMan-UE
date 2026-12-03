# Retargets Epic Game Animation Sample (UEFN mannequin) locomotion / jump clips onto Spider-Man.
# Runs INSIDE the GameAnimationSample project, with /Game/Characters/Spiderman copied into it first:
#   UnrealEditor-Cmd.exe GameAnimationSample.uproject -run=pythonscript -script=<this file>
# Output: /Game/Characters/Spiderman/GASP/gasp<Name> anim sequences on Spider-Man's skeleton (copied back to Spiderbench).
import unreal

SRC_RIG = '/Game/Characters/UEFN_Mannequin/Rigs/IK_UEFN_Mannequin'
SRC_MESH = '/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin'
DST_MESH = '/Game/Characters/Spiderman/spiderman/SkeletalMeshes/SpiderMan'
OUT = '/Game/Characters/Spiderman/GASP'
A = '/Game/Characters/UEFN_Mannequin/Animations/'
CLIPS = {   # short name -> source clip
    'Idle': 'Idle/M_Neutral_Stand_Idle_Loop',
    'Walk': 'Walk/M_Neutral_Walk_Loop_F',
    'Run': 'Run/M_Neutral_Run_Loop_F',
    'Sprint': 'Sprint/M_Neutral_Sprint_Loop_F',
    'JumpStand': 'Jump/M_Neutral_Jump_F_Start_Stand_Lfoot',
    'JumpRun': 'Jump/M_Neutral_Jump_F_Start_Run_Lfoot',
    'JumpSprint': 'Jump/M_Neutral_Jump_F_Start_Sprint_Lfoot',
    'Fall': 'Jump/M_Neutral_Jump_Loop_Fall',
    'LandLight': 'Jump/M_Neutral_Jump_F_Land_Stand_Light_Lfoot',
    'LandHeavy': 'Jump/M_Neutral_Jump_F_Land_Stand_Heavy_Lfoot',
    'LandRun': 'Jump/M_Neutral_Jump_F_Land_Run_Light_Lfoot',
    'LandRunHeavy': 'Jump/M_Neutral_Jump_F_Land_Run_Heavy_Lfoot',
    'LandSprint': 'Jump/M_Neutral_Jump_F_Land_Sprint_Light_Lfoot',
    'LandRoll': 'Jump/M_Neutral_Jump_F_Land_Roll_Lfoot',
}
# Spider-Man bones for the standard UE retarget chain names (fingers included)
CHAINS = {
    'spine': ('spine', 'spine2'), 'neck': ('neck', 'neck'), 'head': ('head', 'head'),
    'leftclavicle': ('shoulder_L', 'shoulder_L'), 'rightclavicle': ('shoulder_R', 'shoulder_R'),
    'leftarm': ('upperArm_L', 'hand_L'), 'rightarm': ('upperArm_R', 'hand_R'),
    'leftleg': ('thigh_L', 'toe_L'), 'rightleg': ('thigh_R', 'toe_R'),
}
for side, s in (('left', 'L'), ('right', 'R')):
    for f in ('index', 'middle', 'ring', 'pinky', 'thumb'):
        CHAINS[side + f] = ('%s1_%s' % (f, s), '%s3_%s' % (f, s))


def log(msg):
    unreal.log_warning('SB_RT ' + msg)


eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
src_rig = unreal.load_asset(SRC_RIG)
src_mesh = unreal.load_asset(SRC_MESH)
dst_mesh = unreal.load_asset(DST_MESH)
src_ctrl = unreal.IKRigController.get_controller(src_rig)
src_chains = [(c.chain_name, src_ctrl.get_retarget_chain_start_bone(c.chain_name), src_ctrl.get_retarget_chain_end_bone(c.chain_name))
              for c in src_ctrl.get_retarget_chains()]
log('source chains: ' + ', '.join('%s(%s-%s)' % c for c in src_chains))
log('source root: %s' % src_ctrl.get_retarget_root())

# --- target IK rig: same chain names as the source so chains map exactly
rig_path = '/Game/Characters/Spiderman/Retarget/IK_Spiderman'
if eal.does_asset_exist(rig_path):
    eal.delete_asset(rig_path)
dst_rig = at.create_asset('IK_Spiderman', '/Game/Characters/Spiderman/Retarget', unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
ctrl = unreal.IKRigController.get_controller(dst_rig)
ctrl.set_skeletal_mesh(dst_mesh)
ctrl.set_retarget_root('hips')
mapped = []
for name, _, _ in src_chains:
    key = str(name).lower().replace('_', '')
    if key in CHAINS:
        start, end = CHAINS[key]
        ctrl.add_retarget_chain(name, start, end, '')
        mapped.append(str(name))
log('target chains: ' + ', '.join(mapped))
eal.save_loaded_asset(dst_rig)

# --- retargeter
rtg_path = '/Game/Characters/Spiderman/Retarget/RTG_UEFN_to_Spiderman'
if eal.does_asset_exist(rtg_path):
    eal.delete_asset(rtg_path)
rtg = at.create_asset('RTG_UEFN_to_Spiderman', '/Game/Characters/Spiderman/Retarget', unreal.IKRetargeter, unreal.IKRetargetFactory())
rc = unreal.IKRetargeterController.get_controller(rtg)
rc.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, src_rig)
rc.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, dst_rig)
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, src_mesh)
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, dst_mesh)
rc.add_default_ops()
rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.SOURCE, src_rig)
rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.TARGET, dst_rig)
rc.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
rc.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)   # match Spider-Man's T-pose to the mannequin's pose
eal.save_loaded_asset(rtg)
log('retargeter ready')

# --- batch retarget
inputs = unreal.IKRetargetBatchOperationInputs()
assets = []
for short, rel in CLIPS.items():
    ad = unreal.AssetRegistryHelpers.get_asset_registry().get_asset_by_object_path(A + rel + '.' + rel.split('/')[-1])
    if ad.is_valid():
        assets.append(ad)
    else:
        log('missing source clip ' + rel)
inputs.assets_to_retarget = assets
inputs.source_mesh = src_mesh
inputs.target_mesh = dst_mesh
inputs.ik_retarget_asset = rtg
inputs.target_path = OUT
inputs.use_source_path = False
inputs.include_referenced_assets = False
inputs.overwrite_existing_files = True
results = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
log('retargeted %d assets' % len(results))

# --- rename to gasp<Name>, drop the sample's notify tracks (their notify classes do not exist in Spiderbench)
by_src = {rel.split('/')[-1]: short for short, rel in CLIPS.items()}
for ad in results:
    obj = ad.get_asset()
    if not isinstance(obj, unreal.AnimSequence):
        continue
    base = str(ad.asset_name)
    short = next((s for src, s in by_src.items() if src in base), None)
    if not short:
        continue
    unreal.AnimationLibrary.remove_all_animation_notify_tracks(obj)
    eal.save_loaded_asset(obj)
    new_path = OUT + '/gasp' + short
    if eal.does_asset_exist(new_path):
        eal.delete_asset(new_path)
    eal.rename_asset(str(ad.package_name), new_path)
    log('clip gasp%s <- %s (%.2fs)' % (short, base, obj.get_play_length()))
eal.save_directory(OUT)
log('done')
