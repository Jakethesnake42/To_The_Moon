#!/bin/bash
# Earth launch final pass (b276cc9), 2P PIE on Lvl_CargoRun already running with lag: the client in the pilot seat;
# e1f.py pushes the yoke past 0.5 from AUTO on taxiway A (it must steer at once), the AUTO button (E on it) turns AUTO
# back on, off and on (no takeover hold), then near the line's end she is swung 90 deg off and AUTO must drive back at
# about 4 m/s and line up within about a minute.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE1; source mixed/m14_lib.sh >/dev/null 2>&1
Q="import e1f, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1f; importlib.reload(e1f)" >/dev/null
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
autobtn() { local m=$(mark); q "e1f.aim_auto('client')" 0.5; q "d.key('client','E',0.15)" 1.5; if ! tail -n +$m $LOG | grep -aq "AUTO $1"; then echo "AUTO button did not switch $1: NavAuto $1"; $B "client|NavAuto $1"; sleep 0.8; fi; }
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
$B "@py|import e1f; e1f.run(260)"; sleep 0.2
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 1
q "d.teleport('server', 70, -2560, -90); d.set_view('server', -14, -95)" 1
waitlog $K "\[E1F\] AUTO_NOW1" 60 >/dev/null; sleep 0.2
B1=$(mark); autobtn on; $B "server|ttm.Taxi status"; sleep 3
autobtn off; $B "server|ttm.Taxi status"; sleep 0.4; $B "server|ttm.Taxi status"; sleep 2
autobtn on; $B "server|ttm.Taxi status"; sleep 1
waitlog $K "\[E1F\] AUTO_NOW2" 120 >/dev/null; sleep 0.2
A2=$(mark); autobtn on; sleep 2; cap14 e1_C_end90_final
waitlog $A2 "Taxi done" 120 >/dev/null; sleep 0.5
$B "@py|import e1f; e1f.stop()"; sleep 1
tail -n +$K $LOG | grep -a "\[E1F\]\|Nav\]\|takeover\|Takeover\|rejoin\|Taxi server\|AUTO on\|AUTO off\|backstop\|hard end" | grep -av "Bridge\]\|E1F\] ROW\|E1F\] PUSH 0\.[0-9]*[13579] " | cut -c12-24,30-330 | head -80
echo "-- rows after AUTO_NOW2:"; tail -n +$A2 $LOG | grep -a "E1F\] ROW" | awk 'NR%3==1' | cut -c12-24,40-200 | head -30
echo "DONE $(mark)"
