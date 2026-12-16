#!/bin/bash
# Stage 4 U3 + U4 (+ U8 jumps): MissionJump CargoUnload from Boarding with all four aboard, C-01 on the pad, MissionExpire
# (slot fee, OVERTIME), C-02 on the pad (late), C-03 / C-04 left aboard. A 1.3 s hold is refused; the host holds 3.4 s
# (buzzer) and signs: C-01 on time, C-02 late, C-03 / C-04 undelivered (returned to sender). Then MissionJump
# CargoUnload again (no reopen, no second fees) and MissionJump CargoUnload once more from Refuel.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
M=$(wc -l < $LOG)
$B "server|MissionStart Cargo"; sleep 1.5
$B "server|CargoToHold All"; sleep 1.5
$B "server|MissionJump CargoUnload"; sleep 2
$B "server|CargoToZone C-01"; sleep 1.5
$B "server|MissionExpire"; sleep 1
$B "server|CargoToZone C-02"; sleep 1.5
$B "server|DeliveryStatus" "client|DeliveryStatus" "server|MissionStatus"; sleep 0.5
$B "@py|$P; p.go('server','AR_SignButton'); d.teleport('client',-200,100,0); d.set_view('client',-10,20)"; sleep 1.2
$B "@py|$P; p.use('server','AR_SignButton',1.3)"; sleep 2.5
$B "@py|$P; p.use('server','AR_SignButton',3.4)"; sleep 1.6
$A/ar_cap.sh ar1_U3_sign_hold_3s_buzzer >/dev/null; sleep 2.5
$B "server|DeliveryReceipt" "client|DeliveryReceipt" "server|MissionStatus" "server|ManifestStatus"; sleep 1
$A/ar_cap.sh ar1_U3_receipt_undelivered >/dev/null
M2=$(wc -l < $LOG)
$B "server|MissionJump CargoUnload"; sleep 1.5
$B "server|DeliveryReceipt" "server|MissionStatus"; sleep 1
$B "server|MissionJump Refuel"; sleep 1
$B "server|MissionStatus" "server|SignDelivery"; sleep 1
echo "U34 from $M (rejump $M2)"
