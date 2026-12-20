#!/bin/bash
# Earth launch E1 check C (+ the E look shots): 2P PIE on Lvl_CargoRun already running, lag set by the caller. Gate deck
# shots on both screens; the client sits in the pilot seat; the host starts the engines; e1c.py drives the client's
# keys (takeover, full throttle, BRAKE from 14.5 m/s, steer 22 m off the line, AUTO) and logs [E1C] lines; shots off
# those lines. Shots to Saved/Shots/EarthE1.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE1; source mixed/m14_lib.sh >/dev/null 2>&1
Q="import e1t, e1c, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1c; importlib.reload(e1c)" >/dev/null
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]\|Cmd:" | cut -c12-24,30-360; }
M=$(mark); echo "MARK $M"
$B "server|ttm.Ground.Debug 1"; sleep 0.3
$B "server|MissionStart Cargo"; sleep 1.5
q "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 2
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
# E: the gate deck, both screens (host looks back at the ship's tail and door, client out to the terminal and tower)
if [ -z "$SKIPDECK" ]; then
q "d._lookers.clear(); d.teleport('server', -180, 500, 120); d.set_view('server', 8, -105)" 0.3
q "d.teleport('client', 150, 300, 30); d.set_view('client', -2, 35)" 2.5
cap14 e1_E_gate_deck
q "d.set_view('server', -4, 80); d.set_view('client', 4, -70)" 1.5
cap14 e1_E_gate_deck2
fi
# C: the client sits in the pilot seat, the host starts the engines and stands on the copilot's side
q "d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', -58, -2620, -90)" 0.8
q "p.use('client', 'FD_PilotSeat')" 2
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 0.3
$B "@py|import e1c; e1c.run(260)"; sleep 0.2
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 1
q "d.teleport('server', 70, -2560, -90); d.set_view('server', -14, -95)" 1
waitlog $K "TAKEOVER" 60 >/dev/null; sleep 2.5
$B "server|ttm.Taxi status" "server|NavStatus"; sleep 0.8
cap14 e1_C_pilot_taxi
waitlog $K "BRAKE KEYS" 60 >/dev/null; sleep 1.2; cap14 e1_C_braking
waitlog $K "\[E1C\] BRAKE:" 30 >/dev/null; $B "server|ttm.Taxi status"; sleep 0.5
waitlog $K "OFFLINE" 40 >/dev/null; sleep 0.5; cap14 e1_C_offline
waitlog $K "AUTO_NOW" 20 >/dev/null; $B "client|NavAuto on"; sleep 0.5
waitlog $K "RECOVER\|END" 90 >/dev/null; $B "server|ttm.Taxi status"; sleep 0.5
waitlog $K "SHOT_HS" 90 >/dev/null; cap14 e1_E_hold_short
waitlog $K "SHOT_LU" 60 >/dev/null; cap14 e1_E_lined_up
waitlog $K "Taxi -> Ascent\|Taxi done" 60 >/dev/null; sleep 1
$B "server|LaunchStatus"; sleep 1
since $K "\[E1C\]\|AUTO\|Auto\|pilot\|Pilot\|Taxi\|BRAKE\|Phase \|Fee recorded\|Launch sequence:\|shake started" | grep -av "E1C\] ROW" | head -90
echo "DONE $(mark)"
