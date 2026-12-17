#!/bin/bash
# Draft after CYCLE (802175e): AUTO Cruise; client suited and clipped in the hold; EvaCycle open / close twice. Each open
# must log "Draft quiet" (the hold is vented: no draft), never a steady draft with air.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise
loadlt
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on"; sleep 1.5; py "d.teleport('client',-60,-480,90)"; sleep 1; py "f6.use('client','EVA_DRing_1',3.5)"; sleep 4.5
py "d.teleport('client',-170,-900,90); d.teleport('server',40,-1720,90)"; sleep 0.5
for n in 1 2; do
  echo "CYCLE $n open $(mark)"; $B "client|EvaCycle open"; waitlog $(mark) "Outer hatch OPEN" 20; sleep 3
  echo "CYCLE $n close $(mark)"; $B "client|EvaCycle close"; waitlog $(mark) "pressurised" 30; sleep 3
done
since $M "Draft\|EvaCycle:\|Outer hatch\|refused\|^CYCLE" | grep -v Bridge | cut -c30-260 | head -40
echo "DRAFT QUIET COUNT $(tail -n +$M $LOG | grep -a -c 'Draft quiet')"; echo "CORR $(corr $M)"
