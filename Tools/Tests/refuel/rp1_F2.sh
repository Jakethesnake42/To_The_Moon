#!/bin/bash
# Stage 5 F2 pop-out: client plugs in, host pumps, nobody braces: on the first surge the nozzle pops (~1.5 m) on both
# screens and the tether catches it; one spill. Client re-plugs, flow resumes to FULL, client hangs the nozzle up,
# host departs. Expect "Fuel spill" 92 on the ledger. Pass 'lag' to run at Net PktLag=100.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
$R/rp_setup.sh
[ "$1" == "lag" ] && { $S/net_lag.sh 100 0; sleep 1; }
mark F2_start
take_nozzle client 1.5
plug_in client
$B "@py|import rp; rp.state('F2 plugged')"; sleep 0.3
M=$(wc -l < $LOG)
$B "@py|import rp; rp.track(16, 0.05, 'F2_pop')"
pump server 60
waitlog $M "SURGE warning" 30; sleep 1.3
$S/refuel/rp_cap.sh rp1_F2${1:+_$1}_popped >/dev/null
waitlog $M "NTRACK END F2_pop" 20
$B "@py|import rp; rp.state('F2 popped')"; sleep 0.5
# re-plug: pick it up where it landed and walk it back in
regrab client
plug_in client
$B "@py|import rp; rp.auto_brace('client', 2.0, aim_at=(120,-400,185))"
M2=$(wc -l < $LOG)
waitlog $M2 "Tank FULL" 60
$B "@py|import rp; rp.auto_brace(None); rp.state('F2 full')"; sleep 0.5
pull_out client
holster client
depart server 1.4 client; sleep 4
$B "server|PayoutStatus" "client|PayoutStatus"; sleep 1
$S/refuel/rp_cap.sh rp1_F2${1:+_$1}_payout >/dev/null
[ "$1" == "lag" ] && $S/net_lag.sh 0 0
mark F2_END
