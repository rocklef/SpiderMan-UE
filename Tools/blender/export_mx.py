# Exports SpiderMan_Mixamo_Animation_Test.blend (the Brand New Day suit on a Mixamo rig + web-shooter props + Mixamo
# clips) to Import/mx/spiderman_mx.glb for Tools/import_mx.py. The rig is normalised first: scaled to 1.8 m and every
# object transform applied (the file carries a 0.0023 rig scale over ~1000-unit bones), with the clips' bone translation
# keys scaled to match, so the export has no scale anywhere. Textures at 2K.
import bpy
from mathutils import Vector

OUT = r'C:/Users/ASUS/spiderbench-ue/Import/mx/spiderman_mx.glb'
TARGET_H = 1.80
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
# the suit meshes (SM_*); the loose PRP_WebShooter props are not skinned to the hands (they float at the rig root) and
# the suit has its own web shooters
meshes = [o for o in bpy.data.objects if o.type == 'MESH' and o.parent == arm and not o.name.startswith('PRP_')]

def height():
    arm.data.pose_position = 'REST'; bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get(); lo, hi = 9e9, -9e9
    for o in meshes:
        if not o.name.startswith('SM_SpiderMan'): continue
        e = o.evaluated_get(dg)
        for c in e.bound_box:
            z = (e.matrix_world @ Vector(c)).z; lo = min(lo, z); hi = max(hi, z)
    return lo, hi

lo, hi = height()
k = TARGET_H / (hi - lo)
print('SBB height %.3f -> scale x%.4f' % (hi - lo, k))
arm.scale = arm.scale * k
bpy.context.view_layer.update()
s_total = arm.matrix_world.to_scale().x            # rig units -> metres after the apply

# apply rotation + scale on the rig and its meshes
bpy.ops.object.select_all(action='DESELECT')
for o in [arm] + meshes: o.select_set(True)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
# bone translation keys are in rig units: scale them with the rig
for a in bpy.data.actions:
    for fc in a.fcurves if hasattr(a, 'fcurves') else []:
        if fc.data_path.endswith('.location'):
            for kp in fc.keyframe_points:
                kp.co.y *= s_total; kp.handle_left.y *= s_total; kp.handle_right.y *= s_total
    # Blender 5 layered actions: channelbags
    for layer in getattr(a, 'layers', []):
        for strip in layer.strips:
            for cb in getattr(strip, 'channelbags', []):
                for fc in cb.fcurves:
                    if fc.data_path.endswith('.location'):
                        for kp in fc.keyframe_points:
                            kp.co.y *= s_total; kp.handle_left.y *= s_total; kp.handle_right.y *= s_total
# centre the rig on the hips (the file has it ~0.46 m off the origin) with the feet on 0, then apply the location too
h = arm.matrix_world @ arm.data.bones['mixamorig:Hips'].head_local
lo, hi = height()
arm.location = arm.location - Vector((h.x, h.y, lo))
bpy.context.view_layer.update()
bpy.ops.object.select_all(action='DESELECT')
for o in [arm] + meshes: o.select_set(True)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.transform_apply(location=True, rotation=False, scale=False)
lo, hi = height()
h = arm.matrix_world @ arm.data.bones['mixamorig:Hips'].head_local
print('SBB centred: hips xy (%.3f, %.3f)' % (h.x, h.y))
print('SBB after apply: height %.3f (feet %.3f) hips %.3f rig scale %s, keys x%.5f' % (hi - lo, lo, h.z, tuple(round(v, 3) for v in arm.matrix_world.to_scale()), s_total))
arm.data.pose_position = 'POSE'

# one skinned mesh (the suit, webbing, lenses and web-shooter props share the rig): Unreal makes one character mesh
bpy.ops.object.select_all(action='DESELECT')
for o in meshes: o.select_set(True)
bpy.context.view_layer.objects.active = next(o for o in meshes if o.name.startswith('SM_SpiderMan_Suit_Main'))
bpy.ops.object.join()
body = bpy.context.view_layer.objects.active
body.name = 'SpiderMan'
meshes = [body]
print('SBB joined into', body.name, len(body.data.vertices), 'verts,', len(body.data.materials), 'materials')

for img in bpy.data.images:
    if img.size[0] > 2048: img.scale(2048, 2048)
bpy.ops.object.select_all(action='DESELECT')
for o in [arm] + meshes: o.select_set(True)
bpy.ops.export_scene.gltf(filepath=OUT, export_format='GLB', use_selection=True, export_animations=True,
                          export_animation_mode='ACTIONS', export_force_sampling=True, export_apply=False,
                          export_image_format='JPEG', export_jpeg_quality=90)
print('SBB exported', OUT)
