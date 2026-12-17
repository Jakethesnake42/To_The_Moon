#!/bin/bash
# F4 replication cases under Net PktLag/PktLoss (default 100 ms / 2%), client piloting on AUTO, seed 42.
# Rock compare mid-field, lamps/klaxon in step (watcher), client turns the range knob, antenna Broken, NavFieldStatus both.
cd $(dirname $0); source f4_lib.sh
T=${1:-L1}; LAG=${2:-100}; LOSS=${3:-2}
M=$(mark); echo "MARK $M"
bash ../net_lag.sh $LAG $LOSS
$B "server|NavFieldGod off" "server|NavField on seed 42" "server|ShipDamage Antenna Intact"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
py "d.teleport('server',0,-1440,-90); d.teleport('client',-60,-1380,-90)"; sleep 1; py "p.use('client','FD_PilotSeat')"; sleep 2
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60
py "d.teleport('server',45,-1478,-100)"; sleep 1
py "d.look_at('server', (35.0, -1545.0, 132.0)); d.set_view('client', -4.0, -90.0); f4.watch(60, '$T')"
waitlog $M "\[PA\] GIBBY" 60; sleep 9
py "f4.rocks('${T}_a')"; $B "server|NavFieldStatus server" "client|NavFieldStatus"; sleep 1
M3=$(mark); py "p.use('client','FD_RadarKnob',0.3)"; sleep 2; $B "server|NavScopeTest off" "client|NavScopeTest off"; sleep 1.5
since $M3 "Use begin\|Use complete\|\[Scope\] test" | cut -c30-260
cap4 ${T}_core
sleep 3; py "f4.rocks('${T}_b')"
M4=$(mark); $B "server|ShipDamage Antenna Broken"; sleep 2; py "f4.state('${T}_broken')"; sleep 0.5; cap4 ${T}_broken
waitlog $M "\-> passed" 60
$B "server|ShipDamage Antenna Intact"
waitlog $M "Arrival distance reached" 90
since $M "Field behind\|HIT:\|Glancing\|ROCKS ${T}\|STATE ${T}\|SUMMARY ${T}\|generated seed\|Client: rocks\|re-aim\|NavFieldStatus:   Generated\|\[Client PlayerState_0\]   Generated\|Antenna set\|Threat bar: dark" | cut -c30-300
