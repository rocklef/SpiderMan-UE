# Root bone of the traversal clips: its pose and the root-motion settings that decide whether Unreal keeps it.
import unreal
AP = unreal.AnimPoseExtensions
o = unreal.AnimPoseEvaluationOptions()
for clip in ('Locomotion/Idle/Ground_Idle', 'Locomotion/Running', 'AirTime/Apex_F', 'WebSwinging/Swings/Straight/3_2'):
    a = unreal.load_asset('/Game/Character/Animation/' + clip)
    p = AP.get_anim_pose_at_time(a, 0.0, o)
    r = AP.get_bone_pose(p, 'root', unreal.AnimPoseSpaces.LOCAL)
    pl = AP.get_bone_pose(p, 'pelvis', unreal.AnimPoseSpaces.LOCAL)
    unreal.log_warning('SB_TROOT %-34s root t=%s r=%s | pelvis local t=%s | rootmotion=%s lock=%s force=%s' % (
        clip, r.translation, r.rotation.rotator(), pl.translation, a.get_editor_property('enable_root_motion'),
        a.get_editor_property('root_motion_root_lock'), a.get_editor_property('force_root_lock')))
