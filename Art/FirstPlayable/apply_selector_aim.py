"""Cockpit batch round 2 (20 Dec 2026). Run INSIDE the open editor (editor-operator):
    py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/apply_selector_aim.py"

1. M_Windshield_Glass rebuilt (build_glass_material.py): OpacityGlint 0.07 -> 0.04 (0.07 read 83-88 grey over space;
   target <= 60, the clear glass 24-27). The material saves itself.
2. Re-imports set SelectorAim (import_to_unreal.py --set SelectorAim): SM_FlightDeck_Console with the HullCam selector
   pod re-solved so the launch key's UseZone no longer hides it from the pilot seat (plate centre deck (-20, +143, 84),
   a 43 cm pod; 92 % of the selector's UseZone fan aimable from PilotEye in the build's check, the launch key's own fan
   unchanged at 94 %). The launch key, the monitor and every other socket stay where they were.
3. Logs the HullCamSelector, LaunchKey and HullCamMonitor socket locations ('SELAIM' lines).
Then: SnapToConsole on FD_HullCamSelector in both levels, File > Save All.
"""
import sys
import unreal

HERE = 'C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable'
out = []

gp = HERE + '/build_glass_material.py'
gg = {'__name__': 'glass_lib', '__file__': gp}
exec(compile(open(gp, encoding='utf-8').read(), gp, 'exec'), gg)
gl = []
gg['build_windshield_glass'](gl)
out += ['SELAIM ' + s for s in gl]

ip = HERE + '/import_to_unreal.py'
argv_ = sys.argv
sys.argv = [ip, '--set', 'SelectorAim']
try:
    exec(compile(open(ip, encoding='utf-8').read(), ip, 'exec'), {'__name__': '__main__', '__file__': ip})
finally:
    sys.argv = argv_

cn = unreal.load_asset('/Game/Art/FirstPlayable/Meshes/SM_FlightDeck_Console')
if cn is None:
    out.append('SELAIM SM_FlightDeck_Console MISSING')
else:
    for sn in ('HullCamSelector', 'LaunchKey', 'HullCamMonitor', 'GyroToggle', 'SeatBeltPlate'):
        s = cn.find_socket(sn)
        out.append(f'SELAIM socket {sn}: ' + (f'{s.relative_location} rot {s.relative_rotation}' if s else 'MISSING'))
out.append('SELAIM expect HullCamSelector near (-20, -143, 84) cm (was (-17, -147, 65.6)); LaunchKey unchanged '
           '(-24.4, -122, 67.9). Now SnapToConsole on FD_HullCamSelector in both levels, then File > Save All.')
for line in out:
    unreal.log_warning(line)
