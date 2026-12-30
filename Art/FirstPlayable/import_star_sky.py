"""Pillbox Review 2 section 2: the new star sky. Imports Art/FirstPlayable/Textures/T_Stars_Sky.png (from
build_star_sky.py) to /Game/Art/FirstPlayable/Textures/T_Stars_Sky and points both star materials at it, once over the
sphere instead of the engine T_Sky_Stars tiled 8 x 4:

  /Game/Preflight/M_Starfield                       the depot / preflight sphere (PF_Starfield, AR_Depot_Starfield)
  /Game/Art/FirstPlayable/Materials/M_SkyGradient   the field dome and, from the swap, the flight starfield
                                                    (MI_Sky_Field / MI_Sky_Space inherit it)

In each it finds the TextureSample that holds T_Sky_Stars and the TextureCoordinate tiled 8 x 4, swaps the texture and
sets the tiling to 1 x 1. Nothing else changes (M_Starfield's Deep Space term, x4, StarStrength / StarAlpha stay).
Idempotent: a second run finds T_Stars_Sky already in place.

Texture: 8192 x 4096 grey, sRGB (the values are linear emissive, sRGB-coded for precision in the darks), Grayscale
(G8, uncompressed: BC blocks smear single stars), Skybox LOD group (no LOD bias), mips on (the minification at small
windows is part of the brightness budget build_star_sky.py checks), U wraps, V clamps. About 43 MB with mips.

Headless (the editor closed):
  "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript -script="C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_star_sky.py" -unattended -nop4 -nosplash
or in the open editor: py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_star_sky.py"
Report: Art/FirstPlayable/import_report_StarSky.txt
"""
import os
import unreal

ROOT = 'C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable'
SRC = ROOT + '/Textures/T_Stars_Sky.png'
DEST = '/Game/Art/FirstPlayable/Textures'
TEX = DEST + '/T_Stars_Sky'
OLD = 'T_Sky_Stars'
MATS = ['/Game/Preflight/M_Starfield', '/Game/Art/FirstPlayable/Materials/M_SkyGradient']

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
L = []

t = unreal.AssetImportTask()
t.set_editor_property('filename', SRC)
t.set_editor_property('destination_path', DEST)
t.set_editor_property('automated', True)
t.set_editor_property('replace_existing', True)
t.set_editor_property('save', False)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
tex = unreal.load_asset(TEX)
if not isinstance(tex, unreal.Texture2D):
    L.append('ERROR texture not imported: %s' % SRC)
else:
    tex.set_editor_property('srgb', True)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_GRAYSCALE)
    tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_SKYBOX)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
    tex.set_editor_property('address_x', unreal.TextureAddress.TA_WRAP)
    tex.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    tex.modify()
    eal.save_loaded_asset(tex, False)
    L.append('T_Stars_Sky: %d x %d, sRGB %s, %s, %s' % (tex.blueprint_get_size_x(), tex.blueprint_get_size_y(),
                                                       tex.get_editor_property('srgb'), tex.get_editor_property('compression_settings'),
                                                       tex.get_editor_property('lod_group')))

    for path in MATS:
        m = unreal.load_asset(path)
        if m is None:
            L.append('ERROR %s not found' % path)
            continue
        swapped, tiled, already = 0, 0, 0
        for e in list(mel.get_material_expressions(m)):
            if isinstance(e, unreal.MaterialExpressionTextureSample) and not isinstance(e, unreal.MaterialExpressionTextureSampleParameter):
                cur = e.get_editor_property('texture')
                if cur is not None and cur.get_name() == OLD:
                    e.set_editor_property('texture', tex)
                    swapped += 1
                elif cur is not None and cur.get_name() == 'T_Stars_Sky':
                    already += 1
            elif isinstance(e, unreal.MaterialExpressionTextureCoordinate):
                if abs(e.get_editor_property('u_tiling') - 8.0) < 1e-3 and abs(e.get_editor_property('v_tiling') - 4.0) < 1e-3:
                    e.set_editor_property('u_tiling', 1.0)
                    e.set_editor_property('v_tiling', 1.0)
                    tiled += 1
        if swapped or tiled:
            mel.recompile_material(m)
            eal.save_loaded_asset(m, False)
        L.append('%s: texture swapped %d, tiling 8x4 -> 1x1 %d, already T_Stars_Sky %d%s' % (
            path, swapped, tiled, already, '' if (swapped == 1 and tiled == 1) or (already == 1 and not swapped) else '  CHECK BY HAND'))

rep = '\n'.join(L)
with open(ROOT + '/import_report_StarSky.txt', 'w') as f:
    f.write(rep + '\n')
unreal.log('STARSKY\n' + rep)
