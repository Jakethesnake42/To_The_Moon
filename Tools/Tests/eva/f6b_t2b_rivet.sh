#!/bin/bash
# F6b test 2b (one AUTO Cruise). The held plate can't reach the snap cone outside (it faces into the hull: see the report),
# so it is seated with the debug "EvaJob <Zone> seat". A: CabinPort Patched, solo: clamps after 2 s, then the rivet gun
# (battery 12 -> 8), 4 rivets, Fixed (Riveted). B: CargoHold Patched, two players: the client holds the seated plate, the
# server rivets at once (before the 2 s clamps).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
py "f6b.stand('client','CabinPort',100,0,0)"; py "f6b.stand('server','CabinPort',230,40,-150)"; sleep 1.0
$B "server|ShipDamage CabinPort Patched" "server|ShipDamage CargoHold Patched"; sleep 0.8
echo "A_SEAT $(mark)"; $B "client|RepairGive HullPlate"; sleep 0.8; py "f6b.look('client','CabinPort')"; sleep 0.4
$B "client|EvaJob CabinPort seat"; py "f6b.go_plate('CabinPort', 3.0, 0.5, 'SEAT')"; sleep 0.8; py "f6b.look('server','CabinPort')"; capl f6b_rivet_seated; sleep 2.2
echo "A_RIVET $(mark)"; $B "client|RepairGive RivetGun"; sleep 1.0; py "f6b.look('client','CabinPort')"; sleep 0.3
for i in 1 2 3 4; do echo "R$i $(mark)"; py "d.key('client','E',1.7)"; sleep 2.1; [ $i = 3 ] && capl f6b_riveting; done
sleep 0.8; capl f6b_rivet_done
echo "B_TWO $(mark)"; py "f6b.stand('client','CargoHold',100,0,-30); f6b.stand('server','CargoHold',100,0,40)"; sleep 1.0
$B "server|RepairGive RivetGun"; sleep 0.3; $B "client|RepairGive HullPlate"; sleep 0.8; py "f6b.look('client','CargoHold')"; sleep 0.3
$B "client|EvaJob CargoHold seat"; sleep 0.3; echo "B_RIVET $(mark)"; py "f6b.look('server','CargoHold'); d.key('server','E',1.7)"; sleep 2.0
py "d.key('server','E',1.7)"; sleep 2.1; capl f6b_rivet_two
$B "server|ShipDamageStatus server" "client|ShipDamageStatus"; sleep 1
jlog $M | grep -v "tether is not optional\|Draft\|TRK" ; since $M "TRK" | cut -c30-260 | head -8
