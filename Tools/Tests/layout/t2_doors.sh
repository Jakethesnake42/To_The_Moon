#!/bin/bash
# Layout (b) door button and latch in Flight, (c) LOOSE CARGO, the DOORS & AIR and CYCLE panel lamps through a cycle,
# physics-netcode "no draft" with a loose crate, and the crate lost overboard by flying. Client in the hold, host in the cabin.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
M=$(mark); echo "MARK $M"
$B "client|EvaSuit off"; sleep 1.5; py "lt.lamps('L0 normal')"; sleep 0.5
echo "B1 button open in flight $(mark)"; py "d.teleport('client',-60,-480,180)"; sleep 1; py "f6.use('client','PF_DoorButton_Inside',0.3)"; sleep 2.5
echo "B2 unlatch in flight $(mark)"; py "f6.use('client','PF_DoorLatch',2.5)"; sleep 3.5; capl t2_flight_refusals
echo "C1 loose crate $(mark)"; py "f5.put('C-04',60,-560,60)"; sleep 3; py "lt.lamps('L1 loose'); lt.track('loose')"; $B "server|EvaStatus server"; sleep 1
echo "C2 seal, suit, clip $(mark)"; py "d.teleport('client',0,-1480,-90)"; sleep 1; py "f6.use('client','EVA_Wheel_Room',3.8)"; sleep 5
$B "client|EvaSuit on"; sleep 1.5; py "d.teleport('client',-60,-480,90)"; sleep 1; py "f6.use('client','EVA_DRing_1',3.5)"; sleep 4.5
py "lt.lamps('L2 sealed'); d.teleport('server',40,-1720,90); f6.aim('server','EVA_CyclePanel_Room')"; sleep 1
echo "C3 cycle out with loose $(mark)"; py "d.teleport('client',-150,-520,90)"; sleep 1; py "f6.use('client','EVA_CyclePanel_Hold',0.3)"; sleep 2.5; py "lt.lamps('L3 cycling')"; capl t2_cycling_loose
waitlog $M "Outer hatch OPEN" 15; py "lt.track('opened')"; sleep 0.5; py "lt.lamps('L4 open')"; sleep 3; py "lt.track('open+3s')"
py "d.teleport('server',150,-650,90); d.look_at('server',(60.0,-500.0,60.0))"; py "d.teleport('client',-120,-900,90); d.look_at('client',(60.0,-500.0,60.0))"; sleep 1.5; capl t2_open_loose
echo "C4 throttle push $(mark)"; $B "server|NavInput 0 0 0 1"; sleep 2; py "lt.track('push2')"; sleep 2; py "lt.track('push4')"; sleep 2; $B "server|NavInput 0 0 0 0"; py "lt.track('push6')"; capl t2_push; sleep 3; py "lt.track('after')"
echo "C5 hard bank $(mark)"; $B "server|NavInput 0 -1 -1 0"; sleep 2.5; $B "server|NavInput 0 0 0 0"; sleep 2; py "lt.track('bank')"
echo "B3 button close in flight $(mark)"; py "d.teleport('client',-60,-480,180)"; sleep 1; py "f6.use('client','PF_DoorButton_Inside',3.5)"; sleep 5; py "lt.lamps('L5 button-closed')"; $B "server|EvaStatus server"; sleep 1
echo "B4 latch in flight $(mark)"; py "f6.use('client','PF_DoorLatch',2.5)"; sleep 3.5
echo "C6 cycle in $(mark)"; py "d.teleport('client',-150,-520,90)"; sleep 1; py "f6.use('client','EVA_CyclePanel_Hold',0.3)"; sleep 7; py "lt.lamps('L6 back')"; $B "server|EvaStatus server"; sleep 1.5
llog $M | grep -v "Tuning\|Hull plate\|Reel Eva\|EVA: 11\|locker" | head -120
echo "CORR $(corr $M)"
