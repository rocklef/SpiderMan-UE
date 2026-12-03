# Imports the authored swing cycle (Import/mx/spiderman_swing.glb from Tools/blender/swing_cycle.py: mxSwingR / mxSwingL on
# the suit's own rig) to /Game/Characters/MXSwing and copies the clips onto the game's suit skeleton with a same-rig
# retarget (identical bones and proportions, so the poses carry over unchanged) into /Game/Characters/MX/Swing.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/import_swing.py
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.normpath(os.path.join(HERE, '..', 'Import', 'mx', 'spiderman_swing.glb'))
LIB = '/Game/Characters/MXSwing'
DST = '/Game/Characters/MX/Swing'
MX_MESH = '/Game/Characters/MX/Model/spiderman_mx/SkeletalMeshes/SpiderMan'
MX_RIG = '/Game/Characters/MX/UAL/Retarget/IK_MX_UAL'
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
reg = unreal.AssetRegistryHelpers.get_asset_registry()


def log(m):
    unreal.log_warning('SB_SWINGIMP ' + m)


t = unreal.AssetImportTask()
t.filename = SRC
t.destination_path = LIB
t.automated = True
t.save = True
t.replace_existing = True
at.import_asset_tasks([t])
assets = reg.get_assets_by_path(LIB, recursive=True)
src_mesh = [a for a in assets if a.asset_class_path.asset_name == 'SkeletalMesh'][0].get_asset()
clips = [a for a in assets if a.asset_class_path.asset_name == 'AnimSequence']
log('imported: ' + ', '.join(str(a.asset_name) for a in clips))
dst_mesh = unreal.load_asset(MX_MESH)
dst_rig = unreal.load_asset(MX_RIG)

for n in ('IK_MXSwing', 'RTG_MXSwing_to_MX'):
    if eal.does_asset_exist('%s/Retarget/%s' % (DST, n)):
        eal.delete_asset('%s/Retarget/%s' % (DST, n))
src_rig = at.create_asset('IK_MXSwing', DST + '/Retarget', unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
c = unreal.IKRigController.get_controller(src_rig)
c.set_skeletal_mesh(src_mesh)
dc = unreal.IKRigController.get_controller(dst_rig)
c.set_retarget_root(dc.get_retarget_root())
for ch in dc.get_retarget_chains():   # the same chains on the same bone names
    g = ch.get_editor_property
    c.add_retarget_chain(g('chain_name'), g('start_bone').get_editor_property('bone_name'), g('end_bone').get_editor_property('bone_name'), '')
eal.save_loaded_asset(src_rig)

rtg = at.create_asset('RTG_MXSwing_to_MX', DST + '/Retarget', unreal.IKRetargeter, unreal.IKRetargetFactory())
rc = unreal.IKRetargeterController.get_controller(rtg)
rc.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, src_rig)
rc.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, dst_rig)
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, src_mesh)
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, dst_mesh)
rc.add_default_ops()
for i in reversed(range(rc.get_num_retarget_ops())):
    name = str(rc.get_op_name(i)) if hasattr(rc, 'get_op_name') else ''
    if 'root' in name.lower() and 'motion' in name.lower():
        rc.remove_op(i) if hasattr(rc, 'remove_op') else rc.remove_retarget_op(i)
rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.SOURCE, src_rig)
rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.TARGET, dst_rig)
rc.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
eal.save_loaded_asset(rtg)

inp = unreal.IKRetargetBatchOperationInputs()
inp.assets_to_retarget = clips
inp.source_mesh = src_mesh
inp.target_mesh = dst_mesh
inp.ik_retarget_asset = rtg
inp.target_path = DST
inp.use_source_path = False
inp.include_referenced_assets = False
inp.overwrite_existing_files = True
for ad in unreal.IKRetargetBatchOperation.run_batch_retarget(inp):
    a = ad.get_asset()
    if not isinstance(a, unreal.AnimSequence):
        continue
    base = str(ad.asset_name)
    want = base[base.index('mx'):] if 'mx' in base else None   # spiderman_swingmxFlipFront -> mxFlipFront
    if want:
        new = '%s/%s' % (DST, want)
        if eal.does_asset_exist(new):
            eal.delete_asset(new)
        eal.rename_asset(str(ad.package_name), new)
        log('clip %s <- %s (%.2fs)' % (want, base, a.get_play_length()))
eal.save_directory(DST)
log('done')
