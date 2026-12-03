# Brings the retargeted traversal clips (Import/traversal_gltf/*.glb, glTF from Unreal on the suit's skeleton) onto the
# Blender rig (Art/SpiderMan_Rig.blend) as actions TR_<clip>. The rig came from a glTF of the same skeleton through the same
# importer, so each bone's LOCAL pose (matrix_basis) means the same thing on both: copied 1:1 per frame, by bone name.
# Then renders a contact sheet of the key poses and a video of the animated clips (Saved/anim/traversal_clips.mp4).
#   blender.exe --background --python Tools/blender/traversal_gltf.py
import glob
import math
import os
import subprocess
import sys

import bpy
from mathutils import Matrix

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from rig_common import RIG_BLEND, Rig, U   # noqa: E402

SRC = r'C:/Users/ASUS/spiderbench-ue/Import/traversal_gltf'
OUT = r'C:/Users/ASUS/spiderbench-ue/Saved/anim'
bpy.ops.wm.open_mainfile(filepath=RIG_BLEND)
arm = bpy.data.objects['ARM_SpiderMan']
rig = Rig(arm)
for p in arm.pose.bones:
    for c in p.constraints:
        c.mute = True
    p.rotation_mode = 'QUATERNION'


def core(n):
    n = n.split(':')[-1]
    return n[len('mixamorig_'):] if n.startswith('mixamorig_') else n


tgt = {core(b.name): b.name for b in arm.data.bones if not b.name.startswith(('CTL_', 'POLE_', 'MCH_'))}
results = {}
for glb in sorted(glob.glob(os.path.join(SRC, '*.glb'))):
    name = 'TR_' + os.path.basename(glb)[:-4].split('__')[-1]
    before = set(bpy.data.objects)
    acts_before = set(bpy.data.actions)
    bpy.ops.import_scene.gltf(filepath=glb)
    new = [o for o in bpy.data.objects if o not in before]
    src = next((o for o in new if o.type == 'ARMATURE'), None)
    if not src or not src.animation_data or not src.animation_data.action:
        print('SB_TRG2 no animation in', glb)
    else:
        sact = src.animation_data.action
        f0, f1 = (int(round(v)) for v in sact.frame_range)
        pairs = [(sb.name, tgt[core(sb.name)]) for sb in src.pose.bones if core(sb.name) in tgt]
        if name in bpy.data.actions:
            bpy.data.actions.remove(bpy.data.actions[name])
        tact = bpy.data.actions.new(name)
        tact.use_fake_user = True
        arm.animation_data_create()
        arm.animation_data.action = tact
        # the hips' rest differs between Unreal's glTF (its Z-up conversion) and the rig: map the hips through world space
        # with that rest difference (A); every other bone's local pose is the same on both and copies 1:1
        hs = next(sn for sn, tn in pairs if core(tn) == 'Hips')
        ht = tgt['Hips']
        rotm = lambda M: M.to_quaternion().to_matrix()
        sR = src.matrix_world @ src.data.bones[hs].matrix_local
        tR = arm.matrix_world @ arm.data.bones[ht].matrix_local
        A = rotm(tR) @ rotm(sR).inverted()
        k = (rig.head('LeftFoot') - rig.head('LeftUpLeg')).length / max(((src.matrix_world @ src.data.bones[next(sn for sn, tn in pairs if core(tn) == 'LeftFoot')].head_local) - (src.matrix_world @ src.data.bones[next(sn for sn, tn in pairs if core(tn) == 'LeftUpLeg')].head_local)).length, 1e-6)
        for f in range(f0, f1 + 1):
            bpy.context.scene.frame_set(f)
            for sn, tn in pairs:
                tp = arm.pose.bones[tn]
                if sn == hs:
                    Ms = src.matrix_world @ src.pose.bones[sn].matrix
                    delta = A @ (rotm(Ms) @ rotm(sR).inverted()) @ A.inverted()
                    loc = tR.translation + A @ (Ms.translation - sR.translation) * k
                    tp.matrix = arm.matrix_world.inverted() @ (Matrix.Translation(loc) @ (delta @ rotm(tR)).to_4x4())
                    bpy.context.view_layer.update()
                else:
                    tp.matrix_basis = src.pose.bones[sn].matrix_basis.copy()
                tp.keyframe_insert('rotation_quaternion', frame=f - f0 + 1)
                if core(tn) == 'Hips':
                    tp.keyframe_insert('location', frame=f - f0 + 1)
        results[name] = f1 - f0 + 1
        print('SB_TRG2', name, f1 - f0 + 1, 'frames', len(pairs), 'bones')
    for o in new:
        bpy.data.objects.remove(o)
    for a in set(bpy.data.actions) - acts_before:
        if not a.use_fake_user:
            bpy.data.actions.remove(a)
for m in list(bpy.data.meshes):
    if m.users == 0:
        bpy.data.meshes.remove(m)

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
view = (rig.R * 0.8 + rig.F * 0.6).normalized()


def shoot(path):
    bpy.context.view_layer.update()
    c = rig.pose_head('Hips') + U * 0.1
    cam.location = c + view * 8
    cam.rotation_euler = (-view).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


pose_dir = os.path.join(OUT, 'tr_poses')
os.makedirs(pose_dir, exist_ok=True)
for fl in os.listdir(pose_dir):
    os.remove(os.path.join(pose_dir, fl))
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
if parts:
    lst = os.path.join(OUT, 'tr_list.txt')
    with open(lst, 'w') as fh:
        fh.write(''.join("file '%s'\n" % p.replace('\\', '/') for p in parts))
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', lst, '-c', 'copy',
                    os.path.join(OUT, 'traversal_clips.mp4')], check=True)
print('SB_TRG2 poses', poses)
print('SB_TRG2 clips', clips)
for ob in (cam, sun):
    bpy.data.objects.remove(ob)
sc.world = None
arm.hide_render = False
arm.animation_data.action = None
for p in arm.pose.bones:
    p.matrix_basis = Matrix()
    for c in p.constraints:
        c.mute = False
bpy.ops.wm.save_as_mainfile(filepath=RIG_BLEND)
print('SB_TRG2 saved')
