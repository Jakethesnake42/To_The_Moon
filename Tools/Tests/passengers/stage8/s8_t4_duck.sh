#!/bin/bash
# Stage 8 retest 3: catch the next "doubles back: ducks off the aisle at (x,y)" line, shoot the ducked stowaway from
# 3.6 m away (host, outside the 3 m flush radius), then put the client 4.5 m from it and walk it in and look for "is flushed out".
# Run it while the crew stand at the ship's two ends (s8.fixed ... 'ENDS'), so reversals happen. SHOT=name (SHOT=none: flush only, straight away).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
SHOT=${SHOT:-s8r3_duck}
M=$(mark)
for i in $(seq 1 120); do L=$(tail -n +$M $LOG | grep -a "doubles back: ducks" | tail -1); [ -n "$L" ] && break; sleep 0.5; done
[ -z "$L" ] && { echo "no duck within 60 s"; exit 1; }
X=$(echo "$L" | sed 's/.*X=\([-0-9.]*\).*/\1/'); Y=$(echo "$L" | sed 's/.*Y=\([-0-9.]*\).*/\1/')
echo "DUCK at $X $Y"
if [ "$SHOT" != none ]; then
sleep 1.5
py "import math; a=s8._stow('server'); l=a.get_actor_location(); d.log('[S8] DUCKED stow at %s' % s8._f(l)); sy = l.y - 360 if l.y < -1640 and l.y - 360 > -2380 else l.y + 360; d.teleport('server', 0, sy, 90 if sy < l.y else -90)"
sleep 0.8; py "s8.aim_stow('server', -20, True)"; sleep 1
cap8 $SHOT
py "d._lookers.clear()"
else sleep 0.3; py "d.log('[S8] DUCKED stow at %s' % s8._f(s8._stow('server').get_actor_location()))"; fi
F=$(mark)
py "l=s8._stow('server').get_actor_location(); cy = l.y + 450 if l.y + 450 < -1645 or l.y > -1600 else l.y - 450; cy = min(cy, -440.0); d.teleport('client', 0, cy, -90 if cy > l.y else 90)"; sleep 0.6
py "l=s8._stow('server').get_actor_location(); d.walk('client', l.x, l.y, look='forward', speed=0.5)"
for i in $(seq 1 40); do tail -n +$F $LOG | grep -aq "flushed out" && break; sleep 0.25; done
py "c=d.server_pawn('client').get_actor_location(); l=s8._stow('server').get_actor_location(); d.log('[S8] FLUSHCHECK client %s stow %s dist %.0f' % (s8._f(c), s8._f(l), ((c-l)*unreal.Vector(1,1,0)).length()))"
sleep 2; py "d.stop('client')"
tail -n +$M $LOG | grep -a "DUCKED\|FLUSHCHECK\|flushed out\|Stowaway\]\|Nobody:" | grep -av "Bridge\]" | cut -c40-230
