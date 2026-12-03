# Brings the retargeted traversal clips (Import/traversal/*.fbx, exported from Unreal on the suit's Mixamo skeleton) onto the
# Blender rig (Art/SpiderMan_Rig.blend) as actions TR_<clip>, and renders a review: a contact sheet of the single-pose clips
# (swing / air key poses) and a video of the animated ones.
# Transfer is rest-relative per bone: each source bone's rotation change from its rest is applied to the same bone of the
# rig from the rig's rest, after one global alignment (any facing / axis difference between the FBX and the rig), so bone
# roll and import axis conventions cannot twist anything. The rig's constraints are muted while these play (FK clips).
#   blender.exe --background --python Tools/blender/traversal_review.py
import glob
import math
import os
import subprocess
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from rig_common import RIG_BLEND, Rig, U   # noqa: E402

SRC = r'C:/Users/ASUS/spiderbench-ue/Import/traversal'
OUT = r'C:/Users/ASUS/spiderbench-ue/Saved/anim'
bpy.ops.wm.open_mainfile(filepath=RIG_BLEND)
arm = bpy.data.objects['ARM_SpiderMan']
rig = Rig(arm)
W = arm.matrix_world.copy()
for pbn in arm.pose.bones:
    for c in pbn.constraints:
        c.mute = True
    pbn.rotation_mode = 'QUATERNION'


def core(n):
    n = n.split(':')[-1]
    return n[len('mixamorig_'):] if n.startswith('mixamorig_') else n


def order(bones):
    out = []
    def walk(b):
        out.append(b)
        for c in b.children:
            walk(c)
    for b in bones:
        if b.parent is None:
            walk(b)
    return out


tgt_by_core = {core(b.name): b.name for b in arm.data.bones if not b.name.startswith(('CTL_', 'POLE_', 'MCH_'))}
results = {}
for fbx in sorted(glob.glob(os.path.join(SRC, '*.fbx'))):
    name = 'TR_' + os.path.basename(fbx)[:-4].split('__')[-1]
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=fbx, ignore_leaf_bones=True, automatic_bone_orientation=False, use_anim=True)
    new = [o for o in bpy.data.objects if o not in before]
    src = next((o for o in new if o.type == 'ARMATURE'), None)
    if not src or not src.animation_data or not src.animation_data.action:
        print('SB_TRV no animation in', fbx)
        for o in new:
            bpy.data.objects.remove(o)
        continue
    sact = src.animation_data.action
    f0, f1 = (int(round(v)) for v in sact.frame_range)
    # Unreal exports the suit's top bone (the hips) as the FBX root node, which Blender turns into the armature OBJECT:
    # its animation is the hips motion. Its rest (bind) transform is read with the animation detached.
    src.animation_data.action = None
    bpy.context.view_layer.update()
    sW_rest = src.matrix_world.copy()
    src.animation_data.action = sact
    hips_c = 'Hips'
    src_by_core = {core(b.name): b for b in src.data.bones}
    pairs = [(src_by_core[c], tgt_by_core[c]) for c in (core(b.name) for b in order(src.data.bones)) if c in tgt_by_core]
    rot = lambda M: M.to_quaternion().to_matrix()
    t_rest_h = W @ arm.data.bones[tgt_by_core[hips_c]].matrix_local
    A = rot(t_rest_h) @ rot(sW_rest).inverted()                      # global alignment rest -> rest
    # scale from the legs (hip joint -> ankle at rest), not from the root node's height (unreliable in the FBX bind)
    sl = ((sW_rest @ src_by_core['LeftFoot'].head_local) - (sW_rest @ src_by_core['LeftUpLeg'].head_local)).length
    tl = (rig.head('LeftFoot') - rig.head('LeftUpLeg')).length
    scale = tl / max(sl, 1e-6)
    bpy.context.scene.frame_set(f0)
    p0 = A @ src.matrix_world.translation * scale
    if name in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions[name])
    tact = bpy.data.actions.new(name)
    tact.use_fake_user = True
    arm.animation_data_create()
    for f in range(f0, f1 + 1):
        bpy.context.scene.frame_set(f)
        arm.animation_data.action = tact
        sW = src.matrix_world.copy()
        items = [(None, tgt_by_core[hips_c])] + pairs
        for sb, tn in items:
            if sb is None:   # the hips: the armature object's own motion
                Ms, Rs = sW, sW_rest
            else:
                Ms, Rs = sW @ src.pose.bones[sb.name].matrix, sW @ sb.matrix_local
                Rs = sW_rest @ sb.matrix_local
                Ms = sW @ src.pose.bones[sb.name].matrix
            delta = A @ (rot(Ms) @ rot(Rs).inverted()) @ A.inverted()
            tb = arm.data.bones[tn]
            Rt = W @ tb.matrix_local
            tp = arm.pose.bones[tn]
            bpy.context.view_layer.update()
            loc = (W @ tp.matrix).translation
            if sb is None:
                p = A @ sW.translation * scale   # hips: travel relative to the first frame, height above the source ground
                loc = Vector((t_rest_h.translation.x + p.x - p0.x, t_rest_h.translation.y + p.y - p0.y, p.z))
            tp.matrix = W.inverted() @ (Matrix.Translation(loc) @ (delta @ rot(Rt)).to_4x4())
            bpy.context.view_layer.update()
            tp.keyframe_insert('rotation_quaternion', frame=f - f0 + 1)
            if sb is None:
                tp.keyframe_insert('location', frame=f - f0 + 1)
    results[name] = f1 - f0 + 1
    print('SB_TRV', name, f1 - f0 + 1, 'frames, scale %.3f' % scale)
    for o in new:
        bpy.data.objects.remove(o)
    for a in list(bpy.data.actions):
        if a.users == 0 and not a.use_fake_user:
            bpy.data.actions.remove(a)

# ---------------------------------------------------------------- review renders
sc = bpy.context.scene
sc.render.fps = 30
sc.render.engine = 'BLENDER_EEVEE'
world = bpy.data.worlds.new('W')
world.use_nodes = True
world.node_tree.nodes['Background'].inputs[0].default_value = (0.7, 0.75, 0.82, 1)
sc.world = world
sun = bpy.data.objects.new('Sun', bpy.data.lights.new('Sun', 'SUN'))
sun.data.energy = 3.6
sun.rotation_euler = (math.radians(45), 0, math.radians(35))
sc.collection.objects.link(sun)
cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
cam.data.type, cam.data.ortho_scale = 'ORTHO', 3.0
sc.collection.objects.link(cam)
sc.camera = cam
arm.hide_render = True
F, R = rig.F, rig.R
view = (R * 0.8 + F * 0.6).normalized()


def shoot(path):
    bpy.context.view_layer.update()
    c = rig.pose_head('Hips') + U * 0.1
    cam.location = c + view * 8
    cam.rotation_euler = (-view).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


os.makedirs(OUT, exist_ok=True)
pose_dir = os.path.join(OUT, 'tr_poses')
os.makedirs(pose_dir, exist_ok=True)
sc.render.resolution_x, sc.render.resolution_y = 300, 380
poses = [n for n, k in results.items() if k <= 3]
for n in poses:
    arm.animation_data.action = bpy.data.actions[n]
    sc.frame_set(1)
    shoot(os.path.join(pose_dir, n + '.png'))
sc.render.resolution_x, sc.render.resolution_y = 640, 480
clips = [n for n, k in results.items() if k > 3]
parts = []
for n in clips:
    arm.animation_data.action = bpy.data.actions[n]
    d = os.path.join(OUT, 'tr_' + n)
    os.makedirs(d, exist_ok=True)
    for fl in os.listdir(d):
        os.remove(os.path.join(d, fl))
    for f in range(1, min(results[n], 150) + 1):
        sc.frame_set(f)
        shoot(os.path.join(d, '%04d.png' % f))
    mp4 = os.path.join(OUT, n + '.mp4')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-framerate', '30', '-i', os.path.join(d, '%04d.png'),
                    '-pix_fmt', 'yuv420p', '-vcodec', 'libx264', '-crf', '20', mp4], check=True)
    parts.append(mp4)
lst = os.path.join(OUT, 'tr_list.txt')
with open(lst, 'w') as fh:
    fh.write(''.join("file '%s'\n" % p.replace('\\', '/') for p in parts))
subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', lst, '-c', 'copy',
                os.path.join(OUT, 'traversal_clips.mp4')], check=True)
print('SB_TRV poses', poses)
print('SB_TRV clips', clips)

for ob in (cam, sun):
    bpy.data.objects.remove(ob)
sc.world = None
arm.hide_render = False
arm.animation_data.action = None
for pbn in arm.pose.bones:
    pbn.matrix_basis = Matrix()
    for c in pbn.constraints:
        c.mute = False
bpy.ops.wm.save_as_mainfile(filepath=RIG_BLEND)
print('SB_TRV saved')
