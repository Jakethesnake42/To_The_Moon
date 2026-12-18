#!/bin/bash
# Stage 13 test 1: full passenger run to the depot (belted), AUTO docks; open the rear door, the client unbuckles all
# four; they walk out one by one through the inner door, the hold, the rear door and the archway. Shots of the walk.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
M0=$(mark); echo "T1 start mark $M0"
srun
echo "T1 docked $(mark)"; $B "server|PaxStatus"; sleep 1; ss
M1=$(mark)
py "d.teleport('server',-150,-520,90)"; sleep 1; py "p.use('server','PF_DoorLatch',1.8)"; sleep 2.8; py "p.use('server','PF_DoorButton_Inside',0.2)"; sleep 4
py "lt.lamps('door open')" 2>/dev/null
for id in P-01 P-02 P-03 P-04; do unbuckle client $id; done
py "d.teleport('client',-60,-1300,90); d.look_at('client',(0,-400,120),keep=True); d.teleport('server',-250,200,-110); d.look_at('server',(-20,-380,120),keep=True)"
for i in 1 2 3 4 5 6; do sleep 3; py "s13.paxpos('server','walk$i')"; done
capl s13_t1_walk
sleep 6; ss
since $M1 "PAXPOS" | cut -c50-300
echo "--- shore lines"; sl $M0 | tail -40
