#!/bin/bash
# F5 test 13 (for the lag pass): hole opened with both players far away and taped at once (no leak, no cork); host
# carries the plate on, the CLIENT welds (10 s). Checks: seated on both machines, one weld, welds this run 1,
# corrections only counted after the teleports have settled.
cd $(dirname $0); source f5_lib.sh
Z=${Z:-CabinStarboard}; H=${H:-server}; WD=${WD:-client}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
$B "client|p.NetShowCorrections 1"
py "d.teleport('server', 100, -250); d.teleport('client', -100, -250)"; sleep 1.5
$B "server|ShipDamage $Z Holed"; sleep 0.2; $B "server|RepairJob $Z tape"; sleep 1.5
py "f5.go('$H', '$Z', 95, -30); f5.go('$WD', '$Z', 100, 45)"; sleep 2
$B "$H|RepairGive Plate"; $B "$WD|RepairGive Welder"; sleep 1.5
N=$(mark)
py "f5.aim('$H', '$Z')"; sleep 2.5
py "f5.snap('seated')"; sleep 0.3
py "h=f5.hole('$Z'); f5.aim('$WD', (h.x, h.y+12, h.z))"; sleep 0.4
py "f5.hold_e('$WD', 11.5)"; sleep 5
[ -n "$CAP" ] && cap5 ${CAP}_midweld
sleep 8
rs | grep -i "$Z\|welds this run"
echo "corrections after settle: $(corr $N)"
tail -n +$N $LOG | grep -a "SNAP seated" -A 30 | grep "world\|seated=True"
rlog $M | grep -v "back on its hook\|Drive\] .* look_at\|SNAP\|\[F5\]"
