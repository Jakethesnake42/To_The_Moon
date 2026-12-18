#!/bin/bash
# Stage 13 tests 7 and 6: a fresh shore leave by MissionJump (unbelted, they walk out), free time, then
#  7) two sent to their seats, the Shore Leave timer expired (MissionExpire): fee 200 once, -10 each for the two ashore;
#  6) one more seated, depart by the launch key with Fitch ashore: 3 s buzzer + reason, tug line 400, fare 0, Furious.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
M0=$(mark)
$B "server|MissionStart Passenger"; sleep 1.5; $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|MissionJump ShoreLeave"; sleep 2
waitlog $M0 "free time starts" 60 >/dev/null; sleep 2; $B "server|PaxAshore All"; sleep 2; ss
M7=$(mark); echo "T7 mark $M7"
$B "server|PaxToShip P-01"; $B "server|PaxToShip P-02"; sleep 1.5
$B "server|MissionExpire"; sleep 3; $B "server|MissionExpire"; sleep 8
echo "--- T7 lines"; tail -n +$M7 $LOG | grep -a "Fee recorded\|Late back\|late back\|timer ran out\|mood -10\|Expire\|expire" | grep -av Bridge | cut -c30-260
ss | head -1
M6=$(mark); echo "T6 mark $M6"
$B "server|PaxToShip P-03"; sleep 1.5; $B "server|RefuelFill 100"; sleep 1
py "d.teleport('client',0,-900,90); p.go('server','PF_LaunchKey')"; sleep 1.2
py "p.use('server','PF_LaunchKey',4.0)"; sleep 7
echo "--- T6 lines"; tail -n +$M6 $LOG | grep -a "ashore\|Ashore\|buzz\|Buzz\|Tug\|tug\|Furious\|fare\|Fare\|Fee recorded\|Depart\|depart\|Phase\|Payout\|refused\|Ready" | grep -av "Bridge\|PaxShoreStatus" | cut -c30-260 | head -30
$B "server|PayoutStatus"; sleep 1.5; tail -n +$M6 $LOG | grep -a "PayoutStatus\|Payout\]\|NET\|Net\|tug\|Tug\|Fitch" | grep -av Bridge | cut -c30-260 | tail -25
