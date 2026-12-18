#!/bin/bash
# F7 retest: DockRefuse, then the hull reaches 0 (TOWED) within the 6 s before Payout. Expect "the ship went TOWED during
# the refusal: no returned-to-sender fees", no "Returned to sender" fee lines, the tow fee. RUN=Passenger for bags and
# passengers.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M RUN=${RUN:-Cargo}"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
toarrive $M 150; echo "ARRIVE $(mark)"
waitlog $M "Phase Turnaround -> BackIn" 60; sleep 2
R=$(mark); $B "server|DockRefuse"; sleep 1
for Z in EngineBay CargoHold CabinPort CabinStarboard Nose Antenna ThrusterLeft ThrusterRight; do $B "server|ShipDamage $Z Holed"; sleep 0.2; done
waitlog $M0 "Phase.*Payout" 20; sleep 3
capl f7r_towref_results
since $R "refus\|Refus\|TOWED\|Hull at 0\|Returned to sender\|returned to sender\|Fee recorded\|LogPayout\|Results line" | grep -av "Bridge\]" | awk '!s[$0]++' | cut -c30-280 | head -40
