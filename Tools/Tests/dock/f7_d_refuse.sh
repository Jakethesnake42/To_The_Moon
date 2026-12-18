#!/bin/bash
# F7 run D (2P PIE): berth refused. Nobody at the station; `DockAuto miss` three times (REFUSE=1: one miss, then
# DockRefuse). Expect strike lamps 1-3 on both machines, BERTH CLOSED, the depot PA on both, then about 6 s later Payout:
# contract pay 0, every crate Undelivered at its forfeit fee, no tow fee, the BERTH REFUSED stamp, SEE ME, the DOCKING row.
# RUN=Passenger for the passenger run (fares refunded, LeftAtGateFee per passenger, bags forfeit).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
py "d.teleport('client', 152, -1830, 90)"; sleep 0.5; py "d.look_at('client', (152,-1644,190), keep=True)"
toarrive $M 120; echo "ARRIVE $(mark)"
$B "server|DockAuto miss"; sleep 1
if [ "${REFUSE:-0}" = "1" ]; then
  waitlog $M "WAVE-OFF at" 120; sleep 2; $B "server|DockRefuse"
else
  for K in 1 2 3; do
    waitlog $M "WAVE-OFF at" 120 || break
    W=$(mark); echo "WAVEOFF $K at $W"; sleep 0.8; ds client
    [ $K -lt 3 ] && { sleep 2; $B "server|DockAuto miss"; sleep 1; M=$W; }
  done
fi
waitlog $M0 "BERTH\|refus" 60; R=$(mark); echo "REFUSED $R"; sleep 1; ds client; capl f7_d_berth_closed
waitlog $M0 "Phase 9/9: Payout\|Phase.*Payout" 30; sleep 2
capl f7_d_results
py "import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/payout'); import rc; rc.state('results')"; sleep 0.5
py "import rc; rc.press('server','FULL STATEMENT')"; sleep 1.5; capl f7_d_statement
dlog $M0 | grep -av "F7T" | tail -60
since $M0 "Fee recorded\|LogPayout\|NET\|Undelivered\|forfeit\|Refund\|refund\|DOCKING\|SEE ME\|\[RC\]" | grep -av "Bridge\]\|F7T" | cut -c30-300 | tail -30
