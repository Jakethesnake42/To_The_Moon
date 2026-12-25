# Import the reward loop R2 Wish Book panel textures (build_wishbook_ui.py) into /Game/UI/WishBook.
# Headless (editor closed):
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Art/UI/WishBook/import_wishbook_ui.py" -unattended -nop4 -nosplash
# In the editor:  py "C:/Users/Mulli/Projects/To_the_Moon/Art/UI/WishBook/import_wishbook_ui.py"
# Settings as the V5 HUD art (drawn 1:1 on the canvas): sRGB, UserInterface2D (TC_EditorIcon), no mips, UI group, never
# streamed, clamped. Writes Art/UI/WishBook/import_report_WishBookUI.txt.
import os
import unreal

ROOT = 'C:/Users/Mulli/Projects/To_the_Moon/Art/UI/WishBook'
DST = '/Game/UI/WishBook'
TEX = ['T_WB_Spread', 'T_WB_Tab', 'T_WB_Item_LavaLamp', 'T_WB_Item_Bobblehead', 'T_WB_PriceFlash', 'T_WB_Coupon',
       'T_WB_Stamp_Sold', 'T_WB_Banner_Soon', 'T_WB_Stamp_CreditHold', 'T_WB_Slip',
       'T_WB_PriceFlash_Grey', 'T_WB_BankTag', 'T_WB_BankTag_Debt']          # Review 1 W4/W5

log = []
tasks = []
for n in TEX:
    src = f'{ROOT}/{n}.png'
    if not os.path.isfile(src):
        log.append(f'MISSING PNG {src} (run Art/UI/WishBook/build_wishbook_ui.py)')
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
for n in TEX:
    tex = unreal.load_asset(f'{DST}/{n}')
    if not isinstance(tex, unreal.Texture2D):
        log.append(f'MISSING texture {DST}/{n}')
        continue
    tex.set_editor_property('srgb', True)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property('never_stream', True)
    tex.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    ok = unreal.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False)
    log.append(f'{n}: {tex.blueprint_get_size_x()} x {tex.blueprint_get_size_y()}, sRGB {tex.get_editor_property("srgb")}, '
               f'{tex.get_editor_property("compression_settings")}, no mips, saved {ok}')
out = '\n'.join(log)
unreal.log_warning('Wish Book UI import:\n' + out)
with open(f'{ROOT}/import_report_WishBookUI.txt', 'w') as f:
    f.write(out + '\n')
