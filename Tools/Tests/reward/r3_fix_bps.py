# R3 (editor-operator): the two Blueprint edits rp_make_assets.py would make for R3, and nothing else.
# rp_make_assets.py also rebuilds M_RefuelLamp and re-saves the crate types, nozzle, handle, clip and dial,
# so R3 makes these by hand:
#   BP_FuelPort.RingLamp -> SM_Fuel_ShipPort_RingLamp at identity (location 0, rotation 0, scale 1), override kept
#   BP_FuelPumpStation -> LampAmberMaterial MI_RefuelLamp_Red, WarningBlinkHz 2.0
# Usage (bridge): import r3_fix_bps; r3_fix_bps.show()  /  r3_fix_bps.apply()
import unreal
eal = unreal.EditorAssetLibrary
MESH = '/Game/Art/FirstPlayable/Meshes/SM_Fuel_ShipPort_RingLamp'
RED = '/Game/Refuel/MI_RefuelLamp_Red'

def _cdo(path):
    bp = unreal.load_asset(path)
    return bp, unreal.get_default_object(bp.generated_class())

def _desc():
    _, port = _cdo('/Game/Preflight/BP_FuelPort')
    rl = port.get_editor_property('RingLamp')
    m = rl.get_editor_property('static_mesh')
    ov = [o.get_name() if o else None for o in rl.get_editor_property('override_materials')]
    _, st = _cdo('/Game/Refuel/BP_FuelPumpStation')
    w = st.get_editor_property('LampAmberMaterial')
    return 'port ring %s loc %s rot %s scale %s override %s | station warning %s %.1f Hz' % (
        m.get_name() if m else None, rl.get_editor_property('relative_location'), rl.get_editor_property('relative_rotation'),
        rl.get_editor_property('relative_scale3d'), ov, w.get_name() if w else None, st.get_editor_property('WarningBlinkHz'))

def show():
    unreal.log('R3BP before: ' + _desc())

def apply():
    bp, port = _cdo('/Game/Preflight/BP_FuelPort')
    rl = port.get_editor_property('RingLamp')
    rl.set_editor_property('static_mesh', unreal.load_asset(MESH))
    rl.set_editor_property('relative_location', unreal.Vector(0, 0, 0))
    rl.set_editor_property('relative_rotation', unreal.Rotator(0, 0, 0))
    rl.set_editor_property('relative_scale3d', unreal.Vector(1, 1, 1))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp, False)
    bp2, st = _cdo('/Game/Refuel/BP_FuelPumpStation')
    st.set_editor_property('LampAmberMaterial', unreal.load_asset(RED))
    st.set_editor_property('WarningBlinkHz', 2.0)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp2)
    eal.save_loaded_asset(bp2, False)
    unreal.log('R3BP after: ' + _desc())
