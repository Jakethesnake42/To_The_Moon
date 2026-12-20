#!/bin/bash
# Earth launch E6 case D: the windshield glints at OpacityGlint 0.03 (Lvl_CargoRun, PIE running). The host in the pilot
# seat, LaunchNow, 6 s into Cruise: the port pane against space with the glass and without (FD_WindshieldGlass hidden),
# taken back to back. Grey levels on the 969 x 600 server shot: the glint strips (480-590 x 335-400, pixels grey 35-140),
# the upper strip (655,215,668,240), clear glass L (440,370,478,400) and R (585,315,625,345).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1; source earth/e6_lib.sh
e6pre
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -58, -2620, -90)" 0.8
q "p.use('server', 'FD_PilotSeat')" 2.5
L=$(mark); $B "server|LaunchNow"
waitlog $L "Phase 4/9: Cruise" 40 >/dev/null; sleep 6
q "d.look_at('server', (-175, -2860, 175), keep=True)" 1.5; cap4 e6D_cruise_port_pane
q "e4look.hide('FD_WindshieldGlass', True)" 2; cap4 e6D_cruise_port_pane_noglass
q "e4look.hide('FD_WindshieldGlass', False)" 1
python - <<'PY'
from PIL import Image
d = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE6/'
for n in ('e6D_cruise_port_pane', 'e6D_cruise_port_pane_noglass'):
    im = Image.open(d + n + '_server.png').convert('RGB')
    def med(b):
        px = sorted(sum(c) // 3 for c in im.crop(b).get_flattened_data()); return px[len(px) // 2]
    strip = [sum(c) // 3 for c in im.crop((480, 335, 590, 400)).get_flattened_data()]
    sp = sorted(g for g in strip if 35 <= g <= 140)
    print('GLINT %s size %s | strips n %d median %s max %s | upper strip %d | clear L %d R %d' % (
        n, im.size, len(sp), sp[len(sp) // 2] if sp else '-', sp[-1] if sp else '-', med((655, 215, 668, 240)),
        med((440, 370, 478, 400)), med((585, 315, 625, 345))))
PY
echo "DONE $(mark)"
