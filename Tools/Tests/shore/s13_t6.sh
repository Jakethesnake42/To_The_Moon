#!/bin/bash
# Stage 13 test 6: one passenger ashore at departure. Fresh shore leave (MissionJump), free time, the horn, three sent to
# their seats (after the horn nobody is sent out again), Depart: the tug line once (400), that fare 0, Furious; results shot.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
M0=$(mark)
$B "server|MissionStart Passenger"; sleep 1.5; $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|MissionJump ShoreLeave"; sleep 2
waitlog $M0 "free time starts" 60 >/dev/null; sleep 2; $B "server|PaxAshore All"; sleep 2
$B "server|PaxBehaviour All Back"; sleep 0.5; $B "server|ShoreHorn"; sleep 2
$B "server|PaxToShip P-01"; $B "server|PaxToShip P-02"; $B "server|PaxToShip P-03"; $B "server|PaxBehaviour P-04 Stubborn"; sleep 2
$B "server|RefuelFill 100"; sleep 1; ss
M6=$(mark); echo "T6 mark $M6"
py "d.teleport('server',0,-1300,-90); d.teleport('client',0,-1000,-90)"; sleep 1
$B "server|Depart"; sleep 5
tail -n +$M6 $LOG | grep -av "Bridge\|PaxShoreStatus\|LogAudio\|enjoying" | grep -a "Tug\|tug\|Fee recorded\|Depart\|Phase\|Run summary\|PASSENGER\|fare\|Fare" | cut -c30-260
$B "server|PayoutStatus"; sleep 1.5; tail -n +$M6 $LOG | grep -a "LogPayout" | grep -a -i "fitch\|ploom\|vandersnoot\|kowalski\|tug\|fare\|NET" | cut -c30-260 | tail -12
