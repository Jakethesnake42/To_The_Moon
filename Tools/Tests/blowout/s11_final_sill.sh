#!/bin/bash
# Stage 11 final retest: the crew hauled in from low (the sill pin). A fresh passenger run; the door blown with the
# client standing in the hold (they float out), the host on a handle. For each spot the client (outside) is
# server-teleported there, ThrowAt crew 200, Reel on, Status every 2 s; reports the ring's Z after "through", whether
# the client came in, and the client's own track (s11_trackjump.py, 0.25 s samples). LAG/LOSS optional.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
SPOTS=${SPOTS:-"97,-356,70 1,-356,71"}; TAG=${TAG:-0}
[ "${SKIPGO:-0}" = "1" ] || bcruise
[ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh $LAG ${LOSS:-2}
M=$(mark); echo "MARK $M"
py "d.teleport('client',-40,-700,90); s11.at('server','BO_Handle_Rib1400_P',55)"; sleep 1.2; py "s11.hold('server','BO_Handle_Rib1400_P',8)"; sleep 0.8
$B "server|EventBlowout"; sleep 7.5; $B "server|RingTimer 120"
tail -n +$M $LOG | grep -a "out of the rear door\|stays aboard.*CDACE\|F772\|safety net" | grep -av Bridge | cut -c40-200 | head -3
py "d._lookers.clear(); d.teleport('server',-60,-560,90); d.look_at('server',(0,200,150),keep=True)"
first=1
for S in $SPOTS; do
  MS=$(mark); echo "=== spot $S"
  if [ $first = 0 ]; then $B "client|CrewEject me"; sleep 1.5; $B "server|RingTimer 120"; fi; first=0
  py "p=d.server_pawn('client'); p.set_actor_location(unreal.Vector($S), False, True); p.get_movement_component().velocity=unreal.Vector(0,0,0)"; sleep 1.5
  py "s11.mon(40,0.25,'SL')"
  $B "server|ttm.Ring.ThrowAt crew 200"; sleep 4
  tail -n +$MS $LOG | grep -aq "catches the life ring" || { echo "missed; again"; $B "server|ttm.Ring.ThrowAt crew 200"; sleep 4; }
  $B "server|ttm.Ring.Reel on"; MR=$(mark); shot=0
  for i in $(seq 1 15); do sleep 2; $B "server|ttm.Ring.Status"
    [ $shot = 0 ] && tail -n +$MR $LOG | grep -aq "through the door" && { cap11 s11_FS_${TAG}_through; shot=1; }
    tail -n +$MR $LOG | grep -aq "rescued (cause\|home (inside)" && break; done
  $B "server|ttm.Ring.Reel off"; sleep 1
  tail -n +$MS $LOG | grep -a "\[Ring\]\|rescued\|back inside\|safety" | grep -av "Bridge\]" | cut -c40-230 | awk '!/Status/ || ++n<=4'
  python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_trackjump.py "$(cygpath -w $LOG)" $MR ${CP:-_C_0} ${SP:-_C_1} 0.3
  py "d._lookers.clear()"
done
[ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh 0 0
