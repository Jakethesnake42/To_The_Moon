#!/bin/bash
# Stage 12 flight setup: everyone seated + belted, bags racked, checks done, then
#  b0 holding a cup, the host can still use the launch key past a standing passenger (P-04 between host and key)
#  b1 gyro switched off, launch: rough ride -10 for everyone aboard, once.
# Leaves the mission in Cruise (120 s) with P-04 re-seated and belted. Usage: s12_b_launch.sh [tag]
cd $(dirname $0); source s12_lib.sh
T=${1:-b}
M=$(mark); echo "MARK $M"
loads12
$B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
echo "--- b0 launch key past a standing passenger, cup in hand"
py "d.teleport('server',80,-800,0)"; sleep 1.0
py "p.use('server','PX_GibbyFizz')"; sleep 1.2
$B "server|PaxUnbelt P-04"; sleep 0.4; $B "server|PaxStand P-04"; sleep 1.5
py "d.teleport('server',-50,-1340,-90); px.place('P-04',-50,-1395,125,90)"; sleep 1.5
py "p.probe('server')"; sleep 0.3
py "p.use('server','PF_LaunchKey',0.4)"; sleep 1.5
py "d.key('server','LeftMouseButton')"; sleep 1.0
$B "server|PaxSeat P-04"; sleep 0.6; $B "server|PaxBelt P-04"; sleep 0.6
echo "--- b1 gyro off, launch"
py "p.go('server','PF_GyroToggle',60)"; sleep 1.2
py "p.use('server','PF_GyroToggle')"; sleep 1.2
$B "server|LaunchStatus"; sleep 0.5
py "d.teleport('server',-60,-1340,-90); d.teleport('client',0,-850,-90)"; sleep 1.2
py "s12.mood('before launch $T')"; sleep 0.5
$B "server|LaunchNow"; sleep 14
$B "server|PaxStatus"; sleep 0.5
$B "server|MissionStatus"; sleep 1
tail -n +$M $LOG | grep -a "LogPassengers.*\(mood\|PaxStatus\|rough\|gyro\)\|Use begin\|Use complete\|Use stop\|refus\|LogMission: Phase\|Gyro\|gyro\|PROBE\|probe\|hits\|S12\|Error" | grep -v "Bridge\]" | cut -c1-230
