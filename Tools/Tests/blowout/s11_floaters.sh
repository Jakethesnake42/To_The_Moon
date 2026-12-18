#!/bin/bash
# Stage 11 art check 5: floaters at 5, 10 and 15 m behind the rear door, seen from the doorway (the host) and from the
# hold (the client). P-01..P-03 ejected (PaxEject, cause Event), then placed at Y +100 / +600 / +1100 (the door plane is
# Y -400) at door height, spread across X. Full ring first, then RingTimer 12 (the Low stage), then RingTimer 3 (Flat).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
M=$(mark)
$B "client|EvaIn"; sleep 1
for p in P-01 P-02 P-03; do $B "server|PaxEject $p"; sleep 0.4; done; sleep 2
$B "server|RingTimer 44"; sleep 0.3
py "px.place('P-01',-80,100,150,-90); px.place('P-02',60,600,190,-90); px.place('P-03',-40,1100,120,-90)"; sleep 1
py "d.teleport('server',0,-470,90); d.look_at('server',(0,600,150))"; py "d.teleport('client',30,-900,90); d.look_at('client',(0,300,150))"; sleep 1.5
cap11 s11_F_floaters_full
$B "server|RingTimer 12"; sleep 1.5; cap11 s11_F_floaters_low
$B "server|RingTimer 4"; sleep 1.5; cap11 s11_F_floaters_flat
$B "server|RingTimer 40"; sleep 0.5
tail -n +$M $LOG | grep -a "PaxEject\|RingTimer\|EvaIn" | grep -av "Bridge\]" | cut -c30-200 | head -12
