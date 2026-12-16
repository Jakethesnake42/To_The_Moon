#!/bin/bash
# Stage 4 retest Q6 + Q7. Run right after ar2_Q5.sh (receipt already signed in Cargo Unload).
# Q6: MissionJump CargoUnload after the receipt, then MissionExpire: "already charged", no second fee line.
# Q7: MissionExpire in Boarding charges 250; signing with one undelivered Standard charges 350.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
mark() { $B "@py|import ar; ar.log('== $1')"; sleep 0.3; }
mark Q6_start
$B "server|MissionStatus" "server|DeliveryReceipt"; sleep 1
$B "server|MissionJump CargoUnload"; sleep 2
$B "server|MissionStatus"; sleep 0.5
$B "server|MissionExpire"; sleep 2
$B "server|MissionStatus" "server|DeliveryReceipt" "client|MissionStatus"; sleep 1
$A/ar_cap.sh ar2_Q6_after_rejump_expire >/dev/null
mark Q7_boarding_expire
$B "server|MissionStart Cargo"; sleep 2
$B "server|MissionExpire"; sleep 2
$B "server|MissionStatus"; sleep 0.5
mark Q7_undelivered_standard
$B "server|MissionStart Cargo"; sleep 2
$B "server|CargoToHold All"; sleep 1.5
$B "server|MissionJump CargoUnload"; sleep 2
$B "server|CargoToZone C-01"; sleep 1; $B "server|CargoToZone C-03"; sleep 1; $B "server|CargoToZone C-04"; sleep 2
$B "server|SignDelivery"; sleep 1.5
$B "server|DeliveryReceipt" "server|MissionStatus"; sleep 1
$A/ar_cap.sh ar2_Q7_standard_undelivered_receipt >/dev/null
mark Q67_END
# Q6b: late in Cargo Unload first (250), sign, re-jump, expire again -> "already charged".
mark Q6b_start
$B "server|MissionStart Cargo"; sleep 2; $B "server|CargoToHold All"; sleep 1.5; $B "server|MissionJump CargoUnload"; sleep 2; $B "server|CargoToZone All"; sleep 3
$B "server|MissionExpire"; sleep 1.5; $B "server|SignDelivery"; sleep 1.5
$B "server|MissionJump CargoUnload"; sleep 2; $B "server|MissionExpire"; sleep 2
$B "server|MissionStatus" "client|MissionStatus" "server|DeliveryReceipt"; sleep 1
$A/ar_cap.sh ar2_Q6b_already_charged >/dev/null
mark Q6b_END
