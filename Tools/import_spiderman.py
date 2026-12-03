# Headless import of the converted Spider-Man glTF through Interchange (mesh, skeleton, materials, textures, clips).
# run: UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/import_spiderman.py
import os
import unreal

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Import', 'spiderman.glb')
DEST = '/Game/Characters/Spiderman'

task = unreal.AssetImportTask()
task.filename = os.path.normpath(SRC)
task.destination_path = DEST
task.automated = True
task.save = True
task.replace_existing = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

paths = list(task.imported_object_paths)
unreal.log(f'SPIDER_IMPORT imported {len(paths)} objects')
for p in paths:
    unreal.log(f'SPIDER_IMPORT   {p}')
unreal.EditorAssetLibrary.save_directory(DEST)
