# ChoreoRoom assets, part 2: every Spider-Man traversal clip, and the City Sample cars the game's traffic uses.
# UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=<this> -EnablePlugins=GLTFExporter -AllowCommandletRendering -unattended -nosplash
import os, json, unreal
ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "ChoreoRoom", "models")
reg = unreal.AssetRegistryHelpers.get_asset_registry()

def opts(textures):
    o = unreal.GLTFExportOptions()
    for k, v in (("export_vertex_skin_weights", True), ("export_animation_sequences", True), ("export_level_sequences", False),
                 ("export_morph_targets", False), ("export_preview_mesh", False)):
        try: o.set_editor_property(k, v)
        except Exception as e: unreal.log_warning("SB_ASSETS opt %s %s" % (k, e))
    o.set_editor_property("texture_image_format", unreal.GLTFTextureImageFormat.JPEG if textures else unreal.GLTFTextureImageFormat.NONE)
    if not textures:
        try: o.set_editor_property("bake_material_inputs", unreal.GLTFMaterialBakeMode.DISABLED)
        except Exception: pass
    return o

def export(obj, path, textures):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    unreal.GLTFExporter.export_to_gltf(obj, path, opts(textures), set())
    return os.path.getsize(path) if os.path.exists(path) else 0

# 1. every Spider-Man clip (additive layers and aim offsets are poses for blending, not moves: skipped)
base = "/Game/Character/Animation"
manifest = []
for ad in reg.get_assets_by_path(base, recursive=True):
    if str(ad.asset_class_path.asset_name) != "AnimSequence": continue
    rel = str(ad.package_name)[len(base) + 1:]
    if rel.startswith("Additive/") or "/AO/" in rel or "Additive" in rel: continue
    a = ad.get_asset()
    try:
        if a.get_editor_property("additive_anim_type") != unreal.AdditiveAnimationType.AAT_NONE: continue
    except Exception: pass
    key = rel.replace("/", "__")
    size = export(a, os.path.join(ROOT, "spidey", "clips", key + ".glb"), False)
    if size: manifest.append({"key": key, "path": rel, "len": round(a.get_editor_property("sequence_length") if hasattr(a, "sequence_length") else 0, 3)})
json.dump(manifest, open(os.path.join(ROOT, "spidey", "clips", "clips.json"), "w"), indent=0)
unreal.log("SB_ASSETS spidey clips %d" % len(manifest))

# 2. the cars: body without wheels, the four wheels and the glass (all modelled in car space)
cars = []
for folder in ["vehicle02_Car", "vehicle03_Car", "vehicle05_Car", "vehicle06_Car", "vehicle07_Car", "vehicle12_Car", "vehicle13_Car", "vehicle01_Van", "vehicle09_Van"]:
    kind = "vehVan" if folder.endswith("Van") else "vehCar"
    tag = "%s_%s" % (kind, folder.split("_")[0])
    parts = {"body": "SM_%s_No_Wheel" % tag, "glass": "SM_All_Trans_%s" % tag,
             "wFL": "SM_Wheel_Front_L_%s" % tag, "wFR": "SM_Wheel_Front_R_%s" % tag, "wRL": "SM_Wheel_Rear_L_%s" % tag, "wRR": "SM_Wheel_Rear_R_%s" % tag}
    done = {}
    for part, name in parts.items():
        p = "/Game/CitySampleVehicles/%s/Mesh/%s.%s" % (folder, name, name)
        sm = unreal.load_asset(p)
        if not sm: unreal.log_warning("SB_ASSETS missing " + p); continue
        size = export(sm, os.path.join(ROOT, "cars", folder, part + ".glb"), True)
        if size: done[part] = part + ".glb"
        unreal.log("SB_ASSETS %s %s %d KB" % (folder, part, size // 1024))
    cars.append({"folder": folder, "van": folder.endswith("Van"), "parts": done})
json.dump(cars, open(os.path.join(ROOT, "cars", "cars.json"), "w"), indent=1)
unreal.log("SB_ASSETS done")
