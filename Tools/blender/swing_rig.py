# Swing cycle v2 for the Mixamo suit, animated through a control rig (gamedev rigging skill: IK limbs with pole targets, FK
# spine, hand / foot controls; animation skill: key poses -> breakdowns -> eased splines, overlap / follow-through).
# The control rig is added in memory on top of the suit's own deform bones (Import/mx/spiderman_mx.glb — the exact rig the
# game uses; skin and weights untouched), the poses are keyed on the controls, then baked down to the deform bones with
# Blender's NLA bake (visual keying) and the controls are removed before export, so the game skeleton is unchanged.
#   mxSwingR (web in the right hand) / mxSwingL, frames 1..41 = swing phase -1 (just caught, behind) .. +1 (release, front)
#   blender.exe --background --factory-startup --python Tools/blender/swing_rig.py -- review|export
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
FRAMES = [1, 7, 14, 21, 28, 35, 41]
LEG_LAG, FREE_LAG, HEAD_LEAD = 2, 1, 1   # overlap (frames): legs trail the body, the free arm follows, the head leads

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SRC)
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
for a in list(bpy.data.actions):
    bpy.data.actions.remove(a)
if arm.animation_data:
    arm.animation_data.action = None
W = arm.matrix_world
bpy.context.view_layer.objects.active = arm
DEFORM = [b.name for b in arm.data.bones]


def bn(n):
    for k in (n, 'mixamorig:' + n, 'mixamorig_' + n):
        if k in arm.data.bones:
            return k
    raise KeyError(n)


def rest_head(n): return W @ arm.data.bones[bn(n)].head_local
def rest_tail(n): return W @ arm.data.bones[bn(n)].tail_local


U = Vector((0, 0, 1))
F = rest_head('LeftToeBase') - rest_head('LeftFoot')
F.z = 0
F.normalize()
R = F.cross(U).normalized()
if (rest_head('RightArm') - rest_head('Hips')).dot(R) < 0:
    R = -R


# ------------------------------------------------------------------ control rig (edit mode)
def signed_angle(u, v, n):
    a = u.angle(v)
    return -a if u.cross(v).dot(n) < 0 else a


def pole_angle(base, tip, pole):
    """Blender IK pole angle so the chain keeps its rest bend plane when the pole sits at pole (edit bones)."""
    pn = (tip.tail - base.head).cross(pole - base.head)
    proj = pn.cross(base.tail - base.head)
    return signed_angle(base.x_axis, proj, base.tail - base.head)


bpy.ops.object.mode_set(mode='EDIT')
eb = arm.data.edit_bones
Winv = W.inverted()
hips = eb[bn('Hips')]
CTRL = {}


def add_ctl(name, like=None, at=None, length=0.08):
    b = eb.new(name)
    if like is not None:   # same rest orientation as the bone it drives (zero rotation = that bone's rest)
        src = eb[bn(like)]
        b.head, b.tail, b.roll = src.head.copy(), src.tail.copy(), src.roll
    else:
        b.head = Winv @ at
        b.tail = Winv @ (at + F * length)
    b.parent = hips
    b.use_deform = False
    CTRL[name] = b
    return b


for S in ('Left', 'Right'):
    add_ctl('CTL_hand_' + S, like=S + 'Hand')
    add_ctl('CTL_foot_' + S, like=S + 'Foot')
    knee = rest_head(S + 'Leg')
    elbow = rest_head(S + 'ForeArm')
    add_ctl('POLE_knee_' + S, at=knee + F * 0.6)
    add_ctl('POLE_elbow_' + S, at=elbow - F * 0.5)
poles = {}
for S in ('Left', 'Right'):
    poles['leg' + S] = pole_angle(eb[bn(S + 'UpLeg')], eb[bn(S + 'Leg')], eb['POLE_knee_' + S].head)
    poles['arm' + S] = pole_angle(eb[bn(S + 'Arm')], eb[bn(S + 'ForeArm')], eb['POLE_elbow_' + S].head)
bpy.ops.object.mode_set(mode='POSE')
pb = arm.pose.bones
for S in ('Left', 'Right'):
    for chain, tip, ctl, pole in (('leg', 'Leg', 'CTL_foot_', 'POLE_knee_'), ('arm', 'ForeArm', 'CTL_hand_', 'POLE_elbow_')):
        c = pb[bn(S + tip)].constraints.new('IK')
        c.target, c.subtarget = arm, ctl + S
        c.pole_target, c.pole_subtarget = arm, pole + S
        c.pole_angle = poles[chain + S]
        c.chain_count = 2
        c.use_stretch = False
    for b, ctl in ((S + 'Foot', 'CTL_foot_'),):   # hands follow the forearm's roll (no forced orientation: no wrist twist)
        c = pb[bn(b)].constraints.new('COPY_ROTATION')
        c.target, c.subtarget = arm, ctl + S
for p in pb:
    p.rotation_mode = 'QUATERNION'
    if p.name.startswith(('CTL_', 'POLE_')):
        arm.data.bones[p.name].use_deform = False
bpy.context.view_layer.update()


def calibrate_poles():
    """Bend each limb once toward its pole; if the joint folds the wrong way (knee backward / elbow forward-out), turn the
    pole angle half a turn. The rig's bone roll decides which way Blender's pole angle points."""
    for S in ('Left', 'Right'):
        for chain, upper, lower, ctl, pole_name, bend in (
                ('leg', 'UpLeg', 'Leg', 'CTL_foot_', 'POLE_knee_', F),        # a knee points forward
                ('arm', 'Arm', 'ForeArm', 'CTL_hand_', 'POLE_elbow_', -F)):   # an elbow points back
            root = W @ pb[bn(S + upper)].head
            L = (LEN_LEG if chain == 'leg' else LEN_ARM)[S]
            d = (-U if chain == 'leg' else (-U + (R if S == 'Right' else -R)).normalized())
            pb[ctl + S].matrix = W.inverted() @ Matrix.Translation(root + d * L * 0.6)
            pb[pole_name + S].matrix = W.inverted() @ Matrix.Translation(root + d * L * 0.5 + bend * 0.8)
            bpy.context.view_layer.update()
            mid = W @ pb[bn(S + lower)].head
            out = (mid - (root + d * L * 0.3)).dot(bend)
            if out < 0:
                pb[bn(S + lower)].constraints['IK'].pole_angle += math.pi
                bpy.context.view_layer.update()
                print('SB_SWING2 pole flipped', S, chain)
            pb[ctl + S].matrix_basis = Matrix()
            pb[pole_name + S].matrix_basis = Matrix()
    bpy.context.view_layer.update()

# hand frame at rest: which local axis is the palm normal (T-pose palms face down), fingers along the bone's Y
def hand_axes(S):
    m = (W @ arm.data.bones[bn(S + 'Hand')].matrix_local).to_3x3()
    best = max(((i, s) for i in (0, 2) for s in (1, -1)), key=lambda t: (m.col[t[0]] * t[1]).dot(-U))
    return best


PALM = {S: hand_axes(S) for S in ('Left', 'Right')}
LEN_ARM = {S: (rest_head(S + 'ForeArm') - rest_head(S + 'Arm')).length + (rest_head(S + 'Hand') - rest_head(S + 'ForeArm')).length for S in ('Left', 'Right')}
LEN_LEG = {S: (rest_head(S + 'Leg') - rest_head(S + 'UpLeg')).length + (rest_head(S + 'Foot') - rest_head(S + 'Leg')).length for S in ('Left', 'Right')}

# finger curl: the local axis and sign that close the fist (toward the palm), found per hand from the rest pose
FINGERS = ('Thumb', 'Index', 'Middle', 'Ring', 'Pinky')


def curl_axis(S, finger='Index'):
    i, s = PALM[S]
    palm_n = (W @ arm.data.bones[bn(S + 'Hand')].matrix_local).to_3x3().col[i] * s
    b = arm.data.bones[bn(S + 'Hand%s1' % finger)]
    m = (W @ b.matrix_local).to_3x3()
    for ax in (0, 2):
        for sg in (1, -1):
            rot = Matrix.Rotation(math.radians(30) * sg, 3, m.col[ax])
            tip = rot @ (m.col[1] * b.length)
            if (tip - m.col[1] * b.length).dot(palm_n) > 0.2 * b.length:
                return ax, sg
    return 0, 1


CURL = {S: curl_axis(S) for S in ('Left', 'Right')}


def thumb_axis(S):
    """The thumb closes ACROSS the fist: the local axis / sign whose rotation brings its tip closest to the middle knuckle."""
    b = arm.data.bones[bn(S + 'HandThumb1')]
    m = (W @ b.matrix_local)
    head, tip0 = m.translation, m.translation + m.to_3x3().col[1] * (b.length * 2.2)
    goal = rest_head(S + 'HandMiddle1')
    best = min(((ax, sg) for ax in (0, 2) for sg in (1, -1)),
               key=lambda t: ((Matrix.Rotation(math.radians(45) * t[1], 3, m.to_3x3().col[t[0]]) @ (tip0 - head)) + head - goal).length)
    return best


THUMB = {S: thumb_axis(S) for S in ('Left', 'Right')}
calibrate_poles()


def set_world(name, M):
    pb[name].matrix = W.inverted() @ M
    bpy.context.view_layer.update()


def hand_matrix(S, pos, fingers, palm):
    """World matrix for hand S at pos: bone Y along fingers, the palm-normal axis along palm."""
    y = fingers.normalized()
    pn = (palm - y * palm.dot(y)).normalized()
    i, s = PALM[S]
    cols = [None, y, None]
    cols[i] = pn * s
    other = 2 if i == 0 else 0
    cols[other] = (cols[1].cross(cols[2]) if other == 0 else cols[0].cross(cols[1])).normalized()
    if i == 0:
        cols[2] = cols[0].cross(cols[1]).normalized()
    else:
        cols[0] = cols[1].cross(cols[2]).normalized()
    m = Matrix((cols[0], cols[1], cols[2])).transposed()
    return Matrix.Translation(pos) @ m.to_4x4()


def foot_matrix(S, pos, toe_dir):
    rest = (W @ arm.data.bones[bn(S + 'Foot')].matrix_local)
    rest_dir = (rest_head(S + 'ToeBase') - rest_head(S + 'Foot')).normalized()
    q = rest_dir.rotation_difference(toe_dir.normalized())
    return Matrix.Translation(pos) @ (q.to_matrix() @ rest.to_3x3()).to_4x4()


def v(f=0.0, u=0.0, s=0.0, S_=None):
    return F * f + U * u + S_ * s


# ------------------------------------------------------------------ the swing, web in the hand on side +SW
# per pose: lean / look / twist (deg); web arm (dir, extension 0..1, palm dir); free arm (dir, ext, palm);
# web-side leg / free-side leg (dir from the hip, extension: < 1 bends the knee through the IK); fist (0..1) per hand.
# dirs: f = forward (travel), u = up (along the web), s = toward the WEB side.
POSES = [
    dict(name='catch', lean=-4, look=-8, twist=4, web=((0.15, 1, 0.15), 0.98, (0.6, 0, -0.4)), wfist=0.9,
         free=((-0.5, -0.6, -0.55), 0.9, (-0.6, 0, 0.4)), ffist=0.25,
         wleg=((-0.3, -0.95, 0.08), 0.9), fleg=((-0.45, -0.9, -0.08), 0.97)),
    dict(name='stretch', lean=-8, look=-6, twist=3, web=((0.12, 1, 0.14), 0.98, (0.6, 0, -0.4)), wfist=0.9,
         free=((-0.4, -0.75, -0.5), 0.88, (-0.5, 0, 0.5)), ffist=0.25,
         wleg=((-0.15, -0.98, 0.08), 0.85), fleg=((-0.35, -0.94, -0.08), 0.96)),
    dict(name='swing-down', lean=-12, look=-2, twist=0, web=((0.08, 1, 0.12), 0.97, (0.7, 0, -0.3)), wfist=0.9,
         free=((0.0, -0.9, -0.45), 0.85, (0, 0, 1)), ffist=0.3,
         wleg=((0.05, -1, 0.08), 0.78), fleg=((-0.15, -0.98, -0.08), 0.85)),
    dict(name='bottom', lean=-6, look=6, twist=-3, web=((0.05, 1, 0.1), 0.95, (0.8, 0, -0.2)), wfist=0.95,
         free=((0.4, -0.7, -0.45), 0.8, (0.2, -0.5, 0.8)), ffist=0.35,
         wleg=((0.35, -0.9, 0.1), 0.58), fleg=((0.55, -0.8, -0.1), 0.62)),
    dict(name='kick', lean=2, look=6, twist=-4, web=((-0.02, 1, 0.1), 0.96, (0.8, 0, -0.2)), wfist=0.95,
         free=((0.8, -0.1, -0.45), 0.85, (0, -1, 0.4)), ffist=0.3,
         wleg=((0.7, -0.65, 0.1), 0.72), fleg=((0.85, -0.5, -0.1), 0.8)),
    dict(name='rise', lean=8, look=8, twist=-4, web=((-0.1, 1, 0.12), 0.97, (0.8, 0, -0.2)), wfist=0.9,
         free=((0.9, 0.25, -0.35), 0.95, (0, -1, 0.3)), ffist=0.15,
         wleg=((0.85, -0.35, 0.1), 0.88), fleg=((0.95, -0.2, -0.1), 0.95)),
    dict(name='release', lean=12, look=10, twist=-2, web=((-0.3, 1, 0.2), 0.98, (0.7, 0.2, -0.3)), wfist=0.4,
         free=((0.6, 0.5, -0.6), 0.97, (0.2, -0.8, 0.4)), ffist=0.1,
         wleg=((0.95, -0.15, 0.1), 0.9), fleg=((0.9, 0.0, -0.1), 0.97)),
]


def apply_pose(P, web_side, frame_body, frame_free, frame_legs, frame_head):
    SW = R if web_side == 'Right' else -R
    free_side = 'Left' if web_side == 'Right' else 'Right'
    vv = lambda t: v(*t, S_=SW).normalized()
    # spine (FK): lean back / curl, twist toward the web side; the neck counters the lean and looks ahead
    for n in ('Spine', 'Spine1', 'Spine2'):
        p = pb[bn(n)]
        p.rotation_quaternion = (1, 0, 0, 0)
    bpy.context.view_layer.update()
    for n in ('Spine', 'Spine1', 'Spine2'):
        p = pb[bn(n)]
        M = W @ p.matrix
        rot = Matrix.Rotation(math.radians(P['lean']), 3, R) @ Matrix.Rotation(math.radians(P['twist']) * (1 if web_side == 'Right' else -1), 3, U)
        set_world(p.name, Matrix.Translation(M.translation) @ (rot @ M.to_3x3()).to_4x4())
        p.keyframe_insert('rotation_quaternion', frame=frame_body)
    p = pb[bn('Neck')]
    p.rotation_quaternion = (1, 0, 0, 0)
    bpy.context.view_layer.update()
    M = W @ p.matrix
    set_world(p.name, Matrix.Translation(M.translation) @ (Matrix.Rotation(math.radians(-P['lean'] * 2.5 + P['look']), 3, R) @ M.to_3x3()).to_4x4())
    p.keyframe_insert('rotation_quaternion', frame=frame_head)
    # arms: hand controls at shoulder + dir * reach, palm set explicitly; elbows bend toward their poles
    for side, key, fr, fist in ((web_side, 'web', frame_body, P['wfist']), (free_side, 'free', frame_free, P['ffist'])):
        d, ext, palm = P[key]
        sh = W @ pb[bn(side + 'Arm')].head
        pos = sh + vv(d) * LEN_ARM[side] * ext
        set_world('CTL_hand_' + side, Matrix.Translation(pos))
        pb['CTL_hand_' + side].keyframe_insert('location', frame=fr)
        elbow_pole = sh + vv(d) * LEN_ARM[side] * 0.5 - F * 0.6 - U * 0.3 + (SW if side == web_side else -SW) * 0.3
        set_world('POLE_elbow_' + side, Matrix.Translation(elbow_pole))
        pb['POLE_elbow_' + side].keyframe_insert('location', frame=fr)
        ax, sg = CURL[side]
        from mathutils import Quaternion
        axis = Vector((1, 0, 0)) if ax == 0 else Vector((0, 0, 1))
        hb = pb[bn(side + 'Hand')]   # a small wrist bend toward the palm (gripping), in the forearm's own plane
        hb.rotation_quaternion = Quaternion(axis, math.radians(18 * fist) * sg)
        hb.keyframe_insert('rotation_quaternion', frame=fr)
        for fn in FINGERS:
            for k in (1, 2, 3):
                try:
                    q = pb[bn('%sHand%s%d' % (side, fn, k))]
                except KeyError:
                    continue
                if fn == 'Thumb':   # the thumb bends on its own axis (found like the fingers'): it wraps over the fist
                    tax, tsg = THUMB[side]
                    q.rotation_quaternion = Quaternion(Vector((1, 0, 0)) if tax == 0 else Vector((0, 0, 1)), math.radians((40, 30, 25)[k - 1] * fist) * tsg)
                else:
                    q.rotation_quaternion = Quaternion(axis, math.radians(75 * fist) * sg)
                q.keyframe_insert('rotation_quaternion', frame=fr)
    # legs: foot controls at hip + dir * reach (the IK bends the knee toward its pole), toes pointed along the leg
    for side, key in ((web_side, 'wleg'), (free_side, 'fleg')):
        d, ext = P[key]
        hip = W @ pb[bn(side + 'UpLeg')].head
        dd = vv(d)
        pos = hip + dd * LEN_LEG[side] * ext
        toe = (dd * 0.6 + F * 0.3 - U * 0.1).normalized()
        set_world('CTL_foot_' + side, foot_matrix(side, pos, toe))
        pb['CTL_foot_' + side].keyframe_insert('location', frame=frame_legs)
        pb['CTL_foot_' + side].keyframe_insert('rotation_quaternion', frame=frame_legs)
        knee_pole = hip + dd * LEN_LEG[side] * 0.5 + (F - dd * dd.dot(F)).normalized() * 0.8 if abs(dd.dot(F)) < 0.95 else hip + U * 0.8
        set_world('POLE_knee_' + side, Matrix.Translation(knee_pole))
        pb['POLE_knee_' + side].keyframe_insert('location', frame=frame_legs)


def lag(f, d):
    return f if f in (FRAMES[0], FRAMES[-1]) else max(FRAMES[0], min(FRAMES[-1], f + d))


def check(tag):
    out = []
    for side in ('Left', 'Right'):
        a = (W @ pb[bn(side + 'UpLeg')].tail - W @ pb[bn(side + 'UpLeg')].head).normalized()
        b = (W @ pb[bn(side + 'Leg')].tail - W @ pb[bn(side + 'Leg')].head).normalized()
        knee = math.degrees(a.angle(b))
        hyper = knee > 4 and a.cross(b).dot(R) > 0.02
        a2 = (W @ pb[bn(side + 'Arm')].tail - W @ pb[bn(side + 'Arm')].head).normalized()
        b2 = (W @ pb[bn(side + 'ForeArm')].tail - W @ pb[bn(side + 'ForeArm')].head).normalized()
        elbow = math.degrees(a2.angle(b2))
        out.append('%s knee %3.0f%s elbow %3.0f' % (side[0], knee, ' HYPER' if hyper else '', elbow))
    print('SB_SWING2 check %-18s %s' % (tag, ' | '.join(out)))


baked = {}
for web_side, name in (('Right', 'mxSwingR'), ('Left', 'mxSwingL')):
    ctl_act = bpy.data.actions.new(name + '_ctl')
    arm.animation_data_create()
    arm.animation_data.action = ctl_act
    for p in pb:
        p.rotation_quaternion = (1, 0, 0, 0)
        p.location = (0, 0, 0)
    for P, f in zip(POSES, FRAMES):
        apply_pose(P, web_side, f, lag(f, FREE_LAG), lag(f, LEG_LAG), lag(f, -HEAD_LEAD))
    for f in FRAMES:
        bpy.context.scene.frame_set(f)
        check('%s@%d' % (name, f))
    # bake the controls down to the deform bones (visual keying), into a new action
    bpy.ops.pose.select_all(action='DESELECT')
    for n in DEFORM:
        try:
            pb[n].select = True
        except AttributeError:
            arm.data.bones[n].select = True
    bpy.ops.nla.bake(frame_start=FRAMES[0], frame_end=FRAMES[-1], only_selected=True, visual_keying=True,
                     clear_constraints=False, use_current_action=False, bake_types={'POSE'})
    act = arm.animation_data.action
    act.name = name
    act.use_fake_user = True
    baked[name] = act
    bpy.data.actions.remove(ctl_act)
    print('SB_SWING2 baked', name)


# ------------------------------------------------------------------ more actions on the same control rig
SH_U = (rest_head('RightArm') - rest_head('Hips')).dot(U)          # shoulder height above the hips


def key_generic(frame, rot=None, lean=0.0, twist=0.0, look=0.0, hands=None, feet=None, fists=None):
    """One key of a generic action. rot: body rotation (world 3x3) applied at the hips (flips); hands / feet: per side
    (pos, pole[, toe]) in body coords (f, u, r) from the hips; spine lean (+ = chest back) / twist, neck look (deg)."""
    from mathutils import Quaternion
    rot = rot or Matrix.Identity(3)
    Fb, Ub, Rb = rot @ F, rot @ U, rot @ R
    hp = pb[bn('Hips')]
    hp.rotation_quaternion = (1, 0, 0, 0)
    bpy.context.view_layer.update()
    M = W @ hp.matrix
    set_world(hp.name, Matrix.Translation(M.translation) @ (rot @ M.to_3x3()).to_4x4())
    hp.keyframe_insert('rotation_quaternion', frame=frame)
    H0 = W @ hp.head

    def at(c):
        return H0 + Fb * c[0] + Ub * c[1] + Rb * c[2]

    for n in ('Spine', 'Spine1', 'Spine2', 'Neck'):
        pb[bn(n)].rotation_quaternion = (1, 0, 0, 0)
    bpy.context.view_layer.update()
    for n, ang, tw in (('Spine', lean, twist), ('Spine1', lean, twist), ('Spine2', lean, twist), ('Neck', look - lean * 2.0, 0)):
        p = pb[bn(n)]
        M = W @ p.matrix
        r3 = Matrix.Rotation(math.radians(ang), 3, Rb) @ Matrix.Rotation(math.radians(tw), 3, Ub)
        set_world(p.name, Matrix.Translation(M.translation) @ (r3 @ M.to_3x3()).to_4x4())
        p.keyframe_insert('rotation_quaternion', frame=frame)
    for side, (pos, pole) in (hands or {}).items():
        set_world('CTL_hand_' + side, Matrix.Translation(at(pos)))
        pb['CTL_hand_' + side].keyframe_insert('location', frame=frame)
        set_world('POLE_elbow_' + side, Matrix.Translation(at(pole)))
        pb['POLE_elbow_' + side].keyframe_insert('location', frame=frame)
        fist = (fists or {}).get(side, 0.2)
        ax, sg = CURL[side]
        axis = Vector((1, 0, 0)) if ax == 0 else Vector((0, 0, 1))
        pb[bn(side + 'Hand')].rotation_quaternion = Quaternion(axis, math.radians(10 * fist) * sg)
        pb[bn(side + 'Hand')].keyframe_insert('rotation_quaternion', frame=frame)
        for fn in FINGERS:
            for k in (1, 2, 3):
                try:
                    q = pb[bn('%sHand%s%d' % (side, fn, k))]
                except KeyError:
                    continue
                if fn == 'Thumb':
                    tax, tsg = THUMB[side]
                    q.rotation_quaternion = Quaternion(Vector((1, 0, 0)) if tax == 0 else Vector((0, 0, 1)), math.radians((40, 30, 25)[k - 1] * fist) * tsg)
                else:
                    q.rotation_quaternion = Quaternion(axis, math.radians(75 * fist) * sg)
                q.keyframe_insert('rotation_quaternion', frame=frame)
    for side, spec in (feet or {}).items():
        pos, pole, toe = spec
        toe_w = (Fb * toe[0] + Ub * toe[1] + Rb * toe[2]).normalized()
        set_world('CTL_foot_' + side, foot_matrix(side, at(pos), toe_w))
        pb['CTL_foot_' + side].keyframe_insert('location', frame=frame)
        pb['CTL_foot_' + side].keyframe_insert('rotation_quaternion', frame=frame)
        set_world('POLE_knee_' + side, Matrix.Translation(at(pole)))
        pb['POLE_knee_' + side].keyframe_insert('location', frame=frame)


def sgn(side):
    return 1.0 if side == 'Right' else -1.0


def smooth(t):
    return t * t * (3 - 2 * t)


def lerp3(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def act_flip(f0, f1, step):
    """Tucked front somersault (traversal.js tuckFlip, ~0.9 s): one turn head-first about the hips, knees pulled to the
    chest and hands on the shins through the middle, opening out again at the end."""
    for f in range(f0, f1 + 1, step):
        t = (f - f0) / (f1 - f0)
        k = math.sin(math.pi * t)
        rot = Matrix.Rotation(-2 * math.pi * smooth(t), 3, R)   # head forward and down: negative about R
        hands = {S: (lerp3((0.15, SH_U + 0.25, sgn(S) * 0.45), (0.42, -0.05, sgn(S) * 0.16), k),
                     (-0.5, SH_U - 0.2, sgn(S) * 0.6)) for S in ('Left', 'Right')}
        feet = {S: (lerp3((-0.12, -0.85, sgn(S) * 0.14), (0.3, -0.25, sgn(S) * 0.14), k),
                    lerp3((0.6, -0.45, sgn(S) * 0.2), (0.9, 0.0, sgn(S) * 0.2), k), (0.3, -0.9, 0)) for S in ('Left', 'Right')}
        key_generic(f, rot=rot, lean=-22 * k, look=-12 * k, hands=hands, feet=feet, fists={'Left': 0.6 * k, 'Right': 0.6 * k})


def act_cork(f0, f1, step):
    """Corkscrew (traversal.js corkscrew, ~0.8 s): one barrel roll about the travel axis, laid out; arms wide, pulled in
    through the fast middle of the spin, legs long and together."""
    for f in range(f0, f1 + 1, step):
        t = (f - f0) / (f1 - f0)
        k = math.sin(math.pi * t)
        rot = Matrix.Rotation(2 * math.pi * smooth(t), 3, F)
        hands = {S: (lerp3((0.1, SH_U + 0.15, sgn(S) * 0.75), (0.15, SH_U - 0.15, sgn(S) * 0.25), k),
                     (-0.5, SH_U - 0.1, sgn(S) * 0.7)) for S in ('Left', 'Right')}
        feet = {S: ((-0.12, -0.9, sgn(S) * (0.16 - 0.06 * k)), (0.6, -0.45, sgn(S) * 0.2), (0.25, -0.95, 0)) for S in ('Left', 'Right')}
        key_generic(f, rot=rot, lean=8, look=-6, hands=hands, feet=feet, fists={'Left': 0.2, 'Right': 0.2})


def act_dive(f0, f1, step):
    """Head-first dive (looped): the game pitches the body toward the fall; arms swept back along the sides like a
    skydiver, legs long behind, back arched and head up to see ahead; a small flutter so it is never frozen."""
    for f in range(f0, f1 + 1, step):
        t = (f - f0) / (f1 - f0)
        w = math.sin(2 * math.pi * t)
        hands = {S: ((-0.22 + 0.04 * w * sgn(S), -0.32, sgn(S) * (0.34 + 0.03 * w)), (0.3, SH_U - 0.1, sgn(S) * 0.6))
                 for S in ('Left', 'Right')}
        feet = {S: ((-0.14 + 0.07 * w * sgn(S), -0.88, sgn(S) * 0.11), (0.6, -0.45, sgn(S) * 0.2), (0.15, -0.98, 0))
                for S in ('Left', 'Right')}
        key_generic(f, lean=10, look=-22, hands=hands, feet=feet, fists={'Left': 0.35, 'Right': 0.35})


WALL_D = 0.38   # hips -> wall plane (the capsule keeps radius + 2 cm off the facade)
CLIMB_LS = 0.75


def act_climb(f0, f1, step):
    """Wall climb cycle (animator.js climbPose): diagonal pairs, the right hand reaching high while the left knee comes up,
    then the other pair. Planted limbs stay on the wall plane while the body passes them; the swinging limb lifts ~10 cm
    off the wall. One cycle = one stride of CLIMB_LS metres (the game sets the rate from the climb speed)."""
    def limb(p):
        p = p % 1.0
        sw = 0.35
        if p < 1 - sw:
            return CLIMB_LS * (0.5 - p / (1 - sw)), 0.0
        u = (p - (1 - sw)) / sw
        return CLIMB_LS * (-0.5 + smooth(u)), math.sin(math.pi * u)
    for f in range(f0, f1 + 1, step):
        ph = (f - f0) / (f1 - f0)
        hands, feet = {}, {}
        for S in ('Left', 'Right'):
            hy, hl = limb(ph + (0.0 if S == 'Right' else 0.5))
            fy, fl = limb(ph + (0.0 if S == 'Left' else 0.5))
            hands[S] = ((WALL_D - 0.05 - 0.1 * hl, SH_U + 0.12 + hy * 0.75, sgn(S) * 0.4),
                        (WALL_D - 0.6, SH_U - 0.35, sgn(S) * 0.7))
            fz = -0.55 + fy * 0.85
            feet[S] = ((WALL_D - 0.08 - 0.1 * fl, fz, sgn(S) * 0.3), (0.15, fz / 2 - 0.05, sgn(S) * 0.8), (0.35, 0.94, 0))   # knees out to the sides (frog), never back
        key_generic(f, lean=4, twist=8 * math.sin(ph * 2 * math.pi - 0.6), look=-14, hands=hands, feet=feet,
                    fists={'Left': 0.45, 'Right': 0.45})


EXTRA = [('mxFlipFront', act_flip, 1, 28, 3), ('mxCorkscrew', act_cork, 1, 25, 3), ('mxDive', act_dive, 1, 21, 5),
         ('mxClimb', act_climb, 1, 33, 4)]
for name, fn, f0, f1, step in EXTRA:
    ctl_act = bpy.data.actions.new(name + '_ctl')
    arm.animation_data.action = ctl_act
    for p in pb:
        p.rotation_quaternion = (1, 0, 0, 0)
        p.location = (0, 0, 0)
    fn(f0, f1, step)
    for f in range(f0, f1 + 1, step * 2):
        bpy.context.scene.frame_set(f)
        check('%s@%d' % (name, f))
    bpy.ops.pose.select_all(action='DESELECT')
    for n in DEFORM:
        try:
            pb[n].select = True
        except AttributeError:
            arm.data.bones[n].select = True
    bpy.ops.nla.bake(frame_start=f0, frame_end=f1, only_selected=True, visual_keying=True,
                     clear_constraints=False, use_current_action=False, bake_types={'POSE'})
    act = arm.animation_data.action
    act.name = name
    act.use_fake_user = True
    baked[name] = act
    bpy.data.actions.remove(ctl_act)
    print('SB_SWING2 baked', name, f0, f1)

# controls gone: constraints off, control bones deleted, only the deform rig + baked actions remain
for p in pb:
    for c in list(p.constraints):
        p.constraints.remove(c)
bpy.ops.object.mode_set(mode='EDIT')
for n in [b.name for b in arm.data.edit_bones if b.name.startswith(('CTL_', 'POLE_'))]:
    arm.data.edit_bones.remove(arm.data.edit_bones[n])
bpy.ops.object.mode_set(mode='OBJECT')
sc = bpy.context.scene
sc.render.fps = 30
sc.frame_start, sc.frame_end = FRAMES[0], FRAMES[-1]

if MODE == 'review':
    os.makedirs(OUT_REVIEW, exist_ok=True)
    for f in os.listdir(OUT_REVIEW):
        os.remove(os.path.join(OUT_REVIEW, f))
    sc.render.engine = 'BLENDER_EEVEE'
    sc.render.resolution_x, sc.render.resolution_y = 240, 340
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
    c = rest_head('Hips') + U * 0.25
    shots = [('mxSwingR', FRAMES)] + [(n, [f0 + (f1 - f0) * i // 5 for i in range(6)]) for n, _, f0, f1, _ in EXTRA]
    for an, frs in shots:
        arm.animation_data.action = baked[an]
        for f in frs:
            sc.frame_set(f)
            for vn, d in (('side', R), ('q34', (F + R).normalized())):
                cam.location = c + d * 6
                cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
                sc.render.filepath = os.path.join(OUT_REVIEW, '%s_%02d_%s.png' % (an, f, vn))
                bpy.ops.render.render(write_still=True)
    # close-ups of the hands: the web hand gripping the line (bottom), the free hand reaching (rise)
    sc.render.resolution_x, sc.render.resolution_y = 420, 420
    cam.data.ortho_scale = 0.55
    for f, side, tag in ((21, 'Right', 'webhand'), (35, 'Left', 'freehand')):
        sc.frame_set(f)
        hc = W @ arm.pose.bones[bn(side + 'Hand')].head
        for vn, d in (('front', F), ('side', R if side == 'Right' else -R)):
            cam.location = hc + d * 3
            cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
            sc.render.filepath = os.path.join(OUT_REVIEW, 'v2_%s_%s.png' % (tag, vn))
            bpy.ops.render.render(write_still=True)
    print('SB_SWING2 review rendered')
else:
    for a in list(bpy.data.actions):
        if a.name not in baked:
            bpy.data.actions.remove(a)
    bpy.ops.export_scene.gltf(filepath=OUT_GLB, export_format='GLB', use_selection=False, export_animations=True,
                              export_animation_mode='ACTIONS', export_force_sampling=True, export_materials='NONE')
    print('SB_SWING2 exported', OUT_GLB)
