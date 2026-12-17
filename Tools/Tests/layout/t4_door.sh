#!/bin/bash
# Layout (f) pre-flight CARGO DOOR on the pad, then skip the latch (pops in Cruise), then (b) the door button shuts it
# in flight and the lever latches it; then CYCLE open in flight -> the button shuts it (airlock state?) -> lever.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
loadlt
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 1
py "d.teleport('server',-146,-520,90); d.teleport('client',100,-700,90)"; sleep 1.5
echo "F1 pad button $(mark)"; py "lt.track('F1 start')"
py "p.use('server','PF_DoorButton_Inside')"; sleep 4; capl t4_pad_button1
py "p.use('server','PF_DoorButton_Inside')"; sleep 4; capl t4_pad_button2
echo "F2 latch $(mark)"; py "p.use('server','PF_DoorLatch',3.0)"; sleep 4
py "p.use('server','PF_DoorButton_Inside')"; sleep 2; capl t4_pad_latched_refused
echo "F3 sign $(mark)"; py "p.use('server','PF_Check_Door',4.0)"; sleep 5; capl t4_pad_signed
$B "server|ManifestStatus"; sleep 1
echo "F4 unlatch for the skip test $(mark)"; py "p.use('server','PF_DoorLatch',3.0)"; sleep 4
echo "F5 launch with the door unlatched $(mark)"
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
py "p.use('server','PF_DoorLatch',3.0)"; sleep 4   # PreflightAllDone may have latched it: take it off again
py "lt.lamps('F5 prelaunch')"
py "d.teleport('server',60,-2100,-90); d.teleport('client',-60,-1000,90)"; sleep 1
$B "server|LaunchNow"; waitlog $M "Cruise leg" 90
$B "server|NavAuto off"; sleep 0.5; $B "server|NavInput 0 0 0 0"
waitlog $M "CARGO DOOR popped\|CARGO DOOR was open" 90; sleep 0.3; capl t4_door_popped; py "lt.track('F5 popped'); lt.lamps('F5 popped')"
sleep 4
echo "B1 button shuts it in flight $(mark)"; $B "server|EvaSuit" "client|EvaSuit"; sleep 1
py "d.teleport('server',-146,-520,90)"; sleep 1.5; py "p.use('server','PF_DoorButton_Inside')"; sleep 4; capl t4_flight_button_shut
py "p.use('server','PF_DoorLatch',3.0)"; sleep 4; py "lt.lamps('B1 shut+latched')"
$B "server|EvaStatus"; sleep 1
echo "B2 CYCLE open then the button $(mark)"; py "d.teleport('server',60,-1720,-90); d.teleport('client',-146,-520,90)"; sleep 1.5
$B "client|EvaCycle open force"; sleep 3; py "lt.lamps('B2 cycled open')"
py "p.use('client','PF_DoorButton_Inside')"; sleep 4; capl t4_flight_button_after_cycle; py "lt.lamps('B2 button shut')"
$B "server|EvaStatus"; sleep 1
py "p.use('client','PF_DoorLatch',3.0)"; sleep 4; py "lt.lamps('B2 latched')"; $B "server|EvaStatus"; sleep 1
echo "B3 CYCLE in afterwards $(mark)"; py "p.use('client','EVA_CyclePanel_Hold',0.3)"; sleep 8; py "lt.lamps('B3 after cycle')"; $B "server|EvaStatus"; sleep 1
since $M "Preflight\|LogEVA\|\[Ship\]\|Draft\|signed\|Sign\|CARGO DOOR\|HoldDoor\|Use begin.*refused\|LT\] LAMPS\|consequence\|Fee" | grep -v "Bridge\|Tuning\|Hull plate\|Reel Eva\|locker\|KickAllLoose" | cut -c30-330 | head -120
echo "CORR $(corr $M)"
