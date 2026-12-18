#!/bin/bash
# F6b round 4 test 19 (one AUTO Cruise): the let-go hint on the wrist strip (shots, the strip is drawn on the HUD only).
# Client outside at CargoHold, host beside the job. Shots (f6b4_letgo_*): empty (no hint), tethered with the mallet
# ("... | [RMB] let go"), seat (the client holds a seated plate: "HOLD IT ON TILL THE CLAMPS BITE, OR [RMB] LET GO",
# the host sees "CLAMPS..."), rivet (clamps bitten, still holding: "RIVET 0/4 | [RMB] let go"), adrift (EvaUnclip, the
# mallet in hand: "ADRIFT: ... | [RMB] let go"), adrift_empty.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_plate_in.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
$B "server|ShipDamage CargoHold Patched"; sleep 0.8
py "f6b.stand('server','CargoHold',95,0,70); f6b.look('server','CargoHold')"; sleep 0.3
py "f6b.stand('client','CargoHold',150,25,0); f6b.look('client','CargoHold')"; sleep 1.0
echo "EMPTY $(mark)"; capl f6b4_letgo_empty
# the plate first (about 45 s of Cruise left; a mallet dangling from the belt first kept the plate from seating for 22 s)
S=$(mark); PIN=${PIN:-100} plate_in client CargoHold; waitlog $S "CargoHold: plate .* seated" 10 >/dev/null; sleep 0.3
echo "SEAT $(mark)"; capl f6b4_letgo_seat
waitlog $S "clamps bite" 6 >/dev/null; sleep 0.4
echo "RIVET $(mark)"; capl f6b4_letgo_rivet
py "d.key('client','RightMouseButton',0.2)"; sleep 0.6
py "f6b.stand('client','CargoHold',150,25,0); f6b.look('client','CargoHold')"; sleep 0.4
$B "client|RepairGive Mallet"; sleep 1.2; py "f6b.look('client','CargoHold')"; sleep 0.5
echo "TETHERED $(mark)"; capl f6b4_letgo_tethered
$B "client|EvaUnclip"; sleep 1.0
echo "ADRIFT $(mark)"; capl f6b4_letgo_adrift
py "d.key('client','RightMouseButton',0.2)"; sleep 0.8
echo "ADRIFT_EMPTY $(mark)"; capl f6b4_letgo_adrift_empty
since $M "Phase \|seated\|clamps bite\|Grab\] \|unclipped\|Lanyard" | grep -v "Bridge\]" | cut -c30-250
