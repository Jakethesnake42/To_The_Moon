#!/bin/bash
# Stage 11 retest D: the door funnel. The rear door must be open (run after a blowout). For each start (x,y,z): the
# client is ejected (CrewEject me), server-teleported there, faces straight at the ship (-Y, level) and puffs twice; the
# server-world track (s11.mon 0.1 s) shows whether the funnel centres them and at what height they cross the door plane.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
STARTS=${STARTS:-"0,-150,70 110,-150,150 -100,-200,90"}
for S in $STARTS; do
  MS=$(mark); echo "=== start $S"
  $B "client|CrewEject me"; sleep 1.5; $B "server|RingTimer 120"
  py "p=d.server_pawn('client'); p.set_actor_location(unreal.Vector($S), False, True); p.get_movement_component().velocity=unreal.Vector(0,0,0)"; sleep 1.5
  IFS=, read X Y Z <<< "$S"
  py "d._lookers.clear(); d.look_at('client',($X,-900,$Z+64)); s11.mon(12,0.1,'D')"; sleep 0.4
  py "d.key('client','SpaceBar',0.12)"; sleep 0.8; py "d.key('client','SpaceBar',0.12)"; sleep 8
  tail -n +$MS $LOG | grep -a "back inside\|rescued" | grep -av Bridge | cut -c40-200 | head -3
  python - "$(cygpath -w $LOG)" $MS <<'PY'
import re,sys
L=open(sys.argv[1],encoding='utf-8',errors='replace').read().splitlines()[int(sys.argv[2])-1:]
pts=[tuple(map(float,m.groups())) for l in L for m in [re.search(r'server: crew haracter_C_1 \((-?\d+), (-?\d+), (-?\d+)\)',l)] if m]
prev=None; cross=None
for p in pts:
    if prev and prev[1]>-400>=p[1]: cross=p
    prev=p
print('track', ' '.join('(%d,%d,%d)'%p for p in pts[::6][:14]))
print('crossed the door plane at', cross, '| last', pts[-1] if pts else None)
PY
  py "d._lookers.clear(); d.teleport('client',-40,-800,90)"; sleep 1.5
done
