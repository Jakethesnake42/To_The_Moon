#!/bin/bash
# F7 retest: ForceDockLatch (the arrival's safety net) from one dock phase. PH = approach | turnaround | backin |
# goaround | refused. Expect a snap to the collar (LATCHED, range 0), OnDockLatched once (one "LATCHED at T+" arrival
# line, one clunk), a second call does nothing; after a refusal it does nothing at all.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M PH=$PH"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
toarrive $M 120; echo "ARRIVE $(mark)"
case "$PH" in
  approach) sleep 4 ;;
  turnaround) waitlog $M "Phase Approach -> Turnaround" 60; sleep 2 ;;
  backin) waitlog $M "Phase Turnaround -> BackIn" 60; sleep 3 ;;
  goaround) $B "server|DockAuto miss"; waitlog $M "WAVE-OFF at" 120; sleep 3 ;;
  refused) $B "server|DockAuto miss"; waitlog $M "WAVE-OFF at" 120; sleep 2; $B "server|DockRefuse"; sleep 1 ;;
esac
F=$(mark); py "f7.force_latch('first')"; sleep 1.5; py "f7.force_latch('second')"; sleep 5
since $F "FORCELATCH\|LATCHED\|CLUNK\|Latched\|latched\|ForceDock\|safety\|Cargo Unload\|Payout\|no-op" | grep -av "Bridge\]" | cut -c30-260
echo "latched-at lines: $(since $F 'Docking: LATCHED at T+' | wc -l), clunks: $(since $F 'CLUNK' | wc -l)"
