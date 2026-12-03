# Foot direction per clip on the Mixamo suit: heel->toe yaw / pitch of each foot (component space) at a few times, plus
# the reference pose. A twisted foot shows as a yaw far from the other foot's mirror.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/checks/feet_clips.py
import math
import unreal
AP = unreal.AnimPoseExtensions
W = unreal.AnimPoseSpaces.WORLD
reg = unreal.AssetRegistryHelpers.get_asset_registry()
mx = unreal.load_asset('/Game/Characters/MX/Model/spiderman_mx/SkeletalMeshes/SpiderMan')
ref = AP.get_reference_pose(mx.get_editor_property('skeleton'))
names = [str(n) for n in AP.get_bone_names(ref)]
def bone(core):
    for n in names:
        if n.replace('mixamorig_', '').split('_')[0] == core or n.endswith(':' + core):
            return n
    return None
B = {k: bone(k) for k in ('LeftFoot', 'LeftToeBase', 'RightFoot', 'RightToeBase', 'LeftLeg', 'RightLeg', 'Hips')}
unreal.log_warning('SB_FEET bones %s' % B)
def yawpitch(pose, a, b):
    pa = AP.get_bone_pose(pose, B[a], W).translation
    pb = AP.get_bone_pose(pose, B[b], W).translation
    d = pb - pa
    return math.degrees(math.atan2(d.y, d.x)), math.degrees(math.atan2(d.z, math.hypot(d.x, d.y)))
def line(tag, pose):
    ly, lp = yawpitch(pose, 'LeftFoot', 'LeftToeBase')
    ry, rp = yawpitch(pose, 'RightFoot', 'RightToeBase')
    unreal.log_warning('SB_FEET %-28s L yaw %6.1f pitch %6.1f | R yaw %6.1f pitch %6.1f' % (tag, ly, lp, ry, rp))
line('REF', ref)
opts = unreal.AnimPoseEvaluationOptions()
for a in reg.get_assets_by_path('/Game/Characters/MX', recursive=True):
    if a.asset_class_path.asset_name != 'AnimSequence':
        continue
    seq = a.get_asset()
    ln = seq.get_play_length()
    for f in (0.0, 0.5):
        line('%s@%.0f%%' % (str(a.asset_name)[:22], f * 100), AP.get_anim_pose_at_time(seq, ln * f, opts))
