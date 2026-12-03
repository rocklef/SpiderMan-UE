# Rebuild M_Prop only (import_citylife.prop_material) and re-point every browser prop mesh at it.
import os, sys
import unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import import_citylife as m
mat = m.prop_material()
n = 0
for a in m.reg.get_assets_by_path(m.PROPS, recursive=True):
    if a.asset_class_path.asset_name == 'StaticMesh':
        sm = a.get_asset(); sm.set_material(0, mat); m.eal.save_loaded_asset(sm); n += 1
m.log('M_Prop rebuilt, %d meshes' % n)
