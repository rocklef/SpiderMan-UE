# Core moves on the Spider-Man rig (Art/SpiderMan_Rig.blend), each keyed on the controls with physics-correct timing (air
# gravity 24 m/s^2 like the game) and the animation-skill passes built in (anticipation, arcs, overlap, follow-through):
#   AN_SpiderMan_Idle         breathing, weight shift, relaxed hands (loop)
#   AN_SpiderMan_Run          6 m/s run cycle: flight phase, planted feet, knee drive + heel kick, pumping arms, lean
#   AN_SpiderMan_Jump         run -> anticipation crouch -> launch -> knee drive -> apex tuck -> reach -> absorb -> run
#   AN_SpiderMan_HeroLanding  8 m drop -> one knee + fist on the ground -> hold -> stand up
#   AN_SpiderMan_AirTricks    three jumps: front flip (tuck), back flip (tuck), corkscrew (layout)
# Saves the actions into the rig file and renders Saved/anim/<move>.mp4 plus Saved/anim/moves.mp4 (all in a row).
#   blender.exe --background --python Tools/blender/anim_moves.py [-- move ...]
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
G = 24.0
FPS = 30
HIP0 = rig.head('Hips')
ANK0 = {S: rig.head(S + 'Foot') for S in ('Left', 'Right')}
REST_BODY = Matrix((F, U, R)).transposed()
TORSO_REST = (rig.W @ arm.data.bones['CTL_torso'].matrix_local).to_3x3()
FOOT_REST = {S: (rig.W @ arm.data.bones['CTL_foot_' + S].matrix_local).to_3x3() for S in ('Left', 'Right')}
REST_TOE = {S: (rig.head(S + 'ToeBase') - rig.head(S + 'Foot')).normalized() for S in ('Left', 'Right')}
SH = {S: rig.head(S + 'Arm') - HIP0 for S in ('Left', 'Right')}
HP = {S: rig.head(S + 'UpLeg') - HIP0 for S in ('Left', 'Right')}
ARM = {S: (rig.head(S + 'ForeArm') - rig.head(S + 'Arm')).length + (rig.head(S + 'Hand') - rig.head(S + 'ForeArm')).length for S in ('Left', 'Right')}
LEG = {S: (rig.head(S + 'Leg') - rig.head(S + 'UpLeg')).length + (rig.head(S + 'Foot') - rig.head(S + 'Leg')).length for S in ('Left', 'Right')}
ANK_H = ANK0['Left'].z           # ankle height when the foot is flat on the ground
SIDES = ('Left', 'Right')


def sgn(S):
    return 1.0 if S == 'Right' else -1.0


def rot3(axis, deg):
    return Matrix.Rotation(math.radians(deg), 3, axis)


def lerp(a, b, t):
    return a + (b - a) * t


class Pose:
    """One frame: hips position + body rotation, spine lean / twist, neck look, hands and feet in world space."""
    def __init__(self, P, orient=None):
        self.P, self.o = P, orient or Matrix.Identity(3)
        self.Fw, self.Uw, self.Rw = self.o @ F, self.o @ U, self.o @ R
        self.lean = self.twist = self.look = 0.0
        self.hands, self.feet, self.fist = {}, {}, {S: 0.3 for S in SIDES}
        self.elbow, self.knee = {}, {}

    def sh(self, S):
        return self.P + self.o @ SH[S]

    def hip(self, S):
        return self.P + self.o @ HP[S]

    def b(self, f, u, r):   # body-relative offset
        return self.Fw * f + self.Uw * u + self.Rw * r

    def hand_dir(self, S, f, u, r, ext):
        self.hands[S] = self.sh(S) + self.b(f, u, r).normalized() * ARM[S] * ext

    def foot_dir(self, S, f, u, r, ext, toe=None):
        self.feet[S] = (self.hip(S) + self.b(f, u, r).normalized() * LEG[S] * ext, toe)


class Spring:
    def __init__(self, hz, zeta, gain, limit):
        self.w, self.z, self.g, self.lim = 2 * math.pi * hz, zeta, gain, limit
        self.x, self.v = Vector(), Vector()

    def step(self, acc, dt):
        a = -self.x * self.w ** 2 - self.v * 2 * self.z * self.w - acc * self.g
        self.v += a * dt
        self.x += self.v * dt
        if self.x.length > self.lim:
            self.x *= self.lim / self.x.length
        return self.x


DYN = {}


def reset_dynamics():
    DYN.clear()
    DYN.update(P=None, V=None, hand={S: Spring(1.7, 0.33, 0.45, 0.22) for S in SIDES}, head=Spring(2.2, 0.45, 0.6, 1.0))


def key(f, p):
    # body acceleration from the keyed hips path (finite differences) drives the secondary motion
    acc = Vector()
    if DYN.get('P') is not None:
        V = (p.P - DYN['P']) * FPS
        if DYN.get('V') is not None:
            acc = (V - DYN['V']) * FPS
            if acc.length > 400:   # a teleport between segments, not motion
                acc = Vector()
        DYN['V'] = V
    DYN['P'] = p.P.copy()
    for S in SIDES:
        off = DYN['hand'][S].step(acc, 1.0 / FPS)
        if S in p.hands and S not in getattr(p, 'locked', ()):
            p.hands[S] = p.hands[S] + off
    p.look += max(-14.0, min(14.0, DYN['head'].step(Vector((0, 0, acc.dot(p.Uw))), 1.0 / FPS).z * 60))
    rig.set_world('CTL_torso', Matrix.Translation(p.P) @ (p.o @ TORSO_REST).to_4x4())
    pb['CTL_torso'].keyframe_insert('location', frame=f)
    pb['CTL_torso'].keyframe_insert('rotation_quaternion', frame=f)
    for n in ('Spine', 'Spine1', 'Spine2', 'Neck'):
        rig.p(n).rotation_quaternion = (1, 0, 0, 0)
    bpy.context.view_layer.update()
    for n, ang, tw in (('Spine', p.lean, p.twist), ('Spine1', p.lean, p.twist), ('Spine2', p.lean, p.twist),
                       ('Neck', p.look - p.lean * 2.0, -p.twist * 1.5)):
        M = rig.world(n)
        rig.set_world(n, Matrix.Translation(M.translation) @ (rot3(p.Rw, ang) @ rot3(p.Uw, tw) @ M.to_3x3()).to_4x4())
        rig.p(n).keyframe_insert('rotation_quaternion', frame=f)
    for S in SIDES:
        sh = p.sh(S)
        tgt = p.hands.get(S, sh + p.b(0.05, -0.95, sgn(S) * 0.2).normalized() * ARM[S] * 0.92)
        rig.set_world('CTL_hand_' + S, Matrix.Translation(tgt))
        pb['CTL_hand_' + S].keyframe_insert('location', frame=f)
        rig.set_world('POLE_elbow_' + S, Matrix.Translation(p.elbow.get(S, sh - p.Fw * 0.6 - p.Uw * 0.35 + p.Rw * sgn(S) * 0.3)))
        pb['POLE_elbow_' + S].keyframe_insert('location', frame=f)
        pb['CTL_hand_' + S]['fist'] = p.fist[S]
        pb['CTL_hand_' + S].keyframe_insert('["fist"]', frame=f)
    for S in SIDES:
        hip = p.hip(S)
        ank, toe = p.feet.get(S, (hip - p.Uw * LEG[S] * 0.98, None))
        toe = toe or p.Fw
        frot = (p.o @ REST_TOE[S]).rotation_difference(toe.normalized()).to_matrix() @ p.o @ FOOT_REST[S]
        rig.set_world('CTL_foot_' + S, Matrix.Translation(ank) @ frot.to_4x4())
        pb['CTL_foot_' + S].keyframe_insert('location', frame=f)
        pb['CTL_foot_' + S].keyframe_insert('rotation_quaternion', frame=f)
        leg = (ank - hip).normalized()
        kd = p.Fw - leg * leg.dot(p.Fw)
        kd = kd.normalized() if kd.length > 0.2 else p.Uw
        rig.set_world('POLE_knee_' + S, Matrix.Translation(p.knee.get(S, (hip + ank) * 0.5 + kd * 0.8 + p.Rw * sgn(S) * 0.12)))
        pb['POLE_knee_' + S].keyframe_insert('location', frame=f)


REST_PITCH = math.degrees(math.asin(REST_TOE['Left'].z))   # a FLAT foot's heel->toe slope on this rig (the ankle sits high)


def toe_pitch(p, deg):
    """Toe direction for a foot pitched deg (+ = toes up) from FLAT, in the body's heading."""
    h = Vector((p.Fw.x, p.Fw.y, 0)).normalized() if Vector((p.Fw.x, p.Fw.y, 0)).length > 1e-3 else F
    a = math.radians(REST_PITCH + deg)
    return (h * math.cos(a) + U * math.sin(a)).normalized()


def ground_foot(p, S, x_world, pitch=0.0, lift=0.0):
    p.feet[S] = (Vector((x_world.x, x_world.y, ANK_H + lift)), toe_pitch(p, pitch))


def new_action(name):
    if name in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions[name])
    a = bpy.data.actions.new(name)
    arm.animation_data_create()
    arm.animation_data.action = a
    for q in pb:
        q.matrix_basis = Matrix()
    bpy.context.view_layer.update()
    a.use_fake_user = True
    reset_dynamics()
    return a


# ================================================================== moves
def idle_pose(t, base=None):
    p = Pose(HIP0 - U * 0.035 + R * 0.02 * math.sin(2 * math.pi * t / 3.0))
    p.lean = -3 + 1.2 * math.sin(2 * math.pi * t / 1.5)            # breathing
    p.twist = 3 * math.sin(2 * math.pi * t / 4.5)
    p.look = 4 * math.sin(2 * math.pi * t / 3.7)
    for S in SIDES:
        ground_foot(p, S, ANK0[S] + R * sgn(S) * 0.07 + F * (0.04 if S == 'Right' else -0.03))
        p.hand_dir(S, 0.08 + 0.02 * math.sin(2 * math.pi * t / 1.5), -0.95, sgn(S) * 0.22, 0.88)
        p.fist[S] = 0.4
    return p


def idle(f0, n):
    for i in range(n):
        key(f0 + i, idle_pose(i / FPS))
    return f0 + n


RUN_V, RUN_CYCLE = 6.0, 20       # m/s, frames per two steps (step = 2 m)


def run_pose(t, x0, start_t=0.0):
    """Run at time t (s) with the hips starting at x0 along F; returns the pose."""
    cyc = RUN_CYCLE / FPS
    u = (t / cyc) % 1.0
    x = x0 + RUN_V * t
    p = Pose(HIP0 + F * x + U * (-0.06 + 0.05 * math.cos(4 * math.pi * (u - 0.17))), rot3(R, -9))
    p.lean = -8
    p.twist = 9 * math.cos(2 * math.pi * u)
    p.look = 10
    stance = 0.27   # ~0.18 s on the ground at 6 m/s
    # swing path relative to the hip (forward, up) in metres: toe-off behind -> heel kicks up toward the seat -> knee drives
    # forward -> reaches -> lands a little ahead of the hips (sprint mechanics: the foot never trails out flat behind)
    path = [(0.0, (-0.62, -0.86)), (0.25, (-0.42, -0.45)), (0.5, (0.05, -0.42)), (0.75, (0.45, -0.62)), (1.0, (0.33, -0.9))]

    def along(s):
        for (s0, a), (s1, b) in zip(path, path[1:]):
            if s <= s1:
                t_ = smooth((s - s0) / (s1 - s0))
                return a[0] + (b[0] - a[0]) * t_, a[1] + (b[1] - a[1]) * t_
        return path[-1][1]
    for S, off in (('Left', 0.0), ('Right', 0.5)):
        us = (u + off) % 1.0
        n = math.floor(t / cyc + off)
        t_contact = (n - off) * cyc
        cx = x0 + RUN_V * t_contact + 0.33
        side = R * sgn(S) * 0.03
        if us < stance:   # planted: lands ahead of the hips, the body runs over it
            pitch = 6 * (1 - smooth(us / 0.1)) - 30 * smooth((us - 0.17) / 0.1)
            ground_foot(p, S, ANK0[S] + F * cx + side, pitch)
        else:
            s_ = (us - stance) / (1 - stance)
            fx, fz = along(s_)
            hip = p.hip(S)
            ank = Vector((hip.x, hip.y, 0)) + F * fx + U * (hip.z + fz) + side
            ank.z = max(ank.z, ANK_H)
            p.feet[S] = (ank, toe_pitch(p, -55 * (1 - smooth(s_ / 0.5)) + 10 * smooth((s_ - 0.75) / 0.25)))
    for S, sg in (('Left', -1), ('Right', 1)):
        a = math.radians(40) * sg * math.cos(2 * math.pi * (u - 0.05))   # opposite the legs, a touch behind
        sh = p.sh(S)
        fore = p.Fw * math.sin(a) - p.Uw * math.cos(a)
        p.hands[S] = sh + fore * 0.26 + p.Fw * 0.2 + p.Uw * 0.05 + p.Rw * sgn(S) * 0.08   # elbow ~90 deg
        p.fist[S] = 0.85
    return p


def run(f0, n, x0=0.0):
    for i in range(n):
        key(f0 + i, run_pose(i / FPS, x0))
    return f0 + n, x0 + RUN_V * n / FPS


def air_limbs(p, k_rise, k_tuck, k_reach):
    """Running-jump air: the right arm drives forward and up while the left sweeps back (the run's arm pump carried on),
    the right knee drives up and the left leg trails long behind; a light tuck over the top; then both legs reach for the
    ground and both arms come forward for balance."""
    for S in SIDES:
        lead = S == 'Right'
        if lead:
            leg = ((lerp(0.2, 0.75, k_rise), -1, 0.1), lerp(0.95, 0.6, k_rise))
            hand = ((lerp(0.3, 0.75, k_rise), lerp(-0.4, 0.55, k_rise), 0.25), 0.92)
        else:
            leg = ((lerp(-0.2, -0.65, k_rise), -1, -0.1), lerp(0.95, 0.88, k_rise))
            hand = ((lerp(-0.2, -0.7, k_rise), lerp(-0.6, -0.2, k_rise), -0.35), 0.9)
        (lf, lu, lr), le = leg
        lf, le = lerp(lf, 0.45, k_tuck), lerp(le, 0.62, k_tuck)
        lf, le = lerp(lf, 0.3 if lead else 0.1, k_reach), lerp(le, 0.9, k_reach)
        p.foot_dir(S, lf, lu, lr * sgn(S) if False else lr, le, toe_pitch(p, -30 + 25 * k_reach))
        (hf, hu, hr), he = hand
        hf, hu = lerp(hf, 0.45, k_reach), lerp(hu, -0.05, k_reach)
        hr = lerp(hr, 0.55 * sgn(S), k_reach) if lead or True else hr
        p.hand_dir(S, hf, hu, hr if not lead else lerp(0.25, 0.55, k_reach), he)
        p.fist[S] = 0.55


def jump(f0, x0):
    f, x = run(f0, RUN_CYCLE, x0)
    # anticipation: 4 frames of crouch on the planted run feet
    base = run_pose(RUN_CYCLE / FPS, x0)
    for i in range(5):
        k = smooth(i / 4)
        p = run_pose(RUN_CYCLE / FPS + i / FPS * 0.35, x0)
        p.P = p.P - U * 0.13 * k
        p.lean = lerp(-8, -16, k)
        key(f + i, p)
    f += 5
    x = x0 + RUN_V * (RUN_CYCLE / FPS + 5 / FPS * 0.35)
    vz, vx = 9.5, RUN_V
    T = 2 * vz / G
    nf = int(round(T * FPS))
    z0 = HIP0.z - 0.06
    for i in range(nf + 1):
        t = i / FPS
        p = Pose(Vector((0, 0, 0)) + HIP0 * 0 + Vector(HIP0) + F * (x + vx * t) + U * (vz * t - 0.5 * G * t * t - 0.06), rot3(R, -6 + 10 * smooth(t / T)))
        u = t / T
        air_limbs(p, smooth(u / 0.3) * (1 - smooth((u - 0.35) / 0.2)), smooth((u - 0.3) / 0.2) * (1 - smooth((u - 0.65) / 0.2)), smooth((u - 0.65) / 0.3))
        p.lean, p.look = lerp(-4, -10, u), lerp(14, 4, u)
        key(f + i, p)
    f += nf + 1
    x += vx * T
    # landing absorb (6 frames down, 6 up) then run on
    for i in range(12):
        k = math.sin(math.pi * min(i / 11, 1)) if i < 12 else 0.0
        k = k if i < 8 else k + 0.18 * math.sin(math.pi * (i - 8) / 4)
        p = run_pose(0.0, x)
        p.P = p.P - U * 0.24 * k
        p.lean = -8 - 10 * k
        for S in SIDES:
            p.hand_dir(S, 0.5, -0.4, sgn(S) * 0.5, 0.85)
        key(f + i, p)
        x += RUN_V / FPS * 0.6
    f += 12
    return run(f, RUN_CYCLE, x)


def hero_landing(f0):
    """Feet-first drop from 8 m (legs bent, arms out for balance) -> one knee + fist down -> hold -> stand."""
    z_top, vz0 = 8.0, -2.0
    t, f = 0.0, f0
    while True:
        z = z_top + vz0 * t - 0.5 * G * t * t
        if z <= 0:
            break
        p = Pose(HIP0 + U * z, rot3(R, 4))
        for S in SIDES:
            p.foot_dir(S, 0.15 if S == 'Right' else -0.1, -1, sgn(S) * 0.12, 0.85, toe_pitch(p, -30))
            p.hand_dir(S, 0.1, 0.35, sgn(S) * 0.9, 0.95)
            p.fist[S] = 0.6
        p.lean, p.look = 4, -18
        key(f, p)
        f += 1
        t += 1 / FPS
    impact = f
    land = {'Right': F * 0.45 + R * 0.18, 'Left': -F * 0.5 + R * -0.16}
    for i in range(60):
        k = smooth(i / 5)                                  # crush down in 5 frames
        up = smooth((i - 26) / 26)                         # stand up after a hold
        drop = lerp(0.55, 0.0, up) * k
        p = Pose(HIP0 - U * (drop + 0.03) - F * 0.05 * k, rot3(R, -lerp(14, 0, up) * k))
        # right foot planted in front; left knee down, foot behind on its toes
        ground_foot(p, 'Right', ANK0['Right'] + lerp(Vector(), land['Right'] - R * 0.18 + R * 0.07, k * (1 - up)), 0)
        lp = ANK0['Left'] + lerp(Vector(), land['Left'] + R * 0.16 - R * 0.07, k * (1 - up))
        ground_foot(p, 'Left', lp, -60 * k * (1 - up), 0.04 * k * (1 - up))
        p.knee['Left'] = p.hip('Left') + F * 0.6 - U * 0.9
        # right fist on the ground in front, left arm swept back
        fist_pt = Vector((0, 0, 0.06)) + Vector((HIP0.x, HIP0.y, 0)) + F * 0.4 + R * 0.12
        p.hands['Right'] = p.sh('Right').lerp(fist_pt, k * (1 - up)) if k * (1 - up) > 0.01 else None
        if p.hands['Right'] is None:
            del p.hands['Right']
        p.hand_dir('Left', -0.6, 0.1, -0.6, 0.95) if (1 - up) > 0.5 else p.hand_dir('Left', 0.05, -0.95, -0.22, 0.9)
        p.fist = {'Right': 1.0, 'Left': 0.5}
        p.locked = ('Right',) if k * (1 - up) > 0.3 else ()
        p.lean = -22 * k * (1 - up)
        p.look = lerp(-10, 26, smooth((i - 8) / 10)) * (1 - up)
        key(f + i, p)
    return f + 60


def air_tricks(f0, x0):
    f, x = f0, x0
    for trick in ('front', 'back', 'cork'):
        for i in range(6):   # crouch
            k = smooth(i / 5)
            p = idle_pose(0.0)
            p.P = HIP0 + F * x - U * (0.035 + 0.2 * k)
            for S in SIDES:
                ground_foot(p, S, ANK0[S] + F * x + R * sgn(S) * 0.07)
                p.hand_dir(S, -0.4 * k, -0.9, sgn(S) * 0.3, 0.9)
            p.lean = -15 * k
            key(f + i, p)
        f += 6
        vz, vx = 11.5, 2.5
        T = 2 * vz / G
        nf = int(round(T * FPS))
        for i in range(nf + 1):
            t = i / FPS
            u = t / T
            z = vz * t - 0.5 * G * t * t
            spin = smooth((u - 0.08) / 0.8)
            if trick == 'front':
                o = rot3(R, -360 * spin)
            elif trick == 'back':
                o = rot3(R, 360 * spin)
            else:
                o = rot3(F, 360 * spin)
            p = Pose(HIP0 + F * (x + vx * t) + U * (z - 0.035), o)
            k = math.sin(math.pi * min(1, max(0, (u - 0.05) / 0.85)))
            if trick == 'cork':   # layout: long body, arms pulled in through the fast middle
                for S in SIDES:
                    p.foot_dir(S, -0.05, -1, sgn(S) * 0.06, 0.97, None)
                    p.hand_dir(S, 0.1, lerp(0.2, -0.6, k), sgn(S) * lerp(0.95, 0.35, k), 0.92)
                p.lean = 6
            else:                 # tuck: knees to chest, hands on the shins
                for S in SIDES:
                    p.foot_dir(S, lerp(0.0, 0.75, k), -1, sgn(S) * 0.12, lerp(0.95, 0.42, k), None)
                    p.hands[S] = p.sh(S).lerp(p.hip(S) + p.b(0.42, -0.1, sgn(S) * 0.12), k) if k > 0.05 else p.sh(S) + p.b(0.3, 0.6, sgn(S) * 0.4).normalized() * ARM[S] * 0.9
                    p.fist[S] = 0.7 * k
                p.lean = -25 * k
                p.look = -12 * k
            key(f + i, p)
        f += nf + 1
        x += vx * T
        for i in range(14):   # land, absorb, settle with a small second dip
            k = math.sin(math.pi * min(i, 9) / 9) + (0.2 * math.sin(math.pi * (i - 9) / 5) if i >= 9 else 0.0)
            p = idle_pose(0.0)
            p.P = HIP0 + F * x - U * (0.035 + 0.25 * k)
            for S in SIDES:
                ground_foot(p, S, ANK0[S] + F * x + R * sgn(S) * 0.07)
                p.hand_dir(S, 0.4, -0.5, sgn(S) * 0.6, 0.9)
            p.lean = -18 * k
            key(f + i, p)
        f += 14
    return f, x


MOVES = {
    'Idle': lambda: idle(1, 90),
    'Run': lambda: run(1, RUN_CYCLE * 3)[0],
    'Jump': lambda: jump(1, 0.0)[0],
    'HeroLanding': lambda: hero_landing(1),
    'AirTricks': lambda: air_tricks(1, 0.0)[0],
}
want = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else list(MOVES)
ranges = {}
for name in want:
    new_action('AN_SpiderMan_' + name)
    end = MOVES[name]()
    ranges[name] = (1, end - 1)
    print('SB_MOVES keyed', name, end - 1, 'frames')

# ================================================================== review videos
OUT = r'C:/Users/ASUS/spiderbench-ue/Saved/anim'
sc = bpy.context.scene
sc.render.fps = FPS
sc.render.engine = 'BLENDER_EEVEE'
sc.render.resolution_x, sc.render.resolution_y = 854, 480
world = bpy.data.worlds.new('W')
world.use_nodes = True
world.node_tree.nodes['Background'].inputs[0].default_value = (0.66, 0.74, 0.84, 1)
sc.world = world
sun = bpy.data.objects.new('Sun', bpy.data.lights.new('Sun', 'SUN'))
sun.data.energy = 3.8
sun.rotation_euler = (math.radians(45), 0, math.radians(35))
sc.collection.objects.link(sun)
bpy.ops.mesh.primitive_plane_add(size=200, location=(HIP0.x, HIP0.y, 0))
ground = bpy.context.active_object
gm = bpy.data.materials.new('Ground')
gm.use_nodes = True
tex = gm.node_tree.nodes.new('ShaderNodeTexChecker')
tex.inputs['Scale'].default_value = 120
tex.inputs['Color1'].default_value = (0.55, 0.55, 0.57, 1)
tex.inputs['Color2'].default_value = (0.42, 0.42, 0.45, 1)
gm.node_tree.links.new(tex.outputs['Color'], gm.node_tree.nodes['Principled BSDF'].inputs['Base Color'])
ground.data.materials.append(gm)
cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
cam.data.lens = 40
sc.collection.objects.link(cam)
sc.camera = cam
arm.hide_render = True
parts = []
for name in want:
    arm.animation_data.action = bpy.data.actions['AN_SpiderMan_' + name]
    f0, f1 = ranges[name]
    d = os.path.join(OUT, 'frames_' + name)
    os.makedirs(d, exist_ok=True)
    for fl in os.listdir(d):
        os.remove(os.path.join(d, fl))
    cpos = None
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        c = rig.pose_head('Hips')
        dist = 7.5 if name in ('AirTricks', 'HeroLanding') else 5.5
        view = (R * 0.85 - F * 0.35).normalized()
        want_c = Vector((c.x, c.y, max(c.z, 1.0))) + view * dist + U * 0.6
        cpos = want_c if cpos is None else cpos.lerp(want_c, 0.25)
        cam.location = cpos
        look_at = Vector((c.x, c.y, max(c.z, 0.9)))
        cam.rotation_euler = (look_at - cpos).to_track_quat('-Z', 'Y').to_euler()
        sc.render.filepath = os.path.join(d, '%04d.png' % (f - f0 + 1))
        bpy.ops.render.render(write_still=True)
    mp4 = os.path.join(OUT, name + '.mp4')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-framerate', str(FPS), '-i', os.path.join(d, '%04d.png'),
                    '-pix_fmt', 'yuv420p', '-vcodec', 'libx264', '-crf', '20', mp4], check=True)
    parts.append(mp4)
    print('SB_MOVES video', mp4)
if len(parts) > 1:
    lst = os.path.join(OUT, 'moves_list.txt')
    with open(lst, 'w') as fh:
        fh.write(''.join("file '%s'\n" % p.replace('\\', '/') for p in parts))
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', lst, '-c', 'copy',
                    os.path.join(OUT, 'moves.mp4')], check=True)
    print('SB_MOVES reel', os.path.join(OUT, 'moves.mp4'), {n: round((r[1] - r[0] + 1) / FPS, 1) for n, r in ranges.items()})

for ob in (cam, sun, ground):
    bpy.data.objects.remove(ob)
sc.world = None
arm.hide_render = False
arm.animation_data.action = None
bpy.ops.wm.save_as_mainfile(filepath=RIG_BLEND)
print('SB_MOVES saved into', RIG_BLEND)
