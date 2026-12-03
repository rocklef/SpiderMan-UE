# Renders 4 frames of each Mixamo take in SpiderMan_Mixamo_Animation_Test.blend (side view, quick Workbench) so the
# takes' real content can be checked. Read-only: the .blend is not saved.
import bpy
from mathutils import Vector
OUT = r'C:/Users/ASUS/spiderbench-ue/Saved/Review/'
sc = bpy.context.scene
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
sc.render.engine = 'BLENDER_WORKBENCH'; sc.render.resolution_x = 320; sc.render.resolution_y = 320
sc.display.shading.color_type = 'TEXTURE'
cam = bpy.data.objects.get('Preview Camera') or bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
if cam.name not in sc.collection.all_objects: sc.collection.objects.link(cam)
sc.camera = cam
nla = [(t.name, [(s.name, s.action.name if s.action else None, s.frame_start, s.frame_end) for s in t.strips]) for t in arm.animation_data.nla_tracks] if arm.animation_data else []
print('SBB active action:', arm.animation_data.action.name if arm.animation_data and arm.animation_data.action else None)
print('SBB nla:', nla)
for t in (arm.animation_data.nla_tracks if arm.animation_data else []):
    t.mute = True
for act in bpy.data.actions:
    if not act.name.startswith('MIXAMO'): continue
    arm.animation_data.action = act
    f0, f1 = (int(v) for v in act.frame_range)
    for k, f in enumerate([f0, f0 + (f1 - f0) // 3, f0 + 2 * (f1 - f0) // 3, f1]):
        sc.frame_set(f)
        hips = arm.matrix_world @ arm.pose.bones['mixamorig:Hips'].head
        cam.location = hips + Vector((6.5, 0, 0.2)) * (arm.matrix_world.to_scale().x and 1)
        cam.rotation_euler = (1.5708, 0, 1.5708)
        cam.data.type = 'ORTHO'; cam.data.ortho_scale = 3.0
        sc.render.filepath = OUT + '%s_%d.png' % (act.name.replace('MIXAMO | ', '').replace(' ', ''), k)
        bpy.ops.render.render(write_still=True)
    print('SBB rendered', act.name, f0, f1)
