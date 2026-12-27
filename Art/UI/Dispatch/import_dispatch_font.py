# S3, the Gibby Dispatch Console: the card header font (Review 2 follow-up). An OFFLINE-cached UFont (glyphs baked to
# texture pages at import, so UCanvas::DrawText on the card render targets draws crisp headers instead of the engine's
# small Large font scaled up). Run by import_dispatch.py (step 3); it can also run alone:
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Art/UI/Dispatch/import_dispatch_font.py" -unattended -nop4 -nosplash
#
# The face: Roboto Bold from the engine (Engine/Content/Slate/Fonts/Roboto-Bold.ttf). Licence: Apache License 2.0,
# "Font data copyright Google 2012" (Engine/Source/ThirdParty/Licenses/ROBOTO_License.txt). We may ship it: Apache 2.0
# allows redistribution in a packaged game; ship a copy of the licence text with the game's third-party notices.
# To swap to the brand face later (Righteous or Nunito, SIL OFL, in Art/UI/Fonts/), change FONT_FILE and FAMILY only.
#
# How: UTrueTypeFontFactory (the editor's offline font importer) looks fonts up by family name through Windows GDI
# (CreateFontW, then GetFontData into FreeType; TTFontImport.cpp). Roboto is not installed on this PC, so the file is
# registered for THIS PROCESS ONLY with AddFontResourceExW(FR_PRIVATE): no system change, gone when the process ends.
# Before importing, the script asks GDI which face it really got (GetTextFaceW); if it is not FAMILY it stops, so the
# importer can never quietly bake Arial instead.
#
# Size: Height 110 = 110 px per em (the importer renders at 72 dpi, 1 pt = 1 px). Roboto Bold's caps are then 78 px
# tall and a line about 130 px: the card header's cap is 4.2 cm = 84 px on the 20 px/cm card, so the header draws at
# about 1.08x, the other rows (cap 1.8-2.4 cm) below 1x. Characters: only what the cards print, plus A-Z, a-z, 0-9 and
# basic punctuation (CHARS below), on 1024 x 1024 pages.
import ctypes
import os
import unreal

FONT_FILE = 'C:/Program Files/Epic Games/UE_5.8/Engine/Content/Slate/Fonts/Roboto-Bold.ttf'
LICENCE = 'C:/Program Files/Epic Games/UE_5.8/Engine/Source/ThirdParty/Licenses/ROBOTO_License.txt'
FAMILY, BOLD = 'Roboto', True
HEIGHT = 110
FONT_DST = '/Game/Art/FirstPlayable/Fonts'
FONT_NAME = 'Font_Dispatch_Header'
CHARS = ('ABCDEFGHIJKLMNOPQRSTUVWXYZ' 'abcdefghijklmnopqrstuvwxyz' '0123456789'
         ' .,:;!?\'"-+/()&%#*@$_=' '\u00b7')     # the middle dot: GIBBY DISPATCH . SUBJECT TO CHANGE ...
FR_PRIVATE = 0x10


def _gdi_face(family, bold, height):
    """The face GDI really selects for (family, bold): what the font importer will get."""
    gdi, user = ctypes.windll.gdi32, ctypes.windll.user32
    gdi.CreateFontW.restype = ctypes.c_void_p
    gdi.CreateCompatibleDC.restype = ctypes.c_void_p
    user.GetDC.restype = ctypes.c_void_p
    gdi.SelectObject.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
    gdi.GetTextFaceW.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_wchar_p]
    gdi.DeleteDC.argtypes = [ctypes.c_void_p]
    gdi.DeleteObject.argtypes = [ctypes.c_void_p]
    user.ReleaseDC.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
    hf = gdi.CreateFontW(-height, 0, 0, 0, 700 if bold else 400, 0, 0, 0, 1, 0, 0, 4, 2, family)  # DEFAULT_CHARSET,
    sdc = user.GetDC(None)                                                                         # ANTIALIASED, VARIABLE
    dc = gdi.CreateCompatibleDC(sdc)
    gdi.SelectObject(dc, hf)
    buf = ctypes.create_unicode_buffer(64)
    gdi.GetTextFaceW(dc, 64, buf)
    gdi.DeleteDC(dc)
    user.ReleaseDC(None, sdc)
    gdi.DeleteObject(hf)
    return buf.value


def build_dispatch_font(log):
    if not os.path.isfile(FONT_FILE):
        log.append(f'FONT MISSING {FONT_FILE}')
        return None
    log.append(f'font file {FONT_FILE}; licence {LICENCE} ({"found" if os.path.isfile(LICENCE) else "MISSING"}): '
               f'Apache License 2.0, font data copyright Google 2012')
    n = ctypes.windll.gdi32.AddFontResourceExW(ctypes.c_wchar_p(FONT_FILE), FR_PRIVATE, None)
    face = _gdi_face(FAMILY, BOLD, HEIGHT)
    log.append(f'GDI private font added: {n} face(s); GDI selects "{face}" for {FAMILY} {"Bold" if BOLD else ""}')
    if face.lower() != FAMILY.lower():
        log.append(f'FONT STOP: GDI gave "{face}", not "{FAMILY}": nothing imported')
        return None

    unreal.EditorAssetLibrary.make_directory(FONT_DST)
    path = f'{FONT_DST}/{FONT_NAME}'
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)     # re-run: build it fresh (an offline font has no source file)
    fac = unreal.TrueTypeFontFactory()
    opts = fac.get_editor_property('import_options')
    d = opts.get_editor_property('data')
    must = {'font_name', 'height', 'enable_bold', 'chars', 'enable_antialiasing'}
    for k, v in (('font_name', FAMILY), ('height', float(HEIGHT)), ('enable_antialiasing', True), ('enable_bold', BOLD),
                 ('enable_italic', False), ('enable_underline', False), ('alpha_only', False),
                 ('chars', CHARS), ('unicode_range', ''), ('chars_file_path', ''), ('create_printable_only', False),
                 ('include_ascii_range', False), ('enable_drop_shadow', False), ('enable_legacy_mode', False),
                 ('use_distance_field_alpha', False), ('texture_page_width', 1024), ('texture_page_max_height', 1024),
                 ('x_padding', 2), ('y_padding', 2), ('kerning', 0),
                 ('foreground_color', unreal.LinearColor(1.0, 1.0, 1.0, 1.0))):
        try:
            d.set_editor_property(k, v)
        except Exception as e:                        # a name the Python layer spells differently: say so
            log.append(f'FONT OPTION {k} not set: {e}')
            if k in must:
                log.append('FONT STOP: a required option failed: nothing imported')
                return None
    opts.set_editor_property('data', d)
    fac.set_editor_property('import_options', opts)
    font = unreal.AssetToolsHelpers.get_asset_tools().create_asset(FONT_NAME, FONT_DST, unreal.Font, fac)
    if not isinstance(font, unreal.Font):
        log.append(f'FONT FAILED: the factory returned {font}')
        return None
    try:
        font.set_editor_property('font_cache_type', unreal.FontCacheType.OFFLINE)   # the factory's font is offline already
    except Exception as e:
        log.append(f'font_cache_type not set: {e}')
    ch = list(font.get_editor_property('characters'))
    try:
        used = [c for c in ch if c.get_editor_property('u_size') > 0]
        vmax = max([c.get_editor_property('v_size') for c in ch] or [0])
        pages = 1 + max([c.get_editor_property('texture_index') for c in ch] or [0])
        bottom = max([c.get_editor_property('start_v') + c.get_editor_property('v_size') for c in ch] or [0])
    except Exception as e:
        log.append(f'glyph table not read: {e}')
        used, vmax, pages, bottom = ch, -1, -1, -1
    ok = unreal.EditorAssetLibrary.save_loaded_asset(font, only_if_is_dirty=False)
    log.append(f'{path}: offline ({font.get_editor_property("font_cache_type")}), {FAMILY} {"Bold" if BOLD else ""} '
               f'height {HEIGHT}, {len(ch)} character slots, {len(used)} with glyphs (asked {len(CHARS)}), max char '
               f'height {vmax} px, {pages} texture page(s) 1024 wide, lowest glyph row ends at {bottom}, saved {ok}')
    if len(used) < len(CHARS) - 1:                 # the space has no pixels of its own
        log.append(f'FONT WARNING: {len(CHARS) - 1 - len(used)} characters came out empty')
    return font


if __name__ == '__main__':
    _log = []
    build_dispatch_font(_log)
    _out = '\n'.join(_log)
    unreal.log_warning('Dispatch font import:\n' + _out)
    with open('C:/Users/Mulli/Projects/To_the_Moon/Art/UI/Dispatch/import_report_Dispatch_Font.txt', 'w') as f:
        f.write(_out + '\n')
