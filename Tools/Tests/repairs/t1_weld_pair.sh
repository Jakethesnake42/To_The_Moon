#!/bin/bash
# F5 test 1: client fetches a plate off the rack and holds it on the CabinStarboard hole; host welds with the welder (10 s).
cd $(dirname $0); source f5_lib.sh
Z=${1:-CabinStarboard}; HOLDER=${2:-client}; WELDER=${3:-server}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server', 0, -700); d.teleport('client', 60, -900)"; sleep 1
$B "server|ShipDamage $Z Holed"; sleep 1
py "d.teleport('$HOLDER', 60, -900)"; sleep 1.2
py "f5.grab('$HOLDER', f5.tools('server','PatchPlate')[2])"; sleep 1.5
py "f5.snap('after grab')"; sleep 0.3
py "f5.go('$HOLDER', '$Z', 95); f5.aim('$HOLDER', '$Z')"; sleep 2.5
py "f5.snap('after seat')"; sleep 0.3
$B "$WELDER|RepairGive Welder"; sleep 1
py "f5.go('$WELDER', '$Z', 120, 70)"; sleep 1.2
py "f5.aim('$WELDER', '$Z')"; sleep 0.5
py "f5.hold_e('$WELDER', 11.5)"; sleep 4
[ -n "$CAP" ] && cap5 ${CAP}_midweld
sleep 9
py "f5.snap('after weld')"; sleep 0.5
rlog $M
