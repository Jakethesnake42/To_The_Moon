#!/bin/bash
# Stage 5 F2b: pop-out distance with nobody standing in front of the port. NozzleToPort, host pumps, client stands
# aside, FuelSurge; the nozzle track shows how far it flies and where the hose catches it. Pass 'lag' for 100 ms.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
$R/rp_setup.sh
[ "$1" == "lag" ] && { $S/net_lag.sh 100 0; sleep 1; }
mark F2b_start
$B "server|NozzleToPort"; sleep 1
$B "@py|import cargo_driver as d; d.teleport('client',330,-150,-150); d.set_view('client',-10,-140)"; sleep 1.2
pump server 14
sleep 2; M=$(wc -l < $LOG)
$B "@py|import rp; rp.track(6, 0.05, 'F2b_pop')" "server|FuelSurge"
sleep 1.6; $S/refuel/rp_cap.sh rp1_F2b${1:+_$1}_pop_midair >/dev/null
waitlog $M "NTRACK END F2b_pop" 15
[ "$1" == "lag" ] && $S/net_lag.sh 0 0
mark F2b_END
