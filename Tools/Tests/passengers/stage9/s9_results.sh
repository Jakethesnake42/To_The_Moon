#!/bin/bash
# Stage 9 results shot: one run with a buy (s9_t1_buy.sh) and a refusal jettisoned by the lever (s9_t2_refuse.sh, a second
# stowaway, NOWAIT), then MissionJump Payout: shot s9_results and the PayoutStatus lines (walk-up fare, bounty, recharge).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh
M=$(mark); echo "MARK $M"
PFX=_res bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_t1_buy.sh > /dev/null 2>&1; echo "BUY done"
FRESH=0 NOWAIT=1 LAGTAG=_res bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_t2_refuse.sh > /dev/null 2>&1; echo "REFUSE done"
sleep 2; $B "server|MissionJump Payout"; sleep 4
py "d._lookers.clear()"; cap9 s9_results
$B "server|PayoutStatus"; sleep 1.5
tail -n +$M $LOG | grep -a "bought a walk-up\|\[Lever\]\|Fee recorded\|PayoutStatus\|Walk-up\|walk-up fare\|ounty\|echarge" | grep -av "Bridge\]" | cut -c40-300 | tail -40
