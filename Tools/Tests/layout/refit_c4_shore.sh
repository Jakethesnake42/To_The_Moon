#!/bin/bash
# Cabin refit C4: shore leave from every row (after shore/s13_row3.sh). At the home depot: P-01 in 1A, P-02 in 2A,
# P-03 in 3A, P-04 in 3B (PaxSeat, not belted: belted passengers never go ashore),
# MissionJump ShoreLeave (the cargo door is open after MissionStart; pressing its button shuts it). Each passenger's walk out (PT lines, nobody stuck), the s13 NavMesh checks
# (run, stands, back, the cabin grid), then the horn with everyone told to come Back: all four back in their own seats.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Passenger"; sleep 1.5; $B "server|PaxAboard All"; sleep 2
for s in "P-01 1A" "P-02 2A" "P-03 3A" "P-04 3B"; do $B "server|PaxSeat $s"; sleep 0.5; done
py "d.teleport('client',-60,-1300,90)"; sleep 0.5
py "d.teleport('server',60,-2100,90)"; sleep 1   # the cargo door is already open after MissionStart at the home dock: don't touch it
$B "server|MissionJump ShoreLeave"; py "s13.paxtrack(40,2.0,'RFO')"; sleep 42
echo "== out"; tail -n +$M $LOG | grep -a "Shore leave starts\|sets off\|off the NavMesh\|stuck\|no way\|PT RFO\|free time" | grep -av Bridge | cut -c30-230 | head -60
S=$(mark)
py "s13_nav.run(); s13_nav.stands(); s13_nav.back()"; sleep 6
py "s13_nav.grid(-200, 200, -2460, -1620, 20, tag='cabin at the depot')"; sleep 4
tail -n +$S $LOG | grep -a "S13NAV" | grep -av "Bridge\|  OK  " | cut -c45-200
$B "server|PaxAshore All"; sleep 2
H=$(mark); $B "server|PaxBehaviour All Back"; sleep 0.3; $B "server|ShoreHorn"; sleep 0.5; py "s13.paxtrack(40,2.5,'RFB')"
waitlog $H "All aboard!" 70 >/dev/null; sleep 14; py "s13.paxpos('server','rfend')"; sleep 1
echo "== back"; tail -n +$H $LOG | grep -a "sat in\|off the NavMesh\|stuck\|All aboard\|Phase 9\|PAXPOS rfend" | grep -av Bridge | cut -c30-230 | head -30
$B "server|PaxStatus"; sleep 1; tail -n 40 $LOG | grep -a "PaxStatus: Passengers" | tail -1 | cut -c60-260
