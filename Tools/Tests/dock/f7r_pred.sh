#!/bin/bash
# F7 retest: the operator's client-side prediction (run with net_lag.sh 200 2). The client mans the station during the
# cruise; AUTO flies the approach. BUMP=1: first a hard back-in at 1 m/s into the collar (the bump, then the ease back),
# then a careful back-in. Tracks server and client every 0.1 s (PR) and the prediction lead (LEAD). Shot mid back-in.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M"; T=${TAG:-p}
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
py "f7.man('client')"; sleep 3; ds client
toarrive $M 120; echo "ARRIVE $(mark)"
waitlog $M "Phase Turnaround -> BackIn" 60; K0=$(mark); sleep 0.5
py "f7.track(150, 0.1, ('server','client'), 'PR')"
if [ "${BUMP:-0}" = "1" ]; then
  py "f7.fly('client', far=1.0, near=1.0, near_m=0.0)"
  for i in 1 2 3 4 5 6 7 8; do py "f7.lead('client','b$i')"; sleep 2.5; done
  waitlog $K0 "CONTACT" 60; echo "BUMP $(mark)"; snd client bump; snd server bump; py "f7.unfly('client')"; capl f7${T}_bump
  waitlog $K0 "Bounce -> BackIn" 30; sleep 1
fi
K1=$(mark); py "f7.fly('client', far=${FAR:-0.75}, near=${NEAR:-0.4})"
for i in 1 2 3 4 5 6 7 8 9 10 11 12; do py "f7.lead('client','c$i')"; sleep 3; tail -n +$K1 $LOG | grep -aq "LATCHED" && break; [ $i = 4 ] && capl f7${T}_operator; done
waitlog $K1 "LATCHED" 120; echo "LATCHED $(mark)"
sleep 2; py "f7.unfly('client')"
since $K0 "CONTACT\|LATCHED\|LEAD\|predicted\|Bounce\|bump" | grep -av "Bridge\]\|F7T. PR" | cut -c40-260 | awk '!s[$0]++' | head -40
