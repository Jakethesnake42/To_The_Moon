#!/bin/bash
# Stage 14d check F (2P PIE, Lvl_PassengerRun, Passenger run): denied shore leave. Everyone aboard, seated, belted; P-01
# unbelted (the control); jump to the Turnaround and sound the recall horn at once (twice): each passenger still belted
# loses 5 mood and says "But I wanted to see the sights!" once; P-01 does not.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-300; }
M=$(mark)
$B "server|EventBlowoutRoll off" "server|NavField off"; sleep 0.3
$B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1; $B "server|PaxUnbelt P-01"; sleep 1
J=$(mark); $B "server|MissionJump ShoreLeave"; waitlog $J "shore clock runs\|Shore leave" 20 >/dev/null; sleep 2
since $J "Phase \|Turnaround" | head -3
H=$(mark); $B "server|ShoreHorn"; sleep 3; $B "server|ShoreHorn"; sleep 3
since $H "RECALL HORN\|Recall horn\|denied shore leave\|see the sights\|ShoreHorn" | cut -c1-200
echo "sights lines: $(tail -n +$H $LOG | grep -a 'see the sights' | grep -ac 'LogPassengers: [A-Z].*: \"But')"
echo "DONE $(mark)"
