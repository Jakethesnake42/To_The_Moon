#!/bin/bash
# Earth launch E1 check E look shots (2P PIE on Lvl_CargoRun already running): an AUTO taxi with both crew standing at
# the windscreen; shots mid-taxi, at the hold short (nose 298 m along, the bar about 18 m ahead) and lined up, off the
# [E1C] lines of e1c.py (no takeover: START set past the end).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE1; source mixed/m14_lib.sh >/dev/null 2>&1
Q="import e1t, e1c, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1c; importlib.reload(e1c)" >/dev/null
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|ttm.Ground.Debug ${GDBG:-0}"; sleep 0.3
$B "server|MissionStart Cargo"; sleep 1.5
q "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 2
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
q "d._lookers.clear(); d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', 55, -2700, -90); d.set_view('client', -16, -80)" 0.6
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 0.3
$B "@py|import e1c; e1c.START = 1e9; e1c.run(200)"; sleep 0.2
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 0.5
q "d.teleport('server', -55, -2700, -90); d.set_view('server', -12, -95)" 1
q "d.teleport('client', 55, -2700, -90); d.set_view('client', -16, -80)" 8
cap14 e1_E_cockpit_taxi
waitlog $K "SHOT_HS" 90 >/dev/null; cap14 e1_E_hold_short
waitlog $K "SHOT_LU" 60 >/dev/null; cap14 e1_E_lined_up
waitlog $K "Taxi -> Ascent\|Taxi done" 60 >/dev/null; sleep 1
tail -n +$K $LOG | grep -a "SHOT_\|Taxi done\|Taxi ->" | cut -c12-24,30-300
echo "DONE $(mark)"
