#!/bin/bash
# Stage 6 P1 (also F1's clean ledger): a full clean run. Boarding (debug load + Ready), PreflightAllDone (all signed),
# host turns the launch key, Cruise, docking, CargoToZone All, client signs at the button, then a real refuel: client
# takes the nozzle, plugs in, braces every surge; host holds the pump handle; client hangs the nozzle up; host departs.
# Expect: pay 3,100, By the book 150 + Quick turnaround 200, one Fuel line 600, EXEMPLARY on both screens.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
A=$S/arrival
$B "@py|import pf_driver as p, cargo_driver as d, rp; rp.press_continue('server')"; sleep 2
$B "server|MissionStart Cargo"; sleep 1.5; $B "server|CargoToDock All"; sleep 1.5  # a crate left strapped in the hold is not recounted after MissionStart
$A/ar_setup.sh
mark P1_start
$B "server|PreflightAllDone"; sleep 2
$B "server|CheckSign All"; sleep 1
$B "@py|import cargo_driver as d, pf_driver as p; d.teleport('client',0,-900,90); p.go('server','PF_LaunchKey')"; sleep 1.2
M=$(wc -l < $LOG)
$B "@py|import pf_driver as p; p.use('server','PF_LaunchKey',1.4)"
waitlog $M "Phase 6/9: Arrival" 90
$B "@py|import pf_driver as p; p.go('server','PF_DoorLatch')"; sleep 0.8
$B "@py|import pf_driver as p; p.use('server','PF_DoorLatch',1.8)"; sleep 2.6
$B "@py|import pf_driver as p; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 1.2
waitlog $M "Phase 7/9: Cargo Unload" 20; sleep 1
$B "server|CargoToZone All"; sleep 3
$B "@py|import pf_driver as p; p.go('client','AR_SignButton')"; sleep 1.5
$B "@py|import pf_driver as p; p.use('client','AR_SignButton',1.5)"
waitlog $M "Phase 8/9: Refuel" 10; sleep 0.5
mark P1_refuel
take_nozzle client 1.5
plug_in client
$B "@py|import rp; rp.auto_brace('client', 2.0, aim_at=($PX,-400,185))"
M2=$(wc -l < $LOG)
pump server 50
waitlog $M2 "Tank FULL" 70
$B "@py|import rp; rp.auto_brace(None)"; sleep 0.3
pull_out client
holster client
depart server 1.4 client
waitlog $M "Phase 9/9: Payout" 10; sleep 2.5
$B "server|PayoutStatus" "client|PayoutStatus" "server|MissionStatus"; sleep 1
$S/refuel/rp_cap.sh rp1_P1_statement >/dev/null
mark P1_END
