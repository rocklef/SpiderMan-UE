# Exports retargeted traversal clips (on the suit's skeleton) as glTF for the Blender rig: the rig itself came from a glTF of
# this skeleton, so glTF keeps the bone conventions identical and the animation applies 1:1 (FBX round trips change axes).
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/traversal/export_gltf.py
import os
import unreal

BASE = '/Game/Characters/MX/Traversal/Animation'
OUT = r'C:/Users/ASUS/spiderbench-ue/Import/traversal_gltf'
CLIPS = [
    'WebSwinging/Transition/ToSwing/RightHand_Transition',
    'WebSwinging/Swings/Straight/2_2', 'WebSwinging/Swings/Straight/3_2', 'WebSwinging/Swings/Straight/4_2',
    'WebSwinging/Swings/Straight/5_2', 'WebSwinging/Swings/Straight/6_2', 'WebSwinging/Swings/Straight/7_2',
    'WebSwinging/Swings/RightHandSpin/3_1_R', 'WebSwinging/Swings/RightHandSpin/3_4_R',
    'WebSwinging/Swings/WebPullSwing/WebPullSwing_R',
    'WebSwinging/Transition/FromSwing/ApexTwist/Final/ApexTwist_R_F',
    'WebSwinging/Transition/FromSwing/FlipToApex/BackflipToApex',
    'WebSwinging/Transition/FromSwing/ForwardRollFlip/Final/CrazyFlip_F_R',
    'AirTime/SkyDivePose_F', 'AirTime/StraightDive', 'AirTime/ShallowDive',
    'Zip_To/ZipStart', 'Zip_To/LandInPerch', 'Land/LAnd_F',
]
os.makedirs(OUT, exist_ok=True)
opts = unreal.GLTFExportOptions()
for rel in CLIPS:
    seq = unreal.load_asset('%s/%s' % (BASE, rel))
    if not seq:
        unreal.log_warning('SB_TRG missing ' + rel)
        continue
    path = os.path.join(OUT, rel.replace('/', '__') + '.glb')
    ok = unreal.GLTFExporter.export_to_gltf(seq, path, opts, set())
    unreal.log_warning('SB_TRG %s %s' % ('ok' if ok else 'FAIL', rel))
