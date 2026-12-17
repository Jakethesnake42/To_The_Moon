#!/bin/bash
# F5 test 8: CabinStarboard taped (RepairJob), client carries a plate on over the tape, host welds: Patched, tape gone.
cd $(dirname $0); source f5_lib.sh
Z=${Z:-CabinStarboard}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server', 100, -250); d.teleport('client', -100, -250)"; sleep 1    # far from the hole: no cork
$B "server|ShipDamage $Z Holed"; sleep 0.2; $B "server|RepairJob $Z tape"; sleep 1.5
py "f5.go('server', '$Z', 100, 45); f5.go('client', '$Z', 95, -30)"; sleep 1
$B "client|RepairGive Plate"; $B "server|RepairGive Welder"; sleep 1
py "f5.aim('client', '$Z')"; sleep 2
rs | grep -i "$Z"
py "h=f5.hole('$Z'); f5.aim('server', (h.x, h.y+12, h.z))"; sleep 0.4
py "f5.hold_e('server', 11)"; sleep 12
rs | grep -i "$Z"
rlog $M | grep -v "back on its hook\|Drive\] .* look_at\|SNAP\|\[F5\]"
