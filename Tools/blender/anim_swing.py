# Free web-swinging on the Spider-Man rig (Art/SpiderMan_Rig.blend). The body travels on SIMULATED swing physics through a
# street of buildings (web anchor on the facades, rope constraint, gravity 29 m/s^2 on the web / 24 in the air, the game's
# release pop and momentum), so arcs, speed changes and the release are real — and the limbs are not posed but driven:
#   - the web arm points exactly along the web (hand on the line), elbow straightening as the web takes the load
#   - a pose base by where he is on the arc (catch / downswing / bottom tuck / kick / rise / release) and in the air
#     (open after the release, head-first dive when falling fast)
#   - secondary motion: every free limb (other hand, both feet) and the chest hang on damped springs driven by the body's
#     acceleration — the catch flings the legs back, the bottom of the arc whips them through, the release throws them
#     open; nothing is held still
#   - body up along the web while swinging, pitched toward the velocity in the air, head looking where he is going
# Saves AN_SpiderMan_SwingRun into the rig file and renders Saved/anim/swing.mp4 (web drawn, buildings for scale).
#   blender.exe --background --python Tools/blender/anim_swing.py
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
for p in pb:
    p.matrix_basis = Matrix()
bpy.context.view_layer.update()
if 'AN_SpiderMan_SwingRun' in bpy.data.actions:
    bpy.data.actions.remove(bpy.data.actions['AN_SpiderMan_SwingRun'])
act = bpy.data.actions.new('AN_SpiderMan_SwingRun')
arm.animation_data_create()
arm.animation_data.action = act

HIP0 = rig.head('Hips')
ORIGIN = Vector((HIP0.x, HIP0.y, 0))
REST_BODY = Matrix((F, U, R)).transposed()                       # columns: forward, up, right at rest
TORSO_REST = (rig.W @ arm.data.bones['CTL_torso'].matrix_local).to_3x3()
FOOT_REST = {S: (rig.W @ arm.data.bones['CTL_foot_' + S].matrix_local).to_3x3() for S in ('Left', 'Right')}
SH = {S: rig.head(S + 'Arm') - HIP0 for S in ('Left', 'Right')}     # shoulder offsets at rest (body frame via REST_BODY)
HP = {S: rig.head(S + 'UpLeg') - HIP0 for S in ('Left', 'Right')}
ARM_LEN = {S: (rig.head(S + 'ForeArm') - rig.head(S + 'Arm')).length + (rig.head(S + 'Hand') - rig.head(S + 'ForeArm')).length for S in ('Left', 'Right')}
LEG_LEN = {S: (rig.head(S + 'Leg') - rig.head(S + 'UpLeg')).length + (rig.head(S + 'Foot') - rig.head(S + 'Leg')).length for S in ('Left', 'Right')}


def W(x, y, z):   # street coords (x along the street, y to his right, z up) -> world
    return ORIGIN + F * x + R * y + U * z


def L(v):        # world vector -> street coords
    return Vector((v.dot(F), v.dot(R), v.dot(U)))


# ---------------------------------------------------------------- the street and the swing simulation
FACADE_Y, DUR, FPS, SUB = 13.0, 9.0, 30, 4
GS, GA = 29.0, 24.0
pos, vel = Vector((0, 0, 32)), Vector((14, 0, -1))
mode, anchor, rope, t_mode, side = 'air', None, 0.0, 0.3, 1
samples = []
dt = 1.0 / (FPS * SUB)
for i in range(int(DUR * FPS * SUB) + 1):
    t_mode += dt
    if mode == 'air':
        vel.z -= GA * (0.55 if abs(vel.z) < 3.5 else 1.0) * dt
        if vel.z < -2 and t_mode > 0.35:
            # next web: on the facade ahead, alternating sides (that side's hand fires it)
            side = -side
            anchor = Vector((pos.x + 20 + 0.45 * vel.x, side * FACADE_Y, min(pos.z + 24, 70)))
            # physics pivot in the travel plane (traversal.js): the web is drawn to the real anchor on the facade, the
            # body swings down the street instead of into the wall
            pivot = Vector((anchor.x, pos.y, anchor.z))
            rope = min((pivot - pos).length, anchor.z - 5.0)
            mode, t_mode = 'swing', 0.0
            d = (pivot - pos).normalized()
            vr = vel.dot(d)
            if vr < 0:
                vel = (vel - d * vr).normalized() * vel.length * 0.96
    if mode == 'swing':
        vel.z -= GS * dt
        vel *= 1 - 0.0016 * vel.length * dt
    pos = pos + vel * dt
    if mode == 'swing':
        d = pos - pivot
        if d.length > rope:   # the web holds: back onto the sphere, no outward speed
            d.normalize()
            pos = pivot + d * rope
            vr = vel.dot(d)
            if vr > 0:
                vel -= d * vr
        along, below = pos.x - anchor.x, anchor.z - pos.z
        ang = math.atan2(along, max(below, 0.01))
        if (ang > 0.95 and vel.z > 0) or t_mode > 2.6:
            # release (game numbers): speed boost along the arc, upward pop, a push forward
            sp = vel.length
            vel *= (sp + 2.5) / sp
            vel.z = min(max(vel.z, 16), max(vel.z + 9, 6.75))
            vel.x += 5.5
            mode, t_mode = 'air', 0.0
    pos.z = max(pos.z, 2.0)
    if i % SUB == 0:
        phase = 0.0
        if mode == 'swing':
            phase = max(-1.0, min(1.0, math.atan2(pos.x - anchor.x, max(anchor.z - pos.z, 0.01)) / 1.1))
        samples.append(dict(pos=pos.copy(), vel=vel.copy(), mode=mode, anchor=anchor.copy() if anchor else None,
                            side=side, phase=phase, t=t_mode))
N = len(samples)
for k in range(N):   # acceleration by central differences (drives the springs)
    a = samples[max(k - 1, 0)]['vel'], samples[min(k + 1, N - 1)]['vel']
    samples[k]['acc'] = (a[1] - a[0]) * (FPS / 2.0)
print('SB_SWINGRUN simulated', N, 'frames, swings', sum(1 for k in range(1, N) if samples[k]['mode'] == 'swing' and samples[k - 1]['mode'] == 'air'))


# ---------------------------------------------------------------- pose base (body coords: f forward, u up, r right)
def lerp(a, b, t):
    return a + (b - a) * t


def body_frame(s, prev_up):
    v = s['vel']
    if s['mode'] == 'swing':
        up = (s['anchor'] - s['pos']).normalized()
        up = (up * 0.85 + Vector((0, 0, 1)) * 0.15).normalized()
        if s['phase'] < 0:                       # dive into the arc on the way down
            up = (up + v.normalized() * 0.45 * -s['phase']).normalized()
    else:
        hv = math.hypot(v.x, v.y)
        pitch = math.atan2(v.z, max(hv, 1.0))
        k = 0.85 if v.z < -6 else 0.25          # head-first once falling fast
        up = Vector((math.sin(-pitch * k), 0, math.cos(pitch * k)))
        up = Vector((up.x * (v.x / max(hv, 1e-3)), up.x * (v.y / max(hv, 1e-3)), up.z)).normalized()
    up = lerp(prev_up, up, 0.35).normalized() if prev_up else up
    fwd = v - up * v.dot(up)
    if fwd.length < 1e-3:
        fwd = Vector((1, 0, 0)) - up * up.x
    fwd.normalize()
    right = fwd.cross(up).normalized()
    return fwd, up, right


SWING_KEYS = [  # phase, lean, look, free-hand dir+ext, web-side leg dir+ext, free-side leg dir+ext  (dirs f,u,r with r = web side)
    (-1.0, -4, -8, ((-0.5, -0.6, -0.55), 0.9), ((-0.3, -0.95, 0.08), 0.92), ((-0.45, -0.9, -0.08), 0.97)),
    (-0.6, -8, -6, ((-0.35, -0.8, -0.5), 0.88), ((-0.12, -0.98, 0.08), 0.85), ((-0.3, -0.95, -0.08), 0.95)),
    (-0.25, -10, -2, ((0.0, -0.75, -0.7), 0.95), ((0.1, -1, 0.08), 0.75), ((-0.1, -0.98, -0.08), 0.85)),
    (0.0, -6, 6, ((0.35, -0.55, -0.75), 0.95), ((0.45, -0.88, 0.1), 0.58), ((0.6, -0.8, -0.1), 0.62)),
    (0.35, 2, 6, ((0.75, 0.0, -0.65), 0.95), ((0.75, -0.6, 0.1), 0.72), ((0.88, -0.45, -0.1), 0.8)),
    (0.7, 8, 8, ((0.85, 0.3, -0.5), 0.97), ((0.88, -0.3, 0.1), 0.88), ((0.95, -0.2, -0.1), 0.95)),
    (1.0, 12, 10, ((0.6, 0.5, -0.6), 0.97), ((0.95, -0.15, 0.1), 0.9), ((0.9, 0.0, -0.1), 0.97)),
]


def vlerp(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def swing_base(phase):
    for a, b in zip(SWING_KEYS, SWING_KEYS[1:]):
        if phase <= b[0]:
            t = smooth((phase - a[0]) / (b[0] - a[0]))
            break
    else:
        a, b, t = SWING_KEYS[-2], SWING_KEYS[-1], 1.0
    return dict(lean=lerp(a[1], b[1], t), look=lerp(a[2], b[2], t),
                free=(vlerp(a[3][0], b[3][0], t), lerp(a[3][1], b[3][1], t)),
                wleg=(vlerp(a[4][0], b[4][0], t), lerp(a[4][1], b[4][1], t)),
                fleg=(vlerp(a[5][0], b[5][0], t), lerp(a[5][1], b[5][1], t)))


def air_base(s):
    """After the release: arms and legs thrown open, then tucked at the apex, then the head-first dive."""
    v = s['vel']
    dive = smooth((-v.z - 4) / 10)
    tuck = smooth(1 - abs(v.z) / 8) * (1 - dive)
    open_ = smooth(1 - s['t'] / 0.35) * (1 - dive)
    hand = vlerp(vlerp((0.3, 0.1, 0.75), (0.5, -0.2, 0.35), tuck), (-0.35, -0.45, 0.45), dive)
    leg = vlerp(vlerp((0.4, -0.85, 0.15), (0.75, -0.55, 0.12), tuck), (-0.2, -0.97, 0.1), dive)
    ext = lerp(lerp(0.95, 0.62, tuck), 0.97, dive)
    return dict(lean=lerp(8, 12, dive) - 10 * tuck, look=lerp(4, -24, dive), hands=(hand, lerp(0.95, 0.9, dive)),
                leg=(leg, ext), open=open_)


# ---------------------------------------------------------------- springs (secondary motion)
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


springs = {k: Spring(1.6, 0.32, g, lim) for k, g, lim in (('handL', 0.55, 0.3), ('handR', 0.55, 0.3),
                                                          ('footL', 0.75, 0.38), ('footR', 0.75, 0.38))}
chest = Spring(1.2, 0.4, 0.5, 9.0)   # degrees of extra lean from forward / backward acceleration


def rot3(axis, deg):
    return Matrix.Rotation(math.radians(deg), 3, axis)


# ---------------------------------------------------------------- key the rig, frame by frame
web_obj = bpy.data.objects.new('Web', bpy.data.meshes.new('Web'))
import bmesh
bm = bmesh.new()
bmesh.ops.create_cone(bm, cap_ends=True, segments=6, radius1=0.012, radius2=0.012, depth=1.0)
bmesh.ops.translate(bm, verts=bm.verts, vec=Vector((0, 0, 0.5)))
bm.to_mesh(web_obj.data)
bm.free()
bpy.context.scene.collection.objects.link(web_obj)
web_obj.rotation_mode = 'QUATERNION'
prev_up = None
for k, s in enumerate(samples):
    f = k + 1
    fb, ub, rb = body_frame(s, prev_up)
    prev_up = ub
    P = W(*s['pos'])
    Fw, Uw, Rw = F * fb.x + R * fb.y + U * fb.z, F * ub.x + R * ub.y + U * ub.z, F * rb.x + R * rb.y + U * rb.z
    orient = Matrix((Fw, Uw, Rw)).transposed() @ REST_BODY.inverted()
    rig.set_world('CTL_torso', Matrix.Translation(P) @ (orient @ TORSO_REST).to_4x4())
    pb['CTL_torso'].keyframe_insert('location', frame=f)
    pb['CTL_torso'].keyframe_insert('rotation_quaternion', frame=f)
    acc = F * s['acc'].x + R * s['acc'].y + U * s['acc'].z
    acc_f = acc.dot(Fw)
    lean_extra = chest.step(Vector((acc_f, 0, 0)), 1.0 / FPS).x
    if s['mode'] == 'swing':
        web_side = 'Right' if s['side'] > 0 else 'Left'
        base = swing_base(s['phase'])
        lean, look = base['lean'], base['look']
    else:
        web_side = None
        base = air_base(s)
        lean, look = base['lean'], base['look']
    lean += max(-9, min(9, lean_extra))
    for n in ('Spine', 'Spine1', 'Spine2', 'Neck'):
        rig.p(n).rotation_quaternion = (1, 0, 0, 0)
    bpy.context.view_layer.update()
    for n, ang in (('Spine', lean), ('Spine1', lean), ('Spine2', lean), ('Neck', look - lean * 2.0)):
        M = rig.world(n)
        rig.set_world(n, Matrix.Translation(M.translation) @ (rot3(Rw, ang) @ M.to_3x3()).to_4x4())
        rig.p(n).keyframe_insert('rotation_quaternion', frame=f)

    def body_pt(off_rest, c):   # point = rest joint offset carried by the body + c (f,u,r) in the body frame
        return P + orient @ off_rest + Fw * c[0] + Uw * c[1] + Rw * c[2]

    hand_spot = None
    for S in ('Left', 'Right'):
        sg = 1 if S == 'Right' else -1
        sh = body_pt(SH[S], (0, 0, 0))
        if S == web_side:
            d = (W(*s['anchor']) - sh).normalized()      # on the web line
            ext = lerp(0.9, 0.99, smooth(s['t'] / 0.25))
            target = sh + d * ARM_LEN[S] * ext
            fist = 1.0
        else:
            if s['mode'] == 'swing':
                dd, ext = base['free']
                ws = 1 if web_side == 'Right' else -1
                d = (Fw * dd[0] + Uw * dd[1] + Rw * dd[2] * ws).normalized()
            else:
                dd, ext = base['hands']
                d = (Fw * dd[0] + Uw * dd[1] + Rw * dd[2] * sg).normalized()
            target = sh + d * ARM_LEN[S] * ext + springs['hand' + S[0]].step(acc, 1.0 / FPS)
            fist = 0.25
        rig.set_world('CTL_hand_' + S, Matrix.Translation(target))
        pb['CTL_hand_' + S].keyframe_insert('location', frame=f)
        rig.set_world('POLE_elbow_' + S, Matrix.Translation(sh - Fw * 0.6 - Uw * 0.4 + Rw * sg * 0.35))
        pb['POLE_elbow_' + S].keyframe_insert('location', frame=f)
        pb['CTL_hand_' + S]['fist'] = fist
        pb['CTL_hand_' + S].keyframe_insert('["fist"]', frame=f)
        if S == web_side:
            hand_spot = target
    for S in ('Left', 'Right'):
        sg = 1 if S == 'Right' else -1
        hip = body_pt(HP[S], (0, 0, 0))
        if s['mode'] == 'swing':
            ws = 1 if web_side == 'Right' else -1
            dd, ext = base['wleg'] if S == web_side else base['fleg']
            d = (Fw * dd[0] + Uw * dd[1] + Rw * dd[2] * ws).normalized()
        else:
            dd, ext = base['leg']
            d = (Fw * dd[0] + Uw * dd[1] + Rw * dd[2] * sg).normalized()
        ankle = hip + d * LEG_LEN[S] * ext + springs['foot' + S[0]].step(acc, 1.0 / FPS)
        toe = (d * 0.55 + Fw * 0.25 - Uw * 0.15).normalized()
        rest_toe = (rig.head(S + 'ToeBase') - rig.head(S + 'Foot')).normalized()
        frot = (orient @ rest_toe).rotation_difference(toe).to_matrix() @ orient @ FOOT_REST[S]
        rig.set_world('CTL_foot_' + S, Matrix.Translation(ankle) @ frot.to_4x4())
        pb['CTL_foot_' + S].keyframe_insert('location', frame=f)
        pb['CTL_foot_' + S].keyframe_insert('rotation_quaternion', frame=f)
        knee_dir = (Fw - d * d.dot(Fw))
        knee_dir = knee_dir.normalized() if knee_dir.length > 0.2 else Uw
        rig.set_world('POLE_knee_' + S, Matrix.Translation((hip + ankle) * 0.5 + knee_dir * 0.8 + Rw * sg * 0.1))
        pb['POLE_knee_' + S].keyframe_insert('location', frame=f)
    # the web: from the hand to the anchor while swinging
    if s['mode'] == 'swing' and hand_spot is not None:
        a = W(*s['anchor'])
        d = a - hand_spot
        web_obj.location = hand_spot
        web_obj.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d.normalized())
        web_obj.scale = (1, 1, d.length)
        web_obj.hide_render = False
    else:
        web_obj.hide_render = True
        web_obj.scale = (1, 1, 0.01)
    for path in ('location', 'rotation_quaternion', 'scale', 'hide_render'):
        web_obj.keyframe_insert(path, frame=f)
act.use_fake_user = True
sc = bpy.context.scene
sc.render.fps = FPS
sc.frame_start, sc.frame_end = 1, N
print('SB_SWINGRUN keyed', N, 'frames')

# ---------------------------------------------------------------- the street + camera, render the review video
OUT = r'C:/Users/ASUS/spiderbench-ue/Saved/anim'
os.makedirs(OUT, exist_ok=True)
helpers = [web_obj]
gm = bpy.data.materials.new('Bld')
gm.use_nodes = True
gm.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (0.55, 0.52, 0.48, 1)
wm = bpy.data.materials.new('WebM')
wm.use_nodes = True
wm.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (0.95, 0.95, 0.97, 1)
web_obj.data.materials.append(wm)
x = -30
import random
random.seed(4)
while x < 260:
    w = random.uniform(14, 26)
    h = random.uniform(55, 95)
    for sgn in (1, -1):
        bpy.ops.mesh.primitive_cube_add(size=1)
        b = bpy.context.active_object
        b.scale = (w * 0.95, 10, h)
        b.location = W(x + w / 2, sgn * (FACADE_Y + 5), h / 2)
        b.rotation_euler = Matrix((F, R, U)).transposed().to_euler()
        b.data.materials.append(gm)
        helpers.append(b)
    x += w
bpy.ops.mesh.primitive_plane_add(size=1)
g = bpy.context.active_object
g.scale = (400, 60, 1)
g.location = W(110, 0, 0)
g.rotation_euler = Matrix((F, R, U)).transposed().to_euler()
helpers.append(g)
sc.render.engine = 'BLENDER_EEVEE'
sc.render.resolution_x, sc.render.resolution_y = 854, 480
world = bpy.data.worlds.new('W')
world.use_nodes = True
world.node_tree.nodes['Background'].inputs[0].default_value = (0.62, 0.72, 0.85, 1)
sc.world = world
sun = bpy.data.objects.new('Sun', bpy.data.lights.new('Sun', 'SUN'))
sun.data.energy = 4
sun.rotation_euler = (math.radians(40), math.radians(10), math.radians(60))
sc.collection.objects.link(sun)
cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
cam.data.lens = 38
sc.collection.objects.link(cam)
sc.camera = cam
helpers += [sun, cam]
arm.hide_render = True
fdir = os.path.join(OUT, 'swing_frames')
os.makedirs(fdir, exist_ok=True)
for fl in os.listdir(fdir):
    os.remove(os.path.join(fdir, fl))
cam_pos = None
for k, s in enumerate(samples):
    f = k + 1
    sc.frame_set(f)
    P = W(*s['pos'])
    v = s['vel']
    want = P - (F * v.x + R * v.y).normalized() * 4.2 + U * 1.1
    want = want - R * (want - ORIGIN).dot(R) + R * max(-5.0, min(5.0, (P - ORIGIN).dot(R) - 2.0))   # stay in the street
    cam_pos = want if cam_pos is None else cam_pos.lerp(want, 0.22)
    cam.location = cam_pos
    cam.rotation_euler = (P + U * 0.3 - cam_pos).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = os.path.join(fdir, '%04d.png' % f)
    bpy.ops.render.render(write_still=True)
subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-framerate', str(FPS), '-i', os.path.join(fdir, '%04d.png'),
                '-pix_fmt', 'yuv420p', '-vcodec', 'libx264', '-crf', '20', os.path.join(OUT, 'swing.mp4')], check=True)
print('SB_SWINGRUN video', os.path.join(OUT, 'swing.mp4'))

for ob in helpers:
    bpy.data.objects.remove(ob)
sc.world = None
arm.hide_render = False
arm.animation_data.action = None
bpy.ops.wm.save_as_mainfile(filepath=RIG_BLEND)
print('SB_SWINGRUN saved into', RIG_BLEND)
