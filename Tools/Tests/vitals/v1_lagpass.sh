#!/bin/bash
# Stage 17 V1 vitals pass under lag (2P PIE Lvl_PassengerRun; run eva/f6e_go.sh first: client suited, outside, clipped).
# LAG/LOSS (default 100/2). Rows: suited outside, back in vented hold, cycled; SuitAir 5 run-out burst; unsuited in the
# vented hold (rates); EventBlowout with the inner door shut (client outside on the ring); DockNow (drains off).
# Shots Saved/Shots/Vitals/v1L_*, bursts Saved/Shots/Vitals/burst/L*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v1_lib.sh
C=${C:-ThePower-7342905A42D}
rd(){ local mm=$(mark); $B "server|Vitals $1"; sleep 0.5; tail -n +$mm $LOG | grep -a "Vitals: $1" | grep -av Bridge | grep -ao "Air [^|]*|[^|]*|[^|]*|[^|]*|[^|(]*" | head -1; }
bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh ${LAG:-100} ${LOSS:-2} | tail -1
M=$(mark); echo "MARK $M"
$B "client|EvaHold off" "client|SuitAir 100"; sleep 1; echo "outside: $(rd $C)"; capv v1L_01_outside >/dev/null
$B "client|EvaIn"; sleep 2.5; echo "in, hatch open: $(rd $C)"; capv v1L_02_hold_vented >/dev/null
$B "client|EvaCycle close"; sleep 2.5; echo "cycled: $(rd $C)"; capv v1L_03_cycled >/dev/null
$B "client|EvaOut"; sleep 2.5; rm -f $SHV/burst/Lsa5_*; $B "client|SuitAir 5"; burst Lsa5 28 1000 | tr '\n' ' '; echo; echo "after run-out: $(rd $C)"
tail -n +$M $LOG | grep -a "\[Vitals\]" | cut -c12-24,40-200
$B "client|EvaIn"; sleep 1; $B "client|EvaCycle close"; sleep 3; $B "client|EvaSuit off"; sleep 4; py "d.teleport('client',0,-700,90)"; sleep 1
$B "client|EvaCycle open force"; sleep 2.5; echo "unsuited vented: $(rd $C)"; sleep 2; echo "  +2 s: $(rd $C)"; capv v1L_04_unsuited_vented >/dev/null
$B "client|EvaCycle close force"; sleep 3; py "d.teleport('client',0,-1000,90)"; sleep 1; echo "blowout prep: $(rd $C)"
$B "server|EventBlowout"; sleep 6.5; echo "blowout +6.5 (out on the ring): $(rd $C)"; capv v1L_05_ring >/dev/null; sleep 2; echo "  +2 s: $(rd $C)"
tail -n +$M $LOG | grep -a "\[Blowout\] BURST\|ADRIFT\|\[Ring\]\|Tug" | grep -av Bridge | cut -c12-24,40-200 | head -5
$B "server|DockNow"; sleep 3; echo "docked: $(rd $C)"; sleep 2; echo "  +2 s: $(rd $C)"
bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh 0 0 | tail -1
