# Asset Lab, step 1: numeric checks of every city asset, headless (no rendering). Writes Saved/AssetLab/measure.json,
# which the lab map (ALabDirector, -AssetLab) reads to pick its close-up frames and lab_report.py turns into the review.
#   People (/Game/CityLife/People/<avatar>, each clip in <avatar>/Anims):
#     height       head bone height in the idle pose (cm)
#     ground       lowest toe height over each clip (cm): ~0 = feet on the floor, > +4 floating, < -3 sinking
#     tread        walk / run clips: how fast a planted foot slides back (m/s) = the speed the clip must move at
#                  for the feet not to skate; compared with the speed the crowd code uses
#     facing       angle between the feet's forward and the character's forward (deg)
#     pops         bone rotations jumping > 45 deg in one frame (a rig / retarget fault), worst bone named
#     extreme      times of the deepest knee bend and the highest hand (for the deformation close-ups)
#   Vehicles / props: size (cm), pivot (lowest point vs the ground), collision shapes, triangles, materials.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/lab_measure.py
import json
import math
import os
import unreal

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Saved', 'AssetLab')
os.makedirs(OUT, exist_ok=True)
reg = unreal.AssetRegistryHelpers.get_asset_registry()
AP = unreal.AnimPoseExtensions
CS = unreal.AnimPoseSpaces.WORLD   # component space of the evaluated pose
OPT = unreal.AnimPoseEvaluationOptions()
FPS = 15.0   # samples per second (the clips are 30 fps; 15 keeps 880 clips x 20 bones fast)
CROWD_SPEED = {'walk_neutral_01': 1.35, 'walk_stroll_01': 1.05, 'walk_fast_01': 1.75, 'run_neutral_01': 3.3}


def log(m):
    unreal.log_warning('SB_LABM ' + m)


def assets(path, cls):
    return [a for a in reg.get_assets_by_path(path, recursive=True) if a.asset_class_path.asset_name == cls]


def v(t):
    return (t.x, t.y, t.z)


def quat_angle(a, b):
    d = abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w)
    return math.degrees(2.0 * math.acos(min(1.0, d)))


def measure_clip(seq, bones):
    L = seq.get_play_length()
    n = max(2, int(min(L, 6.0) * FPS))
    import re
    names = [str(b) for b in bones if re.search(r'Pelvis|Spine|Neck|Head$|Clavicle|UpperArm|Forearm|Hand$|Thigh|Calf|Foot$|Toe0$', str(b))]
    pick = lambda k: next((b for b in names if b.endswith(k)), None)
    toeL, toeR, footL, footR = pick('L-Toe0'), pick('R-Toe0'), pick('L-Foot'), pick('R-Foot')
    head, handL, handR = pick('Head'), pick('L-Hand'), pick('R-Hand')
    thighL, calfL = pick('L-Thigh'), pick('L-Calf')
    prev, pops, worst = None, 0, ('', 0.0)
    low, tread, face = 1e9, [], []
    knee_t, knee_min, hand_t, hand_max = 0.0, 1e9, 0.0, -1e9
    last = None
    for i in range(n):
        t = min(L, i / FPS)
        p = AP.get_anim_pose_at_time(seq, t, OPT)
        tf = {b: AP.get_bone_pose(p, b, CS) for b in names}
        tl, tr = tf[toeL].translation, tf[toeR].translation
        low = min(low, tl.z, tr.z)
        # planted foot = the lower toe; its backward speed along the walk axis (+X forward in component space)
        if last is not None:
            planted = 'L' if tl.z < tr.z else 'R'
            cur = tl if planted == 'L' else tr
            prv = last[planted]
            vel = (cur - prv) * FPS / 100.0
            if min(tl.z, tr.z) < low + 6.0:
                tread.append(vel)
        last = {'L': tl, 'R': tr}
        for side in ((footL, toeL), (footR, toeR)):
            d = tf[side[1]].translation - tf[side[0]].translation
            if abs(d.x) + abs(d.y) > 1e-3:
                face.append(math.degrees(math.atan2(d.y, d.x)))
        # deformation extremes
        a = tf[thighL].translation; b = tf[calfL].translation; c = tf[footL].translation
        u, w = a - b, c - b
        knee = math.degrees(math.acos(max(-1.0, min(1.0, u.dot(w) / max(u.length() * w.length(), 1e-6)))))
        if knee < knee_min: knee_min, knee_t = knee, t
        hz = max(tf[handL].translation.z, tf[handR].translation.z)
        if hz > hand_max: hand_max, hand_t = hz, t
        rots = {b: tf[b].rotation for b in names}
        if prev is not None and i < n - 1:   # (the loop wrap at the last frame is not a pop)
            for b in names:
                ang = quat_angle(prev[b], rots[b])
                if ang > 80.0:   # > 80 deg in 1/15 s (= 40 deg in one 30 fps frame): a pop, not motion
                    pops += 1
                    if ang > worst[1]: worst = (b, ang)
        prev = rots
    # treadmill speed: the planted foot's mean speed (in-place clips: feet move backward under the body)
    sp = 0.0
    if tread:
        mx = sum(t.x for t in tread) / len(tread); my = sum(t.y for t in tread) / len(tread)
        sp = math.hypot(mx, my)
    fdir = 0.0
    if face:
        sx = sum(math.cos(math.radians(f)) for f in face); sy = sum(math.sin(math.radians(f)) for f in face)
        fdir = math.degrees(math.atan2(sy, sx))
    return {'len': round(L, 2), 'ground_cm': round(low, 1), 'tread_ms': round(sp, 2), 'feet_yaw_deg': round(fdir, 1),
            'pops': pops, 'worst_pop': [worst[0], round(worst[1], 1)], 'knee_min_deg': round(knee_min, 1), 'knee_t': round(knee_t, 2),
            'hand_max_cm': round(hand_max, 1), 'hand_t': round(hand_t, 2)}


def people():
    out = {}
    for a in assets('/Game/CityLife/People', 'SkeletalMesh'):
        if not str(a.package_path).endswith('/fbx'):
            continue   # only Microsoft's original FBX people (the GLB conversion is retired)
        sm = a.get_asset()
        avatar = str(a.package_path).split('/')[4]
        skel = sm.get_editor_property('skeleton')
        bones = AP.get_bone_names(AP.get_reference_pose(skel))
        mats = [m.get_editor_property('material_interface') for m in sm.get_editor_property('materials')]
        rec = {'mesh': str(a.package_name), 'bones': len(bones), 'materials': len(mats),
               'missing_materials': sum(1 for m in mats if m is None), 'clips': {}}
        for c in assets('%s/Anims' % a.package_path, 'AnimSequence'):
            name = str(c.asset_name)[2:]   # A_m_walk_neutral_01 -> m_walk_neutral_01
            try:
                rec['clips'][name] = measure_clip(c.get_asset(), bones)
            except Exception as e:
                rec['clips'][name] = {'error': str(e)[:160]}
        idle = next((v for k, v in rec['clips'].items() if 'idle_neutral' in k and 'error' not in v), None)
        if idle:
            p = AP.get_anim_pose_at_time(unreal.load_asset('%s/Anims/A_%s' % (a.package_path, next(k for k in rec['clips'] if 'idle_neutral' in k))), 0.5, OPT)
            hb = next(str(b) for b in bones if str(b).endswith('Head'))
            rec['height_cm'] = round(AP.get_bone_pose(p, hb, CS).translation.z + 10.0, 1)   # head bone + ~10 cm to the crown
        for k, v in rec['clips'].items():
            base = k[2:]
            if base in CROWD_SPEED and 'tread_ms' in v:
                v['crowd_speed_ms'] = CROWD_SPEED[base]
        out[avatar] = rec
        log('person %s clips=%d height=%s' % (avatar, len(rec['clips']), rec.get('height_cm')))
    return out


def statics(path):
    out = {}
    for a in assets(path, 'StaticMesh'):
        sm = a.get_asset()
        bb = sm.get_bounding_box()
        bs = sm.get_editor_property('body_setup')
        geo = bs.get_editor_property('agg_geom') if bs else None
        boxes = len(geo.get_editor_property('box_elems')) if geo else 0
        mats = [m.get_editor_property('material_interface') for m in sm.get_editor_property('static_materials')]
        tris = unreal.EditorStaticMeshLibrary.get_number_verts(sm, 0)
        out[str(a.asset_name)] = {
            'mesh': str(a.package_name),
            'size_cm': [round(bb.max.x - bb.min.x, 1), round(bb.max.y - bb.min.y, 1), round(bb.max.z - bb.min.z, 1)],
            'min_z_cm': round(bb.min.z, 1), 'center_xy_cm': [round((bb.max.x + bb.min.x) / 2, 1), round((bb.max.y + bb.min.y) / 2, 1)],
            'collision_boxes': boxes, 'verts': tris, 'materials': len(mats),
            'material_names': [m.get_name() if m else None for m in mats]}
    log('%s: %d meshes' % (path, len(out)))
    return out


data = {'people': people(), 'vehicles': statics('/Game/CityLife/Vehicles'), 'props': statics('/Game/CityLife/Props')}
with open(os.path.join(OUT, 'measure.json'), 'w') as f:
    json.dump(data, f, indent=1)
log('done -> %s' % os.path.join(OUT, 'measure.json'))
