# Import the stage 17 V5 vitals HUD textures (build_vitals_hud.py) into /Game/UI/HUD.
# Headless (editor closed):
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Art/UI/HUD/import_vitals_hud.py" -unattended -nop4 -nosplash
# In the editor:  py "C:/Users/Mulli/Projects/To_the_Moon/Art/UI/HUD/import_vitals_hud.py"
# Settings: HUD art drawn at 1:1 on the canvas: sRGB, UserInterface2D (TC_EditorIcon), no mips, UI group, never streamed.
# T_UI_StampGrunge is a mask: linear, Grayscale, no mips. Writes Art/UI/HUD/import_report_VitalsHUD.txt.
import os
import unreal

ROOT = 'C:/Users/Mulli/Projects/To_the_Moon/Art/UI'
DST = '/Game/UI/HUD'
HUD = ['T_HUD_Edge_Frost', 'T_HUD_Edge_Tunnel', 'T_HUD_Edge_Pulse', 'T_HUD_StandBy', 'T_HUD_GBadge',
       'T_HUD_CondolenceCard', 'T_HUD_MemoCard', 'T_HUD_HeckleDiamond', 'T_UI_StampGrunge']
ICONS = ['T_Icon_Vital_Air', 'T_Icon_Vital_Cold', 'T_Icon_Vital_Hurt', 'T_Icon_Halo', 'T_Icon_Warn', 'T_Icon_Check']
MASKS = {'T_UI_StampGrunge'}

log = []
tasks = []
for n in HUD + ICONS:
    src = f'{ROOT}/HUD/{n}.png' if n in HUD else f'{ROOT}/Icons/{n}.png'
    if not os.path.isfile(src):
        log.append(f'MISSING PNG {src} (run Art/UI/HUD/build_vitals_hud.py)')
        continue
    t = unreal.AssetImportTask()
    t.filename = src
    t.destination_path = DST
    t.destination_name = n
    t.replace_existing = True
    t.automated = True
    t.save = False
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for n in HUD + ICONS:
    tex = unreal.load_asset(f'{DST}/{n}')
    if not isinstance(tex, unreal.Texture2D):
        log.append(f'MISSING texture {DST}/{n}')
        continue
    mask = n in MASKS
    tex.set_editor_property('srgb', not mask)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_GRAYSCALE if mask
                            else unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property('never_stream', True)
    if mask:
        tex.set_editor_property('address_x', unreal.TextureAddress.TA_WRAP)
        tex.set_editor_property('address_y', unreal.TextureAddress.TA_WRAP)
    else:
        tex.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
        tex.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    ok = unreal.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False)
    log.append(f'{n}: {tex.blueprint_get_size_x()} x {tex.blueprint_get_size_y()}, sRGB {tex.get_editor_property("srgb")}, '
               f'{tex.get_editor_property("compression_settings")}, no mips, saved {ok}')
out = '\n'.join(log)
unreal.log_warning('Vitals HUD import:\n' + out)
with open(f'{ROOT}/HUD/import_report_VitalsHUD.txt', 'w') as f:
    f.write(out + '\n')
