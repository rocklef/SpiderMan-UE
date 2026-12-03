import bpy
print('SBB objects:')
for o in bpy.data.objects:
    extra = ''
    if o.type == 'ARMATURE': extra = 'bones=%d first=%s' % (len(o.data.bones), [b.name for b in o.data.bones][:6])
    if o.type == 'MESH': extra = 'verts=%d mats=%s mods=%s' % (len(o.data.vertices), [m.name for m in o.data.materials][:4], [m.type for m in o.modifiers])
    print('SBB  %-30s %-9s parent=%s dims=%s %s' % (o.name, o.type, o.parent.name if o.parent else '-', tuple(round(d, 2) for d in o.dimensions), extra))
print('SBB actions:')
for a in bpy.data.actions:
    print('SBB  %-40s frames=%s users=%d' % (a.name, tuple(int(f) for f in a.frame_range), a.users))
print('SBB images:', len(bpy.data.images), [i.filepath for i in bpy.data.images][:6])
print('SBB scene fps', bpy.context.scene.render.fps)
