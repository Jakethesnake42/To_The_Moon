#!/bin/bash
# Earth launch fix pass (M1 + the exposure hook), 2P PIE on Lvl_CargoRun already running with lag: host in the pilot
# seat, client starts the engines then stands at the windscreen; e1x watches PPV_FieldExposure's blend weight on both
# machines; shots (SFX, default _fix) mid-taxi, hold short, lined up (off e1c's SHOT_ lines) and 4 s into space; then
# MissionStart (the snap back to 1).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE1; source mixed/m14_lib.sh >/dev/null 2>&1
SFX=${SFX:-_fix}
Q="import e1c, e1x, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1c, e1x; importlib.reload(e1c); importlib.reload(e1x)" >/dev/null
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
q "e1x.weights('after MissionStart')" 0.3
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 2
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -58, -2620, -90)" 0.8
q "p.use('server', 'FD_PilotSeat')" 2
q "d.set_view('server', 0, -90)" 0.5
q "d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', -95, -2700, -90)" 0.8
q "p.aim('client','PF_LaunchKey')" 1.2
q "e1x.watch(${WATCH:-150}, 5.0)" 0.2
K=$(mark)
q "p.use('client','PF_LaunchKey',4.0)" 0.3
$B "@py|import e1c; e1c.START = 1e9; e1c.run(200)"; sleep 0.2
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 0.5
q "d._lookers.clear(); d.teleport('client', 55, -2700, -90); d.set_view('client', -14, -85)" 10
cap14 e1_E_cockpit_taxi$SFX
waitlog $K "SHOT_HS" 100 >/dev/null; cap14 e1_E_hold_short$SFX
waitlog $K "SHOT_LU" 60 >/dev/null; cap14 e1_E_lined_up$SFX
waitlog $K "Taxi -> Ascent\|Taxi done" 60 >/dev/null; A=$(mark); sleep 4
cap14 e1_E_space$SFX
waitlog $A "Phase.*Cruise" 30 >/dev/null; sleep 1
q "e1x.weights('in Cruise')" 0.3
N=$(mark); $B "server|MissionStart Cargo"; sleep 1.5
q "e1x.weights('after MissionStart 2')" 0.5
q "e1x.stop()" 0.3
tail -n +$K $LOG | grep -a "Taxi done\|Taxi ->\|SHOT_\|Exterior: \|Phase \|\[E1X\]" | grep -av "Bridge\]" | cut -c12-24,30-260 | grep -v "E1X\] F" | head -60
echo "-- ease frames:"; tail -n +$K $LOG | grep -a "\[E1X\] F" | cut -c12-24,40-200 | head -80
echo "DONE $(mark)"
