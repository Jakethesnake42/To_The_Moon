#!/bin/bash
# Stage 6 P2-P4: MissionJump Payout from Boarding (NET LOSS, SEE ME); a debug fee during Payout (summary rebuilt on both);
# CONTINUE on the client does nothing / host CONTINUE completes the run once and starts a new mission; double press.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
mark P2_start
$B "server|MissionStart Cargo"; sleep 2
$B "server|MissionJump Payout"; sleep 3
$B "server|PayoutStatus" "client|PayoutStatus"; sleep 1
$S/refuel/rp_cap.sh rp1_P2_netloss >/dev/null
mark P3_start
$B "server|MissionExpire"; sleep 1.5
$B "server|DoorPop"; sleep 1.5
$B "server|PayoutStatus" "client|PayoutStatus"; sleep 1
$S/refuel/rp_cap.sh rp1_P3_rebuilt >/dev/null
mark P4_client_press
$B "@py|import rp; rp.press_continue('client')"; sleep 2
$B "@py|import rp; rp.screens('after client press')"; sleep 0.5
mark P4_host_double_press
$B "@py|import rp; rp.press_continue('server', 2)"; sleep 3
$B "@py|import rp; rp.screens('after host press')"; sleep 0.5
$B "server|MissionStatus" "client|MissionStatus"; sleep 1
$S/refuel/rp_cap.sh rp1_P4_after_continue >/dev/null
mark P234_END
