#!/bin/bash
# Stage 5 F1 at Net PktLag=100: client takes the nozzle, walks into the hold past the 12 m hose (tracked: the client's
# copy must not hang past the end), lets it slip, re-grabs, plugs in, host pumps, client braces every surge to FULL,
# pulls it out and hangs it up, host departs. Expect the same results as at 0 ms.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
$R/rp_setup.sh
$S/net_lag.sh 100 0; sleep 1
mark F1lag_start
take_nozzle client 1.5
M=$(wc -l < $LOG)
$B "@py|import rp; rp.track(16, 0.05, 'F1lag_hose')"
$B "@py|import cargo_driver as d; d.walk('client',-111,150,look='forward',timeout=6)"; sleep 3.5
$B "@py|import cargo_driver as d; d.walk('client',-111,-1000,look='forward',timeout=10)"; sleep 4
$S/refuel/rp_cap.sh rp1_F1lag_hose_taut >/dev/null
waitlog $M "NTRACK END F1lag_hose" 20
$B "@py|import rp; rp.state('F1lag after hose end')"; sleep 0.5
regrab client
$B "@py|import cargo_driver as d; d.walk('client',-111,-150,look='forward',timeout=6)"; sleep 5
plug_in client 8
$B "@py|import rp; rp.state('F1lag plugged')"; sleep 0.5
$S/refuel/rp_cap.sh rp1_F1lag_seated >/dev/null
$B "@py|import rp; rp.auto_brace('client', 2.0, aim_at=(120,-400,185))"
M2=$(wc -l < $LOG)
pump server 50
waitlog $M2 "Tank FULL" 70
$B "@py|import rp; rp.auto_brace(None)"; sleep 0.3
pull_out client
holster client
depart server 1.4 client; sleep 4
$B "server|PayoutStatus" "client|PayoutStatus"; sleep 1
$S/net_lag.sh 0 0
mark F1lag_END
