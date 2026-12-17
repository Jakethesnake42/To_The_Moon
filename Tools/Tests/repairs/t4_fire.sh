#!/bin/bash
# F5 test 4: CabinPort hole + fire. Plate and tape refused; extinguisher bursts 1 s on / 2 s off never put it out; 4 s
# continuous does; recoil sampled (server and client copies of the client pawn); spray to empty (Pfft).
cd $(dirname $0); source f5_lib.sh
Z=${Z:-CabinPort}; W=${W:-client}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server', 0, -300, yaw=-90)"; sleep 0.3
$B "$W|RepairGive Plate"; sleep 0.8
py "f5.go('$W', '$Z', 95)"; sleep 1.2
py "f5.aim('$W', '$Z')"; sleep 0.5
$B "server|ShipDamage $Z Fire"; sleep 0.3; $B "server|ShipDamage $Z Holed"; sleep 2.5
[ -n "$CAP" ] && cap5 ${CAP}_plate_refused
$B "$W|RepairGive Tape"; sleep 1
py "f5.aim('$W', '$Z')"; sleep 0.3
py "f5.hold_e('$W', 3.5)"; sleep 1.5
[ -n "$CAP" ] && cap5 ${CAP}_tape_refused
sleep 2.5
$B "server|ShipDamage $Z Dented"; sleep 0.5     # close the hole (the fire stays): no leak pull while spraying
py "d.key('$W','SpaceBar',0.2)"; sleep 1.5       # wriggle free if corked
py "fp=f5.fire_point('$Z'); d.teleport('$W', fp.x + (200 if fp.x < 0 else -200), fp.y)"; sleep 1.2
$B "$W|RepairGive Extinguisher"; sleep 1
py "f5.aim('$W', f5.fire_point('$Z'))"; sleep 0.5
for i in 1 2 3 4; do py "f5.hold_e('$W', 1.0)"; sleep 3; done
rs | grep -i "$Z\|Extinguisher"
py "f5.snap('after bursts')"; sleep 0.3
py "f5.aim('$W', f5.fire_point('$Z'))"; sleep 0.5
py "f5.sample(('client',), 6.0, 0.1, 'spray')"; py "f5.hold_e('$W', 5.0)"; sleep 2.2
[ -n "$CAP" ] && cap5 ${CAP}_foamjet
sleep 4.5
rs | grep -i "$Z\|Extinguisher"
[ -n "$CAP" ] && cap5 ${CAP}_out_steam
py "f5.hold_e('$W', ${EMPTY:-9})"; sleep $(( ${EMPTY:-9} + 1 ))
py "f5.hold_e('$W', 1.0)"; sleep 0.4
$B "client|au.Debug.ListWaves"; sleep 1.5
rs | grep -i "Extinguisher"
rlog $M | grep -v "back on its hook\|Drive\] .* look_at\|SNAP\|SAMPLE"
