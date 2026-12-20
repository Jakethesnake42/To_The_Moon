#!/bin/bash
# Earth launch E5: the Origin Earth where the game puts it (2P PIE on Lvl_CargoRun running, lag set). LaunchNow from the
# gate, then at the R+13.5 frame (just after the swap) and later in Cruise: an outside camera under the hull looking at
# the Earth on both machines (no glass), and the client through a starboard cabin porthole (with glass).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE5; mkdir -p $S; M14SHOTS=$S; source mixed/m14_lib.sh >/dev/null 2>&1
$B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('earth','preflight','mixed','shore','passengers') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]" >/dev/null
Q="import importlib, e4look, e5look, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e4look, e5look; importlib.reload(e5look)" >/dev/null
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',${PX_X:-150},${PX_Y:--1700},-90)" 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
L=$(mark); $B "server|LaunchNow"; sleep 3
q "e5look.earthcam('server'); e5look.porthole('client', ${PH:-300,-1500,-400})" 2
cap14 e5_B_earth_r135
q "e5look.earthcam('client')" 2
cap14 e5_B_earth_r135_cam
q "e5look.earthcam('server', False); e5look.earthcam('client', False)" 1
sleep ${LATER:-25}
q "e5look.earthcam('server'); e5look.porthole('client', ${PH:-300,-1500,-400})" 2
cap14 e5_B_earth_cruise
q "e5look.earthcam('client')" 2
cap14 e5_B_earth_cruise_cam
q "e5look.earthcam('server', False); e5look.earthcam('client', False)" 1
tail -n +$M $LOG | grep -a "E5L\]\|Origin Earth\|OUTCAM" | cut -c12-24,30-300
echo "DONE $(mark)"
