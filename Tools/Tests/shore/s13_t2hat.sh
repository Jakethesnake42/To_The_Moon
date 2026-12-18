#!/bin/bash
# Stage 13 test 2 + hat trip. Belted run jumped to Cruise, the client seals the inner door in flight (the wheel only works
# in Flight), jump to Shore Leave: the inner door stays sealed. Unbuckle P-01: she waits at the inner door and knocks
# every 4 s (-2 mood per 20 s). Unseal: she carries on. Then HatChance 1 (in memory, put back after): P-01 comes back
# (forced Back) and goes out again once ("I left my hat ...").
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
M0=$(mark)
$B "server|MissionStart Passenger"; sleep 1.5; $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1
py "d.teleport('server',0,-2100,-90); d.teleport('client',0,-1480,-90)"; sleep 1
$B "server|MissionJump Cruise"; sleep 4
py "f6.use('client','EVA_Wheel_Room',3.8)"; sleep 5
py "lt.lamps('sealed')"; sleep 0.5
$B "server|MissionJump ShoreLeave"; sleep 5
py "lt.lamps('at shore')"; sleep 0.5
since $M0 "LAMPS\|Wheel\|wheel\|seal" | grep -av Bridge | cut -c40-200 | head -8
M2=$(mark); echo "T2 mark $M2"
unbuckle client P-01
py "d.teleport('client',150,-1300,90)"; sleep 26
py "s13.paxpos('server','knock')"; sleep 0.5
echo "--- knock lines"; tail -n +$M2 $LOG | grep -a "Ploom\|PAXPOS" | grep -av "Bridge\|PaxShore" | cut -c40-220 | head -14
M3=$(mark)
py "d.teleport('client',0,-1480,-90)"; sleep 1; py "f6.use('client','EVA_Wheel_Room',3.0)"; sleep 8
py "lt.lamps('unsealed'); s13.paxpos('server','after')"; sleep 0.5
echo "--- unseal"; tail -n +$M3 $LOG | grep -a "Ploom\|PAXPOS\|LAMPS\|Use begin\|Use complete\|refused" | grep -av "Bridge\|PaxShore" | cut -c40-220 | head -12
