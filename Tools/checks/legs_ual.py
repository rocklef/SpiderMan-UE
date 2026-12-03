# Compares leg joint positions: UAL Idle_Loop (source rig) vs its retarget on the Mixamo suit.
import unreal
AP = unreal.AnimPoseExtensions
reg = unreal.AssetRegistryHelpers.get_asset_registry()
W = unreal.AnimPoseSpaces.WORLD
def p(v): return '(%.0f,%.0f,%.0f)' % (v.x, v.y, v.z)
def dump(tag, anim_path, mesh, bones):
    ref = AP.get_reference_pose(mesh.get_editor_property('skeleton'))
    pose = AP.get_anim_pose_at_time(unreal.load_asset(anim_path), 0.0, unreal.AnimPoseEvaluationOptions())
    unreal.log_warning('SB_LEGS %s ' % tag + ' | '.join('%s ref%s anim%s' % (b[-12:], p(AP.get_bone_pose(ref, b, W).translation), p(AP.get_bone_pose(pose, b, W).translation)) for b in bones))
src_mesh = [a for a in reg.get_assets_by_path('/Game/Characters/UAL', recursive=True) if a.asset_class_path.asset_name == 'SkeletalMesh'][0].get_asset()
src_anim = [a for a in reg.get_assets_by_path('/Game/Characters/UAL', recursive=True) if str(a.asset_name).endswith('StandardIdle_Loop')][0]
dump('UAL', str(src_anim.package_name), src_mesh, ['DEF-hips', 'DEF-thigh_L', 'DEF-shin_L', 'DEF-foot_L', 'DEF-thigh_R', 'DEF-foot_R'])
mx = unreal.load_asset('/Game/Characters/MX/Model/spiderman_mx/SkeletalMeshes/SpiderMan')
dump('MX ', '/Game/Characters/MX/UAL/ualIdleLoop', mx, ['mixamorig_Hips', 'mixamorig_LeftUpLeg', 'mixamorig_LeftLeg', 'mixamorig_LeftFoot', 'mixamorig_RightUpLeg', 'mixamorig_RightFoot'])
names = [str(n) for n in AP.get_bone_names(AP.get_reference_pose(src_mesh.get_editor_property('skeleton')))]
unreal.log_warning('SB_LEGS ual leg bones: ' + ' '.join(n for n in names if any(k in n for k in ('thigh', 'shin', 'foot', 'toe', 'leg'))))
