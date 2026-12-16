#!/bin/bash
# Retest 8c: Boarding with everyone seated and bags in the rack, MissionJump Cruise, MissionJump Payout: fares paid.
cd $(dirname $0); source px_lib.sh
M=$(mark)
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|MissionJump Cruise"; sleep 3
$B "server|MissionJump Payout"; sleep 3
$B "client|PayoutStatus"; sleep 1.5
since $M "LogMission: Phase\|Lift-off\|Fee recorded\|Passengers (fares\|  P-0.*fare\|Payout: pay\|Contract pay\|Lost overboard" | cut -c1-220
