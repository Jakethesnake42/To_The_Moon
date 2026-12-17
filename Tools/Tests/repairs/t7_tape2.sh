#!/bin/bash
# F5 test 7: tape on the Nose (RepairJob), a hit elsewhere peels it at once; tape again, the client seats a plate over the
# tape and the host welds it: Patched, tape gone.
cd $(dirname $0); source f5_lib.sh
Z=${Z:-Nose}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server', 120, -700, yaw=-90); d.teleport('client', 0, -900, yaw=-90)"; sleep 1
$B "server|ShipDamage $Z Holed"; sleep 0.3; $B "server|RepairJob $Z tape"; sleep 1.5
$B "server|ShipHit CabinStarboard"; sleep 1.5
$B "server|RepairJob $Z tape"; sleep 1.5
$B "client|RepairGive Plate"; sleep 0.8
py "f5.go('client', '$Z', 95, -35)"; sleep 1.2
py "f5.aim('client', '$Z')"; sleep 2
[ -n "$CAP" ] && cap5 ${CAP}_plate_over_tape
$B "server|RepairGive Welder"; sleep 0.8
py "f5.go('server', '$Z', 100, 40)"; sleep 1.2
py "f5.aim('server', '$Z')"; sleep 0.4
py "f5.hold_e('server', 11)"; sleep 12
rs | grep -i "$Z"
rlog $M | grep -v "back on its hook\|Drive\] .* look_at\|SNAP\|go Nose"
