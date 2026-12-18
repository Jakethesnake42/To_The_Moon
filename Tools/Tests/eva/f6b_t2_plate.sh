#!/bin/bash
# F6b test 2 (one AUTO Cruise): the hull plate. The plate is brought in from 2 m (f6b_plate_in.sh), so the real
# aim-and-push snap is tested. A: CabinPort Holed: the plate won't seat, it is blown off spinning (tracked on both
# machines). B: CabinStarboard Patched, solo: snap, clamps after 2 s, rivet gun 12 -> 8, 4 rivets, Fixed (Riveted).
# C: CargoHold Patched, two players: the client holds the plate on, the server rivets at once (before the clamps).
# D: CargoHold Patched: the client seats a plate; the host (empty hands, outside) takes hold of the seated plate (a prop
# in the grab ray beats the rail grip), by a handle unless HANDLE=0; the client lets go, takes the rivet gun and rivets
# while the host holds it on.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_plate_in.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
# PART=AB (default), C or D: the three parts don't fit one AUTO Cruise (about 57 s before Docking hauls everyone in)
PART=${PART:-AB}
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
$B "server|ShipDamage CabinPort Holed" "server|ShipDamage CabinStarboard Patched" "server|ShipDamage CargoHold Patched"; sleep 0.8
if [ "$PART" = AB ]; then
echo "A_HOLED $(mark)"; py "f6b.stand('server','CabinPort',260,90,-140); f6b.look('server','CabinPort')"
plate_in client CabinPort; py "f6b.go_plate('CabinPort', 4.0, 0.25, 'HOLED')"; sleep 1.2; capl f6b_plate_blownoff; sleep 3.2
echo "B_SOLO $(mark)"; py "f6b.stand('server','CabinStarboard',230,60,140); f6b.look('server','CabinStarboard')"
plate_in client CabinStarboard; py "f6b.go_plate('CabinStarboard', 3.0, 0.25, 'SNAP')"; sleep 1.0; capl f6b_plate_snapped; sleep 2.4
echo "B_RIVET $(mark)"; $B "client|RepairGive RivetGun"; sleep 1.0; py "f6b.stand('client','CabinStarboard',100,0,0)"; sleep 0.6
for i in 1 2 3 4; do echo "R$i $(mark)"; py "f6b.look('client','CabinStarboard'); d.key('client','E',1.7)"; sleep 2.1; [ $i = 3 ] && capl f6b_riveting; done
sleep 0.8; capl f6b_rivet_done
fi
if [ "$PART" = C ]; then
echo "C_TWO $(mark)"; py "f6b.stand('server','CargoHold',95,0,70)"; sleep 0.5; $B "server|RepairGive RivetGun"; sleep 0.6
S=$(mark); plate_in client CargoHold; waitlog $S "CargoHold: plate .* seated" 8
echo "C_RIVET $(mark)"; py "f6b.look('server','CargoHold'); d.key('server','E',1.7)"; sleep 1.2; capl f6b_rivet_two; sleep 0.9
for i in 2 3 4; do py "f6b.look('server','CargoHold'); d.key('server','E',1.7)"; sleep 2.1; done
fi
if [ "$PART" = D ]; then
echo "D_SEAT $(mark)"; py "f6b.stand('server','CargoHold',95,0,70)"; sleep 0.3
S=$(mark); py "f6b.track(lambda: f6b.plate_gap('CargoHold'), 9.0, 0.5, 'DSEAT')"; plate_in client CargoHold; waitlog $S "CargoHold: plate .* seated" 8
# the host takes the plate by a handle (HANDLE=1, default) or at its centre (HANDLE=0)
if [ "${HANDLE:-1}" = 1 ]; then echo "D_TAKE $(mark)"; py "f6b.look_handle('CargoHold','server',${HSIDE:-1})"; else echo "D_TAKE $(mark)"; py "f6b.look('server','CargoHold',2,0,0)"; fi
sleep 0.35; py "f6b.aim_report('server'); d.key('server','LeftMouseButton',0.2)"; sleep 0.4
# LETKEY: next to the hull Grab (LMB) with full hands grips the rail and keeps the plate, so Throw (RMB) lets go
echo "D_LETGO $(mark)"; py "d.key('client','${LETKEY:-RightMouseButton}',0.2)"; sleep 0.4; $B "server|EvaStatus server"; sleep 0.3; capl f6b_plate_crewmate_holds
echo "D_RIVET $(mark)"; $B "client|RepairGive RivetGun"; sleep 1.0; py "f6b.stand('client','CargoHold',100,${RUP:-0},${RSIDE:--60})"; sleep 0.6
for i in 1 2 3 4; do py "f6b.look('client','CargoHold'); d.key('client','E',1.7)"; sleep 2.1; done
fi
$B "server|ShipDamageStatus server" "client|ShipDamageStatus"; sleep 1
jlog $M | grep -v "tether is not optional\|Draft\|TRK"; since $M "TRK" | cut -c30-200
