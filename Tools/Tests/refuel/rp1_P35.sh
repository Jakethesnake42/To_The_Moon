#!/bin/bash
# Stage 6 P3 + P5: in Payout (jumped from Boarding) a fee recorded by Python through the director's RecordFee
# (BlueprintCallable; no console command records a fee in Payout) rebuilds the summary and both screens; then the
# client late-joins during Payout and sees the screen with the same numbers.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
$B "server|MissionStart Cargo"; sleep 2
$B "server|MissionJump Payout"; sleep 3
$B "server|PayoutStatus"; sleep 0.5
$S/refuel/rp_cap.sh rp1_P3_before_fee >/dev/null
mark P3_fee
$B "@py|import ar; ar.director('server').record_fee(unreal.MissionPhase.PAYOUT, unreal.Text('Debug fee during Payout'), 123, unreal.MissionFeeCategory.CREW)"; sleep 1.5
$B "server|PayoutStatus" "client|PayoutStatus"; sleep 1
$S/refuel/rp_cap.sh rp1_P3_after_fee >/dev/null
mark P5_latejoin
$B "client|reconnect"; sleep 9
$B "client|PayoutStatus"; sleep 0.5
$B "@py|import cargo_driver as d, rp; d.install(); rp.screens('after late join')"; sleep 0.5
$S/refuel/rp_cap.sh rp1_P5_latejoin_payout >/dev/null
mark P35_END
