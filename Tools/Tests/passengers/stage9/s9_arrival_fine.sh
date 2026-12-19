#!/bin/bash
# Stage 9: a refuser jettisoned by the lever (s9_t2_refuse.sh, NOWAIT), then AUTO flies on and docks for real (NavFuel 100,
# up to 360 s). Is the jettisoned stowaway fined 400 by depot security at the clamp? (The refuser chain in
# Docs/PassengerExtras_Plan.md section 6 is bounty 200 - recharge 100 = +100, no fine.) Prints the stowaway's lines from the
# jettison to the clamp and PayoutStatus.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh
M=$(mark); echo "MARK $M"
FRESH=1 NOWAIT=1 LAGTAG=_arr bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_t2_refuse.sh > /dev/null 2>&1; echo "REFUSE done"
$B "server|NavFuel 100"; waitlog $M "clamps close" 360 >/dev/null; echo "DOCKED"; sleep 5
$B "server|OutsideStatus" "server|TicketStatus" "server|PayoutStatus"; sleep 2
tail -n +$M $LOG | grep -a "\[Lever\]\|Depot security\|by depot security\|reel\|Reel\|ADRIFT\|rescued\|clamps close\|Phase [67]\|Nobody: \(ADRIFT\|Inside\)\|Stowaway S-01\|bounty" | grep -av "Bridge\]" | cut -c12-24,40-250 | tail -30
