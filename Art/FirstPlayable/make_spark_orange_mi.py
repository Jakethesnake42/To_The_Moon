"""Pillbox Review 3 section 4: MI_Palette_Lamp_SparkOrange, a dimmer copy of MI_Palette_Lamp for NS_PillboxSpark's four
SM_FX_Spark_Orange bits only (the F3 sparks keep MI_Palette_Lamp).

Why a material instance and not the particle colour: M_Toon_Master's emissive is PaletteColor.RGB x PaletteRMA.B x
EmissiveStrength (through the ExposureCompensate switch). It has no ParticleColor node, so Niagara's Particles.Color
never reaches the pixel. The bits measured (255, 214, 115), hue 42 (Hi-Vis Yellow): Shuttle Orange's glow at
EmissiveStrength 1.0 clips in the tonemapper and the hue walks to yellow. At 0.45 it stays under the shoulder.

Parent M_Toon_Master, EmissiveStrength 0.45, ExposureCompensate True: MI_Palette_Lamp's settings with only the strength
changed. A new asset, nothing else touched, so it is safe headless while the editor is open as long as nothing
in the editor has made an asset of this name. Idempotent.

Headless:
  "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript -script="C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/make_spark_orange_mi.py" -unattended -nop4 -nosplash
or in the open editor: py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/make_spark_orange_mi.py"
Then build NS_PillboxSpark with fx_pillbox_gun_build.py (SPARK_ORANGE_MI = True), which overrides the Bits renderer's
material with it. Step the strength by 0.05 (STRENGTH below) until the bits pass: hue 15-28 deg, G 170 or under, R highest.
"""
import unreal

MAT_DIR = '/Game/Art/FirstPlayable/Materials'
NAME = 'MI_Palette_Lamp_SparkOrange'
STRENGTH = 0.45

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log_warning('[spark_orange_mi] ' + msg)      # Display-level logs are filtered in a commandlet
    print('[spark_orange_mi] ' + msg)


master = unreal.load_asset(MAT_DIR + '/M_Toon_Master')
if master is None:
    log('ERROR no M_Toon_Master')
else:
    full = MAT_DIR + '/' + NAME
    if eal.does_asset_exist(full):
        mi = unreal.load_asset(full)
    else:
        mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            NAME, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    mel.set_material_instance_scalar_parameter_value(mi, 'EmissiveStrength', STRENGTH)
    mel.set_material_instance_static_switch_parameter_value(mi, 'ExposureCompensate', True)
    mel.update_material_instance(mi)
    log('%s: EmissiveStrength %.2f, ExposureCompensate %s, used with Niagara meshes (from the master) %s, saved %s' % (
        NAME, mel.get_material_instance_scalar_parameter_value(mi, 'EmissiveStrength'),
        mel.get_material_instance_static_switch_parameter_value(mi, 'ExposureCompensate'),
        master.get_editor_property('used_with_niagara_mesh_particles'),
        eal.save_loaded_asset(mi, only_if_is_dirty=False)))
