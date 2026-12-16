#!/bin/bash
# Retest 8b/8c: a full flight to the docking clunk, then a second MissionStart Passenger: no clunk replay (ListWaves on
# both machines); then MissionJump Cruise from Boarding and on to Payout: fares paid. Usage: px_r8_tworuns.sh [tag]
cd $(dirname $0); source px_lib.sh
T=${1:-tworuns}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5
$B "server|LaunchNow"; sleep 1
for i in $(seq 1 40); do since $M "Phase 5/10: Cruise" | grep -q . && break; sleep 0.5; done
$B "server|MissionNext"
for i in $(seq 1 30); do since $M "Phase 8/10" | grep -q . && break; sleep 0.5; done
since $M "lunk\|Phase 7/10" | cut -c1-200
M2=$(mark)
$B "server|MissionStart Passenger"; sleep 0.3
$B "client|au.Debug.ListWaves" "server|au.Debug.ListWaves"; sleep 1.2
$B "client|au.Debug.ListWaves" "server|au.Debug.ListWaves"; sleep 1.2
echo "--- second mission start: waves"
since $M2 "Phase 1/10\|ListWaves\|Total:\|SFX_\|lunk" | cut -c1-200
echo "--- 8c: MissionJump Cruise from Boarding, then Payout"
M3=$(mark)
$B "server|MissionJump Cruise"; sleep 3
$B "server|MissionJump Payout"; sleep 3
$B "server|PayoutStatus"; sleep 0.5; $B "client|PayoutStatus"; sleep 1.5
since $M3 "LogMission: Phase\|Fare\|fare\|Passenger\|PayoutStatus\|Payout\]\|Display:" | cut -c1-220 | head -50
