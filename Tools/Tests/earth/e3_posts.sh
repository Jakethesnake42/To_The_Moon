#!/bin/bash
# Earth launch E3 check B2 (2P PIE on Lvl_PassengerRun already running, lag set): the same Mixed setup as e3_hand.sh
# (passengers seated unbelted, crates loose), but gentle: AUTO off by the NavAuto switch at 95 m, e3t's 'posts' program
# steers (PD on the cross rate) along the right edge posts to 270 m, back to the line, AUTO on again: it holds short and
# Gibby Ground clears it. Checks: every post a wheel passes falls (on both), fees capped at 3, seated unbelted passengers
# stay seated on the grass, and the posts stand again after the next MissionStart.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE3; source mixed/m14_lib.sh >/dev/null 2>&1
Q="import importlib, e3t, e1t, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e1t, e3t; importlib.reload(e3t)" >/dev/null; sleep 0.5
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|EventBlowoutRoll off" "server|NavField template"; sleep 0.5
$B "server|MissionStart Mixed"; sleep 2
q "d._lookers.clear(); d.teleport('server',60,-2100,-90); d.teleport('client',-60,-2000,-90)" 1
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PaxUnbelt All"; sleep 1
for i in Door Cart Gyro Hose; do $B "server|CheckSign $i"; sleep 0.6; done
$B "server|ChecklistStatus"; sleep 1
q "d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', -58, -2620, -90)" 0.8
q "p.use('client', 'FD_PilotSeat')" 2
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 0.3
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 1
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', 60, -2050, -90); d.set_view('server', -10, -90)" 0.8
q "e3t.posts('server'); e3t.posts('client')" 0.8
q "e3t.run(300, 'posts')" 0.5
waitlog $K "E3T\] STATE wantoff" 90 >/dev/null; $B "client|NavAuto off"; sleep 1
waitlog $K "Gibby Ground: a wheel on the grass" 60 >/dev/null; sleep 2.5
cap14 e3_B2_grass
waitlog $K "E3T\] STATE wanton" 120 >/dev/null; $B "client|NavAuto on"; sleep 1
waitlog $K "Gibby Ground: cleared for takeoff" 90 >/dev/null; sleep 1
waitlog $K "Taxi done" 120 >/dev/null; sleep 2
q "e3t.stop()" 1
$B "server|MissionStatus"; sleep 1.5
q "e3t.posts('server'); e3t.posts('client')" 0.8
R=$(mark); $B "server|MissionStart Mixed"; sleep 3
q "e3t.posts('server'); e3t.posts('client')" 1
echo "== events"; tail -n +$K $LOG | grep -a "Gibby Ground\|\[Nav\] Taxi\|E3T\] \(BAR\|POST \|POSTS\|STATE\|SUM\|END\|ERR\)\|felt motion\|thrown (\|PA\]\|Fee recorded\|HARD IMPACT\|  Fee:" | grep -av "Bridge\]\|stumble\|mood" | cut -c12-24,30-260 | head -90
echo "== stumbles"; tail -n +$K $LOG | grep -ac "stumbles"
echo "== rows"; tail -n +$K $LOG | grep -a "E3T\] ROW" | awk 'NR%3==1' | cut -c40-200 | head -60
echo "DONE $(mark)"
