#!/bin/bash
# F6b round 5 test 23 (one AUTO Cruise): a plate pushed at a seat with the mallet dangling from the belt in front of
# the walker. Round 4: the plate held 100 cm off didn't seat for 22 s. The client takes the mallet, lets go of it with a
# Throw tap (it hangs on its lanyard), then brings a plate in (f6b_plate_in.sh, PIN 100). Pass: "seated" within a few
# seconds of the pin; the mallet's distance to the plate is logged. Shot f6b5_plate_mallet.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_plate_in.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.2
$B "server|ShipDamage CargoHold Patched"; sleep 0.6
py "f6b.stand('client','CargoHold',150,25,0); f6b.look('client','CargoHold')"; sleep 0.8
$B "client|RepairGive Mallet"; sleep 1.2; py "f6b.look('client','CargoHold')"; sleep 0.4
py "d.key('client','RightMouseButton',0.1)"; sleep 1.5
S=$(mark); PIN=${PIN:-100} plate_in client CargoHold; echo "PIN $(mark)"
py "f6b.track(lambda: 'mallet %s | plate gap %s' % (f6b.tool_line('Mallet','client'), f6b.plate_gap('CargoHold')), 6.0, 0.5, 'PM')"
waitlog $S "CargoHold: plate .* seated" 12 >/dev/null; echo "SEATED $(mark)"; sleep 0.4; capl f6b5_plate_mallet
since $M "let go of\|was handed\|seated\|clamps bite\|^PIN\|Lanyard" | grep -v "Bridge\]" | cut -c1-230
since $S "TRK PM" | head -4 | cut -c30-260
