#!/bin/bash
# F5 test 3 (CabinStarboard): host holds E on a crooked seated plate (square, 10 s rate) while the client welds; host lets go
# (crooked again); same-zone hit mid-weld (plate off, progress 0); re-weld then `ShipDamage <Z> Fixed` mid-weld (plate back).
cd $(dirname $0); source f5_lib.sh
Z=${Z:-CabinStarboard}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
$B "client|RepairGive Plate"; sleep 0.8
py "f5.go('client', '$Z', 95, -30); f5.go('server', '$Z', 100, 45)"; sleep 1.2
py "f5.aim('client', '$Z')"; sleep 0.8
$B "server|ShipDamage $Z Holed"; sleep 1.5
py "f5.grab('client')"; sleep 1.5      # let go -> crooked
$B "client|RepairGive Welder"; sleep 1
py "h=f5.hole('$Z'); f5.aim('server', (h.x, h.y+24, h.z-18)); f5.aim('client', '$Z')"; sleep 0.4
py "f5.hold_e('server', 4.0)"; sleep 0.6
py "f5.hold_e('client', 6.5)"; sleep 1.6
[ -n "$CAP" ] && cap5 ${CAP}_heldE
sleep 2; rs | grep -i "$Z"; sleep 2.2
rs | grep -i "$Z"
$B "server|ShipHit $Z"; sleep 1.5
rs | grep -i "$Z"
sleep 1.5
py "f5.aim('client', '$Z')"; sleep 0.4
py "f5.hold_e('client', 4)"; sleep 3
rs | grep -i "$Z"
$B "server|ShipDamage $Z Fixed"; sleep 2
py "f5.snap('after fixed')"; sleep 0.5
rs | grep -i "plate\|$Z"
rlog $M | grep -v "back on its hook\|Drive\] .* look_at\|SNAP"
tail -n +$M $LOG | grep -a "SNAP after fixed" -A 30 | grep "world\|Plate"
