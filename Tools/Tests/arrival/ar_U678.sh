#!/bin/bash
# Stage 4 U6 / U7 / U8 break-it sequence. Sections print their start line (grep the log from there).
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
waitlog() { local n=$1 pat=$2 t=${3:-60}; for i in $(seq 1 $((t*10))); do tail -n +$n $LOG | grep -q "$pat" && return 0; sleep 0.1; done; echo "TIMEOUT waiting for $pat"; return 1; }
mark() { echo "== $1 from $(wc -l < $LOG)"; $B "@py|import ar; ar.log('== $1')"; sleep 0.2; }
flight() {   # fresh mission, all aboard and strapped, door shut and latched, straight into Cruise
  $B "server|MissionStart Cargo"; sleep 1.5
  $B "server|CargoToHold All"; sleep 1.5
  $B "server|ReadyToLaunch"; sleep 1
  $B "server|PreflightAllDone"; sleep 1.5
  $B "server|MissionJump Cruise"; sleep 1.5
}
# --- U7: client on the dock leaning on C-04 at lift-off: ground crew shuttle (server teleport) next to a crate
mark U7_shuttle
$B "server|MissionStart Cargo"; sleep 1.5
$B "server|CargoToHold C-01" "server|CargoToHold C-02" "server|CargoToHold C-03"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1
$B "server|PreflightAllDone"; sleep 1.5
$B "@py|$P; d.teleport('client',-60,150,90); d.set_view('client',0,90)"; sleep 1
$B "@py|$P; d.walk('client',-60,400,timeout=4.0)"; sleep 2
$B "server|LaunchNow"; sleep 3
$B "@py|$P; d.stop('client')"; sleep 3
# --- U6: during the approach (before T+9) a crate kicked out of the open door is lost overboard
mark U6_overboard_approach
flight
$B "@py|$P; p.go('server','PF_DoorLatch'); d.teleport('client',100,-800,90)"; sleep 1
M=$(wc -l < $LOG); $B "server|MissionNext"; waitlog $M "Phase 6/9: Arrival" 10
$B "@py|$P; p.use('server','PF_DoorLatch',1.8)"; sleep 2.4
$B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 1.6
$B "@py|import pf_driver as p; p.place('C-01',0,-480)"; sleep 0.6
$B "@py|import pf_driver as p; p.kick('C-01',0,700,150)"; sleep 1.5
$B "server|ArrivalStatus" "server|ManifestStatus"
waitlog $M "Phase 7/9: Cargo Unload" 15; sleep 0.5
# --- U6: after docking, a crate kicked out of the door lands on the berth and is not lost
mark U6_after_dock
$B "@py|import pf_driver as p; p.place('C-02',0,-480)"; sleep 0.6
$B "@py|import pf_driver as p; p.kick('C-02',0,600,100)"; sleep 3
$B "server|ManifestStatus" "server|DeliveryStatus" "@py|import ar; ar.cond('C-02 kicked onto berth')"; sleep 1
# --- U8: MissionNext mid-docking (depot at once, no clunk)
mark U8_next_mid_docking
flight
M=$(wc -l < $LOG); $B "server|MissionNext"; waitlog $M "Phase 6/9: Arrival" 10; sleep 3
$B "server|MissionNext"; sleep 1.5
$B "server|ArrivalStatus" "client|ArrivalStatus" "server|MissionStatus"; sleep 1
# --- U8: MissionJump Refuel from Arrival (unload skipped, everything undelivered)
mark U8_jump_refuel_from_arrival
flight
M=$(wc -l < $LOG); $B "server|MissionNext"; waitlog $M "Phase 6/9: Arrival" 10; sleep 2
$B "server|MissionJump Refuel"; sleep 1.5
$B "server|DeliveryReceipt" "server|MissionStatus" "server|ArrivalStatus"; sleep 1
# --- U8: DockNow from Cruise
mark U8_docknow_cruise
flight
$B "server|DockNow"; sleep 2
$B "server|ArrivalStatus" "client|ArrivalStatus" "server|MissionStatus"; sleep 1
# --- U8: MissionStart mid-docking (brake running), with one loose dented crate
mark U8_start_mid_docking
flight
$B "@py|import pf_driver as p; p.place('C-01',-100,-900)"; sleep 0.5
$B "server|CrateDamage C-01"; sleep 0.3
M=$(wc -l < $LOG); $B "server|MissionNext"; waitlog $M "Phase 6/9: Arrival" 10; sleep 4
$B "server|MissionStart Cargo"; sleep 2
$B "server|ArrivalStatus" "client|ArrivalStatus" "server|CrateStatus" "client|CrateStatus" "server|DeliveryReceipt" "@py|import ar; ar.cond('after MissionStart mid-docking')"; sleep 1
$B "@py|$P; d.teleport('server',0,-700,90); d.set_view('server',0,90); d.teleport('client',-150,-450,90); d.set_view('client',0,90)"; sleep 1.2
$A/ar_cap.sh ar1_U8_start_mid_docking_homedock >/dev/null
# --- U8: MissionStart mid-unload and after the receipt
mark U8_start_mid_unload
$B "server|MissionJump CargoUnload"; sleep 1.5
$B "server|CargoToZone All"; sleep 1.5
$B "server|CrateDamage C-03"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
$B "server|CrateStatus" "server|DeliveryReceipt" "server|ArrivalStatus" "@py|import ar; ar.cond('after MissionStart mid-unload')"; sleep 1
mark U8_start_after_receipt
$B "server|MissionJump CargoUnload"; sleep 1.5
$B "server|CargoToZone All"; sleep 1.5
$B "server|SignDelivery"; sleep 1.5
$B "server|DeliveryReceipt"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
$B "server|DeliveryReceipt" "client|DeliveryReceipt" "server|ArrivalStatus" "server|MissionStatus" "@py|import ar; ar.cond('after MissionStart after receipt')"; sleep 1
# --- U8: late joiner during unload
mark U8_latejoin_unload
$B "server|MissionJump CargoUnload"; sleep 1.5
$B "server|CargoToZone C-01"; sleep 1.5
$B "client|reconnect"; sleep 8
$B "client|DeliveryStatus" "client|ArrivalStatus" "@py|$P; d.dump('after late join')"; sleep 1
$A/ar_cap.sh ar1_U8_latejoin_unload >/dev/null
mark END
