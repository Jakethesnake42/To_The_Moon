#!/bin/bash
# F1 tests C, D, E: launch with loose (unstrapped) crates and nobody in the seat; in Cruise AUTO off (NavAuto from the
# client) and let the drift bias carry the ship into the lane wall (D). At the wall: bump log, crate kicks, OFF COURSE
# lamp and HUD (C, captures of the lamp and the hold). Then AUTO on and watch the lane offset return to centre (E).
# Usage: f1_CDE.sh [tag]
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
T=${1:-CDE}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2; $B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60 || exit 1; sleep 1
$B "client|NavAuto off"; sleep 0.5
py "d.teleport('server',-30,-1420,-90); d.look_at('server',(-14,-1544,133),keep=True); d.teleport('client',0,-700,-90); d.set_view('client',-20,-90)"
for i in $(seq 1 40); do
  sleep 1
  if tail -n +$M $LOG | grep -a -q "Lane wall bump"; then break; fi
done
py "f1.navline('$T wall')"
for i in 1 2 3 4 5 6; do ./f1_cap.sh "${T}_wall_$i" >/dev/null; sleep 0.2; done
py "f1.parts('$T wall')"
sleep 2
$B "client|NavAuto on"; sleep 0.5; py "f1.navline('$T auto0')"
for s in 4 8 12; do sleep 4; py "f1.navline('$T auto$s')"; done
waitlog $M "Arrival distance reached" 60
sleep 1
since $M "Lane wall\|KickAll\|Felt motion\|AUTO\|Arrival distance\|NAV $T\|PARTS $T\|Phase 5\|Phase 6\|Cruise leg" | cut -c30-300 | grep -o "\].*" | cut -c1-300
echo "CORR $(corr $M)"
