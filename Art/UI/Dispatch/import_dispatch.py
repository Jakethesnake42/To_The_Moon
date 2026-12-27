# S3, the Gibby Dispatch Console: the whole import in one commandlet run (Docs/Art/Brief_DispatchConsole.md section 7,
# rows 1-3). In order:
#   1. T_Dispatch_CardBase.png (build_dispatch_cards.py) -> /Game/Art/FirstPlayable/Textures/Dispatch: sRGB,
#      UserInterface2D (TC_EditorIcon), no mips (720 x 800 is not a power of two), UI group, never streamed, clamped.
#   2. M_DispatchCard (make_dispatch_card_material.py) in /Game/Art/FirstPlayable/Materials, default texture = step 1.
#   3. Font_Dispatch_Header (import_dispatch_font.py) in /Game/Art/FirstPlayable/Fonts: the cards' offline bold header
#      font, Roboto Bold at 110 px per em (Review 2 follow-up).
#   4. Art/FirstPlayable/import_to_unreal.py --set Dispatch: the 14 meshes (FBX from build_dispatch.py, the card face's
#      slot gets M_DispatchCard, the lit lamp MI_Palette_Lamp, the rest MI_Palette) and the 3 sounds (import_sfx.py).
#      Review 2 re-import: SM_Dispatch_Console (key wells 13 deep), SM_Dispatch_CardBack (the orange G disc); the
#      rest re-import unchanged. Existing assets are replaced in place (same paths, the placed console keeps them).
# Headless (editor closed, or none of these assets open):
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Art/UI/Dispatch/import_dispatch.py" -unattended -nop4 -nosplash
# In the editor:  py "C:/Users/Mulli/Projects/To_the_Moon/Art/UI/Dispatch/import_dispatch.py"
# Reports: Art/UI/Dispatch/import_report_Dispatch_Card.txt (steps 1-3) and Art/FirstPlayable/import_report_Dispatch.txt (4).
import os
import sys
import unreal

PROJECT = 'C:/Users/Mulli/Projects/To_the_Moon'
HERE = PROJECT + '/Art/UI/Dispatch'
TEX_DST = '/Game/Art/FirstPlayable/Textures/Dispatch'
TEX = 'T_Dispatch_CardBase'
log = []

# ---------------------------------------------------------------- 1. the card base texture
src = f'{HERE}/{TEX}.png'
if not os.path.isfile(src):
    log.append(f'MISSING PNG {src} (run Art/UI/Dispatch/build_dispatch_cards.py)')
else:
    t = unreal.AssetImportTask()
    t.filename = src
    t.destination_path = TEX_DST
    t.destination_name = TEX
    t.replace_existing = True
    t.automated = True
    t.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
tex = unreal.load_asset(f'{TEX_DST}/{TEX}')
if isinstance(tex, unreal.Texture2D):
    tex.set_editor_property('srgb', True)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property('never_stream', True)
    tex.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    ok = unreal.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False)
    log.append(f'{TEX}: {tex.blueprint_get_size_x()} x {tex.blueprint_get_size_y()}, sRGB {tex.get_editor_property("srgb")}, '
               f'{tex.get_editor_property("compression_settings")}, no mips, saved {ok}')
else:
    log.append(f'MISSING texture {TEX_DST}/{TEX}')

# ---------------------------------------------------------------- 2. M_DispatchCard
_mp = f'{HERE}/make_dispatch_card_material.py'
_mg = {'__name__': 'dispatch_card_lib', '__file__': _mp}
exec(compile(open(_mp, encoding='utf-8').read(), _mp, 'exec'), _mg)
_mg['build_dispatch_card'](log)

# ---------------------------------------------------------------- 3. the header font
_fp = f'{HERE}/import_dispatch_font.py'
_fg = {'__name__': 'dispatch_font_lib', '__file__': _fp}
exec(compile(open(_fp, encoding='utf-8').read(), _fp, 'exec'), _fg)
try:
    _fg['build_dispatch_font'](log)
except Exception as e:                                # the font must not stop the meshes and sounds
    log.append(f'FONT FAILED with {type(e).__name__}: {e}')

out = '\n'.join(log)
unreal.log_warning('Dispatch card import:\n' + out)
with open(f'{HERE}/import_report_Dispatch_Card.txt', 'w') as f:
    f.write(out + '\n')

# ---------------------------------------------------------------- 4. the meshes and sounds (the kit importer's set)
_ip = PROJECT + '/Art/FirstPlayable/import_to_unreal.py'
_argv = sys.argv
sys.argv = [_ip, '--set', 'Dispatch']
try:
    exec(compile(open(_ip, encoding='utf-8').read(), _ip, 'exec'), {'__name__': '__main__', '__file__': _ip})
finally:
    sys.argv = _argv
