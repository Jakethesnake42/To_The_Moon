"""Read-only: exports the passenger mannequin SKM_Manny_Simple (reference pose) to an FBX for build_stage8.py's previews.
Saves no asset. The FBX is Epic template content: write it outside git (default: <build out>/Source/Manny_Simple.fbx).

A skeletal mesh export in a commandlet asserts (SkinnedMeshComponent.cpp, MeshObject) without -AllowCommandletRendering:
  "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
    "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
    -script="C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/export_manny_fbx.py <out.fbx>" ^
    -unattended -nop4 -nosplash -AllowCommandletRendering
"""
import sys

import unreal

args = [a for a in sys.argv[1:] if not a.startswith('-')]
OUT = args[0] if args else 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Manny_Simple.fbx'
sk = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
t = unreal.AssetExportTask()
t.object = sk
t.filename = OUT
t.automated = True
t.replace_identical = True
t.prompt = False
opt = unreal.FbxExportOption()
opt.set_editor_property('collision', False)
opt.set_editor_property('level_of_detail', False)
t.options = opt
ok = unreal.Exporter.run_asset_export_task(t)
unreal.log_warning(f'[export_manny_fbx] ok {ok} -> {OUT}')
