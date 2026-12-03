# Swing cycle for the Mixamo suit (Phase A): five key poses across the arc — catch, swing-down, bottom tuck, rising kick,
# release — keyed on the suit's own rig (Import/mx/spiderman_mx.glb, the exact rig the game uses; nothing re-rigged) as two
# actions, mxSwingR (web in the right hand) and mxSwingL. In the game the clip is sampled by the swing phase, not by time:
# frame 1 = phase -1 (behind, just caught) ... frame 41 = phase +1 (front, release).
# Limbs are posed by direction in the body frame (up = along the web, forward = travel), so the poses do not depend on the
# rig's bone roll; every pose is checked for joint ranges (no hyper-extended knees / elbows, no over-raised shoulders).
#   blender.exe --background --factory-startup --python Tools/blender/swing_cycle.py -- review|export
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
SRC = os.path.join(ROOT, 'Import', 'mx', 'spiderman_mx.glb')
OUT_GLB = os.path.join(ROOT, 'Import', 'mx', 'spiderman_swing.glb')
OUT_REVIEW = os.path.join(ROOT, 'Saved', 'swing_review')
MODE = sys.argv[sys.argv.index('--') + 1] if '--' in sys.argv else 'review'
KEYS = [1, 11, 21, 31, 41]

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SRC)
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
body = next(o for o in bpy.data.objects if o.type == 'MESH')
for a in list(bpy.data.actions):
    bpy.data.actions.remove(a)
if arm.animation_data:
    arm.animation_data.action = None
pb = arm.pose.bones
names = {b.name.split(':')[-1].split('_')[-1] if ':' in b.name else b.name.replace('mixamorig_', '').replace('mixamorig:', ''): b.name for b in pb}


def bone(n):
    for k in (n, 'mixamorig:' + n, 'mixamorig_' + n):
        if k in pb:
            return pb[k]
    raise KeyError(n)


W = arm.matrix_world
def head(n): return W @ bone(n).bone.head_local
def tail(n): return W @ bone(n).bone.tail_local


# body frame from the rest pose: forward along the feet, right toward the right shoulder
U = Vector((0, 0, 1))
F = (head('LeftToeBase') - head('LeftFoot'))
F.z = 0
F.normalize()
R = F.cross(U).normalized()
if (head('RightArm') - head('Hips')).dot(R) < 0:
    R = -R
print('SB_SWING frame F=%s R=%s' % (tuple(round(v, 2) for v in F), tuple(round(v, 2) for v in R)))


def reset():
    for p in pb:
        p.rotation_mode = 'QUATERNION'
        p.rotation_quaternion = (1, 0, 0, 0)
        p.location = (0, 0, 0)
    bpy.context.view_layer.update()


def aim(n, d):
    """Turn bone n (and its children) so that head -> tail points along world direction d (minimal twist)."""
    p = bone(n)
    bpy.context.view_layer.update()
    M = W @ p.matrix
    cur = (W @ p.tail - W @ p.head).normalized()
    q = cur.rotation_difference(d.normalized())
    Mn = Matrix.Translation(M.translation) @ (q.to_matrix() @ M.to_3x3()).to_4x4()
    p.matrix = W.inverted() @ Mn
    bpy.context.view_layer.update()


def turn(n, axis, deg):
    p = bone(n)
    bpy.context.view_layer.update()
    M = W @ p.matrix
    Mn = Matrix.Translation(M.translation) @ (Matrix.Rotation(math.radians(deg), 3, axis) @ M.to_3x3()).to_4x4()
    p.matrix = W.inverted() @ Mn
    bpy.context.view_layer.update()


def v(f=0.0, u=0.0, s=0.0):
    return F * f + U * u + R * s


# key poses, for the web in the RIGHT hand (the left-hand clip mirrors the side terms). Per pose: spine lean back (deg per
# spine bone, + = chest back), head look (deg), web arm (upper, fore), free arm (upper, fore), legs (thigh, shin) x2.
# Directions: f = forward (travel), u = up (along the web), s = toward the RIGHT side.
POSES = [
    # catch: just caught behind the anchor — web arm straight up the line, body stretched, legs trailing back
    dict(lean=6, look=-6, web=(v(0.15, 1, 0.12), v(0.12, 1, 0.08)), free=(v(-0.55, -0.5, -0.45), v(-0.2, -0.8, -0.3)),
         legs=((v(-0.45, -0.85, 0.08), v(-0.75, -0.6, 0.05)), (v(-0.3, -0.9, -0.08), v(-0.55, -0.8, -0.05)))),
    # swing-down: falling into the arc, knees starting to bend
    dict(lean=2, look=-4, web=(v(0.1, 1, 0.12), v(0.1, 1, 0.08)), free=(v(-0.2, -0.8, -0.45), v(0.1, -0.9, -0.3)),
         legs=((v(-0.15, -0.95, 0.08), v(-0.6, -0.8, 0.05)), (v(0.05, -0.95, -0.08), v(-0.45, -0.85, -0.05)))),
    # bottom: fastest point, hanging straight down the web, knees tucked up
    dict(lean=-6, look=4, web=(v(0.05, 1, 0.1), v(0.05, 1, 0.06)), free=(v(0.35, -0.75, -0.45), v(0.6, -0.5, -0.25)),
         legs=((v(0.95, -0.3, 0.12), v(-0.25, -0.97, 0.05)), (v(0.85, -0.5, -0.12), v(-0.35, -0.94, -0.05)))),
    # rising: legs kick forward and up, chest opens, free arm reaches ahead
    dict(lean=8, look=6, web=(v(-0.1, 1, 0.1), v(-0.05, 1, 0.06)), free=(v(0.85, 0.15, -0.4), v(0.95, 0.3, -0.15)),
         legs=((v(0.9, -0.3, 0.1), v(0.55, -0.85, 0.05)), (v(0.8, -0.45, -0.1), v(0.4, -0.9, -0.05)))),
    # release: at the top of the arc, body long, legs out front, free arm out to the side ready for the next web
    dict(lean=10, look=8, web=(v(-0.25, 1, 0.15), v(-0.2, 1, 0.1)), free=(v(0.55, 0.35, -0.75), v(0.7, 0.5, -0.5)),
         legs=((v(0.85, -0.15, 0.12), v(0.85, -0.45, 0.06)), (v(0.95, -0.05, -0.12), v(0.9, -0.35, -0.06)))),
]


def mirror(d):
    return d - R * (2 * d.dot(R))


def pose(P, web_right):
    reset()
    mir = (lambda d: d) if web_right else mirror
    W_, Fr = ('Right', 'Left') if web_right else ('Left', 'Right')
    for n in ('Spine', 'Spine1', 'Spine2'):
        turn(n, R, P['lean'])
    turn('Neck', R, -P['lean'] * 1.5 + P['look'])
    # shoulders follow the arms a little (raises the web-side clavicle instead of folding the deltoid)
    aim(W_ + 'Shoulder', (tail(W_ + 'Shoulder') - head(W_ + 'Shoulder')).normalized() + U * 0.45)
    aim(W_ + 'Arm', mir(P['web'][0]))
    aim(W_ + 'ForeArm', mir(P['web'][1]))
    aim(Fr + 'Arm', mir(P['free'][0]))
    aim(Fr + 'ForeArm', mir(P['free'][1]))
    (thR, shR), (thL, shL) = P['legs']
    if not web_right:
        (thR, shR), (thL, shL) = (mirror(thL), mirror(shL)), (mirror(thR), mirror(shR))
    for side, th, sh in (('Right', thR, shR), ('Left', thL, shL)):
        aim(side + 'UpLeg', th)
        aim(side + 'Leg', sh)
        turn(side + 'Foot', R, -15)   # toes pointed a little


def check(tag):
    """Joint ranges of the current pose: knee / elbow flexion in degrees and its direction (- = hyper-extended)."""
    out = []
    for side in ('Left', 'Right'):
        th = (tail(side + 'UpLeg') - head(side + 'UpLeg')).normalized()
        bpy.context.view_layer.update()
        a = (W @ bone(side + 'UpLeg').tail - W @ bone(side + 'UpLeg').head).normalized()
        b = (W @ bone(side + 'Leg').tail - W @ bone(side + 'Leg').head).normalized()
        knee = math.degrees(a.angle(b))
        flex = a.cross(b).dot(R)   # knee flexion turns the shin back: negative about R
        a2 = (W @ bone(side + 'Arm').tail - W @ bone(side + 'Arm').head).normalized()
        b2 = (W @ bone(side + 'ForeArm').tail - W @ bone(side + 'ForeArm').head).normalized()
        elbow = math.degrees(a2.angle(b2))
        sh = (W @ bone(side + 'Arm').tail - W @ bone(side + 'Arm').head).normalized()
        raise_ = math.degrees(math.acos(max(-1, min(1, -sh.dot(U)))))   # 0 = arm down, 180 = straight up
        bad = (knee > 4 and flex > 0.02) or knee > 150 or elbow > 150 or raise_ > 175
        out.append('%s knee %3.0f%s elbow %3.0f arm-raise %3.0f%s' % (side[0], knee, '' if flex <= 0.02 or knee <= 4 else ' HYPER', elbow, raise_, ' !!' if bad else ''))
    print('SB_SWING check %-16s %s' % (tag, ' | '.join(out)))


actions = {}
for web_right, name in ((True, 'mxSwingR'), (False, 'mxSwingL')):
    act = bpy.data.actions.new(name)
    arm.animation_data_create()
    arm.animation_data.action = act
    for P, f in zip(POSES, KEYS):
        pose(P, web_right)
        check('%s@%d' % (name, f))
        for p in pb:
            p.keyframe_insert('rotation_quaternion', frame=f)
            p.keyframe_insert('location', frame=f)
    act.use_fake_user = True
    actions[name] = act
sc = bpy.context.scene
sc.render.fps = 30
sc.frame_start, sc.frame_end = KEYS[0], KEYS[-1]

if MODE == 'review':
    # 5 poses x 4 views (front, web side, back, 3/4), quick Eevee renders, one sheet per hand
    os.makedirs(OUT_REVIEW, exist_ok=True)
    sc.render.engine = 'BLENDER_EEVEE'
    sc.render.resolution_x, sc.render.resolution_y = 260, 380
    world = bpy.data.worlds.new('W')
    world.use_nodes = True
    world.node_tree.nodes['Background'].inputs[0].default_value = (0.75, 0.78, 0.82, 1)
    world.node_tree.nodes['Background'].inputs[1].default_value = 1.2
    sc.world = world
    sun = bpy.data.objects.new('Sun', bpy.data.lights.new('Sun', 'SUN'))
    sun.data.energy = 3.5
    sun.rotation_euler = (math.radians(50), 0, math.radians(30))
    sc.collection.objects.link(sun)
    cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
    cam.data.type = 'ORTHO'
    cam.data.ortho_scale = 2.9
    sc.collection.objects.link(cam)
    sc.camera = cam
    c = head('Hips') + U * 0.25
    views = {'front': F, 'side': R, 'back': -F, 'q34': (F + R).normalized()}
    for name, act in actions.items():
        arm.animation_data.action = act
        for f in KEYS:
            sc.frame_set(f)
            for vn, d in views.items():
                cam.location = c + d * 6
                cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
                sc.render.filepath = os.path.join(OUT_REVIEW, '%s_%02d_%s.png' % (name, f, vn))
                bpy.ops.render.render(write_still=True)
    print('SB_SWING review rendered to', OUT_REVIEW)
else:
    # only the two swing actions on the rig + the suit mesh (no materials: only the animation is used)
    bpy.ops.export_scene.gltf(filepath=OUT_GLB, export_format='GLB', use_selection=False, export_animations=True,
                              export_animation_mode='ACTIONS', export_force_sampling=True, export_materials='NONE')
    print('SB_SWING exported', OUT_GLB)
