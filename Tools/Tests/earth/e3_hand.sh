#!/bin/bash
# Earth launch E3 check B (2P PIE on Lvl_PassengerRun already running, lag set): a Mixed run with a human pilot (the
# client, real seat keys through e3t's 'hand' program). Passengers seated but unbelted (SEAT BELTS not signed), crates put
# in the hold after PreflightAllDone (loose; CARGO STRAPS not signed). The pilot takes over on taxiway A, drives the right
# edge over the posts on the grass, back to the line, a full-brake hard stop, across the bar uncleared (incursion), then
# swings 31 m off and idles (stray hold PA). Then AUTO finishes the taxi. MissionStatus for the fees. Then the client
# reconnects (a late joiner) and reads the posts.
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
q "e3t.run(300, 'hand')" 0.5
waitlog $K "Gibby Ground: a wheel on the grass" 90 >/dev/null; sleep 2.5
cap14 e3_B_grass
waitlog $K "Gibby Ground: runway incursion" 120 >/dev/null; sleep 1.5
cap14 e3_B_incursion
waitlog $K "Gibby Ground: the stray hold stopped her" 90 >/dev/null; sleep 1.5
cap14 e3_B_stray
waitlog $K "E3T\] STATE done" 20 >/dev/null; sleep 1
$B "server|ttm.Taxi status" "server|ttm.GibbyGround status"; sleep 1
$B "client|NavAuto on"; sleep 1
waitlog $K "Taxi done" 150 >/dev/null; sleep 2
q "e3t.stop()" 1
$B "server|MissionStatus"; sleep 1.5
R=$(mark); $B "client|reconnect"; sleep 25
q "e3t.posts('server'); e3t.posts('client')" 1.5
echo "== gibby / taxi"; tail -n +$K $LOG | grep -a "Gibby Ground\|ttm.GibbyGround\|\[Nav\] Taxi\|Taxi server\|  Taxi:\|E3T\] \(BAR\|POST \|POSTS\|STATE\|SUM\|RUN\|END\|ERR\)\|felt motion\|thrown\|Thrown\|stumble\|PA\]" | grep -av "Bridge\]" | cut -c12-24,30-330 | head -90
echo "== checklist"; tail -n +$M $LOG | grep -a "PreflightAllDone:\|Checklist\|STRAPS\|BELTS" | grep -av "Bridge\]" | cut -c30-260 | head -20
echo "== rows"; tail -n +$K $LOG | grep -a "E3T\] ROW" | awk 'NR%3==1' | cut -c40-260 | head -60
echo "== fees"; tail -n +$K $LOG | grep -a "MissionStatus\|Fee recorded\|fee\|Fee\|  -\|incursion" | grep -av "Bridge" | cut -c30-260 | head -40
echo "== reconnect"; tail -n +$R $LOG | grep -a "reconnect\|Reconnect\|Join\|Welcome\|POSTS\|Browse\|NetDriver\|travel" | cut -c30-260 | head -20
echo "DONE $(mark)"
