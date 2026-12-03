# City Sample car paint takes its colour from a palette lookup ("Paint Variation" static switch, fed by MassTraffic),
# so a runtime BaseColor does nothing. Bake paint instances instead: per car / van body, children of its own carPaint
# material with the switch off and BaseColor set -> /Game/CityLife/VehiclePaint/MI_<key>_<n>. CityLife.cpp picks them
# up by name; the colour lists here and there must match (index n).
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/make_vehicle_paints.py
import unreal
MEL = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
DST = '/Game/CityLife/VehiclePaint'
CAR = [0xf2f2f0, 0x1a1a1c, 0x8d9196, 0x1f2d4a, 0x6e1a1a, 0x2f4a3a]
VAN = [0xf2f2f0, 0xd6d6d2, 0xb5b8bc, 0x2b2d30, 0x1f2d4a, 0x9a2420]
TYPES = [('vehicle02_Car', 'vehCar_vehicle02', CAR), ('vehicle03_Car', 'vehCar_vehicle03', CAR), ('vehicle05_Car', 'vehCar_vehicle05', CAR),
         ('vehicle06_Car', 'vehCar_vehicle06', CAR), ('vehicle07_Car', 'vehCar_vehicle07', CAR),
         ('vehicle01_Van', 'vehVan_vehicle01', VAN), ('vehicle09_Van', 'vehVan_vehicle09', VAN)]

def lin(c):
    return unreal.LinearColor(*(pow(((c >> s) & 255) / 255.0, 2.2) for s in (16, 8, 0)), 1.0)

for folder, key, pal in TYPES:
    body = unreal.load_asset('/Game/CitySampleVehicles/%s/Mesh/SM_%s_No_Wheel' % (folder, key))
    paint = [m.get_editor_property('material_interface') for m in body.get_editor_property('static_materials')
             if 'carPaint' in str(m.get_editor_property('material_slot_name'))][0]
    for n, c in enumerate(pal):
        name = 'MI_%s_%d' % (key, n)
        path = '%s/%s' % (DST, name)
        mi = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else \
            at.create_asset(name, DST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(mi, paint)
        MEL.set_material_instance_static_switch_parameter_value(mi, 'Paint Variation', False)
        MEL.set_material_instance_vector_parameter_value(mi, 'BaseColor', lin(c))
        MEL.update_material_instance(mi)
        unreal.EditorAssetLibrary.save_loaded_asset(mi)
    unreal.log_warning('SB_PAINT %s: %d paints from %s' % (key, len(pal), paint.get_name()))
