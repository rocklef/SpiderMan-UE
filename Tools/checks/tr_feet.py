# Foot / pelvis heights (component space, cm) of the traversal model: reference pose vs its ground clips.
import unreal
AP = unreal.AnimPoseExtensions
W = unreal.AnimPoseSpaces.WORLD
mesh = unreal.load_asset('/Game/Character/Meshes/Spidey_OldSchool/OldSchool')
b = mesh.get_bounds()
unreal.log_warning('SB_TF mesh bounds origin %s extent %s' % (b.origin, b.box_extent))
ref = AP.get_reference_pose(mesh.get_editor_property('skeleton'))
def z(pose, n):
    return AP.get_bone_pose(pose, n, W).translation
for n in ('root', 'pelvis', 'foot_l', 'ball_l'):
    unreal.log_warning('SB_TF ref %-7s %s' % (n, z(ref, n)))
o = unreal.AnimPoseEvaluationOptions()
for clip in ('Locomotion/Idle/Ground_Idle', 'Locomotion/Running', 'Locomotion/Jog_Forward1', 'Land/Land', 'Locomotion/Idle/Perch_F'):
    a = unreal.load_asset('/Game/Character/Animation/' + clip)
    p = AP.get_anim_pose_at_time(a, 0.0, o)
    unreal.log_warning('SB_TF %-28s pelvis %s foot_l %s ball_l %s' % (clip, z(p, 'pelvis'), z(p, 'foot_l'), z(p, 'ball_l')))
