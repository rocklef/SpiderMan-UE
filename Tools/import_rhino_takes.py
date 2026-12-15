# Rhino's own animation takes (Entry, Passive_OnStart, Shell, Shell_Fidget, Ultimate_Start) live in the source FBX but
# were never imported. Import them onto rhino_Skeleton (animations only) under /Game/Rhino/Native, then export each to
# ChoreoRoom/models/rhino/native/<take>.glb.
import os, unreal
PROJ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FBX = os.path.join(PROJ, "Import", "Rhino", "source", "rhino.fbx")
DEST = "/Game/Rhino/Native"
OUT = os.path.join(PROJ, "ChoreoRoom", "models", "rhino", "native")
reg = unreal.AssetRegistryHelpers.get_asset_registry()

skel = unreal.load_asset("/Game/Rhino/rhino_Skeleton.rhino_Skeleton")
ui = unreal.FbxImportUI()
ui.set_editor_property("import_mesh", False)
ui.set_editor_property("import_animations", True)
ui.set_editor_property("import_materials", False)
ui.set_editor_property("import_textures", False)
ui.set_editor_property("skeleton", skel)
ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
ui.set_editor_property("automated_import_should_detect_type", False)
ad = ui.get_editor_property("anim_sequence_import_data")
try: ad.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
except Exception as e: unreal.log_warning("SB_NATIVE len %s" % e)
for k, v in (("use_default_sample_rate", False), ("custom_sample_rate", 30), ("snap_to_closest_frame_boundary", True)):
    try: ad.set_editor_property(k, v)
    except Exception as e: unreal.log_warning("SB_NATIVE %s %s" % (k, e))
task = unreal.AssetImportTask()
for k, v in (("filename", FBX), ("destination_path", DEST), ("automated", True), ("save", True), ("replace_existing", True), ("options", ui)):
    task.set_editor_property(k, v)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
unreal.log("SB_NATIVE imported: %s" % list(task.get_editor_property("imported_object_paths")))

o = unreal.GLTFExportOptions()
for k, v in (("export_vertex_skin_weights", True), ("export_animation_sequences", True), ("export_preview_mesh", True),
             ("export_morph_targets", False), ("texture_image_format", unreal.GLTFTextureImageFormat.NONE)):
    try: o.set_editor_property(k, v)
    except Exception as e: unreal.log_warning("SB_NATIVE opt %s %s" % (k, e))
os.makedirs(OUT, exist_ok=True)
names = []
for a in reg.get_assets_by_path(DEST, recursive=True):
    if str(a.asset_class_path.asset_name) != "AnimSequence": continue
    name = str(a.asset_name)
    seq = a.get_asset()
    path = os.path.join(OUT, name + ".glb")
    unreal.GLTFExporter.export_to_gltf(seq, path, o, set())
    if os.path.exists(path): names.append(name)
    unreal.log("SB_NATIVE %s %d KB %.2fs" % (name, (os.path.getsize(path) if os.path.exists(path) else 0) // 1024, seq.get_play_length()))
import json
json.dump(names, open(os.path.join(OUT, "takes.json"), "w"))
unreal.log("SB_NATIVE done")
