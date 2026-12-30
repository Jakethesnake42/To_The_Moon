#!/bin/bash
# Pillbox P1 (editor-operator): the client mans the turret on the pad, the host turns the launch key (the real AUTO taxi),
# then every STEP s through the taxi, takeoff and the white-out: both windows shot (Saved/Shots/S123/pbf_<tag>_<n>_*),
# Pillbox status, and the phase / off-block / fee / CREW OUTSIDE lines. Usage: pb_flight.sh <tag> [secs] [step]
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward/r2c_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mission/s123_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/pb_lib.sh
T=${1:-fl}; SECS=${2:-90}; STEP=${3:-6}
$B "server|MissionStart Cargo"; sleep 2
r2py "d._lookers.clear(); d.teleport('server',60,-1380,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
cord client
r2py "d.set_view('client', 5, -90)"
r2py "d.teleport('server', 0, -2300, -90)"; sleep 0.6; r2py "d.teleport('server', -95, -2700, -90)"; sleep 0.8
r2py "import pf_driver as p; p.aim('server','PF_LaunchKey')"; sleep 1.2
M=$(mark); echo "MARK $M"
r2py "import pf_driver as p; p.use('server','PF_LaunchKey',4.0)"; sleep 4
t=0; n=0
while [ $t -lt $SECS ]; do
  n=$((n+1)); sc pbf_${T}_$n >/dev/null; $B "server|Pillbox status"; sleep $STEP; t=$((t+STEP+2))
done
tail -n +$M $LOG | grep -a "Phase \|Off-block\|off-block\|Liftoff\|liftoff\|Fee recorded\|fee\|shuttle\|Shuttle\|CREW OUTSIDE\|Pillbox\]\|White\|white" | grep -av "Bridge\]\|Cmd:" | sed 's/(requested by[^)]*)//' | cut -c12-24,30-260
