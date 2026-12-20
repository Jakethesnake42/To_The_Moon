#!/bin/bash
# Earth launch fix pass, taxi fixes (2c73ebc), 2P PIE on Lvl_CargoRun already running with lag: the client in the pilot
# seat; e1d.py taps D on taxiway A (heading check), steers 40 deg off, centres the yoke with the lever idle (the stray
# hold should stop her 30+ m off), then AUTO (sent here through the bridge) must rejoin ahead and line up before the
# 240 s backstop.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE1; source mixed/m14_lib.sh >/dev/null 2>&1
Q="import e1d, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1d; importlib.reload(e1d)" >/dev/null
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 2
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
q "d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', -58, -2620, -90)" 0.8
q "p.use('client', 'FD_PilotSeat')" 2
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 0.3
$B "@py|import e1d; e1d.run(260)"; sleep 0.2
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 1
q "d.teleport('server', 70, -2560, -90); d.set_view('server', -14, -95)" 1
waitlog $K "\[E1D\] AUTO_NOW" 150 >/dev/null; sleep 0.3
$B "server|ttm.Taxi status"; sleep 0.5; cap14 e1_C_stray_fix
$B "client|NavAuto on"; sleep 6; cap14 e1_C_rejoin_fix
waitlog $K "\[E1D\] END\|Taxi done" 150 >/dev/null; sleep 1.5
$B "server|ttm.Taxi status"; sleep 1
tail -n +$K $LOG | grep -a "\[E1D\]\|Nav\]\|stray\|Stray\|rejoin\|backstop\|BACKSTOP\|Taxi server\|AUTO on\|AUTO off" | grep -av "Bridge\]\|E1D\] ROW" | cut -c12-24,30-330 | head -50
echo "-- rows after AUTO:"; tail -n +$K $LOG | grep -a "E1D\] ROW auto" | awk 'NR%4==1' | cut -c12-24,40-200 | head -30
echo "DONE $(mark)"
