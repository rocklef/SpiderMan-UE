# Exports the game's real Rhino and Spider-Man (mesh + the clips the fight room uses) to GLB for ChoreoRoom.
# Run headless:  UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=<this> -EnablePlugins=GLTFExporter -unattended -nosplash
import os
import unreal

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "ChoreoRoom", "models")

RHINO_MESH = "/Game/Rhino/rhino"
RHINO_CLIPS = ["Idle_Loop", "Walk_Loop", "Jog_Fwd_Loop", "Sprint_Loop", "Punch_Jab", "Punch_Cross", "Punch_Enter", "Sword_Attack",
               "PickUp_Table", "Push_Loop", "Hit_Chest", "Hit_Head", "Death01", "Fixing_Kneeling", "Jump_Start", "Jump_Loop",
               "Jump_Land", "Crouch_Idle_Loop", "Spell_Simple_Shoot", "Roll"]
SPIDEY_MESH = "/Game/Character/Meshes/Spidey_OldSchool/OldSchool"
A = "/Game/Character/Animation/"
SPIDEY_CLIPS = {   # room name: [candidates]
    "idle": ["Locomotion/Idle/Ground_Idle"], "run": ["Locomotion/Running", "Unsorted/Running1"],
    "air": ["Unsorted/Falling_Idle"], "swing": ["WebSwinging/Swings/Straight/3_2"], "swingEnd": ["WebSwinging/Swings/Straight/EndSwing"],
    "zip": ["Zip_To/FlyPose_Straight"], "pull": ["Zip_To/M_ZipPull", "Zip_To/M_ZipPull_F", "Zip_To/M_AirZipPull"],
    "perch": ["Locomotion/Idle/Perch_F"], "roll": ["Unsorted/SmallRoll"], "flip": ["Unsorted/FrontRollFlip1"],
    "combo1": ["WebSwinging/Swings/RightFoot/3_2_R"], "combo2": ["WebSwinging/Swings/LeftFoot/3_2_L"],
    "combo3": ["Unsorted/Running_Forward_Flip__1_"], "combo4": ["Unsorted/NewCrazyFlip"], "kick": ["WebSwinging/Swings/RightFoot/4_3_R"],
    "land": ["Land/LAnd_F"], "flail": ["Unsorted/MyFlail1"], "jump": ["Unsorted/Jump__3_", "Unsorted/Running_Jump"],
    "webshot": ["CustomNotify/Zip_To/ZT_ShootWebs"], "crouch": ["Unsorted/Crouching_Idle"],
}

def find_asset(path):
    name = path.rsplit("/", 1)[-1]
    a = unreal.load_asset(path + "." + name)
    return a

def options(mesh):
    o = unreal.GLTFExportOptions()
    def tryset(k, v):
        try: o.set_editor_property(k, v)
        except Exception as e: unreal.log_warning("SB_EXPORT option %s: %s" % (k, e))
    tryset("export_vertex_skin_weights", True)
    tryset("export_animation_sequences", True)
    tryset("export_level_sequences", False)
    tryset("export_morph_targets", False)
    if mesh:
        tryset("texture_image_format", unreal.GLTFTextureImageFormat.JPEG)
        tryset("texture_image_quality", 85)
    else:   # clip files: skeleton + animation, no textures
        tryset("texture_image_format", unreal.GLTFTextureImageFormat.NONE)
        tryset("bake_material_inputs", unreal.GLTFMaterialBakeMode.DISABLED)
        tryset("export_unlit_materials", False)
    return o

def export(obj, path, mesh):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    res = unreal.GLTFExporter.export_to_gltf(obj, path, options(mesh), set())
    ok = res[0] if isinstance(res, tuple) else res
    size = os.path.getsize(path) if os.path.exists(path) else 0
    unreal.log("SB_EXPORT %s -> %s ok=%s %d KB" % (obj.get_path_name(), path, ok, size // 1024))

unreal.log("SB_EXPORT options: " + ", ".join(p for p in dir(unreal.GLTFExportOptions()) if not p.startswith("_"))[:3000])
if not os.path.exists(os.path.join(OUT, "rhino", "rhino.glb")): export(find_asset(RHINO_MESH), os.path.join(OUT, "rhino", "rhino.glb"), True)
for c in RHINO_CLIPS:
    a = find_asset("/Game/Rhino/Anims/RA_" + c)
    if a and not os.path.exists(os.path.join(OUT, "rhino", c + ".glb")): export(a, os.path.join(OUT, "rhino", c + ".glb"), False)
    else: unreal.log_warning("SB_EXPORT missing rhino clip " + c)
export(find_asset(SPIDEY_MESH), os.path.join(OUT, "spidey", "spidey.glb"), True)
for key, cands in SPIDEY_CLIPS.items():
    done = False
    for c in cands:
        a = find_asset(A + c)
        if isinstance(a, unreal.AnimSequence):
            export(a, os.path.join(OUT, "spidey", key + ".glb"), False); done = True; break
    if not done: unreal.log_warning("SB_EXPORT missing spidey clip %s %s" % (key, cands))
unreal.log("SB_EXPORT done")
