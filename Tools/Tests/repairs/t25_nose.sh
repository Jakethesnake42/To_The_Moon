#!/bin/bash
# F5 test 25 (Nose seat cone 55 deg): the client carries a plate to the Nose hole looking DOWN at it (f5.aim at the hole
# point, or PITCH=<deg> forced); the hole opens and the plate must seat. If refused, prints the hint. Then the same with a press of E.
cd $(dirname $0); source f5_lib.sh
$B "server|MissionStart Cargo"; sleep 2
M=$(mark)
py "d.teleport('server', 100, -300, -90); f5.go('client', 'Nose', ${DIST:-95})"; sleep 1.2
$B "client|RepairGive Plate"; sleep 0.8
if [ -n "$PITCH" ]; then py "d.set_view('client', $PITCH, -90.0)"; else py "f5.aim('client', 'Nose')"; fi; sleep 0.8
py "c=d.pc('client'); r=c.get_control_rotation(); f5.log('client view pitch %.1f yaw %.1f at %s' % (r.pitch, r.yaw, f5._fmt(d.pawn('client').get_actor_location())))"; sleep 0.3
$B "server|ShipDamage Nose Holed"; sleep 2
cap5 nose_lookdown >/dev/null; cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs
py "f5.hold_e('client', 0.3)"; sleep 1
rlog $M | grep -v "back on its hook\|SAMPLE" | head -20
tail -n +$M $LOG | grep -a "Push the plate\|refus" | cut -c30-220 | head -5
rs | grep "Nose"
