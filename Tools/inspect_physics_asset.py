# Lists the bodies (bone, shape counts) and constraints in Spider-Man's physics asset.
# run: UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/inspect_physics_asset.py
import unreal

PA = '/Game/Characters/Spiderman/spiderman/SkeletalMeshes/SpiderMan_PhysicsAsset'
pa = unreal.load_asset(PA)
mesh = unreal.load_asset('/Game/Characters/Spiderman/spiderman/SkeletalMeshes/SpiderMan')
unreal.log('SB_PA mesh physics asset = %s' % mesh.get_editor_property('physics_asset'))
bodies = pa.get_editor_property('skeletal_body_setups')
unreal.log('SB_PA bodies %d' % len(bodies))
for b in bodies:
    geo = b.get_editor_property('agg_geom')
    unreal.log('SB_PA body %s sph=%d box=%d capsule=%d convex=%d' % (
        b.get_editor_property('bone_name'), len(geo.get_editor_property('sphere_elems')),
        len(geo.get_editor_property('box_elems')), len(geo.get_editor_property('sphyl_elems')),
        len(geo.get_editor_property('convex_elems'))))
cons = pa.get_editor_property('constraint_setup')
unreal.log('SB_PA constraints %d' % len(cons))
