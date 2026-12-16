#!/bin/bash
# F1 test C with crates in a closed hold: checks done, launch, then in Cruise CargoToHold All drops the crates loose in
# the hold; the client takes the yoke (NavInput) and banks hard into the lane wall. Also captures the lit AUTO cap first.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
T=${1:-C2}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2; $B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
py "d.teleport('server',-30,-1420,-90); d.look_at('server',(-14,-1544,133),keep=True); d.teleport('client',0,-760,-90); d.set_view('client',-25,-90)"; sleep 2
./f1_cap.sh "${T}_autocap_on" >/dev/null
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60 || exit 1; sleep 1
$B "server|CargoToHold All"; sleep 2.5
$B "client|NavAuto off"; sleep 0.3; $B "client|NavInput 0 0.6 1 0.5"
for i in $(seq 1 30); do sleep 0.5; if tail -n +$M $LOG | grep -a -q "Lane wall bump"; then break; fi; done
for i in 1 2 3; do ./f1_cap.sh "${T}_wall_$i" >/dev/null; sleep 0.1; done
$B "client|NavInput off"; sleep 0.5; $B "client|NavPilot off"; $B "client|NavAuto on"; sleep 1
py "f1.navline('$T after')"; sleep 1
since $M "Lane wall\|KickAll\|Felt motion\|CargoToHold\|NAV $T\|camera\|Camera\|shake" | grep -o "\].*" | cut -c1-260
echo "CORR $(corr $M)"
