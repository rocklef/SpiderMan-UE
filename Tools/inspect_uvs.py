# Prints a few raw UV values of an imported facade mesh (checks whether the import flipped V).
import unreal
reg = unreal.AssetRegistryHelpers.get_asset_registry()
a = [x for x in reg.get_assets_by_path('/Game/City/facade', recursive=True) if x.asset_class_path.asset_name == 'StaticMesh'][0]
sm = a.get_asset()
md = sm.get_static_mesh_description(0)
n = md.get_vertex_instance_count()
for vi in range(0, min(n, 4000), 997):
    vid = unreal.VertexInstanceID(vi)
    uvs = ['(%.3f,%.3f)' % tuple(md.get_vertex_instance_uv(vid, k).to_tuple()) for k in range(8)]
    unreal.log_warning('SB_UV %s %d %s' % (a.asset_name, vi, ' '.join(uvs)))
