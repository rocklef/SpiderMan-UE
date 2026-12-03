# Exports the key retargeted traversal clips (on the suit's Mixamo skeleton) as FBX to Import/traversal for the Blender
# review (Tools/blender/traversal_review.py).
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/traversal/export_fbx.py
import os
import unreal

BASE = '/Game/Characters/MX/Traversal/Animation'
OUT = r'C:/Users/ASUS/spiderbench-ue/Import/traversal'
CLIPS = [
    'WebSwinging/Transition/ToSwing/RightHand_Transition',
    'WebSwinging/Swings/Straight/3_2', 'WebSwinging/Swings/Straight/5_2', 'WebSwinging/Swings/Straight/7_2',
    'WebSwinging/Swings/RightHandSpin/3_1_R', 'WebSwinging/Swings/RightHandSpin/3_4_R',
    'WebSwinging/Swings/WebPullSwing/WebPullSwing_R',
    'WebSwinging/Transition/FromSwing/ApexTwist/Final/ApexTwist_R_F',
    'WebSwinging/Transition/FromSwing/FlipToApex/FlipToApex_0',
    'WebSwinging/Transition/FromSwing/FlipToApex/BackflipToApex',
    'WebSwinging/Transition/FromSwing/ForwardRollFlip/Final/CrazyFlip_F_R',
    'WebSwinging/Transition/FromSwing/CristoElRedentor/CristoElRedentor',
    'AirTime/SkyDivePose_F', 'AirTime/StraightDive', 'AirTime/ShallowDive',
    'Zip_To/ZipStart', 'Zip_To/M_ZipPull_F', 'Zip_To/LandInPerch',
    'Land/LAnd_F',
]
os.makedirs(OUT, exist_ok=True)
for rel in CLIPS:
    path = '%s/%s' % (BASE, rel)
    seq = unreal.load_asset(path)
    if not seq:
        unreal.log_warning('SB_TRX missing ' + path)
        continue
    t = unreal.AssetExportTask()
    t.object = seq
    t.filename = os.path.join(OUT, rel.replace('/', '__') + '.fbx')
    t.automated = True
    t.prompt = False
    t.replace_identical = True
    t.exporter = unreal.AnimSequenceExporterFBX()
    opt = unreal.FbxExportOption()
    opt.set_editor_property('export_morph_targets', False)
    t.options = opt
    ok = unreal.Exporter.run_asset_export_task(t)
    unreal.log_warning('SB_TRX %s %s %.2fs' % ('ok' if ok else 'FAIL', rel, seq.get_play_length()))
