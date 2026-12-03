# Walk cycle on the Spider-Man rig (Art/SpiderMan_Rig.blend): 32 frames at 30 fps = two steps of 0.6 m, feet locked to
# the ground while planted (no sliding), heel strike -> flat -> toe off, swing foot lifted on an arc, hips bob (low just
# after contact, high at passing) and sway over the standing leg, hips and shoulders counter-rotate, arms swing opposite
# the legs a little behind them (overlap). Saves the action AN_SpiderMan_Walk into the rig file and renders a side /
# three-quarter video to Saved/anim/walk.mp4.
#   blender.exe --background --python Tools/blender/anim_walk.py
import math
import os
import subprocess
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from rig_common import RIG_BLEND, Rig, U, smooth   # noqa: E402

bpy.ops.wm.open_mainfile(filepath=RIG_BLEND)
arm = bpy.data.objects['ARM_SpiderMan']
rig = Rig(arm)
F, R = rig.F, rig.R
pb = arm.pose.bones
CYCLE, STRIDE, CYCLES = 32, 0.6, 3
SPEED = 2 * STRIDE / CYCLE          # metres per frame
for p in pb:
    p.matrix_basis = Matrix()
bpy.context.view_layer.update()
if 'AN_SpiderMan_Walk' in bpy.data.actions:
    bpy.data.actions.remove(bpy.data.actions['AN_SpiderMan_Walk'])
act = bpy.data.actions.new('AN_SpiderMan_Walk')
arm.animation_data_create()
arm.animation_data.action = act

hip0 = rig.head('Hips')
torso_rest = (rig.W @ arm.data.bones['CTL_torso'].matrix_local).to_3x3()
foot_rest = {S: (rig.W @ arm.data.bones['CTL_foot_' + S].matrix_local) for S in ('Left', 'Right')}
ARM_LEN = {S: (rig.head(S + 'ForeArm') - rig.head(S + 'Arm')).length + (rig.head(S + 'Hand') - rig.head(S + 'ForeArm')).length for S in ('Left', 'Right')}
STANCE = 0.6                       # fraction of the cycle a foot is planted


def foot_state(t, offset):
    """Where one foot is (forward distance along the walk, lift, pitch) at cycle time t; offset 0 = left, 0.5 = right."""
    u = (t + offset) % 1.0
    n = math.floor(t + offset)                         # completed cycles of this foot
    contact_x = n * 2 * STRIDE + STRIDE * 0.5          # where it was planted this cycle (relative to the body's start)
    if u < STANCE:   # planted: heel strike -> flat -> heel peels up before toe off
        pitch = 14 * (1 - smooth(u / 0.12)) - 28 * smooth((u - (STANCE - 0.15)) / 0.15)
        return contact_x, 0.0, pitch
    s = (u - STANCE) / (1 - STANCE)                    # swing: to the next contact 2 strides on
    # the foot travels under the hip — lifted most while passing it (knee bent), never kicked up behind
    x = contact_x + 2 * STRIDE * (s * s * (3 - 2 * s) * 0.6 + s * 0.4)
    lift = 0.13 * math.sin(math.pi * min(1.0, s / 0.85)) ** 1.5
    return x, lift, -28 * (1 - smooth(s / 0.3)) + 12 * smooth((s - 0.7) / 0.3)


def rot_about(axis, deg):
    return Matrix.Rotation(math.radians(deg), 3, axis)


frames = CYCLE * CYCLES
for f in range(frames + 1):
    t = f / CYCLE
    body_x = SPEED * f
    ph = 2 * math.pi * t
    # torso: forward travel, bob (low just after each contact, high at passing), sway over the standing leg, hip yaw
    bob = -0.035 * (0.5 + 0.5 * math.cos(2 * ph - 0.5))
    sway = -0.025 * math.cos(ph - math.pi / 2)        # toward the left foot while it stands (first half)
    yaw = -6 * math.cos(ph)                           # left leg forward -> left hip forward
    pos = hip0 + F * body_x + U * (bob + 0.005) + R * sway
    rig.set_world('CTL_torso', Matrix.Translation(pos) @ (rot_about(U, yaw) @ torso_rest).to_4x4())
    pb['CTL_torso'].keyframe_insert('location', frame=f + 1)
    pb['CTL_torso'].keyframe_insert('rotation_quaternion', frame=f + 1)
    # spine counter-rotates the hips, a slight forward lean; head steady
    for n, k in (('Spine', 0.3), ('Spine1', 0.35), ('Spine2', 0.35)):
        p = rig.p(n)
        p.rotation_quaternion = (1, 0, 0, 0)
    bpy.context.view_layer.update()
    for n, k in (('Spine', 0.3), ('Spine1', 0.35), ('Spine2', 0.35)):
        M = rig.world(n)
        rig.set_world(n, Matrix.Translation(M.translation) @ (rot_about(U, -yaw * 1.9 * k) @ rot_about(R, -3.5) @ M.to_3x3()).to_4x4())
        rig.p(n).keyframe_insert('rotation_quaternion', frame=f + 1)
    # feet: locked where they were planted, lifted on an arc while swinging
    for S, off, side in (('Left', 0.0, -1), ('Right', 0.5, 1)):
        x, lift, pitch = foot_state(t, off)
        ankle = rig.head(S + 'Foot') + F * x + U * lift
        M = Matrix.Translation(ankle) @ (rot_about(R, -pitch) @ foot_rest[S].to_3x3()).to_4x4()
        rig.set_world('CTL_foot_' + S, M)
        pb['CTL_foot_' + S].keyframe_insert('location', frame=f + 1)
        pb['CTL_foot_' + S].keyframe_insert('rotation_quaternion', frame=f + 1)
        rig.set_world('POLE_knee_' + S, Matrix.Translation(ankle + U * 0.5 + F * 0.7 + rig.side(S) * 0.05))
        pb['POLE_knee_' + S].keyframe_insert('location', frame=f + 1)
    # arms: opposite the legs, 2 frames behind them; elbows a little bent, pointing back
    ta = (f - 2) / CYCLE
    for S, sgn in (('Left', -1), ('Right', 1)):
        a = math.radians(30) * sgn * math.cos(2 * math.pi * ta)   # + = forward
        sh = rig.pose_head(S + 'Arm')
        d = (-U * math.cos(a) + F * math.sin(a) + rig.side(S) * 0.18).normalized()
        hand = sh + d * ARM_LEN[S] * 0.8 + F * (0.1 + 0.06 * max(0.0, math.sin(a)))   # elbows bent, forearms lead the swing
        rig.set_world('CTL_hand_' + S, Matrix.Translation(hand))
        pb['CTL_hand_' + S].keyframe_insert('location', frame=f + 1)
        rig.set_world('POLE_elbow_' + S, Matrix.Translation(sh - F * 0.6 - U * 0.3 + rig.side(S) * 0.15))
        pb['POLE_elbow_' + S].keyframe_insert('location', frame=f + 1)
        pb['CTL_hand_' + S]['fist'] = 0.3
        pb['CTL_hand_' + S].keyframe_insert('["fist"]', frame=f + 1)
act.use_fake_user = True
sc = bpy.context.scene
sc.render.fps = 30
sc.frame_start, sc.frame_end = 1, frames + 1
print('SB_WALK keyed', frames + 1, 'frames')

# ---------------------------------------------------------------- review video
OUT = r'C:/Users/ASUS/spiderbench-ue/Saved/anim'
os.makedirs(OUT, exist_ok=True)
sc.render.engine = 'BLENDER_EEVEE'
sc.render.resolution_x, sc.render.resolution_y = 640, 400
world = bpy.data.worlds.new('W')
world.use_nodes = True
world.node_tree.nodes['Background'].inputs[0].default_value = (0.72, 0.76, 0.82, 1)
sc.world = world
sun = bpy.data.objects.new('Sun', bpy.data.lights.new('Sun', 'SUN'))
sun.data.energy = 3.5
sun.rotation_euler = (math.radians(50), 0, math.radians(30))
sc.collection.objects.link(sun)
bpy.ops.mesh.primitive_plane_add(size=60, location=(hip0.x, hip0.y, 0))
ground = bpy.context.active_object
mat = bpy.data.materials.new('Ground')
mat.use_nodes = True
tex = mat.node_tree.nodes.new('ShaderNodeTexChecker')
tex.inputs['Scale'].default_value = 40
mat.node_tree.links.new(tex.outputs['Color'], mat.node_tree.nodes['Principled BSDF'].inputs['Base Color'])
ground.data.materials.append(mat)
cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
cam.data.lens = 50
sc.collection.objects.link(cam)
sc.camera = cam
arm.hide_render = True
frames_dir = os.path.join(OUT, 'walk_frames')
os.makedirs(frames_dir, exist_ok=True)
for f in range(1, frames + 2):
    sc.frame_set(f)
    c = rig.head('Hips') + F * SPEED * (f - 1)
    view = (R * 0.8 - F * 0.45).normalized() if f < frames / 2 else R
    cam.location = c + view * 5.5 + U * 0.25
    cam.rotation_euler = (c + U * 0.05 - cam.location).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = os.path.join(frames_dir, '%04d.png' % f)
    bpy.ops.render.render(write_still=True)
subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-framerate', '30', '-i', os.path.join(frames_dir, '%04d.png'),
                '-pix_fmt', 'yuv420p', '-vcodec', 'libx264', '-crf', '20', os.path.join(OUT, 'walk.mp4')], check=True)
print('SB_WALK video', os.path.join(OUT, 'walk.mp4'))

# keep the action in the rig file (scene helpers removed again)
for ob in (cam, sun, ground):
    bpy.data.objects.remove(ob)
sc.world = None
arm.hide_render = False
arm.animation_data.action = None
bpy.ops.wm.save_as_mainfile(filepath=RIG_BLEND)
print('SB_WALK saved into', RIG_BLEND)
