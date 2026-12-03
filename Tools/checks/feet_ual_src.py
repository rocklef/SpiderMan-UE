# Foot direction in the UAL source clips (before the retarget onto the Mixamo suit): heel->toe yaw / pitch per foot.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/checks/feet_ual_src.py
import math
import unreal
AP = unreal.AnimPoseExtensions
W = unreal.AnimPoseSpaces.WORLD
reg = unreal.AssetRegistryHelpers.get_asset_registry()
assets = reg.get_assets_by_path('/Game/Characters/UAL', recursive=True)
mesh = [a for a in assets if a.asset_class_path.asset_name == 'SkeletalMesh'][0].get_asset()
ref = AP.get_reference_pose(mesh.get_editor_property('skeleton'))
names = [str(n) for n in AP.get_bone_names(ref)]
unreal.log_warning('SB_FEETSRC bones ' + ' '.join(n for n in names if 'foot' in n.lower() or 'toe' in n.lower()))
def find(*keys):
    for n in names:
        if all(k in n for k in keys): return n
FL, TL, FR, TR = find('DEF-foot', '_L'), find('DEF-toe', '_L'), find('DEF-foot', '_R'), find('DEF-toe', '_R')
def yp(pose, a, b):
    d = AP.get_bone_pose(pose, b, W).translation - AP.get_bone_pose(pose, a, W).translation
    return math.degrees(math.atan2(d.y, d.x)), math.degrees(math.atan2(d.z, math.hypot(d.x, d.y)))
def line(tag, pose):
    (ly, lp), (ry, rp) = yp(pose, FL, TL), yp(pose, FR, TR)
    unreal.log_warning('SB_FEETSRC %-24s L yaw %6.1f pitch %6.1f | R yaw %6.1f pitch %6.1f' % (tag, ly, lp, ry, rp))
line('REF', ref)
for a in assets:
    n = str(a.asset_name)
    if a.asset_class_path.asset_name == 'AnimSequence' and any(n.endswith(k) for k in ('Idle_Loop', 'Crouch_Idle_Loop', 'Jump_Land', 'Roll', 'Walk_Loop')):
        line(n[-22:], AP.get_anim_pose_at_time(a.get_asset(), 0.0, unreal.AnimPoseEvaluationOptions()))
