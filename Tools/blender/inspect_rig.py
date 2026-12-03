# Prints the Brand New Day rig's rest positions (Blender world, metres) for the perch pose design.
import bpy
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=r'C:/Users/ASUS/spiderbench-ue/Import/bnd/scene_ue.gltf')
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
print('SBB armature', arm.name, 'matrix', [round(v, 3) for v in arm.matrix_world.to_translation()], 'scale', [round(v, 3) for v in arm.matrix_world.to_scale()])
for b in arm.data.bones:
    n = b.name
    if any(k in n for k in ('Hips', 'Spine', 'Neck', 'Head_', 'Shoulder', 'Arm', 'Hand_', 'UpLeg', 'Leg_', 'Foot', 'ToeBase_')) and 'end' not in n:
        h = arm.matrix_world @ b.head_local; t = arm.matrix_world @ b.tail_local
        print('SBB %-34s head=(%.3f,%.3f,%.3f) tail=(%.3f,%.3f,%.3f)' % (n, h.x, h.y, h.z, t.x, t.y, t.z))
