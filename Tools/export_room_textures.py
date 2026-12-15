# Textures for ChoreoRoom's models (the headless glTF export can't bake materials).
import os, unreal
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "ChoreoRoom", "models")
reg = unreal.AssetRegistryHelpers.get_asset_registry()
jobs = [("/Game/Rhino/Textures", "rhino"), ("/Game/Character/Meshes/Spidey_OldSchool/Material", "spidey")]
for folder, sub in jobs:
    for ad in reg.get_assets_by_path(folder, recursive=True):
        a = ad.get_asset()
        if not isinstance(a, unreal.Texture2D): continue
        t = unreal.AssetExportTask()
        t.object = a; t.filename = os.path.join(OUT, sub, "tex", str(ad.asset_name) + ".png")
        t.automated = True; t.replace_identical = True; t.prompt = False
        os.makedirs(os.path.dirname(t.filename), exist_ok=True)
        ok = unreal.Exporter.run_asset_export_task(t)
        unreal.log("SB_TEX %s -> %s %s" % (ad.package_name, t.filename, ok))
    for ad in reg.get_assets_by_path(folder, recursive=True):
        unreal.log("SB_TEX asset %s %s" % (ad.asset_name, ad.asset_class_path.asset_name))
