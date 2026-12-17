#!/bin/bash
# F5 test 2: client solo on CabinPort: carry plate on (held square), let go (crooked), weld alone (20 s).
# Kicks (ShipHit Nose) at ~30 % and ~60 % of the weld: below the tack the stuck plate falls (and is sucked back), above it stays.
cd $(dirname $0); source f5_lib.sh
Z=${Z:-CabinPort}; W=${W:-client}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server', 0, -350)"; sleep 0.3
$B "$W|RepairGive Plate"; sleep 0.8
py "f5.go('$W', '$Z', 95)"; sleep 1.2
py "f5.aim('$W', '$Z')"; sleep 0.8
$B "server|ShipDamage $Z Holed"; sleep 2
py "f5.snap('seated square')"; sleep 0.3
py "f5.grab('$W')"; sleep 2      # let go -> crooked
py "f5.snap('let go')"; sleep 0.3
[ -n "$CAP" ] && cap5 ${CAP}_crooked
$B "$W|RepairGive Welder"; sleep 1
py "f5.aim('$W', '$Z')"; sleep 0.5
T0=$(date +%s.%N)
py "f5.hold_e('$W', 7.5)"; sleep 6.3
$B "server|ShipHit Nose"; sleep 1.2        # ~30 %: the stuck plate falls and is sucked back on
$B "server|ShipDamage Nose Intact"
py "f5.snap('after kick 1')"; sleep 1.5
py "f5.aim('$W', '$Z')"; sleep 0.3
py "f5.hold_e('$W', 16)"; sleep 7.2        # 30 % -> ~63 %
[ -n "$CAP" ] && cap5 ${CAP}_midweld
$B "server|ShipHit Nose"; sleep 1.2        # ~63 %: tacked, stays
$B "server|ShipDamage Nose Intact"
py "f5.snap('after kick 2')"; sleep ${TAIL:-10}
py "f5.snap('end')"; sleep 0.5
rlog $M | grep -v "back on its hook\|Drive\] .* look_at\|SNAP"
