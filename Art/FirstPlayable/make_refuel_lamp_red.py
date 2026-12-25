# Reward loop R3: MI_RefuelLamp_Red, the Hazard Red surge-warning lamp for the fuel port's ring and the pump's pressure
# lamp (Docs/Art/RewardLoop_Brief.md R3.6: the surge warning becomes a Hazard Red 2 Hz blink). Made the same way as
# MI_RefuelLamp_Green in Tools/Tests/refuel/rp_make_assets.py: a child of /Game/Refuel/M_RefuelLamp with Color
# (Hazard Red #E63946 in linear) and Glow 0.5 (R3-M1: tuned in PIE so the ring reads red, not pink). Re-runnable (updates the instance if it exists). Nothing else changes.
# Headless (editor closed):
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/make_refuel_lamp_red.py" -unattended -nop4 -nosplash
# In the editor:  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/make_refuel_lamp_red.py"
import unreal

P = '/Game/Refuel'
NAME = 'MI_RefuelLamp_Red'
eal = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary


def srgb_to_linear(c):
    c /= 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


log = []
parent = unreal.load_asset(P + '/M_RefuelLamp')
if parent is None:
    log.append('MISSING ' + P + '/M_RefuelLamp (run Tools/Tests/refuel/rp_make_assets.py first)')
else:
    full = P + '/' + NAME
    if eal.does_asset_exist(full):
        mi = unreal.load_asset(full)
        log.append('updated ' + full)
    else:
        mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, P, unreal.MaterialInstanceConstant,
                                                                      unreal.MaterialInstanceConstantFactoryNew())
        log.append('created ' + full)
    MEL.set_material_instance_parent(mi, parent)
    r, g, b = (srgb_to_linear(v) for v in (0xE6, 0x39, 0x46))         # Hazard Red
    MEL.set_material_instance_vector_parameter_value(mi, 'Color', unreal.LinearColor(r, g, b, 1))
    MEL.set_material_instance_scalar_parameter_value(mi, 'Glow', 0.5)  # R3-M1 (green is 0.6)
    MEL.update_material_instance(mi)
    ok = eal.save_loaded_asset(mi, False)
    log.append(f'{NAME}: Color ({r:.3f}, {g:.3f}, {b:.3f}) Glow 0.5, parent M_RefuelLamp, saved {ok}')
out = '\n'.join(log)
unreal.log_warning('Refuel red lamp:\n' + out)
with open('C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_report_RefuelLampRed.txt', 'w') as f:
    f.write(out + '\n')
