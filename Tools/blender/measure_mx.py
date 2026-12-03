import bpy
from mathutils import Vector
dg = bpy.context.evaluated_depsgraph_get()
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
arm.data.pose_position = 'REST'; bpy.context.view_layer.update(); dg = bpy.context.evaluated_depsgraph_get()
lo, hi = Vector((9e9,)*3), Vector((-9e9,)*3)
for o in bpy.data.objects:
    if o.type == 'MESH' and o.parent == arm:
        e = o.evaluated_get(dg)
        for c in e.bound_box:
            w = e.matrix_world @ Vector(c); lo = Vector(map(min, lo, w)); hi = Vector(map(max, hi, w))
print('SBB rest world bbox lo', tuple(round(v,3) for v in lo), 'hi', tuple(round(v,3) for v in hi))
h = arm.matrix_world @ arm.data.bones['mixamorig:Hips'].head_local
print('SBB hips rest world', tuple(round(v,3) for v in h), 'arm loc', tuple(round(v,3) for v in arm.location), 'rot', tuple(round(v,3) for v in arm.rotation_euler))
