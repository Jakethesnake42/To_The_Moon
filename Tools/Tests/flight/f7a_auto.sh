#!/bin/bash
# F7a AUTO with a damaged pod (F7a.3 "AUTO"; checklist "AUTO with a Broken pod"; Economy D31 re-aims). A fresh cargo
# Cruise on AUTO, ThrusterLeft ${POD:-Broken} as the leg starts. FIELD=on (NavFieldGod on: hits kick, no damage) for the
# asteroid re-aims on both machines and a jolt mid-weave. Logs: the weave on the server every 0.5 s (lane, bank), the
# crates (awake flags), on schedule at Arrival, the re-aim and hit lines per machine. FIXAT=<s>: fix the pod after s.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source flight/f7a_lib.sh
T=${TAG:-a}; F=${FIELD:-off}
loadf7a; M=$(mark); M0=$M; echo "MARK $M FIELD=$F POD=${POD:-Broken}"
$B "server|EvaSuit off" "client|EvaSuit off" "server|NavFieldGod $([ $F = off ] && echo off || echo on)"; sleep 0.3
FIELD=$F lcruise; M=$(mark)
py "f7a.events('server'); f7a.events('client'); f7a.loose_start()"
$B "server|ShipDamage Thruster${SIDE:-Left} ${POD:-Broken}"
py "f7a.track(${SECS:-44}, 0.5, ('server',), '$T'); f7a.loose_watch(${SECS:-44}, 5, '$T'); f7.crate_watch(${SECS:-44}, 2.0, '${T}C')"
py "f7a.seat('server')"; sleep 6; capl f7a${T}_auto_weave
if [ -n "$FIXAT" ]; then sleep $FIXAT; $B "server|ShipDamage Thruster${SIDE:-Left} Fixed"; echo "FIXED $(mark)"; fi
toarrive $M 200; echo "ARRIVE $(mark)"
py "f7a.evcount('auto')"; sleep 0.5
since $M0 "\[FlyDamage\]\|Arrival distance reached\|re-aim\|\[Field\] .*[Hh]it\|HIT\|jolt\|Jolt\|EVCOUNT\|Cruise leg" | grep -av "Bridge\]" | cut -c30-300 | head -80
echo "REAIM server $(tail -n +$M0 $LOG | grep -ac '\[Field\] Server re-aim') client $(tail -n +$M0 $LOG | grep -ac '\[Field\] Client re-aim') | path-change server $(tail -n +$M0 $LOG | grep -a '\[Field\] Server re-aim' | grep -ac 'AUTO path change') client $(tail -n +$M0 $LOG | grep -a '\[Field\] Client re-aim' | grep -ac 'AUTO path change')"
echo "AWAKE samples: $(tail -n +$M0 $LOG | grep -a "CRATES ${T}C" | grep -ac AWAKE) of $(tail -n +$M0 $LOG | grep -ac "CRATES ${T}C")"
