#!/bin/bash
# Stage 11 retest A: the scripted ring rescue (ttm.Ring.*), no teleports. WHO=pax (PaxEject P-01) or crew (CrewEject on
# the client). ThrowAt WHO SPEED (rerun up to 3 times until "catches"), Reel on, Status every 2 s until "back inside" or
# T s, Reel off. s11.mon every 0.25 s (ST lines) for the track; shots s11_RA_<TAG>_* while reeling.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
WHO=${WHO:-pax}; SPEED=${SPEED:-250}; TAG=${TAG:-$WHO}; T=${T:-60}
[ "${SKIPGO:-0}" = "1" ] || bcruise
[ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh $LAG ${LOSS:-2}
M=$(mark); echo "MARK $M"
# the rear door open first: the host on a handle, the client in the cockpit, everyone else belted
if [ "${SKIPBLOW:-0}" != "1" ]; then
  py "d.teleport('client',-58,-2470,-90); s11.at('server','BO_Handle_Rib1400_P',55)"; sleep 1.2; py "s11.hold('server','BO_Handle_Rib1400_P',8)"; sleep 0.8
  $B "server|EventBlowout"; sleep 7.5
  [ "$WHO" = "crew" ] && { py "d.teleport('client',-40,-700,90)"; sleep 1; }
fi
$B "server|RingTimer 120" >/dev/null
if [ "$WHO" = "pax" ]; then $B "server|PaxEject ${PAX:-P-01}"; else $B "client|CrewEject me"; fi
sleep ${WAIT:-3}; $B "server|RingTimer 120"; sleep 0.3
py "d._lookers.clear(); d.teleport('server',${HOSTX:--90},${HOSTY:--620},90); d.look_at('server',(0,150,150),keep=True); s11.mon($T+20,0.25,'RA')"
for i in 1 2 3; do
  MT=$(mark); $B "server|ttm.Ring.ThrowAt $WHO $SPEED"; sleep 6
  if tail -n +$MT $LOG | grep -aq "catches the life ring"; then echo "caught on throw $i"; break; fi
  echo "missed throw $i"; sleep 4
done
$B "server|ttm.Ring.Reel on"; MR=$(mark); n=0; shot=0
while [ $n -lt $((T/2)) ]; do
  $B "server|ttm.Ring.Status"; sleep 2; n=$((n+1))
  [ $shot = 0 ] && [ $n = ${SHOTAT:-2} ] && { cap11 s11_RA_${TAG}_reel; shot=1; }
  tail -n +$MR $LOG | grep -aq "rescued (cause\|home (inside)" && break
done
sleep 2; $B "server|ttm.Ring.Reel off"; sleep 1
tail -n +$M $LOG | grep -a "\[Ring\]\|Catch\|rescued\|back inside\|back in through\|Pull\] .*back" | grep -av "Bridge\]" | cut -c40-300 | uniq | head -60
# the crew's own track (no snap, no rubber-banding): CP / SP = the client's pawn suffix in the client / server world
[ "$WHO" = "crew" ] && python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_trackjump.py "$(cygpath -w $LOG)" $MR ${CP:-_C_0} ${SP:-_C_1} 0.3
if [ "${PAYOUT:-0}" = "1" ]; then
  $B "server|MissionJump Refuel"; sleep 2; $B "server|RefuelFill 100"; sleep 2; $B "server|Depart"; sleep 4; MP=$(mark); $B "server|PayoutStatus"; sleep 1.5
  tail -n +$MP $LOG | grep -a "Payout:\|Bonus:\|Outside:\|NET" | grep -av Bridge | cut -c60-260; cap11 s11_RA_${TAG}_results
fi
[ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh 0 0
