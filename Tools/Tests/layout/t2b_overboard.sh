#!/bin/bash
# Layout (c) second half: a loose crate in the vented hold leaves by the open rear door when the flying slides it
# ("Lost overboard", billed). C-03 (light) put on the centre line 1.5 m inside the door; client suited and clipped in the hold.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
M=$(mark); echo "MARK $M"
py "f5.put('${CR:-C-03}',0,-560,60)"; sleep 2
$B "client|EvaSuit on"; sleep 1.5; py "d.teleport('client',-60,-480,90)"; sleep 1; py "f6.use('client','EVA_DRing_1',3.5)"; sleep 4.5
py "d.teleport('client',-170,-900,90)"; py "d.teleport('server',40,-1720,90)"; sleep 0.5; $B "client|EvaCycle open"; waitlog $M "Outer hatch OPEN" 15; sleep 2; py "lt.track('open')"
py "d.look_at('client',(0.0,-420.0,80.0))"
echo "PUSH $(mark)"; $B "server|NavInput 0 0 0 1"; for i in 1 2 3 4 5 6; do sleep 1; py "lt.track('push$i')"; done; capl t2b_push; $B "server|NavInput 0 0 0 0"; sleep 4; py "lt.track('after')"
$B "server|DeliveryStatus" "server|ManifestStatus"; sleep 1.5
llog $M | grep -v "Tuning\|Hull plate\|Reel Eva\|EVA: 11\|locker" | head -60
since $M "Lost\|overboard\|billed\|Fee\|guard\|Manifest" | cut -c30-260 | head -30
echo "CORR $(corr $M)"
