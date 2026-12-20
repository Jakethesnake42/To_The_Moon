#!/bin/bash
# Earth launch E3 check A (2P PIE on Lvl_CargoRun already running, lag set): a clean cargo run on the launch key with AUTO
# taxiing (the client seated as pilot, the host in the hold). e3t watches the hold short (nose gap, Gibby Ground's 3-8 s
# clearance, the bar red -> green and the sign lamps on both machines), the seam ticks on both cameras and the crates
# (strapped by PreflightAllDone: AUTO moves nothing). Shots at the hold short and after the clearance (the radio
# subtitle only on the pilot's screen, the Next step lines). Then the run to the payout: NET about 2,850, no taxi fees.
# SEAT=0: the client stands at the windscreen instead (AUTO taxis with the seat empty); SRV_X/SRV_Y: the host's spot; SFX.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE3; source mixed/m14_lib.sh >/dev/null 2>&1
Q="import importlib, e3t, e1t, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1t, e3t; importlib.reload(e3t)" >/dev/null; sleep 0.5
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
q "d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', -58, -2620, -90)" 0.8
if [ "${SEAT:-1}" = "1" ]; then q "p.use('client', 'FD_PilotSeat')" 2; fi
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 0.3
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 1
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', ${SRV_X:-60}, ${SRV_Y:--1380}, -90); d.set_view('server', -10, -90)" 0.8
if [ "${SEAT:-1}" != "1" ]; then q "d._lookers.clear(); d.teleport('client', 0, -2300, -90)" 0.6; q "d.teleport('client', 55, -2700, -90); d.set_view('client', -22, -92)" 0.5; fi
q "e3t.run(240)" 0.5
H=$(waitlog $K "Gibby Ground: holding short" 150 >/dev/null; mark); echo "HOLD $H"
$B "server|ttm.GibbyGround status" "server|ttm.Taxi status"; sleep 0.3
cap14 e3_A_holdshort$SFX
waitlog $H "Gibby Ground: cleared for takeoff" 15 >/dev/null; C=$(mark); sleep 1.2
cap14 e3_A_cleared$SFX
$B "server|ttm.GibbyGround status"; sleep 0.5
waitlog $K "Taxi done" 120 >/dev/null; sleep 3
q "e3t.stop()" 1
waitlog $K "Cruise leg\|Phase.*Cruise" 60 >/dev/null
waitlog $K "Arrival distance reached" 200 >/dev/null
waitlog $K "Phase.*Unload" 60 >/dev/null
sleep 2
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
$B "server|MissionStatus"; sleep 0.8; $B "server|PayoutStatus"; sleep 1.5
echo "== gibby / taxi"; tail -n +$K $LOG | grep -a "Gibby Ground\|ttm.GibbyGround\|\[Nav\] Taxi\|Taxi server\|  Taxi:\|E3T\] \(BAR\|POST\|STATE\|SUM\|RUN\|END\)\|felt motion\|thrown\|Next step\|NextStep" | grep -av "Bridge\]" | cut -c12-24,30-330 | head -70
echo "== ticks"; tail -n +$K $LOG | grep -a "E3T\] TICK" | cut -c40-200 | head -80
echo "== rows"; tail -n +$K $LOG | grep -a "E3T\] ROW" | awk 'NR%4==1' | cut -c40-260 | head -40
echo "== fees"; tail -n +$K $LOG | grep -a "NET\|Fee recorded\|Rating\|fee\|Fee" | grep -av "Bridge" | cut -c30-260 | head -30
echo "DONE $(mark)"
