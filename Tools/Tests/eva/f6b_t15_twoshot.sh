#!/bin/bash
# F6b shot (one AUTO Cruise): two crew holding one hull plate, for Jake. The client seats a plate on CargoHold (plate_in,
# PIN 100) and keeps hold; the host floats OUT cm out and SIDE cm along the hull, grabs the nearer handle, then turns a
# little to frame the client and the plate. capl f6b3_two_hold (both views).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_plate_in.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
$B "server|ShipDamage CargoHold Patched"; sleep 0.6
py "f6b.stand('server','CargoHold',${OUT:-140},${HUP:-0},${SIDE:-110})"; sleep 0.3
S=$(mark); PIN=100 plate_in client CargoHold; waitlog $S "CargoHold: plate .* seated" 8
py "f6b.look_handle('CargoHold','server',${HSIDE:-1})"; sleep 0.35; py "f6b.aim_report('server',250); d.key('server','LeftMouseButton',0.2)"; sleep 0.6
py "c=d.server_pawn('client').get_actor_location(); h=f6b.handle_point('CargoHold','server',${HSIDE:-1}); d.look_at('server',((c.x+h.x)/2,(c.y+h.y)/2,(c.z+h.z)/2+20),keep=True)"
py "c=d.server_pawn('server').get_actor_location(); d.look_at('client',(c.x,c.y,c.z+40),keep=True)"; sleep 0.8
capl f6b3_two_hold
$B "server|EvaStatus server"; sleep 0.4
since $M "CargoHold: \|Grab\] .*HullPlate\|AIM\|plates 4 known\|was through" | grep -v "Bridge\]" | cut -c30-220
