#!/bin/bash
# F6b test 6 (one AUTO Cruise): a hull plate handed over close in. A: CabinStarboard Patched. The client faces the hull
# from 75 cm (CLOSE) aimed 80 cm to the side of the seat and is handed a plate: it should hold about 10 cm off the hull
# (PlateHoldClearanceCm), not pressed into it; then aim at the seat: it snaps flush. B: CabinPort Patched: the same, but
# the plate is turned back to front in the hands (flip_plate): aimed at the seat it should still snap, right way out.
# MODE=DIST: handed over straight on (SIDE=0) from 60, 75 and 90 cm (one zone each). MODE=NOJOB: the same on intact
# zones (no seat), so only the 10 cm hold clearance keeps the plate off the hull. HANDLE=1: the client lets the handed plate
# go and takes it back by a handle before the checks.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
$B "server|ShipDamage CabinStarboard Patched" "server|ShipDamage CabinPort Patched" "server|ShipDamage CargoHold Patched"; sleep 0.8
close() { # close <zone> <tag> [flip]
  local Z=$1 T=$2
  py "f6b.stand('server','$Z',260,60,-150); f6b.look('server','$Z')"
  py "f6b.stand('client','$Z',${CLOSE:-75},0,0,(0,0,${SIDE:-80}))"; sleep 0.8
  if [ "${HANDLE:-0}" = 1 ]; then # handed 2 m out, let go, taken back by a handle (the grab takes the point nearest the
    # ray's hit), then brought in under 1 m a step
    py "f6b.stand('client','$Z',220,0,0,(0,0,${SIDE:-80}))"; sleep 0.8; $B "client|RepairGive HullPlate"; sleep 1.5
    py "d.key('client','LeftMouseButton',0.15)"; sleep 0.8; py "f6b.look_handle('$Z','client',1)"; sleep 0.3
    py "d.key('client','LeftMouseButton',0.2)"; sleep 1.2
    py "f6b.stand('client','$Z',150,0,0,(0,0,${SIDE:-80}))"; sleep 0.6; py "f6b.stand('client','$Z',${CLOSE:-75},0,0,(0,0,${SIDE:-80}))"; sleep 1.2
  else
  echo "${T}_GIVE $(mark)"; $B "client|RepairGive HullPlate"; sleep 1.5
  fi
  py "f6b.log('$T held side ' + f6b.plate_gap('$Z')); f6b.log('$T held side client ' + f6b.plate_gap('$Z','client'))"
  [ "$3" = flip ] && { py "f6b.flip_plate('$Z')"; sleep 1.2; py "f6b.log('$T flipped ' + f6b.plate_gap('$Z'))"; }
  capl f6b_plate_close_${T}
  echo "${T}_AIM $(mark)"; py "f6b.look('client','$Z')"; py "f6b.track(lambda: f6b.plate_gap('$Z'), 2.5, 0.25, '$T')"; sleep 3.0
  py "f6b.log('$T end ' + f6b.plate_gap('$Z'))"; capl f6b_plate_close_${T}_aimed
  if [ "${BACKOFF:-0}" = 1 ] && ! since $M "$Z: plate .* seated" | grep -q .; then
    py "f6b.stand('client','$Z',150,0,0)"; sleep 0.8; py "f6b.log('$T backed off ' + f6b.plate_gap('$Z'))"
    py "f6b.stand('client','$Z',120,0,0)"; sleep 0.5; py "f6b.stand('client','$Z',100,0,0)"; sleep 1.0; py "f6b.log('$T pushed in ' + f6b.plate_gap('$Z'))"
  fi
  # let go 2 m out: next to the hull a Grab press with full hands grips the rail and keeps the plate (by design), and a
  # teleport to the next zone with the plate in hand drags it through the hull ("was through ... put back 452 cm")
  if ! since $M "$Z: plate .* seated" | grep -q .; then
    py "f6b.stand('client','$Z',150,0,0)"; sleep 0.5; py "f6b.stand('client','$Z',220,0,0)"; sleep 0.6
    py "d.key('client','LeftMouseButton',0.2)"; sleep 0.8
  fi
}
if [ "${MODE:-AB}" = AB ]; then
close CabinStarboard CLOSE_A
close CabinPort CLOSE_B flip
elif [ "${MODE}" = NOJOB ]; then # an intact zone (no seat to snap to): the 10 cm hold clearance alone
$B "server|ShipDamage CabinStarboard Intact" "server|ShipDamage CabinPort Intact"; sleep 0.8
SIDE=0 CLOSE=60 close CabinStarboard NOJOB_60
SIDE=0 CLOSE=90 close CabinPort NOJOB_90
else # MODE=DIST: straight on (SIDE=0) from 60, 75 and 90 cm, one zone each
SIDE=0 CLOSE=60 close CabinStarboard CLOSE_60
SIDE=0 CLOSE=75 close CabinPort CLOSE_75
SIDE=0 CLOSE=90 close CargoHold CLOSE_90
fi
$B "server|EvaStatus server"; sleep 0.6
jlog $M | grep -v "tether is not optional\|Draft\|TRK"; since $M "TRK\|CLOSE_\|FLIP" | grep -v "Bridge\]" | cut -c30-260
