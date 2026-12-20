"""Jake's cockpit batch (20 Dec 2026) plus art Review 5 G1. Run INSIDE the open editor (editor-operator):
    py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/apply_hullvision.py"

1. M_Windshield_Glass rebuilt (build_glass_material.py): OpacityGlint 0.30 -> 0.07 (the glints read as cream planks
   over space; target <= 60 grey over space, the clear glass 25-27). The material saves itself.
2. M_HullCamScreen and RT_HullCam rebuilt (build_hullcam_screen.py): the clear full-colour feed (no amber, posterize,
   scanlines or barrel), RT_HullCam 512 x 384. Used by the cockpit monitor and the docking station screen.
3. Re-imports set HullVision (import_to_unreal.py --set HullVision): SM_FlightDeck_Console (glare shield ends flush,
   the cheek block lower and longer, the HullCamMonitor / HullCamSelector sockets moved) and
   SM_FlightDeck_HullCamMonitor (1.25x).
4. Checks: the console's sockets, the monitor's Screen socket and slot 1 on M_HullCamScreen. Logs 'HULLVISION' lines.
Then File > Save All.
"""
import sys
import unreal

HERE = 'C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable'
MESH = '/Game/Art/FirstPlayable/Meshes/'
out = []


def lib(name, alias):
    p = f'{HERE}/{name}'
    g = {'__name__': alias, '__file__': p}
    exec(compile(open(p, encoding='utf-8').read(), p, 'exec'), g)
    return g


# 1. the glass glints
gl = []
lib('build_glass_material.py', 'glass_lib')['build_windshield_glass'](gl)
out += ['HULLVISION ' + s for s in gl]

# 2. the screen
hc = lib('build_hullcam_screen.py', 'hullcam_lib')
hl = []
hc['build_hullcam_screen_material'](hl, hc['build_feed_target'](hl))
out += ['HULLVISION ' + s for s in hl]

# 3. the meshes
ip = HERE + '/import_to_unreal.py'
argv_ = sys.argv
sys.argv = [ip, '--set', 'HullVision']
try:
    exec(compile(open(ip, encoding='utf-8').read(), ip, 'exec'), {'__name__': '__main__', '__file__': ip})
finally:
    sys.argv = argv_

# 4. the checks
scr = unreal.load_asset('/Game/Art/FirstPlayable/Materials/M_HullCamScreen')
cn = unreal.load_asset(MESH + 'SM_FlightDeck_Console')
mo = unreal.load_asset(MESH + 'SM_FlightDeck_HullCamMonitor')
for sm, want in ((cn, ('HullCamMonitor', 'HullCamSelector', 'YokePivot', 'ThreatBar', 'CrewBar', 'LaunchKey')), (mo, ('Screen',))):
    if sm is None:
        out.append('HULLVISION mesh MISSING')
        continue
    for sn in want:
        s = sm.find_socket(sn)
        out.append(f'HULLVISION {sm.get_name()} socket {sn}: ' +
                   (f'{s.relative_location}' if s else 'MISSING'))
if mo is not None:
    mats = [s.material_interface.get_name() if s.material_interface else None for s in mo.static_materials]
    out.append(f'HULLVISION SM_FlightDeck_HullCamMonitor slots {mats}: screen slot on M_HullCamScreen '
               f'{len(mats) > 1 and mo.static_materials[1].material_interface == scr}')
    bb = mo.get_bounding_box()
    out.append(f'HULLVISION SM_FlightDeck_HullCamMonitor bounds {bb.min} .. {bb.max} (expect about 1.25x the old)')
out.append('HULLVISION done. Now File > Save All (never let a stale copy save over these), then re-shoot.')
for line in out:
    unreal.log_warning(line)
