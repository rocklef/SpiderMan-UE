# Builds the Spider-Man animation rig and saves it to Art/SpiderMan_Rig.blend (gamedev rigging skill: IK legs and arms with
# pole targets, FK spine / neck / head / fingers, named controls with custom shapes, documented control scheme).
# The suit and its Mixamo deform skeleton come from Import/mx/spiderman_mx.glb (the exact rig the game uses); the deform
# bones and skin weights are NOT changed — the controls drive them through constraints, so anything animated here bakes
# straight back onto the game skeleton.
#
# Control scheme (bone collection "Controls"):
#   CTL_root            whole character (floor, between the feet)
#   CTL_torso           hips / pelvis: location + rotation (the body), child of CTL_root
#   spine / neck / head FK: rotate the deform bones Spine, Spine1, Spine2, Neck, Head directly (collection "FK")
#   CTL_hand_L/R        IK arm targets (position); the hand itself rotates FK (deform Hand) so the wrist never twists
#   POLE_elbow_L/R      where each elbow points (child of CTL_torso)
#   CTL_foot_L/R        IK leg targets: ankle position + foot rotation
#   POLE_knee_L/R       where each knee points (child of its foot control)
#   fist (custom property on CTL_hand_L/R, 0..1)  curls all five fingers through drivers
#   clavicles / toes / fingers: FK on the deform bones
#   blender.exe --background --factory-startup --python Tools/blender/rig_build.py
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from rig_common import RIG_BLEND, Rig, U   # noqa: E402

SRC = r'C:/Users/ASUS/spiderbench-ue/Import/mx/spiderman_mx.glb'

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SRC)
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
arm.name = 'ARM_SpiderMan'
for a in list(bpy.data.actions):
    bpy.data.actions.remove(a)
if arm.animation_data:
    arm.animation_data.action = None
rig = Rig(arm)
F, R, W = rig.F, rig.R, rig.W
Winv = W.inverted()
bpy.context.view_layer.objects.active = arm
arm.select_set(True)

# ---------------------------------------------------------------- widgets (custom shapes), hidden
wgt_col = bpy.data.collections.new('WGT')
bpy.context.scene.collection.children.link(wgt_col)
wgt_col.hide_viewport = wgt_col.hide_render = True


def widget(name, kind, size=1.0):
    import bmesh
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    if kind == 'circle':
        bmesh.ops.create_circle(bm, segments=24, radius=size)
    elif kind == 'cube':
        bmesh.ops.create_cube(bm, size=size)
    elif kind == 'diamond':
        bmesh.ops.create_icosphere(bm, subdivisions=1, radius=size)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    wgt_col.objects.link(ob)
    return ob


W_CIRCLE, W_CUBE, W_DIAMOND = widget('WGT_circle', 'circle'), widget('WGT_cube', 'cube'), widget('WGT_diamond', 'diamond', 0.5)

# ---------------------------------------------------------------- control bones
bpy.ops.object.mode_set(mode='EDIT')
eb = arm.data.edit_bones
coll = {n: arm.data.collections.new(n) for n in ('Controls', 'FK', 'Deform', 'Mechanism')}


def new(name, head, tail, parent=None, roll=0.0, c='Controls'):
    b = eb.new(name)
    b.head, b.tail, b.roll = Winv @ head, Winv @ tail, roll
    b.parent = eb[parent] if parent else None
    b.use_deform = False
    coll[c].assign(b)
    return b


root = new('CTL_root', Vector((rig.head('Hips').x, rig.head('Hips').y, 0)), Vector((rig.head('Hips').x, rig.head('Hips').y, 0)) + F * 0.5)
hips_eb = eb[rig.bn('Hips')]
torso = eb.new('CTL_torso')
torso.head, torso.tail, torso.roll = hips_eb.head.copy(), hips_eb.tail.copy(), hips_eb.roll
torso.parent, torso.use_deform = root, False
coll['Controls'].assign(torso)
for S in ('Left', 'Right'):
    h = rig.head(S + 'Hand')
    new('CTL_hand_' + S, h, h + F * 0.12, 'CTL_root')
    e = rig.head(S + 'ForeArm')
    new('POLE_elbow_' + S, e - F * 0.5, e - F * 0.6, 'CTL_torso')
    fb = eb[rig.bn(S + 'Foot')]
    foot = eb.new('CTL_foot_' + S)
    foot.head, foot.tail, foot.roll = fb.head.copy(), fb.tail.copy(), fb.roll
    foot.parent, foot.use_deform = root, False
    coll['Controls'].assign(foot)
    k = rig.head(S + 'Leg')
    new('POLE_knee_' + S, k + F * 0.6, k + F * 0.7, 'CTL_foot_' + S)
for b in list(eb):
    if not b.name.startswith(('CTL_', 'POLE_')):
        n = b.name.replace('mixamorig:', '').replace('mixamorig_', '')
        fk = any(n.startswith(k) for k in ('Spine', 'Neck', 'Head', 'LeftShoulder', 'RightShoulder', 'LeftHand', 'RightHand', 'LeftToe', 'RightToe'))
        (coll['FK'] if fk else coll['Deform']).assign(b)


def signed_angle(u, v, n):
    a = u.angle(v)
    return -a if u.cross(v).dot(n) < 0 else a


def pole_angle(base, tip, pole):
    pn = (tip.tail - base.head).cross(pole - base.head)
    return signed_angle(base.x_axis, pn.cross(base.tail - base.head), base.tail - base.head)


poles = {}
for S in ('Left', 'Right'):
    poles['leg' + S] = pole_angle(eb[rig.bn(S + 'UpLeg')], eb[rig.bn(S + 'Leg')], eb['POLE_knee_' + S].head)
    poles['arm' + S] = pole_angle(eb[rig.bn(S + 'Arm')], eb[rig.bn(S + 'ForeArm')], eb['POLE_elbow_' + S].head)
bpy.ops.object.mode_set(mode='POSE')
pb = arm.pose.bones

# ---------------------------------------------------------------- constraints
c = pb[rig.bn('Hips')].constraints.new('COPY_TRANSFORMS')
c.target, c.subtarget = arm, 'CTL_torso'
for S in ('Left', 'Right'):
    for chain, tip, ctl, pole in (('leg', 'Leg', 'CTL_foot_', 'POLE_knee_'), ('arm', 'ForeArm', 'CTL_hand_', 'POLE_elbow_')):
        c = pb[rig.bn(S + tip)].constraints.new('IK')
        c.target, c.subtarget = arm, ctl + S
        c.pole_target, c.pole_subtarget = arm, pole + S
        c.pole_angle = poles[chain + S]
        c.chain_count, c.use_stretch = 2, False
    c = pb[rig.bn(S + 'Foot')].constraints.new('COPY_ROTATION')
    c.target, c.subtarget = arm, 'CTL_foot_' + S
for p in pb:
    p.rotation_mode = 'QUATERNION'
bpy.context.view_layer.update()


def calibrate():
    """Bend each limb toward its pole once; a joint folding the wrong way (knee backward / elbow forward) gets its pole
    angle turned half a turn (the rig's bone roll decides which way Blender measures it)."""
    for S in ('Left', 'Right'):
        for upper, lower, ctl, pole, bend, down in (('UpLeg', 'Leg', 'CTL_foot_', 'POLE_knee_', F, -U),
                                                    ('Arm', 'ForeArm', 'CTL_hand_', 'POLE_elbow_', -F, (-U + rig.side(S)).normalized())):
            r0 = rig.pose_head(S + upper)
            L = (rig.head(S + lower) - rig.head(S + upper)).length * 2
            rig.set_world(ctl + S, Matrix.Translation(r0 + down * L * 0.6) @ rig.world(ctl + S).to_3x3().to_4x4())
            rig.set_world(pole + S, Matrix.Translation(r0 + down * L * 0.5 + bend * 0.8))
            mid = rig.pose_head(S + lower)
            if (mid - (r0 + down * L * 0.3)).dot(bend) < 0:
                pb[rig.bn(S + lower)].constraints['IK'].pole_angle += math.pi
                print('SB_RIG pole flipped', S, lower)
            pb[ctl + S].matrix_basis = Matrix()
            pb[pole + S].matrix_basis = Matrix()
    bpy.context.view_layer.update()


calibrate()

# ---------------------------------------------------------------- fist sliders -> finger curl drivers
FINGERS = ('Thumb', 'Index', 'Middle', 'Ring', 'Pinky')


def curl_axis(S, finger):
    """Local axis (0 = X, 2 = Z) and sign that close this finger: toward the palm for fingers, across to the middle
    knuckle for the thumb."""
    b = arm.data.bones[rig.bn(S + 'Hand%s1' % finger)]
    m = (W @ b.matrix_local)
    head, tip0 = m.translation, m.translation + m.to_3x3().col[1] * b.length * 2.2
    hm = (W @ arm.data.bones[rig.bn(S + 'Hand')].matrix_local).to_3x3()
    palm = max((hm.col[i] * s for i in (0, 2) for s in (1, -1)), key=lambda v: v.dot(-U))   # T-pose palms face down
    goal = rig.head(S + 'HandMiddle1') if finger == 'Thumb' else head + palm * b.length * 2

    def miss(t):
        rot = Matrix.Rotation(math.radians(45) * t[1], 3, m.to_3x3().col[t[0]])
        return ((rot @ (tip0 - head)) + head - goal).length
    return min(((ax, sg) for ax in (0, 2) for sg in (1, -1)), key=miss)


for S in ('Left', 'Right'):
    ctl = pb['CTL_hand_' + S]
    ctl['fist'] = 0.0
    ctl.id_properties_ui('fist').update(min=0.0, max=1.0, description='curl all fingers (0 open .. 1 fist)')
    for fn in FINGERS:
        ax, sg = curl_axis(S, fn)
        for k in (1, 2, 3):
            try:
                fb = pb[rig.bn('%sHand%s%d' % (S, fn, k))]
            except KeyError:
                continue
            fb.rotation_mode = 'XYZ'
            deg = (40, 30, 25)[k - 1] if fn == 'Thumb' else 75
            d = fb.driver_add('rotation_euler', ax).driver
            d.type = 'SCRIPTED'
            v = d.variables.new()
            v.name, v.type = 'fist', 'SINGLE_PROP'
            v.targets[0].id = arm
            v.targets[0].data_path = 'pose.bones["CTL_hand_%s"]["fist"]' % S
            d.expression = '%d*%.5f*fist' % (sg, math.radians(deg))

# ---------------------------------------------------------------- display
for p in pb:
    if p.name == 'CTL_root':
        p.custom_shape, p.custom_shape_scale_xyz = W_CIRCLE, (0.6, 0.6, 0.6)
    elif p.name == 'CTL_torso':
        p.custom_shape, p.custom_shape_scale_xyz = W_CIRCLE, (0.35, 0.35, 0.35)
    elif p.name.startswith(('CTL_hand', 'CTL_foot')):
        p.custom_shape, p.custom_shape_scale_xyz = W_CUBE, (0.12, 0.12, 0.12)
    elif p.name.startswith('POLE_'):
        p.custom_shape, p.custom_shape_scale_xyz = W_DIAMOND, (0.08, 0.08, 0.08)
coll['Deform'].is_visible = False
coll['Mechanism'].is_visible = False
arm.show_in_front = True

# ---------------------------------------------------------------- deformation test (rigging skill: extreme poses)
TEST = os.environ.get('SB_RIG_TEST', '1') == '1'
if TEST:
    import json
    out = r'C:/Users/ASUS/spiderbench-ue/Saved/rig_test'
    os.makedirs(out, exist_ok=True)
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_EEVEE'
    sc.render.resolution_x, sc.render.resolution_y = 300, 420
    world = bpy.data.worlds.new('W')
    world.use_nodes = True
    world.node_tree.nodes['Background'].inputs[0].default_value = (0.75, 0.78, 0.82, 1)
    sc.world = world
    sun = bpy.data.objects.new('Sun', bpy.data.lights.new('Sun', 'SUN'))
    sun.data.energy = 3.5
    sun.rotation_euler = (math.radians(50), 0, math.radians(30))
    sc.collection.objects.link(sun)
    cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
    cam.data.type, cam.data.ortho_scale = 'ORTHO', 2.6
    sc.collection.objects.link(cam)
    sc.camera = cam
    arm.hide_render = True
    hip = rig.head('Hips')

    def reset():
        for p in pb:
            p.matrix_basis = Matrix()
            if p.name.startswith('CTL_hand'):
                p['fist'] = 0.0
        bpy.context.view_layer.update()

    def arms_up():
        for S in ('Left', 'Right'):
            sh = rig.pose_head(S + 'Arm')
            rig.set_world('CTL_hand_' + S, Matrix.Translation(sh + (U * 0.95 + rig.side(S) * 0.15).normalized() * 0.55))
            pb['CTL_hand_' + S]['fist'] = 1.0

    def squat():
        t = rig.world('CTL_torso')
        rig.set_world('CTL_torso', Matrix.Translation(t.translation - U * 0.45 - F * 0.12) @ t.to_3x3().to_4x4())
        for S in ('Left', 'Right'):
            rig.set_world('POLE_knee_' + S, Matrix.Translation(rig.head(S + 'Leg') + F * 1.0 + rig.side(S) * 0.2))

    def twist():
        for n in ('Spine', 'Spine1', 'Spine2'):
            M = rig.world(n)
            rig.set_world(n, Matrix.Translation(M.translation) @ (Matrix.Rotation(math.radians(15), 3, U) @ M.to_3x3()).to_4x4())
        arms_up()

    def kick():
        a = rig.pose_head('RightUpLeg')
        rig.set_world('CTL_foot_Right', Matrix.Translation(a + (F * 0.95 + U * 0.1).normalized() * 0.85) @ rig.world('CTL_foot_Right').to_3x3().to_4x4())

    for name, fn in (('rest', None), ('arms_up', arms_up), ('squat', squat), ('twist', twist), ('kick', kick)):
        reset()
        if fn:
            fn()
        bpy.context.view_layer.update()
        for vn, d in (('front', F), ('side', R)):
            cam.location = hip + U * 0.15 + d * 6
            cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
            sc.render.filepath = os.path.join(out, '%s_%s.png' % (name, vn))
            bpy.ops.render.render(write_still=True)
    reset()
    bpy.data.objects.remove(cam)
    bpy.data.objects.remove(sun)
    arm.hide_render = False
    print('SB_RIG test renders in', out)

os.makedirs(os.path.dirname(RIG_BLEND), exist_ok=True)
bpy.ops.object.mode_set(mode='OBJECT')
bpy.ops.wm.save_as_mainfile(filepath=RIG_BLEND)
print('SB_RIG saved', RIG_BLEND)
