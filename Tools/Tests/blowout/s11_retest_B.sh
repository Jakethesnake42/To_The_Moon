#!/bin/bash
# Stage 11 retest B: the old pinned spots. A fresh passenger run, the rear door blown open (host on a handle, client in
# the cockpit). For each spot: the client is ejected (CrewEject me) and server-teleported to the spot, ThrowAt crew 200,
# Reel on until "rescued" or 30 s; the ring's and client's track logged (s11.mon 0.5 s). SPOTS overrides the list.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
SPOTS=${SPOTS:-"152,-356,377 267,-529,210 97,-356,70"}
[ "${SKIPGO:-0}" = "1" ] || bcruise
M=$(mark); echo "MARK $M"
if [ "${SKIPBLOW:-0}" != "1" ]; then
  py "d.teleport('client',-58,-2470,-90); s11.at('server','BO_Handle_Rib1400_P',55)"; sleep 1.2; py "s11.hold('server','BO_Handle_Rib1400_P',8)"; sleep 0.8
  $B "server|EventBlowout"; sleep 7.5
fi
py "d._lookers.clear(); d.teleport('server',-90,-620,90); d.teleport('client',-40,-800,90)"; sleep 1
for S in $SPOTS; do
  MS=$(mark); echo "=== spot $S (mark $MS)"
  $B "client|CrewEject me"; sleep 1.5; $B "server|RingTimer 120"
  py "p=d.server_pawn('client'); p.set_actor_location(unreal.Vector($S), False, True); p.get_movement_component().velocity=unreal.Vector(0,0,0)"; sleep 1.5
  py "s11.mon(36,0.5,'B')"
  $B "server|ttm.Ring.ThrowAt crew 200"; sleep 5
  tail -n +$MS $LOG | grep -aq "catches the life ring" || { echo "missed; again"; $B "server|ttm.Ring.ThrowAt crew 200"; sleep 5; }
  $B "server|ttm.Ring.Reel on"; for i in $(seq 1 15); do sleep 2; $B "server|ttm.Ring.Status"; tail -n +$MS $LOG | grep -aq "rescued (cause\|home (inside)" && break; done
  $B "server|ttm.Ring.Reel off"; sleep 1
  tail -n +$MS $LOG | grep -a "\[Ring\]\|rescued\|back inside" | grep -av "Bridge\]" | cut -c40-250 | awk '!/Status/ || NR%3==0' | head -14
  tail -n +$MS $LOG | grep -a "server: crew haracter_C_1 " | awk 'NR%4==1' | cut -c1-90 | tr '\n' ';' ; echo
  py "d._lookers.clear(); d.teleport('client',-40,-800,90)"; sleep 1.5
done
